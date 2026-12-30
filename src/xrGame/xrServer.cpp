// xrServer.cpp: implementation of the xrServer class.
//
//////////////////////////////////////////////////////////////////////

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


xrClientData::xrClientData()
    : IClient(Device.GetTimerGlobal())
{
    ps = nullptr;
    Clear();
}

void xrClientData::Clear()
{
    owner = nullptr;
    net_Ready = false;
    net_Accepted = false;
    net_PassUpdates = true;
    m_ping_warn.m_maxPingWarnings = 0;
    m_ping_warn.m_dwLastMaxPingWarningTime = 0;
    m_admin_rights.m_has_admin_rights = false;
}

xrClientData::~xrClientData()
{
    xr_delete(ps);
}

xrServer::xrServer()
    : IPureServer(Device.GetTimerGlobal(), g_dedicated_server)
{
    m_file_transfers = nullptr;
    m_aDelayedPackets.clear();
    m_server_logo = nullptr;
    m_server_rules = nullptr;
    m_last_updates_size = 0;
    m_last_update_time = 0;
}

xrServer::~xrServer()
{
    struct ClientDestroyer
    {
        static bool true_generator(IClient*)
        {
            return true;
        }
    };

    IClient* TempClient = net_players.GetFoundClient(&ClientDestroyer::true_generator);
    while (TempClient)
    {
        client_Destroy(TempClient);
        TempClient = net_players.GetFoundClient(&ClientDestroyer::true_generator);
    }

    m_aDelayedPackets.clear();
    entities.clear();
    delete_data(m_info_uploaders);
    xr_delete(m_server_logo);
    xr_delete(m_server_rules);
}


//--------------------------------------------------------------------

CSE_Abstract* xrServer::ID_to_entity(ALife::_OBJECT_ID ID)
{
    if (ALife::INVALID_OBJECT_ID==ID)
    {
        return nullptr;
    }
    xrS_entities::iterator I = entities.find(ID);
    if (entities.end()!=I)
    {
        return I->second;
    }
    return nullptr;
}

//--------------------------------------------------------------------
CSE_Abstract* xrServer::entity_Create(const char* name)
{
    return F_entity_Create(name);
}

void xrServer::entity_Destroy(CSE_Abstract*& P, bool release_id)
{
#ifdef DEBUG
    if (dbg_net_Draw_Flags.test(dbg_destroy))
    {
        Msg("xrServer::entity_Destroy : [%d][%s][%s]", P->ID, P->name(), P->name_replace());
    }
#endif
    R_ASSERT(P);
    entities.erase(P->ID);
    if (release_id)
        FreeID(P->ID, Device.TimerAsync());

    if (P->owner && P->owner->owner == P)
    {
        P->owner->owner = nullptr;
    }

    P->owner = nullptr;
    if (!ai().get_alife() || !P->m_bALifeControl)
    {
        F_entity_Destroy(P);
    }
}

//--------------------------------------------------------------------
CSE_Abstract* xrServer::GetEntity(u32 Num)
{
    if (Num >= entities.size())
    {
        return nullptr;
    }

    auto Iter = entities.begin();
    std::advance(Iter, Num);
    return Iter->second;
}

#ifdef DEBUG

static bool _ve_initialized = false;
static bool _ve_use = true;

bool xrServer::verify_entities() const
{
    if (!_ve_initialized)
    {
        _ve_initialized = true;
    }
    if (!_ve_use)
    {
        return true;
    }

    xrS_entities::const_iterator I = entities.begin();
    xrS_entities::const_iterator E = entities.end();
    for (; I != E; ++I) {
        VERIFY2(I->first != ALife::INVALID_OBJECT_ID,"SERVER : Invalid entity id as a map key - ALife::INVALID_OBJECT_ID");
        VERIFY2(I->second,"SERVER : Null entity object in the map");
        VERIFY3(I->first == I->second->ID,"SERVER : ID mismatch - map key doesn't correspond to the real entity ID", I->second ? I->second->name_replace() : "");
        verify_entity(I->second);
    }
    return (true);
}

void xrServer::verify_entity(const CSE_Abstract* entity) const
{
    if (!IsGameTypeSingle())
    {
        return;
    }

    VERIFY(entity->m_wVersion != 0);

    if (entity->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        xrS_entities::const_iterator J = entities.find(entity->ID_Parent);
        if (J != entities.end())
        {
            VERIFY3(J->second, "SERVER : Null entity object in the map", entity->name_replace());
            VERIFY3(J->first == J->second->ID, "SERVER : ID mismatch - map key doesn't correspond to the real entity ID", J->second ? J->second->name_replace() : "");
            VERIFY3(std::ranges::find(J->second->children, entity->ID) != J->second->children.end(), "SERVER : Parent/Children relationship mismatch - Object has parent, but corresponding parent doesn't have children", J->second ? J->second->name_replace() : "");
        }
    }

    for (auto ID : entity->children) {
        VERIFY3(ID != ALife::INVALID_OBJECT_ID,"SERVER : Invalid entity children id - ALife::INVALID_OBJECT_ID",entity->name_replace());
        xrS_entities::const_iterator J = entities.find(ID);
        VERIFY3(J != entities.end(),"SERVER : Cannot find children in the map",entity->name_replace());
        VERIFY3(J->second,"SERVER : Null entity object in the map",entity->name_replace());
        VERIFY3(J->first == J->second->ID,"SERVER : ID mismatch - map key doesn't correspond to the real entity ID", J->second ? J->second->name_replace() : "");
        VERIFY3(J->second->ID_Parent == entity->ID,"SERVER : Parent/Children relationship mismatch - Object has children, but children doesn't have parent", J->second ? J->second->name_replace() : "");
    }
}

#endif // DEBUG

extern s32 g_sv_dm_dwFragLimit;
extern s32 g_sv_ah_dwArtefactsNum;
extern s32 g_sv_dm_dwTimeLimit;
extern int g_sv_ah_iReinforcementTime;
extern int g_sv_mp_iDumpStatsPeriod;
extern bool g_bCollectStatisticData;

// xr_token game_types[];
const char* GameTypeToString(EGameIDs gt, bool bShort);

void xrServer::GetServerInfo(CServerInfo* si)
{
    string32 tmp;
    string256 tmp256;

    si->AddItem("Server port", _itoa(GetPort(), tmp, 10), RGB(128, 128, 255));
    const char* time = InventoryUtilities::GetTimeAsString(Device.dwTimeGlobal, InventoryUtilities::etpTimeToSecondsAndDay).c_str();
    si->AddItem("Uptime", time, RGB(255, 228, 0));

    xr_strcpy(tmp256, GameTypeToString(game->Type(), true));
    if (game->Type() == eGameIDDeathmatch || game->Type() == eGameIDTeamDeathmatch)
    {
        xr_strcat(tmp256, " [");
        xr_strcat(tmp256, _itoa(g_sv_dm_dwFragLimit, tmp, 10));
        xr_strcat(tmp256, "] ");
    }
    else if (game->Type() == eGameIDArtefactHunt || game->Type() == eGameIDCaptureTheArtefact)
    {
        xr_strcat(tmp256, " [");
        xr_strcat(tmp256, _itoa(g_sv_ah_dwArtefactsNum, tmp, 10));
        xr_strcat(tmp256, "] ");
    }

    xr_strcat(tmp256, " time limit [");
    xr_strcat(tmp256, _itoa(g_sv_dm_dwTimeLimit, tmp, 10));
    xr_strcat(tmp256, "] ");

    if (game->Type() == eGameIDArtefactHunt || game->Type() == eGameIDCaptureTheArtefact)
    {
        xr_strcat(tmp256, " RT [");
        xr_strcat(tmp256, _itoa(g_sv_ah_iReinforcementTime, tmp, 10));
        xr_strcat(tmp256, "]");
    }
    si->AddItem("Game type", tmp256, RGB(128, 255, 255));

    if (g_pGameLevel)
    {
        time = InventoryUtilities::GetGameTimeAsString(InventoryUtilities::etpTimeToMinutes).c_str();
        xr_strcpy(tmp256, time);

        if (g_sv_mp_iDumpStatsPeriod > 0)
        {
            xr_strcat(tmp256, " statistic [");
            xr_strcat(tmp256, _itoa(g_sv_mp_iDumpStatsPeriod, tmp, 10));
            xr_strcat(tmp256, "]");
            if (g_bCollectStatisticData)
            {
                xr_strcat(tmp256, "[weapons]");
            }
        }
        si->AddItem("Game time", tmp256, RGB(205, 228, 178));

        // FPS
        string32 FPSText = {};
        xr_strcat(FPSText, itoa((int)(1.f / Device.fTimeDelta), tmp, 10));
        si->AddItem("FPS", FPSText, RGB(205, 228, 178));
    }
}

