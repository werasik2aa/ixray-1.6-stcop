#pragma once
#include "../state.h"

template<typename _Object>
class CStateControllerPanic : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

    enum {
        eStateRun = u32(0),
        eStateSteal,
        eStateLookAround,
    };

public:
                        CStateControllerPanic(_Object *obj);
    virtual ~CStateControllerPanic();

    virtual void reselect_state();
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateControllerPanicAbstract CStateControllerPanic<_Object>

TEMPLATE_SPECIALIZATION
CStateControllerPanicAbstract::CStateControllerPanic(_Object *obj) : inherited(obj)
{
    //state_ptr state_run;
    //add_state	(eStateRun,	state_run);
}

TEMPLATE_SPECIALIZATION
CStateControllerPanicAbstract::~CStateControllerPanic()
{
}

TEMPLATE_SPECIALIZATION
void CStateControllerPanicAbstract::reselect_state()
{
}
