#include "StdAfx.h"
#include "Level.h"
#include "xrServer.h"
#include "xrServer_Objects_ALife_All.h"
#include "xrMessages.h"
#include "GameObject.h"
#include "ai_space.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "file_transfer.h"

u32 g_sv_Client_Reconnect_Time = 3;

void xrServer::Disconnect()
{
    if (m_file_transfers)
    {
        xr_delete(m_file_transfers);
    }

    script_server_events.clear();
    NetworkServer::Disconnect();
    SLS_Clear();
    xr_delete(game);
}

void xrServer::DetachClient(IClient* CL)
{
    IClient* client = net_players.FindAndEraseClient([CL](const IClient* entry) { return entry == CL; });
    if (!client)
        return;

    DelayedPackestCS.Enter();
    std::erase_if(m_aDelayedPackets, [client](const DelayedPacket& packet) { return packet.SenderID == client->ID; });
    DelayedPackestCS.Leave();

    xrClientData* data = static_cast<xrClientData*>(client);
    for (const auto& [id, entity] : entities)
        if (entity->owner == data)
            entity->owner = SV_Client == data ? nullptr : SV_Client;

    client->flags.bConnected = false;
    RefreshLocalHostClient(client);
    xr_delete(data);
}

void xrServer::OnCL_Disconnected(IClient* CL)
{
    NetworkServer::OnCL_Disconnected(CL);
    xrClientData* data = static_cast<xrClientData*>(CL);
    data->flags.bConnected = false;
    data->net_Ready = false;
    data->net_Accepted = false;

    if (!game || !data->ps)
        return;

    CSE_Abstract* owner = data->owner;
    NET_Packet P;
    P.w_clientID(data->ID);
    P.w_stringZ(data->ps->getName());
    P.w_object_id(owner ? owner->ID : data->ps->GameID);
    if (owner)
        game->CleanDelayedEventFor(owner->ID);
    game->OnEvent(P, GAME_EVENT_PLAYER_DISCONNECTED, 0, data->ID);

    owner = data->owner;
    if (!owner)
        return;
    if (CL == SV_Client || !g_pGameLevel || !Level().game_configured || !ai().get_alife())
        return;

    CSE_ALifeDynamicObject* alife_object = owner->cast_alife_dynamic_object();
    if (!alife_object || !alife_object->m_bALifeControl ||
        ai().alife().objects().object(owner->ID, true) != alife_object)
        return;

    // Keep disconnected ALife players and their inventory instead of deleting the world.
    alife_object->can_switch_online(false);
    if (alife_object->m_bOnline)
    {
        if (CObject* object = Level().Objects.net_Find(alife_object->ID))
            if (CGameObject* actor = object->cast_game_object())
            {
                NET_Packet save;
                actor->net_Save(save);
                alife_object->load(save);
            }

        alife_object->switch_offline();
    }
}
