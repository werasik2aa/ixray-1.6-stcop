#include "StdAfx.h"
#include "pch_script.h"
#include "Level.h"
#include "Level_Bullet_Manager.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "game_cl_base.h"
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
#include "holder_custom.h"
#include "ai/monsters/ai_monster_squad_manager.h"

#include "../xrPhysics/PhysicsCommon.h"

extern bool g_b_ClearGameCaptions;

void CLevel::remove_objects()
{
    remove_objects(false);
}

void CLevel::remove_objects(bool PreserveTeardown)
{
    PROF_EVENT("remove_objects");
    // Only the whole-world removal path suppresses cross-object script/squad
    // notifications. Ordinary ALife switches continue through net_Relcase.
    struct CTeardownScope
    {
        bool& Flag;
        const bool Previous;
        const bool Preserve;
        explicit CTeardownScope(bool& Value, bool PreserveTeardown) : Flag(Value), Previous(Value), Preserve(PreserveTeardown)
        {
            Flag = true;
        }
        ~CTeardownScope()
        {
            Flag = Previous || Preserve;
        }
    } TeardownScope(WorldTeardown, PreserveTeardown);
    if (!TeardownScope.Previous)
    {
        monster_squad().ClearLinksForTeardown();
    }
    if (!IsGameTypeSingle()) Msg("CLevel::remove_objects - Start");
    bool b_stored = psDeviceFlags.test(rsDisableObjectsAsCrows);

    int loop = 5;
    while (loop)
    {
        if (OnServer())
        {
            R_ASSERT(Server);
            Server->SLS_Clear();
        }

        if (OnClient())
            ClearAllObjects();

        for (int i=0; i<20; ++i)
        {
            snd_Events.clear();
            psNET_Flags.set(NETFLAG_MINIMIZEUPDATES,false);
            // ugly hack for checks that update is twice on frame
            // we need it since we do updates for checking network messages
            ++(Device.dwFrame);
            psDeviceFlags.set(rsDisableObjectsAsCrows,true);
            ClientReceive();
            ProcessGameEvents();
            Objects.Update(false);
            #ifdef DEBUG
            Msg("Update objects list...");
            #endif // #ifdef DEBUG
            Objects.dump_all_objects();
        }

        if (Objects.o_count()==0)
            break;
        else
        {
            --loop;
            Msg("Objects removal next loop. Active objects count=%d", Objects.o_count());
        }

    }

    BulletManager().Clear();
    ph_commander().clear();
    ph_commander_scripts().clear();
    m_postponedPackets.clear();

    space_restriction_manager().clear();

    psDeviceFlags.set(rsDisableObjectsAsCrows, b_stored);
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
    PlacementSession.reset();
    bReady = false;
    if (g_hud != nullptr)
        g_hud->OnDisconnected();
    Msg("- Disconnect");
    if (BackgroundLoad::GetStage() == EBackgroundLoadStage::Gameplay && Device.dwPrecacheFrame == 0)
        g_pGamePersistent->SaveLearnedModels(name().c_str());
    m_postponedPackets.clear();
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
    WorldTeardown = true;

    //WARNING ! remove_objects() uses this flag, so position of this line must e here ..
    game_configured = false;

    IGame_Level::net_Stop();
    IPureClient::Disconnect();

    if (Server)
    {
        Server->Disconnect();
        xr_delete(Server);
    }

    ai().script_engine().collect_all_garbage();


#ifdef DEBUG
    show_animation_stats();
#endif // DEBUG

    if (!LevelDesc.Parallel)
        g_pGamePersistent->OnGameEnd();
}


void CLevel::DestroyConnection()
{
    if (!UseLocalTransport())
    {
        NetworkClient::DestroyConnection();
        return;
    }

    if (RemoteServer != nullptr)
        RemoteServer->DisconnectLocalClient(RemoteClientID);
    RemoteServer = nullptr;
    RemoteClientID.set(0);
}

void CLevel::ClearAllObjects()
{
    u32 CLObjNum = Level().Objects.o_count();

    bool ParentFound = true;

    while (ParentFound)
    {
        ParentFound = false;
        for (u32 i=0; i<CLObjNum; i++)
        {
            CObject* pObj = Level().Objects.o_get_by_iterator(i);
            if (pObj->getDestroy() || !pObj->H_Parent()) continue;
            //-----------------------------------------------------------
            NET_Packet GEN;
            GEN.w_begin(M_EVENT);
            //---------------------------------------------
            GEN.w_u32(Level().timeServer());
            GEN.w_u16(GE_OWNERSHIP_REJECT);
            GEN.w_object_id(pObj->H_Parent()->ID());
            GEN.w_object_id(pObj->ID());
            GEN.w_u8(1);
            game_events->insert(GEN);
            if (DebugEvents) ProcessGameEvents();
            //-------------------------------------------------------------
            ParentFound = true;
            //-------------------------------------------------------------
#ifdef DEBUG
            Msg("Rejection of %s[%d] from %s[%d]", *(pObj->cNameSect()), pObj->ID(), *(pObj->H_Parent()->cNameSect()), pObj->H_Parent()->ID());
#endif
        };
        ProcessGameEvents();
    };

    CLObjNum = Level().Objects.o_count();

    for (u32 i=0; i<CLObjNum; i++)
    {
        CObject* pObj = Level().Objects.o_get_by_iterator(i);
        if (pObj->H_Parent() != nullptr)
        {
            if (IsGameTypeSingle())
            {
                FATAL("pObj->H_Parent()==nullptr");
            } else
            {
                Msg("! ERROR: object's parent is not nullptr");
            }
        }

        //-----------------------------------------------------------
        NET_Packet GEN;
        GEN.w_begin(M_EVENT);
        //---------------------------------------------
        GEN.w_u32(Level().timeServer());
        GEN.w_u16(GE_DESTROY);
        GEN.w_object_id(pObj->ID());
        game_events->insert(GEN);
        if (DebugEvents) ProcessGameEvents();
        //-------------------------------------------------------------
        ParentFound = true;
        //-------------------------------------------------------------
#ifdef DEBUG
        Msg("Destruction of %s[%d]", *(pObj->cNameSect()), pObj->ID());
#endif
    };
    ProcessGameEvents();
}
