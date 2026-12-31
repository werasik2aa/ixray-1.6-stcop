#include "StdAfx.h"
#include "pch_script.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "Level.h"
#include "Actor.h"
#include "eatable_item.h"
#include "Torch.h"
#include "nvg.h"
#include "TacticalFlashLaser.h"
#include "ai/monsters/poltergeist/poltergeist.h"
#include "ai/monsters/burer/burer.h"
#include "game_cl_base.h"
#include "game_sv_mp.h"
#include "game_cl_base_weapon_usage_statistic.h"
#include "ai_space.h"
#include "object_broker.h"
#include "file_transfer.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "game_sv_single.h"
#include "saved_game_wrapper.h"
#include "alife_storage_manager.h"

#include "ui/UIInventoryUtilities.h"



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


xr_vector<shared_str> _tmp_log;
void console_log_cb(const char* text)
{
    _tmp_log.push_back(text);
}

u32 xrServer::OnDelayedMessage(NET_Packet& P, ClientID sender) // Non-Zero means broadcasting with "flags" as returned
{
    u16 type;
    P.r_begin(type);

#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif
    xrClientData* CL = ID_to_client(sender);

    // The client may have disconnected while its packet was delayed.
    if (CL == nullptr && type != M_FILE_TRANSFER)
    {
        return 0;
    }

    switch (type)
    {
        case M_REMOTE_CONTROL_CMD:
        {
#ifdef DEBUG
            bool bCan = true;
#else
            bool bCan = CL->m_admin_rights.m_has_admin_rights;
#endif
            if (bCan)
            {
                string1024 buff;
                P.r_stringZ(buff);
                Msg("* Radmin [%s] is running command: %s", CL->ps->getName(), buff);
                xrLogger::AddLogCallback(console_log_cb);
                _tmp_log.clear();
                string512 result_command;
                string64 tmp_number_str;
                xr_sprintf(tmp_number_str, " raid:%u", CL->ID.value());
                xr_strconcat(result_command, buff, tmp_number_str);
                Console->Execute(result_command);
                xrLogger::RemoveLogCallback(console_log_cb);

                NET_Packet P_answ;
                for (u32 i = 0; i < _tmp_log.size(); ++i)
                {
                    P_answ.w_begin(M_REMOTE_CONTROL_CMD);
                    P_answ.w_stringZ(_tmp_log[i]);
                    SendTo(sender, P_answ, net_flags(true, true));
                }
            }
            else
            {
                NET_Packet P_answ;
                P_answ.w_begin(M_REMOTE_CONTROL_CMD);
                P_answ.w_stringZ("you dont have admin rights");
                SendTo(sender, P_answ, net_flags(true, true));
            }
        }
        break;
        case M_FILE_TRANSFER:
        {
            if (CL && m_file_transfers)
                m_file_transfers->on_message(&P, sender);
        }
        break;
    }
#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif

    return 0;
}

