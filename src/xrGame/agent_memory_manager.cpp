////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_memory_manager.cpp
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent memory manager
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "agent_memory_manager.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "ai_object_location.h"
#include "level_graph.h"
#include "entity_alive.h"
#include "memory_space_impl.h"

void CAgentMemoryManager::update()
{
    reset_memory_masks();
}

void CAgentMemoryManager::remove_links(CObject *object)
{
}

template <typename T>
IC void CAgentMemoryManager::reset_memory_masks(T &objects)
{
    typename T::iterator I = objects.begin();
    typename T::iterator E = objects.end();
    for (; I != E; ++I)
        if (object().member().combat_mask() & (*I).m_squad_mask.get())
            (*I).m_squad_mask.assign((*I).m_squad_mask.get() | object().member().combat_mask());
}

void CAgentMemoryManager::reset_memory_masks()
{
    reset_memory_masks(visibles());
    reset_memory_masks(sounds());
    reset_memory_masks(hits());
}

template <typename T>
IC void CAgentMemoryManager::update_memory_masks(const u64 &mask, T &objects)
{
    typename T::iterator I = objects.begin();
    typename T::iterator E = objects.end();
    for (; I != E; ++I) {
        u64 m = (*I).m_squad_mask.get();
        update_memory_mask(mask,m);
        (*I).m_squad_mask.assign(m);
    }
}

void CAgentMemoryManager::update_memory_masks(const u64 &mask)
{
    update_memory_masks(mask, sounds());
    update_memory_masks(mask, hits());

    for (auto& object : visibles())
    {
        u64 squad_mask = object.m_squad_mask.get();
        update_memory_mask(mask, squad_mask);
        object.m_squad_mask.assign(squad_mask);

        u64 visible_mask = object.m_visible.get();
        update_memory_mask(mask, visible_mask);
        object.m_visible.assign(visible_mask);
    }
}

void CAgentMemoryManager::object_information(const CObject *object, u32 &level_time, Fvector &position)
{
    {
        VISIBLES::const_iterator I = std::find(visibles().begin(),visibles().end(), CMemoryObject::object_id(object));
        if (visibles().end() != I) {
            level_time = (*I).m_last_level_time;
            position = (*I).m_object_params.m_position;
        }
    }

    {
        SOUNDS::const_iterator I = std::find(sounds().begin(),sounds().end(), CMemoryObject::object_id(object));
        if ((sounds().end() != I) && (level_time < (*I).m_last_level_time)) {
            level_time = (*I).m_last_level_time;
            position = (*I).m_object_params.m_position;
        }
    }

    {
        HITS::const_iterator I = std::find(hits().begin(),hits().end(), CMemoryObject::object_id(object));
        if ((hits().end() != I) && (level_time < (*I).m_last_level_time)) {
            level_time = (*I).m_last_level_time;
            position = (*I).m_object_params.m_position;
        }
    }
}