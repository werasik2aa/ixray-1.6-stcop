////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_level_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife level registry
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "safe_map_iterator.h"
#include "xrServer_Objects_ALife.h"
#include "game_graph.h"
#include "ai_debug.h"

//#define FULL_LEVEL_UPDATE

class CSE_ALifeDynamicObject;

class CALifeLevelRegistry : public CSafeMapIterator<ALife::_OBJECT_ID,CSE_ALifeDynamicObject> {
protected:
    typedef CSafeMapIterator<ALife::_OBJECT_ID,CSE_ALifeDynamicObject> inherited;

protected:
    GameGraph::_LEVEL_ID m_level_id;

public:
    IC CALifeLevelRegistry(const GameGraph::_LEVEL_ID &level_id);
    IC void add(CSE_ALifeDynamicObject *tpALifeDynamicObject);
    IC void remove(CSE_ALifeDynamicObject *tpALifeDynamicObject, bool no_assert = false);
    template <typename _update_predicate>
    IC void update(const _update_predicate &predicate, bool const iterate_as_first_time_next_time);
    IC GameGraph::_LEVEL_ID level_id() const;
    IC CSE_ALifeDynamicObject *object(const ALife::_OBJECT_ID &id, bool no_assert = false) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_level_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife level registry inline functions
////////////////////////////////////////////////////////////////////////////


#include "ai_space.h"

IC CALifeLevelRegistry::CALifeLevelRegistry(const GameGraph::_LEVEL_ID &level_id)
{
    m_level_id = level_id;
}

IC GameGraph::_LEVEL_ID CALifeLevelRegistry::level_id() const
{
    return (m_level_id);
}

IC void CALifeLevelRegistry::add(CSE_ALifeDynamicObject *object)
{
    if (object == nullptr || !ai().game_graph().valid_vertex_id(object->m_tGraphID) || ai().game_graph().vertex(object->m_tGraphID)->level_id() != level_id())
        return;

#ifdef DEBUG
    if (psAI_Flags.test(aiALife)) {
        Msg("[LSS] adding object [%s][%d] to current level",object->name_replace(),object->ID);
    }
#endif
    inherited::add(object->ID,object);
}

IC void CALifeLevelRegistry::remove(CSE_ALifeDynamicObject *object, bool no_assert)
{
#ifdef DEBUG
    if (psAI_Flags.test(aiALife)) {
        Msg("[LSS] removing object [%s][%d] from current level",object->name_replace(),object->ID);
    }
#endif
    inherited::remove(object->ID,no_assert);
}

template <typename _update_predicate>
IC void CALifeLevelRegistry::update(const _update_predicate &predicate, bool const iterate_as_first_time_next_time)
{
//	u32					object_count =
        inherited::update(predicate,iterate_as_first_time_next_time);
#ifdef FULL_LEVEL_UPDATE
    m_first_update = true;
#endif
#ifdef DEBUG
    if (psAI_Flags.test(aiALife)) {
//		Msg				("[LSS][OOS][%d : %d]",object_count, objects().size());
    }
#endif
}

IC CSE_ALifeDynamicObject *CALifeLevelRegistry::object(const ALife::_OBJECT_ID &id, bool no_assert) const
{
    _REGISTRY::const_iterator I = objects().find(id);
    if (I == objects().end()) {
        THROW2(no_assert,"The spesified object hasn't been found in the current level!");
        return (0);
    }
    return ((*I).second);
}
