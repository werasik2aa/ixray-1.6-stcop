#include "stdafx.h"
#include "NET_ServerSteam.h"
#include "NET_Steam.h"
#include <steam/isteamnetworkingutils.h>

IPureServerSteam::IPureServerSteam(CTimer* timer, bool dedicated) : inherited(timer, dedicated)
{
}

IPureServerSteam::~IPureServerSteam()
{
    DestroyConnection();
}

bool IPureServerSteam::CreateConnection(GameDescriptionData& description, ConnectionOptions& options)
{
    if (!inherited::CreateConnection(description, options))
        return false;

    const bool coop = strstr(GetConnectOptions().c_str(), "/single") != nullptr;
    if (coop && psNET_CoopMode != NET_COOP_STEAM_FRIENDS)
        return true;

    if (!SteamManager.Initialize())
        return true; // IP transport remains available.

    m_steam_interface = SteamManager.Sockets();
    ISteamNetworkingUtils* utils = SteamManager.Utils();
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_SendBufferSize, 24 * 1024 * 1024);
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutConnected, 5000);
    utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutInitial, 15000);

    m_steam_poll_group = m_steam_interface->CreatePollGroup();
    if (m_steam_poll_group != k_HSteamNetPollGroup_Invalid)
        m_steam_socket = m_steam_interface->CreateListenSocketP2P(options.server_port, 0, nullptr);

    if (m_steam_socket == k_HSteamListenSocket_Invalid)
    {
        if (m_steam_poll_group != k_HSteamNetPollGroup_Invalid)
            m_steam_interface->DestroyPollGroup(m_steam_poll_group);
        m_steam_poll_group = k_HSteamNetPollGroup_Invalid;
        m_steam_interface = nullptr;
        SteamManager.Shutdown();
        Msg("! [Steam] P2P unavailable; IP transport remains available");
        return true;
    }

    SteamManager.SetHost(u16(options.server_port));
    return true;
}

void IPureServerSteam::DestroyConnection()
{
    // Close both IP and P2P clients while their sockets are still valid.
    inherited::DestroyConnection();

    if (!m_steam_interface)
        return;

    if (m_steam_socket != k_HSteamListenSocket_Invalid)
        m_steam_interface->CloseListenSocket(m_steam_socket);
    if (m_steam_poll_group != k_HSteamNetPollGroup_Invalid)
        m_steam_interface->DestroyPollGroup(m_steam_poll_group);

    SteamManager.ClearHost();
    m_steam_interface = nullptr;
    m_steam_socket = k_HSteamListenSocket_Invalid;
    m_steam_poll_group = k_HSteamNetPollGroup_Invalid;
    SteamManager.Shutdown();
}

void IPureServerSteam::OnStateChange(SteamNetConnectionStatusChangedCallback_t* info, ISteamNetworkingSockets* sockets)
{
    if (!sockets || !info)
        return;

    if (sockets == m_steam_interface)
    {
        if (m_steam_socket == k_HSteamListenSocket_Invalid || info->m_info.m_hListenSocket != m_steam_socket)
            return;

        if (info->m_info.m_eState == k_ESteamNetworkingConnectionState_Connecting &&
            !SteamManager.IsFriend(info->m_info.m_identityRemote.GetSteamID64()))
        {
            sockets->CloseConnection(info->m_hConn, EPlayerBanned, "Steam friends only", false);
            return;
        }
    }
    else if (sockets != m_pInterface || info->m_info.m_hListenSocket != m_hListenSock)
        return;

    inherited::OnStateChange(info, sockets);
}

void IPureServerSteam::ReceivePackets()
{
    inherited::ReceivePackets();
    inherited::ReceivePackets(m_steam_interface, m_steam_poll_group);
}

void IPureServerSteam::ProcessCallbacks()
{
    inherited::ProcessCallbacks();
    if (m_steam_interface)
        SteamManager.RunCallbacks();
}

HSteamNetPollGroup IPureServerSteam::GetPollGroup(ISteamNetworkingSockets* sockets)
{
    return sockets == m_steam_interface ? m_steam_poll_group : inherited::GetPollGroup(sockets);
}
