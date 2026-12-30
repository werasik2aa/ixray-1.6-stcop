#pragma once
#include "../state.h"

template<typename _Object>
class CStateMonsterDangerMoveToHomePoint : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

    u32 m_target_node;
    bool m_skip_camp;
    Fvector m_danger_pos;

public:
                        CStateMonsterDangerMoveToHomePoint(_Object *obj);
    virtual void initialize() override;
    virtual void finalize() override;
    virtual void critical_finalize() override;

    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}

    virtual void reselect_state() override;
    virtual void setup_substates() override;
private:
            Fvector &get_most_danger_pos();
};

#include "state_move_to_point.h"
#include "state_look_point.h"
#include "state_custom_action.h"
#include "../../../cover_point.h"
#include "../monster_cover_manager.h"
#include "../monster_home.h"
#include "../ai_monster_squad.h"
#include "../ai_monster_squad_manager.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterDangerMoveToHomePointAbstract CStateMonsterDangerMoveToHomePoint<_Object>

//////////////////////////////////////////////////////////////////////////
// Construct Substates
//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
CStateMonsterDangerMoveToHomePointAbstract::CStateMonsterDangerMoveToHomePoint(_Object *obj) : inherited(obj)
{
    this->add_state(eStatePanic_HomePoint_Hide, new CStateMonsterMoveToPointEx<_Object> (obj));
    this->add_state(eStatePanic_HomePoint_LookOpenPlace, new CStateMonsterLookToPoint<_Object> (obj));
    this->add_state(eStatePanic_HomePoint_Camp, new CStateMonsterCustomAction<_Object> (obj));
}

//////////////////////////////////////////////////////////////////////////
// Initialize/Finalize
//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
void CStateMonsterDangerMoveToHomePointAbstract::initialize()
{
    inherited::initialize();

    // get the most danger position
    get_most_danger_pos();

    m_target_node = this->object->Home->get_place_in_cover();
    m_skip_camp = false;

    if (m_target_node == u32(-1)) {
        m_target_node = this->object->Home->get_place();
        m_skip_camp = true;
    }

    if (CMonsterSquad* squad = monster_squad().get_squad(this->object))
        squad->lock_cover(m_target_node);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterDangerMoveToHomePointAbstract::finalize()
{
    inherited::finalize();
    if (CMonsterSquad* squad = monster_squad().get_squad(this->object))
        squad->unlock_cover(m_target_node);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterDangerMoveToHomePointAbstract::critical_finalize()
{
    inherited::critical_finalize();

    if (CMonsterSquad* squad = monster_squad().get_squad(this->object))
        squad->unlock_cover(m_target_node);
}

//////////////////////////////////////////////////////////////////////////
// Check Start Conditions / Completion
//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
bool CStateMonsterDangerMoveToHomePointAbstract::check_start_conditions()
{
    return (!this->object->Home->at_home() && !this->object->Home->at_home(get_most_danger_pos()));
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterDangerMoveToHomePointAbstract::check_completion()
{
    if (this->object->HitMemory.get_last_hit_time() > this->time_state_started) return true;
    if (m_skip_camp && (this->prev_substate != u32(-1)) && (this->prev_substate != eStatePanic_HomePoint_Hide)) return true;

    return false;
}

//////////////////////////////////////////////////////////////////////////
// Select Substate
//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
void CStateMonsterDangerMoveToHomePointAbstract::reselect_state()
{
    if (this->prev_substate == u32(-1)) {
        this->select_state(eStatePanic_HomePoint_Hide);
        return;
    }

    if (this->prev_substate == eStatePanic_HomePoint_Hide) {
        this->select_state(eStatePanic_HomePoint_LookOpenPlace);
        return;
    }

    this->select_state(eStatePanic_HomePoint_Camp);
}

//////////////////////////////////////////////////////////////////////////
// Setup Substates
//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
void CStateMonsterDangerMoveToHomePointAbstract::setup_substates()
{
    state_ptr state = this->get_state_current();

    if (this->current_substate == eStatePanic_HomePoint_Hide) {
        SStateDataMoveToPointEx data;

        data.vertex = m_target_node;
        data.point = ai().level_graph().vertex_position(data.vertex);
        data.action.action = ACT_RUN;
        data.action.time_out = 0; // do not use time out
        data.completion_dist = 1.f; // get exactly to the point
        data.time_to_rebuild = 0; // do not rebuild
        data.accelerated = true;
        data.braking = false;
        data.accel_type = eAT_Aggressive;
        data.action.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.action.sound_delay = this->object->db().m_dwAttackSndDelay;

        state->fill_data_with(&data, sizeof(SStateDataMoveToPointEx));
        return;
    }

    if (this->current_substate == eStatePanic_HomePoint_LookOpenPlace) {

        SStateDataLookToPoint data;

        Fvector dir;
        this->object->CoverMan->less_cover_direction(dir);

        data.point.mad(this->object->Position(),dir,10.f);
        data.action.action = ACT_STAND_IDLE;
        data.action.time_out = 2000;
        data.action.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.action.sound_delay = this->object->db().m_dwIdleSndDelay;
        data.face_delay = 0;

        state->fill_data_with(&data, sizeof(SStateDataLookToPoint));
        return;
    }

    if (this->current_substate == eStatePanic_HomePoint_Camp) {
        SStateDataAction data;

        data.action = ACT_LOOK_AROUND;
        data.time_out = 7000; // do not use time out
        data.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.sound_delay = this->object->db().m_dwIdleSndDelay;

        state->fill_data_with(&data, sizeof(SStateDataAction));

        return;
    }
}
TEMPLATE_SPECIALIZATION
Fvector &CStateMonsterDangerMoveToHomePointAbstract::get_most_danger_pos()
{
    m_danger_pos.set(0,0,0);

    if (this->object->HitMemory.is_hit()) {
        m_danger_pos = this->object->HitMemory.get_last_hit_position();
    } else if (this->object->hear_dangerous_sound) {
        m_danger_pos = this->object->SoundMemory.GetSound().position;
    }

    return m_danger_pos;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterDangerMoveToHomePointAbstract
