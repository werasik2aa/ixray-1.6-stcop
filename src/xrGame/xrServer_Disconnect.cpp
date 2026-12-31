#include "StdAfx.h"
#include "Level.h"
#include "xrServer.h"
#include "xrServer_Objects_ALife_All.h"
#include "xrMessages.h"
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

    NetworkServer::Disconnect();
    SLS_Clear();

    {
        xrCriticalSectionGuard guard(DelayedPackestCS);
        m_aDelayedPackets.clear();
    }
    script_server_events.clear();
    xr_delete(game);
}

void xrServer::DetachClient(IClient* CL)
{
    xrCriticalSectionGuard message_guard(csMessage);
    xrCriticalSectionGuard guard(csPlayers);
    auto iter = std::find(net_players.begin(), net_players.end(), CL);
    if (iter == net_players.end())
        return;

    net_players.erase(iter);

    {
        xrCriticalSectionGuard guard(DelayedPackestCS);
        std::erase_if(m_aDelayedPackets, [CL](const DelayedPacket& packet) { return packet.SenderID == CL->ID; });
    }

    CL->flags.bConnected = false;
    RefreshLocalHostClient(CL);

    xrClientData* data = static_cast<xrClientData*>(CL);
    for (const auto& [id, entity] : entities)
        if (entity->owner == data)
            entity->owner = static_cast<xrClientData*>(SV_Client);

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
    P.write_start();
    P.w_clientID(data->ID);
    P.w_stringZ(data->ps->getName());
    P.w_object_id(owner ? owner->ID : data->ps->GameID);
    P.read_start();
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
        ServerSave(false, true);
        alife_object->switch_offline();
    }
}
