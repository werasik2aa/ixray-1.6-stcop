#include "stdafx.h"
#include "NET_Steam.h"
#include "NET_Server.h"
#include "NET_Client.h"
#include <steam/steam_api.h>
#include <cerrno>

XRNETSERVER_API CSteamManager SteamManager;

extern IPureServer* GServerCallback;
extern IPureClient* GClientCallback;

class CSteamCallbacks
{
public:
    CCallbackManual<CSteamCallbacks, GameRichPresenceJoinRequested_t> join;
    CCallbackManual<CSteamCallbacks, SteamNetConnectionStatusChangedCallback_t> connection;

    void OnJoin(GameRichPresenceJoinRequested_t* request)
    {
        SteamManager.OnJoinRequest(request->m_rgchConnect);
    }

    void OnConnection(SteamNetConnectionStatusChangedCallback_t* info)
    {
        ISteamNetworkingSockets* sockets = SteamManager.Sockets();
        if (info->m_info.m_hListenSocket != k_HSteamListenSocket_Invalid)
        {
            if (GServerCallback)
                GServerCallback->OnStateChange(info, sockets);
        }
        else if (GClientCallback)
            GClientCallback->OnStateChange(info, sockets);
    }
};

static CSteamCallbacks callbacks;

bool CSteamManager::Initialize()
{
    if (m_users)
    {
        ++m_users;
        return true;
    }

    if (!SteamAPI_IsSteamRunning())
        return false;

    // The executable may already own SteamAPI (retail Steam overlay).
    // Only shut it down if this module started it.
    m_owns_api = !SteamAPI_GetHSteamUser();
    if (m_owns_api && !SteamAPI_Init())
    {
        m_owns_api = false;
        return false;
    }

    m_sockets = static_cast<ISteamNetworkingSockets*>(SteamInternal_FindOrCreateUserInterface(
        SteamAPI_GetHSteamUser(), STEAMNETWORKINGSOCKETS_INTERFACE_VERSION));
    m_utils = static_cast<ISteamNetworkingUtils*>(SteamInternal_FindOrCreateUserInterface(
        0, STEAMNETWORKINGUTILS_INTERFACE_VERSION));

    if (!SteamUser() || !SteamUser()->BLoggedOn() || !SteamFriends() || !m_sockets || !m_utils)
    {
        m_sockets = nullptr;
        m_utils = nullptr;
        if (m_owns_api)
            SteamAPI_Shutdown();
        m_owns_api = false;
        return false;
    }

    m_users = 1;
    callbacks.join.Register(&callbacks, &CSteamCallbacks::OnJoin);
    callbacks.connection.Register(&callbacks, &CSteamCallbacks::OnConnection);
    m_utils->InitRelayNetworkAccess();
    Msg("* [Steam] Ready, SteamID: %llu, AppID: %u", UserID(), SteamUtils()->GetAppID());
    return true;
}

void CSteamManager::Shutdown()
{
    if (!m_users || --m_users)
        return;

    callbacks.connection.Unregister();
    callbacks.join.Unregister();
    m_sockets = nullptr;
    m_utils = nullptr;
    m_join_address.clear();

    if (m_owns_api)
        SteamAPI_Shutdown();
    m_owns_api = false;
}

void CSteamManager::RunCallbacks()
{
    if (!m_users || m_running_callbacks)
        return;

    m_running_callbacks = true;
    SteamAPI_RunCallbacks();
    m_running_callbacks = false;
}

u64 CSteamManager::UserID() const
{
    return m_users ? SteamUser()->GetSteamID().ConvertToUint64() : 0;
}

bool CSteamManager::IsFriend(u64 id) const
{
    return m_users && id && SteamFriends()->HasFriend(CSteamID(id), k_EFriendFlagImmediate);
}

bool CSteamManager::ParseAddress(LPCSTR address, u64& id) const
{
    id = 0;
    if (!address || strncmp(address, "steam:", 6) || address[6] < '0' || address[6] > '9')
        return false;

    char* end = nullptr;
    errno = 0;
    const u64 parsed = strtoull(address + 6, &end, 10);
    if (errno == ERANGE || *end || !CSteamID(parsed).IsValid() ||
        CSteamID(parsed).GetEAccountType() != k_EAccountTypeIndividual)
        return false;

    id = parsed;
    return true;
}

void CSteamManager::SetHost(u16 port)
{
    if (!m_users)
        return;

    string128 target;
    xr_sprintf(target, "steam:%llu/port=%u", UserID(), port);
    SteamFriends()->SetRichPresence("status", "Hosting IX-Ray");
    SteamFriends()->SetRichPresence("connect", target);
    Msg("* [Steam] P2P listening. Join with start client(%s)", target);
}

void CSteamManager::ClearHost()
{
    if (!m_users)
        return;

    SteamFriends()->SetRichPresence("connect", nullptr);
    SteamFriends()->SetRichPresence("status", nullptr);
}

void CSteamManager::OnJoinRequest(LPCSTR address)
{
    if (!address)
        return;

    xr_string target(address, strcspn(address, "/"));
    u64 id;
    if (!ParseAddress(target.c_str(), id))
        return;

    const char* port = strstr(address, "/port=");
    if (port)
    {
        char* end = nullptr;
        const unsigned long value = strtoul(port + 6, &end, 10);
        if (end == port + 6 || *end || !value || value > 65535)
            return;
        target += port;
    }
    m_join_address = target;
}

bool CSteamManager::TakeJoinRequest(xr_string& address)
{
    if (m_join_address.empty())
        return false;

    address.swap(m_join_address);
    m_join_address.clear();
    return true;
}
