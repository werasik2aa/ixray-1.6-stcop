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


void xrServer::Perform_destroy(CSE_Abstract* object, u32 mode)
{
    R_ASSERT(object);
    if (object->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        if (CSE_Abstract* parent = ID_to_entity(object->ID_Parent))
            Perform_reject(object, parent, 2 * NET_Latency);
        object->ID_Parent = ALife::INVALID_OBJECT_ID;
    }

    while (!object->children.empty())
    {
        CSE_Abstract* child = ID_to_entity(object->children.back());
        if (!child || child->ID_Parent != object->ID)
        {
            object->children.pop_back();
            continue;
        }

        Perform_destroy(child, mode);
    }

    NET_Packet P;
    P.w_begin(M_EVENT);
    P.w_u32(Device.dwTimeGlobal - 2 * NET_Latency);
    P.w_u16(GE_OBJECT_DESTROY);
    P.w_object_id(object->ID);
    P.w_bool(!object->m_bALifeControl || !ai().get_alife());

    entity_Destroy(object);
    SendBroadcast(BroadcastCID, P, mode);
}

void xrServer::Perform_despawn(CSE_Abstract* object, u32 mode)
{
    R_ASSERT(object && object->m_bALifeControl && ai().get_alife());

    NET_Packet P;
    P.w_begin(M_EVENT);
    P.w_u32(Device.dwTimeGlobal - 2 * NET_Latency);
    P.w_u16(GE_OBJECT_DESTROY);
    P.w_object_id(object->ID);
    P.w_bool(false);

    entity_Destroy(object, false);
    SendBroadcast(BroadcastCID, P, mode);
}

void xrServer::Process_event_destroy(NET_Packet& P, ClientID sender, u32 time, ALife::_OBJECT_ID ID, NET_Packet* pEPack)
{
    CSE_Abstract* object = ID_to_entity(ID);
    if (!object)
    {
#ifndef MASTER_GOLD
        Msg("!SV:ge_destroy: [%u] not found on server", ID);
#endif
        return;
    }

#ifdef DEBUG
    if (dbg_net_Draw_Flags.test(dbg_destroy))
        Msg("sv destroy object [%u][%s:%s] [%u]", ID, object->name(), object->name_replace(), Device.dwFrame);
#endif

    const bool root = pEPack == nullptr;
    if (root && (!SV_Client || sender != SV_Client->ID))
        return;

    const ALife::_OBJECT_ID parent_id = object->ID_Parent;
    const u32 mode = net_flags(true, true);
    NET_Packet batch;
    if (root && (parent_id != ALife::INVALID_OBJECT_ID || !object->children.empty()))
    {
        batch.w_begin(M_EVENT_PACK);
        pEPack = &batch;
    }

    CALifeSimulator* alife = ai().get_alife();
    while (!object->children.empty())
    {
        const ALife::_OBJECT_ID child_id = object->children.front();
        CSE_Abstract* child = ID_to_entity(child_id);
        if (child && child->ID_Parent == ID)
        {
            Process_event_destroy(P, sender, time, child_id, pEPack);
            continue;
        }

        if (!child && alife && object->m_bALifeControl)
        {
            CSE_ALifeDynamicObject* saved = alife->objects().object(child_id, true);
            if (saved && saved->ID_Parent == ID)
                alife->release(saved);
        }

        std::erase(object->children, child_id);
    }

    if (pEPack)
    {
        NET_Packet event;
        if (parent_id != ALife::INVALID_OBJECT_ID && Process_event_reject(P, sender, time, parent_id, ID, false))
        {
            game->u_EventGen(event, GE_OWNERSHIP_REJECT, parent_id);
            event.w_object_id(ID);
            event.w_u8(1);

            pEPack->w_u8(u8(event.B.data.size()));
            pEPack->w(event.B.data.data(), event.B.data.size());
        }

        game->u_EventGen(event, GE_OBJECT_DESTROY, ID);
        event.w_bool(true);
        pEPack->w_u8(u8(event.B.data.size()));
        pEPack->w(event.B.data.data(), event.B.data.size());

        if (root)
            SendBroadcast(BroadcastCID, *pEPack, mode);
    }
    else
    {
        NET_Packet event;
        event.w_begin(M_EVENT);
        event.w_u32(time);
        event.w_u16(GE_OBJECT_DESTROY);
        event.w_object_id(ID);
        event.w_bool(true);
        SendBroadcast(BroadcastCID, event, mode);
    }

    if (alife && object->m_bALifeControl && alife->objects().object(ID, true))
        alife->release(object, false);

    if (game)
        game->OnDestroyObject(ID);

    entity_Destroy(object);
}
