#include "StdAfx.h"
#include "pch_script.h"
#include "../xrScripts/script_engine.h"
#include "Entity.h"
#include "xrServer_Objects.h"
#include "Level.h"
#include "xrMessages.h"
#include "game_cl_base.h"
#include "NET_Queue.h"
//#include "Physics.h"
#include "xrServer.h"
#include "Actor.h"
#include "game_news.h"
#include "ui/UIGameCustom.h"
#include "ui/UITalkWnd.h"
#include "ui/UIPdaWnd.h"
#include "Vehicles/Car/Car.h"
#include "game_cl_base_weapon_usage_statistic.h"
#include "ai_space.h"
#include "alife_simulator.h"
#include "ScriptsSubsystems/StoryID/StoryIDManager.h"
#include "alife_registry_wrappers.h"
#include "map_manager.h"
#include "GametaskManager.h"
#include "saved_game_wrapper.h"
#include "level_graph.h"
#include "file_transfer.h"
#include "Message_Filter.h"
#include "../xrPhysics/IPHWorld.h"

#ifdef DEBUG
s32 lag_simmulator_min_ping = 0;
s32 lag_simmulator_max_ping = 0;
static bool SimmulateNetworkLag()
{
    static u32 max_lag_time = 0;

    if (!lag_simmulator_max_ping && !lag_simmulator_min_ping)
        return false;

    if (!max_lag_time || (max_lag_time <= Device.dwTimeGlobal))
    {
        CRandom tmp_random(Device.dwTimeGlobal);
        max_lag_time = Device.dwTimeGlobal + tmp_random.randI(lag_simmulator_min_ping, lag_simmulator_max_ping);
        return false;
    }
    return true;
}
#endif

