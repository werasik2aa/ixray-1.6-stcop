////////////////////////////////////////////////////////////////////////////
//	Module 		: script_rtoken_list.h
//	Created 	: 16.07.2004
//  Modified 	: 16.07.2004
//	Author		: Dmitriy Iassenev
//	Description : Script rtoken list class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrScripts/script_export_space.h"

class SCRIPTS_API CScriptRTokenList {
public:
    typedef xr_vector<shared_str> RTOKEN_LIST;
protected:
    RTOKEN_LIST m_values;

public:
    IC void add(const char* value);
    IC void remove(u32 index);
    IC const char* get(u32 index);
    IC u32 size();
    IC void clear();
    IC RTOKEN_LIST &tokens();
    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_rtoken_list.h
//	Created 	: 16.07.2004
//  Modified 	: 16.07.2004
//	Author		: Dmitriy Iassenev
//	Description : Script rtoken list class inline functions
////////////////////////////////////////////////////////////////////////////


IC void CScriptRTokenList::add(const char* value)
{
    m_values.push_back(shared_str(value));
}

IC void CScriptRTokenList::remove(u32 index)
{
    if (index >= size())
        return;
    m_values.erase(m_values.begin() + index);
}

IC const char* CScriptRTokenList::get(u32 index)
{
    if (index >= size())
        return (0);
    return (*m_values[index]);
}

IC u32 CScriptRTokenList::size()
{
    return (u32(m_values.size()));
}

IC void CScriptRTokenList::clear()
{
    m_values.clear();
}

IC CScriptRTokenList::RTOKEN_LIST &CScriptRTokenList::tokens()
{
    return (m_values);
}