#include "StdAfx.h"
#include "pch_script.h"
#include "Vehicles/Helicopter/helicopter.h"
#include "xrServer_Objects_ALife.h"
#include "../xrPhysics/PhysicsShell.h"
#include "../xrPhysics/IPHWorld.h"
#include "PHSynchronize.h"
#include <limits>
#include "Level.h"
#include "xrMessages.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"
#include "game_object_space.h"
#include "script_game_object.h"
#include "../xrEngine/LightAnimLibrary.h"
#include "ParticlesObject.h"
#include "../../xrUI/ui_base.h"

CHelicopter::CHelicopter()
{
    m_pParticle = nullptr;
    m_light_render = nullptr;
    m_lanim = nullptr;

    SpatialComponent->type |= ESPATIAL_TYPE::VISIBLEFORAI;
    SpatialComponent->type |= ESPATIAL_TYPE::HELI;

    m_movement.parent = this;
    m_body.parent = this;
}

CHelicopter::~CHelicopter() = default;

void CHelicopter::setState(CHelicopter::EHeliState s)
{
    m_curState = s;
}



void CHelicopter::init()
{
    m_cur_rot.set(0.0f,0.0f);
    m_tgt_rot.set(0.0f,0.0f);
    m_bind_rot.set(0.0f,0.0f);

    m_allow_fire = false;
    m_use_rocket_on_attack = true;
    m_use_mgun_on_attack = true;
    m_syncronize_rocket = true;
    m_min_rocket_dist = 20.0f;
    m_max_rocket_dist = 200.0f;
    m_time_between_rocket_attack = 0;
    m_last_rocket_attack = Device.dwTimeGlobal;

    SetfHealth(1.0f);
}

DLL_Pure* CHelicopter::_construct()
{
    CEntity::_construct();
    init();
    return this;
}

void CHelicopter::reinit(){
    inherited::reinit();
    m_movement.reinit();
    m_body.reinit();
    m_enemy.reinit();
}


void CHelicopter::Load(const char* section)
{
    inherited::Load(section);
    m_movement.Load(section);
    m_body.Load(section);
    m_enemy.Load(section);


    m_death_ang_vel = pSettings->r_fvector3(section,"death_angular_vel");
    m_death_lin_vel_k = pSettings->r_float(section,"death_lin_vel_koeff");

    CHitImmunity::LoadImmunities(pSettings->r_string(section,"immunities_sect"),pSettings);

    //weapons
    CShootingObject::Load(section);
    m_sounds_layered.LoadSound(section, "snd_shoot", "m_sndShot", false, SOUND_TYPE_WEAPON_SHOOTING, st_Shooting);
    m_sounds_layered.LoadSound(section, "snd_shoot_rocket", "m_sndShotRocket", false, SOUND_TYPE_WEAPON_SHOOTING, st_Shooting);
    CRocketLauncher::Load(section);

    UseFireTrail(m_enemy.bUseFireTrail);//temp force reloar disp params

    m_sAmmoType = pSettings->r_string(section, "ammo_class");
    m_CurrentAmmo.Load(*m_sAmmoType, 0);

    m_sRocketSection = pSettings->r_string(section,"rocket_class");


    m_use_rocket_on_attack = !!pSettings->r_bool(section,"use_rocket");
    m_use_mgun_on_attack = !!pSettings->r_bool(section,"use_mgun");
    m_min_rocket_dist = pSettings->r_float(section,"min_rocket_attack_dist");
    m_max_rocket_dist = pSettings->r_float(section,"max_rocket_attack_dist");
    m_min_mgun_dist = pSettings->r_float(section,"min_mgun_attack_dist");
    m_max_mgun_dist = pSettings->r_float(section,"max_mgun_attack_dist");
    m_time_between_rocket_attack = pSettings->r_u32(section,"time_between_rocket_attack");
    m_syncronize_rocket = !!pSettings->r_bool(section,"syncronize_rocket");
    m_barrel_dir_tolerance = pSettings->r_float(section,"barrel_dir_tolerance");

//lighting & sounds
    m_smoke_particle = pSettings->r_string(section,"smoke_particle");

    m_light_range = pSettings->r_float(section,"light_range");
    m_light_brightness = pSettings->r_float(section,"light_brightness");

    m_light_color = pSettings->r_fcolor(section,"light_color");
    m_light_color.a = 1.f;
    m_light_color.mul_rgb(m_light_brightness);
    const char* lanim = pSettings->r_string(section,"light_color_animmator");
    m_lanim = LALib.FindItem(lanim);


}

