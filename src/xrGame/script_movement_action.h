////////////////////////////////////////////////////////////////////////////
//	Module 		: script_movement_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script movement action class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "script_abstract_action.h"
#include "../xrScripts/script_export_space.h"
#include "patrol_path_manager_space.h"
#include "detail_path_manager_space.h"
#include "ai_monster_space.h"
#include "patrol_path_manager_space.h"

class CPatrolPath;
class CScriptGameObject;
class CPatrolPathParams;

class CScriptMovementAction : public CScriptAbstractAction {
public:
    enum EGoalType {
        eGoalTypeObject = u32(0),
        eGoalTypePatrolPath,
        eGoalTypePathPosition,
        eGoalTypeNoPathPosition,
        eGoalTypePathNodePosition,
        eGoalTypeInput,
        eGoalTypeJumpToPosition,
        eGoalTypeFollowLeader,
        eGoalTypeDummy = u32(-1),
    };

    enum EInputKeys {
        eInputKeyNone = u32(1) << 0,
        eInputKeyForward = u32(1) << 1,
        eInputKeyBack = u32(1) << 2,
        eInputKeyLeft = u32(1) << 3,
        eInputKeyRight = u32(1) << 4,
        eInputKeyShiftUp = u32(1) << 5,
        eInputKeyShiftDown = u32(1) << 6,
        eInputKeyBreaks = u32(1) << 7,
        eInputKeyEngineOn = u32(1) << 8,
        eInputKeyEngineOff = u32(1) << 9,
        eInputKeyDummy = u32(1) << 10,
    };

public:
    shared_str m_path_name;
    MonsterSpace::EBodyState m_tBodyState;
    MonsterSpace::EMovementType m_tMovementType;
    DetailPathManager::EDetailPathType m_tPathType;
    CObject *m_tpObjectToGo;
    xr_shared_ptr<const CPatrolPath> m_path;
    PatrolPathManager::EPatrolStartType m_tPatrolPathStart;
    PatrolPathManager::EPatrolRouteType m_tPatrolPathStop;
    Fvector m_tDestinationPosition;
    u32 m_tNodeID;
    EGoalType m_tGoalType;
    float m_fSpeed;
    bool m_bRandom;
    EInputKeys m_tInputKeys;
    MonsterSpace::EScriptMonsterMoveAction m_tMoveAction;
    MonsterSpace::EScriptMonsterSpeedParam m_tSpeedParam;
    u32 m_previous_patrol_point;
    float m_fDistToEnd;

public:
    float m_jump_factor;

public:
                    CScriptMovementAction();
    IC CScriptMovementAction(MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, CScriptGameObject *tpObjectToGo, float fSpeed = 0.f);
                    CScriptMovementAction(MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, CPatrolPathParams *tPatrolPathParams, float fSpeed = 0.f);
    IC CScriptMovementAction(MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, Fvector *tPosition, float fSpeed = 0.f);
                    CScriptMovementAction(Fvector *tPosition, float fSpeed);
    IC CScriptMovementAction(EInputKeys tInputKeys, float fSpeed = 0.f);
    // --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
    // Monsters
    // --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
                    CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, Fvector *tPosition, float dist_to_end = -1.f);
                    CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, CPatrolPathParams *tPatrolPathParams, float dist_to_end = -1.f);
                    CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, CScriptGameObject *tpObjectToGo, float dist_to_end = -1.f);
                    CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, u32 node_id, Fvector *tPosition, float dist_to_end = -1.f);
    IC CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, Fvector *tPosition, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param);
                    CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, CPatrolPathParams *tPatrolPathParams, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param);
    IC CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, CScriptGameObject *tpObjectToGo, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param);
    virtual ~CScriptMovementAction() override;
    IC void SetBodyState(const MonsterSpace::EBodyState tBodyState);
    IC void SetMovementType(const MonsterSpace::EMovementType tMovementType);
    IC void SetPathType(const DetailPathManager::EDetailPathType tPathType);
            void SetObjectToGo(CScriptGameObject *tpObjectToGo);
            void SetPatrolPath(const CPatrolPath *path, shared_str path_name);
        IC void SetPatrolPath(xr_shared_ptr<const CPatrolPath> path, shared_str path_name);
    IC void SetPosition(const Fvector &tPosition);
    IC void SetSpeed(float fSpeed);
    IC void SetPatrolStart(PatrolPathManager::EPatrolStartType tPatrolPathStart);
    IC void SetPatrolStop(PatrolPathManager::EPatrolRouteType tPatrolPathStop);
    IC void SetPatrolRandom(bool bRandom);
    IC void SetInputKeys(const EInputKeys tInputKeys);
    IC void initialize();

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_movement_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script movement action class inline functions
////////////////////////////////////////////////////////////////////////////


IC CScriptMovementAction::CScriptMovementAction(MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, CScriptGameObject *tpObjectToGo, float fSpeed)
{
    SetBodyState(tBodyState);
    SetMovementType(tMovementType);
    SetPathType(tPathType);
    SetObjectToGo(tpObjectToGo);
    SetSpeed(fSpeed);
}

IC CScriptMovementAction::CScriptMovementAction(MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, Fvector *tPosition, float fSpeed)
{
    SetBodyState(tBodyState);
    SetMovementType(tMovementType);
    SetPathType(tPathType);
    SetPosition(*tPosition);
    SetSpeed(fSpeed);
}

IC CScriptMovementAction::CScriptMovementAction(const EInputKeys tInputKeys, float fSpeed)
{
    SetInputKeys(tInputKeys);
    SetSpeed(fSpeed);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Monsters
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
IC CScriptMovementAction::CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, Fvector *tPosition, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param)
{
    m_tMoveAction = tAct;
    SetPosition(*tPosition);
    m_tSpeedParam = speed_param;
    m_fDistToEnd = dist_to_end;
}

IC CScriptMovementAction::CScriptMovementAction(MonsterSpace::EScriptMonsterMoveAction tAct, CScriptGameObject *tpObjectToGo, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param)
{
    m_tMoveAction = tAct;
    SetObjectToGo(tpObjectToGo);
    m_tSpeedParam = speed_param;
    m_fDistToEnd = dist_to_end;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
IC void CScriptMovementAction::SetBodyState(const MonsterSpace::EBodyState tBodyState)
{
    m_tBodyState = tBodyState;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetMovementType(const MonsterSpace::EMovementType tMovementType)
{
    m_tMovementType = tMovementType;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetPathType(const DetailPathManager::EDetailPathType tPathType)
{
    m_tPathType = tPathType;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetPatrolPath(xr_shared_ptr<const CPatrolPath> path, shared_str path_name)
{
    m_path = std::move(path);
    m_path_name = path_name;
    m_tGoalType = eGoalTypePatrolPath;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetPosition(const Fvector &tPosition)
{
    m_tDestinationPosition = tPosition;
    m_tGoalType = eGoalTypePathPosition;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetSpeed(float fSpeed)
{
    m_fSpeed = fSpeed;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetPatrolStart(PatrolPathManager::EPatrolStartType tPatrolPathStart)
{
    m_tPatrolPathStart = tPatrolPathStart;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetPatrolStop(PatrolPathManager::EPatrolRouteType tPatrolPathStop)
{
    m_tPatrolPathStop = tPatrolPathStop;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetPatrolRandom(bool bRandom)
{
    m_bRandom = bRandom;
    m_bCompleted = false;
}

IC void CScriptMovementAction::SetInputKeys(const EInputKeys tInputKeys)
{
    m_tInputKeys = tInputKeys;
    m_tGoalType = eGoalTypeInput;
    m_bCompleted = false;
}

IC void CScriptMovementAction::initialize()
{
}
