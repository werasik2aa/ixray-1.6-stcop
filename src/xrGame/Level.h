#pragma once

#include "../xrEngine/IGame_Level.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrNetServer/NET_Client.h"
#ifdef XR_MP_BUILD
#include "../xrNetServer/NET_ClientSteam.h"
using NetworkClient = IPureClientSteam;
#else
using NetworkClient = IPureClient;
#endif
#include "../xrScripts/script_export_space.h"
#include "xrMessages.h"
#include "alife_space.h"
#include "../xrCore/xrDebug.h"
#include "xrServer.h"
#include "GlobalFeelTouch.hpp"

#include "../xrEngine/xr_level_controller.h"

#include "game_cl_base.h"
#include "ScriptEvents.h"
#include "UIWorldSpace.h"
#include "ShellManager.h"
#include "CActorAuraPostEffectsBalancer.h"

// always try to forward declare your script implementations
class CRandomManager;

class CHUDManager;
class CParticlesObject;
class xrServer;
class game_cl_GameState;
class NET_Queue_Event;
class CSE_Abstract;
class NET_Event;
class CSpaceRestrictionManager;
class CDynamicAnomalyManager;
class CSeniorityHierarchyHolder;
class CClientSpawnManager;
class CGameObject;
class CActorAuraPostEffectsBalancer;
class CAutosaveManager;
class CPHCommander;
class CLevelDebug;
class CLevelSoundManager;
class CGameTaskManager;
class CZoneList;
class message_filter;
class demoplay_control;
class demo_info;

class CElectronicsProblemsManager;

class ENGINE_API CStatGraph;
class CUIWorldSpaceManager;
class CCarUI3DManager;

#ifdef IXRAY_TRACE
class CLevel;

class CarTraceStats
{
    enum class State : u8 { Unknown, Awake, Sleeping };
    struct Entry
    {
        ALife::_OBJECT_ID Id;
        State Previous = State::Unknown;
    };

    xr_vector<Entry> Cars;
    bool Recording = false;

public:
    xr_atomic_u32 PhysicsUpdates = 0;
    xr_atomic_u32 SleepingWheelUpdates = 0;
    xr_atomic_u32 WheelContacts = 0;
    xr_atomic_u32 BodyContacts = 0;
    xr_atomic_u32 WaterBoxes = 0;
    xr_atomic_u32 WaterRays = 0;
    xr_atomic_u32 WaterSplashRequests = 0;
    xr_atomic_u32 SkidParticleRequests = 0;
    xr_atomic_u32 OtherBoxes = 0;
    xr_atomic_u32 OtherRays = 0;

    void Register(ALife::_OBJECT_ID Id) { Cars.push_back({ Id }); }
    void Unregister(ALife::_OBJECT_ID Id)
    {
        std::erase_if(Cars, [Id](const Entry& Item) { return Item.Id == Id; });
    }
    void RecordCounters(CLevel& Owner);
};
#endif
struct SShellManager;
class CSE_ALifeSmartZone;
class CSE_ALifeTraderAbstract;

struct SLevelStatisticHuman
{
    ALife::_OBJECT_ID Id = ALife::INVALID_OBJECT_ID;
    CSE_ALifeTraderAbstract* Trader = nullptr;
    bool operator==(const SLevelStatisticHuman& other) const { return Id == other.Id; }
};

#ifdef DEBUG_DRAW
    class CDebugRenderer;
#endif


extern float g_fov;
extern float g_base_fov;

const int maxRP = 64;
const int maxTeams = 32;

//class CFogOfWar;
class CFogOfWarMngr;
class CBulletManager;
class CMapManager;

namespace inventory::upgrade
{
    class Manager;
}

namespace file_transfer
{
    class client_site;
}

class CNetworkProcessor : public pureFrame
{
    CLevel* Owner = nullptr;
public:
    explicit CNetworkProcessor(CLevel* owner) : Owner(owner) {}
    ~CNetworkProcessor();
    void OnFrame() override;
};

