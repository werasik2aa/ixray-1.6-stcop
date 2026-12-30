////////////////////////////////////////////////////////////////////////////
//	Module 		: script_sound_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script sound action class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "script_abstract_action.h"
#include "../xrScripts/script_export_space.h"
#include "../xrSound/ai_sounds.h"
#include "ai_monster_space.h"
#include "script_sound.h"
#include "ai/monsters/monster_sound_defs.h"

class CScriptSoundAction : public CScriptAbstractAction {
public:
    enum EGoalType {
        eGoalTypeSoundAttached = u32(0),
        eGoalTypeSoundPosition,
        eGoalTypeDummy = u32(-1),
    };

public:
    shared_str m_caSoundToPlay;
    shared_str m_caBoneName;
    EGoalType m_tGoalType;
    bool m_bLooped;
    bool m_bStartedToPlay;
    Fvector m_tSoundPosition;
    Fvector m_tSoundAngles;
    ESoundTypes m_sound_type;
    MonsterSound::EType m_monster_sound;
    int m_monster_sound_delay;
    MonsterSpace::EMonsterHeadAnimType m_tHeadAnimType;

public:
    IC CScriptSoundAction();
    IC CScriptSoundAction(const char* caSoundToPlay, const char* caBoneName, const Fvector &tPositionOffset = Fvector().set(0,0,0), const Fvector &tAngleOffset = Fvector().set(0,0,0), bool bLooped = false, ESoundTypes sound_type = SOUND_TYPE_NO_SOUND);
    IC CScriptSoundAction(const char* caSoundToPlay, Fvector *tPosition, const Fvector &tAngleOffset = Fvector().set(0,0,0), bool bLooped = false, ESoundTypes sound_type = SOUND_TYPE_NO_SOUND);
    IC CScriptSoundAction(CScriptSound *sound, const char* caBoneName, const Fvector &tPositionOffset = Fvector().set(0,0,0), const Fvector &tAngleOffset = Fvector().set(0,0,0), bool bLooped = false, ESoundTypes sound_type = SOUND_TYPE_NO_SOUND);
    IC CScriptSoundAction(CScriptSound *sound, Fvector *tPosition, const Fvector &tAngleOffset = Fvector().set(0,0,0), bool bLooped = false, ESoundTypes sound_type = SOUND_TYPE_NO_SOUND);
    ////////////////////////////////////////////////////////////////////////////////////
    // Monster Specific
    ///////////////////////////////////////////////////////////////////////////////////
    IC CScriptSoundAction(MonsterSound::EType sound_type);
    IC CScriptSoundAction(MonsterSound::EType sound_type, int delay);
    ////////////////////////////////////////////////////////////////////////////////////
    // Trader Specific
    ///////////////////////////////////////////////////////////////////////////////////
    IC CScriptSoundAction(const char* caSoundToPlay, const char* caBoneName, MonsterSpace::EMonsterHeadAnimType head_anim_type);
    virtual ~CScriptSoundAction() override;
            void SetSound(const char* caSoundToPlay);
    IC void SetSound(const CScriptSound &sound);
    IC void SetPosition(const Fvector &tPosition);
    IC void SetBone(const char* caBoneName);
    IC void SetAngles(const Fvector &tAngles);
    IC void SetSoundType(const ESoundTypes sound_type);
    IC void initialize();

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_sound_action.h
//	Created 	: 30.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script sound action class inline functions
////////////////////////////////////////////////////////////////////////////


IC CScriptSoundAction::CScriptSoundAction()
{
    m_caSoundToPlay = "";
    m_caBoneName = "";
    m_tGoalType = eGoalTypeDummy;
    m_bStartedToPlay = false;
    m_bLooped = false;
    m_tSoundPosition.set(0,0,0);
    m_tSoundAngles.set(0,0,0);
    m_bCompleted = true;
    m_monster_sound = MonsterSound::eMonsterSoundDummy;
    m_tHeadAnimType = MonsterSpace::eHeadAnimNone;
}

IC CScriptSoundAction::CScriptSoundAction(const char* caSoundToPlay, const char* caBoneName, const Fvector &tPositionOffset, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type)
{
    m_bLooped = bLooped;
    SetBone(caBoneName);
    SetPosition(tPositionOffset);
    SetAngles(tAngleOffset);
    SetSound(caSoundToPlay);
    SetSoundType(sound_type);
    m_monster_sound = MonsterSound::eMonsterSoundDummy;
    m_tHeadAnimType = MonsterSpace::eHeadAnimNone;
}

IC CScriptSoundAction::CScriptSoundAction(const char* caSoundToPlay, Fvector *tPosition, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type)
{
    m_bLooped = bLooped;
    SetSound(caSoundToPlay);
    SetPosition(*tPosition);
    SetAngles(tAngleOffset);
    SetSoundType(sound_type);
    m_monster_sound = MonsterSound::eMonsterSoundDummy;
    m_tHeadAnimType = MonsterSpace::eHeadAnimNone;
}

IC CScriptSoundAction::CScriptSoundAction(CScriptSound *sound, const char* caBoneName, Fvector const& tPositionOffset, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type)
{
    m_bLooped = bLooped;
    SetBone(caBoneName);
    SetPosition(tPositionOffset);
    SetAngles(tAngleOffset);
    SetSound(*sound);
    SetSoundType(sound_type);
    m_monster_sound = MonsterSound::eMonsterSoundDummy;
    m_tHeadAnimType = MonsterSpace::eHeadAnimNone;
}

IC CScriptSoundAction::CScriptSoundAction(CScriptSound *sound, Fvector *tPosition, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type)
{
    m_bLooped = bLooped;
    SetSound(*sound);
    SetPosition(*tPosition);
    SetAngles(tAngleOffset);
    SetSoundType(sound_type);
    m_monster_sound = MonsterSound::eMonsterSoundDummy;
    m_tHeadAnimType = MonsterSpace::eHeadAnimNone;
}

////////////////////////////////////////////////////////////////////////////////////
// Monster Specific
///////////////////////////////////////////////////////////////////////////////////

IC CScriptSoundAction::CScriptSoundAction(MonsterSound::EType sound_type)
{
    m_monster_sound = sound_type;
    m_monster_sound_delay = int (-1);
    m_bCompleted = false;
}

IC CScriptSoundAction::CScriptSoundAction(MonsterSound::EType sound_type, int delay)
{
    m_monster_sound = sound_type;
    m_monster_sound_delay = delay;
    m_bCompleted = false;
}

////////////////////////////////////////////////////////////////////////////////////
// Trader Specific
///////////////////////////////////////////////////////////////////////////////////

IC CScriptSoundAction::CScriptSoundAction(const char* caSoundToPlay, const char* caBoneName, MonsterSpace::EMonsterHeadAnimType head_anim_type)
{
    SetBone(caBoneName);
    SetSound(caSoundToPlay);
    m_tSoundPosition.set(0,0,0);
    m_tSoundAngles.set(0,0,0);
    m_bCompleted = false;
    m_bLooped = false;
    m_tHeadAnimType = head_anim_type;
    m_monster_sound = MonsterSound::eMonsterSoundDummy;
}

///////////////////////////////////////////////////////////////////////////////////

IC void CScriptSoundAction::SetSound(const CScriptSound &sound)
{
    m_caSoundToPlay = sound.m_caSoundToPlay;
    m_tGoalType = eGoalTypeSoundAttached;
    m_bStartedToPlay = false;
    m_bCompleted = false;
}

IC void CScriptSoundAction::SetPosition(const Fvector &tPosition)
{
    m_tSoundPosition = tPosition;
    m_tGoalType = eGoalTypeSoundPosition;
    m_bStartedToPlay = false;
}

IC void CScriptSoundAction::SetBone(const char* caBoneName)
{
    m_caBoneName = caBoneName;
    m_bStartedToPlay = false;
}

IC void CScriptSoundAction::SetAngles(const Fvector &tAngles)
{
    m_tSoundAngles = tAngles;
    m_bStartedToPlay = false;
}

IC void CScriptSoundAction::SetSoundType(const ESoundTypes sound_type)
{
    m_sound_type = sound_type;
    m_bStartedToPlay = false;
}

IC void CScriptSoundAction::initialize()
{
    m_bStartedToPlay = false;
}
