#include "stdafx.h"
#include "NET_Client.h"

// -----------------------------------------------------------------------------
// global

XRNETSERVER_API Flags32 psNET_Flags = { 0 };
XRNETSERVER_API int psNET_ClientUpdate = 30; // FPS
XRNETSERVER_API int psNET_ClientPending = 2;
XRNETSERVER_API char psNET_Name[32] = "Player";

//------------------------------------------------------------------------------
IPureClient::IPureClient(CTimer * timer) : net_Statistic(timer)
{
    device_timer = timer;

    net_TimeDelta_User = 0;
    net_Time_LastUpdate = 0;
    net_TimeDelta = 0;
}

// -----------------------------------------------------------------------------
IPureClient::~IPureClient()
{
    DestroyConnection();
}

// -----------------------------------------------------------------------------
#pragma region connect / disconnect
void IPureClient::ParseConnectionOptions(const char* options, ClientConnectionOptions& out)
{
    const char* end = strchr(options, '/');
    const size_t length = end ? size_t(end - options) : xr_strlen(options);
    strncpy_s(out.server_name, options, _min(length, sizeof(out.server_name) - 1));

    // SERVER PASSWORD
    if (strstr(options, "psw="))
    {
        const char* PSW = strstr(options, "psw=") + 4;
        if (strchr(PSW, '/'))
            strncpy_s(out.server_pass, PSW, strchr(PSW, '/') - PSW);
        else
            xr_strcpy(out.server_pass, PSW);
    }

    // USER NAME
    if (strstr(options, "name="))
    {
        const char* NM = strstr(options, "name=") + 5;
        if (strchr(NM, '/'))
            strncpy_s(out.user_name, NM, strchr(NM, '/') - NM);
        else
            xr_strcpy(out.user_name, NM);
    }

    // USER PASSWORD
    if (strstr(options, "pass="))
    {
        const char* UP = strstr(options, "pass=") + 5;
        if (strchr(UP, '/'))
            strncpy_s(out.user_pass, UP, strchr(UP, '/') - UP);
        else
            xr_strcpy(out.user_pass, UP);
    }

    // SERVER PORT
    out.sv_port = START_PORT_LAN_SV;
    if (strstr(options, "port="))
    {
        string64 portstr;
        xr_strcpy(portstr, strstr(options, "port=") + 5);
        if (strchr(portstr, '/')) *strchr(portstr, '/') = 0;
        out.sv_port = atol(portstr);
        clamp(out.sv_port, int(START_PORT), int(END_PORT));
    }

    // CLIENT PORT
    out.bClPortWasSet = false;
    out.cl_port = START_PORT_LAN_CL;
    if (strstr(options, "portcl="))
    {
        string64 portstr;
        xr_strcpy(portstr, strstr(options, "portcl=") + 7);
        if (strchr(portstr, '/')) *strchr(portstr, '/') = 0;
        out.cl_port = atol(portstr);
        clamp(out.cl_port, int(START_PORT), int(END_PORT));
        out.bClPortWasSet = true;
    }
}

bool IPureClient::Connect(const char* options)
{
    R_ASSERT(options);

    net_Disconnected = false;

    if (!UseDirectConnection())
    {
        ClientConnectionOptions connectOpt;
        ParseConnectionOptions(options, connectOpt);

        net_Connected = EnmConnectionWait;
        net_Syncronised = false;
        net_Disconnected = false;

        bool success = CreateConnection(connectOpt);
        if (!success)
        {
            DestroyConnection();
            return false;
        }

    } // direct connection

    // Sync
    net_TimeDelta = 0;
    return true;
}

void IPureClient::Disconnect()
{
    net_Connected = EnmConnectionWait;
    net_Syncronised = false;

    DestroyConnection();
}

#pragma endregion