void xrServer::AddCheater(shared_str const& reason, ClientID const& cheaterID)
{
    CheaterToKick NewCheater;
    NewCheater.reason = reason;
    NewCheater.cheater_id = cheaterID;
    m_cheaters.push_back(NewCheater);
}

void xrServer::KickCheaters()
{
    for (const CheaterToKick& ID : m_cheaters)
    {
        IClient* TempClient = GetClientByID(ID.cheater_id);
        if (!TempClient)
        {
            Msg("! ERROR: KickCheaters: client [%u] not found", ID.cheater_id.value());
            continue;
        }
        ClientID TempClientID = TempClient->ID;
        DisconnectClient(TempClient, ID.reason.c_str());

        NET_Packet P;
        P.w_begin(M_GAMEMESSAGE);
        P.w_u32(GAME_EVENT_SERVER_STRING_MESSAGE);
        P.w_stringZ(ID.reason.c_str() + 2);
        Level().Server->SendBroadcast(TempClientID, P);
    }
    m_cheaters.clear();
}

void xrServer::MakeScreenshot(ClientID const& admin_id, ClientID const& cheater_id)
{
    if ((cheater_id == SV_Client->ID) && g_dedicated_server)
    {
        return;
    }
    for (int i = 0; i < sizeof(m_screenshot_proxies) / sizeof(clientdata_proxy*); ++i)
    {
        if (!m_screenshot_proxies[i]->is_active())
        {
            m_screenshot_proxies[i]->make_screenshot(admin_id, cheater_id);
            Msg("* admin [%u] is making screeshot of client [%u]", admin_id.value(), cheater_id.value());
            return;
        }
    }
    Msg("! ERROR: SV: not enough file transfer proxies for downloading screenshot, please try later ...");
}
void xrServer::MakeConfigDump(ClientID const& admin_id, ClientID const& cheater_id)
{
    if ((cheater_id == SV_Client->ID) && g_dedicated_server)
    {
        return;
    }
    for (int i = 0; i < sizeof(m_screenshot_proxies) / sizeof(clientdata_proxy*); ++i)
    {
        if (!m_screenshot_proxies[i]->is_active())
        {
            m_screenshot_proxies[i]->make_config_dump(admin_id, cheater_id);
            Msg("* admin [%u] is making config dump of client [%u]", admin_id.value(), cheater_id.value());
            return;
        }
    }
    Msg("! ERROR: SV: not enough file transfer proxies for downloading file, please try later ...");
}


void xrServer::initialize_screenshot_proxies()
{
    for (int i = 0; i < sizeof(m_screenshot_proxies) / sizeof(clientdata_proxy*); ++i)
    {
        m_screenshot_proxies[i] = new clientdata_proxy(m_file_transfers);
    }
}
void xrServer::deinitialize_screenshot_proxies()
{
    for (int i = 0; i < sizeof(m_screenshot_proxies) / sizeof(clientdata_proxy*); ++i)
    {
        xr_delete(m_screenshot_proxies[i]);
    }
}

struct PlayerInfoWriter
{
    NET_Packet* dest;
    void operator()(IClient* C)
    {
        xrClientData* TempClient = smart_cast<xrClientData*>(C);
        if (!TempClient)
        {
            return;
        }

        dest->w_clientID(TempClient->ID);
        dest->w_stringZ(TempClient->m_cAddress.to_string().c_str());
        dest->w_stringZ(TempClient->m_cdkey_digest);
    }
};

void xrServer::SendPlayersInfo(ClientID const& to_client)
{
    PlayerInfoWriter tmp_functor;
    NET_Packet tmp_packet;
    tmp_packet.w_begin(M_GAMEMESSAGE);
    tmp_packet.w_u32(GAME_EVENT_PLAYERS_INFO_REPLY);
    tmp_functor.dest = &tmp_packet;
    ForEachClientDo(tmp_functor);
    SendTo(to_client, tmp_packet, net_flags(true, true));
}
