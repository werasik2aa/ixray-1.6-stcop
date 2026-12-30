#pragma once
#ifdef XR_NETSERVER_EXPORTS
    #define XRNETSERVER_API __declspec(dllexport)
#else
    #define XRNETSERVER_API __declspec(dllimport)
#endif

#include "../xrCore/net_utils.h"
#include "NET_Messages.h"
#include "NET_Compressor.h"

// #define USE_DIRECT_PLAY

IC bool UseDirectPlay()
{
#ifdef USE_DIRECT_PLAY
    return true;
#else
    return false;
#endif // USE_DIRECT_PLAY
}

struct ConnectionOptions
{
    string256 server_name = "";
    string256 session_name = "";
    string64 server_pass = "";
    string64 user_name = "";
    string64 user_pass = "";
    int server_port = 0;
    u32 max_players = 0;
};

XRNETSERVER_API extern ClientID BroadcastCID;

XRNETSERVER_API extern Flags32 psNET_Flags;
XRNETSERVER_API extern int psNET_ClientUpdate;
XRNETSERVER_API extern int psNET_ClientPending;
XRNETSERVER_API extern char psNET_Name[32];
XRNETSERVER_API extern int psNET_ServerUpdate;
XRNETSERVER_API extern int psNET_ServerPending;

XRNETSERVER_API extern bool psNET_direct_connect;

enum
{
    NET_COOP_OFFLINE,
    NET_COOP_STEAM_FRIENDS,
    NET_COOP_DIRECT_IP
};

XRNETSERVER_API extern u32 psNET_CoopMode;

enum
{
    NETFLAG_MINIMIZEUPDATES = (1<<0),
    NETFLAG_DBG_DUMPSIZE = (1<<1),
    NETFLAG_LOG_SV_PACKETS = (1<<2),
    NETFLAG_LOG_CL_PACKETS = (1<<3),
};

IC u32 TimeGlobal(CTimer* timer) { return timer->GetElapsed_ms(); }
IC u32 TimerAsync(CTimer* timer) { return TimeGlobal(timer); }


