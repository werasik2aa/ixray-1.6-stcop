////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_member_manager.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent member manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "member_order.h"
#include "memory_space.h"

class CAgentManager;
class CEntity;

class CAgentMemberManager
{
public:
    typedef xr_vector<CMemberOrder*> MEMBER_STORAGE;
    typedef MEMBER_STORAGE::iterator iterator;
    typedef MEMBER_STORAGE::const_iterator const_iterator;

private:
    CAgentManager *m_object;
    MEMBER_STORAGE m_members;
    MEMBER_STORAGE m_combat_members;
    bool m_actuality;
    u64 m_combat_mask;
    u32 m_last_throw_time;
    u32 m_throw_time_interval;

protected:
    IC CAgentManager &object() const;

public:
    IC CAgentMemberManager(CAgentManager *object);
    virtual ~CAgentMemberManager();
            void update();
            void add(CEntity *member);
            void remove(CEntity *member);
    IC CMemberOrder &member(const CAI_Stalker *object);
            CMemberOrder *get_member(const ALife::_OBJECT_ID &id);
    IC const MEMBER_STORAGE &members() const;
    IC MEMBER_STORAGE &members();
    IC u64 mask(const CAI_Stalker *object) const;
            u64 mask(const ALife::_OBJECT_ID &id) const;
    IC bool group_behaviour() const;
    IC iterator member(u64 mask);
            void remove_links(CObject *object);
            void register_in_combat(const CAI_Stalker *object);
            void unregister_in_combat(const CAI_Stalker *object);
            bool registered_in_combat(const CAI_Stalker *object) const;
    IC const u64 &combat_mask() const;
            u64 non_combat_members_mask() const;
            MEMBER_STORAGE &combat_members();
            u32 in_detour() const;
            bool can_detour() const;
            bool cover_detouring() const;
            bool can_cry_noninfo_phrase() const;
            bool can_throw_grenade(const Fvector &location) const;
            void on_throw_completed();
    IC const u32 &throw_time_interval() const;
    IC void throw_time_interval(const u32 &value);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_member_manager.h
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent member manager inline functions
////////////////////////////////////////////////////////////////////////////


class CMemberPredicate
{
protected:
    const CAI_Stalker* m_object;

public:
    IC CMemberPredicate(const CAI_Stalker* object)
    {
        m_object = object;
    }

    IC bool operator() (const CMemberOrder* order) const
    {
        return (&order->object() == m_object);
    }
};

IC CAgentMemberManager::CAgentMemberManager(CAgentManager *object) :
    m_last_throw_time(0),
    m_throw_time_interval(0)
{
    VERIFY(object);
    m_object = object;
    m_actuality = true;
    m_combat_mask = 0;
}

IC CAgentManager &CAgentMemberManager::object() const
{
    VERIFY(m_object);
    return (*m_object);
}

IC const CAgentMemberManager::MEMBER_STORAGE &CAgentMemberManager::members() const
{
    return (m_members);
}

IC CAgentMemberManager::MEMBER_STORAGE &CAgentMemberManager::members()
{
    return (m_members);
}

IC CMemberOrder &CAgentMemberManager::member(const CAI_Stalker *object)
{
    iterator I = std::find_if(members().begin(), members().end(), CMemberPredicate(object));
    VERIFY(I != members().end());
    return (**I);
}

IC u64 CAgentMemberManager::mask(const CAI_Stalker *object) const
{
    const_iterator I = std::find_if(members().begin(),members().end(), CMemberPredicate(object));
    VERIFY(I != members().end());
    return (u64(1) << (I - members().begin()));
}

IC CAgentMemberManager::iterator CAgentMemberManager::member(u64 mask)
{
    iterator I = m_members.begin();
    iterator E = m_members.end();
    for (; I != E; ++I, mask >>= 1)
        if (mask == 1)
            return (I);
    NODEFAULT;
#ifdef DEBUG
    return (E);
#endif
}

IC bool CAgentMemberManager::group_behaviour() const
{
    return (members().size() > 1);
}

IC const u64& CAgentMemberManager::combat_mask() const
{
    return (m_combat_mask);
}

IC const u32& CAgentMemberManager::throw_time_interval() const
{
    return (m_throw_time_interval);
}

IC void CAgentMemberManager::throw_time_interval(const u32& value)
{
    m_throw_time_interval = value;
}
