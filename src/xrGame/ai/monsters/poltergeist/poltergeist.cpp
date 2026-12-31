#include "StdAfx.h"
#include "poltergeist.h"

#include <algorithm>
#include "poltergeist_state_manager.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../PHMovementControl.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../ai_debug.h"
#include "poltergeist_movement.h"
#include "../../../detail_path_manager.h"
#include "../monster_velocity_space.h"
#include "../../../Level.h"
#include "../../../level_debug.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../control_path_builder_base.h"
#include "../../../../xrPhysics/PhysicsShell.h"
#include "../../../Actor.h"
#include "../../../actor_memory.h"
#include "../../../visual_memory_manager.h"
#include "ActorEffector.h"
#include "Weapon.h"
#include "../../../ActorCondition.h"
#include "../../../xrServer.h"
#include "../../../../xrServerEntities/xrMessages.h"

void SetActorVisibility(ALife::_OBJECT_ID who, float value);

CPoltergeist::CPoltergeist()
{
    StateMan = new CStateManagerPoltergeist(this);
    invisible_vel.set(0.1f, 0.1f);
    m_poltergeist = nullptr;
    m_actor_ignore = false;
}

CPoltergeist::~CPoltergeist()
{
    remove_pp_effector();

    xr_delete(StateMan);
    xr_delete(m_poltergeist);
}

void CPoltergeist::Load(const char* section)
{
    inherited::Load(section);

    anim().accel_load(section);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRun);

    invisible_vel.set(pSettings->r_float(section, "Velocity_Invisible_Linear"), pSettings->r_float(section, "Velocity_Invisible_Angular"));
    movement().detail().add_velocity(MonsterMovement::eVelocityParameterInvisible, CDetailPathManager::STravelParams(invisible_vel.linear, invisible_vel.angular));

    anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
    anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);

    SVelocityParam& velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam& velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam& velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
    SVelocityParam& velocity_run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
    SVelocityParam& velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
    SVelocityParam& velocity_run_dmg = move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
    // SVelocityParam &velocity_steal		= move().get_velocity(MonsterMovement::eVelocityParameterSteal);
    // SVelocityParam &velocity_drag		= move().get_velocity(MonsterMovement::eVelocityParameterDrag);


    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_ls_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_rs_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRun, "stand_run_fwd_", -1, &velocity_run, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimAttack, "stand_attack_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimDie, "stand_idle_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimMiscAction_00, "fall_down_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimMiscAction_01, "fly_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimCheckCorpse, "stand_check_corpse_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimEat, "stand_eat_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimLookAround, "stand_look_around_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkDamaged, "stand_walk_dmg_", -1, &velocity_walk_dmg, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRunDamaged, "stand_walk_dmg_", -1, &velocity_run_dmg, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_SIT_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_LIE_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    anim().LinkAction(ACT_WALK_BKWD, eAnimWalkFwd);
    anim().LinkAction(ACT_RUN, eAnimRun);
    anim().LinkAction(ACT_EAT, eAnimEat);
    anim().LinkAction(ACT_SLEEP, eAnimStandIdle);
    anim().LinkAction(ACT_REST, eAnimStandIdle);
    anim().LinkAction(ACT_DRAG, eAnimStandIdle);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);
    anim().LinkAction(ACT_STEAL, eAnimWalkFwd);
    anim().LinkAction(ACT_LOOK_AROUND, eAnimLookAround);

#ifdef DEBUG
    anim().accel_chain_test();
#endif

    // pSettings->read_if_exists<u32>(section,"PsyAura_Fake_Delay", 8000);
    // pSettings->read_if_exists<float>(section,"PsyAura_Fake_MaxAddDist", 90.f);

    m_height_change_velocity = pSettings->read_if_exists<float>(section, "Height_Change_Velocity", 0.5f);
    m_height_change_min_time = pSettings->read_if_exists<u32>(section, "Height_Change_Min_Time", 3000);
    m_height_change_max_time = pSettings->read_if_exists<u32>(section, "Height_Change_Max_Time", 10000);
    m_height_min = pSettings->read_if_exists<float>(section, "Height_Min", 0.4f);
    m_height_max = pSettings->read_if_exists<float>(section, "Height_Max", 2.f);

    m_fly_around_level = pSettings->read_if_exists<float>(section, "detection_fly_around_level", 5.f);
    m_fly_around_distance = pSettings->read_if_exists<float>(section, "detection_fly_around_distance", 15.f);

    m_fly_around_change_direction_time = pSettings->read_if_exists<float>(section, "detection_fly_around_change_direction_time", 7);

    const char* polter_type = pSettings->r_string(section, "type");

    if (xr_strcmp(polter_type, "flamer") == 0)
    {
        m_poltergeist = new CFlamePoltergeist(this);
        m_poltergeist->load(section);
    }
    else
    {
        m_poltergeist = new CTelekineticPoltergeist(this);
        m_poltergeist->load(section);
    }

    m_detection_pp_effector_name = pSettings->read_if_exists<str_c>(section, "detection_pp_effector_name", "");
    m_detection_near_range_factor = pSettings->read_if_exists<float>(section, "detection_near_range_factor", 2.f);
    m_detection_far_range_factor = pSettings->read_if_exists<float>(section, "detection_far_range_factor", 1.f);
    m_detection_speed_factor = pSettings->read_if_exists<float>(section, "detection_speed_factor", 1.f);
    m_detection_loose_speed = pSettings->read_if_exists<float>(section, "detection_loose_speed", 5.f);
    m_detection_far_range = pSettings->read_if_exists<float>(section, "detection_far_range", 20.f);
    m_detection_success_level = pSettings->read_if_exists<float>(section, "detection_success_level", 4.f);
    m_detection_max_level = pSettings->read_if_exists<float>(section, "detection_max_level", 100.f);

    m_detection = {};
    m_local_detection = {};

    m_enable_corpse_on_death = pSettings->read_if_exists<bool>(section, "enable_corpse_on_death", false);

    PostLoad(section);
}

float CPoltergeist::get_post_process_factor(float level) const
{
    return m_detection_success_level > 0.f ? clampr(level / m_detection_success_level, 0.f, 1.f) : 0.f;
}

CEntityAlive* CPoltergeist::detection_target()
{
    CEntityAlive* enemy = get_enemy();
    if (enemy && enemy->g_Alive())
        return enemy;

    if (!Level().Server)
        return nullptr;

    CActor* nearest = nullptr;
    float distance = get_detection_far_range();
    auto select = [&](IClient* client)
    {
        xrClientData* CL = static_cast<xrClientData*>(client);
        if (!CL->flags.bConnected || !CL->net_Ready || !CL->net_Accepted || !CL->owner)
            return;

        CObject* object = Level().Objects.net_Find(CL->owner->ID);
        CActor* actor = object ? object->cast_actor() : nullptr;
        if (!actor || !actor->g_Alive() || actor->getDestroy())
            return;

        const float actor_distance = Position().distance_to(actor->Position());
        if (actor_distance < distance)
        {
            distance = actor_distance;
            nearest = actor;
        }
    };
    Level().Server->ForEachClientDo(select);
    return nearest;
}

void CPoltergeist::remove_pp_effector()
{
    if (g_pGameLevel && !g_dedicated_server && m_detection_pp_effector_name && m_detection_pp_effector_name[0])
        Level().AuraEffects().UnregisterEffect(EAuraPostEffectType::Psi, ID(), m_detection_pp_effector_name);
}

void CPoltergeist::update_detection(SDetectionState& state, const CEntityAlive* target)
{
    if (!g_Alive() || !target || !target->g_Alive())
    {
        state = {};
        return;
    }

    const Fvector target_pos = target->Position();
    const u32 now = Device.dwTimeGlobal;
    if (state.target != target->ID() || !state.last_time)
    {
        state.target = target->ID();
        state.last_pos = target_pos;
        state.last_time = now;
        state.level = 0.f;
        return;
    }

    const float elapsed = float(now - state.last_time) / 1000.f;
    state.last_time = now;
    const float range = get_detection_far_range();
    const float distance = target_pos.distance_to(Position());

    if (!get_actor_ignore() && elapsed > 0.f && elapsed < 2.f && range > 0.f && distance < range)
    {
        const float relative = distance / range;
        const float range_factor = relative * get_detection_far_range_factor() +
            (1.f - relative) * get_detection_near_range_factor();
        const float speed = powf(1.f + state.last_pos.distance_to(target_pos) / elapsed, get_detection_speed_factor()) - 1.f;
        state.level += elapsed * 0.03f * target->conditions().GetHitImmunity(ALife::eHitTypeTelepatic) * range_factor * speed;
    }

    state.level = clampr(state.level - elapsed * get_detection_loose_speed(), 0.f, m_detection_max_level);
    if (elapsed > 0.f)
        state.last_pos = target_pos;
}

