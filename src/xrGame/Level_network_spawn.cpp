#include "StdAfx.h"

#include "ai_object_location.h"
#include "pch_script.h"
#include "xrServer_Objects_ALife_All.h"
#include "Level.h"
#include "game_cl_base.h"
#include "NET_Queue.h"
#include "ai_space.h"
#include "game_level_cross_table.h"
#include "level_graph.h"
#include "client_spawn_manager.h"
#include "../xrEngine/xr_object.h"
#include "../xrEngine/IGame_Persistent.h"
#include "patrol_path_params.h"
#include "alife_object_registry.h"
#include "alife_graph_registry.h"
#include "alife_schedule_registry.h"
#include "alife_story_registry.h"
#include "alife_simulator.h"
#include "GameObject.h"
#include "RemoteSmartZone.h"

extern ENGINE_API bool g_appLoaded;

void SpawnVisuals::Collect(CSE_Abstract* Entity, xr_vector<shared_str>& Names)
{
    if (pSettings->section_exist(Entity->s_name))
    {
        if (pSettings->line_exist(Entity->s_name, "visual"))
            Names.emplace_back(pSettings->r_string(Entity->s_name, "visual"));

        if (pSettings->line_exist(Entity->s_name, "hud"))
        {
            const char* Hud = pSettings->r_string(Entity->s_name, "hud");
            if (pSettings->section_exist(Hud))
            {
                if (pSettings->line_exist(Hud, "item_visual"))
                    Names.emplace_back(pSettings->r_string(Hud, "item_visual"));
                else if (pSettings->line_exist(Hud, "visual"))
                    Names.emplace_back(pSettings->r_string(Hud, "visual"));
            }
        }
    }

    if (CSE_Visual* Visual = Entity->visual())
    {
        const char* Name = Visual->get_visual();
        if (Name && Name[0])
            Names.emplace_back(Name);
    }
}

void SpawnVisuals::Request(CSE_Abstract* Entity)
{
    if (g_dedicated_server)
        return;

    xr_vector<shared_str> Names;
    Collect(Entity, Names);
    for (const shared_str& Name : Names)
        ::Render->model_Request(Name.c_str(), EModelRequestPriority::High);
}

bool CLevel::IsSpawnReady(const NET_Event& Event)
{
    if (Event.ID != M_SPAWN)
    {
        PendingSpawnID = ALife::INVALID_OBJECT_ID;
        return true;
    }

    if (m_PendingSpawnEvent != &Event)
    {
        PROF_EVENT("CLevel::IsSpawnReady: parse");
        m_PendingSpawnEvent = &Event;
        PendingSpawnID = ALife::INVALID_OBJECT_ID;
        m_PendingSpawnVisuals.clear();

        NET_Packet P;
        Event.implication(P);
        u16 dummy16;
        P.r_begin(dummy16);
        shared_str s_name;
        P.r_stringZ(s_name);

        CSE_Abstract* E = F_entity_Create(*s_name);
        if (E == nullptr)
        {
            return true;
        }

        if (!E->Spawn_Read(P))
        {
            F_entity_Destroy(E);
            return true;
        }

        PendingSpawnID = E->ID;
        if (!g_dedicated_server && !E->s_flags.is(M_SPAWN_OFFLINE))
        {
            SpawnVisuals::Collect(E, m_PendingSpawnVisuals);
        }
        F_entity_Destroy(E);
    }

    if (const CObject* ExistingObject = Objects.net_Find(PendingSpawnID); ExistingObject && ExistingObject->getDestroy())
    {
        return false;
    }

    if (!g_appLoaded || Device.dwPrecacheFrame || g_dedicated_server)
    {
        return true;
    }

    for (const shared_str& Name : m_PendingSpawnVisuals)
    {
        EModelLoadState State = ::Render->model_GetState(Name.c_str());
        if (State == EModelLoadState::NotRequested)
        {
            ::Render->model_Request(Name.c_str(), EModelRequestPriority::High);
            State = ::Render->model_GetState(Name.c_str());
        }

        if (State == EModelLoadState::Loading)
        {
            return false;
        }
    }

    return true;
}

void CLevel::seobject_spawn(NET_Packet& P)
{
    PROF_EVENT("seobject_spawn");

    shared_str s_name;
    P.r_stringZ(s_name);
    CSE_Abstract* E = F_entity_Create(*s_name);
    if (!E)
    {
        Msg("! Spawn: unknown entity section '%s'", *s_name);
        return;
    }

    if (!E->Spawn_Read(P))
    {
        F_entity_Destroy(E);
        return;
    }

    if (E->s_flags.is(M_SPAWN_UPDATE) && !P.r_eof())
        E->UPDATE_Read(P);

    if (GameID() == eGameIDFreeMP && !P.r_eof())
        E->SyncRead(P);

    E->m_wVersion = SPAWN_VERSION;

    if (!E->m_gameType.MatchType(u16(GameID())) || !E->match_configuration())
    {
        F_entity_Destroy(E);
        return;
    }

    if (E->ID == ALife::INVALID_OBJECT_ID)
    {
        Msg("! Spawn: invalid object ID for '%s'", *s_name);
        F_entity_Destroy(E);
        return;
    }

    // An ALife object may already have been materialized before its spawn event.
    if (Objects.net_Find(E->ID))
    {
        F_entity_Destroy(E);
        return;
    }

    if ((OnServer() && (!IsGameTypeSingle() || UseDirectConnection() || UseLocalTransport())) ||
        (LevelDesc.RemoteTransport && E->s_flags.is(M_SPAWN_OBJECT_ASPLAYER)))
        E->s_flags.set(M_SPAWN_OBJECT_LOCAL, true);

    const bool offline = E->s_flags.is(M_SPAWN_OFFLINE);
    if (OnClient() && IsGameTypeSingle() && !UseLocalTransport() && ai().get_alife())
    {
        if (CSE_ALifeDynamicObject* dynamic = E->cast_alife_dynamic_object())
        {
            CALifeSimulator& alife = ai().alife();
            CSE_ALifeDynamicObject* replica = alife.objects().object(E->ID, true);
            if (replica)
            {
                // Preserve the registered SE across offline -> online transitions.
                if (replica->s_name != E->s_name)
                {
                    Msg("! ALife spawn ID %u has a different existing section", E->ID);
                    F_entity_Destroy(E);
                    return;
                }

                const ALife::_OBJECT_ID oldParent = replica->ID_Parent;
                alife.graph().remove(replica, replica->m_tGraphID);
                alife.scheduled().remove(replica, true);
                alife.story_objects().remove(replica->m_story_id, true);
                alife.objects().remove(replica->ID, true);

                R_ASSERT(replica->Spawn_Read(P));
                if (replica->s_flags.is(M_SPAWN_UPDATE) && !P.r_eof())
                    replica->UPDATE_Read(P);
                replica->m_wVersion = SPAWN_VERSION;
                replica->m_bOnline = !offline;

                if (oldParent != replica->ID_Parent)
                {
                    if (CSE_ALifeDynamicObject* parent = alife.objects().object(oldParent, true))
                        std::erase(parent->children, replica->ID);
                    if (CSE_ALifeDynamicObject* parent = alife.objects().object(replica->ID_Parent, true))
                        if (std::ranges::find(parent->children, replica->ID) == parent->children.end())
                            parent->children.push_back(replica->ID);
                }

                alife.objects().add(replica);
                alife.story_objects().add(replica->m_story_id, replica);
                alife.graph().update(replica);
                alife.scheduled().add(replica);
                if (CSE_ALifeOnlineOfflineGroup* group = replica->cast_online_offline_group())
                    group->refresh_member_links();

                F_entity_Destroy(E);
                E = replica;
            }
            else
            {
                dynamic->m_bOnline = !offline;
                alife.register_object(dynamic, true);
            }

            if (!offline)
                g_sv_Spawn(E);
            return; // ALife owns this SE now.
        }
    }

    if (!offline)
        g_sv_Spawn(E);
    F_entity_Destroy(E);
}

void CLevel::g_cl_Spawn(const char* name, u8 rp, u16 flags, Fvector pos)
{
    // Create
    CSE_Abstract* E = F_entity_Create(name);
    VERIFY(E);

    // Fill
    E->s_name = name;
    E->set_name_replace("");
//.	E->s_gameid			=	u8(GameID());
    E->s_RP = rp;
    E->ID = ALife::INVALID_OBJECT_ID;
    E->ID_Parent = ALife::INVALID_OBJECT_ID;
    E->ID_Phantom = ALife::INVALID_OBJECT_ID;
    E->s_flags.assign(flags);
    E->RespawnTime = 0;
    E->o_Position = pos;

    // Send
    NET_Packet P;
    E->Spawn_Write(P,true);
    Send(P,net_flags(true));

    // Destroy
    F_entity_Destroy(E);
}

