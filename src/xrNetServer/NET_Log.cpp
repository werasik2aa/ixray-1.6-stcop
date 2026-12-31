#include "stdafx.h"
#include "NET_Log.h"
//---------------------------------------------------------
string64 PacketName[] = {
    "M_UPDATE",
    "M_SPAWN",
    "M_SV_SPAWNS",
    "M_SV_CONFIG_NEW_CLIENT",
    "M_SV_CONFIG_GAME",
    "M_SV_CONFIG_FINISHED",
    "M_EVENT",
    "RESERVED",
    "M_CL_UPDATE_1OBJECT",
    "M_CL_UPDATE_OBJECTS",
    "M_SV_UPDATE_OBJECTS",
    "M_CLIENTREADY",
    "M_CREATE_PLAYER_STATE",
    "M_CHANGE_LEVEL",
    "M_LOAD_GAME",
    "M_RELOAD_GAME",
    "M_SAVE_GAME",
    "M_SAVE_PACKET_OBJECTS",
    "RESERVED",
    "M_GAME_EVENT",
    "M_EVENT_PACK",
    "M_CLIENT_CONNECT_RESULT",
    "M_CHAT_MESSAGE",
    "M_CHANGE_LEVEL_GAME",
    "M_BULLET_CHECK_RESPOND",
    "M_STATISTIC_UPDATE",
    "M_STATISTIC_UPDATE_RESPOND",
    "M_PLAYER_FIRE",
    "RESERVED",
    "M_RESERVED_MOVE_ARTEFACTS",
    "RESERVED",
    "M_REMOTE_CONTROL_AUTH",
    "M_REMOTE_CONTROL_CMD",
    "M_FILE_TRANSFER",
    "M_VOICE_MESSAGE",
    "M_SCRIPT_EVENT",
    "M_COMPRESSED_PACKET",
    "M_GTIME_UPDATE",
    "M_SERVER_INFO_PORTIONS",
    "M_SV_STORY_IDS",
    "M_SV_MAP_LOCATIONS",
    "M_SV_GAME_TASKS",
    "M_SV_CAR_SEAT_RESULT",
    "RESERVED",
    "RESERVED",
    "RESERVED",
    "RESERVED",
    "RESERVED",
    "M_COOP_DIALOG",
    "M_GAME_MESSAGE",
    "M_RPC",
    "M_ADD_RESTRICTION",
    "M_REMOVE_RESTRICTION",
    "M_REMOVE_ALL_RESTRICTIONS",
    "M_SV_GAME_NEWS",
    "M_SV_RELATION_UPDATE",
};
//---------------------------------------------------------
INetLog::INetLog(const char* sFileName, u32 dwStartTime)
{
    xr_strcpy(m_cFileName, sFileName);

    m_pLogFile = nullptr;
    m_pLogFile = fopen(sFileName, "wb");
    m_dwStartTime = 0;//dwStartTime;

}

INetLog::~INetLog()
{
    FlushLog();
    if (m_pLogFile) fclose(m_pLogFile);
    m_pLogFile = nullptr;
}

void INetLog::FlushLog()
{
    if (m_pLogFile)
    {
        for (xr_vector<SLogPacket>::iterator it = m_aLogPackets.begin(); it != m_aLogPackets.end(); it++)
        {
            SLogPacket* pLPacket = &(*it);
            if (pLPacket->m_u16Type >= sizeof(PacketName)/sizeof(PacketName[0]))
                fprintf(m_pLogFile, "%s %10d %10d %10d\n", pLPacket->m_bIsIn ? "In:" : "Out:", pLPacket->m_u32Time, pLPacket->m_u16Type, pLPacket->m_u32Size);
            else
                fprintf(m_pLogFile, "%s %10d %10s %10d\n", pLPacket->m_bIsIn ? "In:" : "Out:", pLPacket->m_u32Time, PacketName[pLPacket->m_u16Type], pLPacket->m_u32Size);
        };
    }

    m_aLogPackets.clear();
}

void INetLog::LogPacket(u32 Time, NET_Packet* pPacket, bool IsIn)
{
    if (!pPacket) return;

    m_cs.Enter();

    SLogPacket NewPacket;

    NewPacket.m_u16Type = *((u16*)pPacket->B.data.data());
    NewPacket.m_u32Size = pPacket->B.data.size();
    NewPacket.m_u32Time = Time - m_dwStartTime;
    NewPacket.m_bIsIn = IsIn;

    m_aLogPackets.push_back(NewPacket);
    if (m_aLogPackets.size() > 100) FlushLog();

    m_cs.Leave();
}

void INetLog::LogData(u32 Time, void* data, u32 size, bool IsIn)
{
    if (!data) return;

    m_cs.Enter();

    SLogPacket NewPacket;

    NewPacket.m_u16Type = *((u16*)data);
    NewPacket.m_u32Size = size;
    NewPacket.m_u32Time = Time - m_dwStartTime;
    NewPacket.m_bIsIn = IsIn;

    m_aLogPackets.push_back(NewPacket);
    if (m_aLogPackets.size() > 100) FlushLog();

    m_cs.Leave();
}