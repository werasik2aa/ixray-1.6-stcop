#pragma once
#include "../state.h"

template<typename _Object>
class CStateMonsterEating : public CState<_Object> {
protected:
    typedef CState<_Object> inherited;

    CEntityAlive *corpse = nullptr;
    u32 time_last_eat;

public:
                        CStateMonsterEating(_Object *obj);
    virtual ~CStateMonsterEating() override;

    virtual void initialize() override;
    virtual void execute() override;
    virtual void remove_links(CObject* object) override;

    virtual bool check_start_conditions() override;
    virtual bool check_completion() override;
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterEatingAbstract CStateMonsterEating<_Object>

#define TIME_TO_EAT 20000

TEMPLATE_SPECIALIZATION
CStateMonsterEatingAbstract::CStateMonsterEating(_Object *obj) : inherited(obj)
{
}

TEMPLATE_SPECIALIZATION
CStateMonsterEatingAbstract::~CStateMonsterEating()
{
}

TEMPLATE_SPECIALIZATION
void CStateMonsterEatingAbstract::initialize()
{
    inherited::initialize();
    time_last_eat = 0;
}

TEMPLATE_SPECIALIZATION
void CStateMonsterEatingAbstract::execute()
{
    if (!corpse || this->object->CorpseMan.get_corpse() != corpse) return;

    this->object->set_action(ACT_EAT);
    this->object->set_state_sound(MonsterSound::eMonsterSoundEat);

    // ?????? ?????
    if (time_last_eat + u32(1000/this->object->db().m_fEatFreq) < Device.dwTimeGlobal) {
        this->object->ChangeSatiety(this->object->db().m_fEatSlice);
        corpse->m_fFood -= this->object->db().m_fEatSliceWeight;
        time_last_eat = Device.dwTimeGlobal;
    }
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterEatingAbstract::check_start_conditions()
{
    corpse = const_cast<CEntityAlive*>(this->object->CorpseMan.get_corpse());
    if (!corpse) return false;

    Fvector nearest_bone_pos;
    if ((corpse->m_pPhysicsShell == NULL) || (!corpse->m_pPhysicsShell->isActive())) {
        nearest_bone_pos = corpse->Position();
    } else nearest_bone_pos = this->object->character_physics_support()->movement()->PHCaptureGetNearestElemPos(corpse);

    float dist = nearest_bone_pos.distance_to(this->object->Position());
    float dist_to_corpse = this->object->db().m_fDistToCorpse;

    if (dist + 0.5f < dist_to_corpse) return true;
    return false;
}


TEMPLATE_SPECIALIZATION
bool CStateMonsterEatingAbstract::check_completion()
{
    if (this->time_state_started + TIME_TO_EAT < time()) return true;
    if (!corpse || this->object->CorpseMan.get_corpse() != corpse) return true;

    Fvector nearest_bone_pos;
    if ((corpse->m_pPhysicsShell == NULL) || (!corpse->m_pPhysicsShell->isActive())) {
        nearest_bone_pos = corpse->Position();
    } else nearest_bone_pos = this->object->character_physics_support()->movement()->PHCaptureGetNearestElemPos(corpse);

    float dist = nearest_bone_pos.distance_to(this->object->Position());
    float dist_to_corpse = this->object->db().m_fDistToCorpse;
    if (dist > dist_to_corpse+0.5f) return true;

    return false;
}

TEMPLATE_SPECIALIZATION
void CStateMonsterEatingAbstract::remove_links(CObject* object_)
{
    if (corpse == object_)
        corpse = 0;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterEatingAbstract
