#include "StdAfx.h"
#include "ai_stalker.h"

#include "ai_object_location.h"
#include "CharacterPhysicsSupport.h"
#include "stalker_movement_manager_smart_cover.h"
#include "stalker_animation_manager.h"
#include "Inventory.h"
#include "Weapon.h"
#include "Actor.h"
#include "memory_manager.h"
#include "visual_memory_manager.h"
#include "xrMessages.h"
#include "../../../xrEngine/SkeletonMotions.h"


void CAI_Stalker::net_Save(NET_Packet& P)
{
    inherited::net_Save(P);
    m_pPhysics_support->in_NetSave(P);
}

bool CAI_Stalker::net_SaveRelevant()
{
    return (inherited::net_SaveRelevant() || bool(PPhysicsShell() != NULL));
}

void CAI_Stalker::net_Export(NET_Packet& P)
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
    P.w_stringZ(m_sStartDialog);

    // ServerSave writes M_UPDATE, whose payload is read by CSE::UPDATE_Read.
    if (packet_type != M_CL_UPDATE_OBJECTS)
        return;

    P.w_bool(wounded());
    P.w_bool(IsTalkEnabled());
    P.w_float(movement().m_head.current.pitch);
    P.w_float(movement().m_head.current.yaw);

    P.w_u16(inventory().GetActiveSlot());
    CInventoryItem* active_item = inventory().ActiveItem();
    P.w_object_id(active_item ? active_item->object_id() : ALife::INVALID_OBJECT_ID);
    CWeapon* weapon = active_item ? active_item->cast_weapon() : nullptr;
    P.w_bool(weapon && weapon->strapped_mode());

    P.w_u16(u16(attached_objects().size()));
    for (CAttachableItem* item : attached_objects())
        P.w_object_id(item->item().object_id());

    const MotionID motions[] = {
        animation().legs().animation(), animation().torso().animation(),
        animation().head().animation(), animation().global().animation(),
        animation().script().animation()
    };

    for (const MotionID& motion : motions)
    {
        P.w_u16(motion.idx);
        P.w_u16(motion.slot);
    }

    const u32 count_pos = P.w_tell();
    u16 visible_count = 0;
    P.w_u16(visible_count);
    if (g_Alive())
    {
        const auto& vision = memory().visual();
        for (const auto& seen : vision.objects())
        {
            const CActor* actor = smart_cast<const CActor*>(seen.m_object);
            if (actor && vision.visible_now(actor))
            {
                P.w_object_id(actor->ID());
                ++visible_count;
            }
        }
    }
    P.w_seek(count_pos, &visible_count, sizeof(visible_count));
}

void CAI_Stalker::net_Import(NET_Packet& P)
{
    inherited::net_Import(P);
    if (P.r_elapsed() < 2 * sizeof(u16) + 2 * sizeof(float) + sizeof(u8))
        return;

    const GameGraph::_GRAPH_ID vertex = P.r_u16();
    P.r_u16(); // previous graph vertex
    P.r_float();
    P.r_float();
    P.r_stringZ(m_sStartDialog);
    if (P.r_elapsed() < 3 * sizeof(u8) + 2 * sizeof(float) + 2 * sizeof(u16) + sizeof(ALife::_OBJECT_ID))
        return;

    if (ai().get_game_graph() && ai().game_graph().valid_vertex_id(vertex))
        ai_location().game_vertex(vertex);

    m_wounded = P.r_bool();
    if (P.r_bool())
        EnableTalk();
    else
        DisableTalk();

    P.r_float(movement().m_head.current.pitch);
    P.r_float(movement().m_head.current.yaw);

    const u16 slot = P.r_u16();
    const ALife::_OBJECT_ID item_id = P.r_object_id();
    const bool strapped = P.r_bool();
    const u16 attached_count = P.r_u16();
    const u32 tailSize = 10 * sizeof(u16) + sizeof(u16);
    if (P.r_elapsed() < tailSize || attached_count > (P.r_elapsed() - tailSize) / sizeof(ALife::_OBJECT_ID))
        return;

    xr_vector<ALife::_OBJECT_ID> attachment_ids(attached_count);
    for (ALife::_OBJECT_ID& id : attachment_ids)
        id = P.r_object_id();

    CInventoryItem* item = item_id != ALife::INVALID_OBJECT_ID ? inventory().get_object_by_id(item_id) : nullptr;
    if (slot != NO_ACTIVE_SLOT && slot <= inventory().LastSlot() && item)
    {
        if (inventory().ItemFromSlot(slot) != item)
        {
            if (CInventoryItem* old = inventory().ItemFromSlot(slot))
                inventory().Ruck(old, true);
            inventory().Slot(slot, item, true, true);
        }

        if (inventory().ItemFromSlot(slot) != item)
            item = nullptr;
    }
    else
    {
        item = nullptr;
    }

    inventory().SetActiveSlot(item ? slot : NO_ACTIVE_SLOT);
    if (CWeapon* weapon = item ? item->cast_weapon() : nullptr)
    {
        weapon->strapped_mode(strapped);
        if (weapon->IsHidden())
            weapon->cast_hud_item()->OnStateSwitch(CHUDState::eIdle);
    }

    // enable() itself attaches/detaches the item on an inventory owner.
    for (size_t i = m_attached_objects.size(); i > 0; --i)
    {
        CAttachableItem* attached_item = m_attached_objects[i - 1];
        if (std::find(attachment_ids.begin(), attachment_ids.end(), attached_item->item().object_id()) == attachment_ids.end())
        {
            attached_item->enable(false);
            if (attached(&attached_item->item()))
                detach(&attached_item->item());
        }
    }

    for (ALife::_OBJECT_ID id : attachment_ids)
    {
        CInventoryItem* attached_item = inventory().get_object_by_id(id);
        if (attached_item && !attached(attached_item))
        {
            attached_item->cast_attachable_item()->enable(true);
            if (!attached(attached_item))
                attach(attached_item);
        }
    }

    MotionID motions[5];
    for (MotionID& motion : motions)
    {
        motion.idx = P.r_u16();
        motion.slot = P.r_u16();
    }

    const u16 visible_count = P.r_u16();
    if (visible_count > P.r_elapsed() / sizeof(ALife::_OBJECT_ID))
        return;

    m_visible_players.resize(visible_count);
    for (ALife::_OBJECT_ID& id : m_visible_players)
        id = P.r_object_id();

    IKinematicsAnimated* visual = Visual() ? Visual()->dcast_PKinematicsAnimated() : nullptr;
    if (!g_Alive() || !visual)
        return;

    CStalkerAnimationPair* channels[] = {
        &animation().legs(), &animation().torso(), &animation().head(),
        &animation().global(), &animation().script()
    };

    for (u32 i = 0; i < 5; ++i)
    {
        CStalkerAnimationPair& channel = *channels[i];
        const MotionID& motion = motions[i];

        if (!motion.valid())
        {
            if (channel.animation().valid())
                channel.reset();
            continue;
        }

        if (channel.animation() == motion || motion.slot >= visual->LL_MotionsSlotCount())
            continue;

        shared_motions definitions = visual->LL_MotionsSlot(motion.slot);
        if (!definitions.motion_defs() || motion.idx >= definitions.motion_defs()->size())
            continue;

        channel.animation(motion);
        CBlend* blend = nullptr;
        if (channel.global_animation())
        {
            for (u16 part = 0; part < MAX_PARTS; ++part)
            {
                CBlend* part_blend = visual->LL_PlayCycle(part, motion, FALSE, nullptr, nullptr);
                if (!blend)
                    blend = part_blend;
            }
        }
        else
            blend = visual->PlayCycle(motion, FALSE);

        if (blend && channel.step_dependence())
            CStepManager::on_animation_start(motion, blend);
    }
}

bool CAI_Stalker::sees_remote_player(ALife::_OBJECT_ID id) const
{
    return std::find(m_visible_players.begin(), m_visible_players.end(), id) != m_visible_players.end();
}

#include "relation_registry.h"
#include "animation_movement_controller.h"
#include "HUDManager.h"

#define MATPUSH(a)	\
((a)._11), ((a)._12), ((a)._13), ((a)._14), \
((a)._21), ((a)._22), ((a)._23), ((a)._24), \
((a)._31), ((a)._32), ((a)._33), ((a)._34), \
((a)._41), ((a)._42), ((a)._43), ((a)._44)

// ANIMATION CALLBACKS (ДЛЯ СИНХРОНИЗАЦИИ)
void SetDataMotion(Motions_NUM& data, const MotionID& motionID, u8 boneID = 0)
{
    if (data.IDX >= 255) // 16 Изза Квантования
        data.IDX = 0;
    data.IDX++;
    data.id = motionID;
    data.boneID = boneID;
    //data.dwTimeGlobal = Device.dwTimeGlobal;
}

void CAI_Stalker::OnAnimationChangeTorso(const MotionID& motionID, bool mix, bool continue_position, bool m_step_dependence, bool anim_stand)
{
    Motions_NUM data;
    m_net_motions.GetTorso(data);
    SetDataMotion(data, motionID);
    m_net_motions.SetTorso(data);
    if (!g_Alive())
        return;

    if (OnServer() && !IsGameTypeSingle())
    {
        NET_Packet packet;
        Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
        packet.w_u32(1);
        packet.w_u16(data.id.idx);
        packet.w_u16(data.id.slot);
        packet.w_u32(data.IDX);
        Level().SendBroadcast(Level().GetClientID(), packet, net_flags(true, true));
    }
}

void CAI_Stalker::OnAnimationChangeHead(const MotionID& motionID, bool mix, bool continue_position, bool m_step_dependence, bool anim_stand)
{
    Motions_NUM data;
    m_net_motions.GetHead(data);
    SetDataMotion(data, motionID);
    m_net_motions.SetHead(data);
    if (!g_Alive())
        return;

    if (OnServer() && !IsGameTypeSingle())
    {
        NET_Packet packet;
        Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
        packet.w_u32(2);
        packet.w_u16(data.id.idx);
        packet.w_u16(data.id.slot);
        packet.w_u32(data.IDX);
        Level().SendBroadcast(Level().GetClientID(), packet, net_flags(true, true));
    }
}

void CAI_Stalker::OnAnimationChangeLegs(const MotionID& motionID, bool mix, bool continue_position, bool m_step_dependence, bool anim_stand)
{
    Motions_NUM data;
    m_net_motions.GetLegs(data);
    SetDataMotion(data, motionID);
    m_net_motions.SetLegs(data);
    if (!g_Alive())
        return;

    if (OnServer() && !IsGameTypeSingle())
    {
        // SCRIPT TO PLAY ANY FASTER
        NET_Packet packet;
        Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
        packet.w_u32(3);
        packet.w_u16(data.id.idx);
        packet.w_u16(data.id.slot);
        packet.w_u32(data.IDX);
        Level().SendBroadcast(Level().GetClientID(), packet, net_flags(true, true));
    }
}

void CAI_Stalker::OnAnimationChangeScript(u8 boneID, const MotionID& motionID, bool mix, bool use_controller, bool local_animation, Fmatrix* target_matrix)
{
    Motions_NUM data;
    m_net_motions.GetScript(data);
    SetDataMotion(data, motionID, boneID);
    data.motion_matrix = *target_matrix;
    data.AnimationCtrl = use_controller;
    m_net_motions.SetScript(data);


    m_net_motions.script_dwReciveTime = Level().timeServer();
    if (!g_Alive())
        return;

    if (OnServer() && !IsGameTypeSingle())
    {
        // SCRIPT TO PLAY ANY FASTER
        NET_Packet packet;
        Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
        packet.w_u32(4);
        packet.w_u16(data.id.idx);
        packet.w_u16(data.id.slot);
        packet.w_u32(data.IDX);
        packet.w_u8(data.boneID);
        packet.w_u8(data.AnimationCtrl);
        packet.w_matrix(*target_matrix);
        Level().SendBroadcast(Level().GetClientID(), packet, net_flags(true, true));
    }
}

void CAI_Stalker::OnAnimationChangeGlobal(u8 boneID, const MotionID& motionID, bool mix, bool use_controller, bool local_animation, Fmatrix* target_matrix)
{
    if (!g_Alive())
        return;

    Motions_NUM data;
    m_net_motions.GetGlobal(data);
    SetDataMotion(data, motionID, boneID);
    data.AnimationCtrl = use_controller;
    m_net_motions.SetGlobal(data);

    // TODO SYNC FOR GLOBAL (НО Нужно ли ) в Аномалии нужно для Зомби некоторых
}

// APPLY
extern int g_stalker_event_anim;

void ApplyBYParts_Event(IKinematicsAnimated* ka, CAI_Stalker* stalker, StalkerMotionData& anims, MotionID& motion, u8 bone_part)
{
    CBlend* m_blend = 0;
    for (u16 i = 0; i < MAX_PARTS; ++i)
    {
        if (!(bone_part & (1 << i)))
            continue;

        CBlend* blend = ka->LL_PlayCycle(i, motion, true, 0, 0);
        if (!m_blend && blend)
        {
            m_blend = blend;
            if (anims.ScriptAnimCtrl)
                stalker->create_anim_mov_ctrl(blend, &stalker->UpdateMatrix, true);
        }
    }
}

/*
bone_or_part:
0: legs
1: torso
2: head
*/

enum EventTypeSTALKER
{
    eRecvestIDX = 0,
};

void CAI_Stalker::UpdateScriptAnim(NET_Packet& packet)
{
    if (OnServer())
    {
        // RECIVE RECVEST
        u32 type = packet.r_u32();
        ClientID clID; packet.r_clientID(clID);
        if (type == eRecvestIDX)
        {
            Motions_NUM datascript;
            m_net_motions.GetScript(datascript);

            bool SendScript = false;
            if (animation_movement() && animation_movement()->IsActive() && datascript.id.valid())
            {
                SendScript = true;
            }

            if (!SendScript)
            {
                Motions_NUM data;
                // LEGS
                {
                    NET_Packet packet;
                    m_net_motions.GetLegs(data);
                    Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
                    packet.w_u32(3);
                    packet.w_u16(data.id.idx);
                    packet.w_u16(data.id.slot);
                    packet.w_u32(data.IDX);
                    Level().Server->SendTo(clID, packet, net_flags(true, true));
                }

                m_net_motions.GetTorso(data);
                // TORSO
                {
                    NET_Packet packet;
                    m_net_motions.GetLegs(data);
                    Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
                    packet.w_u32(1);
                    packet.w_u16(data.id.idx);
                    packet.w_u16(data.id.slot);
                    packet.w_u32(data.IDX);
                    Level().Server->SendTo(clID, packet, net_flags(true, true));
                }
                m_net_motions.GetHead(data);
                // HEAD
                {
                    NET_Packet packet;
                    m_net_motions.GetLegs(data);
                    Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
                    packet.w_u32(2);
                    packet.w_u16(data.id.idx);
                    packet.w_u16(data.id.slot);
                    packet.w_u32(data.IDX);
                    Level().Server->SendTo(clID, packet, net_flags(true, true));
                }
            }
            else
            {
                m_net_motions.GetScript(datascript);

                // SCRIPT TO PLAY ANY FASTER
                NET_Packet packet;
                Level().Server->game->u_EventGen(packet, GE_STALKER_ANIMATION, ID());
                packet.w_u32(4);
                packet.w_u16(datascript.id.idx);
                packet.w_u16(datascript.id.slot);
                packet.w_u32(datascript.IDX);
                packet.w_u8(datascript.boneID);
                packet.w_u8(datascript.AnimationCtrl);
                packet.w_matrix(datascript.motion_matrix);

                Level().Server->SendTo(clID, packet, net_flags(true, true));
            }
        }


        return;
    }

    if (!RDEVICE.b_is_Ready)
    {
        Msg("Skip Process Event: NPC: %d", ID());
        return;
    }


    IKinematicsAnimated* ka = Visual()->dcast_PKinematicsAnimated();
    if (!ka)
        return;

    if (!g_Alive())
        return;


    auto& anims = m_net_motions;

    u32 TYPE = packet.r_u32();

    if (TYPE == 0)
        return;

    Motions_NUM data;
    data.id.idx = packet.r_u16();
    data.id.slot = packet.r_u16();
    data.IDX = packet.r_u32();

    if (!data.id.valid())
        return;

    if (data.id.slot >= 4)
        return;

    if (data.id.idx > 4096)
        return;

#ifdef _DEBUG
    Msg("UpdateScriptAnim Type[%u] Motion[%u] Slot[%u] IDX[%u]", TYPE, data.id.idx, data.id.slot, data.IDX);
#endif

    if (TYPE == 1) // TORSO
    {
        //if (ka->get_animation_valid(data.id))
        {
            anims.SetTorso(data);
            try
            {
                ka->LL_PlayCycle(1, data.id, true, 0, 0);
            }
            catch (...)
            {
                Msg("Cant PlayCycle TORSO: %s, IDX: %d, SLOT: %d", cNameVisual().c_str(), data.id.idx, data.id.slot);
            }
        }
    }

    if (TYPE == 2) // HEAD
    {
        //if (ka->get_animation_valid(data.id))
        {
            anims.SetHead(data);
            try
            {
                ka->LL_PlayCycle(2, data.id, true, 0, 0);
            }
            catch (...)
            {
                Msg("Cant PlayCycle HEAD: %s, IDX: %d, SLOT: %d", cNameVisual().c_str(), data.id.idx, data.id.slot);
            }
        }
    }

    if (TYPE == 3) // LEGS
    {
        //if (ka->get_animation_valid(data.id))
        {
            anims.SetLegs(data);
            try
            {
                ka->LL_PlayCycle(0, data.id, true, 0, 0);
            }
            catch (...)
            {
                Msg("Cant PlayCycle: LEGS: %s, IDX: %d, SLOT: %d", cNameVisual().c_str(), data.id.idx, data.id.slot);
            }
        }
    }

    if (TYPE == 4)
    {
        data.boneID = packet.r_u8();
        data.AnimationCtrl = packet.r_u8();
        packet.r_matrix(data.motion_matrix);


        //if (ka->get_animation_valid(data.id))
        {
            // SET ANIM
            anims.SetScript(data);
            // APPLY
            UpdateMatrix = data.motion_matrix;

            try
            {
                ApplyBYParts_Event(ka, this, anims, anims.script, data.boneID);
            }
            catch (...)
            {
                Msg("Cant APPLY Script: %s, Anim: IDX: %d, SLOT: %d, BONE: %d", cNameVisual().c_str(), data.id.idx, data.id.slot, data.boneID);
            }
        }
    }
}

