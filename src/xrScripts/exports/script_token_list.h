////////////////////////////////////////////////////////////////////////////
//	Module 		: script_token_list.h
//	Created 	: 21.05.2004
//  Modified 	: 21.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Script token list class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrScripts/script_export_space.h"

class SCRIPTS_API CScriptTokenList
{
protected:
    typedef xr_vector<xr_token> TOKEN_LIST;
    typedef TOKEN_LIST::iterator iterator;
    typedef TOKEN_LIST::const_iterator const_iterator;

protected:
    struct CTokenPredicateName {
        const char* m_name;

        IC CTokenPredicateName(const char* name)
        {
            m_name = name;
        }

        IC bool operator() (const xr_token &token) const
        {
            return (token.name && !xr_strcmp(token.name,m_name));
        }
    };

    struct CTokenPredicateID {
        int m_id;

        IC CTokenPredicateID(int id)
        {
            m_id = id;
        }

        IC bool operator() (const xr_token &token) const
        {
            return (token.name && (token.id == m_id));
        }
    };

protected:
    TOKEN_LIST m_token_list;

protected:
    IC iterator token(const char* name);
    IC iterator token(int id);

public:
    IC CScriptTokenList();
                                ~CScriptTokenList();
    IC void add(const char* name, int id);
    IC void remove(const char* name);
    IC void clear();
    IC int id(const char* name);
    IC const char* name(int id);
    IC const TOKEN_LIST &tokens() const;
    IC TOKEN_LIST &tokens();
    DECLARE_SCRIPT_REGISTER_FUNCTION
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: script_token_list.h
//	Created 	: 21.05.2004
//  Modified 	: 21.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Script token list class inline functions
////////////////////////////////////////////////////////////////////////////



IC CScriptTokenList::CScriptTokenList()
{
    clear();
}

IC void CScriptTokenList::add(const char* name, int id)
{
    VERIFY((token(name) == m_token_list.end()) && (token(id) == m_token_list.end()));
    xr_token temp;
    temp.name = xr_strdup(name);
    temp.id = id;
    m_token_list.pop_back();
    m_token_list.push_back(temp);
    ZeroMemory(&temp,sizeof(temp));
    m_token_list.push_back(temp);
}

IC void CScriptTokenList::remove(const char* name)
{
    iterator I = token(name);
    VERIFY(I != m_token_list.end());
    if (I == m_token_list.end())
    {
        return;
    }
    xr_free(I->name);
    m_token_list.erase(I);
}

IC void CScriptTokenList::clear()
{
    for (xr_token& Token : m_token_list)
    {
        xr_free(Token.name);
    }
    m_token_list.clear();
    xr_token temp;
    ZeroMemory(&temp,sizeof(temp));
    m_token_list.push_back(temp);
}

IC int CScriptTokenList::id(const char* name)
{
    iterator I = token(name);
    VERIFY(I != m_token_list.end());
    return ((*I).id);
}

IC const char* CScriptTokenList::name(int id)
{
    iterator I = token(id);
    VERIFY(I != m_token_list.end());
    return ((*I).name);
}

IC CScriptTokenList::iterator CScriptTokenList::token(const char* name)
{
    return (std::find_if(m_token_list.begin(),m_token_list.end(),CTokenPredicateName(name)));
}

IC CScriptTokenList::iterator CScriptTokenList::token(int id)
{
    return (std::find_if(m_token_list.begin(),m_token_list.end(),CTokenPredicateID(id)));
}

IC const CScriptTokenList::TOKEN_LIST &CScriptTokenList::tokens() const
{
    return (m_token_list);
}

IC CScriptTokenList::TOKEN_LIST &CScriptTokenList::tokens()
{
    return (m_token_list);
}