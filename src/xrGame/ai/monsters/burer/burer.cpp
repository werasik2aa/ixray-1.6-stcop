#include "StdAfx.h"
#include "burer.h"
#include "../../../../xrPhysics/PhysicsShell.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../Actor.h"
#include "burer_state_manager.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../sound_player.h"
#include "../../../Level.h"
#include "../../../ai_monster_space.h"
#include "../../../level_debug.h"
#include "../monster_velocity_space.h"
#include "../../../GamePersistent.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "burer_fast_gravi.h"
#include "ParticlesObject.h"
#include "../anti_aim_ability.h"
#include "../anti_aim_ability.h"

#include "../../../Inventory.h"
#include "../../../ActorCondition.h"
#include "../../../../xrEngine/xr_level_controller.h"
#include "../../../Weapon.h"
#include "Vehicles/Car/Car.h"

#include "../../../../xrCore/math/_vector3d_ext.h"
#include "../control_direction_base.h"

bool CBurer::can_scan = true;

CBurer::CBurer()
{
    StateMan = new CStateManagerBurer(this);

    fast_gravi = new CBurerFastGravi();

    control().add(fast_gravi, ControlCom::eComCustom1);
    m_shield_expire_time = 0;
}

CBurer::~CBurer()
{
    xr_delete(StateMan);
    xr_delete(fast_gravi);
}


void CBurer::reinit()
{
    inherited::reinit();

    DeactivateShield();

    time_last_scan = 0;
}

void CBurer::net_Destroy()
{
    StopGraviPrepare();
    if (OnClient() && m_gravi_prepare_target != ALife::INVALID_OBJECT_ID)
    {
        CObject* object = Level().Objects.net_Find(m_gravi_prepare_target);
        CActor* actor = object ? object->cast_actor() : nullptr;
        if (actor)
            actor->GetOrCreateComponent<TParticlesPlayer>()->StopParticles(particle_gravi_prepare, BI_NONE, true);
    }
    m_gravi_prepare_target = ALife::INVALID_OBJECT_ID;
    inherited::net_Destroy();
}

void CBurer::reload(const char* section)
{
    inherited::reload(section);
    if (!g_Alive())
    {
        return;
    }

    // add specific sounds
    sound().add(pSettings->r_string(section, "sound_gravi_attack"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 2, u32(MonsterSound::eBaseChannel), eMonsterSoundGraviAttack, get_head_bone_name());

    sound().add(pSettings->r_string(section, "sound_tele_attack"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 3, u32(MonsterSound::eBaseChannel), eMonsterSoundTeleAttack, get_head_bone_name());
}

void CBurer::ActivateShield()
{
    if (OnClient())
        return;

    m_shield_active = true;
    m_shield_expire_time = Device.dwTimeGlobal + shield_time;
    SyncShield();
}

void CBurer::DeactivateShield()
{
    const bool was_active = m_shield_active;
    m_shield_active = false;
    m_shield_expire_time = 0;
    if (was_active && OnServer())
        SyncShield();
}

CEntityAlive* CBurer::get_enemy()
{
    const CEntityAlive* entity_alive = EnemyMan.get_enemy();
    return entity_alive ? const_cast<CEntityAlive*>(entity_alive) : nullptr;
}

float CBurer::get_tele_distance()
{
    return tele_max_distance;
}

u32 CBurer::get_tele_keep_time()
{
    return tele_time_to_hold;
}

CBaseMonster* CBurer::get_self()
{
    return this;
}

void CBurer::Load(const char* section)
{
    inherited::Load(section);

    anim().accel_load(section);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRun);

    particle_gravi_wave = pSettings->r_string(section, "Particle_Gravi_Wave");
    particle_gravi_prepare = pSettings->r_string(section, "Particle_Gravi_Prepare");
    particle_tele_object = pSettings->read_if_exists<str_c>(section, "Particle_Tele_Object", "static\\fire_distort");

    ::Sound->create(sound_gravi_wave, pSettings->r_string(section, "sound_gravi_wave"), st_Effect, SOUND_TYPE_WORLD);
    ::Sound->create(sound_tele_hold, pSettings->r_string(section, "sound_tele_hold"), st_Effect, SOUND_TYPE_WORLD);
    ::Sound->create(sound_tele_throw, pSettings->r_string(section, "sound_tele_throw"), st_Effect, SOUND_TYPE_WORLD);

    gravi.cooldown = pSettings->read_if_exists<u32>(section, "Gravi_Cooldown", 0.f);
    gravi.min_dist = pSettings->read_if_exists<float>(section, "Gravi_MinDist", 6.f);
    gravi.max_dist = pSettings->read_if_exists<float>(section, "Gravi_MaxDist", 0);
    gravi.speed = pSettings->r_float(section, "Gravi_Speed");
    gravi.step = pSettings->r_float(section, "Gravi_Step");
    gravi.time_to_hold = pSettings->r_u32(section, "Gravi_Time_To_Hold");
    gravi.radius = pSettings->r_float(section, "Gravi_Radius");
    gravi.impulse_to_objects = pSettings->r_float(section, "Gravi_Impulse_To_Objects");
    gravi.impulse_to_enemy = pSettings->r_float(section, "Gravi_Impulse_To_Enemy");
    gravi.hit_power = pSettings->r_float(section, "Gravi_Hit_Power");

    weight_to_stamina_hit = pSettings->read_if_exists<float>(section, "weight_to_stamina_hit", 0.02f);
    weapon_drop_stamina_k = pSettings->read_if_exists<float>(section, "weapon_drop_stamina_k", 3.f);

    runaway_distance = pSettings->read_if_exists<float>(section, "runaway_distance", 6.f);
    normal_distance = pSettings->read_if_exists<float>(section, "normal_distance", 12.f);
    max_runaway_time = pSettings->read_if_exists<u32>(section, "max_runaway_time", 5000);

    weapon_drop_velocity = pSettings->read_if_exists<float>(section, "weapon_drop_velocity", 8);

    shield_cooldown = pSettings->read_if_exists<u32>(section, "shield_cooldown", 4000);
    shield_time = pSettings->read_if_exists<u32>(section, "shield_time", 3000);
    shield_keep_particle = pSettings->read_if_exists<str_c>(section, "shield_keep_particle", 0);
    shield_keep_particle_period = pSettings->read_if_exists<u32>(section, "shield_keep_particle_period", 1000);

    shield_penetration_border = pSettings->read_if_exists<float>(section, "shield_penetration_border", shield_penetration_border);
    shield_penetration_damage_coeff = pSettings->read_if_exists<float>(section, "shield_penetration_damage_coeff", shield_penetration_damage_coeff);


    tele_find_radius = pSettings->r_float(section, "Tele_Find_Radius");
    tele_object_min_mass = pSettings->r_float(section, "Tele_Object_Min_Mass");
    tele_object_max_mass = pSettings->r_float(section, "Tele_Object_Max_Mass");
    tele_max_handled_objects = pSettings->r_u32(section, "Tele_Max_Handled_Objects");
    tele_max_time = pSettings->read_if_exists<u32>(section, "Tele_Max_Time", 10000);
    tele_time_to_hold = pSettings->read_if_exists<u32>(section, "Tele_Time_To_Hold", 10'000);
    tele_min_distance = pSettings->read_if_exists<float>(section, "tele_min_distance", 8);
    tele_max_distance = pSettings->read_if_exists<float>(section, "tele_max_distance", 30);
    tele_raise_speed = pSettings->read_if_exists<float>(section, "tele_raise_speed", 5.f);
    tele_fly_velocity = pSettings->read_if_exists<float>(section, "tele_fly_velocity", 30.f);
    tele_object_height = pSettings->read_if_exists<float>(section, "tele_object_height", 2.f);

    particle_fire_shield = pSettings->r_string(section, "Particle_Shield");

    shooting_from_weapon_enable = pSettings->read_if_exists<bool>(section, "Tele_Shooting_From_Weapon_Enable", true);
    activate_n_throw_grenade = pSettings->read_if_exists<bool>(section, "Tele_Activate_N_Throw_Grenade", true);
    max_pickuped_weapons = pSettings->read_if_exists<u32>(section, "Tele_Max_Pickuped_Weapons", 2);

    novice_difficulty_angular_speed = pSettings->read_if_exists<float>(section, "Novice_Difficulty_Angular_Speed", 180.f);
    stalker_difficulty_angular_speed = pSettings->read_if_exists<float>(section, "Novice_Difficulty_Angular_Speed", 200.f);
    veteran_difficulty_angular_speed = pSettings->read_if_exists<float>(section, "Novice_Difficulty_Angular_Speed", 240.f);
    master_difficulty_angular_speed = pSettings->read_if_exists<float>(section, "Novice_Difficulty_Angular_Speed", 280.f);

    clamp(novice_difficulty_angular_speed, EPS_S, 360.f);
    clamp(stalker_difficulty_angular_speed, EPS_L, 360.f);
    clamp(veteran_difficulty_angular_speed, EPS_L, 360.f);
    clamp(master_difficulty_angular_speed, EPS_L, 360.f);

    novice_difficulty_error_angle = pSettings->read_if_exists<float>(section, "Novice_Difficulty_Error_Angle", 30.f);
    stalker_difficulty_error_angle = pSettings->read_if_exists<float>(section, "Stalker_Difficulty_Error_Angle", 20.f);
    veteran_difficulty_error_angle = pSettings->read_if_exists<float>(section, "Veteran_Difficulty_Error_Angle", 15.f);
    master_difficulty_error_angle = pSettings->read_if_exists<float>(section, "Master_Difficulty_Error_Angle", 8.f);

    clamp(novice_difficulty_error_angle, EPS_L, 180.f);
    clamp(stalker_difficulty_error_angle, EPS_L, 180.f);
    clamp(veteran_difficulty_error_angle, EPS_L, 180.f);
    clamp(master_difficulty_error_angle, EPS_L, 180.f);

    novice_difficulty_object_hit_factor = pSettings->read_if_exists<float>(section, "Novice_Difficulty_Throwed_Object_Hit_Factor", 0.1f);
    stalker_difficulty_object_hit_factor = pSettings->read_if_exists<float>(section, "Stalker_Difficulty_Throwed_Object_Hit_Factor", 0.2f);
    veteran_difficulty_object_hit_factor = pSettings->read_if_exists<float>(section, "Veteran_Difficulty_Throwed_Object_Hit_Factor", 0.3f);
    master_difficulty_object_hit_factor = pSettings->read_if_exists<float>(section, "Master_Difficulty_Throwed_Object_Hit_Factor", 0.4f);

    clamp(novice_difficulty_object_hit_factor, 0.f, 1.f);
    clamp(stalker_difficulty_object_hit_factor, 0.f, 1.f);
    clamp(veteran_difficulty_object_hit_factor, 0.f, 1.f);
    clamp(master_difficulty_object_hit_factor, 0.f, 1.f);

    SVelocityParam& velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam& velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam& velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
    SVelocityParam& velocity_run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);

    SVelocityParam& velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
    SVelocityParam& velocity_run_dmg = move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
    SVelocityParam& velocity_steal = move().get_velocity(MonsterMovement::eVelocityParameterSteal);

    // Stand idle + damaged + turn + look around
    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND);
    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_idle_dmg_0"))
    {
        anim().AddAnim(eAnimStandDamaged, "stand_idle_dmg_", -1, &velocity_none, PS_STAND);
        anim().AddReplacedAnim(&m_bDamaged, eAnimStandIdle, eAnimStandDamaged);
    }
    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_ls_", -1, &velocity_turn, PS_STAND);
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_rs_", -1, &velocity_turn, PS_STAND);

    // Stand walk + damaged
    anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    anim().LinkAction(ACT_WALK_BKWD, eAnimWalkFwd);
    anim().LinkAction(ACT_DRAG, eAnimWalkFwd);

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_walk_fwd_dmg_0"))
    {
        anim().AddAnim(eAnimWalkDamaged, "stand_walk_fwd_dmg_", -1, &velocity_walk_dmg, PS_STAND);
        anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
    }

    // Stand run + damaged + rurn
    anim().AddAnim(eAnimRun, "stand_run_fwd_", -1, &velocity_run, PS_STAND);
    anim().LinkAction(ACT_RUN, eAnimRun);

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_run_dmg_0"))
    {
        anim().AddAnim(eAnimRunDamaged, "stand_run_dmg_", -1, &velocity_run_dmg, PS_STAND);
        anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);
    }

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_run_fwd_turn_left_0"))
    {
        anim().AddAnim(eAnimRunTurnLeft, "stand_run_fwd_turn_left_", -1, &velocity_run, PS_STAND);
        anim().AddReplacedAnim(&m_bRunTurnLeft, eAnimRun, eAnimRunTurnLeft);
    }
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_run_fwd_turn_right_0"))
    {
        anim().AddAnim(eAnimRunTurnRight, "stand_run_fwd_turn_right_", -1, &velocity_run, PS_STAND);
        anim().AddReplacedAnim(&m_bRunTurnRight, eAnimRun, eAnimRunTurnRight);
    }

    // Stand steal
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_steal_0"))
    {
        anim().AddAnim(eAnimSteal, "stand_steal_", -1, &velocity_steal, PS_STAND);
        anim().LinkAction(ACT_STEAL, eAnimSteal);
    }
    // Attack
    anim().AddAnim(eAnimAttack, "stand_attack_", -1, &velocity_turn, PS_STAND);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);

    // Die
    anim().AddAnim(eAnimDie, "stand_die_", -1, &velocity_none, PS_STAND);

    // Shield
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_shield_0"))
    {
        anim().AddAnim(eAnimShieldStart, "stand_shield_", -1, &velocity_turn, PS_STAND);
    }
    else
    {
        anim().AddAnim(eAnimShieldStart, "stand_gravi_", 0, &velocity_turn, PS_STAND);
    }

    // Shield
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_shield_idle_0"))
    {
        anim().AddAnim(eAnimShieldContinue, "stand_shield_idle_", -1, &velocity_turn, PS_STAND);
    }
    else
    {
        anim().AddAnim(eAnimShieldContinue, "stand_gravi_", 0, &velocity_turn, PS_STAND);
    }

    // Telekinesis
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("telekinesis_0"))
    {
        anim().AddAnim(eAnimTelekinesis, "telekinesis_", -1, &velocity_turn, PS_STAND);
    }
    else
    {
        anim().AddAnim(eAnimTelekinesis, "stand_tele_", 0, &velocity_turn, PS_STAND);
    }

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_power_attack_0"))
    {
        anim().AddAnim(eAnimTeleFire, "stand_power_attack_", -1, &velocity_turn, PS_STAND);
    }
    else
    {
        anim().AddAnim(eAnimTeleFire, "stand_tele_", 0, &velocity_turn, PS_STAND);
    }

    // Gravi attack
    use_three_gravi_anims = false;
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_power_attack_0"))
    {
        anim().AddAnim(eAnimGraviFire, "stand_power_attack_", -1, &velocity_turn, PS_STAND);
    }
    else
    {
        anim().AddAnim(eAnimGraviFire, "stand_gravi_", -1, &velocity_turn, PS_STAND);
        use_three_gravi_anims = true;
    }
    // Sit
    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("sit_stand_up_0"))
    {
        anim().AddAnim(eAnimSitStandUp, "sit_stand_up_", -1, &velocity_none, PS_SIT);
        anim().AddTransition(PS_SIT, PS_STAND, eAnimSitStandUp, false);
    }

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("stand_sit_down_0"))
    {
        anim().AddAnim(eAnimStandSitDown, "stand_sit_down_", -1, &velocity_none, PS_STAND);
        anim().AddTransition(PS_STAND, PS_SIT, eAnimStandSitDown, false);
    }

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("sit_idle_0"))
    {
        anim().AddAnim(eAnimSitIdle, "sit_idle_", -1, &velocity_none, PS_SIT);
        anim().LinkAction(ACT_SIT_IDLE, eAnimSitIdle);
        anim().LinkAction(ACT_LIE_IDLE, eAnimSitIdle);
        anim().LinkAction(ACT_SLEEP, eAnimSitIdle);
        anim().LinkAction(ACT_REST, eAnimSitIdle);
    }
    else
    {
        anim().LinkAction(ACT_SLEEP, eAnimStandIdle);
        anim().LinkAction(ACT_REST, eAnimStandIdle);
    }

    if (Visual()->dcast_PKinematicsAnimated()->ID_Cycle_Safe("sit_eat_0"))
    {
        anim().AddAnim(eAnimEat, "sit_eat_", -1, &velocity_none, PS_SIT);
        anim().LinkAction(ACT_EAT, eAnimEat);
    }

#ifdef DEBUG
    anim().accel_chain_test();
#endif

    m_force_gravi_attack = false;

    PostLoad(section);
}
void CBurer::PostLoad(const char* section)
{
    inherited::PostLoad(section);
    if (m_anti_aim)
    {
        m_anti_aim->set_callback(anti_aim_ability::hit_callback(this, &CBurer::StaminaHit));
    }
}

void CBurer::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);
}

void CBurer::CheckSpecParams(u32 spec_params)
{
}

void CBurer::StaminaHit()
{
    if (OnClient())
        return;

    CEntityAlive* enemy = get_enemy();
    CActor* pActor = enemy ? enemy->cast_actor() : nullptr;
    if (!pActor || (pActor == Actor() && GodMode()))
        return;

    CInventoryItem* active_item = pActor->inventory().ActiveItem();
    CWeapon* const active_weapon = active_item != nullptr ? active_item->cast_weapon() : nullptr;

    if (active_weapon == nullptr)
    {
        return;
    }

    float const weight = active_weapon->Weight();
    float const stamina_hit = weight * weight_to_stamina_hit;

    bool const do_weapon_drop = pActor->conditions().GetPower() < stamina_hit * weapon_drop_stamina_k && !pActor->inventory().SlotIsPersistent(active_weapon->BaseSlot());

    pActor->conditions().PowerHit(stamina_hit, false);

    if (!do_weapon_drop)
    {
        return;
    }

    Fvector dir = pActor->Direction();
    if (dir.y < 0.0f)
    {
        dir.y = -dir.y;
    }

    active_weapon->SetActivationSpeedOverride(normalize(dir) * weapon_drop_velocity);

    if (!pActor->inventory().Action((u16)kDROP, CMD_STOP))
    {
        pActor->g_PerformDrop();
    }

    if (CCustomDevice* pDevice = pActor->GetDevice())
    {
        pDevice->SetActivationSpeedOverride(normalize(dir) * weapon_drop_velocity);
        pDevice->SetDropManual(true);
    }

    const shared_str& kick_animator = pActor->m_sBurerKickAnimator;

    if (kick_animator.size() > 0)
    {
        pActor->inventory().SetActiveSlot(NO_ACTIVE_SLOT);
        pActor->HudAnimator()->ItemAnimator()->StartAnimator(kick_animator);
    }
}

void CBurer::UpdateGraviObject()
{
    if (!gravi_object.active)
    {
        return;
    }

    if (!gravi_object.enemy || (gravi_object.enemy && gravi_object.enemy->getDestroy()))
    {
        gravi_object.deactivate();
        return;
    }

    if (gravi_object.from_pos.distance_to(gravi_object.cur_pos) >
        gravi_object.from_pos.distance_to(gravi_object.target_pos))
    {
        gravi_object.deactivate();
        return;
    }

    float dt = float(Device.dwTimeGlobal - gravi_object.time_last_update);
    float dist = dt * float(gravi.speed) / 1000.f;

    if (dist < gravi.step)
    {
        return;
    }

    Fvector new_pos;
    Fvector dir;
    dir.sub(gravi_object.target_pos, gravi_object.cur_pos);
    dir.normalize();

    // The trace below is aimed at the enemy centre and overwrites dir. Keep the
    // actual wave travel direction: the impulse must follow the wave, not the
    // line used to find the target.
    const Fvector wave_dir = dir;

    new_pos.mad(gravi_object.cur_pos, dir, dist);

    // Trace to enemy
    Fvector enemy_center;
    gravi_object.enemy->Center(enemy_center);
    dir.sub(enemy_center, new_pos);
    dir.normalize();

    float trace_dist = float(gravi.step);

    // The wave must not use the generic mass-scaled impulse against a car:
    // Gravi_Impulse_To_Objects is a full velocity change (60 m/s by default),
    // so applying it to the car shell launches the whole vehicle. Cars are
    // skipped in the impulse loop below and handled here with a controlled
    // hit and push when the wave reaches the enemy car.
    CObject* EnemyCar = IsEnemyInCar() ? GetEnemyCarObject() : nullptr;

    // The wave target is the actor position inside the car. The car shape may
    // start or end the trace inside the wave, so check the proximity directly
    // as well. The enemy car takes a single hit and push and the wave ends.
    if (EnemyCar != nullptr && new_pos.distance_to(EnemyCar->Position()) <= EnemyCar->Radius() + gravi.radius)
    {
        if (CCar* Car = EnemyCar->cast_car())
        {
            HitGraviCar(Car, Car->GetNearestPoint(new_pos), wave_dir);
        }

        gravi_object.deactivate();
        return;
    }

    collide::rq_result l_rq;
    if (Level().ObjectSpace.RayPick(new_pos, dir, trace_dist, collide::rqtBoth, l_rq, nullptr))
    {
        if (EnemyCar != nullptr && !l_rq.IsStatic() && l_rq.GetDynamic() == EnemyCar && l_rq.range < trace_dist)
        {
            if (CCar* Car = EnemyCar->cast_car())
            {
                Fvector impact_point;
                impact_point.mad(new_pos, dir, l_rq.range);
                HitGraviCar(Car, impact_point, wave_dir);
            }

            gravi_object.deactivate();
            return;
        }

        CEntityAlive* casted_enemy = const_cast<CEntityAlive*>(gravi_object.enemy);
        const CObject* enemy = casted_enemy->dcast_CObject();
        if ((!l_rq.IsStatic() && l_rq.GetDynamic() == enemy) && (l_rq.range < trace_dist))
        {
            // check for visibility
            bool b_enemy_visible = false;
            xr_vector<CObject*> visible_objects;
            feel_vision_get(visible_objects);

            // find object
            for (auto& visible_object : visible_objects)
            {
                if (visible_object == enemy)
                {
                    b_enemy_visible = true;
                    break;
                }
            }

            if (b_enemy_visible)
            {
                Fvector impulse_dir;

                impulse_dir.set(0.0f, 0.0f, 1.0f);
                impulse_dir.normalize();

                HitEntity(gravi_object.enemy, gravi.hit_power, gravi.impulse_to_enemy, impulse_dir, ALife::eHitTypeStrike, false);
                gravi_object.deactivate();
                return;
            }
        }
    }

    gravi_object.cur_pos = new_pos;
    gravi_object.time_last_update = Device.dwTimeGlobal;

    // ---------------------------------------------------------------------
    // draw particle
    CParticlesObject* ps = Particles::Details::Create(particle_gravi_wave, true).get();

    // вычислить позицию и направленность партикла
    Fmatrix pos;
    pos.identity();
    pos.k.set(dir);
    Fvector::generate_orthonormal_basis_normalized(pos.k, pos.j, pos.i);
    // установить позицию
    pos.translate_over(gravi_object.cur_pos);

    ps->UpdateParent(pos, zero_vel);
    ps->Play(false);

    // hit objects
    g_SpatialSpace->q_sphere(nearest_objects, 0, ESPATIAL_TYPE::COLLIDEABLE, gravi_object.cur_pos, gravi.radius);
    // xr_vector<CObject*> &m_nearest = Level().ObjectSpace.q_nearest;

    for (ISpatialShared& SS : nearest_objects)
    {
        ISpatial* S = SS.get();
        if (!S)
        {
            continue;
        }
        CObject* O = S->dcast_CObject();
        if (!O || O->getDestroy())
        {
            continue;
        }

        CPhysicsShellHolder* obj = O->cast_physics_shell_holder();
        if (!obj || !obj->m_pPhysicsShell)
        {
            continue;
        }

        // Gravi_Impulse_To_Objects is applied as a velocity, not as a force
        // scaled to the object mass. A car would be thrown across the map by
        // the wave; give every car a single weak push per wave instead.
        if (CCar* Car = obj->cast_car())
        {
            PushGraviCar(Car, Car->GetNearestPoint(gravi_object.cur_pos), wave_dir);
            continue;
        }

        Fvector dir_;
        dir_.sub(obj->Position(), gravi_object.cur_pos);
        dir_.normalize();
        obj->m_pPhysicsShell->applyImpulse(dir_, gravi.impulse_to_objects * obj->m_pPhysicsShell->getMass());
    }

    // играть звук
    Fvector snd_pos = gravi_object.cur_pos;
    snd_pos.y += 0.5f;
    if (sound_gravi_wave.is_playing())
    {
        sound_gravi_wave.set_position(snd_pos);
    }
    else
    {
        ::Sound->play_at_pos(sound_gravi_wave, 0, snd_pos);
    }
}

