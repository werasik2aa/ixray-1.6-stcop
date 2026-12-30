////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_corpse_manager.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent corpse manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "member_corpse.h"

class CAgentManager;
class CMemberOrder;

class CAgentCorpseManager {
public:
    typedef xr_vector<CMemberCorpse> MEMBER_CORPSES;

private:
    MEMBER_CORPSES m_corpses;
    CAgentManager *m_object;

protected:
    IC CAgentManager &object() const
    {
        VERIFY(m_object);
        return (*m_object);
    }
            bool process_corpse(CMemberOrder &member);

public:
    IC CAgentCorpseManager(CAgentManager *object)
    {
        VERIFY(object);
        m_object = object;
    }
    IC void register_corpse(CAI_Stalker *corpse)
    {
        MEMBER_CORPSES::iterator I = std::find(m_corpses.begin(),m_corpses.end(),corpse);
        VERIFY2(I == m_corpses.end(),"Cannot register corpse more than a time!");
        m_corpses.push_back(CMemberCorpse(corpse,0,Device.dwTimeGlobal));
    }
    IC MEMBER_CORPSES &corpses() { return (m_corpses); }
    IC void clear() { m_corpses.clear(); }
            void react_on_member_death();
            void update();
            void remove_links(CObject *object);
};
