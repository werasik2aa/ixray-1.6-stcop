#include "StdAfx.h"
#include "phantom.h"
#include "../../xrServer.h"
#include "xrMessages.h"
#include "../../Level.h"
#include "../../../xrServerEntities/xrServer_Objects_ALife_Monsters.h"
#include "../../../xrEngine/motion.h"
#include "../Include/xrRender/RenderVisual.h"
#include "../Include/xrRender/KinematicsAnimated.h"
#include "../../ParticlesObject.h"
CPhantom::CPhantom()
{
    fSpeed = 4.f;
    fASpeed = 1.7f;
    vHP.set(0,0);
    fContactHit = 0.f;
    m_CurState = stInvalid;
    m_TgtState = stInvalid;
}

CPhantom::~CPhantom()
{
}

//---------------------------------------------------------------------
void CPhantom::Load(const char* section)
{
    inherited::Load(section);
    //////////////////////////////////////////////////////////////////////////
    SpatialComponent->type &=~ESPATIAL_TYPE::VISIBLEFORAI;
    SpatialComponent->type &=~ESPATIAL_TYPE::REACTTOSOUND;
    //////////////////////////////////////////////////////////////////////////
    fSpeed = pSettings->r_float(section,"speed");
    fASpeed = pSettings->r_float(section,"angular_speed");
    fContactHit = pSettings->r_float(section,"contact_hit");

    const char* snd_name = 0;
    m_state_data[stBirth].particles = pSettings->r_string(section,"particles_birth");
    snd_name = pSettings->r_string(section,"sound_birth");
    if (snd_name&&snd_name[0]) m_state_data[stBirth].sound.create(snd_name,st_Effect,sg_SourceType);

    m_state_data[stFly].particles = pSettings->r_string(section,"particles_fly");
    snd_name = pSettings->r_string(section,"sound_fly");
    if (snd_name&&snd_name[0]) m_state_data[stFly].sound.create(snd_name,st_Effect,sg_SourceType);

    m_state_data[stContact].particles= pSettings->r_string(section,"particles_contact");
    snd_name = pSettings->r_string(section,"sound_contact");
    if (snd_name&&snd_name[0]) m_state_data[stContact].sound.create(snd_name,st_Effect,sg_SourceType);

    m_state_data[stShoot].particles = pSettings->r_string(section,"particles_shoot");
    snd_name = pSettings->r_string(section,"sound_shoot");
    if (snd_name&&snd_name[0]) m_state_data[stShoot].sound.create(snd_name,st_Effect,sg_SourceType);
}
bool CPhantom::net_Spawn(CSE_Abstract* DC)
{
    CSE_ALifeCreaturePhantom* OBJ = smart_cast<CSE_ALifeCreaturePhantom*>(DC); VERIFY(OBJ);

    // select visual at first
    const char* vis_name = OBJ->get_visual();
    if (!(vis_name&&vis_name[0])){
        const char* visuals = pSettings->r_string(cNameSect(),"visuals");
        u32 cnt = _GetItemCount(visuals);
        string256 tmp;
        R_ASSERT2(cnt, "phantom visual list is empty");
        OBJ->set_visual(_GetItem(visuals, OBJ->ID % cnt, tmp));
        if (OBJ->s_flags.is(M_SPAWN_OBJECT_LOCAL))
        {
            NET_Packet P;
            u_EventGen(P, GE_CHANGE_VISUAL, OBJ->ID);
            P.w_stringZ(tmp);
            u_EventSend(P);
        }
    }

    NET.clear();
    m_CurState = stInvalid;
    SwitchToState(stBirth); // initial state (changed on load method in inherited::)

    OBJ->set_killer_id(ALife::INVALID_OBJECT_ID); // Alundaio: Hack to prevent strange crash with dynamic phantoms

    // inherited
    if (!inherited::net_Spawn(DC)) return false;

    m_enemy = Local() && OnServer() ? Level().CurrentEntity() : nullptr;

    // default init
    m_fly_particles = 0;
    SetfHealth(0.001f);

    // orientate to enemy
    if (m_enemy)
    {
        Fvector direction;
        direction.sub(m_enemy->Position(), Position());
        if (direction.square_magnitude() > EPS_S)
        {
            XFORM().k = direction.normalize_safe();
            XFORM().j.set(0, 1, 0);
            XFORM().i.crossproduct(XFORM().j, XFORM().k);
        }
    }
    XFORM().k.getHP(vHP.x,vHP.y);

    // set animation
    IKinematicsAnimated *K = Visual()->dcast_PKinematicsAnimated();
    m_state_data[stBirth].motion = K->ID_Cycle("birth_0");
    m_state_data[stFly].motion = K->ID_Cycle("fly_0");
    m_state_data[stContact].motion = K->ID_Cycle("contact_0");
    m_state_data[stShoot].motion = K->ID_Cycle("shoot_0");

    VERIFY(K->LL_GetMotionDef(m_state_data[stBirth].motion)->flags&esmStopAtEnd);
    VERIFY(K->LL_GetMotionDef(m_state_data[stContact].motion)->flags&esmStopAtEnd);
    VERIFY(K->LL_GetMotionDef(m_state_data[stShoot].motion)->flags&esmStopAtEnd);

    // set state
    SwitchToState_internal(m_TgtState);

    setVisible(m_CurState>stIdle?true:false);
    setEnabled(true);

    return true;
}
void CPhantom::net_Destroy()
{
    inherited::net_Destroy();

    NET.clear();

    // stop looped
    SStateData& sdata = m_state_data[stFly];
    sdata.sound.stop();
    Particles::Details::Destroy(m_fly_particles);
}

void CPhantom::net_Relcase(CObject* O)
{
    inherited::net_Relcase(O);
    if (m_enemy == O)
        m_enemy = nullptr;
}

//---------------------------------------------------------------------
// Animation Callbacks
void CPhantom::animation_end_callback(CBlend* B)
{
    CPhantom *phantom = (CPhantom*)B->CallbackParam;
    if (phantom->Remote() || OnClient())
        return;
    switch (phantom->m_CurState){
    case stBirth: phantom->SwitchToState(stFly); break;
    case stContact: phantom->SwitchToState(stIdle); break;
    case stShoot: phantom->SwitchToState(stIdle); break;
    }
}
//---------------------------------------------------------------------
void CPhantom::SwitchToState_internal(EState new_state)
{
    if (!m_enemy && Local() && OnServer())
        m_enemy = Level().CurrentEntity();

    if (new_state!=m_CurState){
        IKinematicsAnimated *K = Visual()->dcast_PKinematicsAnimated();
        Fmatrix xform = XFORM_center();
        UpdateEvent.clear();
        // after event
        switch (m_CurState){
        case stBirth: break;
        case stFly: break;
        case stContact:{
            SStateData& sdata = m_state_data[m_CurState];
            PlayParticles(sdata.particles.c_str(),true,xform);
            if (m_enemy && Local() && OnServer())
            {
                Fvector vE,vP;
                m_enemy->Center(vE);
                Center(vP);
                if (vP.distance_to_sqr(vE)<_sqr(Radius())){
                    // hit enemy
                    PsyHit(m_enemy,fContactHit);
                }
            }
            }break;
        case stShoot:{
            SStateData& sdata = m_state_data[m_CurState];
            PlayParticles(sdata.particles.c_str(),true,xform);
        }break;
        case stIdle: break;
        }
        // before event
        switch (new_state){
        case stBirth:{
            SStateData& sdata = m_state_data[new_state];
            PlayParticles(sdata.particles.c_str(),true,xform);
            sdata.sound.play_at_pos(0,xform.c);
            K->PlayCycle(sdata.motion, true, animation_end_callback, this);
        }break;
        case stFly:{
            UpdateEvent.bind(this,&CPhantom::OnFlyState);
            SStateData& sdata = m_state_data[new_state];
            m_fly_particles = PlayParticles(sdata.particles.c_str(),false,xform);
            sdata.sound.play_at_pos(0,xform.c,sm_Looped);
            K->PlayCycle(sdata.motion);
        }break;
        case stContact:{
            UpdateEvent.bind(this,&CPhantom::OnDeadState);
            SStateData& sdata = m_state_data[new_state];
            sdata.sound.play_at_pos(0,xform.c);
            K->PlayCycle(sdata.motion, true, animation_end_callback, this);
        }break;
        case stShoot:{
            UpdateEvent.bind(this,&CPhantom::OnDeadState);
            SStateData& sdata = m_state_data[new_state];
            PlayParticles(sdata.particles.c_str(),true,xform);
            sdata.sound.play_at_pos(0,xform.c);
            K->PlayCycle(sdata.motion, true, animation_end_callback, this);
        }break;
        case stIdle:{
            if (Local() && OnServer())
                UpdateEvent.bind(this,&CPhantom::OnIdleState);
            if (m_CurState >= stBirth && m_CurState < stCount)
                m_state_data[m_CurState].sound.stop();
            m_state_data[stFly].sound.stop();
            Particles::Details::Destroy(m_fly_particles);
        }break;
        }
        m_CurState = new_state;
        setVisible(m_CurState > stIdle);
    }
}

void CPhantom::OnIdleState()
{
        DestroyObject();
}

void CPhantom::OnFlyState()
{
    UpdateFlyMedia();
    if (g_Alive() && m_enemy){
        Fvector vE,vP;
        m_enemy->Center(vE);
        Center(vP);
        if (vP.distance_to_sqr(vE)<_sqr(Radius()+m_enemy->Radius())){
            SwitchToState(stContact);
            float power = 1000.0f;
            float impulse = 100.0f;
            SHit HDS(power,Fvector().set(0,0,1),this,BI_NONE,Fvector().set(0,0,0),impulse,ALife::eHitTypeFireWound,0.0f, false);
            Hit(&HDS);
        }
    }
}
void CPhantom::OnDeadState()
{
    UpdateFlyMedia();
}
void CPhantom::UpdateFlyMedia()
{
    if (!m_enemy)
        m_enemy = Level().CurrentEntity();

    if (!m_enemy)
        return;

    UpdatePosition(m_enemy->Position());
    Fmatrix xform = XFORM_center();
    // update particles
    if (m_fly_particles){
        Fvector vel;
        vel.sub(m_enemy->Position(),Position()).normalize_safe().mul(fSpeed);
        m_fly_particles->UpdateParent(xform,vel);
    }
    // update sound
    if (m_state_data[stFly].sound.is_playing()) m_state_data[stFly].sound.set_position(xform.c);
}
//---------------------------------------------------------------------


void CPhantom::shedule_Update(u32 DT)
{
    SpatialComponent->type &=~ESPATIAL_TYPE::VISIBLEFORAI;

    inherited::shedule_Update(DT);

    IKinematicsAnimated *K = Visual()->dcast_PKinematicsAnimated();
    K->UpdateTracks();
}

void CPhantom::UpdateCL()
{
    inherited::UpdateCL();

    if (Remote() || OnClient())
    {
        make_Interpolation();
        if (m_TgtState != m_CurState)
            SwitchToState_internal(m_TgtState);
        const Fmatrix xform = XFORM_center();
        if (m_fly_particles)
            m_fly_particles->UpdateParent(xform, zero_vel);
        if (m_state_data[stFly].sound.is_playing())
            m_state_data[stFly].sound.set_position(xform.c);
        return;
    }

    if (!UpdateEvent.empty())
        UpdateEvent();
    if (m_TgtState != m_CurState)
        SwitchToState_internal(m_TgtState);
}
//---------------------------------------------------------------------
//void CPhantom::Hit	(float P, Fvector &dir, CObject* who, s16 element,Fvector p_in_object_space, float impulse, ALife::EHitType hit_type)
void CPhantom::Hit(SHit* pHDS)
{
    if (Remote() || OnClient())
    {
        inherited::Hit(pHDS);
        return;
    }
    if (m_TgtState==stFly) SwitchToState(stShoot);
    if (g_Alive()){
        SetfHealth(-1.f);
//		inherited::Hit	(P,dir,who,element,p_in_object_space,impulse/100.f, hit_type);
        inherited::Hit(pHDS);
    }
}
//---------------------------------------------------------------------
Fmatrix CPhantom::XFORM_center()
{
    Fvector center;
    Center(center);
    Fmatrix xform = XFORM();
    return xform.translate_over(center);
}

CParticlesObject* CPhantom::PlayParticles(const shared_str& name, bool bAutoRemove, const Fmatrix& xform)
{
    CParticlesObject* ps = Particles::Details::Create(name.c_str(),bAutoRemove).get();
    ps->UpdateParent(xform, zero_vel);
    ps->Play(false);
    return bAutoRemove?0:ps;
}

//---------------------------------------------------------------------
void CPhantom::UpdatePosition(const Fvector& tgt_pos)
{
    float tgt_h,tgt_p;
    Fvector tgt_dir,cur_dir;
    tgt_dir.sub(tgt_pos,Position());
    tgt_dir.getHP(tgt_h,tgt_p);

    angle_lerp(vHP.x,tgt_h,fASpeed,Device.fTimeDelta);
    angle_lerp(vHP.y,tgt_p,fASpeed,Device.fTimeDelta);

    cur_dir.setHP(vHP.x,vHP.y);

    Fvector prev_pos=Position();
    XFORM().rotateY(-vHP.x);
    Position().mad(prev_pos,cur_dir,fSpeed*Device.fTimeDelta);
}

void CPhantom::PsyHit(const CObject *object, float value)
{
    if (OnClient() || !Local())
        return;

    NET_Packet P;
    SHit HS;
    HS.GenHeader(GE_HIT, object->ID()); //				//	u_EventGen		(P,GE_HIT, object->ID());
    HS.whoID = (ID()); // own			//	P.w_u16			(object->ID());
    HS.weaponID = (ID()); // own			//	P.w_u16			(object->ID());
    HS.dir = (Fvector().set(0.f,1.f,0.f)); // direction	//	P.w_dir			(Fvector().set(0.f,1.f,0.f));
    HS.power = (value); // hit value	//	P.w_float		(value);
    HS.boneID = (BI_NONE); // bone			//	P.w_s16			(BI_NONE);
    HS.p_in_bone_space = (Fvector().set(0.f,0.f,0.f)); //	P.w_vec3		(Fvector().set(0.f,0.f,0.f));
    HS.impulse = (0.f); //	P.w_float		(0.f);
    HS.hit_type = (ALife::eHitTypeTelepatic); //	P.w_u16			(u16(ALife::eHitTypeTelepatic));
    HS.Write_Packet(P);

    u_EventSend(P);
}

//---------------------------------------------------------------------
// Core events
void CPhantom::save(NET_Packet &output_packet)
{
    output_packet.w_s32(s32(m_CurState));
}
void CPhantom::load(IReader &input_packet)
{
    SwitchToState(EState(input_packet.r_s32()));
}
void CPhantom::Serialize(ISaveObject& Object)
{
    BEGIN_CHUNK(Object,"CPhantom")
    {
        u32* Value = (u32*)&m_CurState;
        Object << *Value;
        if (!Object.IsSave()) {
            SwitchToState(EState(*Value));
        }
    }
}
void CPhantom::net_Export(NET_Packet& P)
{
    R_ASSERT(Local());

    P.w_float(GetfHealth());
    P.w_u32(Level().timeServer());
    P.w_u8(0);
    P.w_vec3(Position());

    float yaw, pitch, bank;
    XFORM().getHPB(yaw, pitch, bank);
    P.w_float(yaw);
    P.w_float(yaw);
    P.w_float(pitch);
    P.w_float(bank);
    P.w_u8(u8(g_Team()));
    P.w_u8(u8(g_Squad()));
    P.w_u8(u8(g_Group()));

    u16 packet_type = M_UPDATE;
    if (P.B.data.size() >= sizeof(packet_type))
        memcpy(&packet_type, P.B.data.data(), sizeof(packet_type));
    if (packet_type == M_CL_UPDATE_OBJECTS)
    {
        P.w_s8(s8(m_TgtState));
        P.w_float(vHP.x);
        P.w_float(vHP.y);
        P.w_object_id(m_enemy ? m_enemy->ID() : ALife::INVALID_OBJECT_ID);
    }
}

void CPhantom::net_Import(NET_Packet& P)
{
    R_ASSERT(Remote());

    if (P.r_elapsed() < 2 * sizeof(u32) + sizeof(u8) + sizeof(Fvector) + 4 * sizeof(float) + 3 * sizeof(u8))
        return;

    const float health = P.r_float();
    net_update N;
    N.timestamp = P.r_u32();
    P.r_u8();
    P.r_vec3(N.position);
    P.r_float(); // model yaw
    const float yaw = P.r_float();
    const float pitch = P.r_float();
    const float bank = P.r_float();
    const u8 team = P.r_u8();
    const u8 squad = P.r_u8();
    const u8 group = P.r_u8();

    u16 packet_type = M_UPDATE;
    if (P.B.data.size() >= sizeof(packet_type))
        memcpy(&packet_type, P.B.data.data(), sizeof(packet_type));
    ALife::_OBJECT_ID enemy = ALife::INVALID_OBJECT_ID;
    if (packet_type == M_CL_UPDATE_OBJECTS)
    {
        if (OnServer() || P.r_elapsed() < sizeof(s8) + 2 * sizeof(float) + sizeof(ALife::_OBJECT_ID))
            return;

        N.state = EState(P.r_s8());
        P.r_float(N.angles.x);
        P.r_float(N.angles.y);
        enemy = P.r_object_id();
        if (N.state < stIdle || N.state >= stCount || !_valid(N.position) ||
            !_valid(N.angles.x) || !_valid(N.angles.y) ||
            (!NET.empty() && s32(N.timestamp - NET.back().timestamp) < 0))
            return;
    }

    if (registered_member())
    {
        if (g_Alive())
            ChangeTeam(team, squad, group);
    }
    else
    {
        id_Team = team;
        id_Squad = squad;
        id_Group = group;
    }
    SetfHealth(health);

    if (packet_type != M_CL_UPDATE_OBJECTS)
    {
        XFORM().setHPB(yaw, pitch, bank);
        Position() = N.position;
        spatial_move();
        return;
    }

    m_enemy = Level().Objects.net_Find(enemy);
    if (!NET.empty() && N.timestamp == NET.back().timestamp)
        NET.back() = N;
    else
        NET.push_back(N);
    if (NET.size() > 32)
        NET.pop_front();
}

void CPhantom::make_Interpolation()
{
    if (NET.empty())
        return;

    const u32 time = Level().timeServer() - NET_Latency;
    while (NET.size() > 2 && s32(time - NET[1].timestamp) >= 0)
        NET.pop_front();

    net_update N = NET.front();
    if (NET.size() > 1)
    {
        const net_update& from = NET[0];
        const net_update& to = NET[1];
        const u32 duration = to.timestamp - from.timestamp;
        const float factor = duration ? clampr(float(s32(time - from.timestamp)) / float(duration), 0.f, 1.f) : 1.f;
        N.position.lerp(from.position, to.position, factor);
        N.angles.x = angle_lerp(from.angles.x, to.angles.x, factor);
        N.angles.y = angle_lerp(from.angles.y, to.angles.y, factor);
        if (s32(time - to.timestamp) >= 0)
            N.state = to.state;
    }

    vHP = N.angles;
    XFORM().rotateY(-vHP.x);
    Position() = N.position;
    m_TgtState = N.state;
    spatial_move();
}
