////////////////////////////////////////////////////////////////////////////
//	Module 		: static_obstacles_avoider.h
//	Created 	: 16.05.2007
//  Modified 	: 16.05.2007
//	Author		: Dmitriy Iassenev
//	Description : static obstacles avoider
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "obstacles_query.h"
#include "refreshable_obstacles_query.h"

class CAI_Stalker;
class stalker_movement_manager_obstacles;

class static_obstacles_avoider {
private:
	stalker_movement_manager_obstacles		*m_movement_manager;
	const bool								*m_failed_to_build_path;
	bool									m_need_path_to_rebuild;

protected:
	obstacles_query							m_current_iteration;
	refreshable_obstacles_query				m_inactive_query;
	refreshable_obstacles_query				m_active_query;

private:
	obstacles_query							m_last_iteration;
	obstacles_query							m_temp_query;

private:
			bool							new_obstacles_found		() const;
			bool							refresh_objects			();

protected:
	virtual	void							query					();
	IC		const stalker_movement_manager_obstacles	&movement_manager		() const;
			const CAI_Stalker				&object					() const;

public:
	IC										static_obstacles_avoider();
	IC		void							construct				(stalker_movement_manager_obstacles *movement_manager, const bool &failed_to_build_path);
	IC		const bool						&need_path_to_rebuild	() const;
	IC		obstacles_query					&active_query			();
	IC		obstacles_query					&inactive_query			();
	IC		obstacles_query					&current_iteration		();
	IC		void							clear					();

public:
			void							on_before_query			();
			void							query					(const Fvector &start_position, const Fvector &dest_position);
	virtual	bool							process_query			(const bool &change_path_state);
			void							update					();
			void							remove_links			(CObject *object);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: static_obstacles_avoider.h
//	Created 	: 16.05.2007
//  Modified 	: 16.05.2007
//	Author		: Dmitriy Iassenev
//	Description : static obstacles avoider inline functions
////////////////////////////////////////////////////////////////////////////


IC	static_obstacles_avoider::static_obstacles_avoider							() :
	m_need_path_to_rebuild		(false)
{
#ifdef DEBUG
	m_movement_manager			= 0;
	m_failed_to_build_path		= 0;
#endif // DEBUG
}

IC	void static_obstacles_avoider::construct									(stalker_movement_manager_obstacles *movement_manager, const bool &failed_to_build_path)
{
	m_movement_manager			= movement_manager;
	m_failed_to_build_path		= &failed_to_build_path;
}

IC	const stalker_movement_manager_obstacles &static_obstacles_avoider::movement_manager	() const
{
	VERIFY						(m_movement_manager);
	return						(*m_movement_manager);
}

IC	const bool &static_obstacles_avoider::need_path_to_rebuild					() const
{
	return						(m_need_path_to_rebuild);
}

IC	obstacles_query &static_obstacles_avoider::active_query						()
{
	return						(m_active_query);
}

IC	obstacles_query &static_obstacles_avoider::inactive_query					()
{
	return						(m_inactive_query);
}

IC	obstacles_query &static_obstacles_avoider::current_iteration				()
{
	return						(m_current_iteration);
}

IC	void static_obstacles_avoider::clear										()
{
	m_last_iteration.clear		();
	m_current_iteration.clear	();
	m_inactive_query.clear		();
	m_active_query.clear		();
}