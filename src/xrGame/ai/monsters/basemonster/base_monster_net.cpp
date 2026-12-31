#include "StdAfx.h"
#include "base_monster.h"

#include "../../../ai_object_location.h"
#include "../../../game_graph.h"
#include "../../../ai_space.h"
#include "../../../Hit.h"
#include "../../../PHDestroyable.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../control_animation_base.h"
#include "../control_animation.h"
#include "../control_direction_base.h"
#include "xrMessages.h"
#include "../../../../xrEngine/SkeletonMotions.h"
#include "../xrPhysics/net_physics_state.h"

#include "../../../../xrPhysics/IPHWorld.h"
#include "../../../PHMovementControl.h"
#include "../../../../xrPhysics/PhysicsShell.h"
#include "../../../sound_player.h"

extern int g_cl_InterpolationType;

void CBaseMonster::net_Save(NET_Packet& P)
{
    inherited::net_Save(P);
    m_pPhysics_support->in_NetSave(P);
}

bool CBaseMonster::net_SaveRelevant()
{
    return (inherited::net_SaveRelevant() || bool(PPhysicsShell() != nullptr));
}

void CBaseMonster::net_Export(NET_Packet& P)
{
    u16 packet_type = M_UPDATE;
    if (P.B.data.size() >= sizeof(packet_type))
        memcpy(&packet_type, P.B.data.data(), sizeof(packet_type));
    if (packet_type != M_CL_UPDATE_OBJECTS && !IsGameTypeSingle())
        return;

    inherited::net_Export(P);

    const GameGraph::_GRAPH_ID vertex = ai_location().game_vertex_id();
    float distance = 0.f;
    if (ai().get_game_graph() && ai().game_graph().valid_vertex_id(vertex))
        distance = Position().distance_to(ai().game_graph().vertex(vertex)->level_point());

    P.w_u16(vertex);
    P.w_u16(vertex);
    P.w_float(distance);
    P.w_float(distance);

    // Keep the CSE save update unchanged; the rest belongs to live replication.
    if (packet_type != M_CL_UPDATE_OBJECTS)
        return;

    P.w_float(dir().m_heading.target);
    P.w_float(dir().m_heading.speed_target);
    P.w_float(dir().m_pitch.target);
    P.w_float(dir().m_pitch.speed_target);

    SControlAnimationData* data = static_cast<SControlAnimationData*>(control().animation().data());
    MotionID motions[4];
    if (data)
    {
        motions[0] = data->legs.get_motion();
        motions[1] = data->torso.get_motion();
        motions[2] = data->global.get_motion();
        motions[3] = m_tpScriptAnimation;
    }

    for (const MotionID& motion : motions)
    {
        P.w_u16(motion.idx);
        P.w_u16(motion.slot);
    }

    P.w_u32(anim().GetCurAnim());
    net_Export_Sounds(P);

    const bool custom = HasCustomSyncFlag();
    P.w_bool(custom);
    if (custom)
        P.w_u8(GetCustomSyncFlag());
}

void CBaseMonster::net_Import(NET_Packet& P)
{
    inherited::net_Import(P);
    if (P.r_elapsed() < 10 * sizeof(u16) + 6 * sizeof(float) + sizeof(u32) + 2 * sizeof(u8))
        return;

    const GameGraph::_GRAPH_ID vertex = P.r_u16();
    P.r_u16(); // previous graph vertex
    P.r_float();
    P.r_float();
    if (ai().get_game_graph() && ai().game_graph().valid_vertex_id(vertex))
        ai_location().game_vertex(vertex);

    P.r_float(dir().m_heading.target);
    P.r_float(dir().m_heading.speed_target);
    P.r_float(dir().m_pitch.target);
    P.r_float(dir().m_pitch.speed_target);

    MotionID motions[4];
    for (MotionID& motion : motions)
    {
        motion.idx = P.r_u16();
        motion.slot = P.r_u16();
    }

    const EMotionAnim current_animation = static_cast<EMotionAnim>(P.r_u32());
    net_Import_Sounds(P);
    if (P.r_eof())
        return;
    if (P.r_bool())
    {
        if (P.r_eof())
            return;
        ProcessCustomSyncFlag_CL(P.r_u8());
    }

    SControlAnimationData* data = static_cast<SControlAnimationData*>(control().animation().data());
    IKinematicsAnimated* visual = Visual() ? Visual()->dcast_PKinematicsAnimated() : nullptr;
    if (!g_Alive() || !data || !visual)
        return;

    SAnimationPart* parts[] = { &data->legs, &data->torso, &data->global };
    for (u32 i = 0; i < 4; ++i)
    {
        const MotionID& motion = motions[i];
        if (!motion.valid() || motion.slot >= visual->LL_MotionsSlotCount())
            continue;

        shared_motions definitions = visual->LL_MotionsSlot(motion.slot);
        if (!definitions.motion_defs() || motion.idx >= definitions.motion_defs()->size())
            continue;

        CMotionDef* def = visual->LL_GetMotionDef(motion);
        if (!def)
            continue;

        if (i < 3)
        {
            if (parts[i]->get_motion() == motion)
                continue;
            parts[i]->set_motion(motion);
        }
        else
        {
            if (m_tpScriptAnimation == motion)
                continue;
            m_tpScriptAnimation = motion;
        }

        CBlend* blend = visual->LL_PlayCycle(def->bone_or_part, motion, FALSE,
            def->Accrue(), def->Falloff(), def->Speed(), FALSE, 0, 0, 0);
        if (blend)
            CStepManager::on_animation_start(motion, blend);
    }

    if (current_animation < eAnimCount && anim().GetCurAnim() != current_animation)
    {
        anim().SetCurAnim(current_animation);
        anim().set_override_animation(current_animation);
    }
}

void CBaseMonster::net_Export_Sounds(NET_Packet& P) {
#pragma todo("Hozar 2 Hozar: rewrite this to events")

    R_ASSERT(m_sv_snd_sync_sound != u8(-1));
    P.w_u8(static_cast<u8>(m_sv_snd_sync_flag));

    if (CSE_ALifeMonsterBase::eMonsterSound::monster_sound_no == m_sv_snd_sync_flag) {
        return;
    }

    P.w_u8(m_sv_snd_sync_sound);

    if (CSE_ALifeMonsterBase::eMonsterSound::monster_sound_play_with_delay == m_sv_snd_sync_flag) {
        P.w_u32(m_sv_snd_sync_sound_delay);
    }

    m_sv_snd_sync_sound = 0;
    m_sv_snd_sync_sound_delay = 0;
    m_sv_snd_sync_flag = CSE_ALifeMonsterBase::eMonsterSound::monster_sound_no;
}


void CBaseMonster::net_Import_Sounds(NET_Packet& P) {
    u32 sound_delay = 0;

    CSE_ALifeMonsterBase::eMonsterSound sound_flag = CSE_ALifeMonsterBase::eMonsterSound::monster_sound_no;
    u8 sound_type = 0;

    sound_flag = static_cast<CSE_ALifeMonsterBase::eMonsterSound>(P.r_u8());

    if (sound_flag == CSE_ALifeMonsterBase::eMonsterSound::monster_sound_no) {
        return;
    }

    const bool delayed = sound_flag == CSE_ALifeMonsterBase::eMonsterSound::monster_sound_play_with_delay;
    if ((sound_flag != CSE_ALifeMonsterBase::eMonsterSound::monster_sound_play && !delayed) ||
        P.r_elapsed() < sizeof(u8) + (delayed ? sizeof(u32) : 0))
    {
        P.r_seek(P.r_tell() + P.r_elapsed());
        return;
    }

    P.r_u8(sound_type);
    if (delayed)
        P.r_u32(sound_delay);

    sound().play(sound_type, 0, 0, sound_delay);
}

void CBaseMonster::postprocess_packet(monster_interpolation::net_update_A& N_A) {
    if (NET_A.empty()) {
        N_A.dwTimeStamp = Level().timeServer();
    }
    else {
        N_A.dwTimeStamp = NET_A.back().dwTimeStamp;
    }

    N_A.State.previous_position = N_A.State.position;
    N_A.State.previous_quaternion = N_A.State.quaternion;

    if (Local() && OnClient() || !g_Alive()) {
        return;
    }

    if (!NET_A.empty() && N_A.dwTimeStamp < NET_A.back().dwTimeStamp) {
        return;
    }

    if (!NET_A.empty() && N_A.dwTimeStamp == NET_A.back().dwTimeStamp) {
        NET_A.back() = N_A;
    }
    else {
        VERIFY(_valid(N_A.State.position));
        NET_A.push_back(N_A);
        if (NET_A.size() > 5) {
            NET_A.pop_front();
        }
    }

    if (!NET_A.empty()) {
        m_bInterpolate = true;
    }

    Level().AddObject_To_Objects4CrPr(this);
    CrPr_SetActivated(false);
    CrPr_SetActivationStep(0);
}


void CBaseMonster::PH_B_CrPr() {
    if (IsGameTypeSingle() || !g_Alive()) {
        inherited::PH_B_CrPr();
        return;
    }

    if (CrPr_IsActivated()) {
        return;
    }

    if (CrPr_GetActivationStep() > physics_world()->StepsNum()) {
        return;
    }

    if (g_Alive()) {
        CrPr_SetActivated(true);

        monster_interpolation::InterpData* pIStart = &IStart;
        pIStart->Pos = Position();
        pIStart->Vel = m_pPhysics_support->movement()->GetVelocity();

        pIStart->o_torso.yaw = angle_normalize(movement().m_body.current.yaw);
        pIStart->o_torso.pitch = angle_normalize(movement().m_body.current.pitch);
        pIStart->o_torso.roll = angle_normalize(movement().m_body.current.roll);

        CPHSynchronize* pSyncObj = NULL;
        pSyncObj = PHGetSyncItem(0);

        if (!pSyncObj) {
            return;
        }

        pSyncObj->get_State(LastState);

        if (Local() && OnClient()) {
            PHUnFreeze();
            pSyncObj->set_State(NET_A.back().State);
        }
        else {
            auto N_A = NET_A.back();
            NET_A_Last = N_A;

            if (!N_A.State.enabled) {
                pSyncObj->set_State(N_A.State);
            }
            else {
                PHUnFreeze();
                pSyncObj->set_State(N_A.State);
                Position().set(IStart.Pos);
            }
        }
    }
    else {
        CrPr_SetActivated(true);
        PHUnFreeze();
    }
}

void CBaseMonster::PH_I_CrPr() {
    if (IsGameTypeSingle() || !g_Alive()) {
        inherited::PH_I_CrPr();
        return;
    }

    if (!CrPr_IsActivated()) {
        return;
    }

    if (g_Alive()) {
        CPHSynchronize* pSyncObj = NULL;
        pSyncObj = PHGetSyncItem(0);

        if (!pSyncObj) {
            return;
        }

        pSyncObj->get_State(RecalculatedState);
    }
}

void CBaseMonster::PH_A_CrPr() {
    if (IsGameTypeSingle() || !g_Alive()) {
        inherited::PH_A_CrPr();
        return;
    }

    if (!CrPr_IsActivated()) {
        return;
    }

    if (!g_Alive()) {
        return;
    }

    CPHSynchronize* pSyncObj = NULL;
    pSyncObj = PHGetSyncItem(0);

    if (!pSyncObj) {
        return;
    }

    pSyncObj->get_State(PredictedState);
    pSyncObj->set_State(RecalculatedState);

    if (!m_bInterpolate) {
        return;
    }

    CalculateInterpolationParams();
}

void CBaseMonster::CalculateInterpolationParams()
{
    monster_interpolation::InterpData* pIStart = &IStart;
    monster_interpolation::InterpData* pIEnd = &IEnd;

    pIEnd->Pos = PredictedState.position;
    pIEnd->Vel = PredictedState.linear_vel;
    pIEnd->o_torso = NET_A_Last.o_torso;

    Fvector SP0, SP1, SP2, SP3;
    Fvector HP0, HP1, HP2, HP3;

    SP0 = pIStart->Pos;
    HP0 = pIStart->Pos;

    if (m_bInInterpolation) {
        u32 CurTime = Level().timeServer();
        float factor = float(CurTime - m_dwIStartTime) / (m_dwIEndTime - m_dwIStartTime);
        if (factor > 1.0f) factor = 1.0f;

        float c = factor;
        for (u32 k = 0; k < 3; k++) {
            SP0[k] = c * (c * (c * SCoeff[k][0] + SCoeff[k][1]) + SCoeff[k][2]) + SCoeff[k][3];
            SP1[k] = (c * c * SCoeff[k][0] * 3 + c * SCoeff[k][1] * 2 + SCoeff[k][2]) / 3;

            HP0[k] = c * (c * (c * HCoeff[k][0] + HCoeff[k][1]) + HCoeff[k][2]) + HCoeff[k][3];
            HP1[k] = (c * c * HCoeff[k][0] * 3 + c * HCoeff[k][1] * 2 + HCoeff[k][2]) / 3;
        };

        SP1.add(SP0);
    }
    else {
        if (LastState.linear_vel.x == 0 && LastState.linear_vel.y == 0 && LastState.linear_vel.z == 0) {
            HP1.sub(RecalculatedState.position, RecalculatedState.previous_position);
        }
        else {
            HP1.sub(LastState.position, LastState.previous_position);
        }
        HP1.mul(1.0f / fixed_step);
        SP1.add(HP1, SP0);
    }

    HP2.sub(PredictedState.position, PredictedState.previous_position);
    HP2.mul(1.0f / fixed_step);
    SP2.sub(PredictedState.position, HP2);

    SP3.set(PredictedState.position);
    HP3.set(PredictedState.position);

    Fvector TotalPath;
    TotalPath.sub(SP3, SP0);
    float TotalLen = TotalPath.magnitude();

    SPHNetState State0 = (NET_A.back()).State;
    SPHNetState State1 = PredictedState;

    float lV0 = State0.linear_vel.magnitude();
    float lV1 = State1.linear_vel.magnitude();

    u32 ConstTime = u32((fixed_step - physics_world()->FrameTime()) * 1000) + Level().GetInterpolationSteps() * u32(fixed_step * 1000);

    m_dwIStartTime = m_dwILastUpdateTime;
    m_dwIEndTime = m_dwIStartTime + ConstTime;

    Fvector V0, V1;
    V0.set(HP1);
    V1.set(HP2);
    lV0 = V0.magnitude();
    lV1 = V1.magnitude();

    if (TotalLen != 0) {
        if (V0.x != 0 || V0.y != 0 || V0.z != 0) {
            if (lV0 > TotalLen / 3) {
                HP1.normalize();
                HP1.normalize();
                HP1.mul(TotalLen / 3);
                SP1.add(HP1, SP0);
            }
        }

        if (V1.x != 0 || V1.y != 0 || V1.z != 0) {
            if (lV1 > TotalLen / 3) {
                HP2.normalize();
                HP2.mul(TotalLen / 3);
                SP2.sub(SP3, HP2);
            }
        }
    }

    for (u32 i = 0; i < 3; i++) {
        SCoeff[i][0] = SP3[i] - 3 * SP2[i] + 3 * SP1[i] - SP0[i];
        SCoeff[i][1] = 3 * SP2[i] - 6 * SP1[i] + 3 * SP0[i];
        SCoeff[i][2] = 3 * SP1[i] - 3 * SP0[i];
        SCoeff[i][3] = SP0[i];

        HCoeff[i][0] = 2 * HP0[i] - 2 * HP3[i] + HP1[i] + HP2[i];
        HCoeff[i][1] = -3 * HP0[i] + 3 * HP3[i] - 2 * HP1[i] - HP2[i];
        HCoeff[i][2] = HP1[i];
        HCoeff[i][3] = HP0[i];
    };

    m_bInInterpolation = true;
    if (m_pPhysicsShell) {
        m_pPhysicsShell->NetInterpolationModeON();
    }
}