// -----------------------------------------------------------------------------
#pragma region recieve
void IPureClient::OnMessage(void * data, u32 size)
{
    // One of the messages - decompress it
    net_Queue.Lock();
    NET_Packet* P = net_Queue.Create();

    P->construct(data, size);
    P->timeReceive = timeServer_Async();

    u16 m_type;
    P->r_begin(m_type);
    net_Queue.Unlock();
}
void IPureClient::ReceiveLocalPacket(const void* data, u32 size)
{
    _Recieve(data, size, 0);
}
#pragma endregion

// -----------------------------------------------------------------------------
#pragma region send
void IPureClient::_SendTo_LL(const void* data, u32 size, u32 flags, u32 timeout)
{
    if (net_Disconnected)
        return;

    SendTo_LL(const_cast<void*>(data), size, flags, timeout);
}


void IPureClient::Send(NET_Packet& packet, u32 dwFlags, u32 dwTimeout)
{
    MultipacketSender::SendPacket(packet.B.data.data(), packet.B.data.size(), dwFlags, dwTimeout);
}

void IPureClient::Flush_Send_Buffer()
{
    MultipacketSender::FlushSendBuffer(0);
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region time correct
bool IPureClient::net_Syncronize()
{
    if (UseDirectConnection())
    {
        net_Syncronised = true;
        return true;
    }

    if (!IsConnectionInit() || net_Disconnected)
        return false;

    MSYS_PING ping = {};
    ping.sign1 = 0x12071980;
    ping.sign2 = 0x26111975;
    ping.dwTime_ClientSend = TimerAsync(device_timer);
    m_sync_request_time = ping.dwTime_ClientSend;
    net_Syncronised = false;
    return SendPingMessage(ping);
}

void IPureClient::_Recieve(const void* data, u32 data_size, u32 /*param*/)
{
    MSYS_PING* cfg = (MSYS_PING*)data;
    net_Statistic.dwBytesReceived += data_size;

    if ((data_size >= 2 * sizeof(u32))
        && (cfg->sign1 == 0x12071980)
        && (cfg->sign2 == 0x26111975)
        )
    {
        // Internal system message
        if (data_size == (u32)sizeof(MSYS_PING))
        {
            if (net_Syncronised || cfg->dwTime_ClientSend != m_sync_request_time)
                return;

            const u32 now = TimerAsync(device_timer);
            const u32 roundTrip = now - cfg->dwTime_ClientSend;
            net_TimeDelta = s32(cfg->dwTime_Server + roundTrip / 2 - now);
            net_Syncronised = true;
            return;
        }

        if (data_size == sizeof(MSYS_CONFIG))
        {
            net_Connected = EnmConnectionCompleted;
            return;
        }
        Msg("! Unknown system message");
        return;
    }
    else if (net_Connected == EnmConnectionCompleted)
    {
        OnMessage(const_cast<void*>(data), data_size);
    }
}
#pragma endregion

// -----------------------------------------------------------------------------
#pragma region bandwidth
bool IPureClient::net_HasBandwidth()
{
    u32 dwTime = TimeGlobal(device_timer);
    u32 dwInterval = 0;
    if (net_Disconnected)
        return false;

    if (psNET_ClientUpdate != 0) dwInterval = 1000 / psNET_ClientUpdate;
    if (psNET_Flags.test(NETFLAG_MINIMIZEUPDATES)) dwInterval = 1000; // approx 3 times per second

    if (UseDirectConnection())
    {
        if (0 != psNET_ClientUpdate && (dwTime - net_Time_LastUpdate) > dwInterval)
        {
            net_Time_LastUpdate = dwTime;
            return true;
        }
    }
    else if (0 != psNET_ClientUpdate && (dwTime - net_Time_LastUpdate) > dwInterval)
    {
        R_ASSERT(IsConnectionInit());

        // check queue for "empty" state
        DWORD dwPending = 0;
        if (!GetPendingMessagesCount(dwPending))
        {
            return false;
        }

        if (dwPending > u32(psNET_ClientPending))
        {
            net_Statistic.dwTimesBlocked++;
            return false;
        }

        UpdateStatistic();

        // ok
        net_Time_LastUpdate = dwTime;
        return true;
    }

    return false;
}
#pragma endregion

#ifdef XR_MP_BUILD
#include "NET_Server.h"
#include "ip_address.h"
#include "WinsocksHelper.h"
#include <steam/isteamnetworkingutils.h>

IPureClient* GClientCallback = nullptr;

void ClSteamNetConnectionStatusChangedCallback(SteamNetConnectionStatusChangedCallback_t *pInfo)
{
    if (GClientCallback)
    {
        GClientCallback->OnStateChange(pInfo, SteamNetworkingSockets());
    }
}

// -----------------------------------------------------------------------------

#pragma region connect / disconnect

bool IPureClient::CreateConnection(ClientConnectionOptions & connectOpt)
{
    m_bWasConnected = false;
    m_bGameDescriptionRecieved = false;
    m_bServerClient = false;
    m_steamTransport = false;
    m_pInterface = SteamNetworkingSockets();

    if (m_pInterface != nullptr)
    {
        // server client
        SteamNetworkingIdentity identity;
        m_pInterface->GetIdentity(&identity);
        R_ASSERT2(identity.IsLocalHost(), "! [NET_Client] Interface is initialized and identity is not localhost!");
        m_bServerClient = true;
    }
    else
    {
        SteamNetworkingIdentity identity;
        identity.Clear();
        if (!identity.SetGenericString(connectOpt.server_pass))
        {
            Msg("! [NET_Client] server password is too long!");
            return false;
        }

        SteamDatagramErrMsg errMsg;
        if (!GameNetworkingSockets_Init(&identity, errMsg))
        {
            Msg("! [NET_Client] GameNetworkingSockets_Init failed.  %s", errMsg);
            return false;
        }

        m_pInterface = SteamNetworkingSockets();

        if (m_pInterface == nullptr)
        {
            Msg("! [NET_Client] Server interface is NULL");
            return false;
        }
    }

    SteamNetworkingIPAddr serverAddr;
    serverAddr.Clear();

    int sv_port = connectOpt.sv_port;
    //if (stricmp(connectOpt.server_name, "localhost") == 0) // 127.0.0.1 ?!
    //{
    //	serverAddr.SetIPv6LocalHost((uint16)sv_port);
    //}
    //else
    {
        serverAddr.ParseString(connectOpt.server_name);
        serverAddr.m_port = (uint16)sv_port;

        // TRY GET HOSTNAME
        if (!serverAddr.IsIPv4())
        {
            uint32 ip = WinsocksHelper::GetIpAddress(connectOpt.server_name);
            if (ip == 0)
            {
                Msg("[NET_Client] Incorrect server address %s", connectOpt.server_name);
                OnInvalidHost();
                return false;
            }
            serverAddr.Clear();
            serverAddr.SetIPv4(ip, (uint16)sv_port);
        }
    }

    char szAddr[SteamNetworkingIPAddr::k_cchMaxString];
    serverAddr.ToString(szAddr, sizeof(szAddr), true);
    Msg("[NET_Client] Connecting to server at %s", szAddr);

    SteamNetworkingConfigValue_t opt;
    opt.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, (void*)ClSteamNetConnectionStatusChangedCallback);

    m_hConnection = m_pInterface->ConnectByIPAddress(serverAddr, 1, &opt);
    if (m_hConnection == k_HSteamNetConnection_Invalid)
    {
        Msg("! [NET_Client] Failed to create connection");
        return false;
    }

    m_user_name = connectOpt.user_name;
    m_user_pass = connectOpt.user_pass;
    m_server_pass = connectOpt.server_pass;

    Msg("- [NET_Client] connect created");
    GClientCallback = this;

    return true;
}

