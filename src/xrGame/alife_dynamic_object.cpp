////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_dynamic_object.cpp
//	Created 	: 27.10.2005
//  Modified 	: 27.10.2005
//	Author		: Dmitriy Iassenev
//	Description : ALife dynamic object class
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "xrServer_Objects_ALife_All.h"
#include "alife_simulator.h"
#include "alife_schedule_registry.h"
#include "alife_graph_registry.h"
#include "alife_object_registry.h"
#include "level_graph.h"
#include "game_level_cross_table.h"
#include "game_graph.h"
#include "xrServer.h"
#include "Level.h"
#include "map_manager.h"
#include "../xrCore/Save/SaveManager.h"

#include "ScriptsSubsystems/StoryID/StoryIDManager.h"

void CSE_ALifeDynamicObject::on_spawn()
{
}

void CSE_ALifeDynamicObject::on_register()
{
    CSE_ALifeObject* object = this;
    while (object->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        object = ai().alife().objects().object(object->ID_Parent);
        VERIFY(object);
    }

    if (EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
    {
        CScriptStoryIDManager::GetInstance().VerifiedRegisterObject(this);
    }

    if (!alife().graph().level().object(object->ID, true))
        clear_client_data();
}

void CSE_ALifeDynamicObject::on_before_register()
{
}

void CSE_ALifeDynamicObject::on_unregister()
{
    static bool isCallback = pGameGlobals->line_exist("callbacks", "OnUnregister");
    if (isCallback)
    {
        static const char* m_onCallbackName = pGameGlobals->r_string("callbacks", "OnUnregister");
        luabind::functor<void> funct;
        R_ASSERT2(ai().script_engine().functor(m_onCallbackName, funct, true), "failed to get OnUnregister functor");
        funct(ID);
    }


    Level().MapManager().OnObjectDestroyNotify(ID);
    if (EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
    {
        CScriptStoryIDManager::GetInstance().Unregister(ID);
    }
}

void CSE_ALifeDynamicObject::switch_online()
{
    R_ASSERT(!m_bOnline);
    m_bOnline = true;
    alife().add_online(this);
}

void CSE_ALifeDynamicObject::switch_offline()
{
    R_ASSERT(m_bOnline);
    alife().remove_online(this);
}

// thx hozar2002
void CSE_ALifeDynamicObject::add_online(const bool& update_registries)
{
    NET_Packet packet;
    ClientID client_id;
    client_id.set(alife().server().GetServerClient() ? alife().server().GetServerClient()->ID.value() : 0);

    for (ALife::_OBJECT_ID child_id : children)
    {
        CSE_ALifeDynamicObject* child = alife().objects().object(child_id, true);
        if (!child || child->ID_Parent != ID || child->m_bOnline || !child->cast_inventory_item())
            continue;

        child->o_Position = o_Position;
        child->m_tNodeID = m_tNodeID;
        child->s_flags.set(M_SPAWN_UPDATE, true);
        CSE_Abstract* spawned = alife().server().Process_spawn(packet, client_id, child);
        child->s_flags.set(M_SPAWN_UPDATE, false);
        R_ASSERT(spawned);
        child->m_bOnline = true;
        if (!child->children.empty())
            child->add_online(update_registries);
    }
    if (!update_registries)
        return;

    alife().scheduled().remove(this);
    alife().graph().remove(this, m_tGraphID, false);
}

// thx hozar2002
void CSE_ALifeDynamicObject::add_offline(const bool& update_registries)
{
    if (!update_registries)
        return;

    alife().scheduled().add(this);
    alife().graph().add(this, m_tGraphID, false);
}

bool CSE_ALifeDynamicObject::synchronize_location()
{
    if (!ai().level_graph().valid_vertex_id(m_tNodeID))
    {
        Msg("! [%s] has invalid level vertex [%u] on synchronize_location", name_replace(), m_tNodeID);
        if (!ai().level_graph().valid_vertex_position(o_Position))
            return (true);

        u32 const vertex_id = ai().level_graph().vertex_id(o_Position);
        if (!ai().level_graph().valid_vertex_id(vertex_id))
            return (true);

        m_tNodeID = vertex_id;
    }

    if (!ai().level_graph().valid_vertex_position(o_Position) || ai().level_graph().inside(ai().level_graph().vertex(m_tNodeID),o_Position))
        return (true);

    u32 const new_vertex_id = ai().level_graph().vertex(m_tNodeID,o_Position);
    if (!m_bOnline && !ai().level_graph().inside(new_vertex_id, o_Position))
        return (true);

    m_tNodeID = new_vertex_id;
    GameGraph::_GRAPH_ID tGraphID = ai().cross_table().vertex(m_tNodeID).game_vertex_id();
    if (tGraphID != m_tGraphID) {
        if (!m_bOnline) {
            Fvector position = o_Position;
            u32 level_vertex_id = m_tNodeID;
            alife().graph().change(this,m_tGraphID,tGraphID);
            if (ai().level_graph().inside(ai().level_graph().vertex(level_vertex_id),position)) {
                level_vertex_id = m_tNodeID;
                o_Position = position;
            }
        }
        else {
            VERIFY(ai().game_graph().vertex(tGraphID)->level_id() == alife().graph().level().level_id());
            m_tGraphID = tGraphID;
        }
    }

    m_fDistance = ai().cross_table().vertex(m_tNodeID).distance();

    return (true);
}

void CSE_ALifeDynamicObject::try_switch_online()
{
    CSE_ALifeSchedulable *schedulable = smart_cast<CSE_ALifeSchedulable*>(this);
    // checking if the abstract monster has just died
    if (schedulable) {
        if (!schedulable->need_update(this)) {
            if (alife().scheduled().object(ID,true))
                alife().scheduled().remove(this);
        }
        else
            if (!alife().scheduled().object(ID,true))
                alife().scheduled().add(this);
    }

    if (!can_switch_online()) {
        on_failed_switch_online();
        return;
    }

    if (!can_switch_offline()) {
        alife().switch_online(this);
        return;
    }

    if (alife().nearest_client_distance_sqr(*this) > _sqr(alife().online_distance())) {
        on_failed_switch_online();
        return;
    }

    alife().switch_online(this);
}

void CSE_ALifeDynamicObject::try_switch_offline()
{
    if (this == alife().graph().actor())
        return;

    if (smart_cast<CSE_ALifeCreatureActor*>(this) && owner && owner->owner == this && owner->flags.bConnected)
        return;

    if (!can_switch_offline())
        return;

    if (!can_switch_online()) {
        alife().switch_offline(this);
        return;
    }

    if (alife().nearest_client_distance_sqr(*this) <= _sqr(alife().offline_distance()))
        return;

    alife().switch_offline(this);
}

bool CSE_ALifeDynamicObject::redundant() const
{
    return (false);
}

/// ---------------------------- CSE_ALifeInventoryBox ---------------------------------------------

// thx hozar2002
void CSE_ALifeInventoryBox::add_online(const bool& update_registries)
{
    CSE_ALifeDynamicObjectVisual::add_online(update_registries);
}
// thx hozar2002
void CSE_ALifeInventoryBox::add_offline(const bool& update_registries)
{
    CSE_ALifeDynamicObjectVisual::add_offline(update_registries);
}

bool CSE_ALifeItem::keep_saved_data_anyway() const
{
    if (m_iRemainingUses != u8(-1))
        return true;

    if (!m_alife_simulator)
        return false;

    const auto& objects = alife().objects();
    ALife::_OBJECT_ID parent_id = ID_Parent;
    for (size_t i = 0; i < objects.objects().size(); ++i)
    {
        if (parent_id == ALife::INVALID_OBJECT_ID)
            return false;
        CSE_ALifeDynamicObject* parent = objects.object(parent_id, true);
        if (!parent)
            return false;
        if (smart_cast<CSE_ALifeCreatureActor*>(parent))
            return true;
        parent_id = parent->ID_Parent;
    }

    return false;
}

void CSE_ALifeDynamicObject::clear_client_data()
{
    if (keep_saved_data_anyway())
        return;

#ifdef DEBUG
    if (!client_data.empty())
        Msg("CSE_ALifeDynamicObject::switch_offline: client_data is cleared for [%d][%s]",ID,name_replace());
#endif // DEBUG
    client_data.clear();
    s_flags.set(M_SPAWN_CLIENT_DATA_ADVANCED, false);
}

void CSE_ALifeDynamicObject::on_failed_switch_online()
{
    clear_client_data();
}
void CSE_ALifeCar::add_online(const bool& update_registries)
{
    CSE_ALifeDynamicObjectVisual::add_online(update_registries);
}


void CSE_ALifeCar::add_offline(const bool& update_registries)
{
    CSE_ALifeDynamicObjectVisual::add_offline(update_registries);
}