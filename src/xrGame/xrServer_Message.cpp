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
        case M_CLIENT_REQUEST_CONNECTION_DATA:
        {
            IClient* TempClient = net_players.GetFoundClient(
                ClientIdSearchPredicate(sender)
            );
            VERIFY(TempClient);
            OnCL_Connected(TempClient);
        }
        break;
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

u32 xrServer::OnMessageSync(NET_Packet& P, ClientID sender)
{
    csMessage.Enter();
    u32 ret = OnMessage(P, sender);
    csMessage.Leave();
    return ret;
}

namespace
{
    bool MessageNeedsClient(u16 type)
    {
        switch (type)
        {
            case M_CHAT_MESSAGE:
            case M_SV_MAP_NAME:
            case M_SV_DIGEST:
            case M_REMOTE_CONTROL_AUTH:
            case M_REMOTE_CONTROL_CMD:
            case M_CLIENT_REQUEST_CONNECTION_DATA:
            case M_SECURE_KEY_SYNC:
            case M_SECURE_MESSAGE:
                return true;
            default:
                return false;
        }
    }
}

extern float g_fCatchObjectTime;
u32 xrServer::OnMessage(NET_Packet& P, ClientID sender) // Non-Zero means broadcasting with "flags" as returned
{
    if (OwnerLevel != nullptr && g_pGameLevel != OwnerLevel)
    {
        struct SMessageCall
        {
            xrServer* Server;
            NET_Packet* Packet;
            ClientID Sender;
            u32 Result;
            void Invoke() { Result = Server->OnMessage(*Packet, Sender); }
        } call{ this, &P, sender, 0 };
        OwnerLevel->RunInContext(xr_make_delegate(&call, &SMessageCall::Invoke));
        return call.Result;
    }

    u16 type;
    P.r_begin(type);
#ifdef DEBUG
#	ifdef SLOW_VERIFY_ENTITIES
    VERIFY(verify_entities());
#	endif
#endif
    xrClientData* CL = ID_to_client(sender);

    // The sender may be gone by the time its queued messages are processed.
    if (CL == nullptr && MessageNeedsClient(type))
    {
        return 0;
    }

    switch (type)
    {
        case M_UPDATE:
            {
                Process_update(P,sender); // No broadcast
            }break;
        case M_SPAWN:
        case M_SPAWN_LOCAL:
        {
            if (CL && (CL->flags.bLocal || LocalClients.contains(sender.value())))
            {
                Process_spawn(P, sender);
            }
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
            };
        }
        break;
        case M_CL_UPDATE:
        {
            xrClientData* CL_ = ID_to_client(sender);
            if (!CL_)
            {
                break;
            }
            CL_->net_Ready = true;

            if (!CL_->net_PassUpdates)
            {
                break;
            }
            //-------------------------------------------------------------------
            u32 ClientPing = CL_->stats.getPing();
            P.w_seek(P.r_tell() + 2, &ClientPing, 4);
            //-------------------------------------------------------------------
            if (SV_Client)
            {
                SendTo(SV_Client->ID, P, net_flags(true, true));
            }
        }
        break;
        case M_MOVE_PLAYERS_RESPOND:
        {
            xrClientData* CL_ = ID_to_client(sender);
            if (!CL_)
            {
                break;
            }
            CL_->net_Ready = true;
            CL_->net_PassUpdates = true;
        }
        break;
        //-------------------------------------------------------------------
        case M_CL_INPUT:
        {
            xrClientData* CL_ = ID_to_client(sender);
            if (CL_)
            {
                CL_->net_Ready = true;
            }
            if (SV_Client)
            {
                SendTo(SV_Client->ID, P, net_flags(true, true));
            }
        }
        break;
        case M_GAMEMESSAGE:
        {
            SendBroadcast(BroadcastCID, P, net_flags(true, true));
        }
        break;
        case M_CLIENTREADY:
        {
            game->OnPlayerConnectFinished(sender);
        }
        break;
        case M_SWITCH_DISTANCE:
        {
            game->switch_distance(P, sender);
        }
        break;
        case M_CHANGE_LEVEL:
        {
            if (game->change_level(P, sender))
            {
                SendBroadcast(BroadcastCID, P, net_flags(true, true));
            }
        }
        break;
        case M_SAVE_GAME:
        {
            game->save_game(P, sender);
        }
        break;
        case M_LOAD_GAME:
        {
            game->load_game(P, sender);
            SendBroadcast(BroadcastCID, P, net_flags(true, true));
        }
        break;
        case M_RELOAD_GAME:
        {
            SendBroadcast(BroadcastCID, P, net_flags(true, true));
        }
        break;
        case M_SAVE_PACKET:
        {
            Process_save(P, sender);
        }
        break;
        case M_CLIENT_REQUEST_CONNECTION_DATA:
        {
            AddDelayedPacket(P, sender);
        }
        break;
        case M_CHAT_MESSAGE:
        {
            xrClientData* l_pC = ID_to_client(sender);
            OnChatMessage(&P, l_pC);
        }
        break;
        case M_VOICE_MESSAGE:
        {
            OnVoiceMessage(P, sender);
        }
        break;
        case M_SV_MAP_NAME:
        {
            xrClientData* l_pC = ID_to_client(sender);
            OnProcessClientMapData(P, l_pC->ID);
        }
        break;
        case M_SV_DIGEST:
        {
            R_ASSERT(CL);
            ProcessClientDigest(CL, &P);
        }
        break;
        case M_CHANGE_LEVEL_GAME:
        {
            ClientID CID;
            CID.set(0xffffffff);
            SendBroadcast(CID, P, net_flags(true, true));
        }
        break;
        case M_CL_AUTH:
        {
            game->AddDelayedEvent(P, GAME_EVENT_PLAYER_AUTH, 0, sender);
        }
        break;
        case M_CREATE_PLAYER_STATE:
        {
            game->AddDelayedEvent(P, GAME_EVENT_CREATE_PLAYER_STATE, 0, sender);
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
                        game_PlayerState* tmp_ps = CL->ps;
                        u32 tmp_pid = tmp_ps != nullptr ? tmp_ps->m_account.profile_id() : 0;
                        Game().m_WeaponUsageStatistic->OnUpdateRespond(&P, CL->m_cdkey_digest, tmp_pid);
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
            if (game)
            {
                game->OnPlayerFire(sender, P);
            }
        }
        break;
        case M_REMOTE_CONTROL_AUTH:
        {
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
            AddDelayedPacket(P, sender);
        }
        break;
        case M_BATTLEYE:
        {
        }
        break;
        case M_FILE_TRANSFER:
        {
            AddDelayedPacket(P, sender);
        }
        break;
        case M_SECURE_KEY_SYNC:
        {
            PerformSecretKeysSyncAck(CL, P);
        }
        break;
        case M_SECURE_MESSAGE:
        {
            OnSecureMessage(P, CL);
        }
        break;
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

bool xrServer::ReceiveLocalPacket(ClientID sender, const void* data, u32 size)
{
    if (!LocalClients.contains(sender.value()))
        return false;
    RecievePacket(data, size, sender.value());
    return true;
}

void xrServer::_SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    const auto it = LocalClients.find(ID.value());
    if (it != LocalClients.end())
    {
        it->second->ReceiveLocalPacket(data, size);
        return;
    }

    // Linked viewer sessions have no network peers: a packet for a detached client is dropped.
    if (OwnerLevel != nullptr && (OwnerLevel->GetLevelDesc().RemoteTransport || OwnerLevel->UseDirectConnection()))
    {
        return;
    }
    IPureServer::_SendTo_LL(ID, data, size, dwFlags, dwTimeout);
}

