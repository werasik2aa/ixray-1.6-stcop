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
#include "screenshot_server.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#include "SaveObjectHelpers.h"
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


int g_Dump_Update_Write = 0;

#ifdef DEBUG
int g_sv_SendUpdate = 0;
#endif

void xrServer::Update()
{
    if (OwnerLevel == nullptr || OwnerLevel->IsDemoPlayStarted() || OwnerLevel->IsDemoPlayFinished())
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
        if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        {
            SaveObjectNetPacketHelper::PrepareLocalSpawnPacket(Packet, *E);
        } else
        {
            E->Spawn_Write(Packet,false);
        }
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

    PerformCheckClientsForMaxPing();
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
    if (!xr_client->net_Ready)
    {
        return;
    }

    if (!HasBandwidth(client)
#ifdef DEBUG
        && !g_sv_SendUpdate
#endif
    )
    {
        return;
    }

    NET_Packet Packet;
    u16 PacketType = M_UPDATE;
    Packet.w_begin(PacketType);
    game->net_Export_Update(Packet, xr_client->ID, xr_client->ID);
    SendTo(xr_client->ID, Packet, net_flags(false, true));
}

void xrServer::MakeUpdatePackets()
{
    NET_Packet tmpPacket;
    u32 position;

    m_update_packets.clear();
    m_updator.begin_updates();

    xrS_entities::iterator I = entities.begin();
    xrS_entities::iterator E = entities.end();
    for (; I != E; ++I)
    {
        CSE_Abstract& Test = *(I->second);

        if (0 == Test.owner || !Test.net_Ready)
        {
            continue;
        }

        if (Test.s_flags.is(M_SPAWN_OBJECT_PHANTOM) || !Test.Net_Relevant())
        {
            continue;
        }

        tmpPacket.B.data.clear();

        // write specific data
        {
            tmpPacket << Test.ID;
            tmpPacket.w_chunk_open8(position);
            Test.UPDATE_Write(tmpPacket);
            if (g_pGamePersistent->GameType() == eGameIDFreeMP)
            {
                Test.SyncWrite(tmpPacket);
            }

            u32 ObjectSize = u32(tmpPacket.w_tell() - position) - sizeof(u8);
            tmpPacket.w_chunk_close8(position);

            if (ObjectSize == 0)
            {
                continue;
            }
#ifdef DEBUG
            if (g_Dump_Update_Write)
            {
                Msg("* %s : %d", Test.name(), ObjectSize);
            }
#endif
            UpdatePacket* NewPacket = &m_update_packets.emplace_back(UpdatePacket());
            NewPacket->Entity = I->second;
            NewPacket->Packet.B.data.resize(tmpPacket.B.data.size());
            std::memcpy(NewPacket->Packet.B.data.data(), tmpPacket.B.data.data(), tmpPacket.B.data.size());
        }
    }

    m_updator.end_updates(m_update_begin, m_update_end);
}

