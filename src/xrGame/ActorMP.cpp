#include "StdAfx.h"
#include "ActorMP.h"
#include "ActorCondition.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "holder_custom.h"
#include "Inventory.h"
#include "eatable_item.h"
#include "Level.h"
#include "game_cl_base.h"
#include "../xrEngine/CameraBase.h"
#include "../xrEngine/CameraManager.h"

const float CActorMP::cam_inert_value = 0.7f;

CActorMP::CActorMP() : prev_cam_inert_value(psCamInert)
{
}

void CActorMP::UpdateCL()
{
    // Keep the original local player, spectator camera, and arena behavior.
    if (!IsGameTypeSingle() || this == Level().CurrentControlEntity() ||
        this == Level().CurrentViewEntity())
    {
        inherited::UpdateCL();
        return;
    }

    inventory().Update();
    CEntityAlive::UpdateCL();

    if (character_physics_support())
        character_physics_support()->in_UpdateCL();

    if (m_holder)
        m_holder->UpdateEx(currentFOV());

    if (g_Alive() && !m_holder && getEnabled() && Ready() && !NET.empty())
    {
        // Render one update interval behind the newest network timestamp.
        const int rate = OnServer() ? psNET_ClientUpdate : psNET_ServerUpdate;
        const u32 time = Level().timeServer() - 1000 / _max(rate, 1);

        while (NET.size() > 2 && s32(time - NET[1].dwTimeStamp) >= 0)
            NET.pop_front();

        NET_Last = NET.front();
        if (NET.size() >= 2)
        {
            const net_update& next = NET[1];
            const u32 span = next.dwTimeStamp - NET_Last.dwTimeStamp;
            const float factor = span ? clampr(float(s32(time - NET_Last.dwTimeStamp)) / float(span), 0.f, 1.f) : 1.f;
            NET_Last.p_pos.lerp(NET.front().p_pos, next.p_pos, factor);
            NET_Last.o_model = angle_lerp(NET_Last.o_model, next.o_model, factor);
            NET_Last.o_torso.yaw = angle_lerp(NET_Last.o_torso.yaw, next.o_torso.yaw, factor);
            NET_Last.o_torso.pitch = angle_lerp(NET_Last.o_torso.pitch, next.o_torso.pitch, factor);
            NET_Last.o_torso.roll = angle_lerp(NET_Last.o_torso.roll, next.o_torso.roll, factor);
            if (factor >= 0.5f)
                NET_Last.mstate = next.mstate;
        }

        Position() = NET_Last.p_pos;
        unaffected_r_torso = NET_Last.o_torso;
        mstate_real = NET_Last.mstate;
        g_sv_Orientate(mstate_real, Device.fTimeDelta);
        g_Orientate(mstate_real, Device.fTimeDelta);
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

    m_snd_noise -= 0.3f * Device.fTimeDelta;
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
    //m_i_am_dead				= true;
    //conditions().health()	= 0.f;
    if (!IsGameTypeSingle())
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