void xrServer::SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
    const auto local = LocalClients.find(ID.value());
    if (local != LocalClients.end())
    {
        local->second->ReceiveLocalPacket(data, size);
        return;
    }
    if (OwnerLevel != nullptr && ((SV_Client != nullptr && SV_Client->ID == ID) || OwnerLevel->UseDirectConnection()))
    {
        OwnerLevel->OnMessage(data, size);
        return;
    }

    IClient* client = ID_to_client(ID);
    if (client == nullptr || !client->flags.bConnected)
    {
        Msg("! xrServer::SendTo_LL: client %u is not connected", ID.value());
        return;
    }
    IPureServer::SendTo_Buf(ID, data, size, dwFlags, dwTimeout);
}
void xrServer::SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags)
{
    struct ClientExcluderPredicate
    {
        ClientID id_to_exclude;
        ClientExcluderPredicate(ClientID exclude)
            : id_to_exclude(exclude)
        {
        }
        bool operator()(IClient* client)
        {
            xrClientData* TempClient = static_cast<xrClientData*>(client);
            if (client->ID == id_to_exclude)
            {
                return false;
            }
            if (!client->flags.bConnected)
            {
                return false;
            }
            if (!TempClient->net_Accepted)
            {
                return false;
            }
            return true;
        }
    };
    struct ClientSenderFunctor
    {
        xrServer* m_owner;
        void* m_data;
        u32 m_size;
        u32 m_dwFlags;
        ClientSenderFunctor(xrServer* owner, void* data, u32 size, u32 dwFlags)
            : m_owner(owner), m_data(data), m_size(size), m_dwFlags(dwFlags)
        {
        }
        void operator()(IClient* client)
        {
            m_owner->SendTo_LL(client->ID, m_data, m_size, m_dwFlags);
        }
    };
    ClientSenderFunctor temp_functor(this, P.B.data.data(), P.B.data.size(), dwFlags);
    net_players.ForFoundClientsDo(ClientExcluderPredicate(exclude), temp_functor);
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
    DelayedPackestCS.Enter();
    while (!m_aDelayedPackets.empty())
    {
        DelayedPacket& DPacket = *m_aDelayedPackets.begin();
        OnDelayedMessage(DPacket.Packet, DPacket.SenderID);
        m_aDelayedPackets.pop_front();
    }
    DelayedPackestCS.Leave();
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
