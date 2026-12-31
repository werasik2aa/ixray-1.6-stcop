#include "StdAfx.h"
#include "Actor.h"
#include "Weapon.h"
#include "WeaponAmmo.h"
#include "Artefact.h"
#include "Scope.h"
#include "Silencer.h"
#include "GrenadeLauncher.h"
#include "Inventory.h"
#include "CustomDevice.h"
#include "Level.h"
#include "../xrEngine/xr_level_controller.h"
#include "FoodItem.h"
#include "ActorCondition.h"
#include "Grenade.h"

#include "cameralook.h"
#include "CameraFirstEye.h"
#include "holder_custom.h"
#include "PhysicsShellHolder.h"
//.#include "ui/uiinventoryWnd.h"
#include "game_base_space.h"
#include "xrServer.h"
#include "xrServer_Objects.h"
#include "game_sv_single.h"
#include "../xrEngine/Engine.h"
#ifdef DEBUG
#include "PHDebug.h"
#endif

namespace
{
void RestoreWorldItemPhysics(CObject* Obj)
{
    if (Obj == nullptr || Obj->H_Parent() != nullptr)
    {
        return;
    }

    CGameObject* gameObject = Obj->cast_game_object();
    CPhysicsShellHolder* shellHolder = gameObject != nullptr ? gameObject->cast_physics_shell_holder() : nullptr;
    if (shellHolder == nullptr || shellHolder->PPhysicsShell() != nullptr)
    {
        return;
    }

    Obj->setVisible(true);
    Obj->setEnabled(true);
    shellHolder->setup_physic_shell();
}
}

