#include "StdAfx.h"
#include "controller_psy_hit.h"
#include "../basemonster/base_monster.h"
#include "controller.h"
#include "../control_animation_base.h"
#include "../control_direction_base.h"
#include "../control_movement_base.h"
#include "../../../Level.h"
#include "../../../Actor.h"
#include "../../../ActorEffector.h"
#include "../../../../xrEngine/CameraBase.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../level_debug.h"
#include "../../../ActorCondition.h"
#include "../../../HUDManager.h"
#include "../../../Inventory.h"
#include "../../../Weapon.h"
#include "../../../WeaponKnife.h"
#include "../../../ui/UIGameCustom.h"
#include "../../../visual_memory_manager.h"
#include "../../../memory_manager.h"

bool CControllerPsyHit::EnableSuicide = false;

void CControllerPsyHit::load(const char* section)
{
    m_min_tube_dist = pSettings->read_if_exists<float>(section, "tube_condition_min_distance", 10.0f);

    static bool SuicideEnabledStatus = false;

    if (!SuicideEnabledStatus)
    {
        EnableSuicide = EngineExternal()[EEngineExternalGame::EnableSuicideByController];
        SuicideEnabledStatus = true;
    }

    if (EnableSuicide)
    {
        FeelParams.MinDist = pSettings->read_if_exists<float>("gunslinger_base", "controller_min_feel_dist", 10.0f);
        FeelParams.MaxDist = pSettings->read_if_exists<float>("gunslinger_base", "controller_max_feel_dist", 30.0f);
        ControllerPsyBlockedTime = pSettings->read_if_exists<float>("gunslinger_base", "controller_psyblocked_time", 5.0f);
        ControllerTime = pSettings->read_if_exists<float>("gunslinger_base", "controller_time", 3.0f);
        ControllerQueueStopProb = pSettings->read_if_exists<float>("gunslinger_base", "controller_queue_stop_prob", 0.95f);

        PsiUnBlockParams.MinDist = pSettings->read_if_exists<float>("gunslinger_base", "controller_psi_unblock_mindist", 7.0f);
        PsiUnBlockParams.MaxDist = pSettings->read_if_exists<float>("gunslinger_base", "controller_psi_unblock_maxdist", 60.0f);
        PsiUnBlockParams.MinDistProb = pSettings->read_if_exists<float>("gunslinger_base", "controller_psi_unblock_mindist_prob", 0.95f);
        PsiUnBlockParams.MaxDistProb = pSettings->read_if_exists<float>("gunslinger_base", "controller_psi_unblock_maxdist_prob", 0.1f);
    }
}

void CControllerPsyHit::reinit()
{
    inherited::reinit();

    IKinematicsAnimated* skel = m_object->Visual()->dcast_PKinematicsAnimated();
    m_stage[0] = skel->ID_Cycle_Safe("psy_attack_0");
    VERIFY(m_stage[0]);
    m_stage[1] = skel->ID_Cycle_Safe("psy_attack_1");
    VERIFY(m_stage[1]);
    m_stage[2] = skel->ID_Cycle_Safe("psy_attack_2");
    VERIFY(m_stage[2]);
    m_stage[3] = skel->ID_Cycle_Safe("psy_attack_3");
    VERIFY(m_stage[3]);
    m_current_index = 0;

    m_time_last_tube = 0;
    m_current_actor_id = ALife::INVALID_OBJECT_ID;
    m_blocked = false;
}


bool CControllerPsyHit::tube_ready() const
{
    u32 tube_condition_min_delay = 5000;
    if (CController* controller = smart_cast<CController*>(m_object))
    {
        tube_condition_min_delay = controller->m_tube_condition_min_delay;
    }

    return m_time_last_tube + tube_condition_min_delay < time();
}


CActor* CControllerPsyHit::target_actor() const
{
    if (m_current_actor_id == ALife::INVALID_OBJECT_ID)
        return nullptr;
    CObject* object = Level().Objects.net_Find(m_current_actor_id);
    return object && !object->getDestroy() ? object->cast_actor() : nullptr;
}

void CControllerPsyHit::UpdatePsiBlockFailedState(CController* monster_controller, CActor* Actor)
{
    float dist = Actor->DistToSelectedContr(monster_controller);

    float prob = 0.0f;

    if (dist <= PsiUnBlockParams.MinDist)
    {
        prob = PsiUnBlockParams.MinDistProb;
    }
    else if (dist >= PsiUnBlockParams.MaxDist)
    {
        prob = PsiUnBlockParams.MaxDistProb;
    }
    else
    {
        prob = 1.0f - (dist - PsiUnBlockParams.MinDist) / (PsiUnBlockParams.MaxDist - PsiUnBlockParams.MinDist);
        prob = prob * (PsiUnBlockParams.MaxDistProb - PsiUnBlockParams.MaxDistProb) + PsiUnBlockParams.MaxDistProb;
    }

    Actor->PsiBlockFailed = Random.randF(0.0f, 1.0f) < prob;
}

void CControllerPsyHit::OnPsyHitActivate(CController* monster_controller, CActor* Actor)
{
    if (!Actor)
    {
        return;
    }

    if (Actor->ControlledTimeRemains == 0)
    {
        UpdatePsiBlockFailedState(monster_controller, Actor);
        Actor->ChangeInputRotateAngle();
    }

    Actor->ControllerPreparingStartTime = Device.dwTimeGlobal;

    if (Actor->m_bIsControllerPsiAttackPrepare)
    {
        luabind::functor<void> funct;
        if (ai().script_engine().functor(Actor->m_sControllerPsiAttackPrepare, funct, true))
        {
            funct("", monster_controller->ID());
        }
    }

    if ((!Actor->IsPsiBlocked() || Actor->PsiBlockFailed) && Actor->ControlledTimeRemains > 0)
    {
        Actor->ControlledTimeRemains = Actor->ControllerPrepareTime;
    }
}

bool CControllerPsyHit::TryFeelActor(CActor* Actor)
{
    if (!Actor || !Actor->g_Alive())
    {
        return false;
    }

    float Dist = m_object->Position().distance_to(Actor->Position());

    if (Dist <= FeelParams.MinDist)
    {
        return true;
    }
    else if (Dist >= FeelParams.MaxDist)
    {
        return false;
    }

    return ((Dist - FeelParams.MinDist) / (FeelParams.MaxDist - FeelParams.MinDist)) > Random.randF(0.0f, 1.0f);
}


bool CControllerPsyHit::check_start_conditions()
{
    if (!OnServer() || is_active())
        return false;

    m_current_actor_id = ALife::INVALID_OBJECT_ID;
    CEntityAlive* enemy = const_cast<CEntityAlive*>(m_object->EnemyMan.get_enemy());
    CActor* actor = enemy ? enemy->cast_actor() : nullptr;
    if (!actor || actor->getDestroy() || !actor->g_Alive() ||
        actor->input_external_handler_installed() || m_man->is_captured_pure())
        return false;

    const bool local = !g_dedicated_server && actor == Level().CurrentControlEntity();
    if (local && actor->Cameras().GetCamEffector(eCEControllerPsyHit))
        return false;

    if (!see_enemy(actor) || !tube_ready())
        return false;

    if (m_object->Position().distance_to(actor->Position()) < m_min_tube_dist &&
        !(local && EnableSuicide && actor->inventory().ActiveItem()))
        return false;

    m_current_actor_id = actor->ID();
    return true;
}


void CControllerPsyHit::activate()
{
    CActor* actor = target_actor();
    if (!OnServer() || !actor || !actor->g_Alive())
        return;

    m_man->capture_pure(this);
    m_man->subscribe(this, ControlCom::eventAnimationEnd);
    m_man->path_stop(this);
    m_man->move_stop(this);

    SControlDirectionData* ctrl_dir = static_cast<SControlDirectionData*>(m_man->data(this, ControlCom::eControlDir));
    VERIFY(ctrl_dir);
    if (!ctrl_dir)
        return;

    ctrl_dir->heading.target_speed = 3.f;
    ctrl_dir->heading.target_angle = m_man->direction().angle_to_target(actor->Position());

    m_current_index = 0;
    play_anim();
    m_blocked = false;

    CController* controller = static_cast<CController*>(m_object);
    controller->SendPsyState(actor, CController::ePsyPrepare);

    // Gunslinger input/HUD and script callbacks only have a local implementation.
    if (EnableSuicide && !g_dedicated_server && actor == Level().CurrentControlEntity())
        OnPsyHitActivate(controller, actor);
}


void CControllerPsyHit::deactivate()
{
    stop();
    m_man->release_pure(this);
    m_man->unsubscribe(this, ControlCom::eventAnimationEnd);
}

void CControllerPsyHit::on_event(ControlCom::EEventType type, ControlCom::IEventData* data)
{
    if (type == ControlCom::eventAnimationEnd)
    {
        if (m_current_index < 3)
        {
            m_current_index++;
            play_anim();

            switch (m_current_index)
            {
                case 1:
                    death_glide_start();
                    break;
                case 2:
                    hit();
                    break;
                case 3:
                    death_glide_end();
                    break;
            }
        }
        else
        {
            m_man->deactivate(this);
            return;
        }
    }
}