void CBurer::HitGraviCar(CCar* Car, const Fvector& ContactPoint, const Fvector& HitDir)
{
    if (Car == nullptr)
    {
        return;
    }

    Fvector dir = HitDir;
    if (!safe_normalize(dir))
    {
        return;
    }

    // HitFrom sends a hit event with BI_NONE, so its impulse argument does not
    // move the car body. Apply a separate weak push at the wave impact point to
    // keep the hit visual and physical without throwing the vehicle across the
    // map.
    Car->HitFrom(this, gravi.hit_power * Car->BurerGraviDamageFactor(), 0.f, dir, ALife::eHitTypeStrike);
    PushGraviCar(Car, ContactPoint, dir);
}

void CBurer::PushGraviCar(CCar* Car, const Fvector& ContactPoint, const Fvector& HitDir)
{
    if (Car == nullptr)
    {
        return;
    }

    Fvector push_dir = HitDir;
    if (!safe_normalize(push_dir))
    {
        return;
    }

    CPhysicsShell* CarShell = Car->PPhysicsShell();
    if (CarShell == nullptr)
    {
        return;
    }

    const float CarMass = CarShell->getMass();
    if (CarMass <= 0.f)
    {
        return;
    }

    const ALife::_OBJECT_ID CarId = Car->ID();
    for (ALife::_OBJECT_ID PushedId : gravi_object.pushed_cars)
    {
        if (PushedId == CarId)
        {
            return;
        }
    }

    gravi_object.pushed_cars.push_back(CarId);

    // The base wave speed is 3x the old 4 m/s; the per-car factor from
    // misc/vehicles.ltx tunes it further. A heavier car reacts less, but the
    // mass is only half-weighted so the wave still shoves trucks noticeably
    // instead of stopping them dead.
    constexpr float BaseCarSpeed = 12.f;
    constexpr float ReferenceCarMass = 1400.f;
    const float WaveSpeed = BaseCarSpeed * Car->BurerGraviImpulseFactor();
    const float HalfMass = 0.5f * CarMass + 0.5f * ReferenceCarMass;
    const float Speed = WaveSpeed * ReferenceCarMass / HalfMass;

    // ODE expects the impact point in body space and the direction in world
    // space. Using the real contact point turns the wave into a realistic
    // yaw/roll instead of a purely translational shove through the centre.
    Fvector local_point;
    Fmatrix inv;
    inv.invert(Car->XFORM());
    inv.transform_tiny(local_point, ContactPoint);

    CarShell->applyImpulseTrace(local_point, push_dir, Speed * CarMass);
}

