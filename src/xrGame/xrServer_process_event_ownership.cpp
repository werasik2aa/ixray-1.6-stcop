#include "StdAfx.h"
#include "pch_script.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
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
#include "inventory_item.h"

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


void xrServer::Process_event_activate(NET_Packet& P, const ClientID sender, const u32 time, const ALife::_OBJECT_ID id_parent, const ALife::_OBJECT_ID id_entity, bool send_message)
{
    // Parse message
    CSE_Abstract* e_parent = ID_to_entity(id_parent);
    CSE_Abstract* e_entity = ID_to_entity(id_entity);

#ifndef MASTER_GOLD
    Msg("---Artefact activate (parent = %d) (item = %d)", id_parent, id_entity);
#endif // #ifndef MASTER_GOLD

    if (g_dedicated_server)
    {
        if (e_parent == nullptr)
        {
            Msg("parent not found. id_parent=%d id_entity=%d frame=%d", id_parent, id_entity, Device.dwFrame);
            return;
        }

        if (e_entity == nullptr)
        {
            Msg("entity not found. id_parent=%d id_entity=%d frame=%d", id_parent, id_entity, Device.dwFrame);
            return;
        }
    }
    else
    {
        R_ASSERT2(e_parent, make_string<const char*>("parent not found. id_parent=%d id_entity=%d frame=%d", id_parent, id_entity, Device.dwFrame));
        R_ASSERT2(e_entity, make_string<const char*>("entity not found. id_parent=%d id_entity=%d frame=%d", id_parent, id_entity, Device.dwFrame));
    }

    if (!game->OnActivate(id_parent, id_entity))
    {
        return;
    }


    if (ALife::INVALID_OBJECT_ID == e_entity->ID_Parent)
    {
#ifndef MASTER_GOLD
        Msg("~ ERROR: can't activate independant object. entity[%s:%d], parent[%s:%d], section[%s]",
            e_entity->name_replace(),
            id_entity,
            e_parent->name_replace(),
            id_parent,
            *e_entity->s_name);
#endif // #ifndef MASTER_GOLD
        return;
    }

    // Signal to everyone (including sender)
    if (send_message)
    {
        DWORD MODE = net_flags(true, true, false, true);
        SendBroadcast(BroadcastCID, P, MODE);
    }

    return;
}

void xrServer::Perform_transfer(NET_Packet& PR, NET_Packet& PT, CSE_Abstract* what, CSE_Abstract* from, CSE_Abstract* to)
{
    // Sanity check
    R_ASSERT(what && from && to);
    R_ASSERT(from != to);
    R_ASSERT(what->ID_Parent == from->ID);
    u32 time = Device.dwTimeGlobal;

    // 2. Detach "FROM"
    auto& C = from->children;
    auto c = std::find(C.begin(), C.end(), what->ID);
    R_ASSERT(C.end() != c);
    C.erase(c);
    PR.w_begin(M_EVENT);
    PR.w_u32(time);
    PR.w_u16(GE_OWNERSHIP_REJECT);
    PR.w_object_id(from->ID);
    PR.w_object_id(what->ID);

    // 3. Attach "TO"
    what->ID_Parent = to->ID;
    to->children.push_back(what->ID);
    PT.w_begin(M_EVENT);
    PT.w_u32(time + 1);
    PT.w_u16(GE_OWNERSHIP_TAKE);
    PT.w_object_id(to->ID);
    PT.w_object_id(what->ID);
}

void xrServer::Perform_reject(CSE_Abstract* what, CSE_Abstract* from, int delta)
{
    R_ASSERT(what && from);
    R_ASSERT(what->ID_Parent == from->ID);

    NET_Packet P;
    u32 time = Device.dwTimeGlobal - delta;

    P.w_begin(M_EVENT);
    P.w_u32(time);
    P.w_u16(GE_OWNERSHIP_REJECT);
    P.w_object_id(from->ID);
    P.w_object_id(what->ID);
    P.w_u8(1);

    Process_event_reject(P, BroadcastCID, time, from->ID, what->ID);
}

static bool TestObjectValidOnSvClient(ALife::_OBJECT_ID id)
{
    CObject* object = Level().Objects.net_Find(id);
    CGameObject* game_object = object ? object->cast_game_object() : nullptr;
    return game_object && !object->getDestroy() && !game_object->object_removed();
}

void xrServer::Process_attachment_move(NET_Packet& P, ClientID sender, u32 timestamp, ALife::_OBJECT_ID destination)
{
    xrClientData* client = ID_to_client(sender);
    if (!g_pGameLevel || !SV_Client || !client || (client != SV_Client && (!client->owner || !client->flags.bConnected || !client->net_Ready || !client->net_Accepted)))
        return;
    if (P.r_elapsed() < 2 * sizeof(ALife::_OBJECT_ID) + 1 ||
        P.r_elapsed() > 2 * sizeof(ALife::_OBJECT_ID) + sizeof(string128))
        return;

    const ALife::_OBJECT_ID fromId = P.r_object_id();
    const ALife::_OBJECT_ID partId = P.r_object_id();
    const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
    if (memchr(name, 0, P.r_elapsed()) != name + P.r_elapsed() - 1)
        return;

    shared_str bone;
    P.r_stringZ(bone);

    CSE_Abstract* from = ID_to_entity(fromId);
    CSE_Abstract* to = ID_to_entity(destination);
    CSE_Abstract* part = ID_to_entity(partId);
    if (!from || !to || !part || !part->cast_inventory_item() || part->ID_Parent != fromId ||
        std::find(from->children.begin(), from->children.end(), partId) == from->children.end())
        return;
    if (!TestObjectValidOnSvClient(fromId) || !TestObjectValidOnSvClient(destination) || !TestObjectValidOnSvClient(partId))
        return;

    auto actor_owner = [&](CSE_Abstract* object) -> CSE_ALifeCreatureActor*
    {
        for (size_t i = 0; object && i < entities.size(); ++i)
        {
            if (object == part)
                return nullptr; // The destination must not be a descendant of the moved item.
            if (CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(object))
                return actor;
            if (!object->cast_inventory_item())
                return nullptr;
            object = ID_to_entity(object->ID_Parent);
        }
        return nullptr;
    };

    CSE_ALifeCreatureActor* actor = actor_owner(from);
    if (!actor || actor_owner(to) != actor || !actor->g_Alive() || (client != SV_Client && client->owner != actor))
        return;

    if (to == actor)
    {
        if (bone.size())
            return;
    }
    else
    {
        CObject* object = Level().Objects.net_Find(destination);
        CInventoryItem* owner = object ? object->cast_inventory_item() : nullptr;
        if (!owner)
            return;
        const auto& bones = owner->ItemDesc().m_customize_bones;
        const auto slot = bones.find(bone);
        if (slot == bones.end() || std::find(slot->second.begin(), slot->second.end(), part->s_name) == slot->second.end())
            return;

        for (const ALife::_OBJECT_ID id : to->children)
        {
            CSE_Abstract* child = ID_to_entity(id);
            CSE_ALifeInventoryItem* item = child ? child->cast_inventory_item() : nullptr;
            if (child != part && item && item->m_attach_bone == bone)
                return;
        }
    }

    CSE_ALifeInventoryItem* item = part->cast_inventory_item();
    const shared_str previousBone = item->m_attach_bone;
    timestamp = Device.dwTimeGlobal;

    NET_Packet reject;
    reject.w_begin(M_EVENT);
    reject.w_u32(timestamp);
    reject.w_u16(GE_OWNERSHIP_REJECT);
    reject.w_object_id(fromId);
    reject.w_object_id(partId);
    if (!Process_event_reject(reject, SV_Client->ID, timestamp, fromId, partId))
        return;

    auto take_item = [&](CSE_Abstract* parent, const shared_str& rail)
    {
        item->m_attach_bone = rail;
        NET_Packet take;
        take.w_begin(M_EVENT);
        take.w_u32(timestamp);
        take.w_u16(GE_OWNERSHIP_TAKE);
        take.w_object_id(parent->ID);
        const u32 payload = take.w_tell();
        take.w_object_id(partId);
        if (parent != actor && rail.size())
            take.w_stringZ(rail.c_str());

        take.r_seek(payload);
        Process_event_ownership(take, SV_Client->ID, parent->ID);
        return part->ID_Parent == parent->ID;
    };

    if (!take_item(to, bone) && !take_item(from, previousBone))
        item->m_attach_bone = nullptr;
}

