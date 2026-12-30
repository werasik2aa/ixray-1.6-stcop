////////////////////////////////////////////////////////////////////////////
//	Module 		: animation_action.h
//	Created 	: 05.04.2004
//  Modified 	: 05.04.2004
//	Author		: Dmitriy Iassenev
//	Description : Control action
////////////////////////////////////////////////////////////////////////////

#pragma once

class CAI_Stalker;

class CControlAction {
protected:
	CAI_Stalker			*m_object;

public:
	IC					CControlAction	();
	IC		void		set_object		(CAI_Stalker *object);
	IC		bool		applicable		() const;
	IC		bool		completed		() const;
	IC		void		initialize		();
	IC		void		execute			();
	IC		void		finalize		();
	IC		CAI_Stalker &object			() const;
	IC		void		remove_links	(CObject *object);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: control_action.h
//	Created 	: 05.04.2004
//  Modified 	: 05.04.2004
//	Author		: Dmitriy Iassenev
//	Description : Control action
////////////////////////////////////////////////////////////////////////////


IC	CControlAction::CControlAction		() = default;

IC	void CControlAction::set_object		(CAI_Stalker *object)
{
	VERIFY				(object);
	m_object			= object;
}

IC	bool CControlAction::applicable		() const
{
	return				(true);
}

IC	bool CControlAction::completed		() const
{
	return				(true);
}

IC	void CControlAction::initialize		()
{
}

IC	void CControlAction::execute		()
{
}

IC	void CControlAction::finalize		()
{
}

IC	CAI_Stalker &CControlAction::object	() const
{
	VERIFY				(m_object);
	return				(*m_object);
}

IC	void CControlAction::remove_links	(CObject *object)
{
}