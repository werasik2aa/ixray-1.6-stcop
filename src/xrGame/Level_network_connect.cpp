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

bool CLevel::CreateConnection(ClientConnectionOptions& options)
{
    if (!UseLocalTransport())
    {
        return NetworkClient::CreateConnection(options);
    }

    xrServer* server = RemoteServerEndpoint();
    if (server == nullptr || !server->AcceptLocalClient(this, options, RemoteClientID))
        return false;

    m_game_description = server->m_game_description;
    SetClientID(RemoteClientID);
    net_Connected = EnmConnectionCompleted;
    return true;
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
            UpdateRemoteServer();

            size_t CurTime = CPU::GetTickCount();
            if (CurTime > EndTime)
            {
                NET_Packet P;
                P.write_start();
                P.r_pos = 0;

                P.w_u8(0);
                P.w_u8(0);
                P.w_stringZ("Data verification failed. Cheater?");
                ClientID clientId(0);
                P.w_clientID(clientId);
                P.w_u8(0);
                P.w_stringZ(m_caServerOptions);

                OnConnectResult(&P);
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
        UpdateRemoteServer();
        ReceivePackets();
        if (net_Disconnected || CPU::GetTickCount() >= syncDeadline)
        {
            OnConnectRejected();
            Disconnect();
            return false;
        }
        Sleep(1);
    }

    //---------------------------------------------------------------------------
    //P.w_begin	(M_CLIENT_REQUEST_CONNECTION_DATA);
    //Send		(P, net_flags(true, true, true, true));
    //---------------------------------------------------------------------------
    return true;
}

void CLevel::OnBuildVersionChallenge()
{
    NET_Packet P;
    P.w_begin(M_CL_AUTH);
#ifdef USE_DEBUG_AUTH
    u64 auth = MP_DEBUG_AUTH;
    Msg("* Sending auth value ...");
#else
    u64 auth = FS.auth_get();
#endif //#ifdef DEBUG
    P.w_u64(auth);
    Send(P, net_flags(true, true, true, true));
}

void CLevel::OnConnectResult(NET_Packet* P)
{
    // multiple results can be sent during connection they should be "AND-ed"
    m_bConnectResultReceived = true;
    u8 result = P->r_u8();
    u8 res1 = P->r_u8();
    string512 ResultStr;
    P->r_stringZ_s(ResultStr);
    ClientID tmp_client_id;
    P->r_clientID(tmp_client_id);
    if (LevelDesc.RemoteTransport)
    {
        RemoteClientID = tmp_client_id;
    }
    SetClientID(tmp_client_id);
    if (!result)
    {
        m_bConnectResult = false ;
        switch (res1)
        {
        case ecr_data_verification_failed: //Standart error
            {
                if (strstr(ResultStr, "Data verification failed. Cheater?"))
                    MainMenu()->SetErrorDialog(CMainMenu::ErrDifferentVersion);
            }break;
        case ecr_password_verification_failed: //login+password
            {
                MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidPassword);
            }break;
        case ecr_have_been_banned:
            {
                if (!xr_strlen(ResultStr))
                {
                    MainMenu()->OnSessionTerminate(
                        g_pStringTable->translate("st_you_have_been_banned").c_str()
                    );
                } else
                {
                    MainMenu()->OnSessionTerminate(
                        g_pStringTable->translate(ResultStr).c_str()
                    );
                }
            }break;
        case ecr_profile_error:
            {
                if (!xr_strlen(ResultStr))
                {
                    MainMenu()->OnSessionTerminate(
                        g_pStringTable->translate("st_profile_error").c_str()
                    );
                } else
                {
                    MainMenu()->OnSessionTerminate(
                        g_pStringTable->translate(ResultStr).c_str()
                    );
                }
            }
        }
    }
    m_sConnectResult = ResultStr;
    if (IsDemoSave() && result)
    {
        P->r_u8(); //server client or not
        shared_str server_options;
        P->r_stringZ(server_options);
        StartSaveDemo(server_options);
    }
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

void CLevel::net_OnChangeSelfName(NET_Packet* P)
{
    if (!P) return;
    string64 NewName ;
    P->r_stringZ(NewName) ;
    if (!strstr(*m_caClientOptions, "/name="))
    {
        string1024 tmpstr;
        xr_strcpy(tmpstr, *m_caClientOptions);
        xr_strcat(tmpstr, "/name=");
        xr_strcat(tmpstr, NewName);
        m_caClientOptions = tmpstr;
    }
    else
    {
        string1024 tmpstr;
        xr_strcpy(tmpstr, *m_caClientOptions);
        *(strstr(tmpstr, "name=")+5) = 0;
        xr_strcat(tmpstr, NewName);
        const char* ptmp = strstr(strstr(*m_caClientOptions, "name="), "/");
        if (ptmp)
            xr_strcat(tmpstr, ptmp);
        m_caClientOptions = tmpstr;
    }
}
