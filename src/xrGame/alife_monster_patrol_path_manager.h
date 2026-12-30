////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_monster_patrol_path_manager.h
//	Created 	: 01.11.2005
//  Modified 	: 22.11.2005
//	Author		: Dmitriy Iassenev
//	Description : ALife monster patrol path manager class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "game_graph_space.h"
#include "../xrScripts/script_export_space.h"
#include "patrol_path_manager_space.h"

class CMovementManagerHolder;
class CPatrolPath;

class CALifeMonsterPatrolPathManager {
public:
	typedef CMovementManagerHolder								object_type;
	typedef PatrolPathManager::EPatrolStartType					EPatrolStartType;
	typedef PatrolPathManager::EPatrolRouteType					EPatrolRouteType;
	typedef GameGraph::_GRAPH_ID								_GRAPH_ID;

private:
	object_type						*m_object;

private:
	xr_shared_ptr<const CPatrolPath>	m_path;
	EPatrolStartType				m_start_type;
	EPatrolRouteType				m_route_type;
	bool							m_use_randomness;
	u32								m_start_vertex_index;

private:
	bool							m_actual;
	bool							m_completed;
	u32								m_current_vertex_index;
	u32								m_previous_vertex_index;

private:
			void					select_nearest				();
			void					actualize					();
			bool					location_reached			() const;
			void					navigate					();

public:
									CALifeMonsterPatrolPathManager(object_type *object);
			void					update						();
			void					path						(const shared_str &path_name);

public:
	IC		object_type				&object						() const;
				void					path						(const CPatrolPath *path);
	IC		void					path						(const char* path_name);
	IC		void					start_type					(const EPatrolStartType	&start_type);
	IC		void					route_type					(const EPatrolRouteType	&route_type);
	IC		const EPatrolStartType	&start_type					() const;
	IC		const EPatrolRouteType	&route_type					() const;
	IC		bool					actual						() const;
	IC		bool					completed					() const;
	IC		const CPatrolPath		&path						() const;
	IC		void					start_vertex_index			(const u32 &start_vertex_index);
	IC		bool					use_randomness				() const;
	IC		void					use_randomness				(const bool &use_randomness);
			const _GRAPH_ID			&target_game_vertex_id		() const;
			const u32				&target_level_vertex_id		() const;
			const Fvector			&target_position			() const;

	DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_monster_patrol_path_manager.h
//	Created 	: 01.11.2005
//  Modified 	: 22.11.2005
//	Author		: Dmitriy Iassenev
//	Description : ALife monster patrol path manager class inline functions
////////////////////////////////////////////////////////////////////////////


IC	CALifeMonsterPatrolPathManager::object_type &CALifeMonsterPatrolPathManager::object	() const
{
	VERIFY		(m_object);
	return		(*m_object);
}

IC	void CALifeMonsterPatrolPathManager::path					(const char* path_name)
{
	path					(shared_str(path_name));
}

IC	bool CALifeMonsterPatrolPathManager::actual				() const
{
	return					(m_actual);
}

IC	bool CALifeMonsterPatrolPathManager::completed			() const
{
	return					(actual() && m_completed);
}

IC	void CALifeMonsterPatrolPathManager::start_type			(const EPatrolStartType	&start_type)
{
	m_start_type			= start_type;
}

IC	void CALifeMonsterPatrolPathManager::route_type			(const EPatrolRouteType	&route_type)
{
	m_route_type			= route_type;
}

IC	const CALifeMonsterPatrolPathManager::EPatrolStartType &CALifeMonsterPatrolPathManager::start_type	() const
{
	return					(m_start_type);
}

IC	const CALifeMonsterPatrolPathManager::EPatrolRouteType &CALifeMonsterPatrolPathManager::route_type	() const
{
	return					(m_route_type);
}

IC	const CPatrolPath &CALifeMonsterPatrolPathManager::path	() const
{
	VERIFY					(m_path);
	return					(*m_path);
}

IC	void CALifeMonsterPatrolPathManager::start_vertex_index	(const u32 &start_vertex_index)
{
	m_start_vertex_index	= start_vertex_index;
}

IC	bool CALifeMonsterPatrolPathManager::use_randomness		() const
{
	return					(m_use_randomness);
}

IC	void CALifeMonsterPatrolPathManager::use_randomness		(const bool &use_randomness)
{
	m_use_randomness		= use_randomness;
}