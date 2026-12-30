#pragma once
#include "../state.h"

template<typename _Object>
class CStateControllerTube : public CState<_Object> {
    typedef CState<_Object> inherited;

public:
                        CStateControllerTube(_Object *obj) : inherited(obj){}
    virtual void execute() override;
    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
};

#include "controller_psy_hit.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateControllerTubeAbstract CStateControllerTube<_Object>

TEMPLATE_SPECIALIZATION
void CStateControllerTubeAbstract::execute()
{
    this->object->control().activate(ControlCom::eComCustom1);
    this->object->set_action(ACT_STAND_IDLE);
}

#define SEE_ENEMY_DURATION 1000

TEMPLATE_SPECIALIZATION
bool CStateControllerTubeAbstract::check_start_conditions()
{
    if (this->object->EnemyMan.see_enemy_duration() < SEE_ENEMY_DURATION) return false;
    if (!this->object->m_psy_hit->check_start_conditions()) return false;

    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateControllerTubeAbstract::check_completion()
{
    return (!this->object->m_psy_hit->is_active());
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateControllerTubeAbstract

