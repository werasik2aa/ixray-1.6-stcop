#include "StdAfx.h"
#include "actor_input_handler.h"
#include "Actor.h"
#include "Level.h"

CActorInputHandler::~CActorInputHandler()
{
    CActorInputHandler::release();
}

void CActorInputHandler::reinit()
{
    CActorInputHandler::release();
}

void CActorInputHandler::install()
{
    CObject* entity = Level().CurrentEntity();
    CActor* actor = entity ? entity->cast_actor() : nullptr;
    CActorInputHandler::install(actor ? actor : Actor());
}

void CActorInputHandler::install(CActor *actor)
{
    if (m_actor != actor)
        CActorInputHandler::release();
    if (actor)
        actor->set_input_external_handler(this);
}

void CActorInputHandler::release()
{
    if (m_actor)
        m_actor->set_input_external_handler(nullptr);
}



