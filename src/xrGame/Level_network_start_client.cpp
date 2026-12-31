#include "StdAfx.h"
//#include "PHdynamicdata.h"
//#include "Physics.h"
#include "Level.h"
#include "../xrCore/stream_reader.h"
#include "xrServer.h"
#include "../xrEngine/x_ray.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrCore/BackgroundLoad.h"

#include "ai_space.h"
#include "player_hud.h"
#include "../xrCore/IniReadAhead.h"
#include "game_cl_base.h"
#include "NET_Queue.h"
#include "file_transfer.h"
#include "HUDManager.h"

#include "../xrPhysics/IPHWorld.h"


#include "PHCommander.h"
#include "physics_game.h"

bool CLevel::net_Start_client(const char* options)
{
    return false;
}
#include "../xrEngine/string_table.h"
bool CLevel::net_start_client_connect()
{
    PROF_EVENT("CLevel::net_start_client_connect");
    if (!LevelDesc.Parallel)
        pApp->LoadBegin();
    g_pGamePersistent->SetLoadStageTitle("st_client_connecting_to");
    g_pGamePersistent->LoadTitle();

    if (!Server && !IsDemoPlay() && m_caClientOptions.c_str())
    {
        xr_string options = m_caClientOptions.c_str();
        constexpr size_t option_size = sizeof("/reconnect") - 1;
        for (size_t pos = options.find("/reconnect"); pos != xr_string::npos;)
        {
            if (pos + option_size == options.size() || options[pos + option_size] == '/')
            {
                options.erase(pos, option_size);
                m_reconnect_deadline = CPU::GetTickCount() + 120000;
                pos = options.find("/reconnect", pos);
            }
            else
                pos = options.find("/reconnect", pos + option_size);
        }
        if (m_reconnect_deadline)
            m_caClientOptions = options.c_str();
    }

    if (!Connect2Server(*m_caClientOptions))
        m_bConnectResult = false;

    return true;
}

bool CLevel::net_start_client_wait_connection()
{
    PROF_EVENT("CLevel::net_start_client_wait_connection");
    if (m_reconnect_retry_at)
    {
        if (CPU::GetTickCount() < m_reconnect_retry_at)
            return false;

        m_reconnect_retry_at = 0;
        if (CPU::GetTickCount() < m_reconnect_deadline)
        {
            if (!Connect2Server(*m_caClientOptions))
                m_bConnectResult = false;
        }
        else
            m_bConnectResult = false;
    }

    if (m_bConnectResult)
    {
        ClientReceive();

        if (OnClient() && !IsDemoPlay() && HasSessionName() && m_bConnectResultReceived && net_isCompleted_Connect() &&
            !m_connect_sync_started && m_bConnectResult)
        {
            m_connect_sync_started = true;
            m_connect_deadline = CPU::GetTickCount() + 5000;
            if (!net_Syncronize())
                m_bConnectResult = false;
        }

        if (m_bConnectResult && m_bConnectResultReceived &&
            (Server || IsDemoPlay() || HasSessionName()) && net_isCompleted_Connect() && net_IsSyncronised())
        {
            connected_to_server = true;
            return true;
        }

        if (m_bConnectResult && !net_Disconnected && !net_isFails_Connect() &&
            CPU::GetTickCount() < m_connect_deadline)
            return false;
    }

    const size_t now = CPU::GetTickCount();
    if (now >= m_connect_deadline && !m_bConnectResultReceived && m_sConnectResult.empty())
        m_sConnectResult = "Connection timed out";

    if (m_reconnect_deadline && m_reconnect_retryable && now < m_reconnect_deadline)
    {
        Disconnect();
        StartProcessQueue();
        while (net_msg_Retreive())
            net_msg_Release();
        EndProcessQueue();
        m_reconnect_retry_at = std::min(m_reconnect_deadline, now + 2000);
        Msg("* [connect] Reconnecting to host in %zu ms", m_reconnect_retry_at - now);
        return false;
    }

    const bool reconnect_timeout = m_reconnect_deadline && m_reconnect_retryable && now >= m_reconnect_deadline;
    m_reconnect_deadline = 0;
    m_reconnect_retry_at = 0;
    m_reconnect_retryable = false;
    if (reconnect_timeout)
    {
        m_sConnectResult = "Reconnect timed out";
        OnInvalidHost();
    }
    Msg("! Connection failed: %s", m_sConnectResult.c_str());
    OnConnectRejected();
    Disconnect();
    net_start_result_total = false;
    return true;
}

void rescan_mp_archives()
{
    if (!FS.path_exist("$game_arch_mp$"))
        return;
    FS_Path* mp_archs_path = FS.get_path("$game_arch_mp$");
    FS.rescan_path(mp_archs_path->m_Path,
        mp_archs_path->m_Flags.is(FS_Path::flRecurse)
    );
}

bool CLevel::net_start_client_load_level()
{
    PROF_EVENT("CLevel::net_start_client_load_level");
    if (connected_to_server)
    {
        const char* level_name = get_net_DescriptionData().map_name;
        const char* level_ver = get_net_DescriptionData().map_version;
        const char* download_url = get_net_DescriptionData().download_url;
        if (IsGameTypeSingle())
            g_pGamePersistent->RequestLearnedModels(level_name);
        else if (OnClient())
            rescan_mp_archives();
        // Determine internal level-ID
        int level_id = pApp->Level_ID(level_name, level_ver, true);
        if (level_id == -1)
        {
            Disconnect();

            connected_to_server = false;
            Msg("! Level (name:%s), (version:%s), not found, try to download from:%s",
                level_name, level_ver, download_url);
            map_data.m_name = level_name;
            map_data.m_map_version = level_ver;
            map_data.m_map_download_url = download_url;
            map_data.m_map_loaded = false;
            net_start_result_total = false;
            return true;
        }
#ifdef DEBUG
        Msg("--- net_start_client_load_level: level_id [%d], level_name[%s], level_version[%s]", level_id, level_name, level_ver);
#endif // #ifdef DEBUG
        map_data.m_name = level_name;
        map_data.m_map_version = level_ver;
        map_data.m_map_download_url = download_url;
        map_data.m_map_loaded = true;

        deny_m_spawn = false;
        // Load level
        extern void WaitLevelLoad();
        WaitLevelLoad();
        if (!Load(level_id))
        {
            Msg("! net_start_client_load_level: level load failed for '%s'", level_name);
            map_data.m_map_loaded = false;
            connected_to_server = false;
            net_start_result_total = false;
            Disconnect();
            return true;
        }
    }
    return true;
}

bool CLevel::net_start_client_create_physics()
{
    PROF_EVENT("CLevel::net_start_client_create_physics");
    if (connected_to_server)
    {
        // Begin spawn
        if (!LevelDesc.Parallel)
            g_pGamePersistent->LoadTitle();

        // Send physics to single or multithreaded mode
        if (HasLevelResource(ELevelResource::PhysicsWorld))
        {
            SetResourceState(ELevelResource::PhysicsWorld, InitializePhysicsWorld() ? EResourceState::Ready : EResourceState::Missing);
        }
        else
        {
            SetResourceState(ELevelResource::PhysicsWorld, EResourceState::NotLoaded);
        }

        if (net_Disconnected)
        {
            connected_to_server = false;
            net_start_result_total = false;
            Disconnect();
        }
    }
    return true;
}



bool CLevel::synchronize_client()
{
    if (!player_state_sent)
    {
        player_state_sent = true;
        m_connect_deadline = CPU::GetTickCount() + 60000;
        SendPlayerState();
        Flush_Send_Buffer();
    }

    ClientReceive();
    if (Server)
        Server->Update();

    if (net_Disconnected || (!game_configured && (IsDemoPlayFinished() || CPU::GetTickCount() >= m_connect_deadline)))
    {
        Msg("! [connect] Initial synchronization %s", net_Disconnected ? "disconnected" : "timed out");
        connected_to_server = false;
        net_start_result_total = false;
        return true;
    }

    if (!game_configured)
        return false;

    deny_m_spawn = false;

    // Start frame networking only after initial game configuration.
    // Parallel sessions pump the network themselves.
    if (!LevelDesc.Parallel)
    {
        Device.seqFrameMT.Remove(&NetworkProcessor);
        Device.seqFrame.Remove(&NetworkProcessor);
        if (psDeviceFlags.test(mtNetwork))
        {
            Device.seqFrameMT.Add(&NetworkProcessor, REG_PRIORITY_HIGH + 2);
        }
        else
        {
            Device.seqFrame.Add(&NetworkProcessor, REG_PRIORITY_LOW - 2);
        }
    }
    return true;
}

void CLevel::SendPlayerState()
{
    if (IsDemoPlay())
        return;

    if (Server)
    {
        xrClientData* client = static_cast<xrClientData*>(Server->GetServerClient());
        R_ASSERT(client && client->ps);
        client->ps->m_online_time = timeServer();
        client->ps->DeathTime = Device.dwTimeGlobal;
        Msg("* [connect] Host initializes local player state [%u]", client->ID.value());
        Server->OnCL_Connected(client);
        return;
    }

	// The transport already supplied the player profile; request initial game state.
    NET_Packet NP;
    NP.w_begin(M_CREATE_PLAYER_STATE);
    Msg("* [connect] Client [%u] sends M_CREATE_PLAYER_STATE (%u bytes)", GetClientID().value(), NP.w_tell());
    Send(NP, net_flags(true, true, true, true));
}

bool CLevel::net_start_client_send_player_data()
{
    PROF_EVENT("CLevel::net_start_client_send_player_data");
    if (!LevelDesc.Parallel)
    {
        BackgroundLoad::SetStage(EBackgroundLoadStage::FinishLoading);
        if (g_player_hud)
            g_player_hud->FinishDefaultLoad();
        g_pGamePersistent->ObjectPool.FinishPrefetch();
    }

    if (connected_to_server)
    {
        if (!g_dedicated_server)
        {
            if (!LevelDesc.Parallel)
            {
                g_pGamePersistent->SetLoadStageTitle("st_loading_textures");
                g_pGamePersistent->LoadTitle();
            }
            // Deferred upload finalizes asynchronously loaded models/textures;
            // required in every session or spawned objects may lack visuals.
            Device.m_pRender->DeferredLoad(false);
            Device.m_pRender->ResourcesDeferredUpload();
        }

        deny_m_spawn = true;
        player_state_sent = true;
        if (IsDemoPlay())
            StartPlayDemo();
        else
        {
            SendPlayerState();
            Flush_Send_Buffer();
        }
        m_connect_deadline = CPU::GetTickCount() + 60000;
    }

    return true;
}

bool CLevel::net_start_client_finish()
{
    PROF_EVENT("CLevel::net_start_client_finish");
    if (connected_to_server)
    {
        if (!synchronize_client())
            return false;

        if (!game_configured)
        {
            Disconnect();
            if (!LevelDesc.Parallel)
                pApp->LoadEnd();
            return true;
        }

        if (!g_dedicated_server && g_hud && LevelDesc.Resources.test(u32(ELevelResource::Hud)))
        {
            PROF_EVENT("client6: HUD");
            g_hud->Load();
            g_hud->OnConnected();
        }

        if (game)
        {
            if (!g_dedicated_server)
            {
                PROF_EVENT("client6: game OnConnected");
                game->OnConnected();
            }

            if (!IsGameTypeSingle() && !IsDemoPlay())
            {
                m_file_transfer = new file_transfer::client_site();
            }
        }

        if (!LevelDesc.Parallel)
        {
            PROF_EVENT("client6: load title");
            g_pGamePersistent->SetLoadStageTitle("st_client_synchronising");
            pApp->LoadForceFinish();
            g_pGamePersistent->LoadTitle();
            Device.PreCache(60, true, true);
        }
    }

    net_start_result_total = connected_to_server;
    if (net_start_result_total && game_configured)
        ProcessGameEvents(false);

    if (!LevelDesc.Parallel)
    {
        PROF_EVENT("client6: LoadEnd");
        pApp->LoadEnd();
    }

    return true;
}