void CPoltergeist::update_local_detection()
{
    CActor* actor = g_dedicated_server ? nullptr : Actor();
    if (!actor || actor != Level().CurrentControlEntity())
        actor = nullptr;

    update_detection(m_local_detection, actor);
    if (g_dedicated_server)
        return;

    const float factor = get_post_process_factor(m_local_detection.level);
    SetActorVisibility(ID(), factor);
    if (factor > 0.f && m_local_detection.level > 0.01f && m_detection_pp_effector_name && m_detection_pp_effector_name[0])
        Level().AuraEffects().RegisterEffect(EAuraPostEffectType::Psi, factor,
            ID(), get_detection_far_range(), m_detection_pp_effector_name);
    else
        remove_pp_effector();
}

bool CPoltergeist::detected_enemy()
{
    return get_current_detection_level() > m_fly_around_level;
}

void CPoltergeist::reload(const char* section)
{
    inherited::reload(section);
    Energy::reload(section, "Invisible_");
}

void CPoltergeist::reinit()
{
    inherited::reinit();
    Energy::reinit();

    m_current_position = Position();
    m_detection = {};
    m_local_detection = {};

    target_height = 0.3f;
    time_height_updated = 0;

    set_auto_activate();
    set_auto_deactivate();
    enable();
    m_actor_ignore = false;

    // start hidden
    state_invisible = true;
    setVisible(false);
    m_current_position = Position();
    character_physics_support()->movement()->DestroyCharacter();

    m_height = 0.3f;
    time_height_updated = 0;
    m_actor_ignore = false;

    DisableHide();
}

float CPoltergeist::get_tele_distance()
{
    return m_poltergeist->cast_to_polter_tele()->distance;
}

u32 CPoltergeist::get_tele_keep_time()
{
    return m_poltergeist->cast_to_polter_tele()->time_object_keep;
}

CBaseMonster* CPoltergeist::get_self()
{
    return this;
}

void CPoltergeist::Hide()
{
    if (state_invisible)
    {
        return;
    }

    state_invisible = true;
    setVisible(false);

    m_current_position = Position();
    character_physics_support()->movement()->DestroyCharacter();

    ability()->on_hide();
}

void CPoltergeist::Show()
{
    if (!state_invisible)
    {
        return;
    }

    state_invisible = false;

    setVisible(true);

    com_man().seq_run(anim().get_motion_id(eAnimMiscAction_00));

    Position() = m_current_position;
    character_physics_support()->movement()->SetPosition(Position());
    character_physics_support()->movement()->CreateCharacter();

    ability()->on_show();
}

void CPoltergeist::renderable_Render()
{
    Visual()->getVisData().hom_frame = Device.dwFrame;
    inherited::renderable_Render();
}

void CPoltergeist::UpdateCL()
{
    inherited::UpdateCL();

    if (OnServer())
    {
        CTelekinesis::schedule_update();
        update_detection(m_detection, detection_target());
        def_lerp(m_height, target_height, m_height_change_velocity, client_update_fdelta());
    }

    update_local_detection();
    ability()->update_frame();
}

bool CPoltergeist::AlwaysTheCrow()
{
    if (state_invisible)
    {
        return true;
    }

    return inherited::AlwaysTheCrow();
}

void CPoltergeist::ForceFinalAnimation()
{
    if (state_invisible)
    {
        anim().SetCurAnim(eAnimMiscAction_01);
    }
}

void CPoltergeist::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);

    if (OnServer())
    {
        Energy::schedule_update();
        UpdateHeight();
    }

    ability()->update_schedule();
}

bool CPoltergeist::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
    {
        return false;
    }

    VERIFY(character_physics_support());
    VERIFY(character_physics_support()->movement());
    character_physics_support()->movement()->DestroyCharacter();

    // спаунится нивидимым
    setVisible(false);
    ability()->on_hide();
    tele_objects.reserve(64);

    return true;
}

void CPoltergeist::net_Destroy()
{
    remove_pp_effector();
    inherited::net_Destroy();
    Energy::disable();

    ability()->on_destroy();
}

void CPoltergeist::Die(CObject* who)
{
    if (m_poltergeist && m_enable_corpse_on_death)
    {
        if (state_invisible)
        {
            setVisible(true);

            if (PPhysicsShell())
            {
                Fmatrix M;
                M.set(XFORM());
                M.translate_over(m_current_position);
                PPhysicsShell()->SetTransform(M, mh_clear);
            }
            else
            {
                Position() = m_current_position;
            }
        }
    }

    inherited::Die(who);
    Energy::disable();

    ability()->on_die();
}

void CPoltergeist::Hit(SHit* pHDS)
{
    ability()->on_hit(pHDS);

    if (pHDS->who)
    {
        CActor* hitter = pHDS->who->cast_actor();
        if (hitter && OnServer())
        {
            update_detection(m_detection, hitter);
            m_detection.level = m_detection_max_level;
        }
        if (hitter && !g_dedicated_server && hitter == Level().CurrentControlEntity())
        {
            update_detection(m_local_detection, hitter);
            m_local_detection.level = m_detection_max_level;
        }
    }

    inherited::Hit(pHDS);
}

void CPoltergeist::UpdateHeight()
{
    if (!state_invisible)
    {
        return;
    }

    u32 cur_time = Device.dwTimeGlobal;

    if (time_height_updated < cur_time)
    {
        time_height_updated = cur_time + Random.randI(m_height_change_min_time, m_height_change_max_time);
        target_height = Random.randF(m_height_min, m_height_max);
    }
}

void CPoltergeist::on_activate()
{
    if (m_disable_hide)
    {
        return;
    }

    Hide();

    m_height = 0.3f;
    time_height_updated = 0;
}

void CPoltergeist::on_deactivate()
{
    if (m_disable_hide)
    {
        return;
    }

    Show();
}

CMovementManager* CPoltergeist::create_movement_manager()
{
    m_movement_manager = new CPoltergeisMovementManager(this);

    control().add(m_movement_manager, ControlCom::eControlPath);
    control().install_path_manager(m_movement_manager);
    control().set_base_controller(m_path_base, ControlCom::eControlPath);

    return m_movement_manager;
}

void CPoltergeist::net_Relcase(CObject* O)
{
    inherited::net_Relcase(O);
    remove_links(O);
    ability()->remove_links(O);
    if (O && m_detection.target == O->ID())
        m_detection = {};
    if (O && m_local_detection.target == O->ID())
        m_local_detection = {};
}

void CPoltergeist::OnEvent(NET_Packet& P, u16 type)
{
    inherited::OnEvent(P, type);
    if (OnClient() && type == GE_POLTERGEIST_FLAME)
        ability()->on_event(P, type);
}

void CPoltergeist::ProcessCustomSyncFlag_CL(u8 flags)
{
    if (!OnClient() || flags > 1 || !g_Alive())
        return;

    const bool hidden = flags != 0;
    if (state_invisible != hidden)
    {
        state_invisible = hidden;
        if (hidden)
            ability()->on_hide();
        else
            ability()->on_show();
    }
    setVisible(!hidden);
}

float CPoltergeist::get_detection_near_range_factor()
{
    return override_if_debug("detection_near_range_factor", m_detection_near_range_factor);
}

float CPoltergeist::get_detection_far_range_factor()
{
    return override_if_debug("detection_far_range_factor", m_detection_far_range_factor);
}

float CPoltergeist::get_detection_speed_factor()
{
    return override_if_debug("detection_speed_factor", m_detection_speed_factor);
}

float CPoltergeist::get_detection_loose_speed()
{
    return override_if_debug("detection_loose_speed", m_detection_loose_speed);
}

float CPoltergeist::get_detection_far_range()
{
    return override_if_debug("detection_far_range", m_detection_far_range);
}

float CPoltergeist::get_detection_success_level()
{
    return override_if_debug("detection_success_level", m_detection_success_level);
}

#ifdef DEBUG
CBaseMonster::SDebugInfo CPoltergeist::show_debug_info()
{
    CBaseMonster::SDebugInfo info = inherited::show_debug_info();
    if (!info.active)
    {
        return CBaseMonster::SDebugInfo();
    }

    string128 text;
    xr_sprintf(text, "Invisibility Value = [%f]", Energy::get_value());
    DBG().text(this).add_item(text, info.x, info.y += info.delta_y, info.color);
    DBG().text(this).add_item("---------------------------------------", info.x, info.y += info.delta_y, info.delimiter_color);

    return CBaseMonster::SDebugInfo();
}
#endif
