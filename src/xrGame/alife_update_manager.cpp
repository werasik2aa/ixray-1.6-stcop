////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_update_manager.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator update manager
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "alife_update_manager.h"
#include "alife_simulator_header.h"
#include "alife_time_manager.h"
#include "alife_graph_registry.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "game_graph.h"
#include "alife_schedule_registry.h"
#include "alife_spawn_registry.h"
#include "alife_object_registry.h"
#include "ef_storage.h"
#include "xrServer.h"
#include "Level.h"
#include "Creature.h"
#include "movement_manager.h"
#include "restricted_object.h"
#include "graph_engine.h"
#include "../xrEngine/x_ray.h"
#include "restriction_space.h"
#include "../xrEngine/string_table.h"

using namespace ALife;
using namespace luabind; //Alundaio

extern string_path g_last_saved_game;

class CSwitchPredicate
{
private:
    CALifeSwitchManager *m_switch_manager;

public:
    IC CSwitchPredicate(CALifeSwitchManager *switch_manager)
    {
        m_switch_manager = switch_manager;
    }

    IC bool operator() (CALifeLevelRegistry::_iterator &i, u64 cycle_count, bool) const
    {
        if ((*i).second->m_switch_counter == cycle_count)
            return (false);

        (*i).second->m_switch_counter = cycle_count;
        return (true);
    }

    IC void operator() (CALifeLevelRegistry::_iterator &i, u64 cycle_count) const
    {
#if defined(IXRAY_UNIT_TEST)
        m_switch_manager->SwitchStats.Candidates.fetch_add(1, std::memory_order_relaxed);
#endif
        m_switch_manager->switch_object((*i).second);
    }
};

CALifeUpdateManager::CALifeUpdateManager(xrServer *server, const char* section) :
    CALifeSwitchManager(server,section),
    CALifeSurgeManager(server,section),
    CALifeStorageManager(server,section),
    CALifeSimulatorBase(server,section)
{
    shedule.t_min = pSettings->r_s32(section,"schedule_min");
    shedule.t_max = pSettings->r_s32(section,"schedule_max");
    shedule_register();

    m_max_process_time = pSettings->r_s32(section,"process_time");
    m_update_monster_factor = pSettings->r_float(section,"update_monster_factor");
    m_objects_per_update = pSettings->r_u32(section,"objects_per_update");
    m_changing_level = false;
    m_first_time = true;

    LoadCallbackGlobals(m_isOnBeforeChangeLevel, m_onBeforeChangeLevelName, "OnBeforeChangeLevel");
}

CALifeUpdateManager::~CALifeUpdateManager()
{
    shedule_unregister();
    SeqParallelRemove(
        xr_delegate<void()>(
            this,
            &CALifeUpdateManager::update
        )
    );
}

float CALifeUpdateManager::shedule_Scale()
{
    return (.5f); // (schedule_min + schedule_max)*0.5f
}

void CALifeUpdateManager::update_switch()
{
    init_ef_storage();
#if defined(IXRAY_UNIT_TEST)
    UpdateStats.SwitchPasses.fetch_add(1, std::memory_order_relaxed);
#endif

    PROF_EVENT("ALife/switch");
    graph().level().update(CSwitchPredicate(this), Device.dwPrecacheFrame > 0);
}

void CALifeUpdateManager::update_scheduled(bool init_ef)
{
    if (init_ef)
        init_ef_storage();
#if defined(IXRAY_UNIT_TEST)
    UpdateStats.ScheduledPasses.fetch_add(1, std::memory_order_relaxed);
#endif

    PROF_EVENT("ALife/scheduled");
    scheduled().update();
}

void CALifeUpdateManager::update()
{
    if (!m_server)
        return;

    PROF_EVENT("AI: A-Life Update");
#if defined(IXRAY_UNIT_TEST)
    UpdateStats.UpdateCalls.fetch_add(1, std::memory_order_relaxed);
#endif
    update_switch();
    update_scheduled(false);
}

void CALifeUpdateManager::new_game_for_editor()
{
    Msg("* Creating new game...");
    unload();
    reload(m_section);
    spawns().load_from_editor();
    graph().on_load();
    server().PerformIDgen(0x0000);
    time_manager().init(m_section);
    VERIFY(can_register_objects());

    can_register_objects(false);
    spawn_new_objects();
    can_register_objects(true);

    CALifeObjectRegistry::OBJECT_REGISTRY::iterator I = objects().objects().begin();
    CALifeObjectRegistry::OBJECT_REGISTRY::iterator E = objects().objects().end();
    for (; I != E; ++I)
        (*I).second->on_register();

    Msg("* New game is successfully created!");
}

void CALifeUpdateManager::shedule_Update(u32 dt)
{
    if (!m_server)
        return;

    if (ai().get_game_graph() == nullptr || !Level().HasLevelResource(ELevelResource::Spawn))
        return;
    ISheduled::shedule_Update(dt);

    if (!initialized())
        return;

    if (!m_first_time)
    {
        SeqParallelPush(xr_delegate<void()>(this, &CALifeUpdateManager::update));
        return;
    }

    m_first_time = false;

    PROF_EVENT("ALife/update");
    update();
}

void CALifeUpdateManager::set_process_time(int microseconds)
{
    const float SwitchBudgetSeconds = float(microseconds) * (1.f - update_monster_factor()) / 1000000.f;
    graph().set_process_time(SwitchBudgetSeconds);
}

void CALifeUpdateManager::objects_per_update(const u32 &objects_per_update)
{
    scheduled().objects_per_update(objects_per_update);
}

void CALifeUpdateManager::init_ef_storage() const
{
    ai().ef_storage().alife_evaluation(true);
}

bool CALifeUpdateManager::change_level(NET_Packet& net_packet)
{
    if (!m_server || m_changing_level || !graph().actor() ||
        net_packet.r_elapsed() != sizeof(GameGraph::_GRAPH_ID) + sizeof(u32) + 2 * sizeof(Fvector))
        return false;

    if (m_isOnBeforeChangeLevel)
    {
        luabind::functor<void> funct;
        R_ASSERT2(ai().script_engine().functor(m_onBeforeChangeLevelName, funct), "failed to get OnBeforeChangeLevel callback");
        funct(&net_packet);
    }

    if (net_packet.r_elapsed() != sizeof(GameGraph::_GRAPH_ID) + sizeof(u32) + 2 * sizeof(Fvector))
        return false;

    const GameGraph::_GRAPH_ID vertex = net_packet.r_u16();
    const u32 node = net_packet.r_u32();
    const Fvector position = net_packet.r_vec3();
    const Fvector angles = net_packet.r_vec3();
    if (!ai().game_graph().valid_vertex_id(vertex) || node == u32(-1) || !_valid(position) || !_valid(angles))
        return false;

    m_changing_level = true;
    m_server->ServerSave(false);

    struct SavedLocation
    {
        CSE_ALifeObject* object;
        GameGraph::_GRAPH_ID graph;
        u32 node;
        Fvector position;
        Fvector angles;
        CSE_ALifeCreatureActor* actor;
        SRotation torso;
    };
    xr_vector<SavedLocation> locations;

    auto move_object = [&](CSE_ALifeObject* object, CSE_ALifeCreatureActor* actor = nullptr)
    {
        if (!object || std::ranges::any_of(locations, [object](const SavedLocation& location)
            { return location.object == object; }))
            return;

        locations.push_back({object, object->m_tGraphID, object->m_tNodeID, object->o_Position,
            object->o_Angle, actor, actor ? actor->o_torso : SRotation{}});
        object->m_tGraphID = vertex;
        object->m_tNodeID = node;
        object->o_Position = position;
        object->o_Angle = angles;
        if (actor)
        {
            actor->o_torso.yaw = angles.y;
            actor->o_torso.pitch = angles.x;
            actor->o_torso.roll = 0.f;
        }
    };

    auto move_player = [&](CSE_ALifeCreatureActor* actor)
    {
        move_object(actor, actor);
        if (actor->m_holderID != ALife::INVALID_OBJECT_ID)
            move_object(objects().object(actor->m_holderID, true));
    };

    CSE_ALifeCreatureActor* host = graph().actor();
    move_player(host);
    auto move_guest = [&](IClient* client)
    {
        xrClientData* CL = static_cast<xrClientData*>(client);
        if (!CL->flags.bConnected || !CL->net_Accepted || !CL->net_Ready)
            return;

        if (CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(CL->owner); actor && actor != host)
            move_player(actor);
    };
    m_server->ForEachClientDo(move_guest);

    string256 autosave_name;
    xr_strconcat(autosave_name, Core.UserName, " - ", g_pStringTable->translate("autosave").c_str());

    // Save the destination of all connected players and their holders, then restore
    // the running world's state until the server reconnect actually takes place.
    const bool saved = save(autosave_name, true, true);
    for (const SavedLocation& location : locations)
    {
        location.object->m_tGraphID = location.graph;
        location.object->m_tNodeID = location.node;
        location.object->o_Position = location.position;
        location.object->o_Angle = location.angles;
        if (location.actor)
            location.actor->o_torso = location.torso;
    }

    if (!saved || !load_game(autosave_name, true))
    {
        m_changing_level = false;
        return false;
    }

    Level().m_caServerOptions = *m_server_command_line;
    return true;
}

#include "../xrEngine/IGame_Persistent.h"
#include "GamePersistent.h"
#include "Actor.h"
#include "GamedataReloader.h"

void CALifeUpdateManager::new_game(const char* save_name)
{
    PROF_EVENT(__FUNCTION__);
    CGamedataReloader::Instance().Reset();
    g_pGamePersistent->SetLoadStageTitle("st_creating_new_game");
    g_pGamePersistent->LoadTitle();
    Msg("* Creating new game...");

    {
        PROF_EVENT("new_game: unload");
        unload();
    }
    {
        PROF_EVENT("new_game: reload");
        reload(m_section);
    }
    {
        PROF_EVENT("new_game: spawns");
        spawns().load(save_name);
    }
    {
        PROF_EVENT("new_game: graph on_load");
        graph().on_load();
    }

    if (!m_server)
    {
        // The guest loads the same spawn and graph; only the host generates the world.
        time_manager().init(m_section);
        ai().load(Level().name().c_str());
        return;
    }

    server().PerformIDgen(0x0000);
    time_manager().init(m_section);
    VERIFY(can_register_objects());

    can_register_objects(false);
    {
        PROF_EVENT("new_game: spawn_new_objects");
        spawn_new_objects();
    }
    can_register_objects(true);

    {
        PROF_EVENT("new_game: register objects");
        objects().PrepareSpawnIni();
        CALifeObjectRegistry::OBJECT_REGISTRY::iterator I = objects().objects().begin();
        CALifeObjectRegistry::OBJECT_REGISTRY::iterator E = objects().objects().end();
        for (; I != E; ++I)
        {
            (*I).second->on_register();
            pApp->LoadPulse();
        }
    }

    Msg("* New game is successfully created!");

    luabind::functor<void> funct;
    if (ai().script_engine().functor("alife_storage_manager.CALifeStorageManager_new_game", funct))
    {
        PROF_EVENT("new_game: script callback");
        funct((const char*)save_name);
    }

    static bool saveOnNewGame = EngineExternal()[EEngineExternalGame::EnableSaveOnNewGame];
    if (saveOnNewGame)
    {
        PROF_EVENT("new_game: save");
        save(save_name);
    }
}

