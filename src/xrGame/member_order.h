////////////////////////////////////////////////////////////////////////////
//	Module 		: member_order.h
//	Created 	: 26.05.2004
//  Modified 	: 26.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Member order
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "graph_engine_space.h"
#include "condition_state.h"

class CAI_Stalker;
class CCoverPoint;
class CExplosive;
class CGameObject;

class CMemberOrder {
public:
    struct CMemberDeathReaction {
        CAI_Stalker *m_member;
        u32 m_time;
        bool m_processing;

        IC CMemberDeathReaction()
        {
            clear();
        }

        IC void clear()
        {
            m_member = 0;
            m_time = 0;
            m_processing = false;
        }
    };

    struct CGrenadeReaction {
        const CExplosive *m_grenade;
        const CGameObject *m_game_object;
        u32 m_time;
        bool m_processing;

        IC CGrenadeReaction()
        {
            clear();
        }

        IC void clear()
        {
            m_grenade = 0;
            m_game_object = 0;
            m_time = 0;
            m_processing = false;
        }
    };

protected:
    CAI_Stalker *m_object;
    mutable const CCoverPoint *m_cover;
    bool m_initialized;
    float m_probability;
    xr_vector<u32> m_enemies;
    bool m_processed;
    u32 m_selected_enemy;
    CMemberDeathReaction m_member_death_reaction;
    CGrenadeReaction m_grenade_reaction;
    bool m_detour;

public:
    IC CMemberOrder(CAI_Stalker *object);
    IC bool initialized() const;
    IC CAI_Stalker &object() const;
    IC float probability() const;
    IC bool processed() const;
    IC u32 selected_enemy() const;
    IC const CCoverPoint *cover() const;
    IC CMemberDeathReaction&member_death_reaction();
    IC CGrenadeReaction &grenade_reaction();
    IC xr_vector<u32> &enemies();
    IC void cover(const CCoverPoint *object_cover) const;
    IC void probability(float probability);
    IC void processed(bool processed);
    IC void selected_enemy(u32 selected_enemy);
    IC bool detour() const;
    IC void detour(const bool &value);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: member_order.h
//	Created 	: 26.05.2004
//  Modified 	: 26.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Member order inline functions
////////////////////////////////////////////////////////////////////////////


IC CMemberOrder::CMemberOrder(CAI_Stalker *object) :
    m_object(object),
    m_initialized(true)
{
    VERIFY(m_object);
    m_cover = 0;
    m_probability = 1.f;
    m_processed = false;
    m_selected_enemy = 0;
    m_detour = false;
}

IC bool CMemberOrder::initialized() const
{
    return (m_initialized);
}

IC CAI_Stalker &CMemberOrder::object() const
{
    VERIFY(m_object);
    return (*m_object);
}

IC float CMemberOrder::probability() const
{
    return (m_probability);
}

IC void CMemberOrder::probability(float probability)
{
    m_probability = probability;
}

IC xr_vector<u32> &CMemberOrder::enemies()
{
    return (m_enemies);
}

IC bool CMemberOrder::processed() const
{
    return (m_processed);
}

IC void CMemberOrder::processed(bool processed)
{
    m_processed = processed;
}

IC u32 CMemberOrder::selected_enemy() const
{
    return (m_selected_enemy);
}

IC void CMemberOrder::selected_enemy(u32 selected_enemy)
{
    m_selected_enemy = selected_enemy;
}

IC void CMemberOrder::cover(const CCoverPoint *object_cover) const
{
    m_cover = object_cover;
}

IC const CCoverPoint *CMemberOrder::cover() const
{
    return (m_cover);
}

IC CMemberOrder::CMemberDeathReaction &CMemberOrder::member_death_reaction()
{
    return (m_member_death_reaction);
}

IC CMemberOrder::CGrenadeReaction &CMemberOrder::grenade_reaction()
{
    return (m_grenade_reaction);
}

IC bool CMemberOrder::detour() const
{
    return (m_detour);
}

IC void CMemberOrder::detour(const bool &value)
{
    m_detour = value;
}
