#pragma once

#include "../state.h"

template<typename _Object>
class CStateMonsterSquadRest : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;

    u32 time_next_state_reselect;

public:
                        CStateMonsterSquadRest(_Object *obj);
    virtual ~CStateMonsterSquadRest() override;

    virtual void reselect_state() override;
    virtual void setup_substates() override;
    virtual void remove_links(CObject* object_) override { inherited::remove_links(object_);}
};

#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../ai_object_location.h"
#include "state_custom_action.h"
#include "state_move_to_point.h"
#include "../../../restricted_object.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterSquadRestAbstract CStateMonsterSquadRest<_Object>

#define MIN_TIME_IDLE	5000
#define MAX_TIME_IDLE	10000

#define LEADER_RADIUS			20.f
#define FIND_POINT_ATTEMPTS		5


TEMPLATE_SPECIALIZATION
CStateMonsterSquadRestAbstract::CStateMonsterSquadRest(_Object *obj) : inherited(obj)
{
    this->add_state(eStateSquad_Rest_Idle, new CStateMonsterCustomAction<_Object> (obj));
    this->add_state(eStateSquad_Rest_WalkAroundLeader, new CStateMonsterMoveToPoint<_Object> (obj));
}

TEMPLATE_SPECIALIZATION
CStateMonsterSquadRestAbstract::~CStateMonsterSquadRest()
{
}

TEMPLATE_SPECIALIZATION
void CStateMonsterSquadRestAbstract::reselect_state()
{
    CMonsterSquad* squad = monster_squad().get_squad(this->object);
    this->select_state(!squad || !squad->GetLeader() || Random.randI(2) ? eStateSquad_Rest_Idle : eStateSquad_Rest_WalkAroundLeader);
}


TEMPLATE_SPECIALIZATION
void CStateMonsterSquadRestAbstract::setup_substates()
{
    state_ptr state = this->get_state_current();

    if (this->current_substate == eStateSquad_Rest_Idle) {
        SStateDataAction data;
        data.action = ACT_REST;
        data.sound_type = MonsterSound::eMonsterSoundIdle;
        data.sound_delay = this->object->db().m_dwIdleSndDelay;
        data.time_out = Random.randI(MIN_TIME_IDLE,MAX_TIME_IDLE);

        state->fill_data_with(&data, sizeof(SStateDataAction));

        return;
    }

    if (this->current_substate == eStateSquad_Rest_WalkAroundLeader) {
        SStateDataMoveToPoint data;
        CMonsterSquad* squad = monster_squad().get_squad(this->object);
        CEntity* leader = squad ? squad->GetLeader() : nullptr;
        if (!leader)
            leader = this->object;

        if (this->object->control().path_builder().get_node_in_radius(leader->ai_location().level_vertex_id(), 8.f, LEADER_RADIUS, FIND_POINT_ATTEMPTS, data.vertex)) {
            data.point = ai().level_graph().vertex_position(data.vertex);
        } else {

            Fvector dest_pos = random_position(leader->Position(), LEADER_RADIUS);
            if (!this->object->control().path_builder().restrictions().accessible(dest_pos)) {
                data.vertex = this->object->control().path_builder().restrictions().accessible_nearest(dest_pos, data.point);
            } else {
                data.point = dest_pos;
                data.vertex = u32(-1);
            }
        }

        data.action.action = ACT_WALK_FWD;
        data.accelerated = true;
        data.braking = false;
        data.accel_type = eAT_Calm;
        data.completion_dist= 2.f;
        data.action.sound_type = MonsterSound::eMonsterSoundIdle;
        data.action.sound_delay = this->object->db().m_dwIdleSndDelay;

        state->fill_data_with(&data, sizeof(SStateDataMoveToPoint));

        return;
    }
}
