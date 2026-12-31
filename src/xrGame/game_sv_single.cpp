#include "StdAfx.h"
#include "game_sv_single.h"
#include "InventoryOwner.h"
#include "alife_registry_container.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "xrServer_Objects_ALife_Items.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "alife_graph_registry.h"
#include "alife_time_manager.h"
#include "object_broker.h"
#include "GamePersistent.h"
#include "xrServer.h"
#include "../xrEngine/x_ray.h"
#include "../xrEngine/Engine.h"
#include "ui/UILoadingScreen.h"
#include "Level.h"
#include "map_manager.h"
#include "GametaskManager.h"
#include "relation_registry.h"
#include "Actor.h"
#include "CustomDevice.h"
#include "ui/UIGameCustom.h"
#include "MainMenu.h"
#include "pch_script.h"

game_sv_Single::game_sv_Single()
{
    m_type = eGameIDSingle;
}

void game_sv_Single::Create(shared_str& options)
{
    inherited::Create(options);

#ifndef NO_SINGLE
    if (strstr(*options,"/alife"))
        m_alife_simulator = new CALifeSimulator(&server(),&options);
#endif //#ifndef NO_SINGLE

    switch_Phase(GAME_PHASE_INPROGRESS);
}

void game_sv_Single::OnCreate(ALife::_OBJECT_ID id_who)
{
    if (!m_alife_simulator)
        return;

    CSE_Abstract* E = server().ID_to_entity(id_who);
    if (!E || !E->m_bALifeControl)
        return;

    CSE_ALifeObject* object = E->cast_alife_object();
    if (!object)
        return;

    object->m_bOnline = true;
    if (object->ID_Parent == ALife::INVALID_OBJECT_ID)
    {
        alife().create(object);
        return;
    }

    CSE_ALifeDynamicObject* parent = alife().objects().object(object->ID_Parent, true);
    if (parent && (smart_cast<CSE_ALifeTraderAbstract*>(parent) ||
        smart_cast<CSE_ALifeInventoryBox*>(parent) || parent->cast_inventory_item()))
        alife().create(object);
    else
        object->m_bALifeControl = false;
}

void game_sv_Single::OnEvent(NET_Packet& P, u16 type, u32 time, ClientID sender)
{
    if (type != GAME_EVENT_PLAYER_READY)
        inherited::OnEvent(P, type, time, sender);
}

void game_sv_Single::OnPlayerConnect(ClientID id_who)
{
    inherited::OnPlayerConnect(id_who);

    xrClientData* client = server().ID_to_client(id_who);
    if (!client || !client->ps || client->owner)
        return;

    bool duplicate = false;
    CSE_ALifeDynamicObject* player = GetPlayer(id_who, duplicate);
    if (duplicate)
        return;
    if (client == server().GetServerClient())
    {
        client->owner = player;
        if (player)
            client->ps->SetGameID(player->ID);
        return;
    }

    const char* section = pSettings->section_exist("mp_actor") ? "mp_actor" : "actor";
    player = SpawnPlayer(id_who, section, player);
    Msg("* [Server] Player for client [%u][%s]: %s", id_who.value(), client->ps->getName(),
        player ? player->name() : "spawn failed");
}