extern float g_fCatchObjectTime;
u32 xrServer::OnMessage(NET_Packet& P, ClientID sender) // Non-Zero means broadcasting with "flags" as returned
{
    xrCriticalSectionGuard guard(csMessage);
    u16 type;
    P.r_begin(type);
#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif
    xrClientData* CL = ID_to_client(sender);

    switch (type)
    {
		case M_UPDATE:
		{
			Process_update(P, sender); // No broadcast
		}
		break;
        case M_SPAWN:
        {
            if (CL && CL->flags.bLocal)
                Process_spawn(P, sender);
        }
        break;
        case M_EVENT:
        {
            Process_event(P, sender);
        }
        break;
        case M_EVENT_PACK:
        {
            NET_Packet tmpP;
            while (!P.r_eof())
            {
                const u32 packet_size = P.r_u8();
                if (packet_size < sizeof(u16) || packet_size > P.r_elapsed())
                {
                    Msg("! Malformed event pack from client 0x%08x is dropped", sender.value());
                    break;
                }
                tmpP.B.data.resize(packet_size);
                P.r(tmpP.B.data.data(), packet_size);

                OnMessage(tmpP, sender);
            }
        }
        break;
        case M_CL_UPDATE_1OBJECT:
        {
            if (!CL || !CL->net_Ready || !CL->net_Accepted || !CL->flags.bConnected ||
                !g_pGameLevel || Level().Server != this || P.r_elapsed() <= sizeof(ALife::_OBJECT_ID))
                break;

            const ALife::_OBJECT_ID id = P.r_object_id();
            CSE_Abstract* entity = ID_to_entity(id);
            if (!entity)
                break;

            if (CSE_ALifeCar* car = smart_cast<CSE_ALifeCar*>(entity))
            {
                if (!CL->owner || car->DriverID != CL->owner->ID ||
                    P.r_elapsed() <= sizeof(ALife::_OBJECT_ID) || P.r_object_id() != car->DriverID)
                    break;
            }
            else if (entity->owner != CL)
                break;

            Level().OnMessage(P.B.data.data(), P.B.data.size());
        }
        break;
        case M_GAME_EVENT:
        {
            SendBroadcast(BroadcastCID, P, net_flags(true, true));
        }
        break;
        case M_CLIENTREADY:
        {
            if (!CL || !CL->net_Accepted || CL->net_Ready)
                break;

            Msg("* [connect] Server received M_CLIENTREADY from [%u]", sender.value());
            game->OnPlayerConnectFinished(sender);
            CL->net_Ready = true;

            if (CL != SV_Client)
            {
                for (u32 i = 0; i < Level().Objects.o_count(); ++i)
                {
                    CObject* object = Level().Objects.o_get_by_iterator(i);
                    if (!object || !object->getReady() || object->getDestroy())
                        continue;

                    if (CInventoryItem* item = object->cast_inventory_item())
                    {
                        if (CEatableItem* eatable = item->cast_eatable_item())
                        {
                            NET_Packet state;
                            CGameObject::u_EventGen(state, GE_ITEM_UPDATE_CONDITION, object->ID());
                            state.w_float(item->GetCondition());
                            state.w_u8(eatable->GetRemainingUses());
                            SendTo(sender, state, net_flags(true, true));
                        }
                    }

                    CTorch* torch = object->cast_torch();
                    CNVG* nvg = smart_cast<CNVG*>(object);
                    CTacticalFlashLaser* tactical = smart_cast<CTacticalFlashLaser*>(object);
                    if (torch || nvg || tactical)
                    {
                        NET_Packet state;
                        CGameObject::u_EventGen(state, GE_DEVICE_SWITCH, object->ID());
                        state.w_u8(tactical ? tactical->LightFlags() : torch ? torch->IsSwitched() : nvg->IsNvgEnabled());
                        SendTo(sender, state, net_flags(true, true));
                    }

                    CTelekinesis* telekinesis = nullptr;
                    if (CPoltergeist* poltergeist = smart_cast<CPoltergeist*>(object))
                    {
                        poltergeist->ability()->SyncEffects(sender);
                        telekinesis = poltergeist;
                    }
                    else if (CBurer* burer = smart_cast<CBurer*>(object))
                    {
                        burer->SyncEffects(sender);
                        telekinesis = burer;
                    }

                    if (telekinesis)
                        for (STelekineticObject* tele : telekinesis->get_tele_objects())
                            if (tele->HasStartedParticles)
                                tele->SyncParticles(sender, true);
                }
            }
        }
        break;
        case M_CHANGE_LEVEL:
        {
            if (!g_pGameLevel || !game || !SV_Client || !IsGameTypeSingle() || !ai().get_alife())
                break;

            if (sender != SV_Client->ID)
            {
                if (!CL || !CL->flags.bConnected || !CL->net_Ready || !CL->net_Accepted)
                    break;

                CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(CL->owner);
                if (!actor || !actor->g_Alive() || actor->owner != CL)
                    break;
            }

            if (!game->change_level(P, sender))
                break;

            SV_Client->net_Ready = false;
            SendBroadcast(SV_Client->ID, P, net_flags(true, true));
            Flush_Clients_Buffers();
            Level().MakeReconnect();
            break;
        }
        case M_SAVE_GAME:
        {
            if (!SV_Client || !g_pGameLevel || !IsGameTypeSingle())
                break;
            if (sender != SV_Client->ID)
            {
                if (!CL || !CL->flags.bConnected || !CL->net_Ready || !CL->net_Accepted ||
                    !CL->owner || !smart_cast<CSE_ALifeCreatureActor*>(CL->owner))
                    break;
                CObject* object = Level().Objects.net_Find(CL->owner->ID);
                CActor* actor = object ? object->cast_actor() : nullptr;
                if (!actor || actor->getDestroy() || !actor->g_Alive() || actor->GetNetID() != sender.value())
                    break;
            }
            game->save_game(P, sender);
        }
        break;
        case M_LOAD_GAME:
        {
            if (!g_pGameLevel || !game || !SV_Client || sender != SV_Client->ID || !ai().get_alife())
                break;

            if (P.r_elapsed() < 2 || P.r_elapsed() > sizeof(string_path))
                break;
            const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
            if (memchr(name, 0, P.r_elapsed()) != name + P.r_elapsed() - 1 || !valid_saved_game_name(name))
                break;

            const u32 position = P.r_tell();
            shared_str save_name;
            P.r_stringZ(save_name);
            if (!save_name.size() || !P.r_eof() || !CSavedGameWrapper::valid_saved_game(*save_name))
                break;

            P.r_seek(position);
            if (!game->load_game(P, sender))
                break;

            // The host can quick-load on its own. With guests, restart the whole
            // world so every client joins the same authoritative ALife.
            const CSavedGameWrapper saved(*save_name);
            if (GetClientsCount() == 1 && saved.level_id() == ai().level_graph().level_id())
            {
                g_pEventManager->Event.Defer("Game:QuickLoad", size_t(xr_strdup(*save_name)), 0);
                break;
            }

            SV_Client->net_Ready = false;
            SendBroadcast(SV_Client->ID, P, net_flags(true, true));
            Flush_Clients_Buffers();
            Level().MakeReconnect();
            break;
        }
        case M_RELOAD_GAME:
        {
            if (!g_pGameLevel || !SV_Client || sender != SV_Client->ID)
                break;

            SV_Client->net_Ready = false;
            SendBroadcast(SV_Client->ID, P, net_flags(true, true));
            Flush_Clients_Buffers();
            Level().MakeReconnect();
            break;
        }
        case M_CHAT_MESSAGE:
        {
            if (CL)
                OnChatMessage(&P, CL);
        }
        break;
        case M_VOICE_MESSAGE:
        {
            OnVoiceMessage(P, sender);
        }
        break;
        case M_CREATE_PLAYER_STATE:
        {
            if (!CL || !CL->ps || !CL->flags.bConnected || !CL->flags.bVerified || CL->net_Accepted)
                break;

            Msg("* [connect] Server received M_CREATE_PLAYER_STATE from [%u] (%u bytes)", sender.value(), P.r_elapsed() + sizeof(u16));
            game->OnEvent(P, GAME_EVENT_CREATE_PLAYER_STATE, 0, sender);
            OnCL_Connected(CL);
        }
        break;
        case M_STATISTIC_UPDATE:
        {
            SendBroadcast(BroadcastCID, P, net_flags(true, true));
        }
        break;
        case M_STATISTIC_UPDATE_RESPOND:
        {
            // client method for collecting statistics are called from two places : 1 - this, 2 - game_sv_mp::WritePlayerStats
            if (!IsGameTypeSingle())
            {
                game_sv_mp* my_game = static_cast<game_sv_mp*>(game);
                if (CL)
                {
                    my_game->m_async_stats.set_responded(CL->ID);
                    if (static_cast<IClient*>(CL) != GetServerClient())
                    {
                        Game().m_WeaponUsageStatistic->OnUpdateRespond(&P, CL->m_cdkey_digest, 0);
                    }
                }
                else
                {
                    Msg("! ERROR: SV: update respond received from unknown sender");
                }
            }
        }
        break;
        case M_PLAYER_FIRE:
        {
            if (!game || !CL || !CL->owner || P.r_elapsed() != sizeof(ALife::_OBJECT_ID))
                break;
            if (CL != SV_Client && (!CL->net_Ready || !CL->net_Accepted))
                break;

            const u32 position = P.r_tell();
            if (P.r_object_id() != CL->owner->ID)
                break;

            P.r_seek(position);
            game->OnPlayerFire(sender, P);
        }
        break;
        case M_REMOTE_CONTROL_AUTH:
        {
            if (!CL)
                break;

            string512 reason;
            shared_str user;
            shared_str pass;
            P.r_stringZ(user);
            if (0 == _stricmp(user.c_str(), "logoff"))
            {
                CL->m_admin_rights.m_has_admin_rights = false;
                if (CL->ps)
                {
                    CL->ps->resetFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS);
                }
                xr_strcpy(reason, "logged off");
                Msg("# Remote administrator logged off.");
            }
            else
            {
                P.r_stringZ(pass);
                bool res = CheckAdminRights(user, pass, reason);
                if (res)
                {
                    CL->m_admin_rights.m_has_admin_rights = true;
                    CL->m_admin_rights.m_dwLoginTime = Device.dwTimeGlobal;
                    if (CL->ps)
                    {
                        CL->ps->setFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS);
                    }
                    Msg("# User [%s] logged as remote administrator.", user.c_str());
                }
                else
                {
                    Msg("# User [%s] tried to login as remote administrator. Access denied.", user.c_str());
                }
            }
            NET_Packet P_answ;
            P_answ.w_begin(M_REMOTE_CONTROL_AUTH);
            P_answ.w_stringZ(reason);
            SendTo(CL->ID, P_answ, net_flags(true, true));
        }
        break;

        case M_REMOTE_CONTROL_CMD:
        {
            if (CL)
                AddDelayedPacket(P, sender);
        }
        break;
        case M_FILE_TRANSFER:
        {
            if (CL)
                AddDelayedPacket(P, sender);
        }
        break;
        case M_RPC:
        {
            if (!g_pGameLevel || !Level().game_configured || !SV_Client || !CL ||
                !CL->flags.bConnected || !CL->net_Accepted || !CL->net_Ready)
                break;

            if (P.r_elapsed() < sizeof(u32) + 2 * sizeof(u16))
                break;

            const u32 target = P.r_u32();
            const u32 start = P.r_tell();
            const u16 name_size = P.r_u16();
            const u16 data_size = P.r_u16();
            if (!name_size || name_size > 128 || data_size > 32768 ||
                P.r_elapsed() != u32(name_size) + data_size)
                break;

            // Only the host can target/broadcast to other clients. Guests request an action on the host.
            if (CL != SV_Client && (!CL->owner || target != u32(-1)))
                break;

            NET_Packet action;
            action.w_begin(M_RPC);
            action.w_object_id(CL->owner ? CL->owner->ID : ALife::INVALID_OBJECT_ID);
            action.w(P.B.data.data() + start, u32(P.B.data.size() - start));
            if (target == u32(-1))
                SendTo(SV_Client->ID, action, net_flags(true, true));
            else if (target)
            {
                xrClientData* recipient = ID_to_client(ClientID(target));
                if (recipient && recipient->flags.bConnected && recipient->net_Accepted && recipient->net_Ready)
                    SendTo(recipient->ID, action, net_flags(true, true));
            }
            else
            {
                auto send = [&](IClient* client)
                {
                    xrClientData* recipient = static_cast<xrClientData*>(client);
                    if (recipient != SV_Client && recipient->flags.bConnected && recipient->net_Accepted && recipient->net_Ready)
                        SendTo(recipient->ID, action, net_flags(true, true));
                };
                ForEachClientDo(send);
            }
            break;
        }
        case M_SCRIPT_EVENT:
        {
            OnScriptEvent(P, sender);
        }
        break;
    }
#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif
    return IPureServer::OnMessage(P, sender);
}

bool xrServer::CheckAdminRights(const shared_str& user, const shared_str& pass, string512& reason)
{
    bool res = false;
    string_path fn;
    FS.update_path(fn, "$app_data_root$", "radmins.ltx");
    if (FS.exist(fn))
    {
        CInifile ini(fn);
        if (ini.line_exist("radmins", user.c_str()))
        {
            if (ini.r_string("radmins", user.c_str()) == pass)
            {
                xr_strcpy(reason, sizeof(reason), "Access permitted.");
                res = true;
            }
            else
            {
                xr_strcpy(reason, sizeof(reason), "Access denied. Wrong password.");
            }
        }
        else
        {
            xr_strcpy(reason, sizeof(reason), "Access denied. No such user.");
        }
    }
    else
    {
        xr_strcpy(reason, sizeof(reason), "Access denied.");
    }

    return res;
}

void xrServer::SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
#ifdef XR_MP_BUILD
    if (size > k_cbMaxSteamNetworkingSocketsMessageSizeSend)
    {
        Msg("! Network packet exceeds transport limit: %u", size);
        return;
    }
#endif

    if (SV_Client && SV_Client->ID == ID && g_pGameLevel && Level().Server == this)
    {
        Level().OnMessage(data, size);
        return;
    }

    xrClientData* client = ID_to_client(ID);
    if (!client || !client->flags.bConnected)
        return;

    IPureServer::SendTo_Buf(ID, data, size, dwFlags, dwTimeout);
}

void xrServer::SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags)
{
    xrCriticalSectionGuard guard(csPlayers);
    for (IClient* client : net_players)
    {
        xrClientData* CL = static_cast<xrClientData*>(client);
        if (CL->ID != exclude && CL->flags.bConnected && CL->net_Accepted)
            SendTo(CL->ID, P, dwFlags);
    }
}

void xrServer::OnChatMessage(NET_Packet* P, xrClientData* CL)
{
    if (!CL->net_Ready)
    {
        return;
    }

    struct MessageSenderController
    {
        xrServer* m_owner;
        s16 m_team;
        game_PlayerState* m_sender_ps;
        NET_Packet* m_packet;
        MessageSenderController(xrServer* owner)
            : m_owner(owner)
        {
        }
        void operator()(IClient* client)
        {
            xrClientData* xr_client = static_cast<xrClientData*>(client);
            game_PlayerState* ps = xr_client->ps;
            if (!ps)
            {
                return;
            }
            if (!xr_client->net_Ready)
            {
                return;
            }
            if (m_team != -1 && ps->team != m_team)
            {
                return;
            }
            if (m_sender_ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD) &&
                !ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD))
            {
                return;
            }
            m_owner->SendTo(client->ID, *m_packet);
        }
    };
    MessageSenderController mesenger(this);
    mesenger.m_team = P->r_s16();
    mesenger.m_sender_ps = CL->ps;
    mesenger.m_packet = P;
    ForEachClientDoSender(mesenger);
}

