#include "stdafx.h"
#include "NET_ClientSteam.h"
#include "NET_Steam.h"
#include <steam/isteamnetworkingutils.h>

extern IPureClient* GClientCallback;

IPureClientSteam::IPureClientSteam(CTimer* timer) : inherited(timer)
{
}

IPureClientSteam::~IPureClientSteam()
{
    DestroyConnection();
}

bool IPureClientSteam::CreateConnection(ConnectionOptions& options)
{
    if (strncmp(options.server_name, "steam:", 6) != 0)
        return inherited::CreateConnection(options);

    u64 id = 0;
    if (!SteamManager.ParseAddress(options.server_name, id) || !SteamManager.Initialize())
        return false;

    m_steamTransport = true;
    m_bServerClient = false;
    m_bWasConnected = false;
    m_bGameDescriptionRecieved = false;
    m_pInterface = SteamManager.Sockets();
    m_user_name = options.user_name;
    m_user_pass = options.user_pass;
    m_server_pass = options.server_pass;

    SteamNetworkingIdentity identity;
    identity.SetSteamID64(id);

    ISteamNetworkingUtils* utils = SteamManager.Utils();
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_SendBufferSize, 24 * 1024 * 1024);
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutConnected, 5000);
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutInitial, 15000);
    m_hConnection = m_pInterface->ConnectP2P(identity, options.server_port, 0, nullptr);
    if (m_hConnection == k_HSteamNetConnection_Invalid)
        return false;

    GClientCallback = this;
    Msg("* [Steam] Connecting to SteamID %llu, port %d", id, options.server_port);
    return true;
}

void IPureClientSteam::DestroyConnection()
{
    const bool steam = m_steamTransport;
    inherited::DestroyConnection();
    if (steam)
    {
        m_steamTransport = false;
        SteamManager.Shutdown();
    }
}

void IPureClientSteam::ProcessCallbacks()
{
    if (m_steamTransport)
        SteamManager.RunCallbacks();
    else
        inherited::ProcessCallbacks();
}
