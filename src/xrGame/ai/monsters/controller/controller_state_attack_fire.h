#pragma once

template<typename _Object>
class CStateControlFire : public CState<_Object> {
    typedef CState<_Object> inherited;

    u32 m_time_started;
    u32 m_time_state_last_execute;

public:

                    CStateControlFire(_Object *obj) : inherited(obj) {}
    virtual ~CStateControlFire() override = default;

    virtual void reinit() override;
    virtual void initialize() override;
    virtual void execute() override;
    virtual void finalize() override;
    virtual void critical_finalize() override;
    virtual bool check_completion() override;
    virtual bool check_start_conditions() override;

};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>
#define CStateControlFireAbstract CStateControlFire<_Object>

#define MIN_ENEMY_DISTANCE	10.f
#define STATE_MAX_TIME		3000
#define STATE_EXECUTE_DELAY	5000

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::reinit()
{
    inherited::reinit();

    m_time_state_last_execute = 0;

}

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::initialize()
{
    inherited::initialize();
    this->object->set_psy_fire_delay_zero();
    this->m_time_started = time();
}

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::execute()
{
    this->object->dir().face_target(this->object->EnemyMan.get_enemy());
    this->object->custom_dir().head_look_point(get_head_position(const_cast<CEntityAlive *>(this->object->EnemyMan.get_enemy())));

    this->object->custom_anim().set_body_state(CControllerAnimation::eTorsoIdle,CControllerAnimation::eLegsTypeSteal);
}

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::finalize()
{
    inherited::finalize();
    this->object->set_psy_fire_delay_default();
    m_time_state_last_execute = time();
}
TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::critical_finalize()
{
    inherited::critical_finalize();
    this->object->set_psy_fire_delay_default();
    m_time_state_last_execute = time();
}


TEMPLATE_SPECIALIZATION
bool CStateControlFireAbstract::check_start_conditions()
{
    if (!this->object->EnemyMan.see_enemy_now()) return false;
    if (this->object->EnemyMan.GetTrackingPosition().distance_to(this->object->Position()) < MIN_ENEMY_DISTANCE) return false;
    if (m_time_state_last_execute + STATE_EXECUTE_DELAY > time()) return false;

    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateControlFireAbstract::check_completion()
{
    if (!this->object->EnemyMan.see_enemy_now()) return true;
    if (this->object->HitMemory.is_hit()) return true;
    if (this->object->EnemyMan.GetTrackingPosition().distance_to(this->object->Position()) < MIN_ENEMY_DISTANCE) return true;
    if (this->m_time_started + STATE_MAX_TIME < time()) return true;

    return false;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateControlFireAbstract
