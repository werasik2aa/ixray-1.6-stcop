#include "StdAfx.h"
#include "pch_script.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "../xrServerEntities/clsid_game.h"
#include "Level.h"
#include "game_cl_base.h"
#include "game_sv_mp.h"
#include "game_cl_base_weapon_usage_statistic.h"
#include "ai_space.h"
#include "object_broker.h"
#include "file_transfer.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "game_sv_single.h"
#include "InventoryOwner.h"
#include "Actor.h"
#include "Inventory.h"
#include "inventory_item.h"
#include "HudItem.h"

#include "ui/UIInventoryUtilities.h"



#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/x_ray.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrEngine/string_table.h"

#ifdef DEBUG_DRAW
#	define USE_DESIGNER_KEY
#endif

#ifdef USE_DESIGNER_KEY
#	include "xrServer_Objects_ALife_Monsters.h"
#endif


void xrServer::Process_event(NET_Packet& P, ClientID sender)
{
#ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#endif

    u32 timestamp;
    u16 type;
    ALife::_OBJECT_ID destination;
    u32 MODE = net_flags(true, true);

    if (P.r_elapsed() < sizeof(u32) + sizeof(u16) + sizeof(ALife::_OBJECT_ID))
        return;

    // correct timestamp with server-unique-time (note: direct message correction)
    P.r_u32(timestamp);

    // read generic info
    P.r_u16(type);
    destination = P.r_object_id();

    if (type == GE_OBJECT_DESTROY)
        return; // Only the server may remove an ALife replica.

    CSE_Abstract* receiver = ID_to_entity(destination);
    const bool fromHost = SV_Client && sender == SV_Client->ID;
    if (type == GE_ITEM_UPDATE_CONDITION)
    {
        if (!fromHost || !receiver || P.r_elapsed() != sizeof(float) + sizeof(u8))
            return;

        CSE_ALifeInventoryItem* item = receiver->cast_inventory_item();
        if (!item)
            return;

        const float condition = P.r_float();
        const u8 remaining = P.r_u8();
        const bool changed = iFloor(item->m_fCondition * 255.f) != iFloor(condition * 255.f) ||
            item->m_iRemainingUses != remaining;
        item->m_fCondition = condition;
        item->m_iRemainingUses = remaining;

        if (changed && g_pGameLevel && Level().game_configured && GetClientsCount() > 1)
            SendBroadcast(SV_Client->ID, P, MODE);
        return;
    }
    if (receiver && fromHost)
        receiver->OnEvent(P, type, timestamp, sender);

    switch (type)
    {
        case GE_DEVICE_SWITCH:
        {
            if (!receiver || !SV_Client || !g_pGameLevel)
                break;

            CSE_ALifeItemTorch* torch = smart_cast<CSE_ALifeItemTorch*>(receiver);
            const bool tactical = receiver->m_tClassID == TEXT2CLSID("W_FL_LS");
            if (!torch && !tactical && receiver->m_tClassID != CLSID_IITEM_NIGHT_VISION)
                break;

            if (P.r_elapsed() != (tactical && !fromHost ? 2 * sizeof(u8) : sizeof(u8)))
                break;

            const u8 enabled = P.r_u8();
            if (enabled > (tactical ? 3 : 1))
                break;

            if (tactical && !fromHost)
            {
                const u8 mask = P.r_u8();
                if (!mask || mask > 3 || (enabled & ~mask))
                    break;
            }

            if (fromHost)
            {
                if (torch)
                    torch->m_active = enabled != 0;

                SendBroadcast(SV_Client->ID, P, MODE);
                break;
            }

            xrClientData* client = ID_to_client(sender);
            if (!client || !client->net_Ready || !client->net_Accepted || !client->flags.bConnected ||
                !client->owner || !smart_cast<CSE_ALifeCreatureActor*>(client->owner))
                break;

            if (tactical ? GetActorOwner(receiver) != client->owner : receiver->ID_Parent != client->owner->ID)
                break;

            // The game thread owns the inventory, light and camera effect.
            P.w_object_id(client->owner->ID);
            Level().OnMessage(P.B.data.data(), P.B.data.size());
            break;
        }
        case GE_CLEAR_SAVED_BONES:
        {
            auto po = smart_cast<CSE_PHSkeleton*>(receiver);
            if (po != nullptr)
            {
                po->saved_bones.bones.clear();
            }
            break;
        }
        case GE_GAME_EVENT:
        {
            if (P.r_elapsed() < sizeof(u16))
                break;

            const u16 game_event_type = P.r_u16();
            game->AddDelayedEvent(P, game_event_type, timestamp, sender);
        }
        break;
        case GE_REPAIR_ITEM:
        {
            if (!fromHost || !receiver || !P.r_eof())
                break;

            CSE_ALifeInventoryItem* item = receiver->cast_inventory_item();
            if (!item)
                break;

            item->m_fCondition = 1.0f;
            if (CSE_ALifeItemWeapon* weapon = smart_cast<CSE_ALifeItemWeapon*>(receiver))
                weapon->misfire = 0;
            SendBroadcast(SV_Client->ID, P, MODE);
        }
        break;
        case GE_WPN_STATE_CHANGE:
        {
            if (fromHost)
            {
                SendBroadcast(BroadcastCID, P, MODE);
                break;
            }

            if (!receiver || !receiver->cast_item_detector() || !SV_Client || !g_pGameLevel ||
                P.r_elapsed() != sizeof(u8))
                break;

            xrClientData* client = ID_to_client(sender);
            if (!client || !client->flags.bConnected || !client->net_Ready || !client->net_Accepted ||
                !client->owner || !smart_cast<CSE_ALifeCreatureActor*>(client->owner) ||
                receiver->ID_Parent != client->owner->ID)
                break;

            const u8 state = P.r_u8();
            if (state != CHUDState::eShowing && state != CHUDState::eHiding && state != CHUDState::eHidden)
                break;

            // The game thread verifies the actual equipped device and changes its HUD state.
            P.w_object_id(client->owner->ID);
            Level().OnMessage(P.B.data.data(), P.B.data.size());
            break;
        }
        case GE_INFO_TRANSFER:
        {
            if (!receiver || P.r_elapsed() < sizeof(ALife::_OBJECT_ID) + 2 * sizeof(u8))
                break;

            const ALife::_OBJECT_ID source = P.r_object_id();
            const char* text = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
            const char* end = static_cast<const char*>(memchr(text, 0, P.r_elapsed() - 1));
            if (!end || end == text)
                break;

            if (!fromHost)
            {
                xrClientData* client = ID_to_client(sender);
                if (!client || !client->net_Accepted || !client->net_Ready || client->owner != receiver ||
                    !smart_cast<CSE_ALifeCreatureActor*>(receiver) ||
                    (source != destination && source != 0))
                    break;
            }

            if (CInventoryOwner::IsLocalInfo(shared_str(text)))
                break;

            if (fromHost)
                SendBroadcast(BroadcastCID, P, MODE);
            else if (SV_Client)
                SendTo(SV_Client->ID, P, MODE);
            break;
        }
        case GEG_PLAYER_ATTACH_HOLDER:
        case GEG_PLAYER_DETACH_HOLDER:
        {
            if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
                break;

            CSE_Abstract* holder = ID_to_entity(P.r_object_id());
            if (!holder)
                break;

            if (IsGameTypeSingle() && smart_cast<CSE_ALifeCar*>(holder))
            {
                const bool attach = type == GEG_PLAYER_ATTACH_HOLDER;
                if (P.r_elapsed() != (attach ? sizeof(u8) : 0))
                    break;

                if (fromHost || !SV_Client || !receiver || !smart_cast<CSE_ALifeCreatureActor*>(receiver))
                    break;

                xrClientData* client = ID_to_client(sender);
                if (!client || client->owner != receiver || receiver->owner != client)
                    break;

                if (!client->flags.bConnected || !client->net_Ready || !client->net_Accepted)
                    break;

                // Keep the authenticated sender in the local game-thread event.
                P.w_clientID(sender);
                SendTo(SV_Client->ID, P, MODE);
            }
            else if (P.r_eof())
            {
                SendBroadcast(BroadcastCID, P, MODE);
            }
            break;
        }
        case GE_PLAYER_ITEM2QSLOT:
        {
            xrClientData* client = ID_to_client(sender);
            if (!client || !client->net_Ready || !client->net_Accepted ||
                client->owner != receiver || !smart_cast<CSE_ALifeCreatureActor*>(receiver))
                break;

            if (P.r_elapsed() < 2 || P.r_elapsed() > 1 + sizeof(string32))
                break;

            const u32 position = P.r_tell();
            const u8 slot = P.r_u8();
            const char* section = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
            if (slot >= 4 || memchr(section, 0, P.r_elapsed()) != section + P.r_elapsed() - 1)
                break;

            P.r_seek(position);
            Level().cl_Process_Event(destination, type, P);
            break;
        }
        case GEG_PLAYER_ITEM2SLOT:
        case GEG_PLAYER_ITEM2BELT:
        case GEG_PLAYER_ITEM2RUCK:
        {
            const u32 size = sizeof(ALife::_OBJECT_ID) + (type == GEG_PLAYER_ITEM2SLOT ? sizeof(u16) : 0);
            if (!receiver || !SV_Client || P.r_elapsed() != size)
                break;

            if (!fromHost)
            {
                xrClientData* CL = ID_to_client(sender);
                if (!CL || !CL->net_Ready || !CL->net_Accepted || CL->owner != receiver)
                    break;
            }

            CSE_Abstract* item = ID_to_entity(P.r_object_id());
            if (!item || item->ID_Parent != destination || !item->cast_inventory_item())
                break;

            SendTo(SV_Client->ID, P, MODE);
        }
        break;
        case GE_ZONE_STATE_CHANGE:
        case GEG_PLAYER_PLAY_HEADSHOT_PARTICLE:
            SendBroadcast(BroadcastCID, P, MODE);
            break;
        case GE_GRENADE_EXPLODE:
        {
            if (fromHost || !smart_cast<CSE_ALifeHelicopter*>(receiver))
                SendBroadcast(BroadcastCID, P, MODE);
        }
        break;
        case GE_WPN_UNLOAD_AMMO:
        {
            if (!SV_Client || !receiver || !receiver->cast_item_weapon() || P.r_elapsed() != sizeof(u8) || P.r_u8() > 3)
                break;
            if (!fromHost)
            {
                xrClientData* CL = ID_to_client(sender);
                if (!CL || !CL->net_Ready || !CL->net_Accepted || !CL->owner ||
                    receiver->ID_Parent != CL->owner->ID)
                    break;
            }
            SendTo(SV_Client->ID, P, MODE);
        }
        break;
        case GEG_PLAYER_START_HUD_ANIMATOR:
            if (fromHost && receiver && receiver->owner && !P.r_eof())
                SendTo(receiver->owner->ID, P, MODE);
            break;
        case GE_WPN_UPDATE_AMMO:
            if (fromHost && SV_Client)
                SendBroadcast(SV_Client->ID, P, MODE);
            break;
        case GEG_PLAYER_ACTIVATEARTEFACT:
        {
            if (!receiver || P.r_elapsed() != sizeof(ALife::_OBJECT_ID))
                break;

            if (!fromHost)
            {
                xrClientData* CL = ID_to_client(sender);
                if (!CL || !CL->net_Ready || !CL->net_Accepted || CL->owner != receiver)
                    break;
            }

            const ALife::_OBJECT_ID item_id = P.r_object_id();
            CSE_Abstract* item = ID_to_entity(item_id);
            if (!smart_cast<CSE_ALifeItemArtefact*>(item) || item->ID_Parent != destination)
                break;

            Process_event_activate(P, sender, timestamp, destination, item_id, true);
        }
        break;
        case GE_INPUT_ACTION:
        {
            xrClientData* CL = ID_to_client(sender);
            if (!SV_Client || !CL || CL == SV_Client || !CL->net_Ready || !CL->net_Accepted ||
                CL->owner != receiver || !smart_cast<CSE_ALifeCreatureActor*>(receiver) ||
                P.r_elapsed() != sizeof(u16) + sizeof(u8))
                break;

            const u16 action = P.r_u16();
            const u8 pressed = P.r_u8();
            if (action < kLASTACTION && pressed <= 1)
                SendTo(SV_Client->ID, P, MODE);
        }
        break;
        case GE_INV_ACTION:
        {
            xrClientData* CL = ID_to_client(sender);
            if (CL && CL->owner && CL->net_Ready && CL->net_Accepted && CL->owner == receiver && SV_Client)
                SendTo(SV_Client->ID, P, net_flags(true));
        }
        break;
        case GE_RESPAWN:
        {
            CSE_Abstract* E = receiver;
            if (E)
            {
                R_ASSERT(E->s_flags.is(M_SPAWN_OBJECT_PHANTOM));

                svs_respawn R;
                R.timestamp = timestamp + E->RespawnTime * 1000;
                R.phantom = destination;
                q_respawn.insert(R);
            }
        }
        break;
        case GE_TRADE_BUY:
        case GE_OWNERSHIP_TAKE:
        case GE_OWNERSHIP_TAKE_MP_FORCED:
        {
            if (!receiver || P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
                break;
            xrClientData* CL = ID_to_client(sender);
            if (!CL || (CL != SV_Client && (!CL->net_Accepted ||
                (type != GE_TRADE_BUY && receiver->owner != CL))))
                break;
            if (CL != SV_Client && type != GE_TRADE_BUY)
            {
                if (CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(receiver); actor && !actor->g_Alive())
                    break;
            }
            if (IsGameTypeSingle() && type == GE_TRADE_BUY && CL != SV_Client && CL->owner != receiver)
            {
                CSE_ALifeCreatureAbstract* creature = smart_cast<CSE_ALifeCreatureAbstract*>(receiver);
                if ((creature && creature->g_Alive()) || smart_cast<CSE_ALifeTrader*>(receiver) ||
                    receiver->m_tClassID == CLSID_TRADE_STORAGE_BOX)
                    break;
            }
            Process_event_ownership(P, sender, destination, type == GE_OWNERSHIP_TAKE_MP_FORCED);
            break;
        }
        case GE_TRADE_SELL:
        case GE_OWNERSHIP_REJECT:
        case GE_LAUNCH_ROCKET:
        {
            if (!receiver || P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
                break;
            xrClientData* CL = ID_to_client(sender);
            if (!CL || (CL != SV_Client && !CL->net_Accepted))
                break;
            if (CL != SV_Client && type != GE_TRADE_SELL && receiver->owner != CL)
            {
                CSE_Abstract* parent = ID_to_entity(receiver->ID_Parent);
                if (!parent || parent->owner != CL)
                    break;
            }
            if (IsGameTypeSingle() && type == GE_TRADE_SELL && CL != SV_Client && CL->owner != receiver)
            {
                CSE_ALifeCreatureAbstract* creature = smart_cast<CSE_ALifeCreatureAbstract*>(receiver);
                if ((creature && creature->g_Alive()) || smart_cast<CSE_ALifeTrader*>(receiver) ||
                    receiver->m_tClassID == CLSID_TRADE_STORAGE_BOX)
                    break;
            }
            Process_event_reject(P, sender, timestamp, destination, P.r_object_id());
            break;
        }
        case GE_DESTROY:
        {
            Process_event_destroy(P, sender, timestamp, destination, nullptr);
        }
        break;
        case GE_TRANSFER_AMMO:
        {
            ALife::_OBJECT_ID id_entity;
            id_entity = P.r_object_id();
            CSE_Abstract* e_parent = receiver; // ��� �������� (��� ����� ����)
            CSE_Abstract* e_entity = ID_to_entity(id_entity); // ��� ������
            if (!e_entity)
            {
                break;
            }
            if (ALife::INVALID_OBJECT_ID != e_entity->ID_Parent)
            {
                break; // this item already taken
            }
            xrClientData* c_parent = e_parent->owner;
            xrClientData* c_from = ID_to_client(sender);
            R_ASSERT(c_from == c_parent); // assure client ownership of event

            // Signal to everyone (including sender)
            SendBroadcast(BroadcastCID, P, MODE);

            // Perfrom real destroy
            entity_Destroy(e_entity);
            VERIFY(verify_entities());
        }
        break;
        case GE_HIT:
        case GE_HIT_STATISTIC:
        {
            P.r_pos -= sizeof(ALife::_OBJECT_ID);
            if (type == GE_HIT_STATISTIC)
            {
                P.B.data.resize(P.B.data.size()-4);
                P.w_u32(sender.value());
            }
            game->AddDelayedEvent(P, GAME_EVENT_ON_HIT, 0, ClientID());
        }
        break;
        case GE_ASSIGN_KILLER:
        {
            ALife::_OBJECT_ID id_src;
            id_src = P.r_object_id();

            CSE_Abstract* e_dest = receiver; // ��� ����
            // this is possible when hit event is sent before destroy event
            if (!e_dest)
            {
                break;
            }

            CSE_ALifeCreatureAbstract* creature = smart_cast<CSE_ALifeCreatureAbstract*>(e_dest);
            if (creature)
            {
                creature->assign_killer_id(id_src);
            }

            break;
        }
        case GE_CHANGE_VISUAL:
        {
            CSE_Visual* visual = smart_cast<CSE_Visual*>(receiver);
            VERIFY(visual);
            string256 tmp;
            P.r_stringZ(tmp);
            visual->set_visual(tmp);
        }
        break;
        case GE_DIE:
        {
            // Parse message
            ALife::_OBJECT_ID id_dest = destination, id_src;
            id_src = P.r_object_id();


            xrClientData* l_pC = ID_to_client(sender);
            VERIFY(game && l_pC);
#ifndef MASTER_GOLD
            if (!IsGameTypeSingle() && l_pC && l_pC->owner)
            {
                Msg("* [%2d] killed by [%2d] - sended by [0x%08x]", id_dest, id_src, l_pC->ID.value());
            }
#endif // #ifndef MASTER_GOLD

            CSE_Abstract* e_dest = receiver; // ��� ����
            // this is possible when hit event is sent before destroy event
            if (!e_dest)
            {
                break;
            }

#ifndef MASTER_GOLD
            if (!IsGameTypeSingle())
            {
                Msg("* [%2d] is [%s:%s]", id_dest, *e_dest->s_name, e_dest->name_replace());
            }
#endif // #ifndef MASTER_GOLD

            CSE_Abstract* e_src = ID_to_entity(id_src); // ��� ����
            if (!e_src)
            {
                xrClientData* C = (xrClientData*)game->get_client(id_src);
                if (C)
                {
                    e_src = C->owner;
                }
            }
            VERIFY(e_src);
            if (!e_src)
            {
                Msg("! ERROR: SV: src killer not exist.");
                return;
            }

#ifndef MASTER_GOLD
            if (!IsGameTypeSingle())
            {
                Msg("* [%2d] is [%s:%s]", id_src, *e_src->s_name, e_src->name_replace());
            }
#endif // #ifndef MASTER_GOLD

            game->on_death(e_dest, e_src);

            xrClientData* c_src = e_src->owner; // ������, ��� ���� ����

            if (c_src != nullptr && c_src->owner != nullptr && c_src->owner->ID == id_src)
            {
                // Main unit
                P.w_begin(M_EVENT);
                P.w_u32(timestamp);
                P.w_u16(type);
                P.w_object_id(destination);
                P.w_object_id(id_src);
                P.w_clientID(c_src->ID);
            }

            SendBroadcast(BroadcastCID, P, MODE);

            //////////////////////////////////////////////////////////////////////////
            //
            if (IsGameTypeSingle() && c_src != nullptr)
            {
                P.w_begin(M_EVENT);
                P.w_u32(timestamp);
                P.w_u16(GE_KILL_SOMEONE);
                P.w_object_id(id_src);
                P.w_object_id(destination);
                SendTo(c_src->ID, P, net_flags(true, true));
            }
            //////////////////////////////////////////////////////////////////////////

            VERIFY(verify_entities());
        }
        break;
        case GE_ATTACHMENT_TAKE:
        {
            if (!SV_Client || !g_pGameLevel || !receiver || P.r_elapsed() < sizeof(ALife::_OBJECT_ID) + sizeof(char))
                break;
            xrClientData* CL = ID_to_client(sender);
            if (!CL || (CL != SV_Client && (!CL->flags.bConnected || !CL->net_Ready || !CL->net_Accepted)))
                break;

            const ALife::_OBJECT_ID id = P.r_object_id();
            shared_str bone;
            P.r_stringZ(bone);
            CSE_Abstract* part = ID_to_entity(id);
            CSE_ALifeInventoryItem* item = part ? part->cast_inventory_item() : nullptr;
            if (!item)
                break;

            CSE_Abstract* from = ID_to_entity(part->ID_Parent);
            CSE_ALifeCreatureActor* actor = GetActorOwner(from, part);
            if (!actor || !actor->g_Alive() || GetActorOwner(receiver, part) != actor ||
                (CL != SV_Client && CL->owner != actor))
                break;
            if (!TestObjectValidOnSvClient(from->ID) || !TestObjectValidOnSvClient(destination) || !TestObjectValidOnSvClient(id))
                break;

            if (receiver == actor)
            {
                if (bone.size())
                    break;
            }
            else
            {
                CObject* object = Level().Objects.net_Find(destination);
                CInventoryItem* owner = object ? object->cast_inventory_item() : nullptr;
                if (!owner)
                    break;
                if (!owner->ItemDesc().CanAttach(bone, part->s_name))
                    break;

                bool occupied = false;
                for (ALife::_OBJECT_ID child_id : receiver->children)
                {
                    CSE_Abstract* child = ID_to_entity(child_id);
                    CSE_ALifeInventoryItem* attached = child ? child->cast_inventory_item() : nullptr;
                    if (child != part && attached && attached->m_attach_bone == bone)
                    {
                        occupied = true;
                        break;
                    }
                }
                if (occupied)
                    break;
            }

            const shared_str previousBone = from == actor ? shared_str() : item->m_attach_bone;
            NET_Packet reject;
            game->u_EventGen(reject, GE_OWNERSHIP_REJECT, from->ID);
            reject.w_object_id(id);
            if (!Process_event_reject(reject, SV_Client->ID, Device.dwTimeGlobal, from->ID, id))
                break;

            // If the game refuses the new parent, restore the previous attachment.
            for (CSE_Abstract* parent : {receiver, from})
            {
                item->m_attach_bone = bone;
                game->u_EventGen(P, bone.size() ? GE_ATTACHMENT_TAKE : GE_OWNERSHIP_TAKE, parent->ID);
                const u32 pos = P.w_tell();
                P.w_object_id(id);
                if (bone.size())
                    P.w_stringZ(bone.c_str());
                P.r_seek(pos);
                Process_event_ownership(P, SV_Client->ID, parent->ID);
                if (part->ID_Parent == parent->ID)
                    break;
                bone = previousBone;
            }
            if (part->ID_Parent == ALife::INVALID_OBJECT_ID)
                item->m_attach_bone = nullptr;
        }
        break;
        case GE_ADDON_ATTACH:
        case GE_ADDON_DETACH:
        {
            if (!SV_Client || !g_pGameLevel || !receiver || !receiver->cast_item_weapon())
                break;

            if (!fromHost)
            {
                xrClientData* CL = ID_to_client(sender);
                if (!CL || !CL->net_Ready || !CL->net_Accepted || !CL->flags.bConnected ||
                    !CL->owner || receiver->ID_Parent != CL->owner->ID)
                    break;
            }

            if (type == GE_ADDON_ATTACH)
            {
                if (P.r_elapsed() != sizeof(ALife::_OBJECT_ID))
                    break;

                CSE_Abstract* addon = ID_to_entity(P.r_object_id());
                if (!addon || addon == receiver || !addon->cast_inventory_item() ||
                    addon->ID_Parent != receiver->ID_Parent)
                    break;
            }
            else
            {
                if (P.r_elapsed() < 2 || P.r_elapsed() > sizeof(string64))
                    break;

                const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
                if (memchr(name, 0, P.r_elapsed()) != name + P.r_elapsed() - 1)
                    break;
            }

            // Only the local game thread receives the validated request and rechecks ownership.
            P.w_object_id(receiver->ID_Parent);
            Level().OnMessage(P.B.data.data(), P.B.data.size());
            break;
        }
        case GE_ADDON_CHANGE:
        {
            if (!fromHost || !receiver || P.r_elapsed() != 2 * sizeof(u8))
                break;

            CSE_ALifeItemWeapon* weapon = receiver->cast_item_weapon();
            if (!weapon)
                break;

            weapon->m_addon_flags.assign(P.r_u8());
            weapon->cur_scope = P.r_u8();
            SendBroadcast(SV_Client->ID, P, MODE);
            break;
        }
        case GE_PSEUDO_GIGANT_KICK:
        case GE_BURER_GRAVI_PARTICLES:
        case GE_BURER_GRAVI_WAVE:
        case GE_BURER_SHIELD:
        case GE_BURER_SHIELD_HIT:
        case GE_BLOODSUCKER_VAMPIRE_START:
        case GE_BLOODSUCKER_VAMPIRE_STOP:
        case GE_CONTROLLER_PSY_FIRE:
        case GE_PSYDOG_PHANTOM_APPEAR:
        case GE_TELEKINESIS_PARTICLES:
        case GE_POLTERGEIST_FLAME:
        case GE_MONSTER_HIT_EFFECT:
        {
            if (fromHost && SV_Client)
                SendTo(SV_Client->ID, P, MODE);
        }
        break;
        case GE_CHANGE_POS:
        {
            SendTo(SV_Client->ID, P, net_flags(true, true));
        }
        break;
        case GE_INSTALL_UPGRADE:
        {
            CSE_ALifeInventoryItem* iitem = smart_cast<CSE_ALifeInventoryItem*>(receiver);
            if (!fromHost || !iitem || !P.r_elapsed() || P.r_elapsed() > 256)
                break;
            const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
            if (memchr(name, 0, P.r_elapsed()) != name + P.r_elapsed() - 1)
                break;
            shared_str upgrade_id;
            P.r_stringZ(upgrade_id);
            if (!iitem->has_upgrade(upgrade_id))
            {
                iitem->add_upgrade(upgrade_id);
                SendBroadcast(SV_Client->ID, P, MODE);
            }
        }
        break;
        case GE_INV_BOX_STATUS:
        {
            u8 can_take, closed;
            P.r_u8(can_take);
            P.r_u8(closed);
            shared_str tip_text;
            P.r_stringZ(tip_text);

            CSE_ALifeInventoryBox* box = smart_cast<CSE_ALifeInventoryBox*>(receiver);
            if (!box)
            {
                break;
            }
            box->m_can_take = (can_take == 1);
            box->m_closed = (closed == 1);
            box->m_tip_text._set(tip_text);
        }
        break;
        case GE_INV_OWNER_STATUS:
        {
            u8 can_take, closed;
            P.r_u8(can_take);
            P.r_u8(closed);

            CSE_ALifeTraderAbstract* iowner = smart_cast<CSE_ALifeTraderAbstract*>(receiver);
            if (!iowner)
            {
                break;
            }
            iowner->m_deadbody_can_take = (can_take == 1);
            iowner->m_deadbody_closed = (closed == 1);
        }
        break;

        case GEG_PLAYER_DISABLE_SPRINT:
        case GEG_PLAYER_WEAPON_HIDE_STATE:
        {
            if (!receiver || !receiver->owner)
                break;

            const bool fromServer = SV_Client && sender == SV_Client->ID;
            if (!fromServer && (type == GEG_PLAYER_DISABLE_SPRINT || sender != receiver->owner->ID))
                break;

            if (SV_Client)
                SendTo(SV_Client->ID, P, net_flags(true, true));
            if (receiver->owner != SV_Client)
                SendTo(receiver->owner->ID, P, net_flags(true, true));

#ifdef SLOW_VERIFY_ENTITIES
            VERIFY(verify_entities());
#endif
        }
        break;
        case GE_DIALOG_OPEN:
        case GE_DIALOG_SELECT:
        case GE_DIALOG_CLOSE:
        case GE_TRADE_TECHNIC_OPEN:
        case GE_TRADE_ITEM_SELLBUY:
        case GE_INSTALL_UPGRADE_REQUEST:
        case GE_REPAIR_ITEM_REQUEST:
        {
            xrClientData* CL = ID_to_client(sender);
            if (!receiver || !SV_Client || !CL || CL == SV_Client || !CL->net_Ready ||
                !CL->net_Accepted || CL->owner != receiver)
                break;

            if (type == GE_INSTALL_UPGRADE_REQUEST)
            {
                constexpr u32 ids = 2 * sizeof(ALife::_OBJECT_ID);
                if (P.r_elapsed() <= ids || P.r_elapsed() > ids + 256)
                    break;
                const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell() + ids);
                const u32 length = P.r_elapsed() - ids;
                if (g_pGameLevel && memchr(name, 0, length) == name + length - 1 && *name)
                    Level().OnMessage(P.B.data.data(), P.B.data.size());
                break;
            }

            u32 expected = sizeof(ALife::_OBJECT_ID);
            if (type == GE_DIALOG_SELECT)
                expected += sizeof(u32) + sizeof(u16);
            else if (type == GE_DIALOG_OPEN || type == GE_TRADE_TECHNIC_OPEN)
                expected += sizeof(u8);
            else if (type == GE_TRADE_ITEM_SELLBUY)
                expected += sizeof(ALife::_OBJECT_ID) + 2 * sizeof(u8);
            else if (type == GE_REPAIR_ITEM_REQUEST)
                expected += sizeof(ALife::_OBJECT_ID);

            if (g_pGameLevel && P.r_elapsed() == expected)
                Level().OnMessage(P.B.data.data(), P.B.data.size());
        }
        break;
        case GEG_PLAYER_ACTIVATE_SLOT:
        {
            if (!receiver || !SV_Client || P.r_elapsed() != sizeof(u16))
                break;

            if (!fromHost)
            {
                xrClientData* CL = ID_to_client(sender);
                if (!CL || !CL->net_Ready || !CL->net_Accepted || CL->owner != receiver)
                    break;
            }

            SendTo(SV_Client->ID, P, MODE);
        }
        break;
        case GEG_PLAYER_ITEM_EAT:
        {
            if (!receiver || !SV_Client || P.r_elapsed() != sizeof(ALife::_OBJECT_ID))
                break;

            if (!fromHost)
            {
                xrClientData* CL = ID_to_client(sender);
                if (!CL || !CL->net_Ready || !CL->net_Accepted || CL->owner != receiver)
                    break;
            }

            CSE_Abstract* item = ID_to_entity(P.r_object_id());
            if (!item || item->ID_Parent != destination)
                break;

            SendTo(SV_Client->ID, P, net_flags(true, true));
#ifdef SLOW_VERIFY_ENTITIES
            VERIFY(verify_entities());
#endif
        }
        break;
        case GEG_PLAYER_USE_BOOSTER:
        {
            if (fromHost && receiver && receiver->owner && receiver->owner != SV_Client &&
                P.r_elapsed() == sizeof(ALife::_OBJECT_ID))
            {
                SendTo(receiver->owner->ID, P, net_flags(true, true));
            }
        }
        break;
        case GEG_PLAYER_ITEM_SELL:
        {
            game->OnPlayer_Sell_Item(sender, P);
        }
        break;
        case GE_MONEY:
        {
            if (!fromHost || P.r_elapsed() < sizeof(u32))
                break;

            CSE_ALifeTraderAbstract* trader = smart_cast<CSE_ALifeTraderAbstract*>(receiver);
            if (!trader)
            {
                Msg("! [Server] GE_MONEY: object [%u] %s", destination, receiver ? "is not a trader" : "not found");
                break;
            }

            trader->m_dwMoney = P.r_u32();
            SendBroadcast(BroadcastCID, P, MODE);
            break;
        }
        case GE_STALKER_DIALOG:
            if (fromHost)
                SendBroadcast(BroadcastCID, P, MODE);
            break;
        case GE_STALKER_ANIMATION:
            if (fromHost && SV_Client)
                SendBroadcast(SV_Client->ID, P, MODE);
            break;
        case GE_FREEZE_OBJECT:
        {
            xrClientData* CL = ID_to_client(sender);
            if (receiver && CL && !fromHost && receiver->owner == CL)
                receiver->OnEvent(P, type, timestamp, sender);
            break;
        }
        case GE_REQUEST_PLAYERS_INFO:
        {
            SendPlayersInfo(sender);
        }
        break;
        default:
            Msg("! Game event [%u] is not implemented!", type);
            break;
    }
}
