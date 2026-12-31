#pragma once
#include "../xrNetServer/NET_Server.h"
#ifdef XR_MP_BUILD
#include "../xrNetServer/NET_ServerSteam.h"
using NetworkServer = IPureServerSteam;
#else
using NetworkServer = IPureServer;
#endif
#include "game_sv_base.h"
#include "xrClientsPool.h"
#include "ScriptEvents.h"

class CSE_Abstract;
class CSE_ALifeCreatureActor;
class CALifeObjectRegistry;
class CLevel;
constexpr u32 NET_Latency = 50; // time in (ms)

// t-defs
using xrS_entities = xr_hash_map<ALife::_OBJECT_ID, CSE_Abstract*>;

class xrClientData :
    public IClient
{
public:
    CSE_Abstract* owner;
    bool net_Ready;
    bool net_Accepted;
    xr_hash_set<ALife::_OBJECT_ID> conn_spawned_ids;

    game_PlayerState* ps;
    struct{
        bool m_has_admin_rights;
        u32 m_dwLoginTime;
    }m_admin_rights;

    shared_str m_cdkey_digest;



                            xrClientData();
    virtual ~xrClientData() override;
    virtual void Clear();
};

// main
struct svs_respawn
{
    u32 timestamp;
    u32 phantom;
};
IC bool operator < (const svs_respawn& A, const svs_respawn& B) { return A.timestamp<B.timestamp; }

namespace file_transfer
{
    class server_site;
}

class server_info_uploader;

class xrServer :
    public NetworkServer
{
private:
    shared_str m_host_name;
    xrS_entities entities;
    xr_hash_set<ALife::_OBJECT_ID> LevelSpawnIds;
    xr_multiset<svs_respawn> q_respawn;

    file_transfer::server_site* m_file_transfers;




    void LoadServerInfo();

    typedef xr_vector<server_info_uploader*> info_uploaders_t;

    info_uploaders_t m_info_uploaders;
    IReader* m_server_logo;
    IReader* m_server_rules;

    xr_deque<ScriptEvent> script_server_events;

    struct DelayedPacket
    {
        ClientID SenderID;
        NET_Packet Packet;
        bool operator == (const DelayedPacket& other)
        {
            return SenderID == other.SenderID;
        }
    };

    xrCriticalSection DelayedPackestCS;
    xr_deque<DelayedPacket> m_aDelayedPackets;
    void ProceedDelayedPackets();
    void AddDelayedPacket(NET_Packet& Packet, ClientID Sender);
    u32 OnDelayedMessage(NET_Packet& P, ClientID sender); // Non-Zero means broadcasting with "flags" as returned

    void SendUpdatesToAll();
    void SendGameUpdateTo(IClient* client);

private:
    xr_set<ALife::_OBJECT_ID> m_used_ids;
    ALife::_OBJECT_ID m_next_id = 0;
    xrCriticalSection m_idCS;

protected:
    void RefreshLocalHostClient(IClient* CL);
    bool IsReadyToJoin();
public:
    game_sv_GameState* game = nullptr;

    void Export_game_type(IClient* CL);
    void Perform_game_export(IClient* target = nullptr);

    void clear_ids();
    ALife::_OBJECT_ID PerformIDgen(ALife::_OBJECT_ID ID);
    void FreeID(ALife::_OBJECT_ID ID, u32 time);
    ALife::_OBJECT_ID TopValidID();
#ifdef DEBUG
    bool IsIDUsed(ALife::_OBJECT_ID ID);
#endif

    bool net_Export(xrClientData* CL, NET_Packet& P);
    void ServerSave(bool broadcast = true, bool forceLegacy = false);
    void Perform_transfer(NET_Packet &PR, NET_Packet &PT, CSE_Abstract* what, CSE_Abstract* from, CSE_Abstract* to);
    void Perform_reject(CSE_Abstract* what, CSE_Abstract* from, int delta);
    void Perform_destroy(CSE_Abstract* object, u32 mode);
    void Perform_despawn(CSE_Abstract* object, u32 mode);

    CSE_Abstract* Process_spawn(NET_Packet& P, ClientID sender, CSE_Abstract* existingEntity = nullptr);
    void Process_update(NET_Packet& P, ClientID sender);
    void Process_event(NET_Packet& P, ClientID sender);
    bool IsObjectValidOnHost(ALife::_OBJECT_ID id);
    CSE_ALifeCreatureActor* GetActorOwner(CSE_Abstract* entity, CSE_Abstract* forbidden = nullptr);
    void Process_event_ownership(NET_Packet& P, ClientID sender, ALife::_OBJECT_ID id_parent, bool bForced = false);
    bool Process_event_reject(NET_Packet& P, const ClientID sender, const u32 time, const ALife::_OBJECT_ID id_parent, const ALife::_OBJECT_ID id_entity, bool send_message = true);
    void Process_event_destroy(NET_Packet& P, ClientID sender, u32 time, ALife::_OBJECT_ID ID, NET_Packet* pEPack);
    void Process_event_activate(NET_Packet& P, const ClientID sender, const u32 time, const ALife::_OBJECT_ID id_parent, const ALife::_OBJECT_ID id_entity, bool send_message = true);

    void SendConnectResult(IClient* CL);
protected:
    xrClientsPool m_disconnected_clients;
    bool CheckAdminRights(const shared_str& user, const shared_str& pass, string512& reason);




    void OnChatMessage(NET_Packet* P, xrClientData* CL);
    void OnVoiceMessage(NET_Packet& P, ClientID sender);

public:
    // constr / destr
    xrServer();
    virtual ~xrServer() override;

    // extended functionality
    virtual u32 OnMessage(NET_Packet& P, ClientID sender) override; // Non-Zero means broadcasting with "flags" as returned
    virtual void OnCL_Connected(IClient* CL) override;
    virtual void OnCL_Disconnected(IClient* CL) override;
    virtual bool OnCL_QueryHost() override;
    virtual void SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags=NET_SEND_RELIABLE, u32 dwTimeout=0) override;
    virtual void SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags=NET_SEND_RELIABLE) override;
            void ClearDisconnectedPool() { m_disconnected_clients.Clear(); }

    void DetachClient(IClient* CL) override;

    // utilities
    void entity_Destroy(CSE_Abstract *&P, bool release_id = true);
    u32 GetEntitiesNum() const { return u32(entities.size()); }
    const xrS_entities& GetEntities() const { return entities; }

    xrClientData* ID_to_client(ClientID ID, bool ScanAll = false) { return (xrClientData*)(IPureServer::ID_to_client(ID, ScanAll)); }
    CSE_Abstract* ID_to_entity(ALife::_OBJECT_ID ID);

    // main
    bool InitServer(shared_str& session_name, GameDescriptionData& game_descr);
    virtual void Disconnect();
    virtual void Update();
    void SLS_Default();
    bool LoadSpawnResource();
    bool UnloadSpawnResource();
    void SLS_Clear();
    void SLS_Save(IWriter& fs);
    void SLS_Load(IReader& fs);
            shared_str level_name(const shared_str &server_options) const;
            shared_str level_version(const shared_str &server_options) const;
    static const char* get_map_download_url(const char* level_name, const char* level_version);

    IClient* AttachClient(SClientConnectData* cl_data) override;
    bool IsDedicated() const {return m_bDedicated;}

    virtual void Assign_ServerType(string512& res) override {}
    const shared_str& GetHostName() const { return m_host_name; }

    virtual void GetServerInfo(CServerInfo* si) override;
            void SendPlayersInfo(ClientID const & to_client);
            void OnScriptEvent(NET_Packet& P, ClientID sender);
            ScriptEvent* GetFrontServerScriptEvent();
            void PopFrontServerScriptEvent();
            ScriptEvent* GetLastServerScriptEvent();
            void PopLastServerScriptEvent();
            u32 GetSizeServerScriptEvent();
public:
#ifdef DEBUG
            bool verify_entities() const;
            void verify_entity(const CSE_Abstract *entity) const;
#endif
};

#ifdef DEBUG_DRAW
enum e_dbg_net_Draw_Flags
{
    dbg_draw_actor_alive =(1<<0),
    dbg_draw_actor_dead =(1<<1),
    dbg_draw_customzone =(1<<2),
    dbg_draw_teamzone =(1<<3),
    dbg_draw_invitem =(1<<4),
    dbg_draw_actor_phys =(1<<5),
    dbg_draw_customdetector =(1<<6),
    dbg_destroy =(1<<7),
    dbg_draw_autopickupbox =(1<<8),
    dbg_draw_rp =(1<<9),
    dbg_draw_climbable =(1<<10),
    dbg_draw_skeleton =(1<<11),
    dbg_draw_lchangers =(1<<12)
};
extern Flags32 dbg_net_Draw_Flags;
#endif
