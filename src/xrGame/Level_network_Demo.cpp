#include "StdAfx.h"
#include "Level.h"
#include "UIGameDM.h"
#include "xrServer_Objects.h"
#include "Spectator.h"
#include "Actor.h"
#include "game_cl_base.h"
#include "game_cl_mp.h"
#include "../xrCore/stream_reader.h"
#include "Message_Filter.h"
#include "DemoPlay_Control.h"
#include "DemoInfo.h"
#include "../xrEngine/CameraManager.h"

void CLevel::PrepareToSaveDemo()
{
    R_ASSERT(!m_DemoPlay);
    string_path demo_name = "";
    string_path demo_path;

    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto local = *std::localtime(&time);

    xr_sprintf
    (
        demo_name, "xray_%02d-%02d-%02d_%02d-%02d-%02d.demo",
        local.tm_mon + 1,
        local.tm_mday,
        local.tm_year + 1900,
        local.tm_hour,
        local.tm_min,
        local.tm_sec
    );

    Msg("Demo would be stored in - %s", demo_name);
    FS.update_path(demo_path, "$logs$", demo_name);
    m_writer = FS.w_open(demo_path);
    m_DemoSave = true;
}

bool CLevel::PrepareToPlayDemo(shared_str const & file_name)
{
    R_ASSERT(!m_DemoSave);
    m_reader = FS.rs_open("$logs$", file_name.c_str());
    if (!m_reader)
    {
        Msg("ERROR: failed to open file [%s] to play demo...", file_name.c_str());
        return false;
    }
    if (!LoadDemoHeader())
    {
        Msg("ERROR: bad demo file...");
        FS.r_close(m_reader);
        m_reader = nullptr;
        return false;
    }
    m_DemoPlay = true;
    return true;
}

void CLevel::StopSaveDemo()
{
    if (m_writer)
    {
        FS.w_close(m_writer);
    }
}


void CLevel::StartPlayDemo()
{
    R_ASSERT(IsDemoPlay() && !m_DemoPlayStarted);

    m_current_spectator = nullptr;
    m_DemoPlayStarted = true;
    m_DemoPlayStoped = false;
    m_StartGlobalTime = Device.dwTimeGlobal;
    net_TimeDelta = 0;
    net_TimeDelta_User = 0;
    net_TimeDelta = s32(m_demo_header.m_time_server - timeServer());
    SetDemoPlaySpeed(1.0f);
    Msg("! ------------- Demo Started ------------");

    //if using some filter ...
#ifdef MP_LOGGING
    message_filter* tmp_msg_filter = GetMessageFilter();
    if (tmp_msg_filter)
    {
        string_path demo_msg_path;
        FS.update_path(demo_msg_path, "$logs$", "dbg_msg.log");
        tmp_msg_filter->dbg_set_message_log_file(demo_msg_path);
    }
#endif //#ifdef MP_LOGGING
}

void CLevel::RestartPlayDemo()
{
    if (!IsDemoPlay() || !m_reader)
    {
        Msg("! ERROR: no demo play started");
        return;
    }

    SetControlEntity(nullptr);
    SetEntity(nullptr);
    if (m_current_spectator)
        m_current_spectator->setDestroy(true);
    m_current_spectator = nullptr;
    remove_objects();
    game_configured = false;
    m_bGameConfigStarted = false;
    StopPlayDemo();
    m_reader->seek(m_demo_data_pos);
    StartPlayDemo();
}

void CLevel::StopPlayDemo()
{
    if (IsDemoPlayStarted())
        SetDemoPlaySpeed(1.0f);
    m_DemoPlayStarted = false;
    m_DemoPlayStoped = true;
    Msg("! ------------- Demo Stoped ------------");
}

void CLevel::StartSaveDemo(shared_str const & server_options)
{
    R_ASSERT(IsDemoSave() && !m_DemoSaveStarted);

    SaveDemoHeader(server_options);
    m_DemoSaveStarted = true;
}

void CLevel::SaveDemoHeader(shared_str const & server_options)
{
    m_demo_header.m_time_global = Device.dwTimeGlobal;
    m_demo_header.m_time_server = timeServer();
    m_demo_header.m_time_delta = timeServer_Delta();
    m_demo_header.m_time_delta_user = net_TimeDelta_User;
    m_writer->w(&m_demo_header, sizeof(m_demo_header));
    m_writer->w_stringZ(server_options);
    m_demo_info_file_pos = m_writer->tell();
    m_writer->seek(m_demo_info_file_pos + demo_info::max_demo_info_size);
}

void CLevel::SaveDemoInfo()
{
    game_cl_mp* tmp_game = Game().cast_game_cl_mp();
    if (!tmp_game)
        return;

    R_ASSERT(m_writer);

    u32 old_pos = m_writer->tell();
    m_writer->seek(m_demo_info_file_pos);
    if (!m_demo_info)
    {
        m_demo_info = new demo_info();
    }
    m_demo_info->load_from_game();
    m_demo_info->write_to_file(m_writer);
    m_writer->seek(old_pos);
}

void CLevel::SavePacket(NET_Packet& packet)
{
    m_writer->w_u32(Device.dwTimeGlobal - m_demo_header.m_time_global);
    m_writer->w_u32(packet.timeReceive);
    auto& data = packet.B.data;
    m_writer->w_u32(data.size());
    m_writer->w(data.data(), data.size());
}

