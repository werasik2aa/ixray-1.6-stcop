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
#include "ActorHelmet.h"
#include "TacticalFlashLaser.h"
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
#include "ui/UIGameCustom.h"
#include "ui/UIActorMenuBase.h"
#include "Vehicles/Car/Car.h"
#include "../xrEngine/Engine.h"
#ifdef DEBUG
#include "PHDebug.h"
#endif

void CActor::OnEvent(NET_Packet& P, u16 type)
{
    inherited::OnEvent(P,type);
    CInventoryOwner::OnEvent(P,type);

    ALife::_OBJECT_ID id;
    switch (type)
    {
    case GE_INSTALL_UPGRADE_REQUEST:
    case GE_REPAIR_ITEM_REQUEST:
        if (OnServer())
            NetDialogEvent(P, type);
        else if (this == Actor() && P.r_elapsed() == 2 * sizeof(ALife::_OBJECT_ID) + sizeof(u8))
        {
            const ALife::_OBJECT_ID partner = P.r_object_id();
            const ALife::_OBJECT_ID item = P.r_object_id();
            const bool accepted = P.r_bool();
            if (CurrentGameUI())
                if (CUIActorMenuBase* menu = CurrentGameUI()->GetActiveInventoryWindow())
                    menu->OnUpgradeResult(partner, item, accepted);
        }
        break;
    case GE_TRADE_ITEM_SELLBUY:
        if (OnServer())
            NetDialogEvent(P, type);
        else if (this == Actor() && P.r_elapsed() == 2 * sizeof(ALife::_OBJECT_ID) + sizeof(u8))
        {
            const ALife::_OBJECT_ID partner = P.r_object_id();
            const ALife::_OBJECT_ID item = P.r_object_id();
            const bool accepted = P.r_bool();
            if (CurrentGameUI() && CurrentGameUI()->GetTradeMenu())
                CurrentGameUI()->GetTradeMenu()->OnTradeResult(partner, item, accepted);
        }
        break;
    case GE_DIALOG_OPEN:
    case GE_DIALOG_SELECT:
    case GE_DIALOG_CLOSE:
    case GE_TRADE_TECHNIC_OPEN:
        if (OnServer())
            NetDialogEvent(P, type);
        break;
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
                    if (!Obj->H_Parent())
                    {
                        CPhysicsShellHolder* shellHolder = _GO->cast_physics_shell_holder();
                        if (shellHolder && !shellHolder->PPhysicsShell())
                        {
                            Obj->setVisible(true);
                            Obj->setEnabled(true);
                            shellHolder->setup_physic_shell();
                        }
                    }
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
    case GE_INPUT_ACTION:
        {
            if (OnClient() || getDestroy() || P.r_elapsed() != sizeof(u16) + sizeof(u8))
                break;

            const u16 action = P.r_u16();
            const u8 pressed = P.r_u8();
            if (action < kLASTACTION && pressed <= 1 && (!pressed || g_Alive()))
                callback(pressed ? GameObject::eActionPress : GameObject::eActionRelease)(int(action));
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
            case kWPN_ZOOM_ALTER:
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
                {
                    // CTorch gets its explicit state through GE_DEVICE_SWITCH.
                    if (CHelmet* helmet = GetHelmet())
                    {
                        const bool target = !HeadLightsActive();
                        for (CTacticalFlashLaser* light : helmet->m_lights)
                        {
                            light->SwitchTorch(target);
                            light->SwitchLaser(target);
                        }
                    }
                }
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
        if (this != Level().CurrentControlEntity() || g_dedicated_server || !g_Alive() || !HudAnimator() || P.r_eof())
            break;

        shared_str animator_section;
        P.r_stringZ(animator_section);
        if (animator_section.size())
            HudAnimator()->ItemAnimator()->StartAnimator(animator_section);
    }
    break;
    case GEG_PLAYER_ITEM2SLOT:
    case GEG_PLAYER_ITEM2BELT:
    case GEG_PLAYER_ITEM2RUCK:
    case GEG_PLAYER_ITEM_EAT:
    case GEG_PLAYER_ACTIVATEARTEFACT:
    {
        const u32 size = sizeof(ALife::_OBJECT_ID) + (type == GEG_PLAYER_ITEM2SLOT ? sizeof(u16) : 0);
        if (P.r_elapsed() != size || (OnServer() && !g_Alive()))
            break;

        id = P.r_object_id();
        CObject* Obj = Level().Objects.net_Find(id);
        if (!Obj || Obj->getDestroy() || Obj->H_Parent() != this)
            break;

        CInventoryItem* item = Obj->cast_inventory_item();
        if (!item)
            break;

        if (type == GEG_PLAYER_ACTIVATEARTEFACT)
        {
            if (CArtefact* artefact = Obj->cast_artefact(); artefact && artefact->CanBeActivated())
                artefact->ActivateArtefact();
            break;
        }

        if (type == GEG_PLAYER_ITEM_EAT)
        {
            if (g_Alive() && OnServer())
                inventory().Eat(item);
            break;
        }

        bool placed = false;
        u16 slot = NO_ACTIVE_SLOT;
        switch (type)
        {
        case GEG_PLAYER_ITEM2SLOT:
        {
            slot = P.r_u16();
            if (slot < inventory().FirstSlot() || slot > inventory().LastSlot())
                break;

            CInventoryItem* occupied = inventory().ItemFromSlot(slot);
            placed = occupied == item || (!occupied && inventory().Slot(slot, item, false, OnClient()));
        }
        break;
        case GEG_PLAYER_ITEM2BELT:
            placed = inventory().InBelt(item) || inventory().Belt(item, OnClient());
            break;
        case GEG_PLAYER_ITEM2RUCK:
            placed = inventory().InRuck(item) || inventory().Ruck(item, OnClient());
            break;
        }

        if (placed && OnServer())
        {
            NET_Packet packet;
            u_EventGen(packet, type, ID());
            packet.w_object_id(id);
            if (type == GEG_PLAYER_ITEM2SLOT)
                packet.w_u16(slot);
            Level().Server->SendBroadcast(Level().GetClientID(), packet, net_flags(true, true));
        }
    }
    break;
    case GE_PLAYER_ITEM2QSLOT:
    {
        if (OnServer())
        {
            const u8 slot = P.r_u8();
            shared_str section;
            P.r_stringZ(section);
            SyncQuickSlot(slot, section);
        }
        break;
    }
    case GEG_PLAYER_ACTIVATE_SLOT:
        {
            if (OnServer() && P.r_elapsed() == sizeof(u16))
                inventory().Activate(P.r_u16());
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
    case GEG_PLAYER_DETACH_HOLDER:
    {
        const bool attach = type == GEG_PLAYER_ATTACH_HOLDER;
        if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
            break;

        const ALife::_OBJECT_ID holderID = P.r_object_id();
        CObject* object = Level().Objects.net_Find(holderID);
        CHolderCustom* holder = object ? object->cast_holder_custom() : nullptr;
        if (!holder)
        {
            Msg("! Holder event: invalid holder [%u]", holderID);
            break;
        }

        if (IsGameTypeSingle())
        {
            if (CCar* car = holder->cast_car())
            {
                if (!OnServer() || P.r_elapsed() != sizeof(u32) + (attach ? sizeof(u8) : 0))
                    break;

                const u8 seat = attach ? P.r_u8() : CCar::ExitSeat;
                if (attach && seat == CCar::ExitSeat)
                    break;

                ClientID sender;
                P.r_clientID(sender);

                xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());
                xrServer* server = Level().Server;
                if (!server)
                    break;

                if (GetNetID() != sender.value())
                    break;

                car->ApplyReportedSeat(seat, this);

                NET_Packet result;
                result.w_begin(M_SV_CAR_SEAT_RESULT);
                result.w_object_id(holderID);
                result.w_u32(Level().timeServer());
                car->WriteSeats(result);
                server->SendTo(sender, result, net_flags(true, true));
                break;
            }
        }

        if (!P.r_eof())
            break;

        if (attach)
        {
            if (!m_holder && !holder->Engaged())
                use_Holder(holder);
        }
        else if (m_holder == holder)
        {
            use_Holder(nullptr);
        }
        break;
    }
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
