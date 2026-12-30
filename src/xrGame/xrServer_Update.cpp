#include "StdAfx.h"
#include "pch_script.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "Level.h"
#include "game_cl_base.h"
#include "game_sv_mp.h"
#include "game_cl_base_weapon_usage_statistic.h"
#include "ai_space.h"
#include "object_broker.h"
#include "file_transfer.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "game_sv_single.h"

#include "ui/UIInventoryUtilities.h"

#include "FreeMP/game_sv_freemp.h"


#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/x_ray.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrEngine/string_table.h"

#ifdef DEBUG_DRAW
#	define USE_DESIGNER_KEY
#endif

#ifdef USE_DESIGNER_KEY
#	include "xrServer_Objects_ALife_Monsters.h"
#endif


void xrServer::Update()
{
    if (!g_pGameLevel || Level().IsDemoPlayStarted() || Level().IsDemoPlayFinished())
    {
        return; // diabling server when demo is playing
    }

    ProcessMessagesQueue();

    NET_Packet Packet;

#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif

    ProceedDelayedPackets();
    // game update
    game->ProcessDelayedEvent();
    game->Update();

    // spawn queue
    u32 svT = Device.TimerAsync();
    while (!(q_respawn.empty() || (svT<q_respawn.begin()->timestamp)))
    {
        // get
        svs_respawn R = *q_respawn.begin();
        q_respawn.erase(q_respawn.begin());

        //
        CSE_Abstract* E = ID_to_entity(R.phantom);
        E->Spawn_Write(Packet,false);
        u16 ID;
        Packet.r_begin(ID);
        R_ASSERT(M_SPAWN==ID);
        ClientID clientID;
        clientID.set(ALife::INVALID_OBJECT_ID);
        Process_spawn(Packet,clientID);
    }

    SendUpdatesToAll();

    if (game->sv_force_sync)
    {
        Perform_game_export();
    }

#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif
    //-----------------------------------------------------

    Flush_Clients_Buffers();

    if (0 == (Device.dwFrame % 100)) // once per 100 frames
    {
        UpdateBannedList();
    }
}

void xrServer::SendGameUpdateTo(IClient* client)
{
    xrClientData* xr_client = static_cast<xrClientData*>(client);
    VERIFY(xr_client);
    if (!xr_client->net_Ready || !xr_client->net_Accepted || !client->flags.bConnected || !HasBandwidth(client))
        return;

    NET_Packet Packet;
    Packet.w_begin(M_UPDATE);
    game->net_Export_Update(Packet, xr_client->ID, xr_client->ID);
    SendTo(xr_client->ID, Packet, net_flags(false, true));
}

void xrServer::SendUpdatesToAll()
{
    if (IsGameTypeSingle() && (UseDirectConnection() ||
        Level().UseLocalTransport() || GetClientsCount() <= (GetServerClient() ? 1u : 0u)))
        return;



    // sending game_update
    xr_delegate<void(IClient*)> sendtofd;
    sendtofd.bind(this, &xrServer::SendGameUpdateTo);
    ForEachClientDoSender(sendtofd);

    if (psNET_ServerUpdate > 0 && Device.dwTimeGlobal - m_last_update_time >= u32(1000 / psNET_ServerUpdate))
    {
        // Keep the original SE payload for classic MP until its replication is ported.
        if (!IsGameTypeSingle() && SV_Client)
        {
            NET_Packet packet;
            packet.w_begin(M_UPDATE_OBJECTS);
            for (const auto& [id, entity] : entities)
            {
                if (!entity->owner || !entity->net_Ready || entity->s_flags.is(M_SPAWN_OBJECT_PHANTOM) || !entity->Net_Relevant())
                    continue;

                NET_Packet update;
                entity->UPDATE_Write(update);
                if (game->Type() == eGameIDFreeMP)
                    entity->SyncWrite(update);

                const u32 size = update.w_tell();
                if (!size)
                    continue;
                if (size > u8(-1))
                {
                    Msg("! Entity %u update exceeds the legacy packet chunk size", id);
                    continue;
                }

                if (packet.w_tell() + sizeof(id) + sizeof(u8) + size > NET_PacketSizeLimit / 2)
                {
                    Level().CompressPacket(packet);
                    SendBroadcast(SV_Client->ID, packet, net_flags(false, true));
                    packet.w_begin(M_UPDATE_OBJECTS);
                }

                packet.w_object_id(id);
                packet.w_u8(u8(size));
                packet.w(update.B.data.data(), size);
            }

            if (packet.w_tell() > sizeof(u16))
            {
                Level().CompressPacket(packet);
                SendBroadcast(SV_Client->ID, packet, net_flags(false, true));
            }
        }

#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
        VERIFY(verify_entities());
#	endif
#endif
        m_last_update_time = Device.dwTimeGlobal;
    }
    if (m_file_transfers)
    {
        m_file_transfers->update_transfer();
        m_file_transfers->stop_obsolete_receivers();
    }
}

void xrServer::Process_update(NET_Packet& P, ClientID sender)
{
    xrClientData* CL = ID_to_client(sender);
    if (!CL || !CL->flags.bLocal)
    {
        Msg("! Object update from a non-local client 0x%08x is ignored", sender.value());
        return;
    }

    // while has information
    while (!P.r_eof())
    {
        // find entity
        ALife::_OBJECT_ID ID;
        u8 size;

        ID = P.r_object_id();
        P.r_u8(size);
        u32 _pos = P.r_tell();
        CSE_Abstract* E = ID_to_entity(ID);

        if (E)
        {
            E->net_Ready = true;
            E->UPDATE_Read(P);

            if (g_pGamePersistent->GameType() == eGameIDFreeMP)
            {
                E->SyncRead(P);
            }

            if ((P.r_tell() - _pos) != size)
            {
                string16 tmp;
                CLSID2TEXT(E->m_tClassID, tmp);
                Debug.fatal(DEBUG_INFO, "Beer from the creator of '%s'; initiator: 0x%08x, r_tell() = %d, pos = %d, objectID = %d", tmp, CL->ID.value(), P.r_tell(), _pos, E->ID);
            }
        }
        else
        {
            P.r_advance(size);
        }
    }
}

void xrServer::Process_save(NET_Packet& P, ClientID sender)
{
    xrClientData* CL = ID_to_client(sender);
    if (CL == nullptr || !CL->flags.bLocal)
    {
        Msg("! Save data from a non-local client 0x%08x is ignored", sender.value());
        return;
    }
    CL->net_Ready = true;

    // while has information
    while (!P.r_eof())
    {
        // find entity
        ALife::_OBJECT_ID ID;
        u16 size;

        ID = P.r_object_id();
        P.r_u16(size);
        s32 _pos_start = P.r_tell();
        CSE_Abstract* E = ID_to_entity(ID);

        if (E)
        {
            E->net_Ready = true;
            E->load(P);
        }
        else
        {
            P.r_advance(size);
        }
        s32 _pos_end = P.r_tell();
        s32 _size = size;
        if (_size != (_pos_end - _pos_start))
        {
            Msg("! load/save mismatch, object: '%s'", E ? E->name_replace() : "unknown");
            s32 _rollback = _pos_start + _size;
            P.r_seek(_rollback);
        }
    }
}
