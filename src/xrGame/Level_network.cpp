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
#include "ai/monsters/ai_monster_squad_manager.h"

#include "../xrPhysics/PhysicsCommon.h"

// lua to cpp

ENGINE_API bool g_dedicated_server;

const int max_objects_size = 2*1024;
const int max_objects_size_in_save = 8*1024;

void CLevel::ClientSend(bool force)
{
    if (OnClient())
    {
        if (!net_HasBandwidth())
            return;

        CObject* object = CurrentControlEntity();
        const bool coop = IsGameTypeSingle() && !UseLocalTransport();
        if (object && !coop)
        {
            if (CActor* actor = object->cast_actor())
                if (actor->Holder())
                    if (CObject* holder = actor->Holder()->cast_game_object())
                        object = holder;
        }

        if (object && !object->getDestroy() && object->net_Relevant())
        {
            NET_Packet P;
            P.w_begin(coop ? M_CL_UPDATE_1OBJECT : M_CL_UPDATE);
            P.w_object_id(object->ID());
            if (!coop)
                P.w_u32(0); // legacy ping slot

            const u32 payload = P.w_tell();
            object->net_Export(P);
            if (P.w_tell() > payload)
                Send(P, net_flags(false, false, false, true));
        }

        if (m_file_transfer)
        {
            m_file_transfer->update_transfer();
            m_file_transfer->stop_obsolete_receivers();
        }

        Flush_Send_Buffer();
        return;
    }

    if (!Server)
        return;

    IClient* host = Server->GetServerClient();
    const bool coop = IsGameTypeSingle() && !UseDirectConnection() && !UseLocalTransport();
    const u32 now = timeServer();
    const bool due = psNET_ServerUpdate > 0 && now - m_lastCoopUpdate >= u32(1000 / psNET_ServerUpdate);
    if (!force && IsGameTypeSingle() && (coop ? !due : !net_HasBandwidth()))
        return;

    if (coop && due)
        m_lastCoopUpdate = now;
    const bool broadcast = coop && due && host && game_configured && Server->GetClientsCount() > 1;

    // Keep the host's live CSE state current, including explicit save and level-change calls.
    NET_Packet P;
    const u32 count = Objects.o_count();
    for (u32 start = 0; start < count;)
    {
        P.w_begin(M_UPDATE);
        start = Objects.net_Export(&P, start, max_objects_size);
        if (P.w_tell() <= sizeof(u16))
            continue;

        if (coop && host)
            Server->OnMessageSync(P, host->ID);
        else
            Send(P, net_flags(false));

        if (broadcast)
        {
            const u16 message = M_UPDATE_OBJECTS;
            P.w_seek(0, &message, sizeof(message));
            CompressPacket(P);
            Server->SendBroadcast(host->ID, P, net_flags(false, false, false, true));
        }
    }

    if (m_file_transfer)
    {
        m_file_transfer->update_transfer();
        m_file_transfer->stop_obsolete_receivers();
    }

    if (!broadcast || !ai().get_alife())
        return;

    if (m_nextALifeObject == ALife::INVALID_OBJECT_ID)
    {
        if (now - m_lastALifeUpdate < 10000)
            return;
        m_lastALifeUpdate = now;
        m_nextALifeObject = 0;
    }

    CALifeSimulator& alife = ai().alife();
    const auto& registry = alife.objects().objects();
    const u32 end = registry.empty() ? 0 : registry.rbegin()->first + 1;
    if (m_nextALifeObject < end)
    {
        P.w_begin(M_SV_UPDATE_OBJECTS);
        m_nextALifeObject = alife.net_Export(P, m_nextALifeObject, end);
        if (P.w_tell() > sizeof(u16))
        {
            CompressPacket(P);
            Server->SendBroadcast(host->ID, P, net_flags(false, false, false, true));
        }
    }

    if (m_nextALifeObject >= end)
        m_nextALifeObject = ALife::INVALID_OBJECT_ID;
}

void CLevel::ClientSave()
{
    ProcessPostponed(false);
    u32 Iter = 0;
    u32 ChunkID = 0;

    while (Iter < Objects.o_count())
    {
        NET_Packet Packet;

        Packet.w_begin(M_SAVE_PACKET);
        CObject* O = Objects.o_get_by_iterator(Iter);
        Iter++;
        if (!O || O->getDestroy())
            continue;

        CGameObject* GO = O->cast_game_object();
        if (!GO || !GO->net_SaveRelevant())
            continue;

        Packet.w_object_id(GO->ID());
        Packet.w_chunk_open16(ChunkID);
        GO->net_Save(Packet);
        Packet.w_chunk_close16(ChunkID);

        if (Packet.B.data.size() > 2)
        {
            Send(Packet, net_flags(false));
        }
    }
}

void CLevel::Send(NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
    if (IsDemoPlayStarted() || IsDemoPlayFinished()) return;
    // optimize the case when server located in our memory

    if (UseDirectConnection())
    {
        ClientID _clid;
        _clid.set(1);
        Server->OnMessage(P, _clid);
    }
    else if (Server && game_configured && OnServer())
    {
        Server->OnMessageSync(P, LevelDesc.RemoteTransport ? RemoteClientID : Game().local_svdpnid);
    }
    else
    {
        IPureClient::Send(P, dwFlags, dwTimeout);
    }

    if (g_pGameLevel && Level().game && !IsGameTypeSingle()) {
        // anti-cheat
        phTimefactor = 1.f;
    }
}

void CLevel::net_Update()
{
    if (game_configured){
        // If we have enought bandwidth - replicate client data on to server
        Device.Statistic->netClient2.Begin();
        ClientSend();
        Device.Statistic->netClient2.End();
    }
    // If server - perform server-update
    if (Server && OnServer()) {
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
