#pragma once

#include "../state.h"

template<typename _Object>
class CStateMonsterFindEnemyLook : public CState<_Object> {
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

    bool look_right_side;
    u8 current_stage;
    Fvector target_point;

    Fvector current_dir;
    Fvector start_position;

    enum {
        eMoveToPoint = u32(0),
        eLookAround,
        eTurnToPoint
    } ;

public:
                        CStateMonsterFindEnemyLook(_Object *obj);
    virtual ~CStateMonsterFindEnemyLook() override;

    virtual void initialize() override;
    virtual void reselect_state() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}

    virtual void setup_substates() override;
};

#include "state_move_to_point.h"
#include "state_look_point.h"
#include "state_custom_action.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterFindEnemyLookAbstract CStateMonsterFindEnemyLook<_Object>

TEMPLATE_SPECIALIZATION
CStateMonsterFindEnemyLookAbstract::CStateMonsterFindEnemyLook(_Object *obj) : inherited(obj)
{
    this->add_state(eStateFindEnemy_LookAround_MoveToPoint, new CStateMonsterMoveToPoint<_Object> (obj));
    this->add_state(eStateFindEnemy_LookAround_LookAround, new CStateMonsterCustomAction<_Object> (obj));
    this->add_state(eStateFindEnemy_LookAround_TurnToPoint, new CStateMonsterLookToPoint<_Object> (obj));
}

TEMPLATE_SPECIALIZATION
CStateMonsterFindEnemyLookAbstract::~CStateMonsterFindEnemyLook()
{
}

TEMPLATE_SPECIALIZATION
void CStateMonsterFindEnemyLookAbstract::initialize()
{
    inherited::initialize();

    look_right_side = ((Random.randI(2)) ? true : false);
    current_stage = 0;
    target_point = Fvector().set(0.f,0.f,0.f);

    current_dir = this->object->Direction();
    start_position = this->object->Position();
}


TEMPLATE_SPECIALIZATION
void CStateMonsterFindEnemyLookAbstract::reselect_state()
{
    if ((current_stage == 1) || (current_stage == 3)) {
        float h,p;
        current_dir.getHP(h,p);

        h += ((look_right_side) ? (-deg(120)) : deg(120));
        current_dir.setHP(h,p);
        current_dir.normalize();
        target_point.mad(start_position, current_dir, Random.randF(4.f,5.f));
        this->select_state((Random.randI(2)) ? eStateFindEnemy_LookAround_MoveToPoint : eStateFindEnemy_LookAround_TurnToPoint);

    } else this->select_state(eStateFindEnemy_LookAround_LookAround);

    current_stage++;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterFindEnemyLookAbstract::check_completion()
{
    if (current_stage < 5) return false;
    return true;
}

TEMPLATE_SPECIALIZATION
void CStateMonsterFindEnemyLookAbstract::setup_substates()
{
    state_ptr state = this->get_state_current();

    if (this->current_substate == eStateFindEnemy_LookAround_MoveToPoint) {

        SStateDataMoveToPoint data;
        data.point = target_point;
        data.vertex = u32(-1);
        data.accelerated = true;
        data.braking = false;
        data.accel_type = eAT_Aggressive;
        data.action.action = ACT_RUN;
        data.action.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.action.sound_delay = this->object->db().m_dwAttackSndDelay;


        state->fill_data_with(&data, sizeof(SStateDataMoveToPoint));

        return;
    }

    if (this->current_substate == eStateFindEnemy_LookAround_LookAround) {
        SStateDataAction data;

        data.action = ACT_LOOK_AROUND;
        data.time_out = 2000;
        data.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.sound_delay = this->object->db().m_dwAttackSndDelay;

        state->fill_data_with(&data, sizeof(SStateDataAction));

        return;
    }

    if (this->current_substate == eStateFindEnemy_LookAround_TurnToPoint) {
        SStateDataLookToPoint data;

        data.point = target_point;
        data.action.action = ACT_STAND_IDLE;
        data.action.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.action.sound_delay = this->object->db().m_dwAttackSndDelay;

        state->fill_data_with(&data, sizeof(SStateDataLookToPoint));

        return;
    }
}
