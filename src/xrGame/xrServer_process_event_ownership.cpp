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
#include "screenshot_server.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#include "SaveObjectHelpers.h"
#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "game_sv_single.h"

#include "ui/UIInventoryUtilities.h"

#include "FreeMP/game_sv_freemp.h"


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

bool TestObjectValidOnSvClient(ALife::_OBJECT_ID id_entity)
{
    CObject* tmp_obj = Level().Objects.net_Find(id_entity);
    if (!tmp_obj)
    {
        return false;
    }

    CGameObject* tmp_gobj = tmp_obj->cast_game_object();
    if (!tmp_gobj)
    {
        return false;
    }

    if (tmp_obj->getDestroy())
    {
        return false;
    }

    if (tmp_gobj->object_removed())
    {
        return false;
    }

    return true;
}

void xrServer::Process_event_ownership(NET_Packet& P, ClientID sender, u32 time, ALife::_OBJECT_ID ID, bool bForced)
{
    u32 MODE = net_flags(true, true, false, true);

    ALife::_OBJECT_ID id_parent = ID, id_entity;
    id_entity = P.r_object_id();
    CSE_Abstract* e_parent = ID_to_entity(id_parent);
    CSE_Abstract* e_entity = ID_to_entity(id_entity);

    if (!e_parent)
    {
        Msg("! ERROR on ownership: parent not found. parent_id = [%d], entity_id = [%d], frame = [%d].", id_parent, id_entity, Device.dwFrame);
        return;
    }

    if (!e_entity)
    {
        return;
    }

    if (!TestObjectValidOnSvClient(id_parent))
    {
        Msg("! ERROR on ownership: parent object is not valid on sv client. parent_id = [%d], entity_id = [%d], frame = [%d]", id_parent, id_entity, Device.dwFrame);
        return;
    }

    if (!TestObjectValidOnSvClient(id_entity))
    {
        Msg("! ERROR on ownership: entity object is not valid on sv client. parent_id = [%d], entity_id = [%d], frame = [%d]", id_parent, id_entity, Device.dwFrame);
        return;
    }

    if (ALife::INVALID_OBJECT_ID != e_entity->ID_Parent)
    {
        return;
    }

    xrClientData* c_parent = e_parent->owner;
    xrClientData* c_entity = e_entity->owner;
    xrClientData* c_from = ID_to_client(sender);

    if (game->Type() == eGameIDSingle && (GetServerClient() != c_from) && (c_parent != c_from))
    {
        // trust only ServerClient or new_ownerClient
        return;
    }

    CSE_ALifeCreatureAbstract* alife_entity = smart_cast<CSE_ALifeCreatureAbstract*>(e_parent);
    if (alife_entity && !alife_entity->g_Alive() && !IsGameTypeSingleCompatible())
    {
        return;
    }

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
        SendBroadcast(BroadcastCID, P, MODE);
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
        Msg("! ERROR: SV: can't find children [%d] of parent [%d]", id_entity, e_parent);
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
