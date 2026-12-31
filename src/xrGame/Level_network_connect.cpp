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

bool CLevel::Connect2Server(const char* options)
{
    connected_to_server = false;
    m_bConnectResultReceived = false;
    m_bConnectResult = true;
    m_sConnectResult.clear();
    m_connect_sync_started = false;
    const size_t now = CPU::GetTickCount();
    m_connect_deadline = now + ConnectionTimeOut;
    m_reconnect_retryable = m_reconnect_deadline != 0;

    if (IsDemoPlay())
    {
        m_game_description = {};
        xr_strcpy(m_game_description.map_name, game_sv_GameState::parse_level_name(m_demo_server_options).c_str());
        xr_strcpy(m_game_description.map_version, game_sv_GameState::parse_level_version(m_demo_server_options).c_str());
        net_Connected = EnmConnectionCompleted;
        net_Syncronised = true;
        net_Disconnected = false;
        m_bConnectResultReceived = true;
        return true;
    }

    if (!Server)
    {
        if (m_reconnect_deadline)
            m_connect_deadline = std::min(m_reconnect_deadline, now + 15000);

        const bool started = Connect(options);
        if (!started && m_sConnectResult.empty())
            m_reconnect_retryable = false;
        return started;
    }

    net_Connected = EnmConnectionCompleted;
    net_Syncronised = true;
    net_Disconnected = false;
    net_TimeDelta = 0;
    m_game_description = Server->m_game_description;
#ifdef XR_MP_BUILD
    m_bGameDescriptionRecieved = true;
#endif

    R_ASSERT(!Server->GetServerClient());
    ConnectionOptions client_options;
    ParseConnectionOptions(options, client_options);
    SClientConnectData client;
    client.clientID.set(1);
    xr_strcpy(client.name, client_options.user_name[0] ? client_options.user_name : "single_player");
    client.process_id = Platform::GetCurrentProcessId();
    Server->AttachClient(&client);
    ClientReceive();
    return m_bConnectResultReceived && m_bConnectResult;
}

void CLevel::OnConnectResult(NET_Packet& P)
{
    if (m_reconnect_deadline && net_Disconnected && !m_reconnect_retryable)
        return;

    const bool retry = m_reconnect_retryable;
    m_bConnectResultReceived = true;
    m_bConnectResult = false;
    m_reconnect_retryable = false;
    m_sConnectResult = "Invalid connection result";

    if (P.r_elapsed() < sizeof(u8))
        return;

    const u8 result = P.r_u8();
    if (result > eClientConnectRejected || !P.r_elapsed())
        return;
    const char* reason = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
    const char* reasonEnd = static_cast<const char*>(memchr(reason, 0, P.r_elapsed()));
    if (!reasonEnd || reasonEnd - reason >= 512)
        return;

    P.r_stringZ(m_sConnectResult);
    // Old demos used a boolean instead of a connect-result status.
    const bool legacy_demo = IsDemoPlay() && result == 1 && P.r_elapsed() >= sizeof(u32);
    if (result != eClientConnectAccepted && !legacy_demo)
    {
        if (!P.r_eof())
        {
            m_sConnectResult = "Invalid connection result";
            return;
        }
        m_reconnect_retryable = m_reconnect_deadline && result == eClientConnectLevelLoading;
        Msg("! [connect] Server rejected connection: %s", m_sConnectResult.c_str());
        if (result == eClientConnectMaxPlayers)
            OnSessionFull();
        else if (result == eClientConnectBanned)
            OnSessionTerminate("You are banned from this server");
        else if (!m_reconnect_retryable)
            OnConnectRejected();
        return;
    }

    if (P.r_elapsed() < sizeof(u32))
        return;

    ClientID clientId;
    P.r_clientID(clientId);
    if (!P.r_elapsed() || !memchr(P.B.data.data() + P.r_tell(), 0, P.r_elapsed()))
        return;

    shared_str server_options;
    P.r_stringZ(server_options);

    if (!IsDemoPlay() || P.r_elapsed() != 0)
    {
        if (P.r_elapsed() != sizeof(u32) + sizeof(u8))
        {
            m_sConnectResult = "Invalid engine network version";
            return;
        }
        const u32 version = P.r_u32();
        if (version != NET_ENGINE_VERSION && !(legacy_demo && (version == 0x41540004 || version == 0x41540005)))
        {
            m_sConnectResult = "Incompatible engine network version";
            Msg("! [connect] %s (expected %08x)", m_sConnectResult.c_str(), NET_ENGINE_VERSION);
            return;
        }

        m_server_update_rate = P.r_u8();
        if (m_server_update_rate > 100)
        {
            m_sConnectResult = "Invalid server update rate";
            return;
        }
    }

    if (retry && net_Disconnected)
    {
        m_reconnect_retryable = true;
        return;
    }

    if (OnClient() && !IsDemoPlay())
    {
        const char* options = server_options.c_str();
        const char* suffix = options ? strchr(options, '/') : nullptr;
        if (!suffix)
        {
            m_sConnectResult = "Invalid server game mode";
            return;
        }

        const char* mode = suffix + 1;
        const char* end = strchr(mode, '/');
        const size_t mode_length = end ? size_t(end - mode) : xr_strlen(mode);
        IGame_Persistent::params& params = g_pGamePersistent->m_game_params;
        if (!mode_length || mode_length >= sizeof(params.m_game_type))
        {
            m_sConnectResult = "Invalid server game mode";
            return;
        }

        if (!strncmp(suffix, "/single/alife/new", sizeof("/single/alife/new") - 1) &&
            (suffix[sizeof("/single/alife/new") - 1] == 0 || suffix[sizeof("/single/alife/new") - 1] == '/'))
        {
            const size_t length = size_t(suffix - options);
            string256 spawn_name;
            if (!length || length >= sizeof(spawn_name))
            {
                m_sConnectResult = "Invalid spawn name";
                return;
            }
            strncpy_s(spawn_name, options, length);
            string_path spawn_file;
            if (strchr(spawn_name, ':') || strchr(spawn_name, '\\') ||
                !xr_strcmp(spawn_name, ".") || !xr_strcmp(spawn_name, "..") ||
                !FS.exist(spawn_file, "$game_spawn$", spawn_name, ".spawn"))
            {
                m_sConnectResult = "The server's spawn file is missing or invalid";
                return;
            }

            params.parse_cmd_line(options);
            xr_strcpy(params.m_game_or_spawn, spawn_name);
        }
        else
            strncpy_s(params.m_game_type, mode, mode_length);

        g_pGamePersistent->UpdateGameType();
    }

    if (OnClient())
        m_caServerOptions = server_options;

    SetClientID(clientId);
    m_bConnectResult = true;
    m_reconnect_deadline = 0;
    m_reconnect_retry_at = 0;
    m_reconnect_retryable = false;
    Msg("* [connect] Received M_CLIENT_CONNECT_RESULT: accepted as client [%u]", clientId.value());

    if (IsDemoSave())
        StartSaveDemo(server_options);
}

void CLevel::OnInvalidHost()
{
    IPureClient::OnInvalidHost();
    if (m_reconnect_deadline && m_reconnect_retryable && CPU::GetTickCount() < m_reconnect_deadline)
    {
        m_sConnectResult = "Unable to reach host";
        return;
    }
    if (MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
        MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidHost);
}

void CLevel::OnInvalidPassword()
{
    IPureClient::OnInvalidPassword();
    m_reconnect_retryable = false;
    m_bConnectResult = false;
    m_sConnectResult = "Invalid password";
    MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidPassword);
}

void CLevel::OnSessionFull()
{
    IPureClient::OnSessionFull();
    m_reconnect_retryable = false;
    m_bConnectResult = false;
    m_sConnectResult = "Session full";
    if (MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
        MainMenu()->SetErrorDialog(CMainMenu::ErrSessionFull);
}

void CLevel::OnConnectRejected()
{
    IPureClient::OnConnectRejected();
    m_bConnectResult = false;
    if (!g_dedicated_server && MainMenu() && MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
        MainMenu()->SetErrorDialog(CMainMenu::ErrServerReject);
}
