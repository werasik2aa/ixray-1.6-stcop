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


CSE_Abstract* xrServer::Process_spawn(NET_Packet& P, ClientID sender, bool bSpawnWithClientsMainEntityAsParent, CSE_Abstract* tpExistedEntity, bool idReserved)
{
    if (OwnerLevel != nullptr && g_pGameLevel != OwnerLevel)
    {
        struct SSpawnCall
        {
            xrServer* Server;
            NET_Packet* Packet;
            ClientID Sender;
            bool WithParent;
            CSE_Abstract* Existing;
            bool IdReserved;
            CSE_Abstract* Result;
            void Invoke() { Result = Server->Process_spawn(*Packet, Sender, WithParent, Existing, IdReserved); }
        } call{ this, &P, sender, bSpawnWithClientsMainEntityAsParent, tpExistedEntity, idReserved, nullptr };
        OwnerLevel->RunInContext(xr_make_delegate(&call, &SSpawnCall::Invoke));
        return call.Result;
    }

    // create server entity
    xrClientData* CL = ID_to_client(sender);
    CSE_Abstract* E = tpExistedEntity;
    if (!E)
    {
        // read spawn information
        string64 s_name;
        P.r_stringZ(s_name);
        // create entity
        E = F_entity_Create(s_name);
        R_ASSERT3(E, "Can't create entity.", s_name);
        if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        {
            SaveObjectNetPacketHelper::ReadObject(P, *E, true);
        }
        else
        {
            if (!E->Spawn_Read(P))
            {
                F_entity_Destroy(E);
                return nullptr;
            }
        }
        if (
            !E->m_gameType.MatchType((u16)game->Type()) ||
            !E->match_configuration() ||
            !game->OnPreCreate(E)
        )
        {
            F_entity_Destroy(E);
            return nullptr;
        }
    }
    else
    {
        VERIFY(E->m_bALifeControl);
    }

    if (!CL)
        CL = static_cast<xrClientData*>(SV_Client);

    if (bSpawnWithClientsMainEntityAsParent && !E->RespawnTime && !E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))
    {
        if (!CL || !CL->owner)
        {
            Msg("! Spawn: requesting client has no entity to own [%u]", E->ID);
            if (!tpExistedEntity)
                F_entity_Destroy(E);
            return nullptr;
        }
        E->ID_Parent = CL->owner->ID;
    }

    CSE_Abstract* e_parent = nullptr;
    if (E->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        e_parent = ID_to_entity(E->ID_Parent);
        if (!e_parent || e_parent == E)
        {
            Msg("! Spawn: missing or invalid parent [%u] for object [%u]", E->ID_Parent, E->ID);
            if (!tpExistedEntity)
                F_entity_Destroy(E);
            return nullptr;
        }
    }

    // check for respawn-capability and create phantom as needed
    if (E->RespawnTime && (ALife::INVALID_OBJECT_ID == E->ID_Phantom))
    {
        // Create phantom
        CSE_Abstract* Phantom = F_entity_Create(*E->s_name);
        R_ASSERT(Phantom);
        if (!Phantom->Spawn_Read(P))
        {
            F_entity_Destroy(Phantom);
            if (!tpExistedEntity)
                F_entity_Destroy(E);
            return nullptr;
        }
        Phantom->ID = PerformIDgen(ALife::INVALID_OBJECT_ID);
        Phantom->ID_Phantom = Phantom->ID; // Self-linked to avoid phantom-breeding
        Phantom->owner = nullptr;
        entities.insert(std::make_pair(Phantom->ID, Phantom));

        Phantom->s_flags.set(M_SPAWN_OBJECT_PHANTOM, true);

        // Spawn entity
        if (!idReserved)
            E->ID = PerformIDgen(E->ID);
        E->ID_Phantom = Phantom->ID;
        E->owner = CL;
        entities.insert(std::make_pair(E->ID, E));
    }
    else
    {
        if (E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))
        {
            // Clone from Phantom
            R_ASSERT(!idReserved);
            E->ID = PerformIDgen(ALife::INVALID_OBJECT_ID);
            E->owner = CL; //		= SelectBestClientToMigrateTo	(E);
            E->s_flags.set(M_SPAWN_OBJECT_PHANTOM, false);
            entities.insert(std::make_pair(E->ID, E));
        }
        else
        {
            // Simple spawn
            if (!idReserved)
                E->ID = PerformIDgen(E->ID);
            E->owner = CL;
            entities.insert(std::make_pair(E->ID, E));
        }
    }

    // PROCESS NAME; Name this entity
    if (CL && (E->s_flags.is(M_SPAWN_OBJECT_ASPLAYER)))
    {
        CL->owner = E;
    }

    E->s_RP = 0xFE; // Use supplied

    if (!tpExistedEntity)
    {
        game->OnCreate(E->ID);
        if (e_parent)
            game->OnTouch(E->ID_Parent, E->ID);
    }
    if (e_parent && std::ranges::find(e_parent->children, E->ID) == e_parent->children.end())
        e_parent->children.push_back(E->ID);

    SpawnVisuals::Request(E);

    // create packet and broadcast packet to everybody
    NET_Packet Packet;
    if (CL)
    {
        // For local ONLY
        if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        {
            SaveObjectNetPacketHelper::PrepareLocalSpawnPacketPossibleFull(Packet, *E);
        }
        else
        {
            E->Spawn_Write(Packet, true);
            if (E->s_flags.is(M_SPAWN_UPDATE))
            {
                E->UPDATE_Write(Packet);
            }
        }
        SendTo(CL->ID, Packet, net_flags(true, true));

        // For everybody, except client, which contains authorative copy
        if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        {
            SaveObjectNetPacketHelper::PrepareLocalSpawnPacketPossibleFull(Packet, *E);
        }
        else
        {
            E->Spawn_Write(Packet, false);
            if (E->s_flags.is(M_SPAWN_UPDATE))
            {
                E->UPDATE_Write(Packet);
            }
        }
        SendBroadcast(CL->ID, Packet, net_flags(true, true));
    }
    else
    {
        if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
        {
            SaveObjectNetPacketHelper::PrepareLocalSpawnPacketPossibleFull(Packet, *E);
        }
        else
        {
            E->Spawn_Write(Packet, false);
            if (E->s_flags.is(M_SPAWN_UPDATE))
            {
                E->UPDATE_Write(Packet);
            }
        }
        ClientID clientID;
        clientID.set(0);
        SendBroadcast(clientID, Packet, net_flags(true, true));
    }
    if (!tpExistedEntity)
    {
        game->OnPostCreate(E->ID);
    }

    return E;
}