void IPureClient::DestroyConnection()
{
    net_Disconnected = true;
    if (!m_pInterface)
        return;

    if (m_hConnection != k_HSteamNetConnection_Invalid)
        m_pInterface->CloseConnection(m_hConnection, 0, nullptr, false);

    if (GClientCallback == this)
        GClientCallback = nullptr;

    m_hConnection = k_HSteamNetConnection_Invalid;
    m_pInterface = nullptr;
    m_user_name.clear();
    m_user_pass.clear();
    m_server_pass.clear();

    if (!m_bServerClient && !m_steamTransport)
        GameNetworkingSockets_Kill();
}

#pragma endregion

void IPureClient::ReceivePackets()
{
    if (!m_pInterface || m_hConnection == k_HSteamNetConnection_Invalid)
        return;

    ProcessCallbacks();
    if (!m_pInterface)
        return;

    ISteamNetworkingMessage* messages[256];
    const int count = m_pInterface->ReceiveMessagesOnConnection(m_hConnection, messages, 256);
    for (int i = 0; i < count; ++i)
    {
        ISteamNetworkingMessage* message = messages[i];
        void* data = message->m_pData;
        const u32 size = message->m_cbSize;
        if (!HasSessionName() && size == sizeof(MSYS_GAME_DESCRIPTION))
        {
            const auto* description = static_cast<const MSYS_GAME_DESCRIPTION*>(data);
            if (description->sign1 == 0x02281488 && description->sign2 == 0x01488228)
            {
                m_game_description = description->data;
                m_game_description.map_name[sizeof(m_game_description.map_name) - 1] = 0;
                m_game_description.map_version[sizeof(m_game_description.map_version) - 1] = 0;
                m_game_description.download_url[sizeof(m_game_description.download_url) - 1] = 0;
                m_bGameDescriptionRecieved = true;
                message->Release();
                continue;
            }
        }

        MultipacketReciever::RecievePacket(data, size);
        message->Release();
    }
}

void IPureClient::ProcessCallbacks()
{
    if (m_pInterface)
        m_pInterface->RunCallbacks();
}

void IPureClient::OnStateChange(SteamNetConnectionStatusChangedCallback_t* pInfo, ISteamNetworkingSockets* sockets)
{
    if (!pInfo || sockets != m_pInterface || pInfo->m_hConn != m_hConnection)
        return;

    switch (pInfo->m_info.m_eState)
    {
    case k_ESteamNetworkingConnectionState_ClosedByPeer:
    case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
    {
        if (pInfo->m_info.m_eState == k_ESteamNetworkingConnectionState_ClosedByPeer)
        {
            Msg("[NET_Client] ClosedByPeer");
        }
        else if (pInfo->m_info.m_eState == k_ESteamNetworkingConnectionState_ProblemDetectedLocally)
        {
            Msg("[NET_Client] ProblemDetectedLocally");
            SteamNetConnectionInfo_t info;
            m_pInterface->GetConnectionInfo(m_hConnection, &info);
            Msg("Connection closed locally. Reason: %d (%s)\n", info.m_eEndReason, info.m_szEndDebug);
        }

        net_Connected = EnmConnectionFails;
        net_Disconnected = true;

        switch (pInfo->m_info.m_eEndReason)
        {
        case k_ESteamNetConnectionEnd_Misc_Timeout:
            if (m_bWasConnected)
                OnSessionTerminate("st_lost_connection");
            else
                OnInvalidHost();
            break;
        case EUnknownReason:
            OnSessionTerminate("Unknown");
            break;
        case EPlayerBanned:
            OnSessionTerminate("Banned");
            break;
        case EServerShutdown:
            OnSessionTerminate("st_server_shutdown");
            break;
        case EDetailedReason:
            OnSessionTerminate(pInfo->m_info.m_szEndDebug);
            break;
        case EInvalidPassword:
            OnInvalidPassword();
            break;
        case ESessionFull:
            OnSessionFull();
            break;
        default:
            OnSessionTerminate(pInfo->m_info.m_szEndDebug);
            break;
        }
    }
    break;
    case k_ESteamNetworkingConnectionState_Connected:
        Msg("[NET_Client] Connected to server");
        m_bWasConnected = true;
        SendClientData();
        break;
    case k_ESteamNetworkingConnectionState_None:
        // NOTE: We will get callbacks here when we destroy connections.  You can ignore these.
        break;
    case k_ESteamNetworkingConnectionState_Connecting:
        // NOTE: We will get this callback when we start connecting. We can ignore this.
        break;
    default:
        Msg("! [NET_Client] unknown steam connection state %d", pInfo->m_info.m_eState);
        break;
    }
}