void CControllerPsyHit::play_anim()
{
    SControlAnimationData* ctrl_anim = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation);
    VERIFY(ctrl_anim);
    if (ctrl_anim == nullptr)
    {
        return;
    }
    ctrl_anim->global.set_motion(m_stage[m_current_index]);
    ctrl_anim->global.actual = false;
}

bool CControllerPsyHit::see_enemy(CActor* pA)
{
    return m_object->memory().visual().visible_now(pA);
}


bool CControllerPsyHit::check_conditions_final()
{
    CActor* actor = target_actor();
    if (!OnServer() || !m_object->g_Alive() || !actor || !actor->g_Alive() ||
        actor->input_external_handler_installed() || !m_object->EnemyMan.is_enemy(actor))
        return false;

    const bool local = !g_dedicated_server && actor == Level().CurrentControlEntity();
    if (m_object->Position().distance_to_xz(actor->Position()) < m_min_tube_dist - 2 &&
        !(local && EnableSuicide && actor->inventory().ActiveItem()))
        return false;

    return see_enemy(actor);
}

bool CControllerPsyHit::PsiEffects(CController* monster_controller, CActor* Actor)
{
    bool PsiBlocked = Actor->IsPsiBlocked() && !Actor->PsiBlockFailed;
    bool NotSeen = !see_enemy(Actor) && !TryFeelActor(Actor);

    if ((PsiBlocked || NotSeen) && !Actor->SuicideNow && !Actor->IsSuicideInreversible())
    {
        Actor->PlanningSuicide = false;
        Actor->SuicideNow = false;
        Actor->SetHandsJitterTime(floor(ControllerPsyBlockedTime * 1000.0f));
        return NotSeen;
    }

    Actor->ControlledTimeRemains = floor(ControllerTime * 1000.0f);

    CHudItem* SuicideItem = Actor->inventory().ActiveItem() ? Actor->inventory().ActiveItem()->cast_hud_item() : nullptr;

    if (Actor->GetDevice() || SuicideItem && !Actor->CanUseItemForSuicide(SuicideItem))
    {
        Actor->PlanningSuicide = Actor->CanUseItemForSuicide(SuicideItem);
        Actor->SuicideNow = false;
        return !SuicideItem || (!(SuicideItem->GetState() == CHUDState::eHidden || SuicideItem->GetState() == CHUDState::eHiding));
    }

    if (!SuicideItem)
    {
        if (Actor->CanUseItemForSuicide(Actor->inventory().ItemFromSlot(KNIFE_SLOT) ? Actor->inventory().ItemFromSlot(KNIFE_SLOT)->cast_hud_item() : nullptr))
        {
            Actor->PlanningSuicide = true;
            return true;
        }
        else
        {
            Actor->PlanningSuicide = false;
            return false;
        }
    }

    CWeaponKnife* SuicideKnife = SuicideItem ? SuicideItem->cast_weapon_knife() : nullptr;

    if (SuicideKnife)
    {
        Actor->ControlledTimeRemains = floor((SuicideKnife->HudDesc().ControllerTime > 0.0f ? SuicideKnife->HudDesc().ControllerTime : (Actor->ControlledTimeRemains / 1000.0f)) * 1000.0f);
        Actor->PlanningSuicide = true;

        if (!Actor->SuicideNow && SuicideKnife->GetNextState() != CWeapon::eSuicide && SuicideKnife->GetNextState() != CWeapon::eFire && SuicideKnife->GetNextState() != CWeapon::eFire2)
        {
            SuicideKnife->SwitchState(CWeapon::eSuicide);
            Actor->SuicideNow = true;
        }

        return true;
    }

    CWeapon* SuicideWeapon = SuicideItem->cast_weapon();

    if (SuicideWeapon && SuicideWeapon->IsGrenadeMode())
    {
        bool CanSwitchGL = SuicideWeapon->ControllerCanSwitchGL;
        bool CanShootGL = SuicideWeapon->ControllerCanShootGL;
        if (CanShootGL && SuicideWeapon->GetCurrentElapsed(true) > 0 && SuicideWeapon->ControllerShootGLMinDist < m_object->Position().distance_to(Actor->Position()))
        {
        }
        else if (CanSwitchGL && SuicideWeapon->GetAmmoElapsed() + SuicideWeapon->GetAmmoChamberElapsed() > 0 && !SuicideWeapon->IsMisfire())
        {
            SuicideWeapon->SwitchState(CWeapon::eSwitch);
            Actor->PlanningSuicide = true;
            Actor->SuicideNow = false;
            return true;
        }
        else
        {
            Actor->g_PerformDrop();
            return true;
        }
    }
    else if (SuicideWeapon && (SuicideWeapon->cast_weapon_rg6() || SuicideWeapon->cast_weapon_rpg7()))
    {
        if (SuicideWeapon->ControllerShootExplMinDist > m_object->Position().distance_to(Actor->Position()))
        {
            Actor->g_PerformDrop();
            return true;
        }
    }

    Actor->PlanningSuicide = false;
    Actor->SuicideNow = false;

    if (SuicideWeapon)
    {
        if (SuicideWeapon->SuicideByAnimation)
        {
            Actor->SuicideNow = SuicideWeapon->GetNextState() == CWeapon::eSuicide || (Actor->LastShotDoneTime > 0);
            if (!Actor->SuicideNow)
            {
                SuicideWeapon->SwitchState(CWeapon::eSuicide);
                Actor->SuicideNow = true;
            }

            if (Actor->SuicideNow)
            {
                Actor->ControlledTimeRemains = floor((SuicideWeapon->HudDesc().ControllerTime > 0.0f ? SuicideWeapon->HudDesc().ControllerTime : (Actor->ControlledTimeRemains / 1000.0f)) * 1000.0f);
            }

            Actor->PlanningSuicide = true;
        }
        else
        {
            if (SuicideWeapon->CanStartAction(Actor))
            {
                Actor->SuicideNow = true;
                Actor->ControlledTimeRemains = floor((SuicideWeapon->HudDesc().ControllerTime > 0.0f ? SuicideWeapon->HudDesc().ControllerTime : (Actor->ControlledTimeRemains / 1000.0f)) * 1000.0f);
            }
            Actor->PlanningSuicide = true;
        }

        if (SuicideWeapon->IsWorking())
        {
            if (ControllerQueueStopProb >= ::Random.randF(0.0f, 1.0f))
            {
                SuicideWeapon->StopShooting();
            }
        }
    }

    return true;
}

