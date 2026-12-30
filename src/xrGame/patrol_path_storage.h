////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path_storage.h
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path storage
////////////////////////////////////////////////////////////////////////////

#pragma once

class CPatrolPath;
class CLevelGraph;
class CGameLevelCrossTable;
class CGameGraph;

#include "object_interfaces.h"
#include "../xrCore/Containers/associative_vector.h"

class CPatrolPathStorage : public IPureSerializeObject<IReader,IWriter> {
private:
    typedef IPureSerializeObject<IReader,IWriter> inherited;

public:
    typedef associative_vector<shared_str,xr_shared_ptr<const CPatrolPath>> PATROL_REGISTRY;
    typedef PATROL_REGISTRY::iterator iterator;
    typedef PATROL_REGISTRY::const_iterator const_iterator;

protected:
    PATROL_REGISTRY m_registry;
    u32 RevisionValue = 0;

public:
    IC CPatrolPathStorage();
    virtual ~CPatrolPathStorage() override;
    virtual void unload();
    virtual void load(IReader &stream) override;
    virtual void save(IWriter &stream) override;
    u32 Revision() const { return RevisionValue; }

public:
            void load_raw(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph, IReader &stream);
    IC const CPatrolPath *path(shared_str patrol_name, bool no_assert = false) const;
    IC xr_shared_ptr<const CPatrolPath> shared_path(shared_str patrol_name, bool no_assert = false) const;
    IC const PATROL_REGISTRY &patrol_paths() const;

    void add_path(shared_str, CPatrolPath*);
    void remove_path(shared_str);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path_storage.h
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path storage inline functions
////////////////////////////////////////////////////////////////////////////


IC CPatrolPathStorage::CPatrolPathStorage()
{
}

IC const CPatrolPathStorage::PATROL_REGISTRY &CPatrolPathStorage::patrol_paths() const
{
    return (m_registry);
}

IC xr_shared_ptr<const CPatrolPath> CPatrolPathStorage::shared_path(shared_str patrol_name, bool no_assert) const
{
    const_iterator I = patrol_paths().find(patrol_name);
    if (I == patrol_paths().end())
    {
        THROW3(no_assert, "There is no patrol path", *patrol_name);
        return nullptr;
    }
    return I->second;
}

IC const CPatrolPath *CPatrolPathStorage::path(shared_str patrol_name, bool no_assert) const
{
    return shared_path(patrol_name, no_assert).get();
}
