#pragma once
#include "../state.h"

template<typename _Object>
class CStateChimeraThreaten : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

    enum {
        eStateWalk = u32(0),
        eStateFaceEnemy,
        eStateThreaten,
        eStateSteal
    };

    u32 m_last_time_threaten;

public:
                        CStateChimeraThreaten(_Object *obj);
    virtual ~CStateChimeraThreaten() override;

    virtual void reinit() override;

    virtual void initialize() override;

    virtual void reselect_state() override;
    virtual void finalize() override;
    virtual void critical_finalize() override;
    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object) override { inherited::remove_links(object);}
};

#include "chimera_state_threaten_steal.h"
#include "chimera_state_threaten_walk.h"
#include "chimera_state_threaten_roar.h"


#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateChimeraThreatenAbstract CStateChimeraThreaten<_Object>

TEMPLATE_SPECIALIZATION
CStateChimeraThreatenAbstract::CStateChimeraThreaten(_Object *obj) : inherited(obj)
{
    this->add_state(eStateWalk, new CStateChimeraThreatenWalk<_Object> (obj));
    this->add_state(eStateThreaten, new CStateChimeraThreatenRoar<_Object> (obj));
    this->add_state(eStateSteal, new CStateChimeraThreatenSteal<_Object> (obj));
}

TEMPLATE_SPECIALIZATION
CStateChimeraThreatenAbstract::~CStateChimeraThreaten()
{
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::reinit()
{
    inherited::reinit();

    m_last_time_threaten = 0;
}


#define MIN_DIST_TO_ENEMY	3.f
#define MORALE_THRESHOLD	0.8f
#define THREATEN_DELAY		10000

TEMPLATE_SPECIALIZATION
bool CStateChimeraThreatenAbstract::check_start_conditions()
{
    if (this->object->tfGetRelationType(this->object->EnemyMan.get_enemy()) == ALife::eRelationTypeWorstEnemy) return false;
    if (this->object->Position().distance_to(this->object->EnemyMan.get_enemy_position()) < MIN_DIST_TO_ENEMY) return false;
    if (this->object->HitMemory.is_hit()) return false;
    if (this->object->hear_dangerous_sound) return false;
    if (this->m_last_time_threaten + THREATEN_DELAY > Device.dwTimeGlobal) return false;

    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraThreatenAbstract::check_completion()
{
    if (this->object->Position().distance_to(this->object->EnemyMan.get_enemy_position()) < MIN_DIST_TO_ENEMY) return true;
    if (this->object->HitMemory.is_hit()) return true;
    if (this->object->tfGetRelationType(this->object->EnemyMan.get_enemy()) == ALife::eRelationTypeWorstEnemy) return true;

    return false;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::initialize()
{
    inherited::initialize();
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::reselect_state()
{
    if (this->prev_substate == u32(-1)) {
        this->select_state(eStateThreaten);
        return;
    }

    if (this->prev_substate == eStateSteal) {
        this->select_state(eStateThreaten);
        return;
    }

    if (this->prev_substate == eStateThreaten) {
        if (this->get_state(eStateSteal)->check_start_conditions()) {
            this->select_state(eStateSteal);
            return;
        } else if (this->get_state(eStateWalk)->check_start_conditions()) {
            this->select_state(eStateWalk);
            return;
        }
    }

    this->select_state(eStateThreaten);
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::finalize()
{
    inherited::finalize();
    m_last_time_threaten = Device.dwTimeGlobal;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::critical_finalize()
{
    inherited::critical_finalize();
    m_last_time_threaten = Device.dwTimeGlobal;
}


#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraThreatenAbstract
