#pragma once
#include "../state.h"

template<typename Object>
class CStateBurerAntiAim : public CState<Object>
{
private:
    typedef CState<Object> inherited;

public:
                        CStateBurerAntiAim(Object *obj);

    virtual void initialize() override;
    virtual void execute() override;
    virtual void finalize() override;
    virtual void critical_finalize() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}

    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;

private:
    TTime m_last_shield_started;
    TTime m_next_particle_allowed;
    float m_shield_start_anim_length_sec;
    bool m_started;
    bool m_allow_anti_aim;
};

#include "../anti_aim_ability.h"

template <class Object>
CStateBurerAntiAim<Object>::CStateBurerAntiAim(Object *obj) : inherited(obj)
{
    m_allow_anti_aim = false;
}

template <class Object>
void CStateBurerAntiAim<Object>::initialize()
{
    inherited::initialize();
    m_allow_anti_aim = true;
    this->object->control().activate(ControlCom::eAntiAim);
    m_allow_anti_aim = false;

    VERIFY(this->object->get_anti_aim()->is_active());
}

template <class Object>
void CStateBurerAntiAim<Object>::execute()
{
    this->object->face_enemy();
    this->object->set_action(ACT_STAND_IDLE);
}

template <class Object>
void CStateBurerAntiAim<Object>::finalize()
{
    inherited::finalize();
}

template <class Object>
void CStateBurerAntiAim<Object>::critical_finalize()
{
    inherited::critical_finalize();
}

template <class Object>
bool CStateBurerAntiAim<Object>::check_start_conditions()
{
    return this->object->get_anti_aim() ? this->object->get_anti_aim()->check_start_condition() : false;
}

template <class Object>
bool CStateBurerAntiAim<Object>::check_completion()
{
    if (!this->object->get_anti_aim()->is_active())
    {
        return true;
    }

    return false;
}