void CBaseMonster::make_Interpolation() {
    m_dwILastUpdateTime = Level().timeServer();

    if (g_Alive() && m_bInInterpolation) {
        u32 CurTime = m_dwILastUpdateTime;

        if (CurTime >= m_dwIEndTime) {
            m_bInInterpolation = false;

            CPHSynchronize* pSyncObj = NULL;
            pSyncObj = PHGetSyncItem(0);
            if (!pSyncObj) return;
            pSyncObj->set_State(PredictedState);
            VERIFY2(_valid(renderable.xform), *cName());
        }
        else
        {
            float factor = 0.0f;

            if (m_dwIEndTime != m_dwIStartTime)
                factor = float(CurTime - m_dwIStartTime) / (m_dwIEndTime - m_dwIStartTime);

            clamp(factor, 0.f, 1.0f);

            Fvector NewPos = IStart.Pos;
            NewPos.lerp(IStart.Pos, IEnd.Pos, factor);

            VERIFY2(_valid(renderable.xform), *cName());

            float f_yaw = angle_lerp(IStart.o_torso.yaw, IEnd.o_torso.yaw, factor);
            float f_pitch = angle_lerp(IStart.o_torso.pitch, IEnd.o_torso.pitch, factor);

            XFORM().rotateY(f_yaw);

            Fmatrix M;
            M.setHPB(0.0f, -f_pitch, 0.0f);
            XFORM().mulB_43(M);

            movement().m_body.current.pitch = f_pitch;
            movement().m_body.current.yaw = f_yaw;

            for (u32 k = 0; k < 3; k++) {
                IPosL[k] = NewPos[k];
                IPosS[k] = factor * (factor * (factor * SCoeff[k][0] + SCoeff[k][1]) + SCoeff[k][2]) + SCoeff[k][3];
                IPosH[k] = factor * (factor * (factor * HCoeff[k][0] + HCoeff[k][1]) + HCoeff[k][2]) + HCoeff[k][3];
            };

            Fvector SpeedVector, ResPosition;
            switch (g_cl_InterpolationType) {
                case 0:
                {
                    ResPosition.set(IPosL);
                    SpeedVector.sub(IEnd.Pos, IStart.Pos);
                    SpeedVector.div(float(m_dwIEndTime - m_dwIStartTime) / 1000.0f);
                }break;
                case 1:
                {
                    for (int k = 0; k < 3; k++)
                        SpeedVector[k] = (factor * factor * SCoeff[k][0] * 3 + factor * SCoeff[k][1] * 2 + SCoeff[k][2]) / 3; //     3       !!!!

                    ResPosition.set(IPosS);
                }break;
                case 2:
                {
                    for (int k = 0; k < 3; k++)
                        SpeedVector[k] = (factor * factor * HCoeff[k][0] * 3 + factor * HCoeff[k][1] * 2 + HCoeff[k][2]);

                    ResPosition.set(IPosH);
                }break;
                default:
                R_ASSERT2(0, "Unknown interpolation curve type!");
                break;
            }
            Position().set(ResPosition);
            character_physics_support()->movement()->SetPosition(ResPosition); // we need it ?
            character_physics_support()->movement()->SetVelocity(SpeedVector);
        }
    }
    else {
        m_bInInterpolation = false;
    }
}