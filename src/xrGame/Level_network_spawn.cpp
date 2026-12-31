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

extern ENGINE_API bool g_appLoaded;

void SpawnVisuals::Request(CSE_Abstract* Entity, xr_vector<shared_str>* Names)
{
    if (g_dedicated_server)
        return;

    const auto request = [Names](const char* Name)
    {
        ::Render->model_Request(Name, EModelRequestPriority::High);
        if (Names)
            Names->emplace_back(Name);
    };

    if (pSettings->section_exist(Entity->s_name))
    {
        if (pSettings->line_exist(Entity->s_name, "visual"))
            request(pSettings->r_string(Entity->s_name, "visual"));

        if (pSettings->line_exist(Entity->s_name, "hud"))
        {
            const char* Hud = pSettings->r_string(Entity->s_name, "hud");
            if (pSettings->section_exist(Hud))
            {
                if (pSettings->line_exist(Hud, "item_visual"))
                    request(pSettings->r_string(Hud, "item_visual"));
                else if (pSettings->line_exist(Hud, "visual"))
                    request(pSettings->r_string(Hud, "visual"));
            }
        }
    }

    if (CSE_Visual* Visual = Entity->visual())
    {
        const char* Name = Visual->get_visual();
        if (Name && Name[0])
            request(Name);
    }
}

bool NET_Event::import(NET_Packet& P)
{
    data.clear();
    P.r_begin(pktype); //VERIFY(M_EVENT==ID);
    switch (pktype)
    {
    case M_SPAWN:
        {
            shared_str section;
            P.r_stringZ(section);
            spawn.reset(F_entity_Create(section.c_str()));
            if (!spawn || !spawn->Spawn_Read(P))
                return false;

            if (spawn->s_flags.is(M_SPAWN_UPDATE))
                spawn->UPDATE_Read(P);

            destination = spawn->ID;
            if (destination == ALife::INVALID_OBJECT_ID)
                return false;

            if (!spawn->s_flags.is(M_SPAWN_OFFLINE))
                SpawnVisuals::Request(spawn.get(), &spawn_visuals);

            // Keep the original packet for updating a registered ALife replica in place.
            P.read_start();
        }break;
    case M_EVENT:
        {
            P.r_u32(timestamp);
            timestamp += u32(g_dwEventDelay);
            P.r_u16(type);
            destination = P.r_object_id();
        }break;
    case M_SAVE_PACKET_OBJECTS:
    case M_ADD_RESTRICTION:
    case M_REMOVE_RESTRICTION:
    case M_REMOVE_ALL_RESTRICTIONS:
    case M_STATISTIC_UPDATE:
    case M_FILE_TRANSFER:
    case M_GAME_EVENT:
        {
        }break;
    default:
        {
            VERIFY(0);
        }break;
    }

    u32 size = P.r_elapsed();
    if (size)
    {
        data.resize(size);
        P.r(&*data.begin(),size);
    }
    return true;
}

bool CLevel::IsSpawnReady(const NET_Event& Event)
{
    if (Event.pktype != M_SPAWN)
        return true;

    if (const CObject* object = Objects.net_Find(Event.destination))
        return !object->getDestroy();

    if (!g_appLoaded || Device.dwPrecacheFrame || g_dedicated_server)
        return true;

    for (const shared_str& name : Event.spawn_visuals)
    {
        EModelLoadState state = ::Render->model_GetState(name.c_str());
        if (state == EModelLoadState::NotRequested)
        {
            ::Render->model_Request(name.c_str(), EModelRequestPriority::High);
            state = ::Render->model_GetState(name.c_str());
        }
        if (state == EModelLoadState::Loading)
            return false;
    }

    return true;
}

void CLevel::seobject_spawn(NET_Event& Event)
{
    PROF_EVENT("seobject_spawn");

    CSE_Abstract* E = Event.spawn.release();
    if (!E)
        return;

    E->m_wVersion = SPAWN_VERSION;

    if (!E->m_gameType.MatchType(u16(GameID())) || !E->match_configuration())
    {
        F_entity_Destroy(E);
        return;
    }

    R_ASSERT(E->ID != ALife::INVALID_OBJECT_ID);

    // An ALife object may already have been materialized before its spawn event.
    if (Objects.net_Find(E->ID))
    {
        F_entity_Destroy(E);
        return;
    }

    if (OnServer() && !IsGameTypeSingle())
        E->s_flags.set(M_SPAWN_OBJECT_LOCAL, true);

    const bool offline = E->s_flags.is(M_SPAWN_OFFLINE);
    if (OnClient() && IsGameTypeSingle() && ai().get_alife())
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

                NET_Packet P;
                Event.implication(P);
                R_ASSERT(replica->Spawn_Read(P));
                if (replica->s_flags.is(M_SPAWN_UPDATE))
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
                clobject_Spawn(E);
            return; // ALife owns this SE now.
        }
    }

    if (!offline)
        clobject_Spawn(E);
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

void CLevel::clobject_Spawn(CSE_Abstract* E)
{
    if (LevelDesc.Parallel)
    {
        Fbox box = ObjectSpace.GetBoundingVolume();
        box.grow(5.f);
        if (!box.contains(E->o_Position))
        {
            Msg("! Spawn outside level bounds: '%s'", *E->s_name);
            return;
        }
    }

    const shared_str serverSection = E->s_name;
    if (IsGameTypeSingle() && (serverSection == "actor" || serverSection == "mp_actor") &&
        pSettings->section_exist("mp_actor"))
    {
        E->s_name = E->s_flags.is(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER) ? "actor" : "mp_actor";
    }

    CObject* O = Objects.Create(*E->s_name);
    bool spawned = false;
    if (O)
    {
        PROF_EVENT("clobject_Spawn: net_Spawn");
        spawned = O->net_Spawn(E);
    }
    E->s_name = serverSection;

    if (!spawned)
    {
        if (O)
        {
            O->setDestroy(true);
            O->net_Destroy();
            if (!g_dedicated_server)
                client_spawn_manager().clear(O->ID());
            Objects.Destroy(O);
        }
        Msg("! Failed to spawn entity '%s'", *E->s_name);
        return;
    }

    if (!g_dedicated_server)
        client_spawn_manager().callback(O);

    if (E->s_flags.is(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER))
    {
        if (IsDemoPlay())
        {
            if (E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))
            {
                SetControlEntity(O);
                SetEntity(O);
                SetDemoSpectator(O);
            }
        }
        else
        {
            if (CurrentEntity())
            {
                if (CGameObject* current = CurrentEntity()->cast_game_object())
                    current->On_B_NotCurrentEntity();
            }
            SetControlEntity(O);
            SetEntity(O);
        }
    }

    if (E->ID_Parent != ALife::INVALID_OBJECT_ID)
    {
        NET_Packet P;
        P.write_start();
        P.w_object_id(O->ID());
        P.read_start();
        cl_Process_Event(E->ID_Parent, GE_OWNERSHIP_TAKE, P);
    }

    if (auto* alife = ai().get_alife())
        alife->objects().TriggerActions(EAlifeActionCallbackType::CESpawned, E->ID);

    Game().OnSpawn(O);
    O->net_AfterSpawn(E);

    if (OnServer())
    {
        if (CGameObject* object = O->cast_game_object())
            SyncObjectState(*object);
    }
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

        clobject_Spawn(E);

        F_entity_Destroy(E);

        game_spawn_queue.pop_front();
    }
}