void xrServer::SendUpdatePacketsToAll()
{
    struct ClientExcluderPredicate
    {
        ClientID id_to_exclude;
        ClientExcluderPredicate(ClientID exclude)
            : id_to_exclude(exclude)
        {
        }
        bool operator()(IClient* client)
        {
            xrClientData* TempClient = static_cast<xrClientData*>(client);
            if (client->ID == id_to_exclude)
            {
                return false;
            }
            if (!client->flags.bConnected)
            {
                return false;
            }
            if (!TempClient->net_Accepted)
            {
                return false;
            }
            return true;
        }
    };

    struct SenderFunctor
    {
        xrServer* m_owner;
        u32 m_dwFlags;
        xr_vector<UpdatePacket>& m_packets;

        server_updates_compressor* m_updator;
        update_iterator_t m_update_begin;
        update_iterator_t m_update_end;

        SenderFunctor(xrServer* owner, xr_vector<UpdatePacket>& packets, server_updates_compressor* updator, u32 dwFlags)
            : m_owner(owner), m_packets(packets), m_updator(updator), m_dwFlags(dwFlags)
        {
        }
        void operator()(IClient* client)
        {
            auto I = m_packets.begin();
            auto E = m_packets.end();

            xrClientData* CL = static_cast<xrClientData*>(client);

            bool need_to_update_15 = Device.dwTimeGlobal - CL->m_last_update_time_15 >= u32(1000 / 15); // 15 per sec
            bool need_to_update_10 = Device.dwTimeGlobal - CL->m_last_update_time_10 >= u32(1000 / 10); // 10 per sec
            bool need_to_update_5 = Device.dwTimeGlobal - CL->m_last_update_time_5 >= u32(1000 / 5); // 5 per sec
            bool need_to_update_1 = Device.dwTimeGlobal - CL->m_last_update_time_1 >= u32(1000); // 1 per sec
            bool need_to_update_05 = Device.dwTimeGlobal - CL->m_last_update_time_05 >= u32(2000); // 1 per 2 sec

            constexpr float distance_30 = 30.f * 30.f;
            constexpr float distance_50 = 50.f * 50.f;
            constexpr float distance_60 = 60.f * 60.f;
            constexpr float distance_100 = 100.f * 100.f;
            constexpr float distance_200 = 200.f * 200.f;
            constexpr float distance_300 = 300.f * 300.f;

            // create big net packets & compress (if enabled)
            m_updator->begin_updates();
            for (; I != E; ++I)
            {
                CSE_Abstract* owner = CL->owner;
                if (!owner)
                {
                    continue;
                }

                CSE_Abstract* entity = I->Entity;
                NET_Packet& packet = I->Packet;

                float distance = 0.f;

                CSE_Abstract* parent = m_owner->ID_to_entity(entity->ID_Parent);

                bool has_parent = !!parent;
                if (!has_parent)
                {
                    distance = owner->Position().distance_to_sqr(entity->Position());
                }
                else
                {
                    distance = owner->Position().distance_to_sqr(parent->Position());
                }

                if (entity->cast_human_abstract() || entity->cast_monster_abstract())
                {
                    // MONSTERS AND HUMANS
                    // 0 - 50 : 30 per sec
                    // 50 - 100 : 15 per sec
                    // 100 - 200 : 10 per sec
                    // 200 - 300 : 5 per sec
                    // 300 and more : 1 per 2 sec

                    bool NeedUpdate = distance <= distance_50;
                    NeedUpdate = NeedUpdate || (need_to_update_15 && distance <= distance_100);
                    NeedUpdate = NeedUpdate || (need_to_update_10 && distance <= distance_200);
                    NeedUpdate = NeedUpdate || (need_to_update_5 && distance <= distance_300);
                    NeedUpdate = NeedUpdate || need_to_update_05;

                    if (NeedUpdate)
                    {
                        m_updator->write_update_for(entity->ID, packet);
                    }
                }
                else if (smart_cast<CSE_ActorMP*>(entity))
                {
                    // ACTORS
                    // 0 - 200 : 30 per second
                    // 200 - 300 : 10 per second
                    // 300 and more : 1 per sec

                    bool NeedUpdate = distance <= distance_200;
                    NeedUpdate = NeedUpdate || (need_to_update_10 && distance <= distance_300);
                    NeedUpdate = NeedUpdate || need_to_update_1;

                    if (NeedUpdate)
                    {
                        m_updator->write_update_for(entity->ID, packet);
                    }
                }
                else if (smart_cast<CSE_ALifeItemArtefact*>(entity))
                {
                    // ARTEFACTS
                    // 0 - 30 : 10 per second
                    // 30 - 60 : 5 per second
                    // 60 and more : 1 per 2 sec
                    bool NeedUpdate = need_to_update_10 && distance <= distance_30;
                    NeedUpdate = NeedUpdate || (need_to_update_5 && distance <= distance_60);
                    NeedUpdate = NeedUpdate || need_to_update_05;

                    if (NeedUpdate)
                    {
                        m_updator->write_update_for(entity->ID, packet);
                    }
                }
                else if (entity->cast_inventory_item())
                {
                    if (has_parent)
                    {
                        // Inventory items with parent
                        // 0 - 200 : 30 per second
                        // 200 - 300 : 10 per second
                        // 300 and more : 1 per sec

                        bool NeedUpdate = distance <= distance_200;
                        NeedUpdate = NeedUpdate || (need_to_update_10 && distance <= distance_300);
                        NeedUpdate = NeedUpdate || need_to_update_1;

                        if (NeedUpdate)
                        {
                            m_updator->write_update_for(entity->ID, packet);
                        }
                    }
                    else
                    {
                        m_updator->write_update_for(entity->ID, packet);
                    }
                }
                else
                {
                    m_updator->write_update_for(entity->ID, packet);
                }
            }

            CL->m_last_update_time_15 = need_to_update_15 ? Device.dwTimeGlobal : CL->m_last_update_time_15;
            CL->m_last_update_time_10 = need_to_update_10 ? Device.dwTimeGlobal : CL->m_last_update_time_10;
            CL->m_last_update_time_5 = need_to_update_5 ? Device.dwTimeGlobal : CL->m_last_update_time_5;
            CL->m_last_update_time_1 = need_to_update_1 ? Device.dwTimeGlobal : CL->m_last_update_time_1;
            CL->m_last_update_time_05 = need_to_update_05 ? Device.dwTimeGlobal : CL->m_last_update_time_05;

            m_updator->end_updates(m_update_begin, m_update_end);

            // send packets to client
            for (update_iterator_t i = m_update_begin; i != m_update_end; ++i)
            {
                NET_Packet& P = **i;
                if (P.B.data.size() > 2)
                {
                    m_owner->SendTo_LL(client->ID, P.B.data.data(), P.B.data.size(), m_dwFlags);
                }
            }
        }
    };

    if (GetServerClient() == nullptr)
    {
        return;
    }

    SenderFunctor temp_functor(this, m_update_packets, &m_updator, net_flags(false, true));
    net_players.ForFoundClientsDo(ClientExcluderPredicate(GetServerClient()->ID), temp_functor);
}

