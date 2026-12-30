#pragma once
#include "NET_Server.h"

class XRNETSERVER_API IPureServerSteam : public IPureServer
{
    using inherited = IPureServer;
public:
    IPureServerSteam(CTimer* timer, bool dedicated = false);
    ~IPureServerSteam() override;

    void OnStateChange(SteamNetConnectionStatusChangedCallback_t* info, ISteamNetworkingSockets* sockets) override;
    void ReceivePackets() override;

protected:
    bool CreateConnection(GameDescriptionData& description, ServerConnectionOptions& options) override;
    void DestroyConnection() override;
    HSteamNetPollGroup GetPollGroup(ISteamNetworkingSockets* sockets) override;
    void ProcessCallbacks() override;

private:
    ISteamNetworkingSockets* m_steam_interface = nullptr;
    HSteamListenSocket m_steam_socket = k_HSteamListenSocket_Invalid;
    HSteamNetPollGroup m_steam_poll_group = k_HSteamNetPollGroup_Invalid;
};