void CALifeUpdateManager::load(const char* game_name, bool no_assert, bool new_only)
{
    PROF_EVENT("Load Alife Simulator");
    g_pGamePersistent->SetLoadStageTitle("st_loading_alife_simulator");
    g_pGamePersistent->LoadTitle();

#ifdef DEBUG
    Memory.mem_compact();
    //u32									memory_usage = Memory.mem_usage();
#endif

    if (m_server)
        xr_strcpy(g_last_saved_game,game_name);

    if (new_only || !CALifeStorageManager::load(game_name)) {
        R_ASSERT3(new_only || no_assert && xr_strlen(game_name),"Cannot find the specified saved game ",game_name);
        new_game(game_name);
    }

    if (g_pGameLevel)
        Level().OnAlifeSimulatorLoaded();

#ifdef DEBUG
    // Msg									("* Loading alife simulator is successfully completed (%7.3f Mb)",float(Memory.mem_usage() - memory_usage)/1048576.0);
#endif
    g_pGamePersistent->SetLoadStageTitle("st_server_connecting");
    g_pGamePersistent->LoadTitle(!GamePersistent().IsLoadTipShown, g_pGameLevel->name());
    extern void WaitLevelLoad();
    {
        PROF_EVENT("Load Alife Simulator: wait level_load");
        WaitLevelLoad();
    }
}

void CALifeUpdateManager::reload(const char* section)
{
    CALifeSimulatorBase::reload(section);
    set_process_time((int)m_max_process_time);
    objects_per_update(m_objects_per_update);
}

bool CALifeUpdateManager::load_game(const char* game_name, bool no_assert)
{
    if (!m_server)
        return false;

    {
        string_path temp,file_name;
        xr_strconcat(temp,game_name, IXRAY_DEF_SAVE_EXTENSION);
        FS.update_path(file_name,"$game_saves$",temp);
        if (!FS.exist(file_name))
        {
            R_ASSERT3(no_assert, "There is no saved game ", file_name);
            return (false);
        }
    }
    const xr_string previous = **m_server_command_line;
    xr_string options = game_name;
    options += "/single/alife/load";

    size_t pos = previous.find('/');
    for (u32 i = 0; i < 2 && pos != xr_string::npos; ++i)
        pos = previous.find('/', pos + 1);
    if (pos != xr_string::npos)
    {
        const size_t next = previous.find('/', pos + 1);
        const xr_string action = previous.substr(pos + 1, next == xr_string::npos ? next : next - pos - 1);
        if (action == "new" || action == "load")
            pos = next;
        if (pos != xr_string::npos)
            options += previous.substr(pos);
    }
    *m_server_command_line = options.c_str();
    return (true);
}

void CALifeUpdateManager::load_from_editor()
{
    xr_strcpy(g_last_saved_game, "editor");
    new_game_for_editor();

    if (g_pGameLevel)
        Level().OnAlifeSimulatorLoaded();
}

void CALifeUpdateManager::set_switch_online(ALife::_OBJECT_ID id, bool value)
{
    if (!m_server)
        return;

    if (CSE_ALifeDynamicObject* object = objects().object(id))
    {
        object->can_switch_online(value);
    }
}

void CALifeUpdateManager::set_switch_offline(ALife::_OBJECT_ID id, bool value)
{
    if (!m_server)
        return;

    if (CSE_ALifeDynamicObject* object = objects().object(id))
    {
        object->can_switch_offline(value);
    }
}

void CALifeUpdateManager::set_interactive(ALife::_OBJECT_ID id, bool value)
{
    if (!m_server)
        return;

    if (CSE_ALifeDynamicObject* object = objects().object(id))
    {
        object->interactive(value);
    }
}

