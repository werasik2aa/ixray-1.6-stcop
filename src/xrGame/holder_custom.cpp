#include "StdAfx.h"
#include "holder_custom.h"
#include "Actor.h"

CActor* CHolderCustom::OwnerActor() const
{
    return m_owner ? m_owner->cast_actor() : nullptr;
}

bool CHolderCustom::attach_Actor(CGameObject* actor)
{
    m_owner = actor;

    return true;
}

void CHolderCustom::detach_Actor()
{
    m_owner = nullptr;
}
