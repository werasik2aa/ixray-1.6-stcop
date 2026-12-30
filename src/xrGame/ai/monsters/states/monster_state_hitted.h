#pragma once

#include "../state.h"

template<typename _Object>
class CStateMonsterHitted : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

public:
                    CStateMonsterHitted(_Object *obj);
    virtual ~CStateMonsterHitted() override;

    virtual void reselect_state() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}
};

#include "monster_state_hitted_hide.h"
#include "monster_state_hitted_moveout.h"
#include "monster_state_home_point_danger.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterHittedAbstract CStateMonsterHitted<_Object>

TEMPLATE_SPECIALIZATION
CStateMonsterHittedAbstract::CStateMonsterHitted(_Object *obj) : inherited(obj)
{
    this->add_state(eStateHitted_Hide, new CStateMonsterHittedHide<_Object>(obj));
    this->add_state(eStateHitted_MoveOut, new CStateMonsterHittedMoveOut<_Object>(obj));
    this->add_state(eStateHitted_Home, new CStateMonsterDangerMoveToHomePoint<_Object>(obj));
}

TEMPLATE_SPECIALIZATION
CStateMonsterHittedAbstract::~CStateMonsterHitted()
{
}

TEMPLATE_SPECIALIZATION
void CStateMonsterHittedAbstract::reselect_state()
{
    if (this->get_state(eStateHitted_Home)->check_start_conditions()) {
        this->select_state(eStateHitted_Home);
        return;
    }

    if (this->prev_substate == u32(-1)) {
        this->select_state(eStateHitted_Hide);
        return;
    }

    if (this->prev_substate == eStateHitted_Hide) {
        this->select_state(eStateHitted_MoveOut);
        return;
    }

    this->select_state(eStateHitted_Hide);
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterHittedAbstract
