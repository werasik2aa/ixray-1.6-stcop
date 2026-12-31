////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_switch_manager.cpp
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator switch manager
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "alife_switch_manager.h"
#include "xrServer_Objects_ALife.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "alife_graph_registry.h"
#include "alife_object_registry.h"
#include "alife_schedule_registry.h"
#include "alife_simulator.h"
#include "../game_level_cross_table.h"
#include "xrServer.h"
#include "ai_space.h"
#include "level_graph.h"
#include "../xrScripts/script_engine.h"

#include "Level.h"

using namespace ALife;

CALifeSwitchManager::~CALifeSwitchManager()
{
}

void CALifeSwitchManager::add_online(CSE_ALifeDynamicObject *object, bool update_registries)
{
    PROF_EVENT("ALife/add_online")
    VERIFY((ai().game_graph().vertex(object->m_tGraphID)->level_id() == graph().level().level_id()));

    object->m_bOnline = true;

    NET_Packet tNetPacket;
    object->s_flags.bor(M_SPAWN_UPDATE);
    ClientID clientID;
    clientID.set(server().GetServerClient() ? server().GetServerClient()->ID.value() : 0);
    CSE_Abstract* spawned = server().Process_spawn(tNetPacket, clientID, object);
    object->s_flags.set(M_SPAWN_UPDATE, false);
    R_ASSERT(spawned);
    //R_ASSERT3						(!object->used_ai_locations() || ai().level_graph().valid_vertex_id(object->m_tNodeID),"Invalid vertex for object ",object->name_replace());

#ifdef DEBUG
    if (psAI_Flags.test(aiALife))
        Msg("[LSS] Spawning object [%s][%s][%d]",object->name_replace(),*object->s_name,object->ID);
#endif

    object->add_online(update_registries);
}

void CALifeSwitchManager::remove_online(CSE_ALifeDynamicObject* object, bool update_registries)
{
    if (!m_server)
        return;

    PROF_EVENT("ALife/remove_online");
    R_ASSERT(object && object->m_bALifeControl);
    object->m_bOnline = false;

    const u32 mode = net_flags(true, true);
    for (size_t i = object->children.size(); i != 0;)
    {
        --i;
        const ALife::_OBJECT_ID child_id = object->children[i];
        CSE_Abstract* child = server().ID_to_entity(child_id);
        CSE_ALifeDynamicObject* saved = objects().object(child_id, true);

        if (child && child->ID_Parent == object->ID)
        {
            if (child == saved && child->m_bALifeControl)
            {
                remove_online(saved, false);
                if (!saved->can_save())
                    release(saved);
            }
            else
                server().Perform_destroy(child, mode);
        }
        else if (!child && saved && saved->ID_Parent == object->ID && !saved->m_bOnline)
        {
            if (!saved->can_save())
                release(saved);
        }
        else
            object->children.erase(object->children.begin() + i);

        i = std::min(i, object->children.size());
    }

    const bool attached = object->ID_Parent != ALife::INVALID_OBJECT_ID;
    if (attached)
        object->clear_client_data();

    server().Perform_despawn(object, mode);

    if (!attached)
    {
        object->add_offline(update_registries);
        object->clear_client_data();
    }
}

void CALifeSwitchManager::switch_online(CSE_ALifeDynamicObject *object)
{
    PROF_EVENT("ALife/switch_online");
#if defined(IXRAY_UNIT_TEST)
    SwitchStats.Online.fetch_add(1, std::memory_order_relaxed);
#endif
#ifdef DEBUG
    Msg("[LSS][%d] Going online [%d][%s][%d] ([%f][%f][%f] : [%f][%f][%f]), on '%s'",Device.dwFrame,Device.dwTimeGlobal,object->name_replace(), object->ID,VPUSH(graph().actor()->o_Position),VPUSH(object->o_Position), "*SERVER*");
#endif
    object->switch_online();
}

void CALifeSwitchManager::switch_offline(CSE_ALifeDynamicObject *object)
{
    PROF_EVENT("ALife/switch_offline");
#if defined(IXRAY_UNIT_TEST)
    SwitchStats.Offline.fetch_add(1, std::memory_order_relaxed);
#endif
#ifdef DEBUG
        Msg("[LSS][%d] Going offline [%d][%s][%d] ([%f][%f][%f] : [%f][%f][%f]), on '%s'",Device.dwFrame,Device.dwTimeGlobal,object->name_replace(), object->ID,VPUSH(graph().actor()->o_Position),VPUSH(object->o_Position), "*SERVER*");
#endif
    CSE_ALifeMonsterAbstract* monster = smart_cast<CSE_ALifeMonsterAbstract*>(object);
    if (monster && monster->m_group_id != ALife::INVALID_OBJECT_ID)
    {
        g_pScriptEngine->print_stack();
        VERIFY2(false, make_string<const char*>("[%s][%u] switches offline separately from group [%u]", object->name_replace(), object->ID, monster->m_group_id));
    }
    object->switch_offline();
}

