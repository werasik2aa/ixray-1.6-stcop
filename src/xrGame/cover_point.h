////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_point.h
//	Created 	: 24.03.2004
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover point class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrScripts/script_export_space.h"

XREFLECT(LuaExport, Name="cover_point")
class CCoverPoint {
public:
    Fvector m_position;
    u32 m_level_vertex_id : 31;
    u32 m_is_smart_cover : 1;

public:
    IC CCoverPoint(Fvector const &point, u32 const &level_vertex_id);
    XPROPERTY(LuaCallable)
    IC Fvector const &position() const;
    XPROPERTY(LuaCallable)
    IC u32 level_vertex_id() const;
    XPROPERTY(LuaCallable)
    IC bool is_smart_cover() const { return !!m_is_smart_cover; }
    IC bool operator== (CCoverPoint const &point) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_point.h
//	Created 	: 24.03.2004
//  Modified 	: 24.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover point class inline functions
////////////////////////////////////////////////////////////////////////////


IC CCoverPoint::CCoverPoint(Fvector const &point, u32 const &level_vertex_id) :
    m_position(point),
    m_level_vertex_id(level_vertex_id),
    m_is_smart_cover(0)
{
}

IC Fvector const &CCoverPoint::position() const
{
    return (m_position);
}

IC u32 CCoverPoint::level_vertex_id() const
{
    return (m_level_vertex_id);
}

IC bool CCoverPoint::operator== (CCoverPoint const &point) const
{
    return (!!position().similar(point.position()));
}
