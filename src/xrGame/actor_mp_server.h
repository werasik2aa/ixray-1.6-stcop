#pragma once

#include "xrServer_Objects_ALife_Monsters.h"

class CSE_ActorMP : public CSE_ALifeCreatureActor
{
    using inherited = CSE_ALifeCreatureActor;

public:
    explicit CSE_ActorMP(const char* section);
    void UPDATE_Read(NET_Packet& packet) override;
    bool Net_Relevant() override;
};
