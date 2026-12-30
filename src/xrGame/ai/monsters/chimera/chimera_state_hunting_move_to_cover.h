#pragma once
#include "../state.h"

template<typename _Object>
class CStateChimeraHuntingMoveToCover : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;

public:
                        CStateChimeraHuntingMoveToCover(_Object *obj);

    virtual void initialize();
    virtual void execute();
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
void CStateChimeraHuntingMoveToCoverAbstract::initialize()
{
    inherited::initialize();


}

TEMPLATE_SPECIALIZATION
bool CStateChimeraHuntingMoveToCoverAbstract::check_completion()
{
    return false;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraHuntingMoveToCoverAbstract::execute()
{

}


#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraHuntingMoveToCoverAbstract
