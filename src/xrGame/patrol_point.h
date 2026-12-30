////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_point.h
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol point
////////////////////////////////////////////////////////////////////////////

#pragma once

class CPatrolPath;
class CLevelGraph;
class CGameLevelCrossTable;
class CGameGraph;

#include "object_interfaces.h"
#include "game_graph_space.h"

class CPatrolPoint : public IPureSerializeObject<IReader,IWriter> {
protected:
    shared_str m_name;
    Fvector m_position;
    u32 m_flags;
    u32 m_level_vertex_id;
    GameGraph::_GRAPH_ID m_game_vertex_id = GameGraph::_GRAPH_ID(-1);

protected:
#ifdef DEBUG
    bool m_initialized;
    const CPatrolPath *m_path;
#endif

private:
    IC void correct_position(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph);
#ifdef DEBUG
            void verify_vertex_id(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph) const;
#endif

public:
                                        CPatrolPoint(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph, const CPatrolPath *path, const Fvector &position, u32 level_vertex_id, u32 flags, shared_str name);
                                        CPatrolPoint(const CPatrolPath *path = 0);
    virtual void load(IReader &stream) override;
    virtual void save(IWriter &stream) override;
            CPatrolPoint &load_raw(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph, IReader &stream);
    IC const Fvector &position() const;
    IC const u32 &level_vertex_id(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph) const;
    IC const GameGraph::_GRAPH_ID &game_vertex_id(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph) const;
    IC const u32 &flags() const;
    IC const shared_str &name() const;

public:
#ifdef XRGAME_EXPORTS
            const u32 &level_vertex_id() const;
            const GameGraph::_GRAPH_ID &game_vertex_id() const;
#endif

#ifdef DEBUG
public:
    IC void path(const CPatrolPath *path);
#endif

};

////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_point.h
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol point inline functions
////////////////////////////////////////////////////////////////////////////


IC const Fvector &CPatrolPoint::position() const
{
    VERIFY(m_initialized);
    return (m_position);
}

IC const u32 &CPatrolPoint::flags() const
{
    VERIFY(m_initialized);
    return (m_flags);
}

IC const shared_str &CPatrolPoint::name() const
{
    VERIFY(m_initialized);
    return (m_name);
}

IC const u32 &CPatrolPoint::level_vertex_id(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph) const
{
    VERIFY(m_initialized);
#ifdef DEBUG
    verify_vertex_id(level_graph,cross,game_graph);
#endif
    return (m_level_vertex_id);
}

IC const GameGraph::_GRAPH_ID &CPatrolPoint::game_vertex_id(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph) const
{
    VERIFY(m_initialized);
#ifdef DEBUG
    verify_vertex_id(level_graph,cross,game_graph);
#endif
    return (m_game_vertex_id);
}

#ifdef DEBUG
IC void CPatrolPoint::path(const CPatrolPath *path)
{
    VERIFY(path);
    VERIFY(!m_path);
    m_path = path;
}
#endif
