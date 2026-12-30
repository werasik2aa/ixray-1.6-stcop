#include "stdafx.h"
#include "NET_Server.h"
#include "IBannedClient.h"
#include "IClient.h"
#include "NET_Log.h"


XRNETSERVER_API ClientID BroadcastCID(0xffffffff);
XRNETSERVER_API int psNET_ServerUpdate = 30; // FPS
XRNETSERVER_API int psNET_ServerPending = 3;
XRNETSERVER_API bool psNET_direct_connect = false;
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

#ifdef DEBUG
    sender_functor_invoked = false;
#endif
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
    strncpy_s(out.session_name, options, _min(length, sizeof(out.session_name) - 1));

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
    const char* options = *session_name;
    connect_options = session_name;
    if (!DirectConnectionConfigured)
    {
        DirectConnection = strstr(options, "/single") != nullptr;
        DirectConnectionConfigured = true;
    }


    // Parse options
    ConnectionOptions connectOpt;
    ParseConnectionOptions(options, connectOpt);

    if (!UseDirectConnection())
    {
        // Clients may come as soon as the listener is created, so the lists must be ready by then.
        BannedList_Load();
        IpList_Load();

        if (!CreateConnection(game_descr, connectOpt))
        {
            // The listener may be created only in part.
            DestroyConnection();
            return false;
        }
    }
    else
    {
        m_game_description = game_descr;
    }

    return true;
}

