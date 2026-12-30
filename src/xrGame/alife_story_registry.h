////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_story_registry.h
//	Created 	: 02.06.2004
//  Modified 	: 02.06.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife story registry
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "alife_space.h"

class CSE_ALifeDynamicObject;

class CALifeStoryRegistry {
public:
    typedef ALife::STORY_P_MAP STORY_REGISTRY;

protected:
    STORY_REGISTRY m_objects;

public:
    virtual ~CALifeStoryRegistry();
            void add(ALife::_STORY_ID id, CSE_ALifeDynamicObject *object, bool no_assert = false);
    IC void remove(ALife::_STORY_ID id, bool no_assert = false);
    IC const STORY_REGISTRY &objects() const;
    IC CSE_ALifeDynamicObject *object(ALife::_STORY_ID id, bool no_assert = false) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_story_registry.h
//	Created 	: 02.06.2004
//  Modified 	: 02.06.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife story registry inline functions
////////////////////////////////////////////////////////////////////////////


IC void CALifeStoryRegistry::remove(ALife::_STORY_ID id, bool no_assert)
{
    if (id == INVALID_STORY_ID)
        return;

    ALife::STORY_P_PAIR_IT I = m_objects.find(id);
    if (I == m_objects.end()) {
        if (!no_assert) {
            Msg("Cannot find story object with id [%d] in the Story registry!",id);
            THROW(false);
        }
        return;
    }
    m_objects.erase(I);
}

IC const CALifeStoryRegistry::STORY_REGISTRY &CALifeStoryRegistry::objects() const
{
    return (m_objects);
}

IC CSE_ALifeDynamicObject *CALifeStoryRegistry::object(ALife::_STORY_ID id, bool no_assert) const
{
    if (id == INVALID_STORY_ID)
        return (0);

    STORY_REGISTRY::const_iterator I = m_objects.find(id);
    if (I == m_objects.end()) {
        if (!no_assert) {
            Msg("Cannot find story object with id [%d] in the Story registry!",id);
            THROW(false);
        }
        return (0);
    }
    return ((*I).second);
}