////////////////////////////////////////////////////////////////////////////
//	Module 		: script_object_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script object action class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "script_abstract_action.h"
#include "../xrScripts/script_export_space.h"
#include "ai_monster_space.h"

class CScriptGameObject;

class CScriptObjectAction : public CScriptAbstractAction {
public:
    CObject *m_tpObject;
    MonsterSpace::EObjectAction m_tGoalType;
    u32 m_dwQueueSize;
    shared_str m_caBoneName;

public:
    IC CScriptObjectAction();
    IC CScriptObjectAction(CScriptGameObject *tpLuaGameObject, MonsterSpace::EObjectAction tObjectActionType, u32 dwQueueSize = u32(-1));
    IC CScriptObjectAction(const char* caBoneName, MonsterSpace::EObjectAction tObjectActionType);
    IC CScriptObjectAction(MonsterSpace::EObjectAction tObjectActionType);
    virtual ~CScriptObjectAction() override;
            void SetObject(CScriptGameObject *tpLuaGameObject);
    IC void SetObject(const char* caBoneName);
    IC void SetObjectAction(MonsterSpace::EObjectAction tObjectActionType);
    IC void SetQueueSize(u32 dwQueueSize);
    IC void initialize();

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_object_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script object action class inline functions
////////////////////////////////////////////////////////////////////////////


IC CScriptObjectAction::CScriptObjectAction()
{
    m_tpObject = 0;
    m_tGoalType = MonsterSpace::eObjectActionIdle;
    m_bCompleted = true;
}

IC CScriptObjectAction::CScriptObjectAction(CScriptGameObject *tpLuaGameObject, MonsterSpace::EObjectAction tObjectActionType, u32 dwQueueSize)
{
    SetObject(tpLuaGameObject);
    SetObjectAction(tObjectActionType);
    SetQueueSize(dwQueueSize);
}

IC CScriptObjectAction::CScriptObjectAction(const char* caBoneName, MonsterSpace::EObjectAction tObjectActionType)
{
    SetObject(caBoneName);
    SetObjectAction(tObjectActionType);
}

IC CScriptObjectAction::CScriptObjectAction(MonsterSpace::EObjectAction tObjectActionType)
{
    SetObjectAction(tObjectActionType);
}

IC void CScriptObjectAction::SetObject(const char* caBoneName)
{
    m_caBoneName = caBoneName;
    m_bCompleted = false;
}

IC void CScriptObjectAction::SetObjectAction(MonsterSpace::EObjectAction tObjectActionType)
{
    m_tGoalType = tObjectActionType;
    m_bCompleted = false;
}

IC void CScriptObjectAction::SetQueueSize(u32 dwQueueSize)
{
    m_dwQueueSize = dwQueueSize;
    m_bCompleted = false;
}

IC void CScriptObjectAction::initialize()
{
}