namespace ScriptPlacement { class Session; }

class CLevel:
    public IGame_Level,
    public NetworkClient
{
    u32 NextMonsterCountUpdate = 0;
    u32 MonsterCountGeneration = u32(-1);
private:
    bool m_DemoPlay;
    bool m_DemoPlayStarted;
    bool m_DemoPlayStoped;
    bool m_DemoSave;
    bool m_DemoSaveStarted;
    u32 m_StartGlobalTime;
    CObject* m_current_spectator; //in real, this is CurrentControlEntity
    message_filter* m_msg_filter;
    demoplay_control* m_demoplay_control;
public:
    void SetDemoSpectator(CObject* spectator);
    CObject* GetDemoSpectator();

    void PrepareToSaveDemo();
    void SaveDemoInfo();
    inline demo_info* GetDemoInfo() const { return m_demo_info; }
    bool PrepareToPlayDemo(shared_str const & file_name);

    void StartPlayDemo();
    void RestartPlayDemo();
    void StopPlayDemo();

    float GetDemoPlayPos() const;
    //void						SetDemoPlayPos				(float const pos);
    float GetDemoPlaySpeed() const; //Device.time_factor()
    void SetDemoPlaySpeed(float const time_factor); //Device.time_factor(
    message_filter* GetMessageFilter();
    demoplay_control* GetDemoPlayControl();


    //virtual	NET_Packet*		net_msg_Retreive		();
    bool IsDemoPlay() {return (!m_DemoSave && m_DemoPlay);}
    bool IsDemoSave() {return (m_DemoSave && !m_DemoPlay);}
    inline bool IsDemoPlayStarted() {return (IsDemoPlay() && m_DemoPlayStarted); }
    inline bool IsDemoPlayFinished() {return m_DemoPlayStoped; }
    inline bool IsDemoSaveStarted() {return (IsDemoSave() && m_DemoSaveStarted); }

#pragma pack(push, 1)
    struct DemoHeader
    {
        //string4096				m_server_options;
        u32 m_time_global;
        u32 m_time_server;
        s32 m_time_delta;
        s32 m_time_delta_user;
    };
    struct DemoPacket
    {
        u32 m_time_global_delta;
        u32 m_timeReceive;
        u32 m_packet_size;
        //here will be body of NET_Packet ...
    };
#pragma pack(pop)
    void SavePacket(NET_Packet& packet);
private:

    void StartSaveDemo(shared_str const & server_options);
    void StopSaveDemo();

    void SpawnDemoSpectator();

    //saving
    void SaveDemoHeader(shared_str const & server_options);
    inline bool IsDemoInfoSaved() { return m_demo_info != NULL; }

    bool LoadDemoHeader();
    bool LoadPacket(NET_Packet & dest_packet, u32 global_time_delta);
    void SimulateServerUpdate();

    void CatchStartingSpawns();
    void MSpawnsCatchCallback(u32 message, u32 subtype, NET_Packet & packet);

    DemoHeader m_demo_header;
    shared_str m_demo_server_options;
    demo_info* m_demo_info; //if instance of this class exist, then the demo info have saved or loaded...
    u32 m_demo_info_file_pos;
    IWriter* m_writer;
    CStreamReader* m_reader;

    u32 m_prev_packet_pos;
    u32 m_prev_packet_dtime;

    u32 m_starting_spawns_pos;
    u32 m_starting_spawns_dtime;
    void ClearAllObjects();
private:
#ifdef DEBUG
    bool m_bSynchronization;
    bool m_bEnvPaused;
#endif
    // callbacks
    bool m_isStartAttack = false;
    const char* m_onStartAttack = {};

    bool m_isKeyPress = false;
    CHotkeyContextScope GameHotkeyLayer;
    const char* m_onKeyPress = {};

    CElectronicsProblemsManager* m_electronics_problems_manager = nullptr;

protected:
    typedef IGame_Level inherited;

    CLevelSoundManager *m_level_sound_manager;

    // movement restriction manager
    CSpaceRestrictionManager *m_space_restriction_manager;
    // seniority hierarchy holder
    CSeniorityHierarchyHolder *m_seniority_hierarchy_holder;
    // client spawn_manager
    CClientSpawnManager *m_client_spawn_manager;
    // autosave manager
    CAutosaveManager *m_autosave_manager;
    CDynamicAnomalyManager *m_dynamic_anomaly_manager = nullptr;


#ifdef DEBUG_DRAW
    // debug renderer
    CDebugRenderer *m_debug_renderer;
#endif

    CPHCommander *m_ph_commander;
    CPHCommander *m_ph_commander_scripts;
    CPHCommander *m_ph_commander_physics_worldstep = nullptr;
    // Local events
    EVENT eChangeRP;
    EVENT eDemoPlay;
    EVENT eChangeTrack;
    EVENT eEnvironment;
    EVENT eEntitySpawn;
    //---------------------------------------------
    CStatGraph *pStatGraphS;
    u32 m_dwSPC; //SendedPacketsCount
    u32 m_dwSPS; //SendedPacketsSize
    CStatGraph *pStatGraphR;
    u32 m_dwRPC; //ReceivedPacketsCount
    u32 m_dwRPS; //ReceivedPacketsSize
    //---------------------------------------------
    IReader *m_chunk;
    IReader *spawn;
    IGameGraph *m_game_graph;

    xr_deque<NET_Packet> script_client_events;

    using DefferedScriptCallback = std::function<void()>;
    xr_deque<DefferedScriptCallback> m_deffered_scripts_callbacks;

public:

    inline void CreateDefferedScriptCallback(DefferedScriptCallback Callback){m_deffered_scripts_callbacks.push_back(Callback);}

    u32 ReloadMonsterLogicOptions() override;
    void SetMonsterLogicDraw(bool Enabled) override;

#ifdef DEBUG
    // level debugger
    CLevelDebug *m_level_debug;
#endif
    inventory::upgrade::Manager* m_upgrade_manager = nullptr;

public:
    ////////////// network ////////////////////////
    u32 GetInterpolationSteps();
    void SetInterpolationSteps(u32 InterpSteps);
    bool InterpolationDisabled();
    void ReculcInterpolationSteps();
    u32 GetNumCrSteps() const {return m_dwNumSteps; }
    void SetNumCrSteps(u32 NumSteps);
    u32 CalculateCrPrSteps(u32 packet_receive_time);
    bool In_NetCorrectionPrediction() {return m_bIn_CrPr;}

    virtual void OnMessage(void* data, u32 size);
    virtual void OnInvalidHost();
    virtual void OnInvalidPassword();
    virtual void OnSessionFull();
    virtual void OnConnectRejected();

    CElectronicsProblemsManager* GetElectronicsProblemsManager() { return m_electronics_problems_manager; }

    NET_Packet* GetLastClientScriptEvent();
    void PopLastClientScriptEvent();
    u32 GetSizeClientScriptEvent();

private:
    bool m_bNeed_CrPr;
    u32 m_dwNumSteps;
    bool m_bIn_CrPr;

    using OBJECTS_LIST = xr_vector<CGameObject*>;
    using OBJECTS_LIST_it = OBJECTS_LIST::iterator;

    OBJECTS_LIST pObjects4CrPr;
    OBJECTS_LIST pActors4CrPr;

    bool m_server_initialized;
public:
    void AddObject_To_Objects4CrPr(CGameObject* pObj);
    void AddActor_To_Actors4CrPr(CGameObject* pActor);

    void RemoveObject_From_4CrPr(CGameObject* pObj);
protected:

    void make_NetCorrectionPrediction();

    u32 m_dwDeltaUpdate ;
    u32 m_dwLastNetUpdateTime;
    u32 m_dwLastClientSendTime = 0;
    u32 m_lastNetUpdate = 0;
    u32 m_dwLastWeatherUpdateTime = 0;
    u32 m_lastALifeUpdate = 0;
    void UpdateDeltaUpd(u32 LastTime);
    void BlockCheatLoad() ;

    bool Connect2Server(const char* options);
    size_t m_connect_deadline = 0;
    size_t m_reconnect_deadline = 0;
    size_t m_reconnect_retry_at = 0;
    bool m_reconnect_retryable = false;
    bool m_connect_sync_started = false;
    bool m_bConnectResultReceived;
    bool m_bConnectResult;
    xr_string m_sConnectResult;
public:
    void OnConnectResult(NET_Packet& P);
public:
    //////////////////////////////////////////////
    // static particles
    using POVec = xr_vector<xr_shared_ptr<CParticlesObject>>;
    using POIt = POVec::iterator;

    POVec m_StaticParticles;

    game_cl_GameState *game;
    bool m_bGameConfigStarted;
    bool game_configured;
    NET_Queue_Event *game_events;
    xr_deque<CSE_Abstract*> game_spawn_queue;
    xrServer* Server;
    GlobalFeelTouch m_feel_deny;

    CZoneList* hud_zones_list;
    CZoneList* create_hud_zones_list();

private:
    // preload sounds registry
    using SoundRegistryMap = xr_map<shared_str, ref_sound>;

    SoundRegistryMap sound_registry;

    ref_sound m_screenshot_sound_event;

public:
    void PrefetchSound(const char* name);

protected:
    bool net_start_result_total = false;
    bool connected_to_server = false;

    bool deny_m_spawn = false; //only for debug...

    bool player_state_sent = false;

    void MakeReconnect();

    struct
    {
        shared_str m_name;
        shared_str m_map_version;
        shared_str m_map_download_url;
        bool m_map_loaded = false;
    } map_data;
    bool synchronize_client();

    bool net_start_create_server();
    bool net_start_initialize_server();
    void ConnectServer();
    void FinishConnectServer();
    xr_task_group AsyncConnectTask;
    bool IsAsyncConnectStarted = false;
    std::atomic<bool> IsAsyncConnectDone = false;
    bool net_start_prepare_client_options();
    bool net_start_queue_client();
    bool net_start_send_player_ready();
    bool net_start_finish();

    bool net_start_client_connect();
    bool net_start_client_wait_connection();
    bool net_start_client_load_level();
    bool net_start_client_create_physics();
    bool net_start_client_send_player_data();
    bool net_start_client_finish();

protected:
    // Stage list storage for the parallel pump (see PumpSandboxLoading).
    xr_vector<xr_delegate<bool()>> SandboxStages;
    u32 SandboxStageIndex = 0;

public:
    // Parallel (viewer-driven) loading: pumps one stage of the stock net_Start
    // sequence per call (same cadence as the engine's on_idle); a stage
    // returning false is retried next call. Returns false when done/failed.
    bool PumpSandboxLoading();
    bool SandboxLoadingDone() const { return SandboxStageIndex >= SandboxStages.size(); }



    // sounds
    xr_vector<ref_sound*> static_Sounds;

    // startup options
    shared_str m_caServerOptions;
    shared_str m_caClientOptions;

    // Starting/Loading
    virtual bool net_Start(const char* op_server, const char* op_client);
    virtual void net_Save(const char* name);
    virtual void net_Stop();
    virtual bool net_Start_client(const char* name);
    virtual void net_Update();


    virtual bool Load_GameSpecific_Before();
    virtual bool Load_GameSpecific_After();

    // Events
    virtual void OnEvent(EVENT E, u64 P1, u64 P2);
    virtual void _BCL OnFrame(void);
    virtual void OnRender();
    virtual bool RenderCarUI3DQuery();
    virtual void RenderCarUI3D();

    virtual shared_str OpenDemoFile(const char* demo_file_name);
    virtual void net_StartPlayDemo();

    void cl_Process_Event(ALife::_OBJECT_ID dest, u16 type, NET_Packet& P);
    void seobject_spawn(NET_Packet& P);
    void ProcessPacket(u16 pktype, NET_Packet& P, ALife::_OBJECT_ID dest, u16 type);
    bool HasPendingGameEvents();
    u32 m_PrecacheHoldStart = 0;
    void ProcessGameEvents(bool timeLimit = true);
    void ProcessGameSpawns();

    bool IsSpawnReady(const NET_Event& Event);
    const NET_Event* m_PendingSpawnEvent = nullptr;
    ALife::_OBJECT_ID PendingSpawnID = ALife::INVALID_OBJECT_ID;
    u32 m_IniReadAheadStopTime = 0;
    xr_vector<shared_str> m_PendingSpawnVisuals;

    // Input
    bool IsPausedForInput() const { return LevelDesc.Parallel ? false : Device.Paused(); }
    virtual void IR_OnKeyboardPress(int btn);
    virtual void IR_OnKeyboardRelease(int btn);
    virtual void IR_OnKeyboardHold(int btn);
    virtual void IR_OnMousePress(int btn);
    virtual void IR_OnMouseRelease(int btn);
    virtual void IR_OnMouseHold(int btn);
    virtual void IR_OnMouseMove(int, int);
    virtual void IR_OnMouseStop(int, int);
    virtual void IR_OnMouseWheel(int direction);
    virtual void IR_OnActivate(void);
    virtual bool IR_WantKeyChords(void);
    virtual void IR_OnGyroscopeMove(Fvector3);
    virtual void IR_OnTouchpadMove(Fvector2);

    virtual void IR_GamepadUpdateStick(int id, Fvector2 value);
    virtual void IR_GamepadKeyPress(int id);
    virtual void IR_GamepadKeyHold(int id);
    virtual void IR_GamepadKeyRelease(int id);
    void OnActorInput(int key, bool gamepad, bool pressed, EGameActions action = kNOTBINDED);



    // Game
    void InitializeClientGame(NET_Packet& P);
    void ClientReceive();
    void UpdateSVCL();
    u32 Objects_net_Save(NET_Packet& P, u32 start);
    void Objects_net_Load(NET_Packet& P);
    void SyncObjectState(CGameObject& object, bool compress = false);
    void CompressPacket(NET_Packet& P);
    bool DecompressPacket(NET_Packet& P);
    void SendPlayerState();
    virtual void Send(NET_Packet& P, u32 dwFlags=NET_SEND_RELIABLE, u32 dwTimeout=0);

    void g_cl_Spawn(const char* name, u8 rp, u16 flags, Fvector pos); // only ask server
    void clobject_Spawn(CSE_Abstract* E); // server reply/command spawning

    // Save/Load/State
    void SLS_Load(const char* name); // Game Load
    void SLS_Default(); // Default/Editor Load

    IC CSpaceRestrictionManager &space_restriction_manager();
    IC CSeniorityHierarchyHolder &seniority_holder();
    IC CClientSpawnManager &client_spawn_manager();
    IC CAutosaveManager &autosave_manager();
    CDynamicAnomalyManager* dynamic_anomaly_manager() { return m_dynamic_anomaly_manager; }
#ifdef DEBUG_DRAW
    IC CDebugRenderer &debug_renderer();
#endif
    void script_gc(); // GC-cycle

    IC CPHCommander &ph_commander();
    IC CPHCommander &ph_commander_scripts();
    IC CPHCommander &ph_commander_physics_worldstep();

    // C/D
    xr_shared_ptr<ScriptPlacement::Session> PlacementSession;
    CLevel();
    virtual ~CLevel();

    // Outcome of the staged net_Start sequence (valid once all stages ran).
    bool NetStartOk() const { return net_start_result_total; }
    luabind::functor<void> FrameworkOnFrame;
    void OnFrameworkFrame();

    CActorAuraPostEffectsBalancer& AuraEffects();

    //названияе текущего уровня
    void set_name(const shared_str& level_name) { map_data.m_name = level_name; }
    virtual shared_str name() const override { return map_data.m_name; }
    IGame_Actor* GetActorInterface() const override;
            shared_str version() const { return map_data.m_map_version.c_str(); } //this method can be used ONLY from CCC_ChangeGameType

    virtual void GetLevelInfo(CServerInfo* si);
    bool InputDisabled = false;
    bool MouseMoveDisabled = false;
    bool DebugEvents = false;
    CNetworkProcessor NetworkProcessor;
    float Interpolation = 0.1f;
    u32 InterpSteps = 0;
    int DemoSave = 0;
    int MouseButtonToKey(int btn) const;

    bool SetResourceLoaded(ELevelResource resource, bool load);
    void OnLevelGraphChanged();
    bool InitializePhysicsWorld();
    bool LoadGameGraphResource();
    bool LoadAuxiliaryResource(ELevelResource resource);

    //gets the time from the game simulation

    //возвращает время в милисекундах относительно начала игры
    ALife::_TIME_ID GetStartGameTime();
    virtual ALife::_TIME_ID GetGameTime();
    //возвращает время для энвайронмента в милисекундах относительно начала игры
    ALife::_TIME_ID GetEnvironmentGameTime() const override;
    static_assert(std::is_same_v<ALife::_TIME_ID, u64>, "Please, change return type of GetEnvironmentGameTime in IGame_Level and CGameLevel accordingly");

    //игровое время в отформатированном виде
    void GetGameDateTime(u32& year, u32& month, u32& day, u32& hours, u32& mins, u32& secs, u32& milisecs);

    float GetGameTimeFactor();
    void SetGameTimeFactor(const float fTimeFactor);
    void SetGameTimeFactor(ALife::_TIME_ID GameTime, const float fTimeFactor);


    // gets current daytime [0..23]
    u8 GetDayTime();
    u32 GetGameDayTimeMS();
    float GetGameDayTimeSec();
    float GetEnvironmentGameDayTimeSec() const override;

    virtual float GetEnvironmentTimeFactor() const override;
    virtual void SetEnvironmentTimeFactor(const float fTimeFactor) override;
    virtual void SetEnvironmentGameTimeFactor(u64 const &GameTime, float const &fTimeFactor) override;
    //virtual u64         GetEnvironmentGameTime() const override;

  protected:
    //	CFogOfWarMngr*		m_pFogOfWarMngr;
  protected:
    CMapManager * m_map_manager;
    CGameTaskManager* m_game_task_manager;

public:
    CMapManager& MapManager() const {return *m_map_manager;}
    IC CGameTaskManager* GameTaskManager() const { return m_game_task_manager; }
    void OnAlifeSimulatorLoaded();
    void OnAlifeSimulatorUnLoaded();
    void ReleaseAlifeScriptBindings();
protected:
    CBulletManager* m_pBulletManager;
    SShellManager* shell_manager;
public:
    ICF CBulletManager& BulletManager() { return *m_pBulletManager; }
    ICF SShellManager& ShellManager() { return *shell_manager; }

            bool IsServer();
            bool IsClient();
    float NearestPlayerDistanceSqr(const Fvector& position, int level_id);
    float ObjectUpdateDistanceSqr(const CObject& object) override;
    bool ShouldUpdateObject(const CObject& object) override;
            CSE_Abstract *spawn_item(const char* section, const Fvector &position, u32 level_vertex_id, ALife::_OBJECT_ID parent_id, bool return_item = false);
    virtual void SpawnItem(const char* section, const Fvector &position, u32 level_vertex_id, ALife::_OBJECT_ID parent_id) override;
    virtual IGame_Patrol* CreatePatrol(const char* patrol) override;

protected:
    u32 m_dwCL_PingDeltaSend;
    u32 m_dwCL_PingLastSendTime;
    u32 m_dwRealPing;
public:
    virtual u32 GetRealPing() { return m_dwRealPing; }

private:
    xr_unique_ptr<CActorAuraPostEffectsBalancer> Aura;
public:
    xr_vector<SLevelStatisticHuman> StatisticHumans;
            void remove_objects();
            virtual void OnSessionTerminate(const char* reason);

            file_transfer::client_site* m_file_transfer;

private:
    int blocked_bings[ActionSlotsCount]{ 0 };
    xr_map<std::pair<bool, int>, std::pair<ALife::_OBJECT_ID, EGameActions>> m_pressed_actions;
public:
    void block_action(int cmd);
    void unblock_action(int cmd);
    bool is_block_action(int cmd);
    void LockActorWithCameraRotation();
    void UnLockActor();

    CUIWorldSpaceManager* WorldSpaceUIManager = nullptr;
    CCarUI3DManager* CarUI3DManager = nullptr;
#ifdef IXRAY_TRACE
    CarTraceStats CarTrace;
#endif

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

IC CLevel& Level() { VERIFY(g_pGameLevel); VERIFY2(!IGame_ObjectPool::IsParallelLoad(), "Primary-thread work in a parallel CObject::Load: queue it with IGame_ObjectPool::RunOnPrimaryThread"); return *((CLevel*) g_pGameLevel); }
IC CLevel* TryLevel() { return ((CLevel*) g_pGameLevel); }
IC game_cl_GameState& Game() { auto game = Level().game; VERIFY(game); return *game; }
    u32 GameID();


#ifdef DEBUG
IC CLevelDebug& DBG() {return *((CLevelDebug*)Level().m_level_debug);}
#endif


IC CSpaceRestrictionManager &CLevel::space_restriction_manager()
{
    VERIFY(m_space_restriction_manager);
    return (*m_space_restriction_manager);
}

IC CSeniorityHierarchyHolder &CLevel::seniority_holder()
{
    VERIFY(m_seniority_hierarchy_holder);
    return (*m_seniority_hierarchy_holder);
}

IC CClientSpawnManager &CLevel::client_spawn_manager()
{
    VERIFY(m_client_spawn_manager);
    return (*m_client_spawn_manager);
}

IC CAutosaveManager &CLevel::autosave_manager()
{
    VERIFY(m_autosave_manager);
    return (*m_autosave_manager);
}

#ifdef DEBUG_DRAW
IC CDebugRenderer &CLevel::debug_renderer()
{
    VERIFY(m_debug_renderer);
    return (*m_debug_renderer);
}
#endif

IC CPHCommander & CLevel::ph_commander()
{
    VERIFY(m_ph_commander);
    return *m_ph_commander;
}
IC CPHCommander & CLevel::ph_commander_scripts()
{
    VERIFY(m_ph_commander_scripts);
    return *m_ph_commander_scripts;
}
IC CPHCommander & CLevel::ph_commander_physics_worldstep()
{
    VERIFY(m_ph_commander_scripts);
    return *m_ph_commander_physics_worldstep;
}
//by Mad Max
IC bool OnServer() { return Level().IsServer();}
IC bool OnClient() { return Level().IsClient();}
IC bool IsGameTypeSingle() { return (g_pGamePersistent->GameType() == eGameIDSingle); }

#ifdef _WIN32
// Symbolizes and logs the exception stack at catch time (the engine-side
// crash handler may run too late when the heap is damaged). Level_start.cpp.
void SandboxLogStackTrace(EXCEPTION_POINTERS* ep);
#endif

//class  CPHWorld;
//extern CPHWorld*				ph_world;

namespace SpawnVisuals
{
    void Collect(CSE_Abstract* Entity, xr_vector<shared_str>& Names);
    void Request(CSE_Abstract* Entity);
}

// -------------------------------------------------------------------------------------------------
