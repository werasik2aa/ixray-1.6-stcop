#include "StdAfx.h"
#include "pch_script.h"
#include "Level.h"
#include "Level_Bullet_Manager.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "game_cl_base.h"
#include "game_cl_single.h"
#include "PHCommander.h"
#include "NET_Queue.h"
#include "MainMenu.h"
#include "../xrCore/BackgroundLoad.h"
#include "../xrEngine/Engine.h"
#include "space_restriction_manager.h"
#include "ai_space.h"
#include "../xrScripts/script_engine.h"
#include "stalker_animation_data_storage.h"
#include "client_spawn_manager.h"
#include "seniority_hierarchy_holder.h"
#include "UIGameCustom.h"
#include "../xrEngine/string_table.h"
#include "file_transfer.h"
#include "ui/UIGameTutorial.h"
#include "ui/UIPdaWnd.h"
#include "Actor.h"
#include "Inventory.h"
#include "inventory_item.h"
#include "holder_custom.h"
#include "ai/monsters/ai_monster_squad_manager.h"

#include "../xrPhysics/PhysicsCommon.h"

extern bool g_b_ClearGameCaptions;

void CLevel::remove_objects()
{
    PROF_EVENT("remove_objects");
    xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());

    monster_squad().ClearLinksForTeardown();
    if (!IsGameTypeSingle())
        Msg("CLevel::remove_objects - Start");

    // Do not run simulation or process queued spawns while discarding the old world.
    ClearAllObjects();
    Objects.DestroyQueued();

    if (OnServer())
        Server->SLS_Clear();

    // Local destruction events and any pending messages refer to the old world.
    StartProcessQueue();
    while (net_msg_Retreive())
        net_msg_Release();
    EndProcessQueue();

    game_events->queue.clear();
    m_pressed_actions.clear();
    m_PendingSpawnEvent = nullptr;
    PendingSpawnID = ALife::INVALID_OBJECT_ID;
    snd_Events.clear();

    BulletManager().Clear();
    ph_commander().clear();
    ph_commander_scripts().clear();

    space_restriction_manager().clear();

    g_b_ClearGameCaptions = true;

    ai().script_engine().collect_all_garbage();

    stalker_animation_data_storage().clear();

    VERIFY(Render);
    Render->models_Clear(false);

    Render->clear_static_wallmarks();

#ifdef DEBUG
    if (!g_dedicated_server)
        if (!client_spawn_manager().registry().empty())
            client_spawn_manager().dump();
#endif // DEBUG
    if (!g_dedicated_server)
    {
        VERIFY(client_spawn_manager().registry().empty());
        client_spawn_manager().clear();
    }

    g_pGamePersistent->destroy_particles(false);
    if (!IsParallel())
        ::Sound->stop_emitters();

//.	xr_delete									(m_seniority_hierarchy_holder);
//.	m_seniority_hierarchy_holder				= new CSeniorityHierarchyHolder();
    if (!IsGameTypeSingle()) Msg("CLevel::remove_objects - End");
}

#ifdef DEBUG
    extern void show_animation_stats();
#endif // DEBUG

void CLevel::net_Stop()
{
    {
        xrCriticalSectionGuard guard(&Engine.Sheduler.UpdateMutex());
        Device.seqFrameMT.Remove(&NetworkProcessor);
        Device.seqFrame.Remove(&NetworkProcessor);
    }

    PlacementSession.reset();
    if (!LevelDesc.Parallel && g_pGamePersistent)
        g_pGamePersistent->Environment().SetRemoteWeather(false);
    bReady = false;
    if (g_hud != nullptr)
        g_hud->OnDisconnected();
    Msg("- Disconnect");
    if (BackgroundLoad::GetStage() == EBackgroundLoadStage::Gameplay && Device.dwPrecacheFrame == 0)
        g_pGamePersistent->SaveLearnedModels(name().c_str());
    script_client_events.clear();

    if (CurrentGameUI())
    {
        CurrentGameUI()->HideShownDialogs();
        CurrentGameUI()->PdaMenu()->Reset();
        CurrentGameUI()->ClearDialogs();
    }

    if (Flow.Tutorial && !Flow.Tutorial->Persistent())
        Flow.Tutorial->Stop();

    if (Flow.RetiringTutorial && !Flow.RetiringTutorial->Persistent())
        Flow.RetiringTutorial->Stop();

    bReady = false;
    m_bGameConfigStarted = false;

    if (m_file_transfer)
        xr_delete(m_file_transfer);

    if (IsDemoPlay() && m_current_spectator) //destroying demo spectator ...
    {
        m_current_spectator->setDestroy(true);
        SetControlEntity(nullptr); //m_current_spectator == CurrentControlEntity()
        m_current_spectator = nullptr;

    }else
    if (IsDemoSave() && !IsDemoInfoSaved())
        SaveDemoInfo();

    remove_objects();
    game_configured = false;

    IPureClient::Disconnect();

    if (Server)
    {
        Server->Disconnect();
        xr_delete(Server);
    }
    else if (game)
    {
        if (game_cl_Single* single = game->cast_game_cl_single())
            single->DestroyALife();
    }

    IGame_Level::net_Stop();
    ai().script_engine().collect_all_garbage();


#ifdef DEBUG
    show_animation_stats();
#endif // DEBUG

    if (!LevelDesc.Parallel)
        g_pGamePersistent->OnGameEnd();
}


void CLevel::ClearAllObjects()
{
    PROF_EVENT("CLevel::ClearAllObjects");

    xr_vector<CObject*> objects;
    objects.reserve(Objects.o_count());
    for (u32 i = 0; i < Objects.o_count(); ++i)
        objects.push_back(Objects.o_get_by_iterator(i));

    for (CObject* object : objects)
    {
        CObject* parent = object->H_Parent();
        if (!parent)
            continue;

        NET_Packet P;
        P.write_start();
        P.w_object_id(object->ID());
        P.w_u8(1);
        P.read_start();
        cl_Process_Event(parent->ID(), GE_OWNERSHIP_REJECT, P);

        if (object->H_Parent())
        {
            // Broken ownership must still be released before either endpoint is deleted.
            Msg("! ClearAllObjects: detaching object [%u] from [%u]", object->ID(), parent->ID());
            if (CInventoryItem* item = object->cast_inventory_item())
            {
                if (CInventoryItem* parentItem = parent->cast_inventory_item())
                {
                    parentItem->m_children.erase(object->ID());
                    item->m_attach_parent = nullptr;
                }
            }
            object->SetTmpPreDestroy(true);
            object->H_SetParent(nullptr, true);
        }
    }

    for (CObject* object : objects)
    {
        R_ASSERT(!object->H_Parent());
        if (CInventoryItem* item = object->cast_inventory_item())
            if (item->m_pInventory)
                item->m_pInventory->DetachItemOnDestroy(item);

        // A demo spectator has no network entity and survives a replay restart.
        if (object == m_current_spectator || object->getDestroy())
            continue;

        if (CGameObject* GO = object->cast_game_object())
        {
            Game().OnDestroy(GO);
            NET_Packet P;
            GO->OnEvent(P, GE_DESTROY);
        }
        object->setDestroy(true);
    }
}
