#pragma once

#include "../state.h"
#include "../states/monster_state_attack.h"

template<typename _Object>
class CStateBurerAttackMelee : public CStateMonsterAttack<_Object> {
    typedef CStateMonsterAttack<_Object> inherited;

public:
                        CStateBurerAttackMelee(_Object *obj);
    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateBurerAttackMeleeAbstract CStateBurerAttackMelee<_Object>

#define MIN_DIST_MELEE_ATTACK	5.f
#define MAX_DIST_MELEE_ATTACK	9.f

TEMPLATE_SPECIALIZATION
CStateBurerAttackMeleeAbstract::CStateBurerAttackMelee(_Object *obj) : inherited(obj)
{
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackMeleeAbstract::check_start_conditions()
{
    float dist = this->object->Position().distance_to(this->object->EnemyMan.GetTrackingPosition());
    if (dist > MIN_DIST_MELEE_ATTACK) return false;

    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackMeleeAbstract::check_completion()
{
    float dist = this->object->Position().distance_to(this->object->EnemyMan.GetTrackingPosition());
    if (dist < MAX_DIST_MELEE_ATTACK) return false;

    return true;

}

#undef TEMPLATE_SPECIALIZATION
#undef CStateBurerAttackMeleeAbstract