void CLevel::ClientReceive()
{
    PROF_EVENT("CLevel::ClientReceive");
    if (!IsDemoPlay())
        ReceivePackets();
    m_dwRPC = 0;
    m_dwRPS = 0;

    if (IsDemoPlayStarted())
    {
        ReadDemoPackets();
    }
#ifdef DEBUG
    if (SimmulateNetworkLag())
        return;
#endif
    for (;;)
    {
        StartProcessQueue();
        NET_Packet* queued = net_msg_Retreive();
        if (!queued)
        {
            EndProcessQueue();
            break;
        }

        NET_Packet P = std::move(*queued);
        net_msg_Release();
        EndProcessQueue();

        m_dwRPC++;
        m_dwRPS += P.B.data.size();
        if (P.B.data.size() < sizeof(u16))
            continue;

        if (IsDemoSaveStarted())
            SavePacket(P);

        u16 m_type;
        P.r_begin(m_type);
        if (m_type == M_COMPRESSED_PACKET)
        {
            if (!DecompressPacket(P))
                continue;

            P.r_begin(m_type);
            if (m_type != M_SV_SPAWNS && m_type != M_CL_UPDATE_OBJECTS &&
                m_type != M_SV_UPDATE_OBJECTS && m_type != M_SAVE_PACKET_OBJECTS)
                continue;
        }

        switch (m_type)
        {
        case M_SPAWN:
            {
                if (!bReady) //!m_bGameConfigStarted ||
                {
                    Msg("! Unconventional M_SPAWN received : bReady[%s] | deny_m_spawn[%s]",
                        (bReady) ? "true" : "false",
                        deny_m_spawn ? "true" : "false");
                    break;
                }
                game_events->insert(P);
                if (DebugEvents) ProcessGameEvents();
            }
            break;
        case M_SV_SPAWNS:
            {
                if (!bReady)
                    break;

                NET_Packet spawn;
                while (!P.r_eof())
                {
                    if (P.r_elapsed() < sizeof(u32))
                        break;

                    const u32 size = P.r_u32();
                    if (size < sizeof(u16) || size > P.r_elapsed())
                    {
                        Msg("! Invalid spawn batch record size: %u", size);
                        break;
                    }

                    spawn.B.data.resize(size);
                    P.r(spawn.B.data.data(), size);
                    spawn.timeReceive = P.timeReceive;

                    u16 type;
                    spawn.r_begin(type);
                    if (type != M_SPAWN)
                    {
                        Msg("! Invalid packet type in spawn batch: %u", type);
                        break;
                    }

                    game_events->insert(spawn);
                    if (DebugEvents) ProcessGameEvents();
                }
            }
            break;
        case M_EVENT:
        {
            if (P.r_elapsed() < sizeof(u32) + sizeof(u16) + sizeof(ALife::_OBJECT_ID))
                break;

            if (!bReady || !game || HasPendingGameEvents())
            {
                game_events->insert(P);
                if (DebugEvents) ProcessGameEvents();
                break;
            }

            P.r_u32(); // event timestamp
            const u16 type = P.r_u16();
            const ALife::_OBJECT_ID id = P.r_object_id();
            cl_Process_Event(id, type, P);
            break;
        }
        case M_EVENT_PACK:
        {
            NET_Packet event;
            while (!P.r_eof())
            {
                const u32 size = P.r_u8();
                if (size < 2 * sizeof(u16) + sizeof(u32) + sizeof(ALife::_OBJECT_ID) || size > P.r_elapsed())
                    break;

                event.B.data.resize(size);
                P.r(event.B.data.data(), size);
                event.timeReceive = P.timeReceive;

                u16 packetType;
                event.r_begin(packetType);
                if (packetType != M_EVENT)
                    break;

                if (!bReady || !game || HasPendingGameEvents())
                {
                    game_events->insert(event);
                    if (DebugEvents) ProcessGameEvents();
                    continue;
                }

                event.r_u32(); // event timestamp
                const u16 type = event.r_u16();
                const ALife::_OBJECT_ID id = event.r_object_id();
                cl_Process_Event(id, type, event);
            }
            break;
        }
        case M_UPDATE:
            {
                game->net_import_update(P);
            }break;
        case M_GTIME_UPDATE:
            game->net_import_GameTime(P);
            break;
        case M_CL_UPDATE_OBJECTS:
        {
            Objects.net_Import(P);
            if (OnClient())
                UpdateDeltaUpd(timeServer());

            if (physics_world())
                SetNumCrSteps(CalculateCrPrSteps(P.timeReceive));
            break;
        }
        case M_SV_UPDATE_OBJECTS:
        {
            if (OnClient() && ai().get_alife())
                ai().alife().net_Import(P);
            break;
        }
        case M_COOP_DIALOG:
            if (OnClient() && CurrentGameUI() && CurrentGameUI()->TalkMenu)
                CurrentGameUI()->TalkMenu->net_Import(P);
            break;
        case M_GAME_MESSAGE:
        {
            const bool talk_message = P.r_bool();
            const bool has_rect = P.r_bool();
            GAME_NEWS_DATA data;
            P.r_stringZ(data.news_caption);
            P.r_stringZ(data.news_text);
            P.r_stringZ(data.texture_name);

            shared_str templ_name;
            s32 delay = 0;
            if (talk_message)
                P.r_stringZ(templ_name);
            else
            {
                delay = P.r_s32();
                const s32 show_time = P.r_s32();
                const s32 type = P.r_s32();
                if (delay < 0 || show_time < 0 || type < GAME_NEWS_DATA::eNews || type > GAME_NEWS_DATA::eTalk)
                    break;

                data.m_type = GAME_NEWS_DATA::ENewsKind(type);
                if (show_time)
                    data.show_time = show_time;
            }

            if (has_rect)
                P.r(&data.tex_rect, sizeof(Frect));
            R_ASSERT(P.r_eof());

            if (talk_message)
            {
                if (CActor* actor = Actor())
                {
                    data.m_type = GAME_NEWS_DATA::eTalk;
                    data.receive_time = GetGameTime();
                    actor->game_news_registry->registry().objects().push_back(data);
                }

                if (CUIGameCustom* ui = CurrentGameUI(); templ_name.size() && ui && ui->TalkMenu && ui->TalkMenu->IsActiveTalkUi())
                {
                    if (has_rect)
                        ui->TalkMenu->AddIconedMessage(*data.news_text, *data.texture_name, data.tex_rect, *templ_name);
                    else
                        ui->TalkMenu->AddIconedMessage(*data.news_caption, *data.news_text, *data.texture_name, *templ_name);
                }
            }
            else if (CActor* actor = Actor())
            {
                if (delay)
                    actor->AddGameNews_deffered(data, delay);
                else
                    actor->AddGameNews(data);
            }
            break;
        }
        case M_SV_STORY_IDS:
            if (OnClient() && ai().get_alife() && EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
                CScriptStoryIDManager::GetInstance().net_Import(P);
            break;
        case M_SV_MAP_LOCATIONS:
            if (OnClient() && game_configured && ai().get_alife())
                MapManager().net_Import(P);
            break;
        case M_SV_GAME_NEWS:
            if (OnClient() && Actor())
            {
                auto& history = Actor()->game_news_registry->registry().objects();
                if (P.r_bool())
                    history.clear();
                while (!P.r_eof())
                {
                    GAME_NEWS_DATA news;
                    news.m_type = GAME_NEWS_DATA::ENewsKind(P.r_u8());
                    news.receive_time = P.r_u64();
                    news.show_time = P.r_s32();
                    P.r_stringZ(news.news_caption);
                    P.r_stringZ(news.news_text);
                    P.r_stringZ(news.texture_name);
                    P.r(&news.tex_rect, sizeof(Frect));
                    history.push_back(news);
                }
                if (CurrentGameUI() && CurrentGameUI()->PdaMenu())
                    CurrentGameUI()->PdaMenu()->PdaContentsChanged(pda_section::news, false);
            }
            break;
        case M_SV_GAME_TASKS:
            if (OnClient() && game_configured && ai().get_alife())
                GameTaskManager()->net_Import(P);
            break;
        case M_SV_CAR_SEAT_RESULT:
        {
            if (!OnClient() || P.r_elapsed() < sizeof(ALife::_OBJECT_ID) + sizeof(u32) + sizeof(u8))
                break;
            const ALife::_OBJECT_ID id = P.r_object_id();
            const u32 stamp = P.r_u32();
            if (CCar* car = smart_cast<CCar*>(Objects.net_Find(id)))
            {
                xr_vector<ALife::_OBJECT_ID> seats;
                if (car->ReadSeats(P, seats) && P.r_eof())
                    car->ApplySeatSnapshot(seats, stamp);
            }
            break;
        }
        case M_SERVER_INFO_PORTIONS:
        {
            if (!OnClient() || !ai().get_alife() || P.r_eof())
                break;

            const u8 mode = P.r_u8();
            if (mode > 2)
                break;
            KNOWN_INFO_CONTAINER incoming;
            bool valid = true;
            while (!P.r_eof())
            {
                if (P.r_elapsed() < sizeof(u64) + 2)
                {
                    valid = false;
                    break;
                }

                const char* text = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
                const char* end = static_cast<const char*>(memchr(text, 0, P.r_elapsed() - sizeof(u64)));
                if (!end || end == text)
                {
                    valid = false;
                    break;
                }

                shared_str id;
                P.r_stringZ(id);
                const u64 time = P.r_u64();
                if (!CInventoryOwner::IsLocalInfo(id))
                    incoming.AddInfo(id, time);
            }
            if (!valid)
                break;

            CInfoPortionWrapper registry;
            registry.registry().init(0);
            auto& known = registry.registry().objects();
            if (mode == 1)
                std::erase_if(known.Data, [](const INFO_DATA& entry) { return !CInventoryOwner::IsLocalInfo(entry.info_id); });
            for (const INFO_DATA& entry : incoming.Data)
            {
                if (mode == 2)
                    known.RemoveInfo(entry.info_id);
                else
                    known.AddInfo(entry.info_id, entry.receive_time);
            }
            break;
        }
        case M_CL_UPDATE_1OBJECT:
        {
            if (OnClient() || P.r_elapsed() <= sizeof(ALife::_OBJECT_ID))
                break;

            const ALife::_OBJECT_ID id = P.r_object_id();
            CGameObject* O = smart_cast<CGameObject*>(Objects.net_Find(id));
            if (!O || O->getDestroy())
                break;

            if (CCar* car = O->cast_car())
            {
                // The seat may have changed while the packet was queued.
                if (P.r_elapsed() <= sizeof(ALife::_OBJECT_ID) || P.r_object_id() != car->GetDriverID())
                    break;
            }

            O->net_Import(P);
            if (!O->cast_actor() || !physics_world())
                break;

            const u32 numSteps = CalculateCrPrSteps(P.timeReceive);
            const u64 currentStep = physics_world()->StepsNum();
            O->CrPr_SetActivated(false);
            O->CrPr_SetActivationStep(u32(currentStep >= numSteps ? currentStep - numSteps : 0));
            SetNumCrSteps(numSteps);
            AddActor_To_Actors4CrPr(O);
            break;
        }
        case M_SV_CONFIG_NEW_CLIENT:
            InitializeClientGame(P);
            break;
        case M_SV_CONFIG_GAME:
            game->net_import_state(P);
            if (IsDemoPlay())
                SetClientID(game->local_svdpnid);
            break;
        case M_SV_CONFIG_FINISHED:
            {
                if (!game_configured)
                    Msg("* [connect] Client [%u] received M_SV_CONFIG_FINISHED", GetClientID().value());
                game_configured = true;
            }break;
        case M_GAME_EVENT:
            {
                if (!game) break;
                game_events->insert(P);
                if (DebugEvents) ProcessGameEvents();
            }break;
        case M_RELOAD_GAME:
        case M_LOAD_GAME:
        case M_CHANGE_LEVEL:
        case M_CHANGE_LEVEL_GAME:
            ProcessGameEvents(false);
            if (IsDemoPlay())
            {
                StopPlayDemo();
                StartProcessQueue();
                while (net_msg_Retreive())
                    net_msg_Release();
                EndProcessQueue();
            }
            else
                MakeReconnect();
            return;
        case M_SAVE_GAME:
        {
            if (OnServer() || P.r_elapsed() < 2 || P.r_elapsed() > sizeof(string_path))
                break;
            const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
            if (memchr(name, 0, P.r_elapsed()) != name + P.r_elapsed() - 1 || !valid_saved_game_name(name))
                break;
            shared_str game_name;
            P.r_stringZ(game_name);
            Msg("* Game saved by host: %s", game_name.c_str());
            if (CurrentGameUI() && EngineExternal()[EEngineExternalUI::UseSavedGameStatic])
                CurrentGameUI()->AddHudMessage("st_game_saved", game_name.c_str(), "game_saved");
            break;
        }
        case M_ADD_RESTRICTION:
        case M_REMOVE_RESTRICTION:
        case M_REMOVE_ALL_RESTRICTIONS:
            game_events->insert(P);
            break;
        case M_SAVE_PACKET_OBJECTS:
            if (HasPendingGameEvents())
                game_events->insert(P);
            else
                Objects_net_Load(P);
            break;
        case M_CLIENT_CONNECT_RESULT:
            {
                OnConnectResult(P);
            }break;
        case M_CHAT_MESSAGE:
            {
                if (!game) break;
                Game().OnChatMessage(&P);
            }break;
        case M_VOICE_MESSAGE:
        {
            if (!game) break;
            Game().OnVoiceMessage(&P);
        }break;

        case M_REMOTE_CONTROL_AUTH:
        case M_REMOTE_CONTROL_CMD:
            {
                Game().OnRadminMessage(m_type, &P);
            }break;
        case M_BULLET_CHECK_RESPOND:
            {
                if (!game) break;
                if (!IsGameTypeSingle())
                    Game().m_WeaponUsageStatistic->On_Check_Respond(&P);
            }break;
        case M_STATISTIC_UPDATE:
            {
                Msg("--- CL: On Update Request");
                    if (!game) break;
                game_events->insert(P);
                if (DebugEvents) ProcessGameEvents();
            }break;
        case M_FILE_TRANSFER:
            {
                game_events->insert(P);
                if (DebugEvents) ProcessGameEvents();
            }break;
        case M_RPC:
        {
            if (!game_configured || P.r_elapsed() < sizeof(ALife::_OBJECT_ID) + 2 * sizeof(u16))
                break;

            const ALife::_OBJECT_ID sender = P.r_object_id();
            const u16 name_size = P.r_u16();
            const u16 data_size = P.r_u16();
            if (!name_size || name_size > 128 || data_size > 32768 ||
                P.r_elapsed() != u32(name_size) + data_size)
                break;

            lua_State* L = ai().script_engine().lua();
            if (!L)
                break;
            const int top = lua_gettop(L);
            lua_getglobal(L, "OnRPC");
            if (lua_isfunction(L, -1))
            {
                const char* data = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
                lua_pushnumber(L, sender);
                lua_pushlstring(L, data, name_size);
                lua_pushlstring(L, data + name_size, data_size);
                if (lua_pcall(L, 3, 0, 0) != 0)
                {
                    const char* error = lua_tostring(L, -1);
                    Msg("! RPC: %s", error ? error : "Lua callback failed");
                }
            }
            lua_settop(L, top);
            break;
        }
        case M_SCRIPT_EVENT:
        {
            if (OnClient())
            {
                auto& NewPacket = script_client_events.emplace_back();
                NewPacket.B.data.resize(P.B.data.size());
                CopyMemory(NewPacket.B.data.data(), P.B.data.data(), P.B.data.size());
            }
        }break;
        }
    }

    if (DebugEvents) ProcessGameSpawns();
}

void CLevel::OnMessage(void* data, u32 size)
{
    if (IsParallel() && g_pGameLevel != this)
    {
        struct SMessageCall
        {
            CLevel* Level;
            void* Data;
            u32 Size;
            void Invoke() { Level->OnMessage(Data, Size); }
        } call{ this, data, size };
        RunInContext(xr_make_delegate(&call, &SMessageCall::Invoke));
        return;
    }
    IPureClient::OnMessage(data, size);
}


NET_Packet* CLevel::GetLastClientScriptEvent()
{
    R_ASSERT2(script_client_events.size() > 0, "empty script client events");
    return &(script_client_events.back());
}

void CLevel::PopLastClientScriptEvent()
{
    script_client_events.pop_back();
}

u32 CLevel::GetSizeClientScriptEvent()
{
    return script_client_events.size();
}
