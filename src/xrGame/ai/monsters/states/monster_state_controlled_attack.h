#pragma once

#include "../state.h"
#include "monster_state_attack.h"

template<typename _Object>
class CStateMonsterControlledAttack : public CStateMonsterAttack<_Object> {
    typedef CStateMonsterAttack<_Object> inherited;

public:
                        CStateMonsterControlledAttack(_Object *obj);
    virtual void initialize() override;
    virtual void execute() override;
    virtual void finalize() override;
    virtual void critical_finalize() override;

private:
    const CEntityAlive *get_enemy();
};

#define TEMPLATE_SPECIALIZATION template <\
    typename _Object\
>

#define CStateMonsterControlledAttackAbstract CStateMonsterControlledAttack<_Object>

TEMPLATE_SPECIALIZATION
CStateMonsterControlledAttackAbstract::CStateMonsterControlledAttack(_Object *obj) : inherited(obj)
{
}

TEMPLATE_SPECIALIZATION
void CStateMonsterControlledAttackAbstract::initialize()
{
    inherited::initialize();
    this->object->EnemyMan.force_enemy(get_enemy());
}

TEMPLATE_SPECIALIZATION
void CStateMonsterControlledAttackAbstract::execute()
{
    this->object->EnemyMan.force_enemy(get_enemy());
    inherited::execute();
}

TEMPLATE_SPECIALIZATION
void CStateMonsterControlledAttackAbstract::finalize()
{
    inherited::finalize();
    this->object->EnemyMan.unforce_enemy();
}

TEMPLATE_SPECIALIZATION
void CStateMonsterControlledAttackAbstract::critical_finalize()
{
    inherited::critical_finalize();
    this->object->EnemyMan.unforce_enemy();
}

TEMPLATE_SPECIALIZATION
const CEntityAlive *CStateMonsterControlledAttackAbstract::get_enemy()
{
    CControlledEntityBase *entity = smart_cast<CControlledEntityBase *>(this->object);
    VERIFY(entity);
    CEntity* cast_entity = const_cast<CEntity*>(entity->get_data().m_object);
    return cast_entity != nullptr ? cast_entity->cast_entity_alive() : nullptr;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterControlledAttackAbstract
