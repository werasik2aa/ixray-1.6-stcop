#include "StdAfx.h"
#include "pch_script.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "Level.h"
#include "game_cl_base.h"
#include "game_sv_mp.h"
#include "game_cl_base_weapon_usage_statistic.h"
#include "ai_space.h"
#include "object_broker.h"
#include "file_transfer.h"
#include "screenshot_server.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#include "SaveObjectHelpers.h"
#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "game_sv_single.h"

#include "ui/UIInventoryUtilities.h"

#include "FreeMP/game_sv_freemp.h"


#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/x_ray.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrEngine/string_table.h"

#ifdef DEBUG_DRAW
#	define USE_DESIGNER_KEY
#endif

#ifdef USE_DESIGNER_KEY
#	include "xrServer_Objects_ALife_Monsters.h"
#endif


void xrServer::SLS_Clear()
{
    u32 mode = net_flags(true, true);
    while (!entities.empty())
    {
        bool found = false;
        xrS_entities::const_iterator I = entities.begin();
        xrS_entities::const_iterator E = entities.end();
        for (; I != E; ++I)
        {
            if ((*I).second->ID_Parent != ALife::INVALID_OBJECT_ID)
            {
                continue;
            }
            found = true;
            Perform_destroy((*I).second, mode);
            break;
        }
        if (!found) // R_ASSERT(found);
        {
            I = entities.begin();
            E = entities.end();
            for (; I != E; ++I)
            {
                if (I->second)
                {
                    Msg("! ERROR: can't destroy object [%d][%s] with parent [%d]",
                        I->second->ID,
                        I->second->s_name.size() ? I->second->s_name.c_str() : "unknown",
                        I->second->ID_Parent
                    );
                }
                else
                {
                    Msg("! ERROR: can't destroy entity [%d][?] with parent[?]", I->first);
                }
            }
            Msg("! ERROR: FATAL: can't delete all entities !");
            entities.clear();
        }
    }
    LevelSpawnIds.clear();
}

bool xrServer::LoadSpawnResource()
{
    if (OwnerLevel == nullptr || !OwnerLevel->HasLevelResource(ELevelResource::Spawn))
        return false;
    if (game_sv_Single* single = game != nullptr ? game->cast_game_sv_single() : nullptr; single != nullptr && single->custom_sls_default())
    {
        single->SetSpawnResourceEnabled(true);
        SLS_Default();
        return true;
    }
    if (game != nullptr && game->custom_sls_default())
    {
        SLS_Default();
        return true;
    }
    string_path spawnPath;
    if (!FS.exist(spawnPath, "$level$", "level.spawn"))
        return false;
    SLS_Default();
    return true;
}

bool xrServer::UnloadSpawnResource()
{
    if (game_sv_Single* single = game != nullptr ? game->cast_game_sv_single() : nullptr; single != nullptr && single->custom_sls_default())
    {
        single->SetSpawnResourceEnabled(false);
        return true;
    }
    if (game != nullptr && game->custom_sls_default())
    {
        SLS_Clear();
        return true;
    }
    xr_vector<ALife::_OBJECT_ID> roots;
    xr_vector<ALife::_OBJECT_ID> remaining;
    for (const ALife::_OBJECT_ID id : LevelSpawnIds)
    {
        CSE_Abstract* entity = ID_to_entity(id);
        if (entity == nullptr)
            continue;
        (entity->ID_Parent == ALife::INVALID_OBJECT_ID ? roots : remaining).push_back(id);
    }
    for (const ALife::_OBJECT_ID id : roots)
    {
        if (CSE_Abstract* entity = ID_to_entity(id))
            Perform_destroy(entity, net_flags(true, true));
    }
    for (const ALife::_OBJECT_ID id : remaining)
    {
        CSE_Abstract* entity = ID_to_entity(id);
        if (entity == nullptr)
            continue;
        if (entity->ID_Parent != ALife::INVALID_OBJECT_ID)
        {
            if (CSE_Abstract* parent = ID_to_entity(entity->ID_Parent))
                Perform_reject(entity, parent, 2 * NET_Latency);
        }
        if (entity->ID_Parent == ALife::INVALID_OBJECT_ID)
            Perform_destroy(entity, net_flags(true, true));
    }
    LevelSpawnIds.clear();
    return true;
}

