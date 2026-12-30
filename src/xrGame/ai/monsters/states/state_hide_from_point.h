#pragma once
#include "../state.h"
#include "state_data.h"

template<typename _Object>
class CStateMonsterHideFromPoint : public CState<_Object> {
    typedef CState<_Object> inherited;

    SStateHideFromPoint data;

public:
                        CStateMonsterHideFromPoint(_Object *obj) : inherited(obj, &data){}
    virtual ~CStateMonsterHideFromPoint() override = default;

    virtual void initialize() override;
    virtual void execute() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}

    virtual bool check_completion() override;

};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterHideFromPointAbstract CStateMonsterHideFromPoint<_Object>
#define DIST_TO_PATH_END		1.5f

TEMPLATE_SPECIALIZATION
void CStateMonsterHideFromPointAbstract::initialize()
{
    inherited::initialize();

    this->object->path().prepare_builder();
}

TEMPLATE_SPECIALIZATION
void CStateMonsterHideFromPointAbstract::execute()
{
    this->object->set_action(data.action.action);
    this->object->anim().SetSpecParams(data.action.spec_params);

    this->object->path().set_retreat_from_point(data.point);
    this->object->path().set_generic_parameters();

    if (data.accelerated) {
        this->object->anim().accel_activate(EAccelType(data.accel_type));
        this->object->anim().accel_set_braking(data.braking);
    }

    if (data.action.sound_type != u32(-1)) {
        this->object->set_state_sound(data.action.sound_type, data.action.sound_delay == u32(-1));
    }
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterHideFromPointAbstract::check_completion()
{
    if (data.action.time_out !=0) {
        if (this->time_state_started + data.action.time_out < Device.dwTimeGlobal)
            return true;
    }

    return false;
}

#undef DIST_TO_PATH_END
#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterHideFromPointAbstract
