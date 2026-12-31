#pragma once
#include "NET_Common.h"

#ifdef XR_MP_BUILD
#	pragma warning(push)
#	pragma warning(disable:4995)
#	include <steam/steamnetworkingtypes.h>
#	pragma warning(pop)
#endif

#include "NET_SendFlags.h"

#ifdef XR_MP_BUILD
static_assert(NET_SEND_RELIABLE == k_nSteamNetworkingSend_Reliable);
static_assert(NET_SEND_NO_NAGLE == k_nSteamNetworkingSend_NoNagle);
static_assert(NET_SEND_NO_DELAY == k_nSteamNetworkingSend_NoDelay);
#endif

#pragma pack(push,1)

// Increment whenever an incompatible engine network format is introduced.
constexpr u32 NET_ENGINE_VERSION = 0x41540001;

#ifdef XR_MP_BUILD
// net_sv_pending_lim and net_cl_pending_lim count packets, while the library reports queued bytes.
inline u32 GetPendingPacketsCount(const SteamNetConnectionRealTimeStatus_t& Status)
{
    constexpr u32 PacketPayloadSize = 1200; // About one datagram; an unfinished one counts as a whole
    const u32 PendingBytes = u32(Status.m_cbPendingReliable) + u32(Status.m_cbPendingUnreliable);
    return (PendingBytes + PacketPayloadSize - 1) / PacketPayloadSize;
}
#endif

struct MSYS_CONFIG
{
    u32 sign1; // 0x12071980;
    u32 sign2; // 0x26111975;
};

struct MSYS_PING
{
    u32 sign1; // 0x12071980;
    u32 sign2; // 0x26111975;
    u32 dwTime_ClientSend;
    u32 dwTime_Server;
    u32 dwTime_ClientReceive;
};

struct MSYS_CLIENT_DATA
{
    u32 sign1; // 0x02281488;
    u32 sign2; // 0x01488228;

    string64 name;
    string64 pass;
    string64 server_pass;
    // The obsolete remote process ID occupied this slot in older engines.
    u32 engine_version;
};

struct MSYS_GAME_DESCRIPTION
{
  u32 sign1; // 0x02281488;
  u32 sign2; // 0x01488228;

  GameDescriptionData data;
};

#pragma pack(pop)