void CHelicopter::reload(const char* section)
{
    inherited::reload(section);
}

void CollisionCallbackAlife(bool& do_colide,bool bo1,CPHContact& c,SGameMtl* material_1,SGameMtl* material_2)
{ do_colide=false; }

void ContactCallbackAlife(const CDB::TRI& T, Fvector* verts,const SPHShotMarkContact& c)
{
}
bool CHelicopter::net_Spawn(CSE_Abstract* DC)
{

    SetfHealth(100.0f);
    m_has_net_update = false;
    m_net_update_time = 0;
    m_net_interp_duration = 0;
    m_net_states.clear();
    setState(CHelicopter::eAlive);
    m_flame_started =false;
    m_light_started =false;
    m_exploded =false;
    m_ready_explode =false;
    m_dead =false;

    if (!inherited::net_Spawn(DC))
        return (false);

    CSE_ALifeHelicopter* heli = smart_cast<CSE_ALifeHelicopter*>(DC);
    VERIFY(heli);
    const bool saved_explosion = heli->_flags.test(eSaveExploded);
    const bool saved_crash = heli->_flags.test(eSaveDead) || saved_explosion;
    const bool saved_flame = heli->_flags.test(eSaveFlame);
    CPHSkeleton::Spawn(DC);
    if (OnServer() && !saved_crash)
        for (u32 i = 0; i < 4; ++i)
            CRocketLauncher::SpawnRocket(*m_sRocketSection, cast_game_object());

    R_ASSERT(Visual()&&PKinematics(Visual()));
    IKinematics* K = PKinematics(Visual());
    CInifile* pUserData = K->LL_UserData();

    m_rotate_x_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","wpn_rotate_x_bone"));
    m_rotate_y_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","wpn_rotate_y_bone"));
    m_fire_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","wpn_fire_bone"));
    m_death_bones_to_hide = pUserData->r_string("on_death_mode","scale_bone");
    m_left_rocket_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","left_rocket_bone"));
    m_right_rocket_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","right_rocket_bone"));

    m_smoke_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","smoke_bone"));
    m_light_bone = K->LL_BoneID(pUserData->r_string("helicopter_definition","light_bone"));

    CExplosive::Load(pUserData,"explosion");
    CExplosive::SetInitiator(ID());

    const char* s = pUserData->r_string("helicopter_definition","hit_section");

    if (pUserData->section_exist(s)){
        int lc = pUserData->line_count(s);
        const char* name;
        const char* value;
        s16 boneID;
        for (int i=0 ;i<lc; ++i){
            pUserData->r_line(s, i, &name, &value);
            boneID =K->LL_BoneID(name);
            m_hitBones.insert(std::make_pair(boneID, (float)atof(value)));
        }
    }

    CBoneInstance& biX = PKinematics(Visual())->LL_GetBoneInstance(m_rotate_x_bone);
    biX.set_callback(bctCustom,BoneMGunCallbackX,this);
    CBoneInstance& biY = PKinematics(Visual())->LL_GetBoneInstance(m_rotate_y_bone);
    biY.set_callback(bctCustom,BoneMGunCallbackY,this);
    CBoneData& bdX = K->LL_GetData(m_rotate_x_bone); VERIFY(bdX.IK_data.type==jtJoint);
    m_lim_x_rot.set(bdX.IK_data.limits[0].limit.x,bdX.IK_data.limits[0].limit.y);
    CBoneData& bdY = K->LL_GetData(m_rotate_y_bone); VERIFY(bdY.IK_data.type==jtJoint);
    m_lim_y_rot.set(bdY.IK_data.limits[1].limit.x,bdY.IK_data.limits[1].limit.y);

    xr_vector<Fmatrix> matrices;
    K->LL_GetBindTransform(matrices);
    m_i_bind_x_xform.invert(matrices[m_rotate_x_bone]);
    m_i_bind_y_xform.invert(matrices[m_rotate_y_bone]);
    m_bind_rot.x = matrices[m_rotate_x_bone].k.getP();
    m_bind_rot.y = matrices[m_rotate_y_bone].k.getH();
    m_bind_x.set(matrices[m_rotate_x_bone].c);
    m_bind_y.set(matrices[m_rotate_y_bone].c);

    IKinematicsAnimated *A = Visual()->dcast_PKinematicsAnimated();
    if (A && !saved_crash) {
        A->PlayCycle(*heli->startup_animation);
        K->CalculateBones(true);
    }

    if (I_ASSERT_M(heli->engine_sound.size(), "Heli object [%s] do not have engine sound!", heli->name_replace()))
    {
        m_engineSound.create(*heli->engine_sound,st_Effect,sg_SourceType);
        m_engineSound.play_at_pos(nullptr,XFORM().c,sm_Looped);
    }

    setVisible(true);
    setEnabled(true);




//lighting
    m_light_render = ::Render->light_create();
    m_light_render->set_shadow(false);
    m_light_render->set_type(IRender_Light::POINT);
    m_light_render->set_range(m_light_range);
    m_light_render->set_color(m_light_color);

    if (g_Alive())processing_activate();
    TurnEngineSound(false);
    if (pUserData->section_exist("destroyed"))
        CPHDestroyable::Load(pUserData,"destroyed");

    if (saved_crash)
        EnterCrashState(true);
    if (saved_explosion)
    {
        EnterExplodedState();
        HideExplosive();
    }
    else if (saved_flame)
        StartFlame();

#ifdef DEBUG
    Device.seqRender.Add(this,REG_PRIORITY_LOW-1);
#endif

    return true;
}