void CBurer::UpdateGraviObjectCL()
{
    if (!gravi_object.active)
    {
        return;
    }

    if (!gravi_object.enemy || (gravi_object.enemy && gravi_object.enemy->getDestroy()))
    {
        gravi_object.deactivate();
        return;
    }

    if (gravi_object.from_pos.distance_to(gravi_object.cur_pos) >
        gravi_object.from_pos.distance_to(gravi_object.target_pos))
    {
        gravi_object.deactivate();
        return;
    }

    float dt = float(Device.dwTimeGlobal - gravi_object.time_last_update);
    float dist = dt * float(gravi.speed) / 1000.f;

    if (dist < gravi.step)
    {
        return;
    }

    Fvector new_pos;
    Fvector dir;
    dir.sub(gravi_object.target_pos, gravi_object.cur_pos);
    dir.normalize();

    new_pos.mad(gravi_object.cur_pos, dir, dist);

    // Trace to enemy
    Fvector enemy_center;
    gravi_object.enemy->Center(enemy_center);
    dir.sub(enemy_center, new_pos);
    dir.normalize();

    float trace_dist = float(gravi.step);

    gravi_object.cur_pos = new_pos;
    gravi_object.time_last_update = Device.dwTimeGlobal;

    // ---------------------------------------------------------------------
    // draw particle
    CParticlesObject* ps = Particles::Details::Create(particle_gravi_wave, true).get();

    // вычислить позицию и направленность партикла
    Fmatrix pos;
    pos.identity();
    pos.k.set(dir);
    Fvector::generate_orthonormal_basis_normalized(pos.k, pos.j, pos.i);
    // установить позицию
    pos.translate_over(gravi_object.cur_pos);

    ps->UpdateParent(pos, zero_vel);
    ps->Play(false);


    // играть звук
    Fvector snd_pos = gravi_object.cur_pos;
    snd_pos.y += 0.5f;
    if (sound_gravi_wave.is_playing())
    {
        sound_gravi_wave.set_position(snd_pos);
    }
    else
    {
        ::Sound->play_at_pos(sound_gravi_wave, 0, snd_pos);
    }
}


void CBurer::UpdateCL()
{
    inherited::UpdateCL();
    CTelekinesis::schedule_update();

    if (OnServer() && m_shield_active && m_shield_expire_time && Device.dwTimeGlobal >= m_shield_expire_time)
    {
        DeactivateShield();
    }

    if (OnServer())
    {
        UpdateGraviObject();
    }
    else
    {
        UpdateGraviObjectCL();
    }
    // if (m_fast_gravi->check_start_conditions())
    //	control().activate(ControlCom::eComCustom1);
}

void CBurer::StartGraviPrepare()
{
    if (OnClient() || !Level().Server)
        return;

    CEntityAlive* enemy = get_enemy();
    CActor* actor = enemy ? enemy->cast_actor() : nullptr;
    if (!actor)
        return;

    if (m_gravi_prepare_target == actor->ID())
        return;

    StopGraviPrepare();
    m_gravi_prepare_target = actor->ID();

    NET_Packet P;
    u_EventGen(P, GE_BURER_GRAVI_PARTICLES, ID());
    P.w_bool(true);
    P.w_object_id(m_gravi_prepare_target);
    Level().Server->SendBroadcast(BroadcastCID, P, net_flags(true, true));
}

void CBurer::StopGraviPrepare()
{
    if (OnClient() || m_gravi_prepare_target == ALife::INVALID_OBJECT_ID)
        return;

    const ALife::_OBJECT_ID target = m_gravi_prepare_target;
    m_gravi_prepare_target = ALife::INVALID_OBJECT_ID;
    if (!Level().Server)
        return;

    NET_Packet P;
    u_EventGen(P, GE_BURER_GRAVI_PARTICLES, ID());
    P.w_bool(false);
    P.w_object_id(target);
    Level().Server->SendBroadcast(BroadcastCID, P, net_flags(true, true));
}

void CBurer::Hit(SHit* pHDS)
{
    if (OnServer() && Level().Server && m_shield_active &&
        pHDS->hit_type == ALife::eHitTypeFireWound && Device.dwFrame != last_hit_frame)
    {
        NET_Packet P;
        u_EventGen(P, GE_BURER_SHIELD_HIT, ID());
        P.w_u16(pHDS->bone());
        P.w_vec3(pHDS->dir);
        P.w_vec3(pHDS->p_in_bone_space);
        Level().Server->SendBroadcast(BroadcastCID, P, net_flags(true, true));
    }
    bool IsGaussHit = EngineExternal()[EEngineExternalGame::EnableBurerShieldPenetrationWithGauss] && pHDS->hit_type == ALife::eHitTypeFireWound && pHDS->armor_piercing > shield_penetration_border;
    if (!m_shield_active || IsGaussHit)
    {
        if (IsGaussHit)
        {
            pHDS->power *= shield_penetration_damage_coeff;
        }
        inherited::Hit(pHDS);
    }

    last_hit_frame = Device.dwFrame;
}

void CBurer::Die(CObject* who)
{
    StopGraviPrepare();
    inherited::Die(who);

    if (com_man().ta_is_active())
    {
        com_man().ta_deactivate();
    }

    CTelekinesis::Deactivate();
}

void CBurer::net_Relcase(CObject* O)
{
    inherited::net_Relcase(O);

    if (gravi_object.enemy == O)
    {
        gravi_object.deactivate();
        gravi_object.enemy = nullptr;
    }
    if (O && m_gravi_prepare_target == O->ID())
        m_gravi_prepare_target = ALife::INVALID_OBJECT_ID;

    TTelekinesis::remove_links(O);
}

void CBurer::OnEvent(NET_Packet& P, u16 type)
{
    inherited::OnEvent(P, type);

    if (g_dedicated_server)
        return;

    switch (type)
    {
    case GE_BURER_GRAVI_PARTICLES:
    {
        if (P.r_elapsed() != sizeof(u8) + sizeof(ALife::_OBJECT_ID))
            break;

        const bool start = P.r_bool();
        const ALife::_OBJECT_ID target = P.r_object_id();
        CObject* object = Level().Objects.net_Find(target);
        CActor* actor = object ? object->cast_actor() : nullptr;
        if (!actor)
            break;

        TParticlesPlayer* particles = actor->GetOrCreateComponent<TParticlesPlayer>();
        if (start)
            particles->StartParticles(particle_gravi_prepare, Fvector().set(0.f, 0.1f, 0.f), actor->ID());
        else
            particles->StopParticles(particle_gravi_prepare, BI_NONE, true);

        if (OnClient())
            m_gravi_prepare_target = start ? target : ALife::INVALID_OBJECT_ID;
        break;
    }
    case GE_BURER_GRAVI_WAVE:
    {
        if (OnServer() || P.r_elapsed() != sizeof(ALife::_OBJECT_ID) + 2 * sizeof(Fvector))
            break;

        const ALife::_OBJECT_ID target = P.r_object_id();
        Fvector from_pos, target_pos;
        P.r_vec3(from_pos);
        P.r_vec3(target_pos);
        CObject* object = Level().Objects.net_Find(target);
        CEntityAlive* enemy = object ? object->cast_entity_alive() : nullptr;
        if (enemy && _valid(from_pos) && _valid(target_pos))
            gravi_object.activate(enemy, from_pos, target_pos);
        break;
    }
    case GE_BURER_SHIELD:
    {
        if (P.r_elapsed() != sizeof(u8))
            break;

        const bool active = P.r_bool();
        if (OnClient())
            m_shield_active = active;
        if (!shield_keep_particle)
            break;

        TParticlesPlayer* particles = GetOrCreateComponent<TParticlesPlayer>();
        if (active)
            particles->StartParticles(shield_keep_particle, Fvector().set(0, 1, 0), ID(), -1, true);
        else
            particles->StopParticles(shield_keep_particle, BI_NONE, true);
        break;
    }
    case GE_BURER_SHIELD_HIT:
    {
        if (P.r_elapsed() != sizeof(u16) + 2 * sizeof(Fvector))
            break;

        const u16 bone = P.r_u16();
        Fvector dir, p_in_bone_space;
        P.r_vec3(dir);
        P.r_vec3(p_in_bone_space);

        IKinematics* skeleton = Visual() ? Visual()->dcast_PKinematics() : nullptr;
        if (!skeleton || bone >= skeleton->LL_BoneCount() || !_valid(dir) || !_valid(p_in_bone_space))
            break;

        Fmatrix pos;
        TParticlesPlayer* particles = GetOrCreateComponent<TParticlesPlayer>();
        particles->MakeXFORM(this, bone, dir, p_in_bone_space, pos);
        xr_shared_ptr<CParticlesObject> ps = Particles::Details::Create(particle_fire_shield, true);
        ps->UpdateParent(pos, Fvector().set(0.f, 0.f, 0.f));
        GamePersistent().ps_needtoplay.push_back(ps);
        break;
    }
    }

}

#ifdef DEBUG
CBaseMonster::SDebugInfo CBurer::show_debug_info()
{
    CBaseMonster::SDebugInfo info = inherited::show_debug_info();
    if (!info.active)
    {
        return CBaseMonster::SDebugInfo();
    }

    string128 text;
    DBG().text(this).add_item(text, info.x, info.y += info.delta_y, info.color);
    DBG().text(this).add_item("---------------------------------------", info.x, info.y += info.delta_y, info.delimiter_color);

    return CBaseMonster::SDebugInfo();
}
#endif

void CBurer::StartGravi()
{
    if (OnClient() || !Level().Server || !EnemyMan.get_enemy())
        return;

    Fvector from_pos = Position();
    Fvector target_pos = EnemyMan.GetTrackingPosition();
    from_pos.y += 0.5f;
    target_pos.y += 0.5f;
    gravi_object.activate(EnemyMan.get_enemy(), from_pos, target_pos);

    NET_Packet P;
    u_EventGen(P, GE_BURER_GRAVI_WAVE, ID());
    P.w_object_id(EnemyMan.get_enemy()->ID());
    P.w_vec3(from_pos);
    P.w_vec3(target_pos);
    Level().Server->SendBroadcast(BroadcastCID, P, net_flags(true, true));
}

void CBurer::SyncShield()
{
    if (OnClient() || !Level().Server)
        return;

    NET_Packet P;
    u_EventGen(P, GE_BURER_SHIELD, ID());
    P.w_bool(m_shield_active);
    Level().Server->SendBroadcast(BroadcastCID, P, net_flags(true, true));
}

void CBurer::SyncEffects(ClientID client)
{
    NET_Packet P;
    if (m_gravi_prepare_target != ALife::INVALID_OBJECT_ID)
    {
        u_EventGen(P, GE_BURER_GRAVI_PARTICLES, ID());
        P.w_bool(true);
        P.w_object_id(m_gravi_prepare_target);
        Level().Server->SendTo(client, P, net_flags(true, true));
    }

    if (gravi_object.active && gravi_object.enemy && !gravi_object.enemy->getDestroy())
    {
        u_EventGen(P, GE_BURER_GRAVI_WAVE, ID());
        P.w_object_id(gravi_object.enemy->ID());
        P.w_vec3(gravi_object.cur_pos);
        P.w_vec3(gravi_object.target_pos);
        Level().Server->SendTo(client, P, net_flags(true, true));
    }

    if (m_shield_active)
    {
        u_EventGen(P, GE_BURER_SHIELD, ID());
        P.w_bool(true);
        Level().Server->SendTo(client, P, net_flags(true, true));
    }
}

void CBurer::face_enemy()
{
    if (!EnemyMan.get_enemy())
    {
        return;
    }
    Fvector const enemy_pos = EnemyMan.GetTrackingPosition();
    Fvector const self_pos = Position();
    Fvector const self2enemy = enemy_pos - self_pos;
    bool const good_aiming = angle_between_vectors(self2enemy, Direction()) < deg2rad(20.f);

    if (!good_aiming)
    {
        dir().face_target(enemy_pos);
    }

    set_action(ACT_STAND_IDLE);
}

bool actor_is_reloading_weapon(const CEntityAlive* enemy)
{
    CActor* pActor = enemy ? const_cast<CEntityAlive*>(enemy)->cast_actor() : nullptr;

    if (pActor == nullptr)
    {
        return false;
    }

    CInventoryItem* active_item = pActor->inventory().ActiveItem();

    CWeapon* const active_weapon = active_item != nullptr ? active_item->cast_weapon() : nullptr;
    if (active_weapon && active_weapon->GetState() == CWeapon::eReload)
    {
        return true;
    }

    return false;
}