void IPureServer::Disconnect()
{
    DestroyConnection();

    if (!UseDirectConnection())
    {
        BannedList_Save();
        IpList_Unload();
    }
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
    ip_address ClAddress;
    GetClientAddress(C->ID, ClAddress);
    BanAddress(ClAddress, BanTime);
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
    struct StatsClearFunctor
    {
        static void Clear(IClient* client)
        {
            client->stats.Clear();
        }
    };
    net_players.ForEachClientDo(StatsClearFunctor::Clear);
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region disconnect

bool IPureServer::DisconnectAddress(const ip_address & Address, const char* reason)
{
    u32 players_count = net_players.ClientsCount();
    buffer_vector<IClient*> PlayersToDisconnect(
        _alloca(players_count * sizeof(IClient*)),
        players_count
    );
    struct ToDisconnectFillerFunctor
    {
        BaseServer* m_owner;
        buffer_vector<IClient*>* dest;
        ip_address const* address_to_disconnect;
        ToDisconnectFillerFunctor(BaseServer* owner, buffer_vector<IClient*>* dest_disconnect, ip_address const* address) :
            m_owner(owner), dest(dest_disconnect), address_to_disconnect(address)
        {}
        void operator()(IClient* client)
        {
            ip_address tmp_address;
            m_owner->GetClientAddress(client->ID, tmp_address);
            if (*address_to_disconnect == tmp_address)
            {
                dest->push_back(client);
            }
        }
    };
    ToDisconnectFillerFunctor tmp_functor(this, &PlayersToDisconnect, &Address);
    net_players.ForEachClientDo(tmp_functor);

    buffer_vector<IClient*>::iterator it = PlayersToDisconnect.begin();
    buffer_vector<IClient*>::iterator it_e = PlayersToDisconnect.end();

    for (; it != it_e; ++it)
    {
        DisconnectClient(*it, reason);
    }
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

    struct LocalSenderFunctor
    {
        static void FlushBuffer(IClient* client)
        {
            client->MultipacketSender::FlushSendBuffer(0);
        }
    };

    net_players.ForEachClientDo(
        LocalSenderFunctor::FlushBuffer
    );
}

void IPureServer::SendTo_Buf(ClientID id, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    IClient* tmp_client = net_players.GetFoundClient(
        ClientIdSearchPredicate(id));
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
    struct ClientExcluderPredicate
    {
        ClientID id_to_exclude;
        ClientExcluderPredicate(ClientID exclude) :
            id_to_exclude(exclude)
        {}
        bool operator()(IClient* client)
        {
            if (client->ID == id_to_exclude)
                return false;
            if (!client->flags.bConnected)
                return false;
            return true;
        }
    };
    struct ClientSenderFunctor
    {
        BaseServer* m_owner;
        void* m_data;
        u32 m_size;
        u32 m_dwFlags;
        ClientSenderFunctor(BaseServer* owner, void* data, u32 size, u32 dwFlags) :
            m_owner(owner), m_data(data), m_size(size), m_dwFlags(dwFlags)
        {}
        void operator()(IClient* client)
        {
            m_owner->SendTo_LL(client->ID, m_data, m_size, m_dwFlags);
        }
    };
    ClientSenderFunctor temp_functor(this, data, size, dwFlags);
    net_players.ForFoundClientsDo(ClientExcluderPredicate(exclude), temp_functor);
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
    if (data_size >= NET_PacketSizeLimit) {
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
            csMessage.Enter();
            u32 result = OnMessage(msg.P, msg.Id);
            csMessage.Leave();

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

    if (UseDirectConnection())
    {
        UpdateClientStatistic(C);
        C->dwTime_LastUpdate = dwTime;
        dwInterval = 1000;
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
    m_bServerClientConnected = false;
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
            if (size == sizeof(MSYS_CLIENT_DATA))
            {
                auto* clientData = static_cast<MSYS_CLIENT_DATA*>(data);
                if (clientData->sign1 == 0x02281488 && clientData->sign2 == 0x01488228)
                {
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
    if (m_players.size() >= m_max_players)
    {
        sockets->CloseConnection(pInfo->m_hConn, ESessionFull, nullptr, false);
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
        CloseConnection(sockets, pInfo->m_hConn, EPlayerBanned);
        return;
    }

    // First connected client is SV_Client so if it is NULL then this server client tries to connect ;)
    // The identity is only a claim of the remote side, so the address must be local as well.
    bool bServerClient = sockets == m_pInterface && !SV_Client && pInfo->m_info.m_identityRemote.IsLocalHost() && pInfo->m_info.m_addrRemote.IsLocalHost();

    if (sockets == m_pInterface && !bServerClient && !m_ip_filter.is_ip_present(ip.m_data.data))
    {
        Msg("[NET_Server] Close connection. Ip address is not present [%s]", ip_str);
        CloseConnection(sockets, pInfo->m_hConn, EUnknownReason);
        return;
    }

    // Check server password
    if (sockets == m_pInterface && !bServerClient && !IsPasswordValid(pInfo->m_info.m_identityRemote))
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

void IPureServer::AddPendingClient(SClientConnectData & cl_data)
{
    auto pending_client_it = std::find_if(m_pending_clients.cbegin(), m_pending_clients.cend(),
        [&](const auto &data) {
            return data.clientID == cl_data.clientID;
        }
    );
    if (pending_client_it == m_pending_clients.cend())
    {
        m_pending_clients.push_back(cl_data);
    }
}

void IPureServer::HandlePendingClients()
{
    if (m_pending_clients.empty())
        return;

    for (auto &cl_data : m_pending_clients)
        FinishConnection(cl_data);

    m_pending_clients.clear();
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
        cl_data.steam_id = identity.GetSteamID64();

    if (GetClientByID(cl_data.clientID) != nullptr)
    {
        Msg("! [NET_Server] Repeated client data from connection #%u is ignored", connection);
        return;
    }

    // The strings come from the network and may have no terminator.
    data->name[sizeof(data->name) - 1] = 0;
    data->pass[sizeof(data->pass) - 1] = 0;
    data->server_pass[sizeof(data->server_pass) - 1] = 0;

    SteamNetConnectionInfo_t info;
    const bool is_local_peer = sockets == m_pInterface && identity.IsLocalHost()
        && sockets->GetConnectionInfo(connection, &info)
        && info.m_addrRemote.IsLocalHost();

    if (is_local_peer && data->process_id == Platform::GetCurrentProcessId())
    { // if server client
        cl_data.process_id = data->process_id;
        xr_strcpy(cl_data.name, data->name);
        xr_strcpy(cl_data.pass, data->pass);

        FinishConnection(cl_data);
        m_bServerClientConnected = true;
        Msg("- [NET_Server] server client connected");

        HandlePendingClients(); // Finish connection for all pending clients
    }
    else
    {
        // ProcessConnection lets a local peer in without a password before the server client appears.
        if (sockets == m_pInterface ? !IsPasswordValid(identity) : m_server_password != data->server_pass)
        {
            Msg("[NET_Server] Close connection. Incorrect server password");
            CloseConnection(sockets, connection, EInvalidPassword);
            return;
        }

        // process_id stays 0: xrServer takes a matching id for the server client.
        xr_strcpy(cl_data.name, data->name);
        xr_strcpy(cl_data.pass, data->pass);

        if (m_bServerClientConnected)
            FinishConnection(cl_data);
        else
            AddPendingClient(cl_data);
    }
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

    m_pending_clients.clear();
}

bool IPureServer::DisconnectClient(IClient* client, LPCSTR reason)
{
    if (!client)
        return false;

    const Connection* connection = FindConnection(client->ID);
    if (!connection)
        return false;

    CloseConnection(connection->sockets, connection->handle, EDetailedReason, reason);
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

    auto pending = std::find_if(m_pending_clients.begin(), m_pending_clients.end(),
        [id](const SClientConnectData& client) { return client.clientID == id; });
    if (pending != m_pending_clients.end())
        m_pending_clients.erase(pending);

    sockets->CloseConnection(handle, reason, detail, false);
    DestroyClient(id);
}

void IPureServer::DestroyClient(ClientID clientId)
{
    IClient* tmp_client = net_players.GetFoundClient(
        ClientIdSearchPredicate(clientId)
    );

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
