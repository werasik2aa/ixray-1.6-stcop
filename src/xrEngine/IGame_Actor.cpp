#include "stdafx.h"
#include "IGame_Actor.h"
#include "IGame_Level.h"

IGame_Actor* GetGameActor()
{
    return g_pGameLevel ? g_pGameLevel->GetActorInterface() : nullptr;
}

ENGINE_API int psActorSleepTime = 1;