void xrServer::Process_event_ownership(NET_Packet& P, ClientID sender, ALife::_OBJECT_ID id_parent, bool bForced)
{
    const ALife::_OBJECT_ID id_entity = P.r_object_id();
    CSE_Abstract* e_parent = ID_to_entity(id_parent);
    CSE_Abstract* e_entity = ID_to_entity(id_entity);

    if (!e_parent || !e_entity || e_parent == e_entity)
    {
        Msg("! Invalid ownership: parent [%u], entity [%u]", id_parent, id_entity);
        return;
    }

    if (!TestObjectValidOnSvClient(id_parent) || !TestObjectValidOnSvClient(id_entity))
    {
        Msg("! Ownership object is not valid on server: parent [%u], entity [%u]", id_parent, id_entity);
        return;
    }

    if (e_entity->ID_Parent != ALife::INVALID_OBJECT_ID)
        return;

    xrClientData* client = ID_to_client(sender);
    if (client != SV_Client && e_parent->cast_inventory_item() && (!P.r_eof() || (IsGameTypeSingle() && e_entity->cast_inventory_item())))
        return; // Modular rail moves must use the validated same-owner transfer.

    if (IsGameTypeSingle() && client != SV_Client && e_parent->owner != client)
        return;

    CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(e_parent);
    if (actor && !actor->g_Alive())
        return;

    // Game allows ownership of entity
    if (game->OnTouch(id_parent, id_entity, bForced))
    {
        // Rebuild parentness
        e_entity->ID_Parent = id_parent;
        e_parent->children.push_back(id_entity);

        if (bForced)
        {
            const u16 Type = GE_OWNERSHIP_TAKE;
            P.w_seek(sizeof(u16) + sizeof(u32), &Type, sizeof(Type));
        }
        // Signal to everyone (including sender)
        SendBroadcast(BroadcastCID, P, net_flags(true, true, false, true));
    }
}

bool xrServer::Process_event_reject(NET_Packet& P, const ClientID sender, const u32 time, const ALife::_OBJECT_ID id_parent, const ALife::_OBJECT_ID id_entity, bool send_message)
{
    // Parse message
    CSE_Abstract* e_parent = ID_to_entity(id_parent);
    CSE_Abstract* e_entity = ID_to_entity(id_entity);

    // A client object can outlive its server entity for a few frames (the destroy event waits in the event budget):
    // not a bug, the reject is dropped
    if (!e_entity)
    {
        Msg("! ERROR on rejecting: entity not found. parent_id = [%d], entity_id = [%d], frame = [%d].", id_parent, id_entity, Device.dwFrame);
        // Keep parent.children consistent when the child was already destroyed elsewhere.
        if (CSE_Abstract* Parent = ID_to_entity(id_parent))
        {
            if (auto Child = std::find(Parent->children.begin(), Parent->children.end(), id_entity); Child != Parent->children.end())
            {
                Parent->children.erase(Child);
            }
        }
        return false;
    }

    if (!e_parent)
    {
        Msg("! ERROR on rejecting: parent not found. parent_id = [%d], entity_id = [%d], frame = [%d].", id_parent, id_entity, Device.dwFrame);
        return false;
    }

    auto& C = e_parent->children;
    auto c = std::find(C.begin(), C.end(), id_entity);
    if (c == C.end())
    {
        Msg("! ERROR: SV: can't find children [%d] of parent [%d]", id_entity, id_parent);
        return false;
    }

    if (e_entity->ID_Parent != id_parent)
    {
        Msg("! Removing stale child [%u] from parent [%u]; current parent is [%u]", id_entity, id_parent, e_entity->ID_Parent);
        C.erase(c);
        return false;
    }

    game->OnDetach(id_parent, id_entity);

    e_entity->ID_Parent = ALife::INVALID_OBJECT_ID;

    if (auto IdToErase = std::find(C.begin(), C.end(), id_entity); IdToErase != C.end())
    {
        C.erase(IdToErase);
    }

    // Signal to everyone (including sender)
    if (send_message)
    {
        DWORD MODE = net_flags(true, true, false, true);
        SendBroadcast(BroadcastCID, P, MODE);
    }

    return (true);
}