void CHelicopter::net_Destroy()
{
    m_net_states.clear();
    m_net_interp_duration = 0;
    CrPr_SetActivated(false);
    inherited::net_Destroy();
    CExplosive::net_Destroy();
    CPHSkeleton::RespawnInit();
    CPHDestroyable::RespawnInit();
    m_engineSound.stop();
    m_brokenSound.stop();
    Particles::Details::Destroy(m_pParticle);
    m_light_render.destroy();
    m_movement.net_Destroy();
#ifdef DEBUG
    Device.seqRender.Remove(this);
#endif

}

void CHelicopter::SpawnInitPhysics(CSE_Abstract *D)
{

    PPhysicsShell()=P_build_Shell(this,false);
    if (g_Alive())
    {
        PPhysicsShell()->EnabledCallbacks(false);
        PPhysicsShell()->set_ObjectContactCallback(CollisionCallbackAlife);
        PPhysicsShell()->set_ContactCallback(ContactCallbackAlife);
        PPhysicsShell()->Disable();
    }
}

void CHelicopter::net_Save(NET_Packet& P)
{
    inherited::net_Save(P);
    const u32 flags_pos = P.w_tell();
    CPHSkeleton::SaveNetState(P);

    u8 flags = P.B.data.data()[flags_pos] & ~eSaveMask;
    if (m_dead)
        flags |= eSaveDead;
    if (m_exploded)
        flags |= eSaveExploded;
    if (m_flame_started)
        flags |= eSaveFlame;
    P.w_seek(flags_pos, &flags, sizeof(flags));
}

float GetCurrAcc(float V0, float V1, float dist, float a0, float a1);

