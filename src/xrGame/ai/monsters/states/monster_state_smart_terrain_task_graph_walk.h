#pragma once
#include "../state.h"

template<typename _Object>
class CStateMonsterSmartTerrainTaskGraphWalk : public CStateMove<_Object> {
    typedef CStateMove<_Object> inherited;

    CALifeSmartTerrainTask *m_task;

public:
                        CStateMonsterSmartTerrainTaskGraphWalk(_Object *obj) : inherited(obj) {}
    virtual void initialize() override;
    virtual void execute() override;
    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterSmartTerrainTaskGraphWalkAbstract CStateMonsterSmartTerrainTaskGraphWalk<_Object>

TEMPLATE_SPECIALIZATION
void CStateMonsterSmartTerrainTaskGraphWalkAbstract::initialize()
{
    inherited::initialize();

    CSE_ALifeMonsterAbstract *monster = smart_cast<CSE_ALifeMonsterAbstract*>(ai().alife().objects().object(this->object->ID()));
    VERIFY(monster);
    VERIFY(monster->m_smart_terrain_id != ALife::INVALID_OBJECT_ID);

    // get task
    m_task = monster->brain().smart_terrain().task(monster);
    VERIFY(m_task);
}


TEMPLATE_SPECIALIZATION
bool CStateMonsterSmartTerrainTaskGraphWalkAbstract::check_start_conditions()
{
    CSE_ALifeMonsterAbstract *monster = smart_cast<CSE_ALifeMonsterAbstract*>(ai().alife().objects().object(this->object->ID()));
    VERIFY(monster);

    if (monster->m_smart_terrain_id == ALife::INVALID_OBJECT_ID) return false;

    m_task = monster->brain().smart_terrain().task(monster);
    VERIFY3(m_task, "Smart terrain selected, but task was not set for monster ", *this->object->cName());
    if (this->object->ai_location().game_vertex_id() == m_task->game_vertex_id()) return false;

    return true;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterSmartTerrainTaskGraphWalkAbstract::check_completion()
{
    // if we get to the graph point - work complete
    if (this->object->ai_location().game_vertex_id() == m_task->game_vertex_id()) return true;
    return false;
}


TEMPLATE_SPECIALIZATION
void CStateMonsterSmartTerrainTaskGraphWalkAbstract::execute()
{
    this->object->set_action(ACT_WALK_FWD);
    this->object->set_state_sound(MonsterSound::eMonsterSoundIdle);

    this->object->path().detour_graph_points(m_task->game_vertex_id());
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterSmartTerrainTaskGraphWalkAbstract
