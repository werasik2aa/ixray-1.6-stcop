////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_schedule_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife schedule registry
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "safe_map_iterator.h"
#include "xrServer_Objects_ALife.h"
#include "ai_debug.h"

class CALifeScheduleRegistry :
    public CSafeMapIterator<ALife::_OBJECT_ID,CSE_ALifeSchedulable,std::less<ALife::_OBJECT_ID>,false>
{
private:
    struct CUpdatePredicate
    {
        u32 m_count;
        mutable u32 m_current;

        IC CUpdatePredicate(const u32 &count)
        {
            m_count = count;
            m_current = 0;
        }

        IC bool operator() (_iterator &i, u64 cycle_count, bool) const
        {
            if ((*i).second->m_schedule_counter == cycle_count)
                return (false);

            if (m_current >= m_count)
                return (false);

            ++m_current;
            (*i).second->m_schedule_counter = cycle_count;

            return (true);
        }

        IC void operator()(_iterator& i, u64 cycle_count) const
        {
            PROF_EVENT("ALife/scheduled/update");
            (*i).second->update();
        }
    };

protected:
    typedef CSafeMapIterator<ALife::_OBJECT_ID,CSE_ALifeSchedulable,std::less<ALife::_OBJECT_ID>,false> inherited;

protected:
    u32 m_objects_per_update;

public:
    IC CALifeScheduleRegistry();
    virtual ~CALifeScheduleRegistry() override;
            void add(CSE_ALifeDynamicObject *object);
            void remove(CSE_ALifeDynamicObject *object, bool no_assert = false);
    IC void update();
    IC CSE_ALifeSchedulable *object(const ALife::_OBJECT_ID &id, bool no_assert = false) const;
    IC const u32 &objects_per_update() const;
    IC void objects_per_update(const u32 &objects_per_update);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_schedule_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife schedule registry inline functions
////////////////////////////////////////////////////////////////////////////


IC CALifeScheduleRegistry::CALifeScheduleRegistry()
{
    m_objects_per_update = 1;
}

IC const u32 &CALifeScheduleRegistry::objects_per_update() const
{
    return (m_objects_per_update);
}

IC void CALifeScheduleRegistry::objects_per_update(const u32 &objects_per_update)
{
    m_objects_per_update = objects_per_update;
}

IC void CALifeScheduleRegistry::update()
{
//	u32							count =
        objects().empty() ? 0 : inherited::update(CUpdatePredicate(m_objects_per_update), false);
#ifdef DEBUG
    if (psAI_Flags.test(aiALife)) {
//		Msg						("[LSS][SU][%d : %d]",count, objects().size());
    }
#endif
}

IC CSE_ALifeSchedulable *CALifeScheduleRegistry::object(const ALife::_OBJECT_ID &id, bool no_assert) const
{
    _const_iterator I = objects().find(id);
    if (I == objects().end()) {
        THROW2(no_assert,"The spesified object hasn't been found in the schedule registry!");
        return (0);
    }
    return ((*I).second);
}