// -----------------------------------------------------------------------------

void IPureClient::SendClientData()
{
    MSYS_CLIENT_DATA client_data = {};
    client_data.sign1 = 0x02281488;
    client_data.sign2 = 0x01488228;
    client_data.process_id = Platform::GetCurrentProcessId();
    xr_strcpy(client_data.name, m_user_name.c_str());
    xr_strcpy(client_data.pass, m_user_pass.c_str());
    xr_strcpy(client_data.server_pass, m_server_pass.c_str());

    SendTo_LL(&client_data, sizeof(MSYS_CLIENT_DATA), net_flags(true, true, false, false));
}

// -----------------------------------------------------------------------------

#pragma region send

void IPureClient::SendTo_LL(void * data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    if (!m_pInterface || m_hConnection == k_HSteamNetConnection_Invalid || net_Disconnected ||
        size > k_cbMaxSteamNetworkingSocketsMessageSizeSend)
        return;

    net_Statistic.dwBytesSended += size;

    EResult result = m_pInterface->SendMessageToConnection(m_hConnection, data, size, dwFlags, nullptr);
    if (result != k_EResultOK)
    {
        //Msg("! [NET_Client] ERROR: Failed to send net-packet, reason: %d", result);
    }
}

bool IPureClient::SendPingMessage(MSYS_PING & clPing)
{
    if (!m_pInterface || m_hConnection == k_HSteamNetConnection_Invalid)
        return false;

    EResult result = m_pInterface->SendMessageToConnection(
        m_hConnection,
        (void*)(&clPing),
        sizeof(clPing),
        k_nSteamNetworkingSend_ReliableNoNagle,
        nullptr
    );

    return result == k_EResultOK;
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region statistic

void IPureClient::UpdateStatistic()
{
    SteamNetConnectionRealTimeStatus_t status;
    if (!m_pInterface || m_hConnection == k_HSteamNetConnection_Invalid ||
        m_pInterface->GetConnectionRealTimeStatus(m_hConnection, &status, 0, nullptr) != k_EResultOK)
    {
        return;
    }
    net_Statistic.Update(status);
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region pending messages

bool IPureClient::GetPendingMessagesCount(DWORD& dwPending)
{
    if (!m_pInterface || m_hConnection == k_HSteamNetConnection_Invalid)
        return false;

    SteamNetConnectionRealTimeStatus_t pStatus;
    if (m_pInterface->GetConnectionRealTimeStatus(m_hConnection, &pStatus, 0, nullptr) == k_EResultOK)
    {
        dwPending = GetPendingPacketsCount(pStatus);
        return true;
    }

    return false;
}

#pragma endregion

// -----------------------------------------------------------------------------

#pragma region ip address


void IPureClient::GetIpAddress(SteamNetConnectionInfo_t & info, ip_address & out)
{
    string64 ip_str;
    info.m_addrRemote.ToString(ip_str, sizeof(string64), false);
    out.set(ip_str);
}

bool IPureClient::GetServerAddress(ip_address& pAddress, DWORD* pPort)
{
    if (pPort)
        *pPort = 0;
    if (!m_pInterface || m_hConnection == k_HSteamNetConnection_Invalid)
        return false;

    SteamNetConnectionInfo_t pInfo;
    if (m_pInterface->GetConnectionInfo(m_hConnection, &pInfo))
    {
        GetIpAddress(pInfo, pAddress);
        if (pPort)
            *pPort = pInfo.m_addrRemote.m_port;
        return true;
    }

    return false;
}

#pragma endregion

// -----------------------------------------------------------------------------

#endif