void CHelicopter::MoveStep()
{
    Fvector dir;
    dir.setHP(m_movement.currPathH, m_movement.currPathP);
    Fvector pathDir = dir;
    float desired_H = m_movement.currPathH;
    float desired_P;
    if (m_movement.type != eMovNone){

        float dist = m_movement.currP.distance_to(m_movement.desiredPoint);

        dir.sub(m_movement.desiredPoint,m_movement.currP);
        dir.normalize_safe();
        pathDir = dir;
        dir.getHP(desired_H, desired_P);
        float speed_ = std::min(m_movement.GetSpeedInDestPoint(), GetMaxVelocity());

        static float ang = pSettings->r_float(cNameSect(),"magic_angle");
        if (m_movement.curLinearSpeed>GetMaxVelocity() || angle_difference(m_movement.currPathH,desired_H)>ang)
            m_movement.curLinearAcc = -m_movement.LinearAcc_bk;
        else
            m_movement.curLinearAcc = GetCurrAcc(m_movement.curLinearSpeed,
                                                    speed_,
                                                    dist*0.95f,
                                                    m_movement.LinearAcc_fw,
                                                    -m_movement.LinearAcc_bk);


        angle_lerp(m_movement.currPathH, desired_H, m_movement.GetAngSpeedHeading(m_movement.curLinearSpeed), Device.fTimeDelta);
        angle_lerp(m_movement.currPathP, desired_P, m_movement.GetAngSpeedPitch(m_movement.curLinearSpeed), Device.fTimeDelta);

        dir.setHP(m_movement.currPathH, m_movement.currPathP);

        float vp = m_movement.curLinearSpeed*Device.fTimeDelta+(m_movement.curLinearAcc*Device.fTimeDelta*Device.fTimeDelta)/2.0f;
        m_movement.currP.mad(dir, vp);
        m_movement.curLinearSpeed += m_movement.curLinearAcc*Device.fTimeDelta;
        clamp(m_movement.curLinearSpeed,0.0f,1000.0f);
    }else{ //go stopping
        if (!fis_zero(m_movement.curLinearSpeed)){
            m_movement.curLinearAcc = -m_movement.LinearAcc_bk;

            float vp = m_movement.curLinearSpeed*Device.fTimeDelta+(m_movement.curLinearAcc*Device.fTimeDelta*Device.fTimeDelta)/2.0f;
            dir.setHP(m_movement.currPathH, m_movement.currPathP);
            dir.normalize_safe();
            m_movement.currP.mad(dir, vp);
            m_movement.curLinearSpeed += m_movement.curLinearAcc*Device.fTimeDelta;
            clamp(m_movement.curLinearSpeed,0.0f,1000.0f);

        }else{
            m_movement.curLinearAcc = 0.0f;
            m_movement.curLinearSpeed = 0.0f;
        }

    }

    if (m_body.b_looking_at_point){
        Fvector desired_dir;
        desired_dir.sub(m_body.looking_point, m_movement.currP).normalize_safe();

        float center_desired_H,tmp_P;
        desired_dir.getHP(center_desired_H, tmp_P);
        angle_lerp(m_body.currBodyHPB.x, center_desired_H, m_movement.GetAngSpeedHeading(m_movement.curLinearSpeed), Device.fTimeDelta);
    }else{
        angle_lerp(m_body.currBodyHPB.x, m_movement.currPathH, m_movement.GetAngSpeedHeading(m_movement.curLinearSpeed), Device.fTimeDelta);
    }

    float needBodyP = -m_body.model_pitch_k * m_movement.curLinearSpeed;
    if (m_movement.curLinearAcc < 0)
    {
        needBodyP *= -1;
    }
    angle_lerp(m_body.currBodyHPB.y, needBodyP, m_body.model_angSpeedPitch, Device.fTimeDelta);

    float sign;
    Fvector cp;
    cp.crossproduct(pathDir, dir);
    cp.y > 0.0 ? sign = 1.0f : sign = -1.0f;
    float ang_diff = angle_difference(m_movement.currPathH, desired_H);

    float needBodyB = -ang_diff*sign*m_body.model_bank_k*m_movement.curLinearSpeed;
    angle_lerp(m_body.currBodyHPB.z, needBodyB, m_body.model_angSpeedBank, Device.fTimeDelta);

    XFORM().setHPB(m_body.currBodyHPB.x,m_body.currBodyHPB.y,m_body.currBodyHPB.z);
    XFORM().translate_over(m_movement.currP);
}

void CHelicopter::UpdateCL()
{
    inherited::UpdateCL();
    CExplosive::UpdateCL();
    if (m_exploded)
        return;
    if (m_dead)
    {
        if (PPhysicsShell())
            PPhysicsShell()->InterpolateGlobalTransform(&XFORM());

        IKinematics* K = PKinematics(Visual());
        K->CalculateBones();
        //smoke
        UpdateHeliParticles();

        if (m_brokenSound.slot())
            m_brokenSound.set_position(XFORM().c);


        return;
    }
    else if (OnClient() && m_net_interp_duration)
        UpdateNetworkTransform();
    else if (PPhysicsShell())
        PPhysicsShell()->SetTransform(XFORM(), mh_unspecified);

    if (OnServer())
    {
        m_movement.Update();
        MoveStep();
    }

#ifdef DEBUG
    if (bDebug){
        CGameFont* F = UI().Font().pFontDI;
        F->SetAligment(CGameFont::alCenter);
//		F->SetSizeI			(0.02f);
        F->OutSetI(0.f,-0.8f);
        F->SetColor(0xffffffff);
        F->OutNext("Heli: speed=%4.4f acc=%4.4f dist=%4.4f",m_movement.curLinearSpeed, m_movement.curLinearAcc, m_movement.GetDistanceToDestPosition());
    }
#endif

    if (m_engineSound.slot())
        m_engineSound.set_position(XFORM().c);



    if (OnServer())
    {
        m_enemy.Update();
        UpdateWeapons();
    }
    UpdateHeliParticles();

    IKinematics* K = PKinematics(Visual());
    K->CalculateBones();
}

void CHelicopter::shedule_Update(u32 time_delta)
{
    if (!getEnabled() || OnClient())
        return;

    inherited::shedule_Update(time_delta);
    if (CPHDestroyable::Destroyed())
        CPHDestroyable::SheduleUpdate(time_delta);
    else
        CPHSkeleton::Update(time_delta);

    if (!m_dead && !m_exploded)
    {
        for (u32 i = getRocketCount(); i < 4; ++i)
            CRocketLauncher::SpawnRocket(*m_sRocketSection, this);
    }

    if (m_ready_explode)
        ExplodeHelicopter();
}

void CHelicopter::goPatrolByPatrolPath(const char* path_name, int start_idx)
{
    m_movement.goPatrolByPatrolPath(path_name, start_idx);
}


void CHelicopter::goByRoundPath(Fvector center, float radius, bool clockwise)
{
    m_movement.goByRoundPath(center, radius, clockwise);
}

void CHelicopter::LookAtPoint(Fvector point, bool do_it)
{
    m_body.LookAtPoint(point,do_it);
}

void CHelicopter::save(NET_Packet &output_packet)
{
    m_movement.save(output_packet);
    m_body.save(output_packet);
    m_enemy.save(output_packet);
    output_packet.w_vec3(XFORM().c);
    output_packet.w_float(m_barrel_dir_tolerance);
    save_data(m_use_rocket_on_attack, output_packet);
    save_data(m_use_mgun_on_attack, output_packet);
    save_data(m_min_rocket_dist, output_packet);
    save_data(m_max_rocket_dist, output_packet);
    save_data(m_min_mgun_dist, output_packet);
    save_data(m_max_mgun_dist, output_packet);
    save_data(m_time_between_rocket_attack, output_packet);
    save_data(m_syncronize_rocket, output_packet);
}

void CHelicopter::load(IReader &input_packet)
{
    m_movement.load(input_packet);
    m_body.load(input_packet);
    m_enemy.load(input_packet);
    input_packet.r_fvector3(XFORM().c);
    m_barrel_dir_tolerance = input_packet.r_float();
    UseFireTrail(m_enemy.bUseFireTrail);//force reloar disp params


    load_data(m_use_rocket_on_attack, input_packet);
    load_data(m_use_mgun_on_attack, input_packet);
    load_data(m_min_rocket_dist, input_packet);
    load_data(m_max_rocket_dist, input_packet);
    load_data(m_min_mgun_dist, input_packet);
    load_data(m_max_mgun_dist, input_packet);
    load_data(m_time_between_rocket_attack, input_packet);
    load_data(m_syncronize_rocket, input_packet);
}

void CHelicopter::Serialize(ISaveObject& Object)
{
    BEGIN_CHUNK(Object,"CHelicopter")
    {
        inherited::Serialize(Object);
        m_movement.Serialize(Object);
        m_body.Serialize(Object);
        m_enemy.Serialize(Object);
        Object << renderable.xform << m_barrel_dir_tolerance << m_use_rocket_on_attack << m_use_mgun_on_attack
            << m_min_rocket_dist << m_max_rocket_dist << m_min_mgun_dist << m_max_mgun_dist
            << m_time_between_rocket_attack << m_syncronize_rocket;
        UseFireTrail(m_enemy.bUseFireTrail);//force reload disp params
    }
}

void CHelicopter::net_Relcase(CObject* O)
{
    CExplosive::net_Relcase(O);
    inherited::net_Relcase(O);
}

// SPHNetState::net_Export(P,mask) with both velocities present.
static constexpr u32 HeliPhysicsStateSize = sizeof(u8) + (5 * 3 + 4) * sizeof(float);
static constexpr u32 HeliUpdateHeaderSize = sizeof(u32) + 7 * sizeof(float) + sizeof(u8) + sizeof(u16);

void CHelicopter::UpdateNetworkTransform()
{
    const float weight = m_net_interp_duration ?
        std::min(1.f, float(Device.dwTimeGlobal - m_net_interp_start) / float(m_net_interp_duration)) : 1.f;
    m_movement.currP.lerp(m_net_position_start, m_net_position_target, weight);
    m_body.currBodyHPB.set(
        angle_lerp(m_net_angles_start.x, m_net_angles_target.x, weight),
        angle_lerp(m_net_angles_start.y, m_net_angles_target.y, weight),
        angle_lerp(m_net_angles_start.z, m_net_angles_target.z, weight));
    XFORM().setHPB(m_body.currBodyHPB.x, m_body.currBodyHPB.y, m_body.currBodyHPB.z);
    XFORM().translate_over(m_movement.currP);
    if (PPhysicsShell())
        PPhysicsShell()->SetTransform(XFORM(), mh_unspecified);
    spatial_move();

    if (weight >= 1.f)
        m_net_interp_duration = 0;
}


void CHelicopter::net_Import(NET_Packet& P)
{
    inherited::net_Import(P);

    if (!OnClient() || P.r_elapsed() < HeliUpdateHeaderSize)
        return;

    const u32 time = P.r_u32();
    const Fvector position = P.r_vec3();
    const Fvector angles = P.r_vec3();
    const float health = P.r_float();
    const u8 flags = P.r_u8();
    const u16 count = P.r_u16();
    const u32 data_size = u32(count) * HeliPhysicsStateSize;
    const bool dead = !!(flags & eNetDead);
    const bool exploded = !!(flags & eNetExploded);
    const bool hidden = !!(flags & eNetHidden);

    // Death is a script-controlled transition on the host, not a health threshold.
    // An explosion event can arrive before an older unreliable movement snapshot.
    if ((flags & ~eNetMask) || (exploded && !dead) || (hidden && !exploded) ||
        (count && (!dead || exploded)) || data_size > P.r_elapsed() ||
        (m_dead && !dead) || (m_exploded && !exploded) ||
        (m_has_net_update && s32(time - m_net_update_time) < 0) ||
        (m_has_net_update && time == m_net_update_time && dead == m_dead && exploded == m_exploded) ||
        !_valid(position) || !_valid(angles) || !_valid(health))
        return;

    xr_vector<SPHNetState> states(count);
    for (SPHNetState& item : states)
    {
        const u8 mask = P.r_u8();
        if (mask & ~SPHNetState::inventory_item_state_enabled)
            return;
        item.net_Import(P, mask, SPAWN_VERSION);
        if (!_valid(item.position) || !_valid(item.quaternion) ||
            !_valid(item.linear_vel) || !_valid(item.angular_vel) ||
            !_valid(item.force) || !_valid(item.torque) || fis_zero(item.quaternion.magnitude()))
            return;
        item.quaternion.normalize();
    }

    const bool entering_crash = dead && !m_dead;
    if (entering_crash)
    {
        // Start the replica's dynamic shell at the authoritative crash pose,
        // not the previous (possibly interpolated) flying transform.
        m_net_position_start = Position();
        XFORM().getHPB(m_net_angles_start.x, m_net_angles_start.y, m_net_angles_start.z);
        m_net_position_target = position;
        m_net_angles_target = angles;
        m_net_interp_duration = 0;
        UpdateNetworkTransform();
        EnterCrashState();
    }

    SetfHealth(dead ? std::min(health, 0.f) : health);
    const u32 duration = m_has_net_update ? time - m_net_update_time : 0;
    m_has_net_update = true;
    m_net_update_time = time;

    if (exploded)
    {
        EnterExplodedState();
        if (hidden && !m_bAlreadyHidden)
            HideExplosive();
        return;
    }

    if (flags & eNetFlame)
        StartFlame();

    if (dead && count && PPhysicsShell() && PPhysicsShell()->isActive() &&
        physics_world() && count == PHGetSyncItemsNumber())
    {
        m_net_states.swap(states);
        m_net_interp_duration = 0;
        Level().AddObject_To_Objects4CrPr(this);
        CrPr_SetActivated(false);
        CrPr_SetActivationStep(0);
        return;
    }

    m_net_states.clear();
    CrPr_SetActivated(false);
    m_net_position_start = Position();
    XFORM().getHPB(m_net_angles_start.x, m_net_angles_start.y, m_net_angles_start.z);
    m_net_position_target = position;
    m_net_angles_target = angles;
    m_net_interp_start = Device.dwTimeGlobal;
    m_net_interp_duration = !dead && !Level().InterpolationDisabled() ? duration : 0;

    if (!m_net_interp_duration)
        UpdateNetworkTransform();
}

void CHelicopter::net_Export(NET_Packet& P)
{
    inherited::net_Export(P);

    u16 pktype = M_UPDATE;
    if (P.B.data.size() >= sizeof(pktype))
        memcpy(&pktype, P.B.data.data(), sizeof(pktype));
    if (pktype == M_UPDATE)
        return;

    const bool dynamic_shell = m_dead && !m_exploded && PPhysicsShell() && PPhysicsShell()->isActive();
    Fmatrix transform = XFORM();
    if (dynamic_shell)
        PPhysicsShell()->GetGlobalTransformDynamic(&transform);
    Fvector angles;
    transform.getHPB(angles.x, angles.y, angles.z);
    P.w_u32(Level().timeServer());
    P.w_vec3(transform.c);
    P.w_vec3(angles);
    P.w_float(GetfHealth());
    u8 flags = 0;
    if (m_dead)
        flags |= eNetDead;
    if (m_exploded)
    {
        flags |= eNetExploded;
        if (m_bAlreadyHidden || !getVisible())
            flags |= eNetHidden;
    }
    if (m_flame_started)
        flags |= eNetFlame;
    P.w_u8(flags);

    u16 count = dynamic_shell ? PHGetSyncItemsNumber() : 0;
    if (u32(count) * HeliPhysicsStateSize + HeliUpdateHeaderSize + sizeof(ALife::_OBJECT_ID) >
        std::numeric_limits<u16>::max())
        count = 0;
    P.w_u16(count);
    for (u16 i = 0; i < count; ++i)
    {
        SPHNetState item;
        PHGetSyncItem(i)->get_State(item);
        const u8 mask = item.enabled ? SPHNetState::inventory_item_state_enabled : 0;
        P.w_u8(mask);
        item.net_Export(P, mask);
    }
}

void CHelicopter::PH_B_CrPr()
{
    if (CrPr_IsActivated() || m_net_states.empty())
        return;
    if (!OnClient() || !m_dead || m_exploded || !PPhysicsShell() ||
        !PPhysicsShell()->isActive() || PHGetSyncItemsNumber() != m_net_states.size())
    {
        m_net_states.clear();
        return;
    }

    CrPr_SetActivated(true);
    PHUnFreeze();
    for (u16 i = 0; i < m_net_states.size(); ++i)
    {
        CPHSynchronize* sync = PHGetSyncItem(i);
        SPHNetState old;
        sync->get_State(old);
        m_net_states[i].previous_position = old.position;
        m_net_states[i].previous_quaternion = old.quaternion;
        sync->set_State(m_net_states[i]);
    }
    PPhysicsShell()->GetGlobalTransformDynamic(&XFORM());
}

void CHelicopter::PH_I_CrPr()
{
    if (!CrPr_IsActivated() || m_net_states.empty())
        return;
    if (m_exploded || !PPhysicsShell() || PHGetSyncItemsNumber() != m_net_states.size())
    {
        m_net_states.clear();
        CrPr_SetActivated(false);
        return;
    }

    for (u16 i = 0; i < m_net_states.size(); ++i)
        PHGetSyncItem(i)->get_State(m_net_states[i]);
    if (Level().InterpolationDisabled())
        PH_A_CrPr();
}

void CHelicopter::PH_A_CrPr()
{
    if (!CrPr_IsActivated() || m_net_states.empty())
        return;

    if (!m_exploded && PPhysicsShell() && PHGetSyncItemsNumber() == m_net_states.size())
    {
        for (u16 i = 0; i < m_net_states.size(); ++i)
            PHGetSyncItem(i)->set_State(m_net_states[i]);
        PPhysicsShell()->GetGlobalTransformDynamic(&XFORM());
        spatial_move();
    }
    m_net_states.clear();
    CrPr_SetActivated(false);
}

bool CHelicopter::net_Relevant()
{
    return OnServer();
}
