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

void CLevel::ClientSend()
{
    if (IsGameTypeSingle() || OnClient())
    {
        if (!net_HasBandwidth()) return;
    }

    NET_Packet P;
    u32 start = 0;
    //----------- for E3 -----------------------------
//	if ()
    {
//		if (!(Game().local_player) || Game().local_player->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)) return;
        if (CurrentControlEntity())
        {
            CObject* pObj = CurrentControlEntity();

            if (CActor* act = pObj != nullptr ? pObj->cast_actor() : nullptr)
            {
                if (act->Holder() != nullptr)
                {
                    if (CObject* holder = act->Holder()->cast_game_object())
                    {
                        pObj = holder;
                    }
                }
            }

            if (!pObj->getDestroy() && pObj->net_Relevant())
            {
                P.w_begin(M_CL_UPDATE);

                P.w_object_id(pObj->ID());
                P.w_u32(0); //reserved place for client's ping

                pObj->net_Export(P);

                if (P.B.data.size()>9)
                {
                    if (!OnServer())
                    {
                        Send(P, net_flags(false));
                    }
                }
            }
        }
    }
    if (m_file_transfer)
    {
        m_file_transfer->update_transfer();
        m_file_transfer->stop_obsolete_receivers();
    }
    if (OnClient())
    {
        Flush_Send_Buffer();
        return;
    }
    //-------------------------------------------------
    while (true)
    {
        P.w_begin(M_UPDATE);
        start = Objects.net_Export(&P, start, max_objects_size);

        if (P.B.data.size()>2)
        {
            Device.Statistic->TEST3.Begin();
                Send(P, net_flags(false));
            Device.Statistic->TEST3.End();
        }else
            break;
    }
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

extern bool g_SV_Disable_Auth_Check;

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

    if (g_pGameLevel && Level().game && !IsGameTypeSingle() && !g_SV_Disable_Auth_Check) {
        // anti-cheat
        phTimefactor = 1.f;
    }
}

void CLevel::UpdateRemoteServer()
{
    xrServer* server = RemoteServerEndpoint();
    if (server == nullptr || server->GetOwnerLevel() == nullptr)
        return;
    server->GetOwnerLevel()->RunInContext(xr_make_delegate(server, &xrServer::Update));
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
        UpdateRemoteServer();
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

void CLevel::SendTo_LL(void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    if (!UseLocalTransport())
    {
        IPureClient::SendTo_LL(data, size, dwFlags, dwTimeout);
        return;
    }

    xrServer* server = RemoteServer != nullptr ? RemoteServer : Server;
    if (server != nullptr && server->ReceiveLocalPacket(RemoteClientID, data, size))
        return;
    Msg("! CLevel::SendTo_LL: the remote session is unavailable");
}
