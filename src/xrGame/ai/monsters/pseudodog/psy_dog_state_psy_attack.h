#pragma once

#include "../state.h"

template<typename _Object>
class CStatePsyDogPsyAttack : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

public:
                        CStatePsyDogPsyAttack(_Object *obj);
    virtual ~CStatePsyDogPsyAttack() override = default;

    virtual void reselect_state() override;
    virtual void remove_links(CObject* object) override { inherited::remove_links(object);}
};

#include "psy_dog_state_psy_attack_hide.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStatePsyDogPsyAttackAbstract CStatePsyDogPsyAttack<_Object>

TEMPLATE_SPECIALIZATION
CStatePsyDogPsyAttackAbstract::CStatePsyDogPsyAttack(_Object *obj) : inherited(obj)
{
    this->add_state(eStateAttack_HideInCover, new CStatePsyDogHide<_Object> (obj));
}
TEMPLATE_SPECIALIZATION
void CStatePsyDogPsyAttackAbstract::reselect_state()
{
    this->select_state(eStateAttack_HideInCover);
}


#undef TEMPLATE_SPECIALIZATION
#undef CStatePsyDogPsyAttackAbstract
