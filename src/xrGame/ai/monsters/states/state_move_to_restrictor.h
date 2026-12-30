#pragma once
#include "../state.h"

template<typename _Object>
class CStateMonsterMoveToRestrictor : public CState<_Object> {
    typedef CState<_Object> inherited;

public:
                        CStateMonsterMoveToRestrictor(_Object *obj) : inherited(obj) {}
    virtual ~CStateMonsterMoveToRestrictor() override = default;

    virtual void initialize() override;
    virtual void execute() override;

    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterMoveToRestrictorAbstract CStateMonsterMoveToRestrictor<_Object>

TEMPLATE_SPECIALIZATION
void CStateMonsterMoveToRestrictorAbstract::initialize()
{
    inherited::initialize();
    this->object->path().prepare_builder();

    Fvector position;
    u32 node = this->object->control().path_builder().restrictions().accessible_nearest(this->object->Position(), position);

    if (ai().level_graph().valid_vertex_id(node)) {
        this->object->path().set_target_point(ai().level_graph().vertex_position(node), node);
    }
}

TEMPLATE_SPECIALIZATION
void CStateMonsterMoveToRestrictorAbstract::execute()
{
    this->object->set_action(ACT_RUN);

    this->object->anim().accel_activate(EAccelType(eAT_Aggressive));
    this->object->anim().accel_set_braking(true);
    this->object->set_state_sound(MonsterSound::eMonsterSoundIdle);
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterMoveToRestrictorAbstract::check_start_conditions()
{
    return (!this->object->control().path_builder().accessible(this->object->Position()));
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterMoveToRestrictorAbstract::check_completion()
{
    return (this->object->control().path_builder().accessible(this->object->Position()));
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterMoveToRestrictorAbstract
