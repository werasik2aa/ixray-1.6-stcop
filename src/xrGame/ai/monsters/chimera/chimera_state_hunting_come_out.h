#pragma once
#include "../state.h"

template<typename _Object>
class CStateChimeraHuntingComeOut : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;

public:
                        CStateChimeraHuntingComeOut(_Object *obj);

    virtual void reselect_state();
    virtual bool check_start_conditions();
    virtual bool check_completion();

};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateChimeraHuntingMoveToCoverAbstract CStateChimeraHuntingMoveToCover<_Object>

TEMPLATE_SPECIALIZATION
CStateChimeraHuntingMoveToCoverAbstract::CStateChimeraHuntingMoveToCover(_Object *obj) : inherited(obj)
{
}


TEMPLATE_SPECIALIZATION
bool CStateChimeraHuntingMoveToCoverAbstract::check_start_conditions()
{
    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraHuntingMoveToCoverAbstract::check_completion()
{
    return false;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraHuntingMoveToCoverAbstract::reselect_state()
{
    if (prev_substate == u32(-1)) select_state(eStateMoveToCover);
    else if (prev_substate == eStateMoveToCover) select_state(eStateComeOut);
    else select_state(eStateMoveToCover);
}


#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraHuntingMoveToCoverAbstract
