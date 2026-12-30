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


u32 g_sv_Client_Reconnect_Time = 3;

void xrServer::client_Destroy(IClient* C)
{
    // Delete assosiated entity
    auto alife_client = net_players.FindAndEraseClient(
        [C](const IClient* client)
        {
            return client == C;
        }
    );
    // VERIFY(alife_client);
    if (alife_client)
    {
        CSE_Abstract* pOwner = static_cast<xrClientData*>(alife_client)->owner;
        CSE_Spectator* pS = smart_cast<CSE_Spectator*>(pOwner);
        if (pS)
        {
            NET_Packet P;
            P.w_begin(M_EVENT);
            P.w_u32(Level().timeServer());
            P.w_u16(GE_DESTROY);
            P.w_object_id(pS->ID);
            SendBroadcast(C->ID, P, net_flags(true, true));
        }

        DelayedPacket pp;
        pp.SenderID = alife_client->ID;
        xr_deque<DelayedPacket>::iterator it;
        do
        {
            it = std::find(m_aDelayedPackets.begin(), m_aDelayedPackets.end(), pp);
            if (it != m_aDelayedPackets.end())
            {
                m_aDelayedPackets.erase(it);
                Msg("removing packet from delayed event storage");
            }
            else
            {
                break;
            }
        } while (true);

        if (pOwner != nullptr && game != nullptr)
        {
            game->CleanDelayedEventFor(pOwner->ID);
        }

        xrClientData* xr_client = static_cast<xrClientData*>(alife_client);
        m_disconnected_clients.Add(xr_client);
    }
}

void xrServer::DisconnectLocalClient(ClientID clientID)
{
    LocalClients.erase(clientID.value());
    if (IClient* handle = ID_to_client(clientID))
        OnCL_Disconnected(handle);
}

void xrServer::OnCL_Disconnected(IClient* CL)
{
    // Game config (all, info includes deleted player now, excludes at the next cl-update)
    NET_Packet P;
    P.B.data.clear();
    P.w_clientID(CL->ID);
    xrClientData* xrCData = (xrClientData*)(CL);
    VERIFY(xrCData);

    if (!xrCData->ps)
    {
        return;
    }

    P.w_stringZ(xrCData->ps->getName());
    P.w_object_id(xrCData->ps->GameID);
    P.r_pos = 0;

    ClientID clientID;
    clientID.set(0);

    game->AddDelayedEvent(P, GAME_EVENT_PLAYER_DISCONNECTED, 0, clientID);

    //
    xrS_entities::iterator I = entities.begin(), E = entities.end();
    const bool NotDestory = GetClientsCount() > 1 && !CL->flags.bLocal;
    if (!NotDestory)
    {
        // Destroy entities
        while (!entities.empty())
        {
            CSE_Abstract* entity = entities.begin()->second;
            entity_Destroy(entity);
        }
    }

    Server_Client_Check(CL);
}

void xrServer::Disconnect()
{
    xr_vector<CLevel*> clients;
    clients.reserve(LocalClients.size());
    for (const auto& [id, client] : LocalClients)
        clients.push_back(client);
    for (CLevel* client : clients)
        client->OnSessionTerminate("server stopped");
    LocalClients.clear();

    if (m_file_transfers)
    {
        deinitialize_screenshot_proxies();
        xr_delete(m_file_transfers);
    }

    script_server_events.clear();

    IPureServer::Disconnect();
    SLS_Clear();
    xr_delete(game);
}
