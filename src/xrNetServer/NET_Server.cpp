#include "stdafx.h"
#include "NET_Server.h"
#include <algorithm>
#include "IBannedClient.h"
#include "IClient.h"
#include "NET_Log.h"


XRNETSERVER_API ClientID BroadcastCID(0xffffffff);
XRNETSERVER_API int psNET_ServerUpdate = 30; // FPS
XRNETSERVER_API int psNET_ServerPending = 3;
XRNETSERVER_API u32 psNET_CoopMode = NET_COOP_OFFLINE;

// -----------------------------------------------------------------------------

static INetLog* pSvNetLog = nullptr;

// -----------------------------------------------------------------------------

IPureServer::IPureServer(CTimer* timer, bool Dedicated)
    : m_bDedicated(Dedicated)
{
    SV_Client = nullptr;
    device_timer = timer;
#ifdef XR_MP_BUILD
    m_players.reserve(Dedicated ? GetMaxPlayers() + 1 : GetMaxPlayers());
#endif
    stats.clear();
    stats.dwSendTime = TimeGlobal(device_timer);

    pSvNetLog = nullptr;

}

// -----------------------------------------------------------------------------

IPureServer::~IPureServer()
{
    DestroyConnection();
    for (u32 it = 0; it < BannedAddresses.size(); it++)
        xr_delete(BannedAddresses[it]);

    BannedAddresses.clear();

    SV_Client = nullptr;

    xr_delete(pSvNetLog);
}

// -----------------------------------------------------------------------------

IClient* IPureServer::ID_to_client(ClientID ID, bool ScanAll)
{
    if (0 == ID.value()) return nullptr;
    IClient* ret_client = GetClientByID(ID);
    if (ret_client || !ScanAll)
        return ret_client;

    return nullptr;
}

// -----------------------------------------------------------------------------

#pragma region connect / disconnect

void IPureServer::ParseConnectionOptions(const char* options, ConnectionOptions& out)
{
    const char* end = strchr(options, '/');
    const size_t length = end ? size_t(end - options) : xr_strlen(options);
    strncpy_s(out.session_name, options, std::min(length, sizeof(out.session_name) - 1));

    // PASSWORD
    if (strstr(options, "psw="))
    {
        const char* PSW = strstr(options, "psw=") + 4;
        if (strchr(PSW, '/'))
            strncpy_s(out.server_pass, PSW, strchr(PSW, '/') - PSW);
        else
            strncpy_s(out.server_pass, PSW, 63);
    }

    // MAX PLAYERS
    if (strstr(options, "maxplayers="))
    {
        const char* sMaxPlayers = strstr(options, "maxplayers=") + 11;
        string64 tmpStr = "";
        if (strchr(sMaxPlayers, '/'))
            strncpy_s(tmpStr, sMaxPlayers, strchr(sMaxPlayers, '/') - sMaxPlayers);
        else
            strncpy_s(tmpStr, sMaxPlayers, 63);
        out.max_players = atol(tmpStr);
    }

    if (out.max_players > GetMaxPlayers() || out.max_players < 1)
    {
        out.max_players = GetMaxPlayers();
    }

    // SERVER PORT
    out.server_port = START_PORT_LAN_SV;
    if (strstr(options, "portsv="))
    {
        const char* ServerPort = strstr(options, "portsv=") + 7;
        string64 tmpStr = "";
        if (strchr(ServerPort, '/'))
            strncpy_s(tmpStr, ServerPort, strchr(ServerPort, '/') - ServerPort);
        else
            strncpy_s(tmpStr, ServerPort, 63);
        out.server_port = atol(tmpStr);
        clamp(out.server_port, int(START_PORT), int(END_PORT));
    }
}

#ifndef XR_MP_BUILD
bool IPureServer::CreateConnection(GameDescriptionData& game_descr, ConnectionOptions& opt)
{
    // set m_game_description
    CopyMemory(&m_game_description, &game_descr, sizeof(game_descr));

    return true;
}


#endif

