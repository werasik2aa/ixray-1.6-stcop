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


void xrServer::Perform_destroy(CSE_Abstract* object, u32 mode, bool keep_alife)
{
    R_ASSERT(object);
    R_ASSERT(keep_alife || object->ID_Parent == ALife::INVALID_OBJECT_ID);
    CALifeSimulator* alife = keep_alife ? ai().get_alife() : nullptr;
    R_ASSERT(!keep_alife || (alife && object->m_bALifeControl));

    // Removing a live representation must not sever ALife ownership.
    for (size_t i = object->children.size(); i != 0;)
    {
        --i;
        const ALife::_OBJECT_ID child_id = object->children[i];
        CSE_Abstract* child = ID_to_entity(child_id);
        if (!child || child->ID_Parent != object->ID)
        {
            if (alife && !child)
            {
                CSE_ALifeDynamicObject* saved = alife->objects().object(child_id, true);
                if (saved && saved->ID_Parent == object->ID && !saved->m_bOnline)
                {
                    if (!saved->can_save())
                        alife->release(saved);
                    continue;
                }
            }
            Msg("! Removing stale child [%u] from parent [%u] during destroy", child_id, object->ID);
            object->children.erase(object->children.begin() + i);
            continue;
        }

        CSE_ALifeDynamicObject* saved = alife && child->m_bALifeControl ? alife->objects().object(child_id, true) : nullptr;
        if (saved == child)
        {
            Perform_destroy(child, mode, true);
            if (!saved->can_save())
                alife->release(saved);
        }
        else
        {
            Perform_reject(child, object, 2 * NET_Latency);
            Perform_destroy(child, mode);
        }
    }

    const ALife::_OBJECT_ID object_id = object->ID;
    const ALife::_OBJECT_ID parent_id = object->ID_Parent;
    entity_Destroy(object, !keep_alife);
    LevelSpawnIds.erase(object_id);
    if (keep_alife)
    {
        CSE_ALifeDynamicObject* saved = object->cast_alife_dynamic_object();
        R_ASSERT(saved);
        saved->m_bOnline = false;
        if (parent_id != ALife::INVALID_OBJECT_ID)
            saved->clear_client_data();
    }

    NET_Packet P;
    P.w_begin(M_EVENT);
    P.w_u32(Device.dwTimeGlobal - 2 * NET_Latency);
    if (keep_alife && parent_id != ALife::INVALID_OBJECT_ID)
    {
        // Clients still detach their live inventory item before destroying it.
        P.w_u16(GE_DESTROY_REJECT);
        P.w_object_id(parent_id);
        P.w_object_id(object_id);
        P.w_u8(1);
    }
    else
    {
        P.w_u16(GE_DESTROY);
        P.w_object_id(object_id);
    }
    SendBroadcast(BroadcastCID, P, mode);
}

void xrServer::Process_event_destroy(NET_Packet& P, ClientID sender, u32 time, ALife::_OBJECT_ID ID, NET_Packet* pEPack)
{
    u32 MODE = net_flags(true, true);
    // Parse message
    auto id_dest = ID;
    CSE_Abstract* e_dest = ID_to_entity(id_dest);
#ifdef DEBUG
    if (dbg_net_Draw_Flags.test(dbg_destroy))
    {
        if (e_dest)
            Msg("sv destroy object [%u][%s:%s] [%u]", id_dest, e_dest->name(), e_dest->name_replace(), Device.dwFrame);
        else
            Msg("sv destroy object [%u][NOTFOUND] [%u]", id_dest, Device.dwFrame);
    }
#endif
    if (!e_dest)
    {
#ifndef MASTER_GOLD
        Msg("!SV:ge_destroy: [%d] not found on server", id_dest);
#endif // #ifndef MASTER_GOLD
        return;
    }

    R_ASSERT(e_dest);
    xrClientData* c_dest = e_dest->owner; // ������, ��� ����
    R_ASSERT(c_dest);
    xrClientData* c_from = ID_to_client(sender); // ������, ��� �������
    R_ASSERT(c_dest == c_from); // assure client ownership of event
    auto parent_id = e_dest->ID_Parent;

    //---------------------------------------------
    NET_Packet P2, *pEventPack = pEPack;
    P2.w_begin(M_EVENT_PACK);
    //---------------------------------------------
    // check if we have children
    if (!e_dest->children.empty())
    {
        if (!pEventPack)
        {
            pEventPack = &P2;
        }

        while (!e_dest->children.empty())
        {
            const ALife::_OBJECT_ID ChildID = *e_dest->children.begin();
            const CSE_Abstract* child = ID_to_entity(ChildID);
            if (!child || child->ID_Parent != e_dest->ID)
            {
                // Stale child id left after a prior destroy; drop it so the loop cannot spin forever.
                e_dest->children.erase(e_dest->children.begin());
                continue;
            }

            Process_event_destroy(P, sender, time, ChildID, pEventPack);
        }
    }

    if (ALife::INVALID_OBJECT_ID == parent_id && nullptr == pEventPack)
    {
        SendBroadcast(BroadcastCID, P, MODE);
    }
    else
    {
        NET_Packet tmpP;
        if (ALife::INVALID_OBJECT_ID != parent_id && Process_event_reject(P, sender, time, parent_id, ID, false))
        {
            game->u_EventGen(tmpP, GE_OWNERSHIP_REJECT, parent_id);
            tmpP.w_object_id(id_dest);
            tmpP.w_u8(1);

            if (!pEventPack)
            {
                pEventPack = &P2;
            }

            pEventPack->w_u8(u8(tmpP.B.data.size()));
            pEventPack->w(tmpP.B.data.data(), tmpP.B.data.size());
        }

        game->u_EventGen(tmpP, GE_DESTROY, id_dest);

        pEventPack->w_u8(u8(tmpP.B.data.size()));
        pEventPack->w(tmpP.B.data.data(), tmpP.B.data.size());
    }

    if (nullptr == pEPack && nullptr != pEventPack)
    {
        SendBroadcast(BroadcastCID, *pEventPack, MODE);
    }

    // Everything OK, so perform entity-destroy
    if (e_dest->m_bALifeControl && ai().get_alife())
    {
        if (ai().alife().objects().object(id_dest, true))
        {
            if (IsGameTypeSingle())
            {
                game_sv_Single* _gameS = game->cast_game_sv_single();
                _gameS->alife().release(e_dest, false);
            }
            else
            {
                game_sv_freemp* _gameM = game->cast_game_sv_freemp();
                _gameM->alife().release(e_dest, false);
            }
        }
    }

    if (game)
    {
        game->OnDestroyObject(e_dest->ID);
    }

    entity_Destroy(e_dest);
}
