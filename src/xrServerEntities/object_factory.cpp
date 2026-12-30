////////////////////////////////////////////////////////////////////////////
//	Module 		: object_factory.cpp
//	Created 	: 27.05.2004
//  Modified 	: 27.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Object factory
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "object_factory.h"
#include "object_broker.h"

CObjectFactory::CObjectFactory()
{
    m_actual = false;
    register_classes();
}

CObjectFactory::~CObjectFactory()
{
    delete_data(m_clsids);
}

void CObjectFactory::init()
{
    register_script_classes();
}

// Originally implemented by Oles Shyshkovtsov, Alexander Maksimchuk, Victor Reutskiy and Dmitriy Iassenev.
CSE_Abstract* F_entity_Create(const char* section)
{
    // A missing section (or one without a server 'class') is a data problem,
    // not a fatal one: log and skip so a bad spawn request can never take the
    // game down (viewer/sandbox spawns hit this with arbitrary section names).
    if (pSettings->section_exist(section) && pSettings->line_exist(section, "class"))
    {
        return (object_factory().server_object(pSettings->r_clsid(section, "class"), section));
    }

    Msg("! Error: cannot spawn - section '%s' is missing or has no 'class' line", section);
    return nullptr;
}
