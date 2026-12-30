#pragma once
#include "state_manager.h"
#include "state.h"

// Lain: added
#ifdef DEBUG
#include "debug_text_tree.h"
#endif

template <typename _Object>
class CMonsterStateManager :
    public IStateManagerBase,
    public CState<_Object>
{
    typedef CState<_Object> inherited;

public:
                    CMonsterStateManager(_Object *obj) : inherited(obj) {}
    virtual void reinit() override;
    virtual void update() override;
    virtual void force_script_state(EMonsterState state) override;
    virtual void execute_script_state() override;
    virtual void critical_finalize() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_); }

    virtual EMonsterState get_state_type() override;

    virtual bool check_control_start_conditions(ControlCom::EControlType type) override
    { return inherited::check_control_start_conditions(type); }

    // Lain: added
    #ifdef DEBUG
    virtual void add_debug_info(debug::text_tree& root_s) override;
    #endif

protected:
            bool can_eat();
            bool check_state(u32 state_id);
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CMonsterStateManagerAbstract CMonsterStateManager<_Object>

TEMPLATE_SPECIALIZATION
void CMonsterStateManagerAbstract::reinit()
{
    inherited::reinit();
}

namespace detail
{ // helper function implemented in file alife_simulator.cpp
    bool object_exists_in_alife_registry(ALife::_OBJECT_ID id);
} // namespace detail

TEMPLATE_SPECIALIZATION
void CMonsterStateManagerAbstract::update()
{
    // Lain: added
    if (!::detail::object_exists_in_alife_registry(this->object->ID()))
    {
        return;
    }

    if (!this->object->g_Alive())
    {
        return;
    }

    this->execute();
}

TEMPLATE_SPECIALIZATION
void CMonsterStateManagerAbstract::force_script_state(EMonsterState state)
{
    // установить текущее состояние
    this->select_state(state);
}

TEMPLATE_SPECIALIZATION
void CMonsterStateManagerAbstract::execute_script_state()
{
    // выполнить текущее состояние
    this->get_state_current()->execute();
}

TEMPLATE_SPECIALIZATION
bool CMonsterStateManagerAbstract::can_eat()
{
    if (!this->object->CorpseMan.get_corpse()) return false;

    return check_state(eStateEat);
}

TEMPLATE_SPECIALIZATION
bool CMonsterStateManagerAbstract::check_state(u32 state_id)
{
    if (this->prev_substate == state_id) {
        if (!this->get_state_current()->check_completion()) return true;
    } else {
        if (this->get_state(state_id)->check_start_conditions()) return true;
    }

    return false;
}

TEMPLATE_SPECIALIZATION
void CMonsterStateManagerAbstract::critical_finalize()
{
    inherited::critical_finalize();
}

TEMPLATE_SPECIALIZATION
EMonsterState CMonsterStateManagerAbstract::get_state_type()
{
    return inherited::get_state_type();
}

#ifdef DEBUG

TEMPLATE_SPECIALIZATION
void CMonsterStateManagerAbstract::add_debug_info(debug::text_tree& root_s)
{
    CState<_Object>::add_debug_info(root_s);
}

#endif

#undef CMonsterStateManagerAbstract
#undef TEMPLATE_SPECIALIZATION
