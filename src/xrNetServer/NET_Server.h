#pragma once
#include "NET_Shared.h"
#include "ip_filter.h"
#include "PlayersMonitor.h"
#include "IClient.h"
#include "ServerConnectionOptions.h"

#ifdef XR_MP_BUILD
#include <steam/steamnetworkingsockets.h>
enum enmDisconnectReason
{
    EUnknownReason = k_ESteamNetConnectionEnd_App_Min + 1,
    EDetailedReason = k_ESteamNetConnectionEnd_App_Min + 2,
    EInvalidPassword = k_ESteamNetConnectionEnd_App_Min + 3,
    ESessionFull = k_ESteamNetConnectionEnd_App_Min + 4,
    EPlayerBanned = k_ESteamNetConnectionEnd_App_Min + 5,
    EServerShutdown = k_ESteamNetConnectionEnd_App_Min + 6
};

#endif

class CServerInfo;
class IBannedClient;
struct ip_address;

// -----------------------------------------------------------------------------

class XRNETSERVER_API IServerStatistic
{
public:
    void clear()
    {
        bytes_out = bytes_out_real = 0;
        bytes_in = bytes_in_real = 0;

        dwBytesSended = 0;
        dwSendTime = 0;
        dwBytesPerSec = 0;
    }

    u32 bytes_out, bytes_out_real;
    u32 bytes_in, bytes_in_real;

    u32 dwBytesSended;
    u32 dwSendTime;
    u32 dwBytesPerSec;
};

// -----------------------------------------------------------------------------

struct ClientIdSearchPredicate
{
    ClientID clientId;
    ClientIdSearchPredicate(ClientID clientIdToSearch) :
        clientId(clientIdToSearch)
    {
    }
    inline bool operator()(IClient* client) const
    {
        return client->ID == clientId;
    }
};

// -----------------------------------------------------------------------------
struct ServerMessage
{
    NET_Packet P;
    ClientID Id;

    ServerMessage(const void* data, u32 data_size, u32 id)
    {
        P.construct(data, data_size);
        Id.set(id);
    }
};

// -----------------------------------------------------------------------------

class XRNETSERVER_API IPureServer : public MultipacketReciever
{
#ifdef XR_MP_BUILD
    friend void SvSteamNetConnectionStatusChangedCallback(SteamNetConnectionStatusChangedCallback_t* info);
protected:
    ISteamNetworkingSockets* m_pInterface = nullptr;
    HSteamListenSocket m_hListenSock = k_HSteamListenSocket_Invalid;
    HSteamNetPollGroup m_hPollGroup = k_HSteamNetPollGroup_Invalid;

    xr_string m_server_password;
    u32 m_max_players = 0;
    bool m_bServerClientConnected = false;

private:
    struct Connection
    {
        ISteamNetworkingSockets* sockets;
        HSteamNetConnection handle;
        ClientID id;
    };

    xr_vector<Connection> m_players;
    u32 m_next_client_id = 1;
    Connection* FindConnection(ISteamNetworkingSockets* sockets, HSteamNetConnection handle);
    Connection* FindConnection(ClientID id);
    xr_vector<SClientConnectData> m_pending_clients;

    void ProcessConnection(ISteamNetworkingSockets* sockets, SteamNetConnectionStatusChangedCallback_t* info);
    void FinishConnection(SClientConnectData &cl_data);

    void AddPendingClient(SClientConnectData &cl_data);
    void HandlePendingClients();
    void OnClientDataReceived(ISteamNetworkingSockets* sockets, HSteamNetConnection connection, const SteamNetworkingIdentity& identity, MSYS_CLIENT_DATA* data);
    bool IsPasswordValid(const SteamNetworkingIdentity& identity) const;

    void DisconnectAll();
    void CloseConnection(ISteamNetworkingSockets* sockets, HSteamNetConnection connection, enmDisconnectReason reason = EUnknownReason, const char* detail = nullptr);
    void DestroyClient(ClientID clientId);

    void GetIpAddress(SteamNetConnectionInfo_t& info, ip_address& out);
protected:
    virtual HSteamNetPollGroup GetPollGroup(ISteamNetworkingSockets* sockets);
    void ReceivePackets(ISteamNetworkingSockets* sockets, HSteamNetPollGroup pollGroup);
    virtual void ProcessCallbacks();
public:
    virtual void OnStateChange(SteamNetConnectionStatusChangedCallback_t* info, ISteamNetworkingSockets* sockets);
#endif
public:
    enum EConnect
    {
        ErrConnect,
        ErrMax,
        ErrNoError = ErrMax,
    };

private:
#ifdef DEBUG
    bool sender_functor_invoked;
#endif
public:
    GameDescriptionData m_game_description;

protected:
    xr_vector<IBannedClient*> BannedAddresses;
    ip_filter m_ip_filter;

    IClient* SV_Client;
    PlayersMonitor net_players;

    xrCriticalSection csMessage;
    xrCriticalSection csMessagesQueue;

    xr_deque<ServerMessage> m_messagesQueue;

    int psNET_Port;
    bool m_bDedicated;

    shared_str connect_options;
    bool DirectConnection = false;
    bool DirectConnectionConfigured = false;

    // statistic
    IServerStatistic stats;
    CTimer* device_timer;

public:
    IPureServer(CTimer* timer, bool Dedicated);
    virtual ~IPureServer();

protected:
    IBannedClient* GetBannedClient(const ip_address& Address);
    void BannedList_Save();
    void BannedList_Load();
    void IpList_Load();
    void IpList_Unload();
    const char* GetBannedListName();

    void UpdateBannedList();

    void ParseConnectionOptions(const char* options, ServerConnectionOptions& out);

    virtual bool CreateConnection(GameDescriptionData& game_descr, ServerConnectionOptions& opt);
#ifdef XR_MP_BUILD
    virtual void DestroyConnection();
#else
    virtual void DestroyConnection() {}
#endif

#ifdef XR_MP_BUILD
    virtual bool GetClientPendingMessagesCount(ClientID ID, DWORD& dwPending);
#else
    virtual bool GetClientPendingMessagesCount(ClientID ID, DWORD& dwPending) { return true; }
#endif

    virtual void _Recieve(const void* data, u32 data_size, u32 param) override;
#ifdef XR_MP_BUILD
    virtual void _SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0);
#else
    virtual void _SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0) {}
#endif

    // Pavel: Calls from xrServer (from game thread)
    virtual void ProcessMessagesQueue();


    virtual IClient* new_client(SClientConnectData* cl_data) { return nullptr; }

public:
    IC int GetPort() const { return psNET_Port; };
    IC u32 GetMaxPlayers() const { return 32; }

#ifdef XR_MP_BUILD
    virtual void ReceivePackets();
#else
    virtual void ReceivePackets() {}
#endif
    EConnect Connect(const char* options, GameDescriptionData & game_descr);
    void Disconnect();
    void SetDirectConnection(bool enabled) { DirectConnection = enabled; DirectConnectionConfigured = true; }
    bool UseDirectConnection() const { return DirectConnectionConfigured ? DirectConnection : psNET_direct_connect; }

    IClient* ID_to_client(ClientID ID, bool ScanAll = false);

    bool IsPlayerIPDenied(u32 ip_address);
    void Print_Banned_Addreses();
    virtual void BanClient(IClient* C, u32 BanTime);
    virtual void BanAddress(const ip_address& Address, u32 BanTime);
    virtual void UnBanAddress(const ip_address& Address);

    virtual void OnCL_Connected(IClient* C) {}
    virtual void OnCL_Disconnected(IClient* C) {}

    bool HasBandwidth(IClient* C);

    // statistic
    const IServerStatistic* GetStatistic() { return &stats; }
    void ClearStatistic();
#ifdef XR_MP_BUILD
    virtual void UpdateClientStatistic(IClient* C);
#else
    virtual void UpdateClientStatistic(IClient* C) {}
#endif

    // disconnect
#ifdef XR_MP_BUILD
    virtual bool DisconnectClient(IClient* C, const char* Reason);
#else
    virtual bool DisconnectClient(IClient* C, const char* Reason) { return false; }
#endif
    virtual bool DisconnectAddress(const ip_address& Address, const char* reason);

    // send
    virtual void SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0);
    virtual void SendTo_Buf(ClientID ID, void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0);
    virtual void Flush_Clients_Buffers();

    void SendTo(ClientID ID, NET_Packet& P, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0);
    void SendBroadcast_LL(ClientID exclude, void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE);
    virtual void SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags = NET_SEND_RELIABLE);


    IC const shared_str& GetConnectOptions() const { return connect_options; }

    IC u32 GetClientsCount() { return net_players.ClientsCount(); };
    IC IClient* GetServerClient() { return SV_Client; };
    IC IClient* GetClientByID(ClientID clientId) { return net_players.GetFoundClient(ClientIdSearchPredicate(clientId)); };

#ifdef XR_MP_BUILD
    virtual bool GetClientAddress(ClientID ID, ip_address& Address, DWORD* pPort = NULL);
#else
    virtual bool GetClientAddress(ClientID ID, ip_address& Address, DWORD* pPort = NULL) { return true; }
#endif

    // extended functionality
    virtual bool OnCL_QueryHost() { return true; }
    virtual u32 OnMessage(NET_Packet& P, ClientID sender) { return 0; } // Non-Zero means broadcasting with "flags" as returned

    virtual IClient* client_Create() { return nullptr; } // create client info
    virtual void client_Destroy(IClient* C) {} // destroy client info


    virtual bool Check_ServerAccess(IClient* CL, string512& reason) { return true; }
    virtual void Assign_ServerType(string512& res) {}
    virtual void GetServerInfo(CServerInfo* si) {}


    template<typename SearchPredicate>
    IClient* FindClient(SearchPredicate const & predicate) { return net_players.GetFoundClient(predicate); }
    template<typename ActionFunctor>
    void ForEachClientDo(ActionFunctor & action) { net_players.ForEachClientDo(action); }
    template<typename SenderFunctor>
    void ForEachClientDoSender(SenderFunctor & action) {
        csMessage.Enter();
#ifdef DEBUG
        sender_functor_invoked = true;
#endif //#ifdef DEBUG
        net_players.ForEachClientDo(action);
#ifdef DEBUG
        sender_functor_invoked = false;
#endif //#ifdef DEBUG
        csMessage.Leave();
    }
};
