////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_object_location.h
//	Created 	: 27.11.2003
//  Modified 	: 27.11.2003
//	Author		: Dmitriy Iassenev
//	Description : AI object location
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "game_graph_space.h"

namespace LevelGraph {
    class CVertex;
};

class CAI_ObjectLocation {
public:
    typedef GameGraph::_GRAPH_ID _GRAPH_ID;
    typedef GameGraph::CVertex CVertex;
    typedef LevelGraph::CVertex ILevelGraph;

private:
    u32 m_level_vertex_id;
    _GRAPH_ID m_game_vertex_id;

public:
    IC CAI_ObjectLocation();
    IC void init();
    IC void reinit();
    IC void game_vertex(CVertex const *game_vertex);
    IC void game_vertex(_GRAPH_ID const &game_vertex_id);
    IC const CVertex *game_vertex() const;
    IC const _GRAPH_ID game_vertex_id() const;
    IC void level_vertex(ILevelGraph const *level_vertex);
    IC void level_vertex(u32 const &level_vertex_id);
    const ILevelGraph *level_vertex() const;
    IC const u32 level_vertex_id() const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_object_location.h
//	Created 	: 27.11.2003
//  Modified 	: 27.11.2003
//	Author		: Dmitriy Iassenev
//	Description : AI object location
////////////////////////////////////////////////////////////////////////////


#include "ai_space.h"
#include "level_graph.h"
#include "game_graph.h"

IC void CAI_ObjectLocation::init()
{
    if (ai().get_level_graph())
    {
        ai().level_graph().set_invalid_vertex(m_level_vertex_id);
    }
    else
    {
        m_level_vertex_id = u32(-1);
    }

    if (ai().get_game_graph())
    {
        ai().game_graph().set_invalid_vertex(m_game_vertex_id);
    }
    else
    {
        m_game_vertex_id = GameGraph::_GRAPH_ID(-1);
    }
}

IC CAI_ObjectLocation::CAI_ObjectLocation()
{
    init();
}

IC void CAI_ObjectLocation::reinit()
{
    init();
}

IC const GameGraph::_GRAPH_ID CAI_ObjectLocation::game_vertex_id() const
{
    return (m_game_vertex_id);
}

IC const u32 CAI_ObjectLocation::level_vertex_id() const
{
    return (m_level_vertex_id);
}

IC void CAI_ObjectLocation::game_vertex(_GRAPH_ID const& game_vertex_id) {
    // Degraded loads may lack the game graph: store the id without validation
    // instead of dereferencing a null graph.
    if (!ai().get_game_graph())
    {
        m_game_vertex_id = game_vertex_id;
        return;
    }
    VERIFY(ai().game_graph().valid_vertex_id(game_vertex_id));
    m_game_vertex_id = game_vertex_id;
}

IC void CAI_ObjectLocation::level_vertex(u32 const& level_vertex_id) {
    VERIFY(ai().level_graph().valid_vertex_id(level_vertex_id));
    m_level_vertex_id = level_vertex_id;
}