void xrServer::OnVoiceMessage(NET_Packet& P, ClientID sender)
{
    xrClientData* pClient = (xrClientData*)ID_to_client(sender);

    if (!pClient || !pClient->net_Ready)
    {
        return;
    }
    game_PlayerState* ps = pClient->ps;
    if (!ps)
    {
        return;
    }
    if (!pClient->owner)
    {
        return;
    }

    struct send_voice_message
    {
        xrServer* m_server;
        NET_Packet* m_packet;
        xrClientData* m_from;
        float m_voiceDistanceSqr;

        void operator()(IClient* client)
        {
            if (client == m_server->GetServerClient())
            {
                return;
            }

            xrClientData* CL = static_cast<xrClientData*>(client);
            if (!CL || !CL->net_Ready || !CL->owner || !m_from->owner || !m_from->ps)
            {
                return;
            }

            if (CL->ID == m_from->ID)
            {
                return;
            }

            game_PlayerState* ps = CL->ps;
            if (!ps || ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD))
            {
                return;
            }

            float distanceSqr = CL->owner->Position().distance_to_sqr(m_from->owner->Position());

            if (distanceSqr <= m_voiceDistanceSqr)
            {
                m_server->SendTo(CL->ID, *m_packet, net_flags(false, true, true, true));
            }
        }
    };

    u8 distance = P.r_u8(); // distance byte
    float voiceDistanceSqr = (float)distance * (float)distance;

    send_voice_message tmp_functor;
    tmp_functor.m_server = this;
    tmp_functor.m_packet = &P;
    tmp_functor.m_from = pClient;
    tmp_functor.m_voiceDistanceSqr = voiceDistanceSqr;

    ForEachClientDo(tmp_functor);
}

void xrServer::ProceedDelayedPackets()
{
    xr_deque<DelayedPacket> packets;
    DelayedPackestCS.Enter();
    packets.swap(m_aDelayedPackets);
    DelayedPackestCS.Leave();

    for (DelayedPacket& packet : packets)
        OnDelayedMessage(packet.Packet, packet.SenderID);
}

void xrServer::AddDelayedPacket(NET_Packet& Packet, ClientID Sender)
{
    DelayedPackestCS.Enter();

    m_aDelayedPackets.push_back(DelayedPacket());
    DelayedPacket* NewPacket = &(m_aDelayedPackets.back());
    NewPacket->SenderID = Sender;
    NewPacket->Packet.B.data.resize(Packet.B.data.size());
    CopyMemory(NewPacket->Packet.B.data.data(), Packet.B.data.data(), Packet.B.data.size());
    NewPacket->Packet.inistream = Packet.inistream;
    NewPacket->Packet.r_pos = Packet.r_pos;
    NewPacket->Packet.w_allow = Packet.w_allow;
    NewPacket->Packet.timeReceive = Packet.timeReceive;

    DelayedPackestCS.Leave();
}

void xrServer::OnScriptEvent(NET_Packet& P, ClientID sender)
{
    script_server_events.push_back(ScriptEvent());
    ScriptEvent* pEvent = &(script_server_events.back());

    pEvent->SenderID = sender.value();
    pEvent->Packet.B.data.resize(P.B.data.size());
    CopyMemory(pEvent->Packet.B.data.data(), P.B.data.data(), P.B.data.size());
}

ScriptEvent* xrServer::GetFrontServerScriptEvent()
{
    R_ASSERT2(script_server_events.size() > 0, "empty script server events");
    return &(script_server_events.front());
}

void xrServer::PopFrontServerScriptEvent()
{
    script_server_events.pop_front();
}

ScriptEvent* xrServer::GetLastServerScriptEvent()
{
    R_ASSERT2(script_server_events.size() > 0, "empty script server events");
    return &(script_server_events.back());
}

void xrServer::PopLastServerScriptEvent()
{
    script_server_events.pop_back();
}

u32 xrServer::GetSizeServerScriptEvent()
{
    return script_server_events.size();
}
