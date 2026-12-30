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


IClient* xrServer::client_Create()
{
    return new xrClientData();
}

IClient* xrServer::client_Find_Get(ClientID ID)
{
    DWORD dwPort = 0;
    ip_address tmp_ip_address;


    if (!OwnerLevel->UseDirectConnection())
    {
        GetClientAddress(ID, tmp_ip_address, &dwPort);
    }
    else
    {
        tmp_ip_address.set("127.0.0.1");
    }

    IClient* newCL = client_Create();
    newCL->ID = ID;
    if (!OwnerLevel->UseDirectConnection())
    {
        newCL->m_cAddress = tmp_ip_address;
        newCL->m_dwPort = dwPort;
    }

    newCL->server = this;
    net_players.AddNewClient(newCL);

    return newCL;
}

void xrServer::GetPooledState(xrClientData* xrCL)
{
    xrClientData* pooled_client = m_disconnected_clients.Get(xrCL);
    if (!pooled_client)
    {
        return;
    }

    NET_Packet tmp_packet;
    u16 tmp_fake;
    tmp_packet.w_begin(M_SPAWN);
    pooled_client->ps->net_Export(tmp_packet, true);
    tmp_packet.r_begin(tmp_fake);
    xrCL->ps->net_Import(tmp_packet);
    xrCL->ps->flags__ = 0;
    xrCL->flags.bReconnect = true;
    xr_delete(pooled_client);
}

//--------------------------------------------------------------------
bool xrServer::AcceptLocalClient(CLevel* client, const ClientConnectionOptions& options, ClientID& clientID)
{
    if (client == nullptr || game == nullptr)
        return false;
    for (const auto& [id, connected] : LocalClients)
    {
        if (connected == client && (clientID.value() == 0 || clientID.value() == id))
        {
            clientID.set(id);
            return true;
        }
    }
    SClientConnectData data;
    data.clientID.set(NextLocalClientId++);
    xr_strcpy(data.name, options.user_name);
    xr_strcpy(data.pass, options.server_pass);
    data.process_id = 1;
    IClient* handle = new_client(&data);
    if (handle == nullptr)
        return false;
    handle->server = this;
    handle->flags.bConnected = true;
    LocalClients[handle->ID.value()] = client;
    clientID = handle->ID;
    if (game->Type() == eGameIDSingle)
    {
        xrClientData* localClient = static_cast<xrClientData*>(handle);
        if (localClient->ps == nullptr)
        {
            localClient->ps = game->createPlayerState(nullptr);
            localClient->ps->m_account.set_player_name(options.user_name);
        }
        MSYS_CONFIG config;
        config.sign1 = 0x12071980;
        config.sign2 = 0x26111975;
        SendTo_LL(handle->ID, &config, sizeof(config), net_flags(true, true, true, true));
        Server_Client_Check(handle);
        SendConnectResult(handle, 1, 0, (char*)"All Ok");
    }
    // Other game types are attached by GAME_EVENT_CREATE_CLIENT queued in new_client().
    // Attaching here as well would start a second key exchange before the first one is acknowledged.
    return true;
}

void xrServer::AttachLocalHostClient(CLevel* client)
{
    if (client == nullptr)
        return;
    LocalClients[1] = client;
    NextLocalClientId = std::max(NextLocalClientId, 2u);
}

void xrServer::Server_Client_Check(IClient* CL)
{
    if (SV_Client && SV_Client->ID == CL->ID)
    {
        if (!CL->flags.bConnected)
        {
            SV_Client = nullptr;
        }
        return;
    }

    if (SV_Client && SV_Client->ID != CL->ID)
    {
        return;
    }

    if (!CL->flags.bConnected)
    {
        return;
    }

    if (CL->process_id == Platform::GetCurrentProcessId())
    {
        CL->flags.bLocal = 1;
        SV_Client = (xrClientData*)CL;
        Msg("New SV client 0x%08x", SV_Client->ID.value());
        return;
    }

    CL->flags.bLocal = 0;
}

bool xrServer::OnCL_QueryHost()
{
    if (game->Type() == eGameIDSingle)
    {
        return false;
    }

    return (GetClientsCount() != 0);
}

shared_str xrServer::level_name(const shared_str& server_options) const
{
    return (game->level_name(server_options));
}
shared_str xrServer::level_version(const shared_str& server_options) const
{
    return (game_sv_GameState::parse_level_version(server_options));
}

void xrServer::create_direct_client()
{
    if (ID_to_client(ClientID(1)) != nullptr)
        return;
    SClientConnectData cl_data;
    cl_data.clientID.set(1);
    xr_strcpy(cl_data.name, "single_player");
    cl_data.process_id = Platform::GetCurrentProcessId();

    xrClientData* client = static_cast<xrClientData*>(new_client(&cl_data));
    if (client != nullptr && client->ps == nullptr && game != nullptr)
    {
        client->ps = game->createPlayerState(nullptr);
        client->ps->m_account.set_player_name(cl_data.name);
    }
}


void xrServer::OnProcessClientMapData(NET_Packet& P, ClientID const& clientID)
{
    string128 client_map_name;
    string128 client_map_version;
    u32 client_geom_crc32;

    P.r_stringZ_s(client_map_name);
    P.r_stringZ_s(client_map_version);
    P.r_u32(client_geom_crc32);

    const char* server_map_name = Level().get_net_DescriptionData().map_name;
    const char* server_map_version = Level().get_net_DescriptionData().map_version;

    NET_Packet responseP;
    responseP.w_begin(M_SV_MAP_NAME);

    if ((xr_strcmp(server_map_name, client_map_name)) || (xr_strcmp(server_map_version, client_map_version)))
    {
        responseP.w_u8(static_cast<u8>(YouHaveOtherMap));
        Msg("--- Client [0x%08x] has incorrect map [%s] or version [%s]", clientID.value(), client_map_name, client_map_version);
        // here we can make hard disconnect of this client...
    }
    else if (!Level().IsChecksumsEqual(client_geom_crc32))
    {
        responseP.w_u8(static_cast<u8>(InvalidChecksum));
    }
    else
    {
        responseP.w_u8(static_cast<u8>(SuccessSync));
    }

    SendTo(clientID, responseP, net_flags(true, true));
}

void xrServer::PerformSecretKeysSync(xrClientData* xrCL)
{
    VERIFY(xrCL);
    xrCL->m_last_key_sync_request_seed = m_seed_generator.genrate();

    NET_Packet key_sync_command;
    key_sync_command.w_begin(M_SECURE_KEY_SYNC);
    key_sync_command.w_s32(xrCL->m_last_key_sync_request_seed);
    SendTo(xrCL->ID, key_sync_command);
}

void xrServer::PerformSecretKeysSyncAck(xrClientData* xrCL, NET_Packet& P)
{
    VERIFY(xrCL);
    s32 new_seed;
    P.r_s32(new_seed); // only for DEBUG
    VERIFY2(new_seed == xrCL->m_last_key_sync_request_seed, "cracker detected !");
    secure_messaging::generate_key(xrCL->m_last_key_sync_request_seed, xrCL->m_secret_key);
}

void xrServer::SecureSendTo(xrClientData* xrCL, NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
    VERIFY(xrCL);

    NET_Packet enc_packet;

    enc_packet.w_begin(M_SECURE_MESSAGE);
    enc_packet.w(P.B.data.data(), P.B.data.size());
    u32 checksum = secure_messaging::encrypt(
        enc_packet.B.data.data() + sizeof(u16),
        enc_packet.B.data.size() - sizeof(u16),
        xrCL->m_secret_key
    );
    enc_packet.w_u32(checksum);
    SendTo(xrCL->ID, enc_packet, dwFlags, dwTimeout);
}

void xrServer::OnSecureMessage(NET_Packet& P, xrClientData* xrClSender)
{
#ifdef DEBUG
    char dbg_tmp_buff[33];
    ZeroMemory(dbg_tmp_buff, sizeof(dbg_tmp_buff));
    xr_strcpy(dbg_tmp_buff, "xray crypt check");
    u32 dbg_encrypt_checksum = secure_messaging::encrypt(dbg_tmp_buff, sizeof(dbg_tmp_buff), xrClSender->m_secret_key);
    u32 dbg_decrypt_checksum = secure_messaging::decrypt(dbg_tmp_buff, sizeof(dbg_tmp_buff), xrClSender->m_secret_key);
    VERIFY(dbg_encrypt_checksum == dbg_decrypt_checksum);
#endif
    // Message type, at least a message type inside and the checksum.
    if (P.B.data.size() < sizeof(u16) + sizeof(u16) + sizeof(u32))
    {
        return;
    }

    NET_Packet dec_packet;
    dec_packet.B.data.resize(P.B.data.size() - sizeof(u16) - sizeof(u32)); // - r_begin - crypt_check_sum
    P.r(dec_packet.B.data.data(), dec_packet.B.data.size());
    u32 checksum = secure_messaging::decrypt(dec_packet.B.data.data(), dec_packet.B.data.size(), xrClSender->m_secret_key);
    u32 real_checksum = 0;
    P.r_u32(real_checksum);
    VERIFY2(checksum == real_checksum, "caught cheater");
    if (checksum != real_checksum)
    {
        return; // WARNING!: do not add any log messages - security treat!
    }

    OnMessage(dec_packet, xrClSender->ID);
}

void xrServer::Perform_game_export()
{
    struct NetExportToClientFunctor
    {
        xrServer* server_ptr;
        NetExportToClientFunctor(xrServer* server)
            : server_ptr(server)
        {
        }
        void operator()(IClient* client)
        {
            R_ASSERT(server_ptr);
            NET_Packet P;
            u32 mode = net_flags(true, true);

            xrClientData* CL = (xrClientData*)client;
            if (!CL->net_Accepted)
            {
                return;
            }
            P.w_begin(M_SV_CONFIG_GAME);
            server_ptr->game->net_Export_State(P, client->ID);
            server_ptr->SendTo(client->ID, P, mode);
        }
    };
    NetExportToClientFunctor temp_functor(this);
    ForEachClientDoSender(temp_functor);
    game->sv_force_sync = false;
}

void xrServer::Export_game_type(IClient* CL)
{
    NET_Packet P;
    u32 mode = net_flags(true, true);
    P.w_begin(M_SV_CONFIG_NEW_CLIENT);
    P.w_stringZ(game->type_name());
    SendTo(CL->ID, P, mode);
}

bool xrServer::Perform_connect_spawn(CSE_Abstract* E, xrClientData* CL, NET_Packet& P, xr_hash_map<ALife::_OBJECT_ID, bool>& spawned)
{
    if (!E || E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))
        return false;

    const auto [entry, inserted] = spawned.try_emplace(E->ID, false);
    if (!inserted)
        return entry->second;
    bool& sent = entry->second;

    if (E->ID_Parent != ALife::INVALID_OBJECT_ID && !Perform_connect_spawn(ID_to_entity(E->ID_Parent), CL, P, spawned))
    {
        Msg("! Connect spawn: object [%u] has missing or cyclic parent [%u]", E->ID, E->ID_Parent);
        return false;
    }

    P.B.data.clear();
    // Process
    Flags16 save = E->s_flags;
    //-------------------------------------------------
    E->s_flags.set(M_SPAWN_UPDATE, true);
    if (0 == E->owner)
    {
        // PROCESS NAME; Name this entity
        if (E->s_flags.is(M_SPAWN_OBJECT_ASPLAYER))
        {
            CL->owner = E;
            VERIFY(CL->ps);
            E->set_name_replace(CL->ps->getName());
        }

        // Associate
        E->owner = CL;
        if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        {
            SaveObjectNetPacketHelper::PrepareLocalSpawnPacketFull(P, *E);
        }
        else
        {
            E->Spawn_Write(P, true);
            E->UPDATE_Write(P);

            if (g_pGamePersistent->GameType() == eGameIDFreeMP)
            {
                E->SyncWrite(P);
            }
        }

        if (CSE_ALifeObject* object = E->cast_alife_object(); object && !object->keep_saved_data_anyway())
        {
            object->client_data.clear();
        }
    }
    else
    {
        VERIFY(!EngineExternal()[EEngineExternalSystem::AdvancedSerialization]);
        E->Spawn_Write(P, false);
        E->UPDATE_Write(P);

        if (g_pGamePersistent->GameType() == eGameIDFreeMP)
        {
            E->SyncWrite(P);
        }
    }
    //-----------------------------------------------------
    E->s_flags = save;
    SendTo(CL->ID, P, net_flags(true, true));
    sent = true;
    return true;
}

void xrServer::SendConfigFinished(ClientID const& clientId)
{
    NET_Packet P;
    P.w_begin(M_SV_CONFIG_FINISHED);
    SendTo(clientId, P, net_flags(true, true));
}

void xrServer::SendConnectionData(IClient* _CL)
{
    xrClientData* CL = static_cast<xrClientData*>(_CL);
    NET_Packet P;
    xr_hash_map<ALife::_OBJECT_ID, bool> spawned;
    spawned.reserve(entities.size());
    for (const auto& entry : entities)
        Perform_connect_spawn(entry.second, CL, P, spawned);

    // Start to send server logo and rules
    SendServerInfoToClient(CL->ID);
}

void xrServer::OnCL_Connected(IClient* _CL)
{
    if (OwnerLevel != nullptr && g_pGameLevel != OwnerLevel)
    {
        struct SConnectionCall
        {
            xrServer* Server;
            IClient* Client;
            void Invoke() { Server->OnCL_Connected(Client); }
        } call{ this, _CL };
        OwnerLevel->RunInContext(xr_make_delegate(&call, &SConnectionCall::Invoke));
        return;
    }

    xrClientData* CL = (xrClientData*)_CL;
    CL->net_Accepted = true;

    Export_game_type(CL);
    Perform_game_export();
    SendConnectionData(CL);

    const bool remoteSinglePlayer = OwnerLevel != nullptr && OwnerLevel->GetLevelDesc().RemoteTransport;
    if (game->Type() != eGameIDSingle || remoteSinglePlayer)
    {
        VERIFY2(CL->ps, "Player state not created");
        if (!CL->ps)
        {
            Msg("! ERROR: Player state not created - incorect message sequence!");
            return;
        }
        game->OnPlayerConnect(CL->ID);
    }
}

void xrServer::SendConnectResult(IClient* CL, u8 res, u8 res1, char* ResultStr)
{
    NET_Packet P;
    P.w_begin(M_CLIENT_CONNECT_RESULT);
    P.w_u8(res);
    P.w_u8(res1);
    P.w_stringZ(ResultStr);
    P.w_clientID(CL->ID);

    if (SV_Client && SV_Client == CL)
    {
        P.w_u8(1);
    }
    else
    {
        P.w_u8(0);
    }
    P.w_stringZ(OwnerLevel->m_caServerOptions);

    SendTo(CL->ID, P);

    if (!res) // need disconnect
    {
        Flush_Clients_Buffers();
        DisconnectClient(CL, ResultStr);
    }

    if (Level().IsDemoPlay())
    {
        Level().StartPlayDemo();

        return;
    }
}

void xrServer::SendProfileCreationError(IClient* CL, char const* reason)
{
    VERIFY(CL);

    NET_Packet P;
    P.w_begin(M_CLIENT_CONNECT_RESULT);
    P.w_u8(0);
    P.w_u8(ecr_profile_error);
    P.w_stringZ(reason);
    P.w_clientID(CL->ID);
    SendTo(CL->ID, P);
    if (CL != GetServerClient())
    {
        Flush_Clients_Buffers();
        DisconnectClient(CL, reason);
    }
}

// this method response for client validation on connect state (CLevel::net_start_client2)
// the first validation is CDKEY, then gamedata checksum (NeedToCheckClient_BuildVersion), then
// banned or not...
// WARNING ! if you will change this method see M_AUTH_CHALLENGE event handler
void xrServer::Check_GameSpy_CDKey_Success(IClient* CL)
{
    if (NeedToCheckClient_BuildVersion(CL))
    {
        return;
    }
    //-------------------------------------------------------------
    RequestClientDigest(CL);
}

bool g_SV_Disable_Auth_Check = false;

bool xrServer::NeedToCheckClient_BuildVersion(IClient* CL)
{
    /*#ifdef DEBUG

        return false;

    #endif*/
    xrClientData* TempClient = smart_cast<xrClientData*>(CL);
    VERIFY(TempClient);
    PerformSecretKeysSync(TempClient);


    if (g_SV_Disable_Auth_Check)
    {
        return false;
    }
    CL->flags.bVerified = false;
    NET_Packet P;
    P.w_begin(M_AUTH_CHALLENGE);
    SendTo(CL->ID, P);
    return true;
}

void xrServer::OnBuildVersionRespond(IClient* CL, NET_Packet& P)
{
    u16 Type;
    P.r_begin(Type);
    [[maybe_unused]] u64 _our = FS.auth_get();
    [[maybe_unused]] u64 _him = P.r_u64();

#ifndef DEBUG
    if (_our != _him)
    {
        SendConnectResult(CL, 0, ecr_data_verification_failed, (char*)"Data verification failed. Cheater?");
    }
    else
#endif
    {
        bool bAccessUser = false;
        string512 res_check;

        if (!CL->flags.bLocal)
        {
            bAccessUser = Check_ServerAccess(CL, res_check);
        }

        if (CL->flags.bLocal || bAccessUser)
        {
            RequestClientDigest(CL);
        }
        else
        {
            Msg("* Client 0x%08x has an incorrect password", CL->ID.value());
            xr_strcat(res_check, "Invalid password.");
            SendConnectResult(CL, 0, ecr_password_verification_failed, res_check);
        }
    }
}

void xrServer::Check_BuildVersion_Success(IClient* CL)
{
    CL->flags.bVerified = true;
    SendConnectResult(CL, 1, 0, (char*)"All Ok");
}

const char* xrServer::get_map_download_url(const char* level_name, const char* level_version)
{
    R_ASSERT(level_name && level_version);
    const char* ret_url = "";
    CInifile* level_ini = pApp->GetArchiveHeader(level_name, level_version);
    if (!level_ini)
    {
        if (!IsGameTypeSingle())
        {
            Msg("! Warning: level [%s][%s] has not header ltx", level_name, level_version);
        }

        return ret_url;
    }

    ret_url = level_ini->r_string_wb("header", "link").c_str();
    if (!ret_url)
    {
        ret_url = "";
    }

    return ret_url;
}

xrServer::EConnect xrServer::Connect(shared_str& session_name, GameDescriptionData& game_descr, CLevel* owner)
{
    OwnerLevel = owner;
#ifdef DEBUG
    Msg("* sv_Connect: %s", HideConnectionSecrets(session_name.c_str()).c_str());
#endif
    PROF_EVENT("xrServer::Connect");
    // Parse options and create game
    if (0 == strchr(*session_name, '/'))
    {
        return ErrConnect;
    }

    string1024 options;
    R_ASSERT2(xr_strlen(session_name) <= sizeof(options), "session_name too BIIIGGG!!!");
    xr_strcpy(options, strchr(*session_name, '/') + 1);

    // Parse game type
    string1024 type;
    R_ASSERT2(xr_strlen(options) <= sizeof(type), "session_name too BIIIGGG!!!");
    xr_strcpy(type, options);
    if (strchr(type, '/'))
    {
        *strchr(type, '/') = 0;
    }
    game = nullptr;

    CLASS_ID clsid = game_GameState::getCLASS_ID(type, true);
    game = smart_cast<game_sv_GameState*>(NEW_INSTANCE(clsid));

    // Options
    if (0 == game)
    {
        return ErrConnect;
    }

    if (game->Type() != eGameIDSingle)
    {
        m_file_transfers = new file_transfer::server_site();
        initialize_screenshot_proxies();
        LoadServerInfo();
    }
#ifdef DEBUG
    Msg("* Created server_game %s", game->type_name());
#endif

    ZeroMemory(&game_descr, sizeof(game_descr));
    xr_strcpy(game_descr.map_name, game->level_name(session_name.c_str()).c_str());
    xr_strcpy(game_descr.map_version, game_sv_GameState::parse_level_version(session_name.c_str()).c_str());
    xr_strcpy(game_descr.download_url, get_map_download_url(game_descr.map_name, game_descr.map_version));

    game->Create(session_name);

    return IPureServer::Connect(*session_name, game_descr);
}


IClient* xrServer::new_client(SClientConnectData* cl_data)
{
    IClient* CL = client_Find_Get(cl_data->clientID);
    VERIFY(CL);

    // copy entity
    CL->ID = cl_data->clientID;
    CL->process_id = cl_data->process_id;
    CL->name = cl_data->name; // only for offline mode
    CL->pass._set(cl_data->pass);

    NET_Packet P;
    P.B.data.clear();
    P.r_pos = 0;

    game->AddDelayedEvent(P, GAME_EVENT_CREATE_CLIENT, 0, CL->ID);

    return CL;
}

void xrServer::AttachNewClient(IClient* CL)
{
    MSYS_CONFIG msgConfig;
    msgConfig.sign1 = 0x12071980;
    msgConfig.sign2 = 0x26111975;

    if (OwnerLevel->UseDirectConnection()) // single_game
    {
        SV_Client = CL;
        CL->flags.bLocal = 1;
        SendTo_LL(SV_Client->ID, &msgConfig, sizeof(msgConfig), net_flags(true, true, true, true));
    }
    else
    {
        SendTo_LL(CL->ID, &msgConfig, sizeof(msgConfig), net_flags(true, true, true, true));
        Server_Client_Check(CL);
    }

    // gen message
    const bool localSinglePlayerTransport = OwnerLevel != nullptr && OwnerLevel->GetLevelDesc().RemoteTransport && game->Type() == eGameIDSingle;
    if (!localSinglePlayerTransport && !NeedToCheckClient_GameSpy_CDKey(CL))
    {
        //-------------------------------------------------------------
        Check_GameSpy_CDKey_Success(CL);
    }

    CL->m_guid[0] = 0;
}

void xrServer::RequestClientDigest(IClient* CL)
{
    if (IsGameTypeSingle() || (CL == GetServerClient()))
    {
        Check_BuildVersion_Success(CL);
        return;
    }
    xrClientData* TempClient = smart_cast<xrClientData*>(CL);
    VERIFY(TempClient);
    PerformSecretKeysSync(TempClient);

    NET_Packet P;
    P.w_begin(M_SV_DIGEST);
    SendTo(CL->ID, P);
}

#define NET_BANNED_STR "Player banned by server!"
void xrServer::ProcessClientDigest(xrClientData* xrCL, NET_Packet* P)
{
    R_ASSERT(xrCL);
    IClient* TempClient = static_cast<IClient*>(xrCL);
    game_sv_mp* server_game = game->cast_game_sv_mp();
    P->r_stringZ(xrCL->m_cdkey_digest);
    shared_str admin_name;
    if (server_game->IsPlayerBanned(xrCL->m_cdkey_digest.c_str(), admin_name))
    {
        R_ASSERT2(TempClient != GetServerClient(), "can't disconnect server client");
        Msg("--- Client [%s] tried to connect - rejecting connection (he is banned by %s) ...",
            TempClient->m_cAddress.to_string().c_str(),
            admin_name.size() ? admin_name.c_str() : "Server");
        string256 message_to_user;
        if (admin_name.size())
        {
            xr_strconcat(message_to_user, "mp_you_have_been_banned_by ", admin_name.c_str());
        }
        else
        {
            xr_strcat(message_to_user, "");
        }
        SendConnectResult(TempClient, 0, ecr_have_been_banned, message_to_user);
        return;
    }
    GetPooledState(xrCL);
    PerformSecretKeysSync(xrCL);
    Check_BuildVersion_Success(TempClient);
}
