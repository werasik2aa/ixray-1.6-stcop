#include "StdAfx.h"
#include "actor_mp_server.h"

CSE_ActorMP::CSE_ActorMP(const char* section) : inherited(section)
{
}

void CSE_ActorMP::UPDATE_Read(NET_Packet& packet)
{
    // Arena team assignment is server-owned; base actor packets contain these
    // fields, unlike the old compact arena packet.
    const u8 team = s_team;
    const u8 squad = s_squad;
    const u8 group = s_group;
    inherited::UPDATE_Read(packet);
    s_team = team;
    s_squad = squad;
    s_group = group;
}

bool CSE_ActorMP::Net_Relevant()
{
    return !m_bOnline || get_health() > 0.f;
}
