#include "StdAfx.h"
#include "pseudo_gigant.h"
#include "pseudo_gigant_step_effector.h"
#include "../../../Actor.h"
#include "../../../ActorEffector.h"
#include "Vehicles/Car/Car.h"
#include "../../../Level.h"
#include "pseudogigant_state_manager.h"
#include "../monster_velocity_space.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../ai_monster_effector.h"
#include "../../../../xrEngine/CameraBase.h"
#include "../../../detail_path_manager_space.h"
#include "../../../detail_path_manager.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../control_path_builder_base.h"
#include "../../../ActorCondition.h"
#include "../../../Inventory.h"

CPseudoGigant::CPseudoGigant()
{
    CControlled::init_external(this);

    StateMan = new CStateManagerGigant(this);

    com_man().add_ability(ControlCom::eControlRunAttack);
    com_man().add_ability(ControlCom::eControlThreaten);
    //com_man().add_ability(ControlCom::eControlJump);
    com_man().add_ability(ControlCom::eControlRotationJump);
}

CPseudoGigant::~CPseudoGigant()
{
    xr_delete(StateMan);
}


void CPseudoGigant::Load(const char* section)
{
    inherited::Load(section);

    anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);
    anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
    //anim().AddReplacedAnim(&m_bRunTurnLeft,		eAnimRun,		eAnimRunTurnLeft);
    //anim().AddReplacedAnim(&m_bRunTurnRight,	eAnimRun,		eAnimRunTurnRight);

    anim().accel_load(section);
    //anim().accel_chain_add		(eAnimWalkFwd,		eAnimRun);
    //anim().accel_chain_add		(eAnimWalkFwd,		eAnimRunTurnLeft);
    //anim().accel_chain_add		(eAnimWalkFwd,		eAnimRunTurnRight);
    //anim().accel_chain_add		(eAnimWalkDamaged,	eAnimRunDamaged);

    step_effector.time = pSettings->r_float(section, "step_effector_time");
    step_effector.amplitude = pSettings->r_float(section, "step_effector_amplitude");
    step_effector.period_number = pSettings->r_float(section, "step_effector_period_number");

    SVelocityParam &velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam &velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam &velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
//	SVelocityParam &velocity_run		= move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
    SVelocityParam &velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
//	SVelocityParam &velocity_run_dmg	= move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
    SVelocityParam &velocity_steal = move().get_velocity(MonsterMovement::eVelocityParameterSteal);


    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_ls_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_rs_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimLieIdle, "stand_sleep_", -1, &velocity_none, PS_LIE, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSitIdle, "sit_idle_", -1, &velocity_none, PS_SIT, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSleep, "stand_sleep_", -1, &velocity_none, PS_LIE, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkDamaged, "stand_walk_fwd_dmg_", -1, &velocity_walk_dmg, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRun, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRunDamaged, "stand_walk_fwd_dmg_", -1, &velocity_walk_dmg, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimEat, "stand_eat_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimAttack, "stand_attack_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimLookAround, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSteal, "stand_steal_", -1, &velocity_steal, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimDie, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandLieDown, "stand_lie_down_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimLieToSleep, "lie_to_sleep_", -1, &velocity_none, PS_LIE, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");


    //anim().AddAnim(eAnimStandIdle,		"stand_idle_",			-1, &velocity_none,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimStandTurnLeft,	"stand_turn_ls_",		-1, &velocity_turn,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimStandTurnRight,	"stand_turn_rs_",		-1, &velocity_turn,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimLieIdle,		"stand_sleep_",			-1, &velocity_none,		PS_LIE,		"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimSitIdle,		"sit_idle_",			-1, &velocity_none,		PS_SIT,		"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimSleep,			"stand_sleep_",			-1, &velocity_none,		PS_LIE,		"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimWalkFwd,		"stand_walk_fwd_",		-1, &velocity_walk,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimWalkDamaged,	"stand_walk_fwd_dmg_",	-1, &velocity_walk_dmg,	PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimRun,			"stand_run_fwd_",		-1,	&velocity_run,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimRunDamaged,		"stand_run_dmg_",		-1,	&velocity_run_dmg,	PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimEat,			"stand_eat_",			-1, &velocity_none,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimAttack,			"stand_attack_",		-1, &velocity_turn,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimLookAround,		"stand_idle_",			-1, &velocity_none,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimSteal,			"stand_steal_",			-1, &velocity_steal,	PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimDie,			"stand_idle_",			-1, &velocity_none,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimStandLieDown,	"stand_lie_down_",		-1, &velocity_none,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimLieToSleep,		"lie_to_sleep_",		-1, &velocity_none,		PS_LIE,		"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    //anim().AddAnim(eAnimThreaten,		"stand_kick_",			-1, &velocity_none,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

// 	anim().AddAnim(eAnimRunTurnLeft,	"stand_run_left_",		-1, &velocity_run,		PS_STAND);
// 	anim().AddAnim(eAnimRunTurnRight,	"stand_run_right_",		-1, &velocity_run,		PS_STAND);

    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_SIT_IDLE, eAnimSitIdle);
    anim().LinkAction(ACT_LIE_IDLE, eAnimLieIdle);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    anim().LinkAction(ACT_WALK_BKWD, eAnimWalkFwd);
    anim().LinkAction(ACT_RUN, eAnimRun);
    anim().LinkAction(ACT_EAT, eAnimEat);
    anim().LinkAction(ACT_SLEEP, eAnimSleep);
    anim().LinkAction(ACT_REST, eAnimSleep);
    anim().LinkAction(ACT_DRAG, eAnimWalkFwd);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);
    anim().LinkAction(ACT_STEAL, eAnimSteal);
    anim().LinkAction(ACT_LOOK_AROUND, eAnimStandIdle);

    // define transitions
    anim().AddTransition(eAnimStandLieDown, eAnimSleep, eAnimLieToSleep, false);
    anim().AddTransition(PS_STAND, eAnimSleep, eAnimStandLieDown, true);
    anim().AddTransition(PS_STAND, PS_LIE, eAnimStandLieDown, false);

#ifdef DEBUG
    anim().accel_chain_test();
#endif


    // Load psi postprocess --------------------------------------------------------
    const char* ppi_section = pSettings->r_string(section, "threaten_effector");
    m_threaten_effector.ppi.duality.h = pSettings->r_float(ppi_section,"duality_h");
    m_threaten_effector.ppi.duality.v = pSettings->r_float(ppi_section,"duality_v");
    m_threaten_effector.ppi.gray = pSettings->r_float(ppi_section,"gray");
    m_threaten_effector.ppi.blur = pSettings->r_float(ppi_section,"blur");
    m_threaten_effector.ppi.noise.intensity = pSettings->r_float(ppi_section,"noise_intensity");
    m_threaten_effector.ppi.noise.grain = pSettings->r_float(ppi_section,"noise_grain");
    m_threaten_effector.ppi.noise.fps = pSettings->r_float(ppi_section,"noise_fps");
    VERIFY(!fis_zero(m_threaten_effector.ppi.noise.fps));

    sscanf(pSettings->r_string(ppi_section,"color_base"), "%f,%f,%f", &m_threaten_effector.ppi.color_base.r, &m_threaten_effector.ppi.color_base.g, &m_threaten_effector.ppi.color_base.b);
    sscanf(pSettings->r_string(ppi_section,"color_gray"), "%f,%f,%f", &m_threaten_effector.ppi.color_gray.r, &m_threaten_effector.ppi.color_gray.g, &m_threaten_effector.ppi.color_gray.b);
    sscanf(pSettings->r_string(ppi_section,"color_add"), "%f,%f,%f", &m_threaten_effector.ppi.color_add.r, &m_threaten_effector.ppi.color_add.g, &m_threaten_effector.ppi.color_add.b);

    m_threaten_effector.time = pSettings->r_float(ppi_section,"time");
    m_threaten_effector.time_attack = pSettings->r_float(ppi_section,"time_attack");
    m_threaten_effector.time_release = pSettings->r_float(ppi_section,"time_release");

    m_threaten_effector.ce_time = pSettings->r_float(ppi_section,"ce_time");
    m_threaten_effector.ce_amplitude = pSettings->r_float(ppi_section,"ce_amplitude");
    m_threaten_effector.ce_period_number = pSettings->r_float(ppi_section,"ce_period_number");
    m_threaten_effector.ce_power = pSettings->r_float(ppi_section,"ce_power");

    // --------------------------------------------------------------------------------


    ::Sound->create(m_sound_threaten_hit,pSettings->r_string(section,"sound_threaten_hit"), st_Effect,SOUND_TYPE_WORLD);
    ::Sound->create(m_sound_start_threaten,pSettings->r_string(section,"sound_threaten_start"), st_Effect,SOUND_TYPE_MONSTER_ATTACKING);

    m_kick_damage = pSettings->r_float(section,"HugeKick_Damage");
    m_kick_particles = pSettings->r_string(section,"HugeKick_Particles");
    read_distance(section,"HugeKick_MinMaxDist", m_threaten_dist_min, m_threaten_dist_max);
    read_delay(section,"HugeKick_MinMaxDelay", m_threaten_delay_min, m_threaten_delay_max);

    m_time_kick_actor_slow_down = pSettings->r_u32(section,"HugeKick_Time_SlowDown");

    PostLoad(section);
}

void CPseudoGigant::reinit()
{
    inherited::reinit();

    m_time_next_threaten = 0;

    move().load_velocity(*cNameSect(), "Velocity_JumpPrepare",MonsterMovement::eGiantVelocityParameterJumpPrepare);
    move().load_velocity(*cNameSect(), "Velocity_JumpGround",MonsterMovement::eGiantVelocityParameterJumpGround);

    //com_man().load_jump_data(0,"jump_attack_0", "jump_attack_1", "jump_attack_2", MonsterMovement::eGiantVelocityParameterJumpPrepare, MonsterMovement::eGiantVelocityParameterJumpGround,0);
    com_man().add_rotation_jump_data("1","2","3","4", PI_DIV_2);

    com_man().set_threaten_data("stand_kick_0", 0.43f);
}



#define MAX_STEP_RADIUS 60.0f

void CPseudoGigant::event_on_step()
{
    // Earthquake Effector
    CObject* current_entity = Level().CurrentEntity();
    CActor* pActor = current_entity != nullptr ? current_entity->cast_actor() : nullptr;

    if (pActor == nullptr)
    {
        return;
    }

    float dist_to_actor = pActor->Position().distance_to(Position());
    float max_dist = MAX_STEP_RADIUS;

    if (dist_to_actor < max_dist)
    {
        pActor->Cameras().AddCamEffector(new CPseudogigantStepEffector(step_effector.time, step_effector.amplitude, step_effector.period_number, (max_dist - dist_to_actor) / (1.2f * max_dist)));
    }
}

bool CPseudoGigant::check_start_conditions(ControlCom::EControlType type)
{
    if (!inherited::check_start_conditions(type)) return false;

    if (type == ControlCom::eControlRunAttack)
        return true;

    if (type == ControlCom::eControlThreaten)
    {
        if (m_time_next_threaten > time())
            return false;

        if (!EnemyMan.get_enemy())
            return false;

        // check distance to enemy
        float dist = EnemyMan.GetTrackingPosition().distance_to(Position());

        if ((dist > m_threaten_dist_max) || (dist < m_threaten_dist_min))
            return false;
    }

    return true;
}

void CPseudoGigant::on_activate_control(ControlCom::EControlType type)
{
    if (type == ControlCom::eControlThreaten) {
        m_sound_start_threaten.play_at_pos(this,get_head_position(this));
        m_time_next_threaten = time() + Random.randI(m_threaten_delay_min,m_threaten_delay_max);
    }
}