CSE_ALifeDynamicObject* game_sv_Single::SpawnPlayer(ClientID id, const char* section, CSE_ALifeDynamicObject* Eold)
{
    xrClientData* client = server().ID_to_client(id);
    if (!client || !client->ps)
        return nullptr;

    CSE_ALifeCreatureActor* host = m_alife_simulator ? alife().graph().actor() : nullptr;
    const CObject* hostObject = host ? Level().Objects.net_Find(host->ID) : Level().CurrentEntity();
    if (!hostObject && !host)
        return nullptr;

    Fvector position = hostObject ? hostObject->Position() : host->o_Position;
    u32 levelVertex = host ? host->m_tNodeID : u32(-1);
    GameGraph::_GRAPH_ID gameVertex = host ? host->m_tGraphID : GameGraph::_GRAPH_ID(-1);
    if (ai().get_level_graph() && ai().level_graph().has_nodes() && ai().get_cross_table())
    {
        if (ai().level_graph().valid_vertex_position(position))
        {
            const u32 vertex = ai().level_graph().vertex_id(position);
            if (ai().level_graph().valid_vertex_id(vertex))
            {
                levelVertex = vertex;
                gameVertex = ai().cross_table().vertex(vertex).game_vertex_id();
            }
        }

        Fvector candidate = position;
        if (hostObject)
            candidate.add(hostObject->Direction());
        else
            candidate.x += 2.f;

        if (ai().level_graph().valid_vertex_position(candidate))
        {
            const u32 vertex = ai().level_graph().vertex_id(candidate);
            if (ai().level_graph().valid_vertex_id(vertex))
            {
                position = candidate;
                levelVertex = vertex;
                gameVertex = ai().cross_table().vertex(vertex).game_vertex_id();
            }
        }
    }

    if (m_alife_simulator && (!ai().get_level_graph() || !ai().level_graph().has_nodes() ||
        !ai().level_graph().valid_vertex_id(levelVertex) || !ai().game_graph().valid_vertex_id(gameVertex)))
        return nullptr;

    if (Eold)
    {
        CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(Eold);
        if (!actor || !actor->g_Alive() || (Eold->owner && Eold->owner != client && Eold->owner->owner == Eold))
            return nullptr;

        actor->m_guid = client->guid;
        if (Eold->m_bOnline)
        {
            if (server().ID_to_entity(Eold->ID) != Eold)
                return nullptr;

            // The connection sends the whole world after this call, including the existing actor.
            Eold->s_flags.set(M_SPAWN_OBJECT_ASPLAYER, true);
        }
        else
        {
            if (!m_alife_simulator || !ai().game_graph().valid_vertex_id(Eold->m_tGraphID))
                return nullptr;

            if (ai().game_graph().vertex(Eold->m_tGraphID)->level_id() != ai().game_graph().vertex(gameVertex)->level_id() ||
                Eold->o_Position.distance_to(position) > 30.f)
            {
                if (Eold->m_tGraphID != gameVertex)
                    alife().graph().change(Eold, Eold->m_tGraphID, gameVertex);
                Eold->o_Position = position;
                Eold->m_tNodeID = levelVertex;
            }

            const Flags16 flags = Eold->s_flags;
            Eold->can_switch_online(true);
            Eold->m_bOnline = true;
            Eold->s_flags.set(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER | M_SPAWN_UPDATE, true);

            NET_Packet P;
            if (!server().Process_spawn(P, id, Eold))
            {
                Eold->s_flags = flags;
                Eold->can_switch_online(false);
                Eold->m_bOnline = false;
                return nullptr;
            }
            Eold->add_online(true);
        }
    }
    else
    {
        CSE_Abstract* entity = nullptr;
        if (m_alife_simulator)
        {
            // IX-Ray's native spawn path registers ALife, initializes game/story IDs and
            // generates the specific-character supplies of the loaded game edition.
            CALifeSimulatorBase::SSpawnIdentity identity;
            identity.Guid = client->guid;
            entity = alife().spawn_item_online(section, position, levelVertex, gameVertex, id, &identity);
        }
        else
        {
            entity = spawn_begin(section);
            if (!entity)
                return nullptr;

            entity->o_Position = position;
            entity->set_name_replace(client->ps->getName());
            if (CSE_ALifeDynamicObject* actor = entity->cast_alife_dynamic_object())
            {
                actor->m_tNodeID = levelVertex;
                actor->m_tGraphID = gameVertex;
            }
            if (CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(entity))
                actor->m_guid = client->guid;
            entity->s_flags.assign(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER | M_SPAWN_UPDATE);
            entity = spawn_end(entity, id);
        }

        Eold = entity ? entity->cast_alife_dynamic_object() : nullptr;
        if (!Eold)
            return nullptr;
    }

    Eold->can_switch_offline(false);
    Eold->set_name_replace(client->ps->getName());
    Eold->owner = client;
    client->owner = Eold;
    client->ps->SetGameID(Eold->ID);
    signal_Syncronize();
    return Eold;
}

CSE_ALifeDynamicObject* game_sv_Single::GetPlayer(ClientID id, bool& duplicate)
{
    xrClientData* client = server().ID_to_client(id);
    if (!client)
        return nullptr;

    if (client == server().GetServerClient())
    {
        if (m_alife_simulator)
            return alife().graph().actor();

        for (const auto& [id, entity] : server().GetEntities())
        {
            if (entity && entity->s_name == "actor")
                return smart_cast<CSE_ALifeCreatureActor*>(entity);
        }
        return nullptr;
    }

    // Steam and trusted-LAN identities occupy separate GUID ranges.
    const u64 guid = client->guid;
    if (!m_alife_simulator || !guid)
        return nullptr;

    const bool steam = !(guid & NET_LAN_GUID_FLAG);
    string64 storyId;
    xr_sprintf(storyId, "actor_remote_steam_%llu", static_cast<unsigned long long>(guid));
    const shared_str identity(storyId);
    CSE_ALifeCreatureActor* player = nullptr;
    for (const auto& entry : alife().objects().objects())
    {
        CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(entry.second);
        if (!actor || actor == alife().graph().actor())
            continue;

        if (actor->m_guid != guid &&
            !(steam && !actor->m_guid && actor->m_script_story_ID == identity))
            continue;
        if (player)
        {
            Msg("! Multiple saved actors for client [%u]", id.value());
            duplicate = true;
            return nullptr;
        }
        player = actor;
    }

    return player;
}

void game_sv_Single::OnPlayerConnectFinished(ClientID id_who)
{
    PROF_EVENT("game_sv_Single::OnPlayerConnectFinished");
    xrClientData* client = server().ID_to_client(id_who);
    if (!client || !client->ps || !client->owner || !client->net_Accepted)
        return;

    client->ps->SetGameID(client->owner->ID);
    client->net_Ready = true;

    if (client != server().GetServerClient())
    {
        for (const auto& [id, entity] : server().GetEntities())
        {
            if (!entity || !entity->cast_item_detector())
                continue;

            CObject* object = Level().Objects.net_Find(id);
            CInventoryItem* item = object ? object->cast_inventory_item() : nullptr;
            CCustomDevice* device = item ? item->cast_custom_device() : nullptr;
            if (!device || device->getDestroy() || !device->H_Parent() ||
                device->GetState() == CHUDState::eHidden)
                continue;

            NET_Packet P;
            CGameObject::u_EventGen(P, GE_WPN_STATE_CHANGE, id);
            P.w_u8(device->GetState());
            server().SendTo(id_who, P, net_flags(true, true));
        }
    }

    if (client != server().GetServerClient() && m_alife_simulator)
    {
        RELATION_REGISTRY::net_Export(id_who);
        NET_Packet P;
        P.w_begin(M_SERVER_INFO_PORTIONS);
        P.w_u8(true); // First packet replaces the guest's story registry.

        const auto* info = alife().registry().get<CInfoPortionRegistry>().object(0, true);
        if (info)
        {
            for (const INFO_DATA& entry : info->Data)
            {
                if (!entry.info_id.size() || CInventoryOwner::IsLocalInfo(entry.info_id))
                    continue;

                const u32 size = entry.info_id.size() + 1 + sizeof(u64);
                if (size + sizeof(u16) + sizeof(u8) > NET_PacketSizeLimit)
                    continue;

                if (P.w_tell() + size > NET_PacketSizeLimit)
                {
                    server().SendTo(id_who, P, net_flags(true, true));
                    P.w_begin(M_SERVER_INFO_PORTIONS);
                    P.w_u8(false);
                }

                P.w_stringZ(entry.info_id);
                P.w_u64(entry.receive_time);
            }
        }
        server().SendTo(id_who, P, net_flags(true, true));

        P.w_begin(M_SV_MAP_LOCATIONS);
        if (Level().MapManager().net_Export(P))
            server().SendTo(id_who, P, net_flags(true, true));
        else
            Msg("! Map location snapshot exceeds packet limit");

        {
            xrCriticalSectionGuard guard(g_gameNewsLock);

            auto& news_registry = alife().registry().get<CGameNewsRegistry>();
            GAME_NEWS_VECTOR history;
            if (const auto* news = news_registry.object(ALife::INVALID_OBJECT_ID, true))
                history = *news;
            if (const auto* personal = news_registry.object(client->owner->ID, true))
                history.insert(history.end(), personal->begin(), personal->end());
            std::stable_sort(history.begin(), history.end(),
                [](const GAME_NEWS_DATA& a, const GAME_NEWS_DATA& b) { return a.receive_time < b.receive_time; });

            P.w_begin(M_SV_GAME_NEWS);
            P.w_bool(true);
            for (const GAME_NEWS_DATA& news : history)
            {
                const u32 size = news.news_caption.size() + news.news_text.size() + news.texture_name.size() +
                    3 + sizeof(u8) + sizeof(u64) + sizeof(s32) + sizeof(Frect);
                if (size + sizeof(u16) + sizeof(u8) > NET_PacketSizeLimit)
                {
                    Msg("! PDA news record exceeds packet limit");
                    continue;
                }
                if (P.w_tell() + size > NET_PacketSizeLimit)
                {
                    server().SendTo(id_who, P, net_flags(true, true));
                    P.w_begin(M_SV_GAME_NEWS);
                    P.w_bool(false);
                }
                P.w_u8(news.m_type);
                P.w_u64(news.receive_time);
                P.w_s32(news.show_time);
                P.w_stringZ(news.news_caption);
                P.w_stringZ(news.news_text);
                P.w_stringZ(news.texture_name);
                P.w(&news.tex_rect, sizeof(Frect));
            }
            server().SendTo(id_who, P, net_flags(true, true));
        }

        P.w_begin(M_SV_GAME_TASKS);
        if (Level().GameTaskManager()->net_Export(P))
            server().SendTo(id_who, P, net_flags(true, true));
        else
            Msg("! Game task snapshot exceeds packet limit");
    }

    signal_Syncronize();
}

