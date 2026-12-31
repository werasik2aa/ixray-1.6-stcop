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
    if (!g_pGameLevel)
        return;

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
    xr_delegate<void(IClient*)> sendtofd;
    sendtofd.bind(this, &xrServer::SendGameUpdateTo);
    ForEachClientDoSender(sendtofd);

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

    while (P.r_elapsed() >= sizeof(u16))
    {
        const u16 size = P.r_u16();
        if (size < sizeof(ALife::_OBJECT_ID) || size > P.r_elapsed())
        {
            Msg("! Invalid server object update chunk [%u]", size);
            break;
        }

        const u32 end = P.r_tell() + size;
        if (CSE_Abstract* E = ID_to_entity(P.r_object_id()))
        {
            E->net_Ready = true;
            const u32 start = P.r_tell();
            P.r_set_limit(end);
            E->UPDATE_Read(P);
            P.r_set_limit(0);

            if (P.r_tell() != end)
            {
                Msg("! Server update mismatch: [%s][%s][%u] version=%u, read=%u, expected=%u",
                    E->name_replace(), *E->s_name, E->ID, E->m_wVersion, P.r_tell() - start, end - start);
                xrLogger::FlushLog();
                R_ASSERT2(P.r_tell() == end, "Server object update payload mismatch");
            }
        }
        P.r_seek(end);
    }
}

void xrServer::ServerSave(bool broadcast, bool forceLegacy)
{
    if (!g_pGameLevel || Level().Server != this)
        return;

    IClient* host = GetServerClient();
    if (!host)
        return;

    Level().ProcessGameEvents(false);

    NET_Packet P;
    const u32 count = Level().Objects.o_count();
    for (u32 start = 0; start < count;)
    {
        P.w_begin(M_UPDATE);
        start = Level().Objects.net_Export(P, start, count);
        u16 type;
        P.r_begin(type);
        Process_update(P, host->ID);
    }

    if (!forceLegacy && EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        return;

    for (u32 start = 0; start < count;)
    {
        P.w_begin(M_SAVE_PACKET_OBJECTS);
        start = Level().Objects_net_Save(P, start);
        if (P.w_tell() <= sizeof(u16))
            continue;

        u16 type;
        P.r_begin(type);
        Level().Objects_net_Load(P);
        if (!broadcast || GetClientsCount() <= 1)
            continue;

        if (P.w_tell() + sizeof(u16) < NET_PacketSizeLimit)
        {
            SendBroadcast(host->ID, P, net_flags(true));
            continue;
        }

        // Keep oversized save data locally; send each fitting record separately.
        P.r_begin(type);
        NET_Packet packet;
        while (!P.r_eof())
        {
            const u32 position = P.r_tell();
            const u32 size = P.r_u32();
            P.r_advance(size);
            const u32 record_size = P.r_tell() - position;
            if (record_size + 2 * sizeof(u16) >= NET_PacketSizeLimit)
            {
                Msg("! Object save data exceeds network packet limit: %u", record_size);
                continue;
            }
            packet.w_begin(M_SAVE_PACKET_OBJECTS);
            packet.w(P.B.data.data() + position, record_size);
            SendBroadcast(host->ID, packet, net_flags(true));
        }
    }
}
