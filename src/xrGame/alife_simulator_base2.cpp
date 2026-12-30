////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_simulator_base2.cpp
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator base class
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "alife_simulator_base.h"
#include "relation_registry.h"
#include "alife_registry_wrappers.h"
#include "xrServer_Objects_ALife_Items.h"
#include "alife_graph_registry.h"
#include "alife_object_registry.h"
#include "alife_story_registry.h"
#include "alife_schedule_registry.h"
#include "alife_smart_terrain_registry.h"
#include "alife_group_registry.h"

using namespace ALife;

void CALifeSimulatorBase::register_object(CSE_ALifeDynamicObject *object, bool add_object)
{
    object->on_before_register();

    if (add_object)
        objects().add(object);

    CSE_ALifeDynamicObject* parent = nullptr;
    if (object->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        parent = objects().object(object->ID_Parent, true);
        if (!parent || parent == object)
        {
            Msg("! ALife: invalid parent [%u] for object [%u]", object->ID_Parent, object->ID);
            object->ID_Parent = ALife::INVALID_OBJECT_ID;
            parent = nullptr;
        }
    }

    graph().update(object);
    scheduled().add(object);
    story_objects().add(object->m_story_id,object);
    smart_terrains().add(object);
    groups().add(object);

    setup_simulator(object);

    if (parent && std::ranges::find(parent->children, object->ID) == parent->children.end())
        parent->children.push_back(object->ID);

    if (can_register_objects())
        object->on_register();
}

void CALifeSimulatorBase::unregister_object(CSE_ALifeDynamicObject *object, bool alife_query)
{
    object->on_unregister();

    if (object->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        if (CSE_ALifeDynamicObject* parent = objects().object(object->ID_Parent, true))
        {
            if (CSE_ALifeInventoryItem* item = object->cast_inventory_item())
                graph().detach(*parent, item, parent->m_tGraphID, alife_query);
            std::erase(parent->children, object->ID);
        }
        object->ID_Parent = ALife::INVALID_OBJECT_ID;
    }

    objects().remove(object->ID);
    story_objects().remove(object->m_story_id);
    smart_terrains().remove(object);
    groups().remove(object);

    if (!object->m_bOnline) {
        graph().remove(object,object->m_tGraphID);
        scheduled().remove(object);
    }
    else
        if (object->ID_Parent == ALife::INVALID_OBJECT_ID) {
//			if (object->used_ai_locations())
                graph().level().remove(object,!object->used_ai_locations());
        }
}

void CALifeSimulatorBase::on_death(CSE_Abstract *killed, CSE_Abstract *killer)
{
    typedef CSE_ALifeOnlineOfflineGroup::MEMBER GROUP_MEMBER;

    CSE_ALifeCreatureAbstract *creature = smart_cast<CSE_ALifeCreatureAbstract*>(killed);
    if (creature)
        creature->on_death(killer);

    GROUP_MEMBER *member = smart_cast<GROUP_MEMBER*>(killed);
    if (!member)
        return;

    if (member->m_group_id == ALife::INVALID_OBJECT_ID)
        return;

    groups().object(member->m_group_id).notify_on_member_death(member);
}
