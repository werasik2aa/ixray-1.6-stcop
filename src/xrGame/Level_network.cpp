#include "StdAfx.h"
#include "pch_script.h"
#include "Level.h"
#include "Level_Bullet_Manager.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "game_cl_base.h"
#include "PHCommander.h"
#include "NET_Queue.h"
#include "MainMenu.h"
#include "../xrCore/BackgroundLoad.h"
#include "../xrEngine/Engine.h"
#include "space_restriction_manager.h"
#include "ai_space.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "ScriptsSubsystems/StoryID/StoryIDManager.h"
#include "../xrScripts/script_engine.h"
#include "stalker_animation_data_storage.h"
#include "client_spawn_manager.h"
#include "seniority_hierarchy_holder.h"
#include "UIGameCustom.h"
#include "../xrEngine/string_table.h"
#include "file_transfer.h"
#include "ui/UIGameTutorial.h"
#include "ui/UIPdaWnd.h"
#include "Actor.h"
#include "holder_custom.h"
#include "Vehicles/Car/Car.h"
#include "map_manager.h"
#include "GametaskManager.h"
#include "relation_registry.h"
#include "ai/monsters/ai_monster_squad_manager.h"

#include "../xrPhysics/PhysicsCommon.h"

// lua to cpp

ENGINE_API bool g_dedicated_server;

const int max_objects_size_in_save = 8*1024;

void CLevel::UpdateSVCL()
{
    PROF_EVENT("CLevel::UpdateSVCL");
    if (!game_configured)
        return;

    u32 server_time = timeServer();
    const int update_rate = Server ? psNET_ServerUpdate : m_server_update_rate;
    if (update_rate <= 0) return;

    u32 update_interval = 10000 / update_rate;
    if (OnClient())
    {
        CActor* pActor = Actor();
        if (server_time - m_dwLastClientSendTime >= update_interval &&
            pActor && !pActor->getDestroy() && pActor->net_Relevant() && net_HasBandwidth())
        {
            m_dwLastClientSendTime = server_time;
            NET_Packet P;
            P.w_begin(M_CL_UPDATE_1OBJECT);
            P.w_object_id(pActor->ID());
            pActor->net_Export(P);
            Send(P, net_flags(false, false, false, true));

            CHolderCustom* vehicle = pActor->Holder();
            CGameObject* holder = vehicle ? vehicle->cast_game_object() : nullptr;
            CCar* car = vehicle ? vehicle->cast_car() : nullptr;
            if (holder && (!car || car->GetDriverID() == pActor->ID()))
            {
                NET_Packet P;
                P.w_begin(M_CL_UPDATE_1OBJECT);
                P.w_object_id(holder->ID());
                if (car)
                    P.w_object_id(pActor->ID());
                holder->net_Export(P);
                Send(P, net_flags(false, false, false, true));
            }
        }
        Flush_Send_Buffer();
        return;
    }

    if (!Server)
        return;

    IClient* host = Server->GetServerClient();
    if (!host)
        return;

    NET_Packet P;
    if (server_time - m_lastNetUpdate >= update_interval)
    {
        m_lastNetUpdate = server_time;
        bool has_guests = Server->GetClientsCount() > 1;
        if (has_guests && ai().get_alife() && EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
            CScriptStoryIDManager::GetInstance().net_Export(*Server, host->ID, true);

        const u32 count = Objects.o_count();
        for (u32 start = 0; start < count; )
        {
            P.w_begin(M_CL_UPDATE_OBJECTS);
            start = Objects.net_Export(P, start, count);

            if (P.w_tell() <= sizeof(u16))
                continue;

            u16 type;
            P.r_begin(type);
            Server->Process_update(P, host->ID);

            if (has_guests)
            {
                P.read_start();
                CompressPacket(P);
                Server->SendBroadcast(host->ID, P, net_flags(false, false, false, true));
            }
        }

        if (!has_guests)
            return;

        if (server_time - m_dwLastWeatherUpdateTime >= 1000)
        {
            m_dwLastWeatherUpdateTime = server_time;
            P.w_begin(M_GTIME_UPDATE);
            Server->game->net_Export_GameTime(P);
            Server->SendBroadcast(host->ID, P, net_flags(false, false, false, true));

            if (ai().get_alife())
            {
                P.w_begin(M_SV_MAP_LOCATIONS);
                if (MapManager().net_Export(P, true))
                    Server->SendBroadcast(host->ID, P, net_flags(true, true));

                P.w_begin(M_SV_GAME_TASKS);
                if (GameTaskManager()->net_Export(P, true))
                    Server->SendBroadcast(host->ID, P, net_flags(true, true));
            }
        }

        if (server_time - m_lastALifeUpdate >= 10000)
        {
            m_lastALifeUpdate = server_time;
            RELATION_REGISTRY::net_Export();
            if (ai().get_alife())
            {
                const auto& objects = ai().alife().objects().objects();
                const u32 count = objects.empty() ? 0 : u32(objects.rbegin()->first) + 1;
                for (u32 start = 0; start < count; )
                {
                    P.w_begin(M_SV_UPDATE_OBJECTS);
                    start = ai().alife().net_Export(P, start, count);

                    if (P.w_tell() <= sizeof(u16))
                        continue;

                    CompressPacket(P);
                    Server->SendBroadcast(host->ID, P, net_flags(false, false, false, true));
                }
            }
        }
    }
}

void CLevel::Objects_net_Load(NET_Packet& P)
{
    NET_Packet object_packet;
    while (!P.r_eof())
    {
        if (P.r_elapsed() < sizeof(u32))
            return;

        const u32 size = P.r_u32();
        if (size < sizeof(ALife::_OBJECT_ID) + sizeof(u16) || size > P.r_elapsed())
            return;

        const u32 chunk_end = P.r_tell() + size;
        const ALife::_OBJECT_ID ID = P.r_object_id();
        const u32 data_start = P.r_tell();
        const u16 client_data_size = P.r_u16();
        const u32 client_data_start = P.r_tell();
        P.r_seek(chunk_end);
        if (client_data_size > chunk_end - client_data_start)
            continue;

        if (Server)
        {
            CSE_Abstract* E = Server->ID_to_entity(ID);
            if (!E)
                continue;

            object_packet.construct(P.B.data.data() + data_start, chunk_end - data_start);
            object_packet.read_start();
            E->net_Ready = true;
            E->load(object_packet);
            if (!object_packet.r_eof())
                Msg("! load/save mismatch, object: '%s', remaining=%u", E->name_replace(), object_packet.r_elapsed());
            continue;
        }

        CGameObject* O = smart_cast<CGameObject*>(Objects.net_Find(ID));
        if (O && !O->getDestroy() && client_data_size)
        {
            IReader reader(P.B.data.data() + client_data_start, client_data_size);
            O->net_Load(reader);
        }
    }
}

void CLevel::SyncObjectState(CGameObject& object, bool compress)
{
    if (!Server || !OnServer() || object.getDestroy() || !Server->ID_to_entity(object.ID()))
        return;

    NET_Packet P;
    P.w_begin(M_SAVE_PACKET_OBJECTS);
    u32 position;
    P.w_chunk_open32(position);
    P.w_object_id(object.ID());
    object.net_Save(P);
    P.w_chunk_close32(position);

    u16 type;
    P.r_begin(type);
    Objects_net_Load(P);
    IClient* host = Server->GetServerClient();
    if (!host || Server->GetClientsCount() <= 1)
        return;

    if (compress)
        CompressPacket(P);
    Server->SendBroadcast(host->ID, P, net_flags(true, true));
}

u32 CLevel::Objects_net_Save(NET_Packet& P, u32 start)
{
    NET_Packet saved;
    for (; start < Objects.o_count(); ++start)
    {
        CGameObject* O = smart_cast<CGameObject*>(Objects.o_get_by_iterator(start));
        if (!O || O->getDestroy() || !O->net_SaveRelevant())
            continue;

        // Lua save markers use the packet cursor and assume an individual object.
        saved.write_start();
        O->net_Save(saved);

        u32 position;
        P.w_chunk_open32(position);
        P.w_object_id(O->ID());
        P.w(saved.B.data.data(), saved.w_tell());
        P.w_chunk_close32(position);
        if (P.w_tell() >= NET_PacketBatchSize)
            return start + 1;
    }
    return start;
}

void CLevel::Send(NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
    if (IsDemoPlay())
        return;

    if (Server)
    {
		Server->OnMessage(P, GetClientID());
		return;
    }

    IPureClient::Send(P, dwFlags, dwTimeout);
}

void CLevel::SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags)
{
    if (IsDemoPlay())
        return;

    if (!Server)
    {
        IPureClient::Send(P, dwFlags);
        return;
    }

    Server->SendBroadcast(exclude, P, dwFlags);
}

void CLevel::SendBroadcast(NET_Packet& P, u32 dwFlags)
{
    SendBroadcast(BroadcastCID, P, dwFlags);
}

void CLevel::net_Update()
{
    if (IsDemoPlay())
        return;

    if (game_configured)
    {
        Device.Statistic->netClient2.Begin();
        if (m_file_transfer)
        {
            m_file_transfer->update_transfer();
            m_file_transfer->stop_obsolete_receivers();
        }

        UpdateSVCL();

        Device.Statistic->netClient2.End();
    }

    if (Server && OnServer())
    {
        Device.Statistic->netServer.Begin();
        Server->Update();
        Device.Statistic->netServer.End();
    }
}

CNetworkProcessor::~CNetworkProcessor()
{
    xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());
    Device.seqFrameMT.Remove(this);
    Device.seqFrame.Remove(this);
}

void CNetworkProcessor::OnFrame()
{
    if (Owner != nullptr && !Device.Paused())
    {
        xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());
        Owner->net_Update();
    }
}
