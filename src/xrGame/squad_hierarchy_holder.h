////////////////////////////////////////////////////////////////////////////
//	Module 		: squad_hierarchy_holder.h
//	Created 	: 12.11.2001
//  Modified 	: 03.09.2004
//	Author		: Dmitriy Iassenev, Oles Shishkovtsov, Aleksandr Maksimchuk
//	Description : Squad hierarchy holder
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "seniority_hierarchy_space.h"

class CGroupHierarchyHolder;
class CEntity;
class CTeamHierarchyHolder;

namespace SquadHierarchyHolder {
	typedef xr_vector<CGroupHierarchyHolder*>		GROUP_REGISTRY;
}

class CSquadHierarchyHolder {
private:
	enum {max_group_count = 32};

private:
	typedef SquadHierarchyHolder::GROUP_REGISTRY	GROUP_REGISTRY;

private:
	CTeamHierarchyHolder			*m_team;
	mutable GROUP_REGISTRY			m_groups;

#ifdef SQUAD_HIERARCHY_HOLDER_USE_LEADER
private:
	CEntity							*m_leader;
#endif // SQUAD_HIERARCHY_HOLDER_USE_LEADER

public:
	IC								CSquadHierarchyHolder	(CTeamHierarchyHolder *team);
	virtual							~CSquadHierarchyHolder	();
			CGroupHierarchyHolder	&group					(u32 group_id) const;
	IC		CTeamHierarchyHolder	&team					() const;
	IC		const GROUP_REGISTRY	&groups					() const;

#ifdef SQUAD_HIERARCHY_HOLDER_USE_LEADER
public:
	IC		void					leader					(CEntity *leader);
	IC		CEntity					*leader					() const;
			void					update_leader			();
#endif // SQUAD_HIERARCHY_HOLDER_USE_LEADER
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: squad_hierarchy_holder.h
//	Created 	: 12.11.2001
//  Modified 	: 03.09.2004
//	Author		: Dmitriy Iassenev, Oles Shishkovtsov, Aleksandr Maksimchuk
//	Description : Squad hierarchy holder inline functions
////////////////////////////////////////////////////////////////////////////


IC	CSquadHierarchyHolder::CSquadHierarchyHolder									(CTeamHierarchyHolder *team)
{
	VERIFY						(team);
	m_team						= team;
#ifdef SQUAD_HIERARCHY_HOLDER_USE_LEADER
	m_leader					= 0;
#endif // SQUAD_HIERARCHY_HOLDER_USE_LEADER
	SeniorityHierarchy::assign_svector	(m_groups,max_group_count,0);
}

#ifdef SQUAD_HIERARCHY_HOLDER_USE_LEADER
IC	CEntity	*CSquadHierarchyHolder::leader											() const
{
	return						(m_leader);
}
#endif // SQUAD_HIERARCHY_HOLDER_USE_LEADER

IC	CTeamHierarchyHolder &CSquadHierarchyHolder::team								() const
{
	VERIFY						(m_team);
	return						(*m_team);
}

#ifdef SQUAD_HIERARCHY_HOLDER_USE_LEADER
IC	void CSquadHierarchyHolder::leader												(CEntity *leader)
{
	m_leader					= leader;
}
#endif // SQUAD_HIERARCHY_HOLDER_USE_LEADER

IC	const SquadHierarchyHolder::GROUP_REGISTRY &CSquadHierarchyHolder::groups		() const
{
	return						(m_groups);
}