void CALifeUpdateManager::jump_to_level(const char* level_name) const
{
    if (!m_server)
        return;

    const IGameGraph::SLevel &level = ai().game_graph().header().level(level_name);
    u32 dest = u32(-1);
    bool failed = !ai().game_graph().SearchNearestVertex(graph().actor()->m_tGraphID,level.id(),dest);
    if (failed) {
#ifndef MASTER_GOLD
        Msg("! Cannot build path via game graph from the current level to the level %s!",level_name);
#endif // #ifndef MASTER_GOLD
        float min_dist = flt_max;
        Fvector current = ai().game_graph().vertex(graph().actor()->m_tGraphID)->game_point();
        GameGraph::_GRAPH_ID n = ai().game_graph().header().vertex_count();
        for (GameGraph::_GRAPH_ID i=0; i<n; ++i)
            if (ai().game_graph().vertex(i)->level_id() == level.id()) {
                float distance = ai().game_graph().vertex(i)->game_point().distance_to_sqr(current);
                if (distance < min_dist) {
                    min_dist = distance;
                    dest = i;
                }
            }
        if (!ai().game_graph().vertex(dest)) {
            Msg("! There is no game vertices on the level %s, cannot jump to the specified level",level_name);
            return;
        }
    }

    NET_Packet net_packet;
    net_packet.w_begin(M_CHANGE_LEVEL);
    net_packet.w_u16(dest);

    u32 vertex_id = ai().game_graph().vertex(dest)->level_vertex_id();
    net_packet.w(&vertex_id,sizeof(vertex_id));

    Fvector level_point = ai().game_graph().vertex(dest)->level_point();
    net_packet.w(&level_point,sizeof(level_point));
    net_packet.w_vec3(Fvector().set(0.f,0.f,0.f));
    Level().Send(net_packet,net_flags(true));
}

void CALifeUpdateManager::teleport_object(ALife::_OBJECT_ID id, GameGraph::_GRAPH_ID game_vertex_id, u32 level_vertex_id, const Fvector &position)
{
    if (!m_server)
        return;

    CSE_ALifeDynamicObject *object = objects().object(id,true);
    if (!object) {
        Msg("! cannot teleport entity with id %d",id);
        return;
    }

#ifdef DEBUG
    if (psAI_Flags.test(aiALife)) {
        Msg("[LSS] teleporting object [%s][%s][%d] from level [%s], position [%f][%f][%f] to level [%s], position [%f][%f][%f]",
            object->name_replace(),
            *object->s_name,
            object->ID,
            *(ai().game_graph().header().level(ai().game_graph().vertex(object->m_tGraphID)->level_id()).name()),
            VPUSH(ai().game_graph().vertex(object->m_tGraphID)->level_point()),
            *(ai().game_graph().header().level(ai().game_graph().vertex(game_vertex_id)->level_id()).name()),
            VPUSH(ai().game_graph().vertex(game_vertex_id)->level_point())
        );
    }
#endif

    CSE_ALifeMonsterAbstract *monster_abstract = smart_cast<CSE_ALifeMonsterAbstract*>(object);
    if (object->m_bOnline && monster_abstract && monster_abstract->m_group_id != ALife::INVALID_OBJECT_ID)
    {
        CSE_ALifeOnlineOfflineGroup *group = smart_cast<CSE_ALifeOnlineOfflineGroup*>(objects().object(monster_abstract->m_group_id, true));
        if (group && group->m_bOnline)
        {
            xr_vector<ALife::_OBJECT_ID> members;
            for (const auto& it : group->squad_members())
                members.push_back(it.first);

            teleport_object(group->ID, game_vertex_id, level_vertex_id, position);
            for (ALife::_OBJECT_ID member_id : members)
                teleport_object(member_id, game_vertex_id, level_vertex_id, position);
            return;
        }
    }

    if (object->m_bOnline)
        switch_offline(object);
    if (monster_abstract && monster_abstract->m_group_id != ALife::INVALID_OBJECT_ID)
        object->m_tGraphID = game_vertex_id;
    else
        graph().change(object,object->m_tGraphID,game_vertex_id);
    object->m_tNodeID = level_vertex_id;
    object->o_Position = position;
    if (monster_abstract)
        monster_abstract->m_tNextGraphID = object->m_tGraphID;
}

void CALifeUpdateManager::replicate_restriction(u16 event, ALife::_OBJECT_ID id, RestrictionSpace::ERestrictorTypes type, ALife::_OBJECT_ID restriction)
{
    if (!g_pGameLevel || !m_server || !m_server->GetServerClient())
        return;

    NET_Packet P;
    P.w_begin(event);
    P.w_object_id(id);
    P.w_u8(u8(type));
    if (event != M_REMOVE_ALL_RESTRICTIONS)
        P.w_object_id(restriction);
    m_server->SendBroadcast(m_server->GetServerClient()->ID, P, net_flags(true, true));
}

