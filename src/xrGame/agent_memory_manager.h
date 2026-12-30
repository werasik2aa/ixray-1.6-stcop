////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_memory_manager_inline.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent memory manager inline functions
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "memory_space.h"

class CAgentManager;

class CAgentMemoryManager {
public:
	typedef MemorySpace::CVisibleObject		CVisibleObject;
	typedef MemorySpace::CSoundObject		CSoundObject;
	typedef MemorySpace::CHitObject			CHitObject;

public:
	typedef xr_vector<CVisibleObject>		VISIBLES;
	typedef xr_vector<CSoundObject>			SOUNDS;
	typedef xr_vector<CHitObject>			HITS;

protected:
	CAgentManager			*m_object;
	VISIBLES				*m_visible_objects;
	SOUNDS					*m_sound_objects;
	HITS					*m_hit_objects;

protected:
	IC		CAgentManager	&object				() const;

public:
	IC						CAgentMemoryManager	(CAgentManager *object);
			void			update				();
			void			remove_links		(CObject *object);

public:
	IC		void			set_squad_objects	(VISIBLES *objects);
	IC		void			set_squad_objects	(SOUNDS *objects);
	IC		void			set_squad_objects	(HITS *objects);

public:
	IC		VISIBLES		&visibles			() const;
	IC		SOUNDS			&sounds				() const;
	IC		HITS			&hits				() const;

public:
	template <typename T>
	IC		void			reset_memory_masks	(T &objects);
			void			reset_memory_masks	();

	template <typename T>
	IC		void			update_memory_masks	(const u64 &mask, T &objects);
	IC		void			update_memory_mask	(const u64 &mask, u64 &current);
			void			update_memory_masks	(const u64 &mask);
			void			object_information	(const CObject *object, u32 &level_time, Fvector &position);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_memory_manager.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent memory manager
////////////////////////////////////////////////////////////////////////////


IC	CAgentMemoryManager::CAgentMemoryManager						(CAgentManager *object)
{
	VERIFY						(object);
	m_object					= object;
}

IC	CAgentManager &CAgentMemoryManager::object						() const
{
	VERIFY				(m_object);
	return				(*m_object);
}

IC	void CAgentMemoryManager::set_squad_objects						(VISIBLES *objects)
{
	m_visible_objects			= objects;
}

IC	void CAgentMemoryManager::set_squad_objects						(SOUNDS *objects)
{
	m_sound_objects				= objects;
}

IC	void CAgentMemoryManager::set_squad_objects						(HITS *objects)
{
	m_hit_objects				= objects;
}

IC	CAgentMemoryManager::VISIBLES &CAgentMemoryManager::visibles	() const
{
	VERIFY						(m_visible_objects);
	return						(*m_visible_objects);
}

IC	CAgentMemoryManager::SOUNDS &CAgentMemoryManager::sounds		() const
{
	VERIFY						(m_sound_objects);
	return						(*m_sound_objects);
}

IC	CAgentMemoryManager::HITS &CAgentMemoryManager::hits			() const
{
	VERIFY						(m_hit_objects);
	return						(*m_hit_objects);
}

IC	void CAgentMemoryManager::update_memory_mask	(const u64 &mask, u64 &current)
{
	// this function removes specified bit and shifts all the others
	current					= (((mask ^ u64(-1) ^ (mask - 1)) & current) >> 1) | (current & (mask - 1));
}