void CActor::OnEvent(NET_Packet& P, u16 type)
{
    inherited::OnEvent(P,type);
    CInventoryOwner::OnEvent(P,type);

    ALife::_OBJECT_ID id;
    switch (type)
    {
    case GE_GAME_EVENT:
    {
        if (!OnServer() || !IsGameTypeSingle() || P.r_elapsed() < sizeof(u16))
            break;
        if (P.r_u16() != GAME_EVENT_CAR_SEAT)
            break;

        xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());
        xrServer* server = Level().Server;
        if (!server)
            break;
        CSE_Abstract* entity = server->ID_to_entity(ID());
        if (entity && entity->owner)
            server->game->OnEvent(P, GAME_EVENT_CAR_SEAT, Level().timeServer(), entity->owner->ID);
        break;
    }
    case GE_TRADE_BUY:
    case GE_OWNERSHIP_TAKE:
        {
            if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
                break;

            id = P.r_object_id();
            CObject* Obj = Level().Objects.net_Find(id);
            CGameObject* _GO = Obj ? Obj->cast_game_object() : nullptr;
            if (!_GO)
            {
                Msg("! GE_OWNERSHIP_TAKE: Invalid game object, id = %u", id);
                break;
            }

            if (!IsGameTypeSingle() && !g_Alive())
            {
                Msg("! WARNING: dead player [%d][%s] can't take items [%d][%s]",
                    ID(), Name(), _GO->ID(), _GO->cNameSect().c_str());
                break;
            }

            CInventoryItem* invItem = _GO->cast_inventory_item();
            if (invItem != nullptr && invItem->m_pInventory != nullptr)
            {
                // Already inside an inventory: the feel-touch queue can race a
                // scripted/direct Take of the same object within a frame, and
                // CInventory::Take asserts on a second take.
                break;
            }
            const bool canTake = invItem && inventory().CanTakeItem(invItem);
            const bool forceAmmoTake = IsGameTypeSingle() && invItem && invItem->cast_weapon_ammo() != nullptr;

            if (canTake || forceAmmoTake)
            {
                Obj->H_SetParent(dcast_CObject());

#ifdef MP_LOGGING
                string64 act;
                xr_strcpy(act, (type == GE_TRADE_BUY)? "buys" : "takes");
                Msg("--- Actor [%d][%s]  %s  [%d][%s]", ID(), Name(), act, _GO->ID(), _GO->cNameSect().c_str());
#endif // MP_LOGGING

                inventory().Take(_GO, false, true, !canTake && forceAmmoTake);

                SelectBestWeapon(Obj);
            }
            else
            {
                if (IsGameTypeSingle())
                {
                    RestoreWorldItemPhysics(Obj);
                    Level().m_feel_deny.feel_touch_deny(Obj, 1000);
                }
                else
                {
                    Msg("! ERROR: Actor [%d][%s]  tries to drop on take [%d][%s]", ID(), Name(), _GO->ID(), _GO->cNameSect().c_str());
                }
            }
        }
        break;
    case GE_TRADE_SELL:
    case GE_OWNERSHIP_REJECT:
        {
            if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
                break;

            id = P.r_object_id();
            CObject* Obj = Level().Objects.net_Find(id);
            CGameObject* GO = Obj ? Obj->cast_game_object() : nullptr;
            if (!GO)
            {
                Msg("! GE_OWNERSHIP_REJECT: Invalid game object, id = %u", id);
                break;
            }

            bool just_before_destroy = !P.r_eof() && P.r_u8();
            bool dont_create_shell = (type==GE_TRADE_SELL) || just_before_destroy;
            Obj->SetTmpPreDestroy(just_before_destroy);

#ifdef MP_LOGGING
            string64 act;
            xr_strcpy(act, (type == GE_TRADE_SELL)? "sells" : "rejects");
            Msg("--- Actor [%d][%s]  %s  [%d][%s]", ID(), Name(), act, GO->ID(), GO->cNameSect().c_str());
#endif // MP_LOGGING

            if (!GO->H_Parent())
            {
                Msg("! ERROR: Actor [%d][%s] tries to reject item [%d][%s] that has no parent",
                    ID(), Name(), GO->ID(), GO->cNameSect().c_str());
                break;
            }

            if (GO->H_Parent()->ID() != ID())
            {
                CObject* real_parent = GO->H_Parent();
                Msg("! ERROR: Actor [%d][%s] tries to drop not own item [%d][%s], his parent is [%d][%s]",
                    ID(), Name(), GO->ID(), GO->cNameSect().c_str(), real_parent->ID(), *real_parent->cName());
                break;
            }

            if ((just_before_destroy || !Obj->getDestroy()) && inventory().DropItem(GO, just_before_destroy, dont_create_shell))
            {
                //O->H_SetParent(0,just_before_destroy);//moved to DropItem
                //feel_touch_deny(O,2000);
                Level().m_feel_deny.feel_touch_deny(Obj, 1000);

                // [12.11.07] Alexander Maniluk: extended GE_OWNERSHIP_REJECT packet for drop item to selected position
                Fvector dropPosition;
                if (P.r_elapsed() >= sizeof(Fvector))
                {
                    P.r_vec3(dropPosition);
                    GO->MoveTo(dropPosition);
                }
            }

            if (!just_before_destroy)
                SelectBestWeapon(Obj);

        }
        break;
    case GE_INV_ACTION:
        {
            if (OnClient() || !g_Alive() || P.r_elapsed() != sizeof(u16) + sizeof(u32) + 2 * sizeof(s32))
                break;

            const u16 cmd = P.r_u16();
            const u32 flags = P.r_u32();
            const s32 ZoomRndSeed = P.r_s32();
            const s32 ShotRndSeed = P.r_s32();
            if (flags & CMD_START)
            {
                if (cmd == kWPN_ZOOM)
                    SetZoomRndSeed(ZoomRndSeed);
                if (cmd == kWPN_FIRE)
                    SetShotRndSeed(ShotRndSeed);
            }

            switch (cmd)
            {
            case kWPN_NEXT:
            case kWPN_RELOAD:
            case kWPN_FIRE:
            case kWPN_FUNC:
            case kWPN_FIREMODE_NEXT:
            case kWPN_FIREMODE_PREV:
            case kWPN_ZOOM:
            case kWPN_1:
            case kWPN_2:
            case kWPN_3:
            case kWPN_4:
            case kWPN_5:
            case kWPN_6:
            case kWPN_7:
            case kARTEFACT:
                inventory().Action(cmd, flags);
                break;
            case kDROP:
                if (inventory().Action(cmd, flags))
                    break;
                if (flags & CMD_START)
                {
                    b_DropActivated = true;
                    f_DropPower = 0;
                }
                else if (flags & CMD_STOP)
                    g_PerformDrop();
                break;
            case kTORCH:
                if (!inventory().Action(cmd, flags) && (flags & CMD_START))
                    ToggleHeadLights();
                break;
            case kDETECTOR:
                if (!inventory().Action(cmd, flags) && (flags & CMD_START))
                {
                    CInventoryItem* item = inventory().ItemFromSlot(DEVICE_SLOT);
                    if (CCustomDevice* device = item ? item->cast_custom_device() : nullptr)
                        device->ToggleDetector(inventory().ActiveItem() != nullptr, true);
                }
                break;
            }
        }
        break;
    case GEG_PLAYER_START_HUD_ANIMATOR:
    {
        shared_str animator_section;
        P.r_stringZ(animator_section);

        if (!g_Alive())
        {
            break;
        }

        if (HudAnimator())
        {
            HudAnimator()->ItemAnimator()->StartAnimator(animator_section);
        }
    }
    break;
    case GEG_PLAYER_ITEM2SLOT:
    case GEG_PLAYER_ITEM2BELT:
    case GEG_PLAYER_ITEM2RUCK:
    case GEG_PLAYER_ITEM_EAT:
    case GEG_PLAYER_ACTIVATEARTEFACT:
    {
        id = P.r_object_id();
        CObject* Obj = Level().Objects.net_Find(id);
        if (!Obj || Obj->getDestroy())
            break;

        if (!IsGameTypeSingle() && !g_Alive())
        {
            Msg("! WARNING: dead player [%d][%s] can't use items [%d][%s]",
                ID(), Name(), Obj->ID(), Obj->cNameSect().c_str());
            break;
        }

        CInventoryItem* item = Obj->cast_inventory_item();
        if (!item)
            break;

        switch (type)
        {
        case GEG_PLAYER_ACTIVATEARTEFACT:
            if (CArtefact* artefact = Obj->cast_artefact())
                artefact->ActivateArtefact();
            break;
        case GEG_PLAYER_ITEM2SLOT:
            inventory().Slot(P.r_u16(), item);
            break;
        case GEG_PLAYER_ITEM2BELT:
            inventory().Belt(item);
            break;
        case GEG_PLAYER_ITEM2RUCK:
            inventory().Ruck(item);
            break;
        case GEG_PLAYER_ITEM_EAT:
            inventory().Eat(item);
            break;
        }
    }
    break;
    case GEG_PLAYER_ACTIVATE_SLOT:
        {
            u16 slot_id;
            P.r_u16(slot_id);

            inventory().Activate(slot_id);

        }
        break;

    case GEG_PLAYER_DISABLE_SPRINT:
        {
            s8 cmd = P.r_s8();
            m_block_sprint_counter = m_block_sprint_counter+cmd;
            Msg("m_block_sprint_counter=%d",m_block_sprint_counter);
            if (m_block_sprint_counter>0)
            {
                mstate_wishful &=~mcSprint;
            }
        }
        break;

    case GEG_PLAYER_WEAPON_HIDE_STATE:
        {
            u16 State = P.r_u16();
            bool Set = !!P.r_u8();
            inventory().SetSlotsBlocked(State, !!Set);
        }
        break;
    case GE_MOVE_ACTOR:
        {
            Fvector NewPos, NewRot;
            P.r_vec3(NewPos);
            P.r_vec3(NewRot);

            MoveActor(NewPos, NewRot);
        }
        break;
    case GE_ACTOR_MAX_POWER:
        {
            conditions().MaxPower();
            conditions().ClearWounds();
            ClearBloodWounds();
        }
        break;
    case GEG_PLAYER_ATTACH_HOLDER:
        {
            ALife::_OBJECT_ID id_;
            id_ = P.r_object_id();
            CObject* O = Level().Objects.net_Find(id_);
            if (!O){
                Msg("! Error: No object to attach holder [%d]", id_);
                break;
            }
            CHolderCustom* holder = O->cast_holder_custom();
            if (!holder || (IsGameTypeSingle() && holder->cast_car()))
                break;
            VERIFY(m_holder==nullptr);
            if (!holder->Engaged())
            {
                use_Holder(holder);
            }

        }
        break;
    case GEG_PLAYER_DETACH_HOLDER:
        {
            if (m_holder == nullptr)
            {
                break;
            }

            if (IsGameTypeSingle() && m_holder->cast_car())
                break;
            ALife::_OBJECT_ID id_;
            id_ = P.r_object_id();
            CGameObject* GO = m_holder->cast_game_object();
            VERIFY(id_ == GO->ID());
            use_Holder(nullptr);
        }
        break;
    case GEG_PLAYER_PLAY_HEADSHOT_PARTICLE:
        {
            OnPlayHeadShotParticle(P);
        }
        break;
    }
}

void CActor::MoveActor(Fvector NewPos, Fvector NewDir)
{
    Fmatrix M = XFORM();
    M.translate(NewPos);
    r_model_yaw = NewDir.y;
    r_torso.yaw = NewDir.y;
    r_torso.pitch = -NewDir.x;
    unaffected_r_torso.yaw = r_torso.yaw;
    unaffected_r_torso.pitch= r_torso.pitch;
    unaffected_r_torso.roll = 0;//r_torso.roll;

    r_torso_tgt_roll = 0;
    cam_Active()->Set(-unaffected_r_torso.yaw,unaffected_r_torso.pitch,unaffected_r_torso.roll);
    ForceTransform(M);

    NET.clear();
    NET_A.clear();
    NET_Time = 0;
    m_bInInterpolation = false;
    m_bInterpolate = false;
}
