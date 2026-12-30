#pragma once

#include "NET_Shared.h"

class ISteamNetworkingSockets;
class ISteamNetworkingUtils;

class XRNETSERVER_API CSteamManager
{
public:
    bool Initialize();
    void Shutdown();
    void RunCallbacks();
    ISteamNetworkingSockets* Sockets() const { return m_sockets; }
    ISteamNetworkingUtils* Utils() const { return m_utils; }
    u64 UserID() const;
    bool IsFriend(u64 id) const;
    bool ParseAddress(LPCSTR address, u64& id) const;
    void SetHost(u16 port);
    void ClearHost();
    void OnJoinRequest(LPCSTR address);
    bool TakeJoinRequest(xr_string& address);

private:
    u32 m_users = 0;
    bool m_owns_api = false;
    bool m_running_callbacks = false;
    ISteamNetworkingSockets* m_sockets = nullptr;
    ISteamNetworkingUtils* m_utils = nullptr;
    xr_string m_join_address;
};

extern XRNETSERVER_API CSteamManager SteamManager;
