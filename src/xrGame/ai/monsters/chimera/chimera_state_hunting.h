#pragma once
#include "../state.h"

template<typename _Object>
class CStateChimeraHunting : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

    enum {
        eStateMoveToCover,
        eStateComeOut
    };

public:
                        CStateChimeraHunting(_Object *obj);

    virtual void reselect_state();
    virtual bool check_start_conditions();
    virtual bool check_completion();

};

#include "chimera_state_hunting_move_to_cover.h"
#include "chimera_state_hunting_come_out.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateChimeraHuntingAbstract CStateChimeraHunting<_Object>

TEMPLATE_SPECIALIZATION
CStateChimeraHuntingAbstract::CStateChimeraHunting(_Object *obj) : inherited(obj)
{
    add_state(eStateMoveToCover, new CStateChimeraHuntingMoveToCover<_Object> (obj));
    add_state(eStateComeOut, new CStateChimeraHuntingComeOut<_Object> (obj));
}


TEMPLATE_SPECIALIZATION
bool CStateChimeraHuntingAbstract::check_start_conditions()
{
    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraHuntingAbstract::check_completion()
{
    return false;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraHuntingAbstract::reselect_state()
{
    if (prev_substate == u32(-1)) select_state(eStateMoveToCover);
    else if (prev_substate == eStateMoveToCover) select_state(eStateComeOut);
    else select_state(eStateMoveToCover);
}


#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraHuntingAbstract
