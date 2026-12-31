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
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>
#include <algorithm>

#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "alife_spawn_registry.h"
#include "ScriptsSubsystems/StoryID/StoryIDManager.h"
#include "game_sv_single.h"

#include "ui/UIInventoryUtilities.h"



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


//--------------------------------------------------------------------
void xrServer::RefreshLocalHostClient(IClient* CL)
{
    if (CL == SV_Client && !CL->flags.bConnected)
        SV_Client = nullptr;
    else if (!SV_Client && CL->flags.bConnected && CL->process_id == Platform::GetCurrentProcessId())
    {
        CL->flags.bLocal = true;
        SV_Client = CL;
        Msg("New SV client 0x%08x", SV_Client->ID.value());
    }
}

bool xrServer::IsReadyToJoin()
{
    if (!SV_Client || !game || !g_pGameLevel || g_loading_events.size() > 1)
        return false;

    return Level().game_configured;
}

bool xrServer::OnCL_QueryHost()
{
    if (IsGameTypeSingle())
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

void xrServer::Perform_game_export(IClient* target)
{
    auto send = [this](IClient* client)
    {
        xrClientData* CL = static_cast<xrClientData*>(client);
        if (!CL->net_Accepted)
            return;

        NET_Packet P;
        P.w_begin(M_SV_CONFIG_GAME);
        game->net_Export_State(P, client->ID);
        SendTo(client->ID, P, net_flags(true, true));
    };

    if (target)
    {
        send(target);
        return;
    }

    ForEachClientDoSender(send);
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

bool xrServer::net_Export(xrClientData* CL, NET_Packet& P)
{
    const auto flush_spawns = [&]()
    {
        if (P.w_tell() > sizeof(u16))
        {
            if (CL != SV_Client)
                Level().CompressPacket(P);
            SendTo(CL->ID, P, net_flags(true, true));
        }
        P.w_begin(M_SV_SPAWNS);
    };

    auto GeneratePacket = [&](auto&& self, CSE_Abstract* obj) -> bool
    {
        if (!obj || obj->s_flags.is(M_SPAWN_OBJECT_PHANTOM) || !CL->conn_spawned_ids.insert(obj->ID).second)
            return true;

        if (obj->ID_Parent != ALife::INVALID_OBJECT_ID)
        {
            CSE_Abstract* parent = ID_to_entity(obj->ID_Parent);
            if (!parent && ai().get_alife())
                parent = ai().alife().objects().object(obj->ID_Parent, true);
            if (!self(self, parent))
                return false;
        }

        CSE_ALifeCreatureActor* spActor = smart_cast<CSE_ALifeCreatureActor*>(obj);
        Flags16 save = obj->s_flags;
        obj->s_flags.set(M_SPAWN_UPDATE, true);

        NET_Packet object_packet;
        if (CL == SV_Client)
        {
            if (spActor && obj->s_name == "actor")
                CL->owner = obj;

            obj->owner = CL;
            obj->Spawn_Write(object_packet, !spActor || spActor == CL->owner);
            obj->UPDATE_Write(object_packet);
        }
        else
        {
            if (CSE_ALifeDynamicObject* dynamic_object = obj->cast_alife_dynamic_object())
            {
                CSE_ALifeOnlineOfflineGroup* group = dynamic_object->cast_online_offline_group();
                if (group && ai().get_alife())
                {
                    for (const auto& member : group->squad_members())
                        if (!self(self, ai().alife().objects().object(member.first, true)))
                        {
                            obj->s_flags = save;
                            return false;
                        }
                }

                const bool offline = !dynamic_object->m_bOnline || group || dynamic_object->cast_group_abstract();
                obj->s_flags.set(M_SPAWN_OFFLINE, offline);
            }

            obj->Spawn_Write(object_packet, obj->owner == CL || obj == CL->owner);
            obj->UPDATE_Write(object_packet);
        }

        obj->s_flags = save;

        if (object_packet.w_tell())
        {
            if (object_packet.w_tell() > NET_PacketSizeLimit - sizeof(u16) - sizeof(u32))
            {
                Msg("! [connect] Spawn for [%s] (%u) exceeds packet limit", obj->name(), obj->ID);
                return false;
            }

            if (P.w_tell() + sizeof(u32) + object_packet.w_tell() > NET_PacketBatchSize)
                flush_spawns();

            P.w_u32(object_packet.w_tell());
            P.w(object_packet.B.data.data(), object_packet.w_tell());
        }

        for (const auto& child : obj->children)
        {
            CSE_Abstract* item = ID_to_entity(child);
            if (!item && ai().get_alife())
                item = ai().alife().objects().object(child, true);
            if (!self(self, item))
                return false;
        }
        return true;
    };

    for (const auto& kv : entities)
        if (!GeneratePacket(GeneratePacket, kv.second))
            return false;

    if (CL != SV_Client && ai().get_alife())
        for (const auto& kv : ai().alife().objects().objects())
            if (!GeneratePacket(GeneratePacket, kv.second))
                return false;

    flush_spawns();
    return true;
}

void xrServer::OnCL_Connected(IClient* client)
{
    NetworkServer::OnCL_Connected(client);
    xrClientData* CL = static_cast<xrClientData*>(client);
    if (!CL || !CL->ps || !CL->flags.bConnected || CL->net_Accepted)
        return;
    if (!CL->flags.bVerified && !CL->flags.bLocal)
        return;

    CL->conn_spawned_ids.clear();
    Export_game_type(CL);
    game->OnPlayerConnect(CL->ID);
    if (IsGameTypeSingle() && CL != SV_Client && !CL->owner)
    {
        DisconnectClient(CL, "Failed to spawn player");
        return;
    }

    CL->net_Accepted = true;
    Perform_game_export(CL);

    if (CL != SV_Client && IsGameTypeSingle() && ai().get_alife() &&
        EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
        CScriptStoryIDManager::GetInstance().net_Export(*this, CL->ID);

    NET_Packet P;
    P.w_begin(M_SV_SPAWNS);
    if (!net_Export(CL, P))
    {
        CL->conn_spawned_ids.clear();
        DisconnectClient(CL, "Object spawn exceeds the network packet limit");
        return;
    }
    Msg("* [connect] Server exported %zu spawn records for client [%u]", CL->conn_spawned_ids.size(), CL->ID.value());
    CL->conn_spawned_ids.clear();

    P.w_begin(M_SV_CONFIG_FINISHED);
    Msg("* [connect] Server sends M_SV_CONFIG_FINISHED to client [%u]", CL->ID.value());
    SendTo(CL->ID, P, net_flags(true, true));
}

void xrServer::SendConnectResult(IClient* CL)
{
    if (!CL || !CL->flags.bConnected)
        return;

    EClientConnectResult status = eClientConnectAccepted;
    const char* result = "All Ok";
    if (!CL->flags.bLocal)
    {
#ifdef XR_MP_BUILD
        ip_address address{};
        if ((!CL->guid || (CL->guid & NET_LAN_GUID_FLAG)) && GetClientAddress(CL->ID, address) && address.m_data.data && GetBannedClient(address))
        {
            status = eClientConnectBanned;
            result = "You are banned from this server";
        }
        else if (m_max_players && GetClientsCount() > m_max_players)
        {
            status = eClientConnectMaxPlayers;
            result = "Server is full";
        }
        else
#endif
        if (CL->guid && FindClient([CL](const IClient* client)
            { return client != CL && client->guid == CL->guid && client->flags.bConnected; }))
        {
            status = eClientConnectRejected;
            result = "Player identity already connected";
        }
        else if (!IsReadyToJoin())
        {
            status = eClientConnectLevelLoading;
            result = "The host is still loading";
        }
    }
    const bool accepted = status == eClientConnectAccepted;
    CL->flags.bVerified = accepted;

    NET_Packet P;
    P.w_begin(M_CLIENT_CONNECT_RESULT);
    P.w_u8(status);
    P.w_stringZ(result);

    if (accepted)
    {
        P.w_clientID(CL->ID);
        if (CL != SV_Client && ai().get_alife())
        {
            xr_string spawnName = ai().alife().spawns().get_spawn_name().c_str();
            const size_t separator = spawnName.find_last_of("/\\");
            if (separator != xr_string::npos)
                spawnName.erase(0, separator + 1);
            if (spawnName.ends_with(".spawn"))
                spawnName.resize(spawnName.size() - 6);
            spawnName += "/single/alife/new";
            P.w_stringZ(spawnName.c_str());
        }
        else
            P.w_stringZ(Level().m_caServerOptions);

        P.w_u32(NET_ENGINE_VERSION);
        P.w_u8(u8(std::clamp(psNET_ServerUpdate, 0, 100)));
    }

    Msg("* [connect] Server sends M_CLIENT_CONNECT_RESULT to [%u]: %s", CL->ID.value(), result);
    SendTo(CL->ID, P, net_flags(true, true));
    if (!accepted)
    {
        Flush_Clients_Buffers();
#ifdef XR_MP_BUILD
        const enmDisconnectReason reason = status == eClientConnectBanned ? EPlayerBanned :
            status == eClientConnectMaxPlayers ? ESessionFull : EDetailedReason;
        DisconnectClient(CL, result, reason);
#else
        DisconnectClient(CL, result);
#endif
        return;
    }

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

bool xrServer::InitServer(shared_str& session_name, GameDescriptionData& game_descr)
{
    PROF_EVENT("xrServer::InitServer");
    Msg("* [connect] starting host session: %s", HideConnectionSecrets(session_name.c_str()).c_str());

    const char* options = strchr(session_name.c_str(), '/');
    if (!options)
        return false;

    xr_string type = options + 1;
    const size_t separator = type.find('/');
    if (separator != xr_string::npos)
        type.resize(separator);

    CLASS_ID clsid = game_GameState::getCLASS_ID(type.c_str(), true);
    game = smart_cast<game_sv_GameState*>(NEW_INSTANCE(clsid));
    if (!game)
        return false;

    if (g_pGamePersistent->GameType() != game->Type())
    {
        xr_strcpy(g_pGamePersistent->m_game_params.m_game_type, game->type_name());
        g_pGamePersistent->UpdateGameType();
    }

    if (!IsGameTypeSingle())
    {
        m_file_transfers = new file_transfer::server_site();
        LoadServerInfo();
    }

    const char* name = game->get_option_s(*session_name, "hname", "");
    m_host_name = name && *name ? name : Platform::GetCompName().c_str();
    game->Create(session_name);

    game_descr = {};
    xr_strcpy(game_descr.map_name, game->level_name(session_name).c_str());
    xr_strcpy(game_descr.map_version, game_sv_GameState::parse_level_version(session_name).c_str());
    xr_strcpy(game_descr.download_url, get_map_download_url(game_descr.map_name, game_descr.map_version));

    return NetworkServer::CreateServer(session_name, game_descr);
}

IClient* xrServer::AttachClient(SClientConnectData* cl_data)
{
    xrClientData* CL = new xrClientData();
    R_ASSERT(CL);

    CL->ID = cl_data->clientID;
    CL->process_id = cl_data->process_id;
    CL->name = cl_data->name;
    CL->pass._set(cl_data->pass);
    CL->server = this;
    CL->flags.bConnected = true;
    CL->flags.bVerified = false;
    CL->guid = cl_data->guid;
    CL->ps = game->createPlayerState(nullptr);
    CL->ps->setName(cl_data->name);

    DWORD port = 0;
    if (GetClientAddress(CL->ID, CL->m_cAddress, &port))
        CL->m_dwPort = port;

    {
        xrCriticalSectionGuard guard(csPlayers);
        net_players.push_back(CL);
    }
    RefreshLocalHostClient(CL);

    if (!CL->flags.bLocal)
    {
        if (g_dedicated_server)
            CL->ps->resetFlag(GAME_PLAYER_FLAG_SKIP);

        MSYS_CONFIG config;
        config.sign1 = 0x12071980;
        config.sign2 = 0x26111975;
        SendTo_LL(CL->ID, &config, sizeof(config), net_flags(true, true, true, true));
    }

    SendConnectResult(CL);

    return ID_to_client(cl_data->clientID);
}
