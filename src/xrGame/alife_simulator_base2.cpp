////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_simulator_base2.cpp
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator base class
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "alife_simulator_base.h"
#include "relation_registry.h"
#include "alife_registry_wrappers.h"
#include "xrServer_Objects_ALife_Items.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "alife_graph_registry.h"
#include "alife_object_registry.h"
#include "ScriptsSubsystems/StoryID/StoryIDManager.h"
#include "alife_story_registry.h"
#include "alife_schedule_registry.h"
#include "alife_smart_terrain_registry.h"
#include "alife_group_registry.h"
#include "Level.h"
#include "map_manager.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "game_sv_base.h"

using namespace ALife;

void CALifeSimulatorBase::register_object(CSE_ALifeDynamicObject *object, bool add_object)
{
    if (m_server)
        object->on_before_register();

    if (add_object)
        objects().add(object);

    CSE_ALifeDynamicObject* parent = nullptr;
    if (object->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        parent = objects().object(object->ID_Parent, true);
        if (!parent || parent == object)
        {
            Msg("! ALife: invalid parent [%u] for object [%u]", object->ID_Parent, object->ID);
            object->ID_Parent = ALife::INVALID_OBJECT_ID;
            parent = nullptr;
        }
    }

    graph().update(object);
    scheduled().add(object);
    story_objects().add(object->m_story_id,object);
    smart_terrains().add(object);
    groups().add(object);

    setup_simulator(object);

    if (parent && std::ranges::find(parent->children, object->ID) == parent->children.end())
        parent->children.push_back(object->ID);

    if (m_server && can_register_objects())
        object->on_register();
    else if (!m_server)
        if (CSE_ALifeOnlineOfflineGroup* group = object->cast_online_offline_group())
            group->refresh_member_links();
}

void CALifeSimulatorBase::replicate_offline(CSE_ALifeDynamicObject* object)
{
    if (!m_server || object->m_bOnline || !g_pGameLevel || !Level().game_configured ||
        !IsGameTypeSingle())
        return;

    IClient* host = server().GetServerClient();
    if (!host || server().GetClientsCount() <= 1)
        return;

    NET_Packet P;
    const Flags16 flags = object->s_flags;
    object->s_flags.set(M_SPAWN_OFFLINE | M_SPAWN_UPDATE, true);
    object->Spawn_Write(P, false);
    object->UPDATE_Write(P);
    object->s_flags = flags;
    if (P.w_tell() > NET_PacketSizeLimit)
    {
        Msg("! Offline ALife spawn packet for '%s' exceeds network limit (%u bytes)", object->name_replace(), P.w_tell());
        return;
    }
    server().SendBroadcast(host->ID, P, net_flags(true, true));
}

u32 CALifeSimulatorBase::net_Export(NET_Packet& P, u32 start, u32 end) const
{
    const auto& registry = objects().objects();
    constexpr u32 maxObjectsPerUpdate = 512;
    u32 visited = 0;
    for (auto it = registry.lower_bound(start); it != registry.end() && it->first < end; ++it)
    {
        if (visited++ == maxObjectsPerUpdate)
            return it->first;

        CSE_ALifeDynamicObject* object = it->second;
        if ((object->m_bOnline && !object->cast_online_offline_group()) || !object->Net_Relevant())
            continue;

        u32 chunk;
        P.w_chunk_open32(chunk);
        P.w_object_id(object->ID);
        P.w_u32(object->s_name._get()->dwCRC);
        if (CSE_ALifeMonsterAbstract* monster = object->cast_monster_abstract())
        {
            // These offline ALife fields do not belong to the live CGameObject update.
            P.w_u16(monster->m_tGraphID);
            P.w_u32(monster->m_tNodeID);
            P.w_float(monster->m_fDistance);
            P.w_object_id(monster->m_smart_terrain_id);
            P.w_u8(monster->m_task_reached);
            P.w_object_id(monster->m_group_id);
        }
        object->UPDATE_Write(P);

        P.w_chunk_close32(chunk);
        if (P.w_tell() >= NET_PacketBatchSize)
            return it->first + 1;
    }
    return end;
}

void CALifeSimulatorBase::net_Import(NET_Packet& P)
{
    if (m_server)
        return;

    while (P.r_elapsed() >= sizeof(u32))
    {
        const u32 size = P.r_u32();
        const u32 start = P.r_tell();
        if (size > P.r_elapsed())
            break;

        if (size > sizeof(ALife::_OBJECT_ID) + sizeof(u32))
        {
            const ALife::_OBJECT_ID id = P.r_object_id();
            const u32 sectionCRC = P.r_u32();
            CSE_ALifeDynamicObject* object = objects().object(id, true);
            if (object && object->s_name._get()->dwCRC == sectionCRC &&
                (!object->m_bOnline || object->cast_online_offline_group()))
            {
                bool moved = false;
                if (CSE_ALifeMonsterAbstract* monster = object->cast_monster_abstract())
                {
                    constexpr u32 locationSize = sizeof(GameGraph::_GRAPH_ID) + sizeof(u32) + sizeof(float) +
                        sizeof(ALife::_OBJECT_ID) * 2 + sizeof(u8);
                    if (start + size - P.r_tell() < locationSize)
                    {
                        P.r_seek(start + size);
                        continue;
                    }

                    const GameGraph::_GRAPH_ID graphId = P.r_u16();
                    moved = monster->m_tGraphID != graphId;
                    if (moved)
                        graph().remove(monster, monster->m_tGraphID);
                    monster->m_tGraphID = graphId;
                    monster->m_tNodeID = P.r_u32();
                    monster->m_fDistance = P.r_float();
                    monster->m_smart_terrain_id = P.r_object_id();
                    monster->m_task_reached = P.r_u8() != 0;

                    const ALife::_OBJECT_ID groupId = P.r_object_id();
                    if (monster->m_group_id != groupId)
                    {
                        const auto it = groups().objects().find(monster->m_group_id);
                        if (it != groups().objects().end())
                            it->second->unregister_member(monster->ID);
                        monster->m_group_id = groupId;
                    }
                }

                P.r_set_limit(start + size);
                object->UPDATE_Read(P);
                P.r_set_limit(0);
                if (moved)
                    graph().update(object);
            }
        }
        P.r_seek(start + size);
    }
}

void CALifeSimulatorBase::OnEvent(ALife::_OBJECT_ID dest, u16 type, NET_Packet& P, u32 time, ClientID sender)
{
    CSE_ALifeDynamicObject* parent = objects().object(dest, true);
    const u32 pos = P.r_tell();

    switch (type)
    {
    case GE_ITEM_UPDATE_REMAINUSE:
        if (parent)
        {
            if (CSE_ALifeInventoryItem* item = parent->cast_inventory_item())
                item->m_iRemainingUses = P.r_u8();
        }
        break;
    case GE_OWNERSHIP_TAKE:
    case GE_TRADE_BUY:
    case GE_ATTACHMENT_TAKE:
    {
        if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
            break;

        CSE_ALifeDynamicObject* child = objects().object(P.r_object_id(), true);
        if (!child || child->ID == dest)
            break;

        CSE_ALifeInventoryItem* item = child->cast_inventory_item();
        if (child->ID_Parent != dest)
        {
            if (CSE_ALifeDynamicObject* previous = objects().object(child->ID_Parent, true))
                std::erase(previous->children, child->ID);

            if (item)
                graph().remove(child, child->m_tGraphID);

            child->ID_Parent = dest;
        }

        if (parent && std::ranges::find(parent->children, child->ID) == parent->children.end())
            parent->children.push_back(child->ID);

        if (item && type == GE_ATTACHMENT_TAKE)
            P.r_stringZ(item->m_attach_bone);
        break;
    }
    case GE_OWNERSHIP_REJECT:
    case GE_TRADE_SELL:
    case GE_LAUNCH_ROCKET:
    case GE_DESTROY_REJECT:
    {
        if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
            break;

        const ALife::_OBJECT_ID id = P.r_object_id();
        if (parent)
            std::erase(parent->children, id);

        CSE_ALifeDynamicObject* child = objects().object(id, true);
        if (child && child->ID_Parent == dest)
        {
            child->ID_Parent = ALife::INVALID_OBJECT_ID;

            if (CSE_ALifeInventoryItem* item = child->cast_inventory_item())
            {
                item->m_attach_bone = nullptr;
                if (parent)
                    parent->detach(item, nullptr, false, false);
                graph().update(child);
            }
        }

        if (type == GE_DESTROY_REJECT)
            set_offline(id);
        break;
    }
    default:
        break;
    }

    P.r_seek(pos);
    if (parent)
        parent->OnEvent(P, type, time, sender);
    P.r_seek(pos);
}

void CALifeSimulatorBase::set_offline(ALife::_OBJECT_ID id)
{
    if (m_server)
        return;

    CSE_ALifeDynamicObject* object = objects().object(id, true);
    if (!object || !object->m_bOnline)
        return;

    graph().remove(object, object->m_tGraphID);
    scheduled().remove(object, true);
    object->m_bOnline = false;
    graph().update(object);
    scheduled().add(object);
}

void CALifeSimulatorBase::unregister_object(CSE_ALifeDynamicObject *object, bool alife_query)
{
    if (m_server)
    {
        object->on_unregister();
        if (CSE_ALifeOnlineOfflineGroup* group = object->cast_online_offline_group())
            while (!group->squad_members().empty())
                group->unregister_member(group->squad_members().begin()->first);
    }
    else
    {
        Level().MapManager().OnObjectDestroyNotify(object->ID);
        if (EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
            CScriptStoryIDManager::GetInstance().Unregister(object->ID);
        if (CSE_ALifeOnlineOfflineGroup* group = object->cast_online_offline_group())
            group->clear_member_links();
        if (CSE_ALifeMonsterAbstract* monster = object->cast_monster_abstract())
        {
            const auto it = groups().objects().find(monster->m_group_id);
            if (it != groups().objects().end())
                it->second->unregister_member(monster->ID);
        }
    }

    if (object->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        if (CSE_ALifeDynamicObject* parent = objects().object(object->ID_Parent, true))
        {
            if (m_server)
                if (CSE_ALifeInventoryItem* item = object->cast_inventory_item())
                    graph().detach(*parent, item, parent->m_tGraphID, alife_query);
            std::erase(parent->children, object->ID);
        }
        object->ID_Parent = ALife::INVALID_OBJECT_ID;
    }

    objects().remove(object->ID);
    story_objects().remove(object->m_story_id);
    smart_terrains().remove(object);
    groups().remove(object);

    if (!m_server)
    {
        graph().remove(object, object->m_tGraphID);
        scheduled().remove(object, true);
        return;
    }

    if (alife_query && g_pGameLevel && IsGameTypeSingle())
    {
        NET_Packet P;
        server().game->u_EventGen(P, GE_OBJECT_DESTROY, object->ID);
        P.w_bool(true);
        server().SendBroadcast(BroadcastCID, P, net_flags(true, true));
    }

    if (graph().actor() == object) {
        graph().remove(object, object->m_tGraphID);
        scheduled().remove(object, true);
    }
    else if (!object->m_bOnline) {
        graph().remove(object,object->m_tGraphID);
        scheduled().remove(object);
    }
    else
        if (object->ID_Parent == ALife::INVALID_OBJECT_ID) {
//			if (object->used_ai_locations())
                graph().level().remove(object,!object->used_ai_locations());
        }
}

void CALifeSimulatorBase::kill_entity(CSE_ALifeMonsterAbstract* monster, const GameGraph::_GRAPH_ID& vertex, CSE_ALifeSchedulable* schedulable)
{
    if (!m_server)
        return;

    VERIFY(monster->g_Alive());
    append_item_vector(monster->children, m_temp_item_vector);
    const GameGraph::_GRAPH_ID old_vertex = monster->m_tGraphID;
    assign_death_position(monster, vertex, schedulable);
    monster->vfDetachAll();
    R_ASSERT(monster->children.empty());
    scheduled().remove(monster);

    if (monster->m_tGraphID != old_vertex)
    {
        graph().remove(monster, old_vertex);
        graph().add(monster, monster->m_tGraphID);
    }

    if (CSE_ALifeInventoryItem* item = smart_cast<CSE_ALifeInventoryItem*>(monster))
        m_temp_item_vector.push_back(item);
}

void CALifeSimulatorBase::on_death(CSE_Abstract *killed, CSE_Abstract *killer)
{
    typedef CSE_ALifeOnlineOfflineGroup::MEMBER GROUP_MEMBER;

    CSE_ALifeCreatureAbstract *creature = smart_cast<CSE_ALifeCreatureAbstract*>(killed);
    if (creature)
        creature->on_death(killer);

    GROUP_MEMBER *member = smart_cast<GROUP_MEMBER*>(killed);
    if (!member)
        return;

    if (member->m_group_id == ALife::INVALID_OBJECT_ID)
        return;

    groups().object(member->m_group_id).notify_on_member_death(member);
}
