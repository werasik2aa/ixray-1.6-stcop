#pragma once
#include "NET_Shared.h"
#include "NET_Common.h"
#include "ClientConnectionOptions.h"
#include "IClientStatistic.h"
#include "INetQueue.h"
#include <atomic>

struct ip_address;
#ifdef XR_MP_BUILD
#include <steam/steamnetworkingsockets.h>
#endif

// -----------------------------------------------------------------------------

class XRNETSERVER_API IPureClient : public MultipacketReciever, private MultipacketSender
{
public:
    enum ConnectionState
    {
        EnmConnectionFails = 0,
        EnmConnectionWait = -1,
        EnmConnectionCompleted = 1
    };

private:
#ifdef XR_MP_BUILD
    friend void ClSteamNetConnectionStatusChangedCallback(SteamNetConnectionStatusChangedCallback_t* info);
protected:
    ISteamNetworkingSockets* m_pInterface = nullptr;
    HSteamNetConnection m_hConnection = k_HSteamNetConnection_Invalid;

    xr_string m_user_name = "";
    xr_string m_user_pass = "";
    xr_string m_server_pass = "";
    bool m_steamTransport = false;

    bool m_bWasConnected = false;
    bool m_bServerClient = false;
    bool m_bGameDescriptionRecieved = false;

    void SendClientData();
    virtual void ProcessCallbacks();
public:
    virtual void OnStateChange(SteamNetConnectionStatusChangedCallback_t* info, ISteamNetworkingSockets* sockets);
    void GetIpAddress(SteamNetConnectionInfo_t& info, ip_address& out);
#endif
private:
    ClientID net_ClientID;

protected:

    u32 net_Time_LastUpdate;
    std::atomic<s32> net_TimeDelta{0};
    std::atomic<u32> m_sync_request_time{0};
    s32 net_TimeDelta_User;

    GameDescriptionData m_game_description;
    CTimer* device_timer;

    std::atomic<ConnectionState> net_Connected{EnmConnectionFails};
    std::atomic<bool> net_Syncronised{false};
    std::atomic<bool> net_Disconnected{true};

    INetQueue net_Queue;
    IClientStatistic net_Statistic;
    bool DirectConnection = false;
    bool DirectConnectionConfigured = false;

public:
    IPureClient(CTimer* tm);
    virtual ~IPureClient();

private:
    virtual void _Recieve(const void* data, u32 data_size, u32 param);
    virtual void _SendTo_LL(const void* data, u32 size, u32 flags, u32 timeout);

protected:
#ifdef XR_MP_BUILD
    virtual bool IsConnectionInit() { return m_pInterface != nullptr; }
#else
    virtual bool IsConnectionInit() { return true; }
#endif

    void SetClientID(ClientID const & local_client) { net_ClientID = local_client; }

    void ParseConnectionOptions(const char* options, ClientConnectionOptions& out);
#ifdef XR_MP_BUILD
    virtual bool CreateConnection(ClientConnectionOptions& opt);
#else
    virtual bool CreateConnection(ClientConnectionOptions& opt) { return true; }
#endif
#ifdef XR_MP_BUILD
    virtual void DestroyConnection();
#else
    virtual void DestroyConnection() {}
#endif

#ifdef XR_MP_BUILD
    virtual bool GetPendingMessagesCount(DWORD& dwPending);
#else
    virtual bool GetPendingMessagesCount(DWORD& dwPending) { return true; }
#endif
#ifdef XR_MP_BUILD
    virtual bool SendPingMessage(MSYS_PING& clPing);
#else
    virtual bool SendPingMessage(MSYS_PING& clPing) { return true; }
#endif

#ifdef XR_MP_BUILD
    virtual void SendTo_LL(void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0);
#else
    virtual void SendTo_LL(void* data, u32 size, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0) {}
#endif

public:
    bool Connect(const char* options);
    void Disconnect();
    void SetDirectConnection(bool enabled) { DirectConnection = enabled; DirectConnectionConfigured = true; }
    bool UseDirectConnection() const { return DirectConnectionConfigured ? DirectConnection : psNET_direct_connect; }

    ClientID const & GetClientID() { return net_ClientID; }

    bool net_isCompleted_Connect() const { return net_Connected == EnmConnectionCompleted; }
    bool net_isFails_Connect() const { return net_Connected == EnmConnectionFails; }
    bool net_isCompleted_Sync() const { return net_Syncronised; }
    bool net_isDisconnected() const { return net_Disconnected; }
    IC GameDescriptionData const & get_net_DescriptionData() const { return m_game_description; }

#ifdef XR_MP_BUILD
    virtual void ReceivePackets();
#else
    virtual void ReceivePackets() {}
#endif
#ifdef XR_MP_BUILD
    virtual bool HasSessionName() { return m_bGameDescriptionRecieved; }
#else
    virtual bool HasSessionName() { return false; }
#endif
    virtual const char* net_SessionName() const { return m_game_description.map_name; }

    bool net_HasBandwidth();

    bool net_IsSyncronised() const { return net_Syncronised; }
    bool net_Syncronize();

    // receive
    IC void StartProcessQueue() { net_Queue.Lock(); }; // WARNING ! after Start mast be End !!! <-
    IC NET_Packet* net_msg_Retreive() { return net_Queue.Retreive(); };//							|
    IC void net_msg_Release() { net_Queue.Release(); };//							|
    IC void EndProcessQueue() { net_Queue.Unlock(); };//							<-

    // send
    virtual void Send(NET_Packet& P, u32 dwFlags = NET_SEND_RELIABLE, u32 dwTimeout = 0);
    virtual void Flush_Send_Buffer();

    virtual void OnMessage(void* data, u32 size);
    void ReceiveLocalPacket(const void* data, u32 size);
    virtual void OnInvalidHost() {}
    virtual void OnInvalidPassword() {}
    virtual void OnSessionFull() {}
    virtual void OnConnectRejected() {}


    virtual const char* GetMsgId2Name(u16 ID) { return ""; }
    virtual void OnSessionTerminate(const char* reason) {}

#ifdef XR_MP_BUILD
    virtual bool GetServerAddress(ip_address& pAddress, DWORD* pPort);
#else
    virtual bool GetServerAddress(ip_address& pAddress, DWORD* pPort) { return false; }
#endif

    // time management
    IC u32 timeServer() { return TimeGlobal(device_timer) + net_TimeDelta + net_TimeDelta_User; }
    IC u32 timeServer_Async() { return TimerAsync(device_timer) + net_TimeDelta + net_TimeDelta_User; }
    IC u32 timeServer_Delta() { return net_TimeDelta; }
    IC void timeServer_UserDelta(s32 d) { net_TimeDelta_User = d; }

    // unused
    //IC void				    timeServer_Correct(u32 sv_time, u32 cl_time);

    // statistic
    void ClearStatistic() { net_Statistic.Clear(); }
    IClientStatistic& GetStatistic() { return net_Statistic; }
#ifdef XR_MP_BUILD
    virtual void UpdateStatistic();
#else
    virtual void UpdateStatistic() {}
#endif
};
