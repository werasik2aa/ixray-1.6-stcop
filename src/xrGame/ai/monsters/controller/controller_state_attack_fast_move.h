#pragma once

#include "../state.h"

template<typename _Object>
class CStateControllerFastMove : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
public:
                        CStateControllerFastMove(_Object *obj) : inherited(obj) {}
    virtual void initialize();
    virtual void finalize();
    virtual void critical_finalize();

    virtual void execute();
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateControllerFastMoveAbstract CStateControllerFastMove<_Object>

TEMPLATE_SPECIALIZATION
void CStateControllerFastMoveAbstract::initialize()
{
    inherited::initialize();

    object->set_mental_state(CController::eStateIdle);
}

TEMPLATE_SPECIALIZATION
void CStateControllerFastMoveAbstract::finalize()
{
    inherited::finalize();
    object->set_mental_state(CController::eStateDanger);
}

TEMPLATE_SPECIALIZATION
void CStateControllerFastMoveAbstract::critical_finalize()
{
    inherited::critical_finalize();
    object->set_mental_state(CController::eStateDanger);
}


TEMPLATE_SPECIALIZATION
void CStateControllerFastMoveAbstract::execute()
{
    object->set_action(ACT_RUN);

    //select another cover


}

#undef TEMPLATE_SPECIALIZATION
#undef CStateControllerFastMoveAbstract
