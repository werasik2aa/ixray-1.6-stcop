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

const int ConnectionTimeOut = 60000; //1 min

bool CLevel::CreateConnection(ConnectionOptions& options)
{
    if (UseLocalTransport())
        return false;

    if (Server)
    {
        xr_strcpy(options.server_name, "127.0.0.1");
        options.server_port = Server->GetPort();
    }
    return NetworkClient::CreateConnection(options);
}

bool CLevel::Connect2Server(const char* options)
{
    NET_Packet P;
    m_bConnectResultReceived = false ;
    m_bConnectResult = true ;

    const bool localHost = LevelDesc.RemoteTransport && OnServer();
    if (!Connect(options)) return false;
    //---------------------------------------------------------------------------
    if (UseDirectConnection() || localHost)
    {
        m_bConnectResultReceived = true;
    }
    else
    {
        size_t EndTime = CPU::GetTickCount() + (LevelDesc.RemoteTransport ? 5000 : ConnectionTimeOut);
        while (!HasSessionName())
        {
            if (Server)
                Server->ReceivePackets();
            ReceivePackets();
            Sleep(5);
            size_t CurTime = CPU::GetTickCount();
            if (CurTime > EndTime || net_isFails_Connect())
            {
                OnConnectRejected();
                Disconnect();
                return false;
            }
        }

        EndTime = CPU::GetTickCount() + (LevelDesc.RemoteTransport ? 5000 : ConnectionTimeOut);
        while (!m_bConnectResultReceived)
        {
            ClientReceive();
            if (LevelDesc.RemoteTransport)
                Flush_Send_Buffer();
            Sleep(5);
            if (Server) Server->Update();

            size_t CurTime = CPU::GetTickCount();
            if (CurTime > EndTime)
            {
                m_sConnectResult = "Connection timed out";
                OnConnectRejected();
                Disconnect();
                return false;
            }

            if (net_isFails_Connect())
            {
                OnConnectRejected();
                Disconnect();
                return false;
            }
        }
    }

    Msg("%c client : connection %s - <%s>", m_bConnectResult ?'*':'!', m_bConnectResult ? "accepted" : "rejected", m_sConnectResult.c_str());
    if (!m_bConnectResult)
    {
        Disconnect();
        if (Server)
        {
            Server->Disconnect();
            xr_delete(Server);
        }
        OnConnectRejected();
        return false ;
    }


    if (UseDirectConnection() || LevelDesc.RemoteTransport)
        net_Syncronised = true;
    else if (!net_Syncronize())
    {
        OnConnectRejected();
        Disconnect();
        return false;
    }

    const size_t syncDeadline = CPU::GetTickCount() + 5000;
    while (!net_IsSyncronised())
    {
        if (Server) Server->Update();
        ReceivePackets();
        if (net_Disconnected || CPU::GetTickCount() >= syncDeadline)
        {
            OnConnectRejected();
            Disconnect();
            return false;
        }
        Sleep(1);
    }

    return true;
}

void CLevel::OnConnectResult(NET_Packet& P)
{
    m_bConnectResultReceived = true;
    m_bConnectResult = false;
    m_sConnectResult = "Invalid connection result";

    if (P.r_elapsed() < sizeof(u8))
        return;

    const bool accepted = P.r_u8() != 0;
    const auto reason = P.B.data.begin() + P.r_tell();
    const auto reasonEnd = std::find(reason, P.B.data.end(), 0);
    if (reasonEnd == P.B.data.end() || reasonEnd - reason >= 512)
        return;

    P.r_stringZ(m_sConnectResult);
    if (!accepted)
        return;

    if (P.r_elapsed() < sizeof(u32))
        return;

    ClientID clientId;
    P.r_clientID(clientId);
    const auto options = P.B.data.begin() + P.r_tell();
    if (std::find(options, P.B.data.end(), 0) == P.B.data.end())
        return;

    shared_str server_options;
    P.r_stringZ(server_options);

    if (LevelDesc.RemoteTransport)
        RemoteClientID = clientId;
    SetClientID(clientId);
    m_bConnectResult = true;

    if (OnClient() && !UseLocalTransport() && !IsDemoPlay())
    {
        const char* options = server_options.c_str();
        const char* suffix = options ? strchr(options, '/') : nullptr;
        if (suffix && !xr_strcmp(suffix, "/single/alife/new"))
        {
            const size_t length = size_t(suffix - options);
            string256 spawn_name;
            if (!length || length >= sizeof(spawn_name))
            {
                m_bConnectResult = false;
                m_sConnectResult = "Invalid spawn name";
                return;
            }
            strncpy_s(spawn_name, options, length);
            string_path spawn_file;
            if (strchr(spawn_name, ':') || strchr(spawn_name, '\\') ||
                !xr_strcmp(spawn_name, ".") || !xr_strcmp(spawn_name, "..") ||
                !FS.exist(spawn_file, "$game_spawn$", spawn_name, ".spawn"))
            {
                m_bConnectResult = false;
                m_sConnectResult = "The server's spawn file is missing or invalid";
                return;
            }

            g_pGamePersistent->m_game_params.parse_cmd_line(options);
            xr_strcpy(g_pGamePersistent->m_game_params.m_game_or_spawn, spawn_name);
            g_pGamePersistent->UpdateGameType();
        }
    }

    if (IsDemoSave())
        StartSaveDemo(server_options);
}

void CLevel::OnInvalidHost()
{
    IPureClient::OnInvalidHost();
    if (MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
        MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidHost);
}

void CLevel::OnInvalidPassword()
{
    IPureClient::OnInvalidPassword();
    MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidPassword);
}

void CLevel::OnSessionFull()
{
    IPureClient::OnSessionFull();
    if (MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
        MainMenu()->SetErrorDialog(CMainMenu::ErrSessionFull);
}

void CLevel::OnConnectRejected()
{
    IPureClient::OnConnectRejected();

//	if (MainMenu()->GetErrorDialogType() != CMainMenu::ErrNoError)
//		MainMenu()->SetErrorDialog(CMainMenu::ErrServerReject);
}
