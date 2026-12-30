////////////////////////////////////////////////////////////////////////////
//	Module 		: danger_cover_location.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Danger cover location
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "danger_location.h"

class CCoverPoint;

class CDangerCoverLocation : public CDangerLocation {
private:
    const CCoverPoint *m_cover;

public:
    IC CDangerCoverLocation(const CCoverPoint *cover, u32 level_time, u32 interval, float radius, const u64 &mask = u64(-1));
    virtual const Fvector &position() const override;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: danger_cover_location.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Danger cover location inline functions
////////////////////////////////////////////////////////////////////////////


IC CDangerCoverLocation::CDangerCoverLocation(const CCoverPoint *cover, u32 level_time, u32 interval, float radius, const u64 &mask)
{
    VERIFY(cover);
    m_cover = cover;
    m_level_time = level_time;
    m_interval = interval;
    m_radius = radius;
    m_mask.assign(mask);
}