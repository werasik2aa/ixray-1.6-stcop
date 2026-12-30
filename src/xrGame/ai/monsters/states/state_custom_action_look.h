#pragma once
#include "../state.h"
#include "state_data.h"

template<typename _Object>
class CStateMonsterCustomActionLook : public CState<_Object> {
    typedef CState<_Object> inherited;

    SStateDataActionLook data;

public:
                        CStateMonsterCustomActionLook(_Object *obj);
    virtual ~CStateMonsterCustomActionLook() override;

    virtual void execute() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterCustomActionLookAbstract CStateMonsterCustomActionLook<_Object>

TEMPLATE_SPECIALIZATION
CStateMonsterCustomActionLookAbstract::CStateMonsterCustomActionLook(_Object *obj) : inherited(obj, &data)
{
}

TEMPLATE_SPECIALIZATION
CStateMonsterCustomActionLookAbstract::~CStateMonsterCustomActionLook()
{
}


TEMPLATE_SPECIALIZATION
void CStateMonsterCustomActionLookAbstract::execute()
{
    this->object->set_action(data.action);
    this->object->anim().SetSpecParams(data.spec_params);
    this->object->dir().face_target(data.point);

    if (data.sound_type != u32(-1)) {
        if (data.sound_delay != u32(-1))
            this->object->sound().play(data.sound_type, 0,0,data.sound_delay);
        else
            this->object->sound().play(data.sound_type);
    }

}

TEMPLATE_SPECIALIZATION
bool CStateMonsterCustomActionLookAbstract::check_completion()
{
    if (data.time_out) {
        if (this->time_state_started + data.time_out < time()) return true;
    }

    return false;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterCustomActionLookAbstract
