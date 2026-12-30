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

    connected_to_server = false;
    m_bConnectResultReceived = false;
    m_bConnectResult = true;
    m_sConnectResult.clear();
    m_connect_sync_started = false;
    m_connect_deadline = CPU::GetTickCount() + 60000;

    if (UseLocalTransport())
    {
        m_bConnectResult = false;
        net_start_result_total = false;
        return true;
    }

    if (Server && UseDirectConnection() && !Server->ID_to_client(ClientID(1)))
    {
        SClientConnectData client;
        client.clientID.set(1);
        xr_strcpy(client.name, "single_player");
        client.process_id = Platform::GetCurrentProcessId();
        Server->AttachClient(&client);
    }

    if (!Connect(*m_caClientOptions))
    {
        m_bConnectResult = false;
        net_start_result_total = false;
    }

    return true;
}

bool CLevel::net_start_client_wait_connection()
{
    PROF_EVENT("CLevel::net_start_client_wait_connection");
    if (m_bConnectResult)
    {
        ReceivePackets();
        if (Server) Server->Update();
        ClientReceive();

        const bool local = UseDirectConnection();
        if (local)
            net_Syncronised = true;
        else if (HasSessionName() && m_bConnectResultReceived && net_isCompleted_Connect() &&
            !m_connect_sync_started && m_bConnectResult)
        {
            m_connect_sync_started = true;
            m_connect_deadline = CPU::GetTickCount() + 5000;
            if (!net_Syncronize())
                m_bConnectResult = false;
        }

        if (m_bConnectResult && m_bConnectResultReceived &&
            (local || (HasSessionName() && net_isCompleted_Connect() && net_IsSyncronised())))
        {
            connected_to_server = true;
            return true;
        }

        if (m_bConnectResult && !net_Disconnected && !net_isFails_Connect() &&
            CPU::GetTickCount() < m_connect_deadline)
            return false;
    }

    Msg("! Connection failed: %s", m_sConnectResult.c_str());
    OnConnectRejected();
    Disconnect();
    net_start_result_total = false;
    return true;
}

void rescan_mp_archives()
{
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
        const char* level_name = nullptr;
        const char* level_ver = nullptr;
        const char* download_url = nullptr;

        if (UseDirectConnection()) //single
        {
            shared_str const & server_options = Server->GetConnectOptions();
            level_name = name().c_str();//Server->level_name		(server_options).c_str();
            level_ver = Server->level_version(server_options).c_str(); //1.0
            g_pGamePersistent->RequestLearnedModels(level_name);
        } else //multiplayer
        {
            level_name = get_net_DescriptionData().map_name;
            level_ver = get_net_DescriptionData().map_version;
            download_url = get_net_DescriptionData().download_url;
            if (IsGameTypeSingle())
                g_pGamePersistent->RequestLearnedModels(level_name);
            else
                rescan_mp_archives();
        }
        // Determine internal level-ID
        int level_id = pApp->Level_ID(level_name, level_ver, true);
        if (level_id==-1)
        {
            Disconnect();

            connected_to_server = false;
            Msg("! Level (name:%s), (version:%s), not found, try to download from:%s",
                level_name, level_ver, download_url);
            map_data.m_name = level_name;
            map_data.m_map_version = level_ver;
            map_data.m_map_download_url = download_url;
            map_data.m_map_loaded = false;
            return false;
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
            net_start_result_total = false;
            return true;
        }
        map_data.m_level_geom_crc32 = 0;
        if (!IsGameTypeSingle() && HasLevelResource(ELevelResource::RenderScene))
            CalculateLevelCrc32();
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

        // Send network to single or multithreaded mode
        // *note: release version always has "mt_*" enabled
        // (parallel sessions are pumped by their owner instead)
        if (!LevelDesc.Parallel)
        {
            Device.seqFrameMT.Remove(&NetworkProcessor);
            Device.seqFrame.Remove(&NetworkProcessor);
            if (psDeviceFlags.test(mtNetwork)) Device.seqFrameMT.Add(&NetworkProcessor, REG_PRIORITY_HIGH + 2);
            else Device.seqFrame.Add(&NetworkProcessor, REG_PRIORITY_LOW - 2);
        }

        if (!UseDirectConnection())
        {
            // Both phases normally completed in Connect2Server.
            if (!net_isCompleted_Connect() || !net_isCompleted_Sync())
            {
                connected_to_server = false;
                net_start_result_total = false;
                Disconnect();
            }
        }
    }
    return true;
}

static constexpr u32 r_buffer_size = 131072; //128 Kb
void CLevel::CalculateLevelCrc32()
{
    void* read_buffer = _alloca(r_buffer_size);
    Msg("* calculating checksum of level.geom");
    CStreamReader* geom = FS.rs_open("$level$","level.geom");
    R_ASSERT2(geom, "failed to open level.geom file");
    u32 remaind = geom->elapsed();
    map_data.m_level_geom_crc32 = 0;
    while (remaind)
    {
        u32 to_read = remaind;
        if (remaind > r_buffer_size)
        {
            to_read = r_buffer_size;
        }
        geom->r(read_buffer, to_read);
        map_data.m_level_geom_crc32 ^= crc32(read_buffer, to_read);
        remaind = geom->elapsed();
    }
    FS.r_close(geom);
}

bool CLevel::IsChecksumsEqual(u32 check_sum) const
{
    return check_sum == map_data.m_level_geom_crc32;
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
    if (Server) Server->Update();

    if (game_configured)
    {
        deny_m_spawn = false;
        return true;
    }

    if ((!UseDirectConnection() && net_Disconnected) || CPU::GetTickCount() >= m_connect_deadline)
    {
        connected_to_server = false;
        net_start_result_total = false;
        return true;
    }

    return false;
}

void CLevel::SendPlayerState()
{
#ifdef DEBUG
    Msg("* Sending profile data");
#endif
    NET_Packet NP;
    NP.w_begin(M_CREATE_PLAYER_STATE);
    NP.w_u32(map_data.m_level_geom_crc32);
    game_PlayerState tmp_player_state(nullptr);
    tmp_player_state.net_Export(NP, true);
    Send(NP,net_flags(true, true, true, true));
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
        player_state_sent = false;
        deny_m_spawn = true;
    }

    return true;
}

bool CLevel::net_start_client_finish()
{
    PROF_EVENT("CLevel::net_start_client_finish");
    if (!LevelDesc.Parallel)
    {
        PROF_EVENT("client6: FinishPrefetch");
        g_pGamePersistent->ObjectPool.FinishPrefetch();
    }
    if (connected_to_server)
    {
        if (!synchronize_client())
            return false;

        if (!game_configured)
        {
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

            if (game->Type() != eGameIDSingle)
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

    {
        PROF_EVENT("client6: ProcessPostponed");
        ProcessPostponed(false);
    }
    if (!LevelDesc.Parallel)
    {
        PROF_EVENT("client6: LoadEnd");
        pApp->LoadEnd();
    }
    return true;
}