bool CLevel::LoadDemoHeader()
{
    R_ASSERT(m_reader);
    if (m_reader->elapsed() < sizeof(m_demo_header))
        return false;
    m_reader->r(&m_demo_header, sizeof(m_demo_header));
    m_reader->r_stringZ(m_demo_server_options);
    if (!m_demo_server_options.size() || m_reader->elapsed() < demo_info::max_demo_info_size)
        return false;
    u32 demo_info_start_pos = m_reader->tell();

    R_ASSERT(m_demo_info == nullptr);
    m_demo_info = new demo_info();
    m_demo_info->read_from_file(m_reader);

    m_reader->seek(demo_info_start_pos + demo_info::max_demo_info_size);
    m_demo_data_pos = m_reader->tell();
    return (m_reader->elapsed() >= sizeof(DemoPacket));
}

bool CLevel::LoadPacket(NET_Packet & dest_packet, u32 global_time_delta)
{
    if (!m_reader || m_reader->elapsed() < sizeof(DemoPacket))
        return false;

    const u32 packet_pos = m_reader->tell();
    DemoPacket tmp_hdr;
    m_reader->r(&tmp_hdr, sizeof(DemoPacket));

    if (tmp_hdr.m_time_global_delta <= global_time_delta)
    {
        if (tmp_hdr.m_packet_size < sizeof(u16) || tmp_hdr.m_packet_size > NET_PacketSizeLimit ||
            tmp_hdr.m_packet_size > m_reader->elapsed())
        {
            Msg("! Invalid demo packet size: %u", tmp_hdr.m_packet_size);
            StopPlayDemo();
            return false;
        }
        dest_packet.B.data.resize(tmp_hdr.m_packet_size);
        m_reader->r(dest_packet.B.data.data(), tmp_hdr.m_packet_size);
        dest_packet.timeReceive = tmp_hdr.m_timeReceive;
        dest_packet.r_pos = 0;
        return true;
    }
    m_reader->seek(packet_pos);
    return false;
}
void CLevel::ReadDemoPackets()
{
    u32 tdelta = Device.dwTimeGlobal - m_StartGlobalTime;
    NET_Packet tmp_packet;
    while (LoadPacket(tmp_packet, tdelta))
    {
        if (m_msg_filter)
            m_msg_filter->check_new_data(tmp_packet);
        net_Queue.Lock();
        *net_Queue.Create() = std::move(tmp_packet);
        net_Queue.Unlock();
    }
    if (IsDemoPlayStarted() && m_reader->elapsed() < sizeof(DemoPacket))
        StopPlayDemo();
}

void CLevel::SpawnDemoSpectator()
{
    CSE_Abstract* spectator = F_entity_Create("spectator");
    R_ASSERT(spectator);
    spectator->s_flags.assign(M_SPAWN_OBJECT_LOCAL | M_SPAWN_OBJECT_ASPLAYER | M_SPAWN_OBJECT_PHANTOM);
    spectator->set_name_replace("demo_spectator");
    ObjectSpace.GetBoundingVolume().getcenter(spectator->o_Position);

    for (u32 i = 0; i < Objects.o_count(); ++i)
    {
        CObject* object = Objects.o_get_by_iterator(i);
        if (object->cast_actor())
        {
            spectator->o_Position = object->Position();
            spectator->o_Position.y += 1.7f;
            break;
        }
    }

    clobject_Spawn(spectator);
    F_entity_Destroy(spectator);
}

void CLevel::SetDemoSpectator(CObject* spectator)
{
    R_ASSERT2(spectator->cast_spectator(), "tried to set not an spectator object to demo spectator");
    m_current_spectator = spectator;
}

float CLevel::GetDemoPlayPos() const
{
    //if (!m_reader)
    //	return 1.f;
    if (m_reader->eof())
        return 1.f;

    return (float(m_reader->tell()) / float(m_reader->length()));
}

message_filter* CLevel::GetMessageFilter()
{
    if (m_msg_filter)
        return m_msg_filter;
    m_msg_filter = new message_filter();
    return m_msg_filter;
}
demoplay_control* CLevel::GetDemoPlayControl()
{
    if (m_demoplay_control)
        return m_demoplay_control;
    m_demoplay_control = new demoplay_control();
    return m_demoplay_control;
}
/*
void CLevel::SetDemoPlayPos(float const pos)
{
    if (!IsDemoPlayStarted())
    {
        Msg("! ERROR: demo play not started");
        return;
    }
    if (pos > 1.f)
    {
        Msg("! ERROR: incorect demo play position");
        return;
    }
    float cur_pos = GetDemoPlayPos();
    if (cur_pos >= pos)
    {
        Msg("! demo play position must be greater than current position");
        return;
    }

    u32 old_file_pos = m_reader->tell();

    u32				file_pos = u32(float(m_reader->length()) * pos);
    if (file_pos <= old_file_pos)
    {
        Msg("! demo play position already at the current point");
        return;
    }

    DemoPacket		tmp_hdr;
    u32				time_shift = 0;

    while (m_reader->tell() < file_pos)
    {
        m_reader->r		(&tmp_hdr, sizeof(DemoPacket));
        m_reader->seek	(m_reader->tell() + tmp_hdr.m_packet_size);
        time_shift		+= tmp_hdr.m_time_global_delta;
    }
    m_StartGlobalTime	-= time_shift;
    m_rewind			= true;
    m_reader->seek		(old_file_pos);
}*/

float CLevel::GetDemoPlaySpeed() const
{
    return Device.time_factor();
}
#define MAX_PLAY_SPEED 8.f
void CLevel::SetDemoPlaySpeed(float const time_factor)
{
    if (!IsDemoPlayStarted())
    {
        Msg("! ERROR: demo play not started");
        return;
    }
    if (time_factor > MAX_PLAY_SPEED)
    {
        Msg("! Sorry, maximum play speed is: %1.1f", MAX_PLAY_SPEED);
        return;
    }
    Device.time_factor(time_factor);
}

CObject* CLevel::GetDemoSpectator()
{
    return m_current_spectator;
}
