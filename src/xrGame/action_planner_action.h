////////////////////////////////////////////////////////////////////////////
//	Module 		: action_planner_action.h
//	Created 	: 28.01.2004
//  Modified 	: 10.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Action planner action
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "action_base.h"
#include "action_planner.h"
#include "../xrScripts/script_export_space.h"

class CScriptGameObject;

template <typename _object_type>
class CActionPlannerAction :
    public CActionPlanner<_object_type>,
    public CActionBase<_object_type>
{
protected:
    typedef CActionPlanner<_object_type> inherited_planner;
    typedef CActionBase<_object_type> inherited_action;
    using _world_operator = typename inherited_planner::_world_operator;

public:
    typedef typename inherited_action::COperatorCondition COperatorCondition;

#ifdef LOG_ACTION
public:
    virtual void set_use_log(bool value) override;
    virtual void show(const char* offset = "") override;
#endif

public:
    IC CActionPlannerAction(_object_type *object = 0, const char* action_name = "");
    virtual ~CActionPlannerAction() override;
    virtual void setup(_object_type *object, CPropertyStorage *storage) override;
    virtual void initialize() override;
    virtual void execute() override;
    virtual void finalize() override;
    virtual bool completed() const;
    IC void add_condition(_world_operator *action, u32 condition_id, bool condition_value);
    IC void add_effect(_world_operator *action, u32 condition_id, bool condition_value);

    virtual void save(NET_Packet &packet) override {inherited_planner::save(packet); inherited_action::save(packet);}
    virtual void load(IReader &packet) override {inherited_planner::load(packet); inherited_action::load(packet);}
    virtual void Serialize(ISaveObject& Object) override { inherited_planner::Serialize(Object); inherited_action::Serialize(Object); }

    DECLARE_SCRIPT_REGISTER_FUNCTION
};
typedef CActionPlannerAction<CScriptGameObject> CScriptActionPlannerAction;

////////////////////////////////////////////////////////////////////////////
//	Module 		: action_planner_action.h
//	Created 	: 28.01.2004
//  Modified 	: 10.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Action planner action inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION template <typename _object_type>
#define CPlanner				CActionPlannerAction<_object_type>

TEMPLATE_SPECIALIZATION
IC CPlanner::CActionPlannerAction(_object_type *object, const char* action_name) :
    inherited_action(object,action_name)
{
}

TEMPLATE_SPECIALIZATION
CPlanner::~CActionPlannerAction()
{
}

TEMPLATE_SPECIALIZATION
void CPlanner::setup(_object_type *object, CPropertyStorage *storage)
{
    inherited_planner::setup(object);
    inherited_action::setup(object,storage);
    this->set_target_state(this->effects());
}

TEMPLATE_SPECIALIZATION
void CPlanner::initialize()
{
    inherited_action::initialize();
}

TEMPLATE_SPECIALIZATION
void CPlanner::finalize()
{
    inherited_action::finalize();
    inherited_planner::finalize();
}

TEMPLATE_SPECIALIZATION
bool CPlanner::completed() const
{
    return (inherited_action::completed());
}

#ifdef LOG_ACTION
TEMPLATE_SPECIALIZATION
IC void CPlanner::set_use_log(bool value)
{
    inherited_action::set_use_log(value);
    inherited_planner::set_use_log(value);
}
#endif

TEMPLATE_SPECIALIZATION
void CPlanner::execute()
{
    inherited_action::execute();
    this->update();
}

TEMPLATE_SPECIALIZATION
IC void CPlanner::add_condition(_world_operator *action, u32 condition_id, bool condition_value)
{
    inherited_planner::add_condition(action,condition_id,condition_value);
}

TEMPLATE_SPECIALIZATION
IC void CPlanner::add_effect(_world_operator *action, u32 condition_id, bool condition_value)
{
    inherited_planner::add_effect(action,condition_id,condition_value);
}

#ifdef LOG_ACTION
TEMPLATE_SPECIALIZATION
IC void CPlanner::show(const char* offset)
{
    inherited_action::show(offset);
    inherited_planner::show(offset);
}
#endif

#undef TEMPLATE_SPECIALIZATION
#undef CPlanner
