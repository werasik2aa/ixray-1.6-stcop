#include "StdAfx.h"
#include "ActorMP.h"
#include "ActorCondition.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "holder_custom.h"
#include "Vehicles/Car/Car.h"
#include "Inventory.h"
#include "eatable_item.h"
#include "Level.h"
#include "game_cl_base.h"
#include "../xrEngine/CameraBase.h"
#include "../xrEngine/CameraManager.h"
#include "../xrPhysics/IPHWorld.h"

const float CActorMP::cam_inert_value = 0.7f;

CActorMP::CActorMP() : prev_cam_inert_value(psCamInert)
{
    mstate_wishful = 0;
    mstate_old = 0;
    mstate_real = 0;
    NET_SavedAccel.set(0.f, 0.f, 0.f);
    NET_Time = 0;
    m_u16NumBones = 0;
    CrPr_SetActivated(false);
    CrPr_SetActivationStep(0);
}

bool CActorMP::net_Relevant()
{
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity())
        return inherited::net_Relevant();

    return OnServer();
}

void CActorMP::UpdateCL()
{
    // IX-Ray creates CActorMP for the local player and for classic MP as well.
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity() ||
        this == Level().CurrentViewEntity())
    {
        inherited::UpdateCL();
        return;
    }

    PROF_EVENT("CActorMP::UpdateCL");
    const float frame_delta = Device.fTimeDelta;

    inventory().Update();
    CEntityAlive::UpdateCL();

    if (character_physics_support())
        character_physics_support()->in_UpdateCL();

    if (m_holder)
    {
        CCar* car = m_holder->cast_car();
        if (!car || car->ViewActor() == this)
            m_holder->UpdateEx(currentFOV());
    }

    if (g_Alive() && !m_holder && getEnabled() && Ready() && !NET.empty())
    {
        auto& from = NET.front();
        auto& to = NET.back();
        const u32 duration = to.dwTimeStamp - from.dwTimeStamp;
        const float factor = duration ? clampr(float(Device.dwTimeGlobal - NET_Time) / float(duration), 0.f, 1.f) : 1.f;
        NET_Last.lerp(from, to, factor);
        Position() = NET_Last.p_pos;
        unaffected_r_torso = NET_Last.o_torso;
        mstate_real = NET.back().mstate;
        g_sv_Orientate(mstate_real, frame_delta);
        g_Orientate(mstate_real, frame_delta);
        UpdateAnimation();
        if (character_physics_support() && character_physics_support()->movement() &&
            character_physics_support()->movement()->CharacterExist())
        {
            set_state_box(mstate_real);
            character_physics_support()->movement()->SetPosition(Position());
        }
        spatial_move();
        mstate_old = mstate_real;
    }

    if (!m_holder && character_physics_support() && !character_physics_support()->IsRemoved())
        setVisible(true);

    m_snd_noise -= 0.3f * frame_delta;

    if (g_Alive())
    {
        CStepManager::update(false);
        if (character_physics_support() && character_physics_support()->movement())
            character_physics_support()->movement()->update_last_material();
    }
}

void CActorMP::shedule_Update(u32 time_delta)
{
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity() ||
        this == Level().CurrentViewEntity())
    {
        inherited::shedule_Update(time_delta);
        return;
    }

    setSVU(OnServer());
    if (OnServer())
        CEntityAlive::shedule_Update(time_delta);
    else
        CEntity::shedule_Update(time_delta);

    if (character_physics_support())
        character_physics_support()->in_shedule_Update(time_delta);
}

void CActorMP::IR_OnKeyboardHold(int dik)
{
    if (this == Level().CurrentControlEntity())
        inherited::IR_OnKeyboardHold(dik);
}

void CActorMP::IR_OnMouseMove(int dx, int dy)
{
    if (this == Level().CurrentControlEntity())
        inherited::IR_OnMouseMove(dx, dy);
}

void CActorMP::IR_OnMouseWheel(int direction)
{
    if (this == Level().CurrentControlEntity())
        inherited::IR_OnMouseWheel(direction);
}

void CActorMP::StopAnyMove()
{
    if (this == Level().CurrentControlEntity())
    {
        inherited::StopAnyMove();
        return;
    }

    mstate_wishful &= ~mcAnyMove;
    mstate_real &= ~mcAnyMove;
}

void CActorMP::Hit(SHit* hit)
{
    // Remote co-op proxies receive authoritative health in CActor::net_Import.
    if (IsGameTypeSingle() && OnClient() && this != Level().CurrentControlEntity())
        return;

    inherited::Hit(hit);
}

void CActorMP::OnEvent(NET_Packet &P, u16 type)
{
    if (type == GEG_PLAYER_USE_BOOSTER)
    {
        use_booster(P);
        return;
    }
    inherited::OnEvent(P,type);
}

void CActorMP::Die(CObject *killer)
{
    if (!IsGameTypeSingle() || this != Level().CurrentControlEntity())
        conditions().SetHealth(0.f);
    inherited::Die(killer);
}

void CActorMP::use_booster(NET_Packet &packet)
{
    if (OnServer())
        return;

    ALife::_OBJECT_ID tmp_booster_id;
    tmp_booster_id = packet.r_object_id();
    CObject* tmp_booster = Level().Objects.net_Find(tmp_booster_id);
    VERIFY2(tmp_booster, "using unknown or deleted booster");
    if (!tmp_booster)
    {
        Msg("! ERROR: trying to use unkown booster object, ID = %d", tmp_booster_id);
        return;
    }

    CEatableItem* tmp_eatable = tmp_booster->cast_eatable_item();
    VERIFY2(tmp_eatable, "using not eatable object");
    if (!tmp_eatable)
    {
        Msg("! ERROR: trying to use not eatable object, ID = %d", tmp_booster_id);
        return;
    }
    tmp_eatable->UseBy(this);
}

void CActorMP::On_SetEntity()
{
    prev_cam_inert_value = psCamInert;
    if (!IsGameTypeSingle() && this != Level().CurrentControlEntity())
    {
        psCamInert = cam_inert_value;
    }
    inherited::On_SetEntity();
}

void CActorMP::On_LostEntity()
{
    if (!IsGameTypeSingle())
        psCamInert = prev_cam_inert_value;
}

void CActorMP::PH_B_CrPr()
{
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity() || this == Level().CurrentViewEntity())
    {
        inherited::PH_B_CrPr();
        return;
    }

    if (CrPr_IsActivated() || CrPr_GetActivationStep() > physics_world()->StepsNum() || g_Alive())
        return;
    if (m_u16NumBones != m_States.size() || m_u16NumBones != PHGetSyncItemsNumber() || m_States.empty())
        return;

    CrPr_SetActivated(true);
    PHUnFreeze();
}

void CActorMP::PH_I_CrPr()
{
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity() || this == Level().CurrentViewEntity())
    {
        inherited::PH_I_CrPr();
        return;
    }

    if (!CrPr_IsActivated())
        return;

    if (m_u16NumBones == m_States.size() && m_u16NumBones == PHGetSyncItemsNumber())
    {
        for (u16 i = 0; i < m_u16NumBones; ++i)
        {
            SPHNetState state;
            SPHNetState& mstate = m_States[i];
            CPHSynchronize* pSyncObj = PHGetSyncItem(i);
            R_ASSERT2(pSyncObj, make_string<const char*>("PHGetSyncItem returned NULL for bone %d", i));
            pSyncObj->get_State(state);
            state.position = mstate.position;
            state.previous_position = mstate.previous_position;
            state.quaternion = mstate.quaternion;
            state.previous_quaternion = mstate.previous_quaternion;
            state.linear_vel = mstate.linear_vel;
            state.enabled = mstate.enabled;
            pSyncObj->set_State(state);
        }
    }
}

void CActorMP::PH_A_CrPr()
{
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity() || this == Level().CurrentViewEntity())
    {
        inherited::PH_A_CrPr();
        return;
    }

    if (CrPr_IsActivated())
        m_States.clear();
}