bool CALifeSwitchManager::synchronize_location(CSE_ALifeDynamicObject *I)
{
    PROF_EVENT("ALife/synchronize_location");

    // check if we do not use ai locations
    if (!I->used_ai_locations())
        return (true);

    // check if we are not attached
    if (ALife::INVALID_OBJECT_ID != I->ID_Parent)
        return (true);

    // An explicitly unloaded navigation resource suspends switching, rather than
    // making the empty fallback graph look like a loaded graph for another level.
    if (ai().get_level_graph() == nullptr || !ai().level_graph().has_nodes() || ai().get_cross_table() == nullptr)
        return (false);

#ifdef DEBUG
    VERIFY3(ai().level_graph().level_id() == ai().game_graph().vertex(I->m_tGraphID)->level_id(),*I->s_name,I->name_replace());
    if (!I->children.empty()) {
        u32 size = (u32)I->children.size();
        ALife::_OBJECT_ID *test = (ALife::_OBJECT_ID*)_alloca(size*sizeof(ALife::_OBJECT_ID));
        Memory.mem_copy(test,&*I->children.begin(),size*sizeof(ALife::_OBJECT_ID));
        std::sort(test,test + size);
        for (u32 i=1; i<size; ++i) {
            VERIFY3(test[i - 1] != test[i],"Child is registered twice in the child list",(*I).name_replace());
        }
    }
#endif // DEBUG

    // check if we are not online and have an invalid level vertex id
    if (!I->m_bOnline && !ai().level_graph().valid_vertex_id(I->m_tNodeID))
        return (true);

    return ((*I).synchronize_location());
}

void CALifeSwitchManager::try_switch_online(CSE_ALifeDynamicObject *I)
{
    // so, the object is offline
    // checking if the object is not attached
    if (ALife::INVALID_OBJECT_ID != I->ID_Parent) {
        // so, object is attached
        // checking if parent is offline too
        return;
    }
    PROF_EVENT("ALife/try_switch_online");

    VERIFY2(
        (
            ai().game_graph().vertex(I->m_tGraphID)->level_id()
            !=
            ai().level_graph().level_id()
        ) ||
        !Level().Objects.net_Find(I->ID) ||
        Level().Objects.dump_all_objects(),
        make_string<const char*>("frame [%d] time [%d] object [%s] with id [%d] is offline, but is on the level",Device.dwFrame,Device.dwTimeGlobal,I->name_replace(),I->ID)
    );

    I->try_switch_online();

    if (!I->m_bOnline && !I->keep_saved_data_anyway())
        I->clear_client_data();
}

void CALifeSwitchManager::try_switch_offline(CSE_ALifeDynamicObject* I)
{
    PROF_EVENT("ALife/try_switch_offline");
    // checking if the object is not attached
    if (ALife::INVALID_OBJECT_ID != I->ID_Parent)
    {
        return;
    }

    I->try_switch_offline();
}

void CALifeSwitchManager::switch_object(CSE_ALifeDynamicObject *I)
{
    if (!m_server)
        return;

    if (I->redundant())
    {
        release(I);
        return;
    }

    const IGameGraph* gameGraph = ai().get_game_graph();
    const ILevelGraph* levelGraph = ai().get_level_graph();
    if (!gameGraph || !levelGraph || !gameGraph->valid_vertex_id(I->m_tGraphID) ||
        gameGraph->vertex(I->m_tGraphID)->level_id() != levelGraph->level_id())
        return;

    if (!synchronize_location(I))
        return;

    if (I->m_bOnline)
        try_switch_offline(I);
    else
        try_switch_online(I);

    if (I->redundant())
        release(I);
}

void CALifeSwitchManager::set_switch_centre(const Fvector& centre)
{
    xrSRWLockGuard Guard(SwitchCentreLock);
    SwitchCentre = centre;
    HasSwitchCentre = true;
}

void CALifeSwitchManager::clear_switch_centre()
{
    xrSRWLockGuard Guard(SwitchCentreLock);
    HasSwitchCentre = false;
}

float CALifeSwitchManager::nearest_client_distance_sqr(const CSE_ALifeDynamicObject& object) const
{
    if (!m_server || !g_pGameLevel || Level().Server != m_server)
        return flt_max;

    const IGameGraph* gameGraph = ai().get_game_graph();
    const ILevelGraph* levelGraph = ai().get_level_graph();
    if (!gameGraph || !levelGraph || !gameGraph->valid_vertex_id(object.m_tGraphID))
        return flt_max;

    const auto levelId = gameGraph->vertex(object.m_tGraphID)->level_id();
    if (levelId != levelGraph->level_id())
        return flt_max;

    float distance = Level().NearestPlayerDistanceSqr(object.o_Position, levelId);

    // Before the host's CActor exists, the saved ALife actor defines the initial area.
    if (distance == flt_max && !Level().game_configured && !g_dedicated_server)
    {
        const CSE_ALifeCreatureActor* actor = graph().actor();
        if (actor && actor->g_Alive() && _valid(actor->o_Position) &&
            gameGraph->valid_vertex_id(actor->m_tGraphID) &&
            gameGraph->vertex(actor->m_tGraphID)->level_id() == levelId)
            distance = actor->o_Position.distance_to_sqr(object.o_Position);
    }

    // An explicit cinematic centre can activate an additional area on this level.
    xrSRWLockGuard Guard(SwitchCentreLock, true);
    if (HasSwitchCentre)
        distance = std::min(distance, SwitchCentre.distance_to_sqr(object.o_Position));

    return distance;
}
