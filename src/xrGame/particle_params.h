////////////////////////////////////////////////////////////////////////////
//	Module 		: particle_params.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Particle parameters class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrScripts/script_export_space.h"

XREFLECT(LuaExport, Name="particle_params")
class CParticleParams
{
public:
    Fvector m_tParticlePosition;
    Fvector m_tParticleAngles;
    Fvector m_tParticleVelocity;

public:
    XPROPERTY(LuaConstructor)
    IC CParticleParams(const Fvector &tPositionOffset = Fvector().set(0,0,0), const Fvector &tAnglesOffset = Fvector().set(0,0,0), const Fvector &tVelocity = Fvector().set(0,0,0));
    virtual ~CParticleParams();
    IC void initialize();

};

////////////////////////////////////////////////////////////////////////////
//	Module 		: particle_params.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Particle parameters class inline functions
////////////////////////////////////////////////////////////////////////////


IC CParticleParams::CParticleParams(const Fvector &tPositionOffset, const Fvector &tAnglesOffset, const Fvector &tVelocity)
{
    m_tParticlePosition = tPositionOffset;
    m_tParticleAngles = tAnglesOffset;
    m_tParticleVelocity = tVelocity;
}

IC void CParticleParams::initialize()
{
}