#include "StdAfx.h"
#include "psy_dog_aura.h"
#include "psy_dog.h"
#include "../../../Actor.h"
#include "../../../ActorEffector.h"
#include "../../../actor_memory.h"
#include "../../../visual_memory_manager.h"
#include "../../../Level.h"

CPPEffectorPsyDogAura::CPPEffectorPsyDogAura(const SPPInfo &ppi, u32 time_to_fade)
: inherited(ppi)
{
    m_time_to_fade = time_to_fade;
    m_effector_state = eStateFadeIn;
    m_time_state_started = Device.dwTimeGlobal;

}

void CPPEffectorPsyDogAura::switch_off()
{
    m_effector_state = eStateFadeOut;
    m_time_state_started = Device.dwTimeGlobal;
}


bool CPPEffectorPsyDogAura::update()
{
    // update factor
    if (m_effector_state == eStatePermanent) {
        m_factor = 1.f;
    } else {
        m_factor = float(Device.dwTimeGlobal - m_time_state_started) / float(m_time_to_fade);
        if (m_effector_state == eStateFadeOut) m_factor = 1 - m_factor;

        if (m_factor > 1) {
            m_effector_state = eStatePermanent;
            m_factor = 1.f;
        } else if (m_factor < 0) {
            return false;
        }
    }
    return true;
}

//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////

void CPsyDogAura::reinit()
{
    m_local_actor_id = ALife::INVALID_OBJECT_ID;
    m_time_actor_saw_phantom = 0;
    m_time_phantom_saw_actor = 0;

}

void CPsyDogAura::load(const char* section)
{
    m_section = section;
    CPPEffectorCustomController<CPPEffectorPsyDogAura>::load(section);
}

void CPsyDogAura::update_schedule()
{
    CActor* actor = Actor();
    if (g_dedicated_server)
        return;

    if (!actor || actor != Level().CurrentControlEntity() || !actor->g_Alive() || !m_object->g_Alive())
    {
        reinit();
        Level().AuraEffects().UnregisterEffect(EAuraPostEffectType::Psi, m_object->ID(), m_section);
        return;
    }

    if (m_local_actor_id != actor->ID())
    {
        reinit();
        m_local_actor_id = actor->ID();
    }
    m_time_phantom_saw_actor = 0;

    // check memory of actor and check memory of phantoms
    CVisualMemoryManager::VISIBLES::const_iterator I = actor->memory().visual().objects().begin();
    CVisualMemoryManager::VISIBLES::const_iterator E = actor->memory().visual().objects().end();
    for (; I != E; ++I) {
        const CGameObject *obj = (*I).m_object;
        const CPsyDogPhantom* phantom = smart_cast<const CPsyDogPhantom*>(obj);
        if (phantom && phantom->m_parent == m_object) {
            if (actor->memory().visual().visible_now(obj))
                m_time_actor_saw_phantom = time();
        }
    }

    // check memory and enemy manager of phantoms whether they see actor
    xr_vector<CPsyDogPhantom*>::iterator it = m_object->m_storage.begin();
    for (; it != m_object->m_storage.end();++it) {
        if ((*it)->EnemyMan.get_enemy() == actor ||
            (OnClient() && (*it)->m_target_id == actor->ID()))
            m_time_phantom_saw_actor = time();
        else if (OnServer()) {
            ENEMIES_MAP::const_iterator I_ = (*it)->EnemyMemory.get_memory().begin();
            ENEMIES_MAP::const_iterator E_ = (*it)->EnemyMemory.get_memory().end();
            for (; I_ != E_; ++I_) {
                if (I_->first == actor) {
                    m_time_phantom_saw_actor = std::max(m_time_phantom_saw_actor, I_->second.time);
                }
            }
        }

        if (m_time_phantom_saw_actor == time())
            break;
    }

    bool const close_to_actor = m_object->Position().distance_to_sqr(actor->Position()) < 900.f;
    bool const need_be_active = ((m_time_actor_saw_phantom && m_time_actor_saw_phantom + 2000 > time()) ||
                                    (m_time_phantom_saw_actor && m_time_phantom_saw_actor + 10000 > time())) && close_to_actor;

    if (need_be_active)
        Level().AuraEffects().RegisterEffect(
            EAuraPostEffectType::Psi, 1.f, m_object->ID(), 30.f, m_section);
    else
        Level().AuraEffects().UnregisterEffect(
            EAuraPostEffectType::Psi, m_object->ID(), m_section);
}

void CPsyDogAura::on_death()
{
    if (!g_dedicated_server && g_pGameLevel)
        Level().AuraEffects().UnregisterEffect(
            EAuraPostEffectType::Psi, m_object->ID(), m_section);
}

