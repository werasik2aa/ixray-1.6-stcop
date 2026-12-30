////////////////////////////////////////////////////////////////////////////
//	Module 		: property_storage.h
//	Created 	: 29.03.2004
//  Modified 	: 29.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property storage class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "graph_engine_space.h"
#include "../xrScripts/script_export_space.h"

XREFLECT(LuaExport, Name="property_storage", Constructible)
class CPropertyStorage
{
public:
    typedef GraphEngineSpace::CSolverConditionValue CConditionValue;
    typedef GraphEngineSpace::CSolverConditionStorage CConditionStorage;

public:
    CConditionStorage m_storage;

public:
    IC void clear() { m_storage.clear(); }
    XPROPERTY(LuaCallable)
    IC void set_property(const u32 &condition_id, const bool &value)
    {
        auto I = std::find(m_storage.begin(), m_storage.end(), condition_id);
        if (m_storage.end() != I)
            (*I).m_value = value;
        else
            m_storage.push_back(CConditionValue(condition_id, value));
    }
    XPROPERTY(LuaCallable)
    IC const bool &property(const u32 &condition_id) const
    {
        auto I = std::find(m_storage.begin(), m_storage.end(), condition_id);
        THROW(m_storage.end() != I);
        return ((*I).m_value);
    }
};