void xrServer::SLS_Default()
{
    if (OwnerLevel != nullptr && !OwnerLevel->HasLevelResource(ELevelResource::Spawn))
        return;
    if (game->custom_sls_default())
    {
        game->sls_default();
        return;
    }

#ifdef USE_DESIGNER_KEY
    bool _designer = !!strstr(Core.Params, "-designer");
    CSE_ALifeCreatureActor* _actor = 0;
#endif

    string_path fn_spawn;
    if (FS.exist(fn_spawn, "$level$", "level.spawn"))
    {
        IReader* SP = FS.r_open(fn_spawn);
        NET_Packet P;
        u32 S_id;
        for (IReader* S = SP->open_chunk_iterator(S_id); S; S = SP->open_chunk_iterator(S_id, S))
        {
            P.B.data.resize(S->length());
            S->r(P.B.data.data(),P.B.data.size());

            u16 ID;
            P.r_begin(ID);
            R_ASSERT(M_SPAWN == ID);
            ClientID clientID;
            clientID.set(0);

            CSE_Abstract* entity = Process_spawn(P, clientID);
            if (entity != nullptr)
                LevelSpawnIds.insert(entity->ID);
#ifdef USE_DESIGNER_KEY
            if (_designer)
            {
                CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(entity);
                if (actor)
                {
                    _actor = actor;
                }
            }
#endif
        }
        FS.r_close(SP);
    }

#ifdef USE_DESIGNER_KEY
    if (!_designer)
    {
        return;
    }

    if (_actor)
    {
        return;
    }

    _actor = smart_cast<CSE_ALifeCreatureActor*>(F_entity_Create("actor"));
    _actor->o_Position = Fvector().set(0.f, 0.f, 0.f);
    _actor->set_name_replace("designer");
    _actor->s_flags.flags |= M_SPAWN_OBJECT_ASPLAYER;
    NET_Packet packet;
    if (EngineExternal()[EEngineExternalSystem::AdvancedSerialization])
    {
        SaveObjectNetPacketHelper::PrepareLocalSpawnPacket(packet, *_actor);
    } else
    {
        packet.w_begin(M_SPAWN);
        _actor->Spawn_Write(packet, true);
    }

    u16 id;
    packet.r_begin(id);
    R_ASSERT(id == M_SPAWN);
    ClientID clientID;
    clientID.set(0);
    Process_spawn(packet, clientID);
#endif
}

void xrServer::SLS_Load(IReader& fs)
{
    VERIFY(!EngineExternal()[EEngineExternalSystem::AdvancedSerialization]);
    // Generate spawn+update
    NET_Packet P;
    u16 u_id = 0xffff;
    u32 C;
    for (IReader* F = fs.open_chunk_iterator(C); F; F = fs.open_chunk_iterator(C, F))
    {
        // Spawn
        P.B.data.resize(F->r_u16());
        F->r(P.B.data.data(),P.B.data.size());
        P.r_begin(u_id);
        R_ASSERT(M_SPAWN == u_id);
        ClientID clientID;
        clientID.set(0);
        Process_spawn(P, clientID);

        // Update
        P.B.data.resize(F->r_u16());
        F->r(P.B.data.data(),P.B.data.size());
        P.r_begin(u_id);
        R_ASSERT(M_UPDATE == u_id);

        clientID.set(0);
        Process_update(P, clientID);
    }
}

void xrServer::SLS_Save(IWriter& fs)
{
    VERIFY(!EngineExternal()[EEngineExternalSystem::AdvancedSerialization]);
    // Generate spawn+update
    NET_Packet P;
    u32 position;
    xrS_entities::iterator I = entities.begin(), E = entities.end();
    for (u32 C = 0; I != E; ++I, ++C)
    {
        CSE_Abstract* E_ = I->second;

        fs.open_chunk(C);

        // Spawn
        E_->Spawn_Write(P, true);
        I_ASSERT_M(P.B.data.size() <= u16(-1), "(Spawn_Write) Object [%s] contains more data than save data limit, current size [%d], max [%d]", E_->name(), P.B.data.size(), u16(-1));
        fs.w_u16(u16(P.B.data.size()));
        fs.w(P.B.data.data(),P.B.data.size());

        // Update
        P.w_begin(M_UPDATE);
        P.w_object_id(E_->ID);
        P.w_chunk_open8(position);
        E_->UPDATE_Write(P);
        P.w_chunk_close8(position);

        I_ASSERT_M(P.B.data.size() <= u16(-1), "(Spawn_Write) Object [%s] contains more data than save data limit, current size [%d], max [%d]", E_->name(), P.B.data.size(), u16(-1));
        fs.w_u16(u16(P.B.data.size()));
        fs.w(P.B.data.data(),P.B.data.size());

        fs.close_chunk();
    }
}