bool CControllerPsyHit::PsiStart(CController* monster_controller, CActor* Actor)
{
    if (!Actor)
    {
        return false;
    }

    bool result = PsiEffects(monster_controller, Actor);

    if (!Actor->inventory_disabled())
    {
        CurrentGameUI()->HideShownDialogs();
        Actor->set_inventory_disabled(true);
        Actor->set_pda_disabled(true);
        Actor->set_use_disabled(true);

        if (!Level().is_block_action(kWPN_1))
        {
            Level().block_action(kWPN_1);
        }

        if (!Level().is_block_action(kWPN_2))
        {
            Level().block_action(kWPN_2);
        }

        if (!Level().is_block_action(kWPN_3))
        {
            Level().block_action(kWPN_3);
        }

        if (!Level().is_block_action(kWPN_4))
        {
            Level().block_action(kWPN_4);
        }

        if (!Level().is_block_action(kWPN_5))
        {
            Level().block_action(kWPN_5);
        }

        if (!Level().is_block_action(kWPN_6))
        {
            Level().block_action(kWPN_6);
        }

        if (!Level().is_block_action(kWPN_7))
        {
            Level().block_action(kWPN_7);
        }

        if (!Level().is_block_action(kDROP))
        {
            Level().block_action(kDROP);
        }

        if (!Level().is_block_action(kUSE))
        {
            Level().block_action(kUSE);
        }

        if (!Level().is_block_action(kQUICK_USE_1))
        {
            Level().block_action(kQUICK_USE_1);
        }

        if (!Level().is_block_action(kQUICK_USE_2))
        {
            Level().block_action(kQUICK_USE_2);
        }

        if (!Level().is_block_action(kQUICK_USE_3))
        {
            Level().block_action(kQUICK_USE_3);
        }

        if (!Level().is_block_action(kQUICK_USE_4))
        {
            Level().block_action(kQUICK_USE_4);
        }

        if (!Level().is_block_action(kUSE_BANDAGE))
        {
            Level().block_action(kUSE_BANDAGE);
        }

        if (!Level().is_block_action(kUSE_MEDKIT))
        {
            Level().block_action(kUSE_MEDKIT);
        }

        if (!Level().is_block_action(kINVENTORY))
        {
            Level().block_action(kINVENTORY);
        }

        if (!Level().is_block_action(kACTIVE_JOBS))
        {
            Level().block_action(kACTIVE_JOBS);
        }

        if (!Level().is_block_action(kMAP))
        {
            Level().block_action(kMAP);
        }

        if (!Level().is_block_action(kCONTACTS))
        {
            Level().block_action(kCONTACTS);
        }

        if (!Level().is_block_action(kQUICK_BOLT))
        {
            Level().block_action(kQUICK_BOLT);
        }

        if (!Level().is_block_action(kQUICK_GRENADE))
        {
            Level().block_action(kQUICK_GRENADE);
        }
    }

    if (result)
    {
        bool Found = false;
        for (const auto& Contr : Actor->ActiveControllers)
        {
            if (Contr == monster_controller)
            {
                Found = true;
                break;
            }
        }

        if (!Found)
        {
            Actor->AddActiveController(monster_controller);
        }

        if ((Actor->PlanningSuicide || Actor->SuicideNow) && Actor->m_bIsControllerSuicideAttack)
        {
            luabind::functor<void> funct;
            if (ai().script_engine().functor(Actor->m_sControllerSuicideAttack, funct, true))
            {
                funct("", monster_controller->ID());
            }
        }
    }
    else
    {
        if (Actor->m_bIsControllerStdAttack)
        {
            luabind::functor<void> funct;
            if (ai().script_engine().functor(Actor->m_sControllerStdAttack, funct, true))
            {
                funct("", monster_controller->ID());
            }
        }
    }

    return result;
}


void CControllerPsyHit::death_glide_start()
{
    CActor* actor = target_actor();
    CController* controller = static_cast<CController*>(m_object);
    if (!check_conditions_final() ||
        (EnableSuicide && !g_dedicated_server && actor == Level().CurrentControlEntity() && PsiStart(controller, actor)))
    {
        m_man->deactivate(this);
        return;
    }

    // The host owns the gameplay lock even for a remote actor. Only the local
    // owner applies camera movement, UI and sound from the effect event.
    controller->CControlledActor::install(actor);
    controller->CControlledActor::dont_need_turn();

    NET_Packet P;
    actor->u_EventGen(P, GEG_PLAYER_WEAPON_HIDE_STATE, actor->ID());
    P.w_u16(INV_STATE_BLOCK_ALL);
    P.w_bool(true);
    actor->u_EventSend(P);
    m_blocked = true;

    controller->SendPsyState(actor, CController::ePsyPull);

    SControlDirectionData* ctrl_dir = static_cast<SControlDirectionData*>(m_man->data(this, ControlCom::eControlDir));
    VERIFY(ctrl_dir);
    if (!ctrl_dir)
        return;
    ctrl_dir->heading.target_speed = 3.f;
    ctrl_dir->heading.target_angle = m_man->direction().angle_to_target(actor->Position());
}


void CControllerPsyHit::death_glide_end()
{
    CActor* actor = target_actor();
    CController* controller = static_cast<CController*>(m_object);
    if (OnServer() && actor && actor->g_Alive() && m_blocked)
        m_object->Hit_Psy(actor, controller->m_tube_damage);

    m_time_last_tube = Device.dwTimeGlobal;
    stop(true);
}

void CControllerPsyHit::update_frame()
{
}


void CControllerPsyHit::hit()
{
    CActor* actor = target_actor();
    if (actor && m_blocked)
        static_cast<CController*>(m_object)->SendPsyState(actor, CController::ePsyHit);
}

void CControllerPsyHit::stop(bool finished)
{
    if (m_current_actor_id == ALife::INVALID_OBJECT_ID)
        return;

    CActor* actor = target_actor();
    CController* controller = static_cast<CController*>(m_object);

    if (m_blocked && actor && OnServer())
    {
        NET_Packet P;
        actor->u_EventGen(P, GEG_PLAYER_WEAPON_HIDE_STATE, actor->ID());
        P.w_u16(INV_STATE_BLOCK_ALL);
        P.w_bool(false);
        actor->u_EventSend(P);
    }

    if (m_blocked && controller->CControlledActor::is_controlling())
        controller->CControlledActor::release();

    if (actor && OnServer())
        controller->SendPsyState(actor, finished && m_blocked ? CController::ePsyFinish : CController::ePsyCancel);

    m_current_actor_id = ALife::INVALID_OBJECT_ID;
    m_blocked = false;
}

void CControllerPsyHit::on_death()
{
    if (!is_active())
    {
        return;
    }

    stop();

    m_man->deactivate(this);
}