void CPseudoGigant::on_threaten_execute()
{
    if (OnClient() || !Level().Server)
        return;

    // разбросить объекты
    g_SpatialSpace->q_sphere(m_nearest,0,ESPATIAL_TYPE::COLLIDEABLE,Position(),15.f);
    for (ISpatialShared& SS : m_nearest)
    {
        ISpatial* S = SS.get();
        if (!S) continue;
        CObject* O = S->dcast_CObject();
        if (!O || O->getDestroy()) continue;

        CPhysicsShellHolder* obj = O->cast_physics_shell_holder();
        if (!obj || !obj->m_pPhysicsShell)
            continue;

        Fvector dir;
        Fvector pos;
        pos.set(obj->Position());
        pos.y += 2.f;
        dir.sub(pos, Position());
        if (dir.magnitude() < EPS_L)
            continue;

        dir.normalize();

        // Cars use their own fixed ground-kick momentum. The legacy
        // mass-scaled impulse would otherwise add a second, untuned push.
        if (CCar* car = obj->cast_car())
            car->ApplyGigantKick(dir);
        else
            obj->m_pPhysicsShell->applyImpulse(dir, 20.f * obj->m_pPhysicsShell->getMass());
    }

    // Resolve the actual players on the host; do not use the host's camera or Actor().
    xr_vector<std::pair<ClientID, ALife::_OBJECT_ID>> players;
    auto collect = [&](IClient* client)
    {
        xrClientData* CL = static_cast<xrClientData*>(client);
        if (g_dedicated_server && client == Level().Server->GetServerClient())
            return;

        if (CL->flags.bConnected && CL->net_Accepted && CL->net_Ready)
            players.emplace_back(CL->ID, CL->owner ? CL->owner->ID : ALife::INVALID_OBJECT_ID);
    };
    Level().Server->ForEachClientDo(collect);

    for (const auto& [client_id, actor_id] : players)
    {
        float hit_value = 0.f;
        bool kick_animator = false;
        CObject* object = Level().Objects.net_Find(actor_id);
        CActor* actor = object ? object->cast_actor() : nullptr;

        if (actor && actor->g_Alive() && !actor->getDestroy())
        {
            const float distance = actor->Position().distance_to(Position());
            if (m_threaten_dist_max > 0.f && distance >= m_threaten_dist_min && distance <= m_threaten_dist_max)
            {
                if (actor->IsInCar() && actor->IsMutantBiteBlocked())
                {
                    const float car_distance = actor->GetCarNearestPoint(Position()).distance_to(Position());
                    const float damage = clampr(m_kick_damage * (1.f - car_distance / m_threaten_dist_max), 0.f, 1.f);
                    actor->HitCar(this, damage, 0.f, Direction(), ALife::eHitTypeStrike);
                }
                else if (!(actor->GetMovementState(eReal) & (ACTOR_DEFS::mcJump | ACTOR_DEFS::mcFall)))
                {
                    hit_value = clampr(m_kick_damage * (1.f - distance / m_threaten_dist_max), 0.f, 1.f);

                    NET_Packet P;
                    SHit hit;
                    hit.GenHeader(GE_HIT, actor->ID());
                    hit.whoID = ID();
                    hit.weaponID = ID();
                    hit.dir.set(0.f, 1.f, 0.f);
                    hit.power = hit_value;
                    hit.boneID = PKinematics(actor->Visual())->LL_GetBoneRoot();
                    hit.p_in_bone_space.set(0.f, 0.f, 0.f);
                    hit.impulse = 80.f * actor->GetMass();
                    hit.hit_type = ALife::eHitTypeStrike;
                    hit.Write_Packet(P);
                    u_EventSend(P);

                    if (m_bCanDropActorWeapon && (actor != Actor() || !GodMode()))
                    {
                        const float stamina = actor->conditions().GetPower();
                        CInventoryItem* active_item = actor->inventory().ActiveItem();
                        CCustomDevice* device = actor->GetDevice(true);
                        if (device && device->IsHidden())
                            device = nullptr;

                        if (stamina > hit_value)
                            actor->conditions().SetPower(stamina - hit_value);
                        else if (active_item || device)
                        {
                            if (Random.randF(0.f, 1.f) < hit_value - stamina)
                            {
                                if (active_item && !actor->inventory().SlotIsPersistent(active_item->BaseSlot()) &&
                                    !actor->inventory().Action(kDROP, CMD_STOP))
                                {
                                    actor->g_PerformDrop();
                                    kick_animator = true;
                                }
                                if (device)
                                {
                                    device->SetDropManual(true);
                                    kick_animator = true;
                                }
                            }
                        }
                        else
                            kick_animator = true;

                        if (kick_animator)
                            actor->inventory().SetActiveSlot(NO_ACTIVE_SLOT);
                    }
                }
            }
        }

        NET_Packet P;
        u_EventGen(P, GE_PSEUDO_GIGANT_KICK, ID());
        P.w_object_id(actor_id);
        P.w_float(hit_value);
        P.w_bool(kick_animator);
        Level().Server->SendTo(client_id, P, net_flags(true, true));
    }

}

void CPseudoGigant::HitEntityInJump(const CEntity *pEntity)
{
    SAAParam &params = anim().AA_GetParams("jump_attack_1");
    HitEntity(pEntity, params.hit_power, params.impulse, params.impulse_dir);
}

void CPseudoGigant::TranslateActionToPathParams()
{
    if ((anim().m_tAction != ACT_RUN) && (anim().m_tAction != ACT_WALK_FWD)) {
        inherited::TranslateActionToPathParams();
        return;
    }

    u32 vel_mask = (m_bDamaged ? MonsterMovement::eVelocityParamsWalkDamaged : MonsterMovement::eVelocityParamsWalk);
    u32 des_mask = (m_bDamaged ? MonsterMovement::eVelocityParameterWalkDamaged : MonsterMovement::eVelocityParameterWalkNormal);

    if (m_force_real_speed) vel_mask = des_mask;

    path().set_velocity_mask(vel_mask);
    path().set_desirable_mask(des_mask);
    path().enable_path();
}

void CPseudoGigant::OnEvent(NET_Packet& P, u16 type)
{
    inherited::OnEvent(P, type);

    if (type != GE_PSEUDO_GIGANT_KICK || g_dedicated_server ||
        P.r_elapsed() != sizeof(ALife::_OBJECT_ID) + sizeof(float) + sizeof(u8))
        return;

    const ALife::_OBJECT_ID actor_id = P.r_object_id();
    const float hit_value = P.r_float();
    const bool kick_animator = P.r_bool();
    if (!_valid(hit_value) || hit_value < 0.f || hit_value > 1.f)
        return;

    Fvector pos = Position();
    pos.y += 0.1f;
    m_sound_threaten_hit.play_at_pos(this, pos);
    PlayParticles(m_kick_particles, pos, Direction());

    CActor* actor = Actor();
    if (!actor || actor->ID() != actor_id || actor != Level().CurrentControlEntity() ||
        !actor->g_Alive() || hit_value <= 0.f)
        return;

    actor->Cameras().AddCamEffector(new CMonsterEffectorHit(m_threaten_effector.ce_time,
        m_threaten_effector.ce_amplitude * hit_value, m_threaten_effector.ce_period_number,
        m_threaten_effector.ce_power * hit_value));
    actor->Cameras().AddPPEffector(new CMonsterEffector(m_threaten_effector.ppi,
        m_threaten_effector.time, m_threaten_effector.time_attack, m_threaten_effector.time_release, hit_value));

    if (actor->cam_Active())
    {
        actor->cam_Active()->Move(Random.randI(2) ? kRIGHT : kLEFT, Random.randF(0.3f * hit_value));
        actor->cam_Active()->Move(Random.randI(2) ? kUP : kDOWN, Random.randF(0.3f * hit_value));
    }
    actor->lock_accel_for(m_time_kick_actor_slow_down);

    if (kick_animator && actor->HudAnimator() && !actor->HudAnimator()->IsAnyAnimatorActive())
    {
        const shared_str& section = Device.vCameraDirection.y > 0.f ?
            actor->m_sBackKickAnimator : actor->m_sFrontKickAnimator;
        if (section.size())
            actor->HudAnimator()->ItemAnimator()->StartAnimator(section);
    }
}


