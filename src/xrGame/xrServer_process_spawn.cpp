#include "StdAfx.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "xrServer_Objects.h"
#include "Level.h"

CSE_Abstract* xrServer::Process_spawn(NET_Packet& P, ClientID sender, CSE_Abstract* existingEntity)
{
    CSE_Abstract* E = existingEntity;
    if (!E)
    {
        u16 spawnType;
        P.r_begin(spawnType);
        if (spawnType != M_SPAWN)
            return nullptr;

        shared_str s_name;
        P.r_stringZ(s_name);
        E = F_entity_Create(*s_name);
        R_ASSERT3(E, "Can't create entity.", *s_name);
        if (!E)
            return nullptr;

        if (!E->Spawn_Read(P) ||
            (E->s_flags.is(M_SPAWN_CLIENT_DATA_ADVANCED) && sender.value() != 0 &&
                (!SV_Client || sender != SV_Client->ID)) ||
            !E->m_gameType.MatchType(u16(game->Type())) ||
            !E->match_configuration() || !game->OnPreCreate(E))
        {
            F_entity_Destroy(E);
            return nullptr;
        }
    }
    else
        VERIFY(E->m_bALifeControl);

    if (E->s_flags.is(M_SPAWN_CLIENT_DATA_ADVANCED) && !E->client_data.empty())
    {
        NET_Packet packet;
        E->Spawn_Write(packet, false);
        if (E->s_flags.is(M_SPAWN_UPDATE))
            E->UPDATE_Write(packet);
        if (packet.w_tell() > NET_PacketSizeLimit)
        {
            Msg("! Spawn packet for '%s' exceeds network limit (%u bytes)", E->name_replace(), packet.w_tell());
            if (!existingEntity)
                F_entity_Destroy(E);
            return nullptr;
        }
    }

    CSE_Abstract* e_parent = ID_to_entity(E->ID_Parent);
    if (E->ID_Parent != ALife::INVALID_OBJECT_ID && (!e_parent || e_parent == E))
    {
        Msg("! Spawn: missing or invalid parent [%u] for object [%u]", E->ID_Parent, E->ID);
        if (!existingEntity)
            F_entity_Destroy(E);
        return nullptr;
    }

    const bool createPhantom = E->RespawnTime && E->ID_Phantom == ALife::INVALID_OBJECT_ID;
    if (!createPhantom && E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))
    {
        R_ASSERT(!existingEntity);
        E->ID = ALife::INVALID_OBJECT_ID;
        E->s_flags.set(M_SPAWN_OBJECT_PHANTOM, false);
    }

    if (!existingEntity)
    {
        E->ID = PerformIDgen(E->ID);
        if (E->ID == ALife::INVALID_OBJECT_ID)
        {
            F_entity_Destroy(E);
            return nullptr;
        }
    }
    else
    {
        R_ASSERT(E->ID != ALife::INVALID_OBJECT_ID);
    }

    CSE_Abstract* phantom = nullptr;
    if (createPhantom)
    {
        phantom = F_entity_Create(*E->s_name);
        R_ASSERT(phantom);

        NET_Packet phantomPacket;
        E->Spawn_Write(phantomPacket, false);
        if (phantom && phantom->Spawn_Read(phantomPacket))
            phantom->ID = PerformIDgen(ALife::INVALID_OBJECT_ID);
        else if (phantom)
        {
            F_entity_Destroy(phantom);
            phantom = nullptr;
        }

        if (!phantom || phantom->ID == ALife::INVALID_OBJECT_ID)
        {
            if (phantom)
                F_entity_Destroy(phantom);

            if (!existingEntity)
            {
                FreeID(E->ID, 0);
                F_entity_Destroy(E);
            }
            return nullptr;
        }

        phantom->ID_Phantom = phantom->ID;
        phantom->owner = nullptr;
        phantom->s_flags.set(M_SPAWN_OBJECT_PHANTOM, true);
        E->ID_Phantom = phantom->ID;
    }

    xrClientData* CL = ID_to_client(sender);
    if (!CL)
        CL = static_cast<xrClientData*>(SV_Client);
    E->owner = CL;

    entities.emplace(E->ID, E);
    if (CSE_ALifeObject* alife_object = E->cast_alife_object())
        alife_object->m_bOnline = true;

    if (phantom)
        entities.emplace(phantom->ID, phantom);

    if (CL && E->s_flags.is(M_SPAWN_OBJECT_ASPLAYER))
        CL->owner = E;

    E->s_RP = 0xFE;
    if (!existingEntity)
    {
        game->OnCreate(E->ID);
        if (e_parent)
            game->OnTouch(E->ID_Parent, E->ID);
    }

    if (e_parent && std::ranges::find(e_parent->children, E->ID) == e_parent->children.end())
        e_parent->children.push_back(E->ID);

    SpawnVisuals::Request(E);

    NET_Packet packet;
    if (CL && CL->net_Accepted)
    {
        E->Spawn_Write(packet, true);
        if (E->s_flags.is(M_SPAWN_UPDATE))
            E->UPDATE_Write(packet);
        SendTo(CL->ID, packet, net_flags(true, true));
    }

    E->Spawn_Write(packet, false);
    if (E->s_flags.is(M_SPAWN_UPDATE))
        E->UPDATE_Write(packet);
    SendBroadcast(CL ? CL->ID : ClientID(0), packet, net_flags(true, true));

    if (!existingEntity)
        game->OnPostCreate(E->ID);

    return E;
}
