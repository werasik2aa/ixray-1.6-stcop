#pragma once

// Native GameNetworkingSockets flags; also available in transport-free SDK builds.
constexpr u32 NET_SEND_UNRELIABLE = 0;
constexpr u32 NET_SEND_NO_NAGLE = 1;
constexpr u32 NET_SEND_NO_DELAY = 4;
constexpr u32 NET_SEND_RELIABLE = 8;

constexpr u32 net_flags(bool reliable = false, bool /*sequential*/ = true,
    bool highPriority = false, bool immediately = false)
{
    if (reliable)
        return NET_SEND_RELIABLE | ((highPriority || immediately) ? NET_SEND_NO_NAGLE : 0);

    if (immediately)
        return NET_SEND_UNRELIABLE | NET_SEND_NO_NAGLE | NET_SEND_NO_DELAY;

    if (highPriority)
        return NET_SEND_UNRELIABLE | NET_SEND_NO_NAGLE;

    return NET_SEND_UNRELIABLE;
}