bool IPureServer::CreateServer(shared_str& session_name, GameDescriptionData& game_descr)
{
    connect_options = session_name;
    m_game_description = game_descr;

    ConnectionOptions connectOpt;
    ParseConnectionOptions(*session_name, connectOpt);
    psNET_Port = connectOpt.server_port;
#ifdef XR_MP_BUILD
    if (strstr(*session_name, "/single") && psNET_CoopMode == NET_COOP_OFFLINE)
        return true;
#endif
#ifdef XR_MP_BUILD
    BannedList_Load();
    IpList_Load();
#endif
    if (CreateConnection(game_descr, connectOpt))
        return true;

    DestroyConnection();
    return false;
}

void IPureServer::Disconnect()
{
#ifdef XR_MP_BUILD
    const bool listening = m_pInterface != nullptr;
#endif
    DestroyConnection();

    {
        xrCriticalSectionGuard guard(csMessagesQueue);
        m_messagesQueue.clear();
    }

#ifdef XR_MP_BUILD
    if (listening)
    {
        BannedList_Save();
        IpList_Unload();
    }
#endif
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region ban / unban

IBannedClient* IPureServer::GetBannedClient(const ip_address& Address)
{
    for (u32 it = 0; it < BannedAddresses.size(); it++)
    {
        IBannedClient* pBClient = BannedAddresses[it];
        if (pBClient->HAddr == Address)
            return pBClient;
    }
    return nullptr;
}

void IPureServer::BanClient(IClient* C, u32 BanTime)
{
    ip_address address{};
    if (C && (!C->guid || (C->guid & NET_LAN_GUID_FLAG)) && GetClientAddress(C->ID, address) && address.m_data.data)
        BanAddress(address, BanTime);
    else
        Msg("! Cannot ban this client by IP");
}

void IPureServer::BanAddress(const ip_address& Address, u32 BanTimeSec)
{
    if (GetBannedClient(Address))
    {
        Msg("Already banned\n");
        return;
    }

    IBannedClient* pNewClient = new IBannedClient();
    pNewClient->HAddr = Address;
    time(&pNewClient->BanTime);
    pNewClient->BanTime += BanTimeSec;
    if (pNewClient)
    {
        BannedAddresses.push_back(pNewClient);
        BannedList_Save();
    }
}

void IPureServer::UnBanAddress(const ip_address& Address)
{
    if (!GetBannedClient(Address))
    {
        Msg("! Can't find address %s in ban list.", Address.to_string().c_str());
        return;
    }

    for (u32 it = 0; it < BannedAddresses.size(); it++)
    {
        IBannedClient* pBClient = BannedAddresses[it];
        if (pBClient->HAddr == Address)
        {
            xr_delete(BannedAddresses[it]);
            BannedAddresses.erase(BannedAddresses.begin() + it);
            Msg("Unbanning %s", Address.to_string().c_str());
            BannedList_Save();
            break;
        }
    };
}

void IPureServer::Print_Banned_Addreses()
{
    Msg("- ----banned ip list begin-------");
    for (u32 i = 0; i < BannedAddresses.size(); i++)
    {
        IBannedClient* pBClient = BannedAddresses[i];
        Msg("- %s to %s", pBClient->HAddr.to_string().c_str(), pBClient->BannedTimeTo().c_str());
    }
    Msg("- ----banned ip list end-------");
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region banned list

const char* IPureServer::GetBannedListName()
{
    return "banned_list_ip.ltx";
}

void IPureServer::BannedList_Save()
{
    string_path temp;
    FS.update_path(temp, "$app_data_root$", GetBannedListName());

    CInifile ini(temp, false, false, true);

    for (u32 it = 0; it < BannedAddresses.size(); it++)
    {
        IBannedClient* cl = BannedAddresses[it];
        cl->Save(ini);
    };
}

void IPureServer::BannedList_Load()
{
    string_path temp;
    FS.update_path(temp, "$app_data_root$", GetBannedListName());

    CInifile ini(temp);
    CInifile::Root& sections = ini.sections();
    for (CInifile::Sect& sect : sections)
    {
        IBannedClient* Cl = new IBannedClient();
        Cl->Load(ini, sect.Name);
        BannedAddresses.push_back(Cl);
    }
}

bool banned_client_comparer(IBannedClient* C1, IBannedClient* C2)
{
    return C1->BanTime > C2->BanTime;
}

void IPureServer::UpdateBannedList()
{
    if (!BannedAddresses.size()) return;
    std::sort(BannedAddresses.begin(), BannedAddresses.end(), banned_client_comparer);
    time_t T;
    time(&T);

    IBannedClient* Cl = BannedAddresses.back();
    if (Cl->BanTime < T)
    {
        ip_address Address = Cl->HAddr;
        UnBanAddress(Address);
    }
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region ip filter

void IPureServer::IpList_Load()
{
    Msg("* Initializing IP filter.");
    m_ip_filter.load();
}
void IPureServer::IpList_Unload()
{
    Msg("* Deinitializing IP filter.");
    m_ip_filter.unload();
}

bool IPureServer::IsPlayerIPDenied(u32 ip_address)
{
    return !m_ip_filter.is_ip_present(ip_address);
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region statistic

void IPureServer::ClearStatistic()
{
    stats.clear();
    xrCriticalSectionGuard guard(csPlayers);
    for (IClient* client : net_players)
        client->stats.Clear();
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region disconnect

bool IPureServer::DisconnectAddress(const ip_address& Address, const char* reason)
{
    xrCriticalSectionGuard message_guard(csMessage);
    xrCriticalSectionGuard guard(csPlayers);
    xr_vector<ClientID> clients;
    for (IClient* client : net_players)
    {
        ip_address address;
        if (GetClientAddress(client->ID, address) && address == Address)
            clients.push_back(client->ID);
    }

    for (ClientID id : clients)
        if (IClient* client = GetClientByID(id))
            DisconnectClient(client, reason);
    return true;
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region send

void IPureServer::Flush_Clients_Buffers()
{
#if NET_LOG_PACKETS
    Msg("#flush server send-buf");
#endif
    xrCriticalSectionGuard guard(csPlayers);
    for (IClient* client : net_players)
        client->MultipacketSender::FlushSendBuffer(0);
}

void IPureServer::SendTo_Buf(ClientID id, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    xrCriticalSectionGuard guard(csPlayers);
    IClient* tmp_client = GetClientByID(id);
    if (tmp_client == nullptr)
    {
        // Not registered yet or already gone: a peer can ping before it sends its client data.
        return;
    }
    tmp_client->MultipacketSender::SendPacket(data, size, dwFlags, dwTimeout);
}


void IPureServer::SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    /*if (psNET_Flags.test(NETFLAG_LOG_SV_PACKETS))
    {
        if (!pSvNetLog) pSvNetLog = new INetLog("logs\\net_sv_log.log", TimeGlobal(device_timer));
        if (pSvNetLog) pSvNetLog->LogData(TimeGlobal(device_timer), data, size);
    }*/

    /*
#ifdef _DEBUG
    u32 time_global = TimeGlobal(device_timer);
    if (time_global - stats.dwSendTime >= 999)
    {
        stats.dwBytesPerSec = (stats.dwBytesPerSec * 9 + stats.dwBytesSended) / 10;
        stats.dwBytesSended = 0;
        stats.dwSendTime = time_global;
    };
    if (ID.value())
        stats.dwBytesSended += size;
#endif
*/

    _SendTo_LL(ID, data, size, dwFlags, dwTimeout);
}

void IPureServer::SendTo(ClientID ID, NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
    SendTo_LL(ID, P.B.data.data(), P.B.data.size(), dwFlags, dwTimeout);
}

void IPureServer::SendBroadcast_LL(ClientID exclude, void* data, u32 size, u32 dwFlags)
{
    xrCriticalSectionGuard guard(csPlayers);
    for (IClient* client : net_players)
        if (client->ID != exclude && client->flags.bConnected)
            SendTo_LL(client->ID, data, size, dwFlags);
}

void IPureServer::SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags)
{
    // Perform broadcasting
    SendBroadcast_LL(exclude, P.B.data.data(), P.B.data.size(), dwFlags);
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region receive

void IPureServer::_Recieve(const void* data, u32 data_size, u32 param)
{
    if (data_size > NET_PacketSizeLimit) {
        Msg("! too large packet size[%d] received, DoS attack?", data_size);
        return;
    }

    csMessagesQueue.Enter();

    m_messagesQueue.emplace_back(data, data_size, param);

    csMessagesQueue.Leave();

    /*if (psNET_Flags.test(NETFLAG_LOG_SV_PACKETS))
    {
        if (!pSvNetLog)
            pSvNetLog = new INetLog("logs\\net_sv_log.log", TimeGlobal(device_timer));

        if (pSvNetLog)
            pSvNetLog->LogPacket(TimeGlobal(device_timer), &packet, true);
    }*/
}

void IPureServer::ProcessMessagesQueue()
{
    ReceivePackets();
    // Pavel: Calls from xrServer (from game thread)
    csMessagesQueue.Enter();

    if (!m_messagesQueue.empty())
    {
        for (auto& msg : m_messagesQueue)
        {
            u32 result = OnMessage(msg.P, msg.Id);

            if (result)
                SendBroadcast(msg.Id, msg.P, result);
        }
        m_messagesQueue.clear();
    }

    csMessagesQueue.Leave();
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region bandwidth

bool IPureServer::HasBandwidth(IClient * C)
{
    u32 dwTime = TimeGlobal(device_timer);
    u32 dwInterval = 0;

    if (C == SV_Client)
    {
        C->dwTime_LastUpdate = dwTime;
        return true;
    }

    if (psNET_ServerUpdate != 0) dwInterval = 1000 / psNET_ServerUpdate;
    if (psNET_Flags.test(NETFLAG_MINIMIZEUPDATES)) dwInterval = 1000; // approx 2 times per second

    if (psNET_ServerUpdate != 0 && (dwTime - C->dwTime_LastUpdate) > dwInterval)
    {
        //check queue for "empty" state
        DWORD dwPending;
        if (!GetClientPendingMessagesCount(C->ID.value(), dwPending))
        {
            return false;
        }

        if (dwPending > u32(psNET_ServerPending))
        {
            C->stats.dwTimesBlocked++;
            return false;
        }

        UpdateClientStatistic(C);
        // ok
        C->dwTime_LastUpdate = dwTime;
        return true;
    }

    return false;
}

#pragma endregion

// -----------------------------------------------------------------------------

#ifdef XR_MP_BUILD
#include "WinsocksHelper.h"
#include <steam/isteamnetworkingutils.h>

// -----------------------------------------------------------------------------

IPureServer* GServerCallback = nullptr;

void SvSteamNetConnectionStatusChangedCallback(SteamNetConnectionStatusChangedCallback_t *pInfo)
{
    if (GServerCallback)
    {
        GServerCallback->OnStateChange(pInfo, SteamNetworkingSockets());
    }
}

// -----------------------------------------------------------------------------

void IPureServer::_SendTo_LL(ClientID ID, void * data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    const Connection* connection = FindConnection(ID);
    if (!connection || size > k_cbMaxSteamNetworkingSocketsMessageSizeSend)
        return;

    EResult result = connection->sockets->SendMessageToConnection(connection->handle, data, size, dwFlags, nullptr);
    if (result != k_EResultOK)
        Msg("! [NET_Server] Failed to send packet to %u: %d", ID.value(), result);
}

// -----------------------------------------------------------------------------

#pragma region create / destroy listener

bool IPureServer::CreateConnection(GameDescriptionData & game_descr, ConnectionOptions & connectOpt)
{
    SteamDatagramErrMsg errMsg;
    SteamNetworkingIdentity identity;
    identity.Clear();
    identity.SetLocalHost();

    if (!GameNetworkingSockets_Init(&identity, errMsg))
    {
        Msg("! [NET_Server] GameNetworkingSockets_Init failed.  %s", errMsg);
        return false;
    }

    m_pInterface = SteamNetworkingSockets();

    if (m_pInterface == NULL)
    {
        Msg("! [NET_Server] Server interface is NULL");
        GameNetworkingSockets_Kill();
        return false;
    }

    // SETUP SERVER PORT
    SteamNetworkingIPAddr bindServerAddress;
    bindServerAddress.Clear();
    const bool coop = strstr(connect_options.c_str(), "/single") != nullptr;
    if (coop && psNET_CoopMode != NET_COOP_DIRECT_IP)
        bindServerAddress.ParseString("127.0.0.1");
    bindServerAddress.m_port = (uint16)connectOpt.server_port;

    psNET_Port = connectOpt.server_port;

    // SET UPPER LIMIT OF BUFFERED PENDING BYTES TO BE SENT
    SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_SendBufferSize, 24 * 1024 * 1024);

    // SETUP CALLBACK
    SteamNetworkingConfigValue_t opt;
    opt.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, (void*)SvSteamNetConnectionStatusChangedCallback);

    // CREATE LISTENER
    if (!WinsocksHelper::IsUdpPortFree(bindServerAddress.m_port))
    {
        Msg("! [NET_Server] Port %d is already in use", bindServerAddress.m_port);
        return false;
    }

    m_hListenSock = m_pInterface->CreateListenSocketIP(bindServerAddress, 1, &opt);

    if (m_hListenSock == k_HSteamListenSocket_Invalid)
    {
        Msg("! [NET_Server] Failed to listen on port %d", bindServerAddress.m_port);
        return false;
    }

    m_hPollGroup = m_pInterface->CreatePollGroup();
    if (m_hPollGroup == k_HSteamNetPollGroup_Invalid)
    {
        Msg("! [NET_Server] Failed to create poll group");
        return false;
    }

    // set m_game_description
    CopyMemory(&m_game_description, &game_descr, sizeof(game_descr));

    m_server_password = connectOpt.server_pass;
    if (m_server_password.size() >= SteamNetworkingIdentity::k_cchMaxGenericString)
    {
        // Clients pass the password in the identity string, which is limited in size.
        Msg("! [NET_Server] Server password is longer than %d characters, clients will not be able to connect", SteamNetworkingIdentity::k_cchMaxGenericString - 1);
    }
    m_max_players = coop && psNET_CoopMode == NET_COOP_OFFLINE ? 1 :
        (m_bDedicated ? connectOpt.max_players + 1 : connectOpt.max_players);

    Msg("- [NET_Server] created on port %d", bindServerAddress.m_port);
    GServerCallback = this;

    return true;
}

void IPureServer::DestroyConnection()
{
    if (!m_pInterface)
        return;

    DisconnectAll();

    if (m_hListenSock != k_HSteamListenSocket_Invalid)
        m_pInterface->CloseListenSocket(m_hListenSock);

    if (m_hPollGroup != k_HSteamNetPollGroup_Invalid)
        m_pInterface->DestroyPollGroup(m_hPollGroup);

    if (GServerCallback == this)
        GServerCallback = nullptr;

    m_hListenSock = k_HSteamListenSocket_Invalid;
    m_hPollGroup = k_HSteamNetPollGroup_Invalid;
    m_pInterface = nullptr;
    m_server_password.clear();
    GameNetworkingSockets_Kill();
}

#pragma endregion

IPureServer::Connection* IPureServer::FindConnection(ISteamNetworkingSockets* sockets, HSteamNetConnection handle)
{
    auto it = std::find_if(m_players.begin(), m_players.end(),
        [sockets, handle](const Connection& connection) { return connection.sockets == sockets && connection.handle == handle; });
    return it != m_players.end() ? &*it : nullptr;
}

IPureServer::Connection* IPureServer::FindConnection(ClientID id)
{
    auto it = std::find_if(m_players.begin(), m_players.end(),
        [id](const Connection& connection) { return connection.id == id; });
    return it != m_players.end() ? &*it : nullptr;
}

HSteamNetPollGroup IPureServer::GetPollGroup(ISteamNetworkingSockets* sockets)
{
    return sockets == m_pInterface ? m_hPollGroup : k_HSteamNetPollGroup_Invalid;
}

void IPureServer::ProcessCallbacks()
{
    if (m_pInterface)
        m_pInterface->RunCallbacks();
}

void IPureServer::ReceivePackets()
{
    ProcessCallbacks();
    ReceivePackets(m_pInterface, m_hPollGroup);
}

void IPureServer::ReceivePackets(ISteamNetworkingSockets* sockets, HSteamNetPollGroup pollGroup)
{
    if (!sockets || pollGroup == k_HSteamNetPollGroup_Invalid)
        return;

    ISteamNetworkingMessage* messages[256];
    const int count = sockets->ReceiveMessagesOnPollGroup(pollGroup, messages, 256);
    for (int i = 0; i < count; ++i)
    {
        ISteamNetworkingMessage* message = messages[i];
        void* data = message->m_pData;
        const u32 size = message->m_cbSize;
        Connection* connection = FindConnection(sockets, message->m_conn);

        if (connection)
        {
            const ClientID id = connection->id;
            if (size >= 2 * sizeof(u32))
            {
                auto* clientData = static_cast<MSYS_CLIENT_DATA*>(data);
                if (clientData->sign1 == 0x02281488 && clientData->sign2 == 0x01488228)
                {
                    if (size != sizeof(MSYS_CLIENT_DATA) || clientData->engine_version != NET_ENGINE_VERSION)
                    {
                        Msg("! [NET_Server] Incompatible engine network version from connection #%u (server: %08x)",
                            message->m_conn, NET_ENGINE_VERSION);
                        CloseConnection(sockets, message->m_conn, EDetailedReason, "Incompatible engine network version");
                    }
                    else
                        OnClientDataReceived(sockets, message->m_conn, message->m_identityPeer, clientData);
                    message->Release();
                    continue;
                }
            }

            if (GetClientByID(id))
            {
                if (size == sizeof(MSYS_PING))
                {
                    auto* ping = static_cast<MSYS_PING*>(data);
                    if (ping->sign1 == 0x12071980 && ping->sign2 == 0x26111975)
                    {
                        ping->dwTime_Server = TimerAsync(device_timer);
                        IPureServer::SendTo_Buf(id, data, size, net_flags(true, true, false, true));
                        message->Release();
                        continue;
                    }
                }

                MultipacketReciever::RecievePacket(data, size, id.value());
            }
        }

        message->Release();
    }
}

void IPureServer::ProcessConnection(ISteamNetworkingSockets* sockets, SteamNetConnectionStatusChangedCallback_t* pInfo)
{
    if (FindConnection(sockets, pInfo->m_hConn))
    {
        Msg("[NET_Server] Connection already exist");
        return;
    }

    // Check to max players
    if (m_players.size() + 1 >= m_max_players)
    {
        sockets->CloseConnection(pInfo->m_hConn, ESessionFull, "Server is full", false);
        return;
    }
    // Transport handles must not be used as game client IDs (Steam P2P can overlap).
    ClientID id;
    do
        id.set(++m_next_client_id);
    while (!id.value() || id == BroadcastCID || GetClientByID(id) || FindConnection(id));

    m_players.push_back({sockets, pInfo->m_hConn, id});

    ip_address ip;
    string64 ip_str;
    GetIpAddress(pInfo->m_info, ip);
    ip.to_buf(ip_str, sizeof(string64));

    Msg("[NET_Server] Client connecting %s", ip_str);

    // Check banned client
    if (sockets == m_pInterface && GetBannedClient(ip))
    {
        Msg("[NET_Server] Close connection. Player is banned [%s]", ip_str);
        CloseConnection(sockets, pInfo->m_hConn, EPlayerBanned, "You are banned from this server");
        return;
    }

    if (sockets == m_pInterface && !m_ip_filter.is_ip_present(ip.m_data.data))
    {
        Msg("[NET_Server] Close connection. Ip address is not present [%s]", ip_str);
        CloseConnection(sockets, pInfo->m_hConn, EUnknownReason, "IP not allowed");
        return;
    }

    if (sockets == m_pInterface && !IsPasswordValid(pInfo->m_info.m_identityRemote))
    {
        Msg("[NET_Server] Close connection. Incorrect server password");
        CloseConnection(sockets, pInfo->m_hConn, EInvalidPassword);
        return;
    }

    // Try to accept the connection.
    if (sockets->AcceptConnection(pInfo->m_hConn) != k_EResultOK)
    {
        // This could fail.  If the remote host tried to connect, but then
        // disconnected, the connection may already be half closed.  Just
        // destroy whatever we have on our side.
        Msg("[NET_Server] Can't accept connection.  (It was already closed?)");
        CloseConnection(sockets, pInfo->m_hConn, EUnknownReason);
        return;
    }

    // Assign the poll group
    if (!sockets->SetConnectionPollGroup(pInfo->m_hConn, GetPollGroup(sockets)))
    {
        Msg("[NET_Server] Close connection. Failed to set poll group");
        CloseConnection(sockets, pInfo->m_hConn, EUnknownReason);
        return;
    }
}

bool IPureServer::IsPasswordValid(const SteamNetworkingIdentity& identity) const
{
    // Any identity without a generic string means that no password was given.
    const char* password = identity.GetGenericString();
    return xr_strcmp(m_server_password.c_str(), password != nullptr ? password : "") == 0;
}

void IPureServer::OnClientDataReceived(ISteamNetworkingSockets* sockets, HSteamNetConnection connection, const SteamNetworkingIdentity &identity, MSYS_CLIENT_DATA* data)
{
    const Connection* transport = FindConnection(sockets, connection);
    if (!transport)
        return;

    SClientConnectData cl_data;
    cl_data.clientID = transport->id;
    if (sockets != m_pInterface)
    {
        cl_data.guid = identity.GetSteamID64();
        if (!cl_data.guid || (cl_data.guid & NET_LAN_GUID_FLAG))
        {
            CloseConnection(sockets, connection, EDetailedReason, "Invalid Steam identity");
            return;
        }
    }
    else if (data->guid && !(data->guid & NET_LAN_GUID_FLAG))
    {
        SteamNetConnectionInfo_t info;
        if (sockets->GetConnectionInfo(connection, &info) && IsTrustedLANAddress(info.m_addrRemote))
            cl_data.guid = data->guid | NET_LAN_GUID_FLAG;
    }

    if (GetClientByID(cl_data.clientID) != nullptr)
    {
        Msg("! [NET_Server] Repeated client data from connection #%u is ignored", connection);
        return;
    }

    // The strings come from the network and may have no terminator.
    data->name[sizeof(data->name) - 1] = 0;
    data->pass[sizeof(data->pass) - 1] = 0;
    data->server_pass[sizeof(data->server_pass) - 1] = 0;

    if (sockets == m_pInterface ? !IsPasswordValid(identity) : m_server_password != data->server_pass)
    {
        Msg("[NET_Server] Close connection. Incorrect server password");
        CloseConnection(sockets, connection, EInvalidPassword);
        return;
    }

    xr_strcpy(cl_data.name, data->name);
    xr_strcpy(cl_data.pass, data->pass);
    FinishConnection(cl_data);
}

void IPureServer::FinishConnection(SClientConnectData &cl_data)
{
    // Send the transport description before AttachClient starts the game handshake.
    MSYS_GAME_DESCRIPTION sys_gd;
    sys_gd.sign1 = 0x02281488;
    sys_gd.sign2 = 0x01488228;
    CopyMemory(&sys_gd.data, &m_game_description, sizeof(m_game_description));

    _SendTo_LL(cl_data.clientID, &sys_gd, sizeof(sys_gd), net_flags(true, true, false, false));
    AttachClient(&cl_data);
}


void IPureServer::OnStateChange(SteamNetConnectionStatusChangedCallback_t* pInfo, ISteamNetworkingSockets* sockets)
{
    if (!pInfo || !sockets || GetPollGroup(sockets) == k_HSteamNetPollGroup_Invalid)
        return;

    switch (pInfo->m_info.m_eState)
    {
    case k_ESteamNetworkingConnectionState_Connecting:
        ProcessConnection(sockets, pInfo);
        break;

    case k_ESteamNetworkingConnectionState_ClosedByPeer:
    case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
        if (pInfo->m_eOldState == k_ESteamNetworkingConnectionState_Connected)
        {
            // m_szConnectionDescription contains the remote identity, which holds the server password.
            ip_address ip;
            GetIpAddress(pInfo->m_info, ip);

            if (pInfo->m_info.m_eState == k_ESteamNetworkingConnectionState_ProblemDetectedLocally)
            {
                Msg("[NET_Server] Connection #%u [%s] problem detected locally, reason %d: %s\n",
                    pInfo->m_hConn,
                    ip.to_string().c_str(),
                    pInfo->m_info.m_eEndReason,
                    pInfo->m_info.m_szEndDebug
                );
            }
            else
            {
                Msg("[NET_Server] Connection #%u [%s] closed by peer, reason %d: %s\n",
                    pInfo->m_hConn,
                    ip.to_string().c_str(),
                    pInfo->m_info.m_eEndReason,
                    pInfo->m_info.m_szEndDebug
                );
            }
        }

        // ProcessConnection takes a slot before the handshake ends, so it must be freed in any old state.
        CloseConnection(sockets, pInfo->m_hConn, EUnknownReason);
        break;

    case k_ESteamNetworkingConnectionState_None:
        // NOTE: We will get callbacks here when we destroy connections.  You can ignore these.
        break;

    case k_ESteamNetworkingConnectionState_Connected:
        // NOTE: We will get a callback immediately after accepting the connection.
        // Since we are the server, we can ignore this, it's not news to us.
        break;

    default:
        Msg("! [NET_Server] unknown steam connection state %d", pInfo->m_info.m_eState);
        break;
    }
}

// -----------------------------------------------------------------------------

#pragma region client disconnect

void IPureServer::DisconnectAll()
{
    while (!m_players.empty())
        CloseConnection(m_players.back().sockets, m_players.back().handle, EServerShutdown);

}

bool IPureServer::DisconnectClient(IClient* client, LPCSTR detail, enmDisconnectReason reason)
{
    if (!client)
        return false;

    const Connection* connection = FindConnection(client->ID);
    if (!connection)
        return false;

    ip_address address{};
    if (reason == EDetailedReason && (!client->guid || (client->guid & NET_LAN_GUID_FLAG)) && GetClientAddress(client->ID, address) &&
        address.m_data.data && GetBannedClient(address))
    {
        reason = EPlayerBanned;
        detail = "You are banned from this server";
    }
    CloseConnection(connection->sockets, connection->handle, reason, detail);
    return true;
}

void IPureServer::CloseConnection(ISteamNetworkingSockets* sockets, HSteamNetConnection handle, enmDisconnectReason reason, LPCSTR detail)
{
    const Connection* connection = FindConnection(sockets, handle);
    if (!connection)
        return;

    const ClientID id = connection->id;
    m_players.erase(std::find_if(m_players.begin(), m_players.end(),
        [sockets, handle](const Connection& entry) { return entry.sockets == sockets && entry.handle == handle; }));

    sockets->CloseConnection(handle, reason, detail, false);
    DestroyClient(id);
}

void IPureServer::DestroyClient(ClientID clientId)
{
    xrCriticalSectionGuard message_guard(csMessage);
    xrCriticalSectionGuard guard(csPlayers);
    IClient* tmp_client = GetClientByID(clientId);

    if (tmp_client)
    {
        tmp_client->flags.bConnected = false;
        tmp_client->flags.bReconnect = false;
        OnCL_Disconnected(tmp_client);
        // real destroy
        DetachClient(tmp_client);
    }
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region ip address

void IPureServer::GetIpAddress(SteamNetConnectionInfo_t & info, ip_address & out)
{
    string64 ip_str;
    info.m_addrRemote.ToString(ip_str, sizeof(string64), false);
    out.set(ip_str);
}

bool IPureServer::GetClientAddress(ClientID ID, ip_address& address, DWORD* pPort)
{
    SteamNetConnectionInfo_t info;
    const Connection* connection = FindConnection(ID);
    if (!connection || !connection->sockets->GetConnectionInfo(connection->handle, &info))
    {
        return false;
    }

    if (pPort != NULL)
    {
        *pPort = info.m_addrRemote.m_port;
    }

    GetIpAddress(info, address);

    return true;
}

#pragma endregion

// -----------------------------------------------------------------------------

bool IPureServer::GetClientPendingMessagesCount(ClientID ID, DWORD & dwPending)
{
    const Connection* connection = FindConnection(ID);
    SteamNetConnectionRealTimeStatus_t status;
    if (connection && connection->sockets->GetConnectionRealTimeStatus(connection->handle, &status, 0, nullptr) == k_EResultOK)
    {
        dwPending = GetPendingPacketsCount(status);
        return true;
    }

    return false;
}

// -----------------------------------------------------------------------------

void IPureServer::UpdateClientStatistic(IClient* C)
{
    const Connection* connection = FindConnection(C->ID);
    SteamNetConnectionRealTimeStatus_t status;
    if (!connection || connection->sockets->GetConnectionRealTimeStatus(connection->handle, &status, 0, nullptr) != k_EResultOK)
    {
        return;
    }
    C->stats.Update(status);
}

#endif
