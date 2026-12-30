////////////////////////////////////////////////////////////////////////////
//	Module 		: script_watch_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script watch action class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "script_abstract_action.h"
#include "../xrScripts/script_export_space.h"
#include "sight_manager_space.h"

class CScriptGameObject;

class CScriptWatchAction : public CScriptAbstractAction {
public:
    enum EGoalType {
        eGoalTypeObject = u32(0),
        eGoalTypeWatchType,
        eGoalTypeDirection,
        eGoalTypeCurrent,
        eGoalTypeDummy = u32(-1),
    };

public:
    CObject *m_tpObjectToWatch;
    SightManager::ESightType m_tWatchType;
    EGoalType m_tGoalType;
    Fvector m_tWatchVector;
    shared_str m_bone_to_watch;

    // Searchlight
    Fvector m_tTargetPoint;
    float vel_bone_x;
    float vel_bone_y;

public:
                    CScriptWatchAction();
    IC CScriptWatchAction(SightManager::ESightType tWatchType);
    IC CScriptWatchAction(SightManager::ESightType tWatchType, const Fvector &tDirection);
    IC CScriptWatchAction(SightManager::ESightType tWatchType, CScriptGameObject *tpObjectToWatch, const char* bone_to_watch = "");
    // Searchlight look ///////////////////////////////////////////////
                    CScriptWatchAction(const Fvector &tTarget, float vel1, float vel2);
    IC CScriptWatchAction(CScriptGameObject *tpObjectToWatch, float vel1, float vel2);
    ///////////////////////////////////////////////////////////////////
    virtual ~CScriptWatchAction() override;
            void SetWatchObject(CScriptGameObject *tpObjectToWatch);
    IC void SetWatchType(SightManager::ESightType tWatchType);
    IC void SetWatchDirection(const Fvector &tDirection);
    IC void SetWatchBone(const char* bone_to_watch);
    IC void initialize();

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_watch_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script watch action class inline functions
////////////////////////////////////////////////////////////////////////////


IC CScriptWatchAction::CScriptWatchAction(SightManager::ESightType tWatchType)
{
    SetWatchType(tWatchType);
    m_tGoalType = eGoalTypeWatchType;
}

IC CScriptWatchAction::CScriptWatchAction(SightManager::ESightType tWatchType, const Fvector &tDirection)
{
    SetWatchDirection(tDirection);
    SetWatchType(tWatchType);
}

IC CScriptWatchAction::CScriptWatchAction(SightManager::ESightType tWatchType, CScriptGameObject *tpObjectToWatch, const char* bone_to_watch)
{
    SetWatchType(tWatchType);
    SetWatchObject(tpObjectToWatch);
    SetWatchBone(bone_to_watch);
}

// Searchlight look ///////////////////////////////////////////////
IC CScriptWatchAction::CScriptWatchAction(const Fvector &tTarget, float vel1, float vel2)
{
    m_tpObjectToWatch = 0;
    m_tTargetPoint = tTarget;
    vel_bone_x = vel1;
    vel_bone_y = vel2;
    m_bCompleted = false;
}

IC CScriptWatchAction::CScriptWatchAction(CScriptGameObject *tpObjectToWatch, float vel1, float vel2)
{
    SetWatchObject(tpObjectToWatch);
    vel_bone_x = vel1;
    vel_bone_y = vel2;
    m_bCompleted = false;
}

IC void CScriptWatchAction::SetWatchType(SightManager::ESightType tWatchType)
{
    m_tWatchType = tWatchType;
    m_bCompleted = false;
}

IC void CScriptWatchAction::SetWatchDirection(const Fvector &tDirection)
{
    m_tWatchVector = tDirection;
    m_tGoalType = eGoalTypeDirection;
    m_bCompleted = false;
}

IC void CScriptWatchAction::SetWatchBone(const char* bone_to_watch)
{
    m_bone_to_watch = bone_to_watch;
    m_bCompleted = false;
}

IC void CScriptWatchAction::initialize()
{
}