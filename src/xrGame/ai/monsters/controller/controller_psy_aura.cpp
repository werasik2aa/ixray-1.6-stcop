#include "StdAfx.h"
#include "controller_psy_aura.h"
#include "controller.h"
#include "../../../Actor.h"
#include "../../../Level.h"
#include "../../../xrServer.h"
#include "../../../CameraEffector.h"
#include "../../../ActorEffector.h"

CPPEffectorControllerAura::CPPEffectorControllerAura(const SPPInfo &ppi, u32 time_to_fade, const ref_sound &snd_left, const ref_sound &snd_right)
: inherited(ppi)
{
    m_time_to_fade = time_to_fade;
    m_effector_state = eStateFadeIn;
    m_time_state_started = Device.dwTimeGlobal;

    m_snd_left.clone(snd_left,st_Effect,sg_SourceType);
    m_snd_right.clone(snd_right,st_Effect,sg_SourceType);

    m_snd_left.play(Actor(), sm_2D);
    m_snd_left.set_panning(1.0, 0.0);
    m_snd_right.play(Actor(), sm_2D);
    m_snd_right.set_panning(0.0, 1.0);
}

void CPPEffectorControllerAura::switch_off()
{
    m_effector_state = eStateFadeOut;
    m_time_state_started = Device.dwTimeGlobal;
}


bool CPPEffectorControllerAura::update()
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
            if (m_snd_left.is_playing()) m_snd_left.stop();
            if (m_snd_right.is_playing()) m_snd_right.stop();

            return false;
        }
    }

    // start new or play again?
    if (!m_snd_left.is_playing() && !m_snd_right.is_playing() && !g_pGamePersistent->m_pMainMenu->IsActive())
    {
        m_snd_left.play(Actor(), sm_2D);
        m_snd_left.set_panning(1.0, 0.0);
        m_snd_right.play(Actor(), sm_2D);
        m_snd_right.set_panning(0.0, 1.0);
    }

    if (m_snd_left.is_playing()) m_snd_left.set_volume(m_factor);
    if (m_snd_right.is_playing()) m_snd_right.set_volume(m_factor);

    return true;
}

//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////

#define	FAKE_AURA_DURATION	3000
#define	FAKE_AURA_DELAY		8000
#define FAKE_MAX_ADD_DIST	90.f
#define FAKE_MIN_ADD_DIST	20.f

void CControllerAura::activate(CActor* actor)
{
    if (m_active)
        return;

    m_active = true;
    Level().AuraEffects().RegisterEffect(
        EAuraPostEffectType::Psi, 1.f, m_object->ID(), aura_radius, m_pp_section);

    aura_sound.left.play(actor, sm_2D);
    aura_sound.left.set_panning(1.0, 0.0);
    aura_sound.right.play(actor, sm_2D);
    aura_sound.right.set_panning(0.0, 1.0);
}

void CControllerAura::deactivate()
{
    if (!m_active)
        return;

    m_active = false;
    Level().AuraEffects().UnregisterEffect(
        EAuraPostEffectType::Psi, m_object->ID(), m_pp_section);

    if (aura_sound.left.is_playing()) aura_sound.left.stop();
    if (aura_sound.right.is_playing()) aura_sound.right.stop();
}

void CControllerAura::update_schedule()
{
    if (!m_object->g_Alive())
    {
        on_death();
        return;
    }

    // Each player has his own damage timer. The local visual aura below
    // never generates gameplay hits, including on a listen server.
    if (OnServer())
    {
        xr_vector<CActor*> actors;
        auto add_actor = [&](CActor* actor)
        {
            if (actor && !actor->getDestroy() && actor->g_Alive() &&
                actor->Position().distance_to_sqr(m_object->Position()) < aura_radius * aura_radius)
                actors.push_back(actor);
        };

        if (xrServer* server = Level().Server)
        {
            auto gather = [&](IClient* client)
            {
                xrClientData* CL = static_cast<xrClientData*>(client);
                if (!CL->flags.bConnected || !CL->net_Accepted || !CL->net_Ready || !CL->owner ||
                    (g_dedicated_server && CL == server->GetServerClient()))
                    return;
                CObject* object = Level().Objects.net_Find(CL->owner->ID);
                add_actor(object ? object->cast_actor() : nullptr);
            };
            server->ForEachClientDo(gather);
        }
        else if (!g_dedicated_server)
        {
            CObject* object = Level().CurrentControlEntity();
            add_actor(object ? object->cast_actor() : nullptr);
        }

        const u32 now = time();
        const u32 interval = std::max<u32>(1, m_pmt_hit_delay + m_pmt_pp_hit_delay);
        for (CActor* actor : actors)
        {
            auto result = m_server_hit_times.try_emplace(actor->ID(), now + interval);
            if (!result.second && s32(now - result.first->second) >= 0)
            {
                result.first->second = now + interval;
                m_object->Hit_Psy(actor, aura_damage);
            }
        }
        std::erase_if(m_server_hit_times, [&](const auto& entry)
        {
            return std::none_of(actors.begin(), actors.end(), [&](const CActor* actor)
            {
                return actor->ID() == entry.first;
            });
        });
    }

    CObject* entity = Level().CurrentControlEntity();
    CActor* actor = entity ? entity->cast_actor() : nullptr;
    if (g_dedicated_server || !actor || !actor->g_Alive())
    {
        deactivate();
        m_hit_state = eNone;
        m_time_fake_aura = 0;
        return;
    }

    float dist_to_actor = actor->Position().distance_to(m_object->Position());

    if ((dist_to_actor > aura_radius + FAKE_MIN_ADD_DIST) && (dist_to_actor < aura_radius + FAKE_MAX_ADD_DIST))
    {

        // first time?
        if (m_time_fake_aura == 0) {
            m_time_fake_aura = time() + 5000 + Random.randI(FAKE_AURA_DELAY);
            deactivate();
        } else {
            if (m_active) {
                // check to stop
                if (m_time_fake_aura < time()) {
                    deactivate();
                    m_time_fake_aura = time() + 5000 + Random.randI(FAKE_AURA_DELAY);
                }
            } else {
                // check to start
                if (m_time_fake_aura < time()) {
                    activate(actor);
                    m_time_fake_aura = time() + 5000 + Random.randI(FAKE_AURA_DURATION);
                }
            }
        }
    } else {
        m_time_fake_aura = 0;

        bool need_be_active = (dist_to_actor < aura_radius);

        if (m_active) {
            if (!need_be_active) {
                deactivate();
                m_hit_state = eNone;
            }
        } else {
            if (need_be_active) {
                activate(actor);
                m_hit_state = eEffectoring;
                m_time_started = time();
            }
        }

    }

    if (dist_to_actor >= aura_radius)
        m_hit_state = eNone;
    else if (m_hit_state == eNone)
    {
        m_hit_state = eEffectoring;
        m_time_started = time();
    }

    if (m_active) {
        CEffectorCam* ce = actor->Cameras().GetCamEffector((ECamEffectorType)effControllerAura2);
        if (!ce) AddEffector(actor, effControllerAura2, "effector_controller_aura2", 0.15f);
    }else{
        CEffectorCam* ce = actor->Cameras().GetCamEffector((ECamEffectorType)effControllerAura2);
        if (ce)
            RemoveEffector(actor, effControllerAura2);
    }
}

void CControllerAura::update_frame()
{
    CObject* entity = Level().CurrentControlEntity();
    CActor* actor = entity ? entity->cast_actor() : nullptr;
    if (g_dedicated_server || !actor || !actor->g_Alive() || !m_object->g_Alive())
        return;

    switch (m_hit_state){
        case eNone:
            break;
        case eEffectoring:
            if (m_time_started + m_pmt_hit_delay < time()) {
                // launch effector
                AddEffector(actor, effControllerAura, "effector_controller_aura");
                m_hit_state = eHit;
                m_time_started = time();
            }
            break;
        case eHit:
            if (m_time_started + m_pmt_pp_hit_delay < time()) {
                m_time_started = time();
                m_hit_state = eEffectoring;
            }
            break;
    }
}

void CControllerAura::on_death()
{
    m_server_hit_times.clear();
    deactivate();
    m_hit_state = eNone;
}

void CControllerAura::load(const char* section)
{
    m_pp_section = pSettings->r_string(section,"aura_effector");
    inherited::load(*m_pp_section);

    aura_sound.left.create(pSettings->r_string(section,"PsyAura_SoundLeftPath"),st_Effect,sg_SourceType);
    aura_sound.right.create(pSettings->r_string(section,"PsyAura_SoundRightPath"),st_Effect,sg_SourceType);

    aura_radius = pSettings->read_if_exists<float>(section,"PsyAura_Radius", 40.f);
    aura_damage = pSettings->read_if_exists<float>(section,"PsyAura_Damage", 0.02f);

    m_time_fake_aura = 0;

    m_time_fake_aura_duration = pSettings->read_if_exists<u32>(section,"PsyAura_Fake_Duration", 3000);
    m_time_fake_aura_delay = pSettings->read_if_exists<u32>(section,"PsyAura_Fake_Delay", 8000);
    m_fake_max_add_dist = pSettings->read_if_exists<float>(section,"PsyAura_Fake_MaxAddDist", 90.f);
    m_fake_min_add_dist = pSettings->read_if_exists<float>(section,"PsyAura_Fake_MinAddDist", 20.f);

    m_time_started = 0;
    m_hit_state = eNone;

    m_pmt_hit_delay = pSettings->read_if_exists<u32>(section,"PsyAura_HitDelay", 1000);
    m_pmt_pp_hit_delay = pSettings->read_if_exists<u32>(section,"PsyAura_PPHitDelay", 300);
}