#ifdef DEBUG
    extern Flags64 psAI_Flags;
    extern float debug_on_frame_gather_stats_frequency;
#	include "ai_debug.h"
#endif // DEBUG

void CLevel::g_sv_Spawn(CSE_Abstract* E)
{
    //-----------------------------------------------------------------
//	CTimer		T(false);

#ifdef DEBUG
//	Msg					("* CLIENT: Spawn: %s, ID=%d", *E->s_name, E->ID);
#endif

    if (!LevelDesc.Parallel)
        psNET_Flags.set(NETFLAG_MINIMIZEUPDATES, IsGameTypeSingle() && UseDirectConnection());

    if (LevelDesc.RemoteTransport && Server == nullptr && E->s_name == "actor")
    {
        const xrClientData* localClient = RemoteServerEndpoint() != nullptr ? RemoteServerEndpoint()->ID_to_client(RemoteClientID) : nullptr;
        const bool isLocalPlayer = localClient != nullptr && localClient->owner != nullptr && localClient->owner->ID == E->ID;
        E->s_flags.set(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER, isLocalPlayer);
    }

    // A parallel (viewer) session must never spawn an object outside its own
    // bounds: the shared in-proc net layer can misroute a foreign (e.g. the
    // primary session's) spawn event into this level's queue, and spawning it
    // here would corrupt this session's physics/AI state.
    if (LevelDesc.Parallel)
    {
        Fbox box = ObjectSpace.GetBoundingVolume();
        box.grow(5.f); // small margin: exact-boundary spawns are legal
        if (!box.contains(E->o_Position))
        {
            Msg("! [sandbox] dropping misrouted spawn '%s' at [%.1f %.1f %.1f] (outside this level's bounds)", *E->s_name, E->o_Position.x, E->o_Position.y, E->o_Position.z);
            return;
        }
    }

    // Client spawn
//	T.Start		();
    const shared_str serverSection = E->s_name;
    if (IsGameTypeSingle() && !UseDirectConnection() && !UseLocalTransport() &&
        (serverSection == "actor" || serverSection == "mp_actor") && pSettings->section_exist("mp_actor"))
    {
        E->s_name = E->s_flags.is(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER) ? "actor" : "mp_actor";
    }

    CObject* O = Objects.Create(*E->s_name);

    bool bSpawned = false;
    if (O)
    {
        PROF_EVENT("g_sv_Spawn: net_Spawn");
        bSpawned = O->net_Spawn(E);
    }
    E->s_name = serverSection;

    if (!bSpawned)
    {
        if (O)
        {
            O->setDestroy(true);
            O->net_Destroy();
            if (!g_dedicated_server)
                client_spawn_manager().clear(O->ID());
            Objects.Destroy(O);
        }
        Msg("! Failed to spawn entity '%s'",*E->s_name);
        return;
    } else {
        if (!g_dedicated_server)
            client_spawn_manager().callback(O);
        //Msg			("--spawn--SPAWN: %f ms",1000.f*T.GetAsync());

        if ((E->s_flags.is(M_SPAWN_OBJECT_LOCAL)) &&
            (E->s_flags.is(M_SPAWN_OBJECT_ASPLAYER)))
        {
            if (IsDemoPlayStarted())
            {
                if (E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))
                {
                    SetControlEntity(O);
                    SetEntity(O); //do not switch !!!
                    SetDemoSpectator(O);
                }
            } else
            {
                if (CurrentEntity() != nullptr)
                {
                    CGameObject* pGO = CurrentEntity()->cast_game_object();
                    if (pGO)
                    {
                        pGO->On_B_NotCurrentEntity();
                    }
                }
                SetControlEntity(O);
                SetEntity(O); //do not switch !!!
            }
        }

        if (ALife::INVALID_OBJECT_ID != E->ID_Parent)
        {
            /*
            // Generate ownership-event
            NET_Packet			GEN;
            GEN.w_begin			(M_EVENT);
            GEN.w_u32			(E->m_dwSpawnTime);//-NET_Latency);
            GEN.w_u16			(GE_OWNERSHIP_TAKE);
            GEN.w_u16			(E->ID_Parent);
            GEN.w_u16			(u16(O->ID()));
            game_events->insert	(GEN);
            /*/
            NET_Packet GEN;
            GEN.write_start();
            GEN.read_start();
            GEN.w_object_id(O->ID());
            cl_Process_Event(E->ID_Parent, GE_OWNERSHIP_TAKE, GEN);
            //*/
        }

        if (auto* Alife = ai().get_alife())
        {
            Alife->objects().TriggerActions(EAlifeActionCallbackType::CESpawned, E->ID);
        }
    }

    /*if (E->s_flags.is(M_SPAWN_UPDATE)) {
        NET_Packet				temp;
        temp.B.count			= 0;
        E->UPDATE_Write			(temp);
        if (temp.B.count > 0)
        {
            temp.r_seek				(0);
            O->net_Import			(temp);
        }
        }*/ //:(

    //---------------------------------------------------------
    Game().OnSpawn(O);
    O->net_AfterSpawn(E);
}

CSE_ALifeSmartZone* CLevel::RemoteSmartZoneProxy(CSE_ALifeSmartZone* object, CLevel* serverLevel)
{
    if (object == nullptr || serverLevel == nullptr || serverLevel == this)
        return object;
    xr_unique_ptr<CRemoteSmartZone>& proxy = RemoteSmartZones[object->ID];
    if (proxy == nullptr)
    {
        xr_unique_ptr<CRemoteSmartZone> candidate = xr_make_unique<CRemoteSmartZone>();
        if (!candidate->Initialize(object, serverLevel))
            return nullptr;
        proxy = std::move(candidate);
    }
    return proxy.get();
}

CSE_Abstract *CLevel::spawn_item(const char* section, const Fvector &position, u32 level_vertex_id, ALife::_OBJECT_ID parent_id, bool return_item)
{
    CSE_Abstract *abstract = F_entity_Create(section);
    if (abstract == nullptr)
    {
        Msg("! CLevel::spawn_item: cannot create section '%s'", section != nullptr ? section : "<null>");
        return nullptr;
    }
    CSE_ALifeDynamicObject *dynamic_object = smart_cast<CSE_ALifeDynamicObject*>(abstract);
    if (dynamic_object && ai().get_level_graph()) {
        dynamic_object->m_tNodeID = level_vertex_id;
        CGameObject* parent_go = nullptr;
        if (parent_id != ALife::INVALID_OBJECT_ID)
        {
            CObject* parent = Objects.net_Find(parent_id);
            parent_go = parent ? parent->cast_game_object() : nullptr;
        }

        if (parent_go && ai().level_graph().valid_vertex_id(parent_go->ai_location().level_vertex_id()))
        {
            dynamic_object->m_tNodeID = parent_go->ai_location().level_vertex_id();
            if (ai().get_game_graph() && ai().game_graph().valid_vertex_id(parent_go->ai_location().game_vertex_id()))
                dynamic_object->m_tGraphID = parent_go->ai_location().game_vertex_id();
        }
        else if (ai().level_graph().valid_vertex_id(level_vertex_id) && ai().get_game_graph() && ai().get_cross_table())
            dynamic_object->m_tGraphID = ai().cross_table().vertex(level_vertex_id).game_vertex_id();
    }

    //оружие спавним с полным магазинои
    CSE_ALifeItemWeapon* weapon = abstract->cast_item_weapon();
    if (weapon)
        weapon->a_elapsed.MagazineElapsed = weapon->get_ammo_magsize();

    // Fill
    abstract->s_name._set(section);
    abstract->set_name_replace(section);
//.	abstract->s_gameid		= u8(GameID());
    abstract->o_Position = position;
    abstract->s_RP = 0xff;
    abstract->ID = ALife::INVALID_OBJECT_ID;
    abstract->ID_Parent = parent_id;
    abstract->ID_Phantom = ALife::INVALID_OBJECT_ID;
    abstract->s_flags.assign(M_SPAWN_OBJECT_LOCAL);
    abstract->RespawnTime = 0;

    if (!return_item) {
        NET_Packet P;
        abstract->Spawn_Write(P,true);
        Send(P,net_flags(true));
        F_entity_Destroy(abstract);
        return nullptr;
    }
    return abstract;
}

void CLevel::SpawnItem(const char* section, const Fvector& position, u32 level_vertex_id, ALife::_OBJECT_ID parent_id) {
    spawn_item(section, position, level_vertex_id, parent_id, false);
}

IGame_Patrol* CLevel::CreatePatrol(const char* patrol) {
    return new CPatrolPathParams(patrol);
}

void CLevel::ProcessGameSpawns()
{
    while (!game_spawn_queue.empty())
    {
        CSE_Abstract* E = game_spawn_queue.front();

        g_sv_Spawn(E);

        F_entity_Destroy(E);

        game_spawn_queue.pop_front();
    }
}