bool game_sv_Single::OnTouch(ALife::_OBJECT_ID eid_who, ALife::_OBJECT_ID eid_what)
{
    CSE_Abstract* e_who = m_server->ID_to_entity(eid_who); VERIFY(e_who);
    CSE_Abstract* e_what = m_server->ID_to_entity(eid_what); VERIFY(e_what);

    if (ai().get_alife() && ai().alife().graph().has_level()) {
        CSE_ALifeInventoryItem *l_tpALifeInventoryItem = smart_cast<CSE_ALifeInventoryItem*> (e_what);
        CSE_ALifeDynamicObject *l_tpDynamicObject = smart_cast<CSE_ALifeDynamicObject*> (e_who);

        if (
                l_tpALifeInventoryItem &&
                l_tpDynamicObject &&
                ai().alife().graph().level().object(l_tpALifeInventoryItem->base()->ID,true) &&
                ai().alife().objects().object(e_who->ID,true) &&
                ai().alife().objects().object(e_what->ID,true)
            )
            alife().graph().attach(*e_who,l_tpALifeInventoryItem,l_tpDynamicObject->m_tGraphID,false,false);
#ifdef DEBUG
        else
            if (psAI_Flags.test(aiALife)) {
                Msg("Cannot attach object [%s][%s][%d] to object [%s][%s][%d]",e_what->name_replace(),*e_what->s_name,e_what->ID,e_who->name_replace(),*e_who->s_name,e_who->ID);
            }
#endif
    }

    return true;
}

void game_sv_Single::OnDetach(ALife::_OBJECT_ID eid_who, ALife::_OBJECT_ID eid_what)
{
    if (ai().get_alife() && ai().alife().graph().has_level())
    {
        CSE_Abstract* e_who = m_server->ID_to_entity(eid_who); VERIFY(e_who);
        CSE_Abstract* e_what = m_server->ID_to_entity(eid_what); VERIFY(e_what);

        CSE_ALifeInventoryItem *l_tpALifeInventoryItem = smart_cast<CSE_ALifeInventoryItem*>(e_what);
        if (!l_tpALifeInventoryItem)
            return;

        CSE_ALifeDynamicObject *l_tpDynamicObject = smart_cast<CSE_ALifeDynamicObject*>(e_who);
        if (!l_tpDynamicObject)
            return;

        if (
                ai().alife().objects().object(e_who->ID,true) &&
                !ai().alife().graph().level().object(l_tpALifeInventoryItem->base()->ID,true) &&
                ai().alife().objects().object(e_what->ID,true)
            )
            alife().graph().detach(*e_who,l_tpALifeInventoryItem,l_tpDynamicObject->m_tGraphID,false,false);
        else {
            if (!ai().alife().objects().object(e_what->ID,true)) {
                auto id = l_tpALifeInventoryItem->base()->ID_Parent;
                l_tpALifeInventoryItem->base()->ID_Parent = ALife::INVALID_OBJECT_ID;

                CSE_ALifeDynamicObject *dynamic_object = smart_cast<CSE_ALifeDynamicObject*>(e_what);
                VERIFY(dynamic_object);
                dynamic_object->m_tNodeID = l_tpDynamicObject->m_tNodeID;
                dynamic_object->m_tGraphID = l_tpDynamicObject->m_tGraphID;
                dynamic_object->m_bALifeControl = true;
                dynamic_object->m_bOnline = true;
                alife().create(dynamic_object);
                l_tpALifeInventoryItem->base()->ID_Parent = id;
            }
#ifdef DEBUG
            else
                if (psAI_Flags.test(aiALife)) {
                    Msg("Cannot detach object [%s][%s][%d] from object [%s][%s][%d]",l_tpALifeInventoryItem->base()->name_replace(),*l_tpALifeInventoryItem->base()->s_name,l_tpALifeInventoryItem->base()->ID,l_tpDynamicObject->base()->name_replace(),l_tpDynamicObject->base()->s_name.c_str(), l_tpDynamicObject->ID);
                }
#endif
        }
    }
}


void game_sv_Single::SetGameTimeFactor(const float fTimeFactor)
{
    if (ai().get_alife() && ai().alife().initialized())
        return(alife().time_manager().set_time_factor(fTimeFactor));

    return(inherited::SetGameTimeFactor(fTimeFactor));
}

ALife::_TIME_ID game_sv_Single::GetEnvironmentGameTime()
{
    if (ai().get_alife() && ai().alife().initialized())
        return(alife().time_manager().game_time());

    return(inherited::GetGameTime());
}

float game_sv_Single::GetEnvironmentGameTimeFactor()
{
    return inherited::GetGameTimeFactor();
}

void game_sv_Single::SetEnvironmentGameTimeFactor(const float fTimeFactor)
{
    return inherited::SetGameTimeFactor(fTimeFactor);
}

bool game_sv_Single::change_level(NET_Packet &net_packet, ClientID sender)
{
    if (ai().get_alife())
        return alife().change_level(net_packet);
    return inherited::change_level(net_packet, sender);
}

void game_sv_Single::save_game(NET_Packet &net_packet, ClientID sender)
{
    if (!ai().get_alife() || !alife().initialized())
        return;

    shared_str game_name;
    if (!alife().save(net_packet, game_name))
        return;

    if (MainMenu() && !g_dedicated_server)
    {
        string_path filename;
        xr_strconcat(filename, game_name.c_str(), ".dds");
        string_path path;
        FS.update_path(path, "$game_saves$", filename);
        MainMenu()->Screenshot(IRender_interface::SM_FOR_GAMESAVE, path);
    }

    const IClient* host = server().GetServerClient();
    if (host && sender == host->ID)
    {
        if (CurrentGameUI() && EngineExternal()[EEngineExternalUI::UseSavedGameStatic])
            CurrentGameUI()->AddHudMessage("st_game_saved", game_name.c_str(), "game_saved");
        return;
    }

    NET_Packet reply;
    reply.w_begin(M_SAVE_GAME);
    reply.w_stringZ(game_name);
    server().SendTo(sender, reply, net_flags(true, true));
}

bool game_sv_Single::load_game(NET_Packet &net_packet, ClientID sender)
{
    if (!ai().get_alife())
        return (inherited::load_game(net_packet,sender));
    shared_str game_name;
    net_packet.r_stringZ(game_name);
    return (alife().load_game(*game_name,true));
}

void game_sv_Single::reload_game(NET_Packet &net_packet, ClientID sender)
{
}

void game_sv_Single::sls_default()
{
    if (SpawnResourceEnabled)
        alife().update_switch();
}

shared_str game_sv_Single::level_name(const shared_str &server_options) const
{
    if (!ai().get_alife())
        return inherited::level_name(server_options);

    return alife().level_name();
}

void game_sv_Single::on_death(CSE_Abstract *e_dest, CSE_Abstract *e_src)
{
    if (ai().get_alife())
        alife().on_death(e_dest, e_src);

    inherited::on_death(e_dest, e_src);
}

void game_sv_Single::restart_simulator(const char* saved_game_name)
{
    PROF_EVENT("restart_simulator");
    shared_str &options = *alife().server_command_line();

    {
        xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());
        Level().remove_objects();
        m_alife_simulator->destroy();
        xr_delete(m_alife_simulator);
        server().clear_ids();
    }

    xr_strcpy(g_pGamePersistent->m_game_params.m_game_or_spawn,saved_game_name);
    xr_strcpy(g_pGamePersistent->m_game_params.m_new_or_load,"load");

    pApp->SetLoadingScreen(new UILoadingScreen());
    pApp->LoadBegin();
    m_alife_simulator = new CALifeSimulator(&server(),&options);
    g_pGamePersistent->SetLoadStageTitle("st_client_synchronising");
    pApp->LoadForceFinish();
    g_pGamePersistent->LoadTitle();
    Device.PreCache(60, true, true);
    pApp->LoadEnd();
}
