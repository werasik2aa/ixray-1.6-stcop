#pragma once
#include "controller/controller.h"

class CEntity;

enum ETask {
    eTaskFollow = u32(0),
    eTaskAttack,
    eTaskNone = u32(-1)
};

struct SControlledInfo {
    ETask m_task;
    const CEntity *m_object;
    Fvector m_position;
    u32 m_node;
    float m_radius;
};

class CControlledEntityBase {
public:
    virtual bool is_under_control() = 0;

    virtual void set_data(const SControlledInfo &info) = 0;
    virtual SControlledInfo &get_data() = 0;

    virtual void set_task_follow(const CEntity *e) = 0;
    virtual void set_task_attack(const CEntity *e) = 0;

    virtual void set_under_control(CController *controller) = 0;
    virtual void free_from_control() = 0;

    virtual void on_reinit() = 0;
    virtual void on_die() = 0;
    virtual void on_destroy() = 0;
};


template<typename _Object>
class CControlledEntity : public CControlledEntityBase {

    SControlledInfo m_data;

    struct SGroupID {
        int team_id;
        int squad_id;
        int group_id;
    } saved_id;

    _Object *m_object;
    CController *m_controller;

public:
    virtual bool is_under_control() override {return (m_controller != 0);}

    virtual void set_data(const SControlledInfo &info) override {m_data = info;}
    virtual SControlledInfo &get_data() override {return m_data;}

    virtual void set_task_follow(const CEntity *e) override;
    virtual void set_task_attack(const CEntity *e) override;

    virtual void set_under_control(CController *controller) override;
    virtual void free_from_control() override;

    virtual void on_reinit() override;
    virtual void on_die() override;
    virtual void on_destroy() override;

            void init_external(_Object *obj) {m_object = obj;}

            CController *get_controller() {return m_controller;}
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CControlledEntityAbstract CControlledEntity<_Object>

TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::on_reinit()
{
    m_data.m_object = 0;
    m_controller = 0;
}

TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::set_task_follow(const CEntity *e)
{
    m_data.m_object = e;
    m_data.m_task = eTaskFollow;
}
TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::set_task_attack(const CEntity *e)
{
    m_data.m_object = e;
    m_data.m_task = eTaskAttack;
}

TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::set_under_control(CController *controller)
{
    m_controller = controller;

    saved_id.team_id = m_object->g_Team();
    saved_id.squad_id = m_object->g_Squad();
    saved_id.group_id = m_object->g_Group();

    m_object->ChangeTeam(m_controller->g_Team(), m_controller->g_Squad(), m_controller->g_Group());
}

TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::free_from_control()
{
    m_object->ChangeTeam(saved_id.team_id, saved_id.squad_id, saved_id.group_id);
    m_controller = 0;
}

TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::on_die()
{
    if (!is_under_control()) return;

    m_controller->OnFreedFromControl(m_object);
    m_controller = 0;
}
TEMPLATE_SPECIALIZATION
void CControlledEntityAbstract::on_destroy()
{
    if (!is_under_control()) return;

    m_object->ChangeTeam(saved_id.team_id, saved_id.squad_id, saved_id.group_id);

    m_controller->OnFreedFromControl(m_object);
    m_controller = 0;
}



#undef TEMPLATE_SPECIALIZATION
#undef CControlledEntityAbstract

