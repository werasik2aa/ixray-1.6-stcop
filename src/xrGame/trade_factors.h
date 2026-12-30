////////////////////////////////////////////////////////////////////////////
//	Module 		: trade_factors.h
//	Created 	: 13.01.2006
//  Modified 	: 13.01.2006
//	Author		: Dmitriy Iassenev
//	Description : trade factors class
////////////////////////////////////////////////////////////////////////////

#pragma once

class CTradeFactors {
private:
    float m_friend_factor;
    float m_enemy_factor;

public:
    IC CTradeFactors(const float &friend_factor = 1.f, const float &enemy_factor = 1.f);
    IC const float &friend_factor() const;
    IC const float &enemy_factor() const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: trade_factors.h
//	Created 	: 13.01.2006
//  Modified 	: 13.01.2006
//	Author		: Dmitriy Iassenev
//	Description : trade factors class inline functions
////////////////////////////////////////////////////////////////////////////


IC CTradeFactors::CTradeFactors(const float &friend_factor, const float &enemy_factor)
{
    VERIFY(_valid(friend_factor));
    m_friend_factor = friend_factor;

    VERIFY(_valid(enemy_factor));
    m_enemy_factor = enemy_factor;
}

IC const float &CTradeFactors::friend_factor() const
{
    VERIFY(_valid(m_friend_factor));
    return (m_friend_factor);
}

IC const float &CTradeFactors::enemy_factor() const
{
    VERIFY(_valid(m_enemy_factor));
    return (m_enemy_factor);
}