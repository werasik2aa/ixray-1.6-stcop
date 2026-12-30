#pragma once

#include "../state.h"

template<typename _Object>
class CStateMonsterFindEnemyWalkAround : public CState<_Object> {
    typedef CState<_Object> inherited;

public:
                        CStateMonsterFindEnemyWalkAround(_Object *obj) : inherited(obj) {}
    virtual void execute() override;
    virtual bool check_completion() override {return false;}
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterFindEnemyWalkAbstract CStateMonsterFindEnemyWalkAround<_Object>

TEMPLATE_SPECIALIZATION
void CStateMonsterFindEnemyWalkAbstract::execute()
{
    this->object->set_action(ACT_STAND_IDLE);
    this->object->set_state_sound(MonsterSound::eMonsterSoundAggressive);
}