void CALifeUpdateManager::update_client_restrictions(ALife::_OBJECT_ID id, RestrictionSpace::ERestrictorTypes type,
    const xr_vector<ALife::_OBJECT_ID>& ids, bool add)
{
    if (!g_pGameLevel || !OnClient() || ids.empty())
        return;

    CObject* object = Level().Objects.net_Find(id);
    CCreature* creature = object ? object->cast_creature() : nullptr;
    if (!creature || creature->getDestroy())
        return;

    const xr_vector<ALife::_OBJECT_ID> empty;
    const bool out = type == RestrictionSpace::eRestrictorTypeOut;
    auto& restrictions = creature->movement().restrictions();
    if (add)
        restrictions.add_restrictions(out ? ids : empty, out ? empty : ids);
    else
        restrictions.remove_restrictions(out ? ids : empty, out ? empty : ids);
}

void CALifeUpdateManager::add_restriction(ALife::_OBJECT_ID id, const RestrictionSpace::ERestrictorTypes &restriction_type, ALife::_OBJECT_ID restriction_id)
{
    if (restriction_type != RestrictionSpace::eRestrictorTypeIn &&
        restriction_type != RestrictionSpace::eRestrictorTypeOut)
        return;

    auto* creature = smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(id, true));
    auto* restrictor = smart_cast<CSE_ALifeSpaceRestrictor*>(objects().object(restriction_id, true));
    if (!creature || !restrictor)
    {
        Msg("! cannot add restriction [%u] to creature [%u]", restriction_id, id);
        return;
    }

    auto& restrictions = restriction_type == RestrictionSpace::eRestrictorTypeIn ?
        creature->m_dynamic_in_restrictions : creature->m_dynamic_out_restrictions;
    if (std::find(restrictions.begin(), restrictions.end(), restriction_id) == restrictions.end())
    {
        restrictions.push_back(restriction_id);
        replicate_restriction(M_ADD_RESTRICTION, id, restriction_type, restriction_id);
    }
    if (!m_server)
        update_client_restrictions(id, restriction_type, {restriction_id}, true);
}

void CALifeUpdateManager::remove_restriction(ALife::_OBJECT_ID id, const RestrictionSpace::ERestrictorTypes &restriction_type, ALife::_OBJECT_ID restriction_id)
{
    if (restriction_type != RestrictionSpace::eRestrictorTypeIn &&
        restriction_type != RestrictionSpace::eRestrictorTypeOut)
        return;

    auto* creature = smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(id, true));
    if (!creature)
        return;

    auto& restrictions = restriction_type == RestrictionSpace::eRestrictorTypeIn ?
        creature->m_dynamic_in_restrictions : creature->m_dynamic_out_restrictions;
    if (std::erase(restrictions, restriction_id))
        replicate_restriction(M_REMOVE_RESTRICTION, id, restriction_type, restriction_id);
    if (!m_server)
        update_client_restrictions(id, restriction_type, {restriction_id}, false);
}

void CALifeUpdateManager::remove_all_restrictions(ALife::_OBJECT_ID id, const RestrictionSpace::ERestrictorTypes &restriction_type)
{
    if (restriction_type != RestrictionSpace::eRestrictorTypeIn &&
        restriction_type != RestrictionSpace::eRestrictorTypeOut)
        return;

    auto* creature = smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(id, true));
    if (!creature)
        return;

    auto& restrictions = restriction_type == RestrictionSpace::eRestrictorTypeIn ?
        creature->m_dynamic_in_restrictions : creature->m_dynamic_out_restrictions;
    if (restrictions.empty())
        return;

    if (m_server)
    {
        restrictions.clear();
        replicate_restriction(M_REMOVE_ALL_RESTRICTIONS, id, restriction_type);
    }
    else
    {
        xr_vector<ALife::_OBJECT_ID> removed = std::move(restrictions);
        restrictions.clear();
        update_client_restrictions(id, restriction_type, removed, false);
    }
}
