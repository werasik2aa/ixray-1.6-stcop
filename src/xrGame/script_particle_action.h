////////////////////////////////////////////////////////////////////////////
//	Module 		: script_particle_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script particle action class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "script_abstract_action.h"
#include "../xrScripts/script_export_space.h"
#include "particle_params.h"

class CParticlesObject;

class CScriptParticleAction : public CScriptAbstractAction {
public:
    enum EGoalType {
        eGoalTypeParticleAttached = u32(0),
        eGoalTypeParticlePosition,
        eGoalTypeDummy = u32(-1),
    };

public:
    shared_str m_caParticleToRun;
    shared_str m_caBoneName;
    EGoalType m_tGoalType;
    xr_shared_ptr<CParticlesObject> m_tpParticleSystem;
    bool m_bStartedToPlay;
    Fvector m_tParticlePosition;
    Fvector m_tParticleAngles;
    Fvector m_tParticleVelocity;
    bool m_bAutoRemove;

public:
    IC CScriptParticleAction();
    IC CScriptParticleAction(const char* caPartcileToRun, const char* caBoneName, const CParticleParams &tParticleParams = CParticleParams(), bool bAutoRemove = false);
    IC CScriptParticleAction(const char* caPartcileToRun, const CParticleParams &tParticleParams = CParticleParams(), bool bAutoRemove = false);
    virtual ~CScriptParticleAction() override;
            void SetParticle(const char* caParticleToRun, bool bAutoRemove);
    IC void SetPosition(const Fvector &tPosition);
    IC void SetBone(const char* caBoneName);
    IC void SetAngles(const Fvector &tAngleOffset);
    IC void SetVelocity(const Fvector &tVelocity);
    IC void initialize();

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_particle_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script particle action class inline functions
////////////////////////////////////////////////////////////////////////////


IC CScriptParticleAction::CScriptParticleAction()
{
    m_caParticleToRun = "";
    m_caBoneName = "";
    m_tGoalType = eGoalTypeDummy;
    m_bCompleted = false;
    m_bStartedToPlay = false;
    m_tpParticleSystem = 0;
    m_tParticlePosition.set(0,0,0);
    m_tParticleAngles.set(0,0,0);
    m_tParticleVelocity.set(0,0,0);
    m_bAutoRemove = true;
}

IC CScriptParticleAction::CScriptParticleAction(const char* caPartcileToRun, const char* caBoneName, const CParticleParams &tParticleParams, bool bAutoRemove)
{
    SetBone(caBoneName);
    SetPosition(tParticleParams.m_tParticlePosition);
    SetAngles(tParticleParams.m_tParticleAngles);
    SetVelocity(tParticleParams.m_tParticleVelocity);
    SetParticle(caPartcileToRun,bAutoRemove);
}

IC CScriptParticleAction::CScriptParticleAction(const char* caPartcileToRun, const CParticleParams &tParticleParams, bool bAutoRemove)
{
    SetParticle(caPartcileToRun,bAutoRemove);
    SetPosition(tParticleParams.m_tParticlePosition);
    SetAngles(tParticleParams.m_tParticleAngles);
    SetVelocity(tParticleParams.m_tParticleVelocity);
}

IC void CScriptParticleAction::SetPosition(const Fvector &tPosition)
{
    m_tParticlePosition = tPosition;
    m_tGoalType = eGoalTypeParticlePosition;
    m_bStartedToPlay = false;
    m_bCompleted = false;
}

IC void CScriptParticleAction::SetBone(const char* caBoneName)
{
    m_caBoneName = caBoneName;
    m_bStartedToPlay = false;
    m_bCompleted = false;
}

IC void CScriptParticleAction::SetAngles(const Fvector &tAngleOffset)
{
    m_tParticleAngles = tAngleOffset;
    m_bStartedToPlay = false;
    m_bCompleted = false;
}

IC void CScriptParticleAction::SetVelocity(const Fvector &tVelocity)
{
    m_tParticleVelocity = tVelocity;
    m_bStartedToPlay = false;
    m_bCompleted = false;
}

IC void CScriptParticleAction::initialize()
{
}