////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_movement_restriction.h
//	Created 	: 25.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker movement restriction
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "ai/stalker/ai_stalker_impl.h"
#include "agent_manager.h"
#include "agent_location_manager.h"

class CAI_Stalker;

class CStalkerMovementRestrictor {
private:
    CAI_Stalker *m_object;
    const CAgentManager *m_agent_manager;
    bool m_use_enemy_info;
    bool m_notify_agent_manager;

public:
    IC CStalkerMovementRestrictor(CAI_Stalker *object, bool use_enemy_info, bool notify_agent_manager = true);
    IC bool operator() (const CCoverPoint *cover) const;
    IC float weight(const CCoverPoint *cover) const;
    IC void finalize(const CCoverPoint *cover) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_movement_restriction.h
//	Created 	: 25.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker movement restriction inline functions
////////////////////////////////////////////////////////////////////////////


IC CStalkerMovementRestrictor::CStalkerMovementRestrictor(CAI_Stalker *object, bool use_enemy_info, bool notify_agent_manager)
{
    m_object = object;
    m_agent_manager = &object->agent_manager();
    m_use_enemy_info = use_enemy_info;
    m_notify_agent_manager = notify_agent_manager;
}

IC bool CStalkerMovementRestrictor::operator() (const CCoverPoint *cover) const
{
    return (m_agent_manager->location().suitable(m_object,cover,m_use_enemy_info));
}

IC float CStalkerMovementRestrictor::weight(const CCoverPoint *cover) const
{
    if (!m_agent_manager)
    {
        return 0.0f;
    }
    return (m_agent_manager->location().danger(cover,m_object));
}

IC void CStalkerMovementRestrictor::finalize(const CCoverPoint *cover) const
{
    if (m_notify_agent_manager)
        m_agent_manager->location().make_suitable(m_object,cover);
}