void xrServer::SendUpdatesToAll()
{
    if (IsGameTypeSingle())
    {
        return;
    }

    KickCheaters();


    // sending game_update
    xr_delegate<void(IClient*)> sendtofd;
    sendtofd.bind(this, &xrServer::SendGameUpdateTo);
    ForEachClientDoSender(sendtofd);

    if ((Device.dwTimeGlobal - m_last_update_time) >= u32(1000 / psNET_ServerUpdate))
    {
        MakeUpdatePackets();
        SendUpdatePacketsToAll();

#ifdef DEBUG
        g_sv_SendUpdate = 0;
#endif
        if (game->sv_force_sync)
        {
            Perform_game_export();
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

u32 g_sv_dwMaxClientPing = 2000;
u32 g_sv_time_for_ping_check = 15000; // 15 sec
u8 g_sv_maxPingWarningsCount = 5;

void xrServer::PerformCheckClientsForMaxPing()
{
    struct MaxPingClientDisconnector
    {
        xrServer* m_owner;
        MaxPingClientDisconnector(xrServer* owner)
            : m_owner(owner)
        {
        }
        void operator()(IClient* client)
        {
            xrClientData* Client = static_cast<xrClientData*>(client);
            game_PlayerState* ps = Client->ps;
            if (!ps)
            {
                return;
            }

            if (client == m_owner->GetServerClient())
            {
                return;
            }

            if (ps->ping > g_sv_dwMaxClientPing &&
                Client->m_ping_warn.m_dwLastMaxPingWarningTime + g_sv_time_for_ping_check < Device.dwTimeGlobal)
            {
                ++Client->m_ping_warn.m_maxPingWarnings;
                Client->m_ping_warn.m_dwLastMaxPingWarningTime = Device.dwTimeGlobal;

                if (Client->m_ping_warn.m_maxPingWarnings >= g_sv_maxPingWarningsCount)
                { // kick
                    string256 reason;
                    xr_strconcat(reason, g_pStringTable->translate("st_kicked_by_server").c_str());
                    Level().Server->DisconnectClient(Client, reason);
                }
                else
                { // send warning
                    NET_Packet P;
                    P.w_begin(M_CLIENT_WARN);
                    P.w_u8(1); // 1 means max-ping-warning
                    P.w_u16(ps->ping);
                    P.w_u8(Client->m_ping_warn.m_maxPingWarnings);
                    P.w_u8(g_sv_maxPingWarningsCount);
                    m_owner->SendTo(Client->ID, P, net_flags(false, true));
                }
            }
        }
    };
    MaxPingClientDisconnector temp_functor(this);
    ForEachClientDoSender(temp_functor);
}

void xrServer::Process_update(NET_Packet& P, ClientID sender)
{
    xrClientData* CL = ID_to_client(sender);
    if (CL == nullptr || !(CL->flags.bLocal || LocalClients.contains(sender.value())))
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
