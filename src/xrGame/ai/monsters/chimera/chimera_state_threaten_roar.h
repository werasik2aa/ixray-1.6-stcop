#pragma once
#include "../state.h"

template<typename _Object>
class CStateChimeraThreatenRoar : public CState<_Object> {
    typedef CState<_Object> inherited;

public:
    IC CStateChimeraThreatenRoar(_Object *obj) : inherited(obj){}

    virtual void initialize() override;
    virtual void execute() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object) override { inherited::remove_links(object);}
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>
#define CStateChimeraThreatenRoarAbstract CStateChimeraThreatenRoar<_Object>

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenRoarAbstract::initialize()
{
    inherited::initialize();

}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenRoarAbstract::execute()
{

    this->object->set_action(ACT_STAND_IDLE);
    this->object->anim().SetSpecParams(ASP_THREATEN);
    this->object->set_state_sound(MonsterSound::eMonsterSoundThreaten);
    this->object->dir().face_target(this->object->EnemyMan.get_enemy(), 1200);
}

#define STATE_TIME_OUT	4000

TEMPLATE_SPECIALIZATION
bool CStateChimeraThreatenRoarAbstract::check_completion()
{
    if (this->time_state_started + STATE_TIME_OUT < Device.dwTimeGlobal) return true;
    return false;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraThreatenRoarAbstract
