////////////////////////////////////////////////////////////////////////////
//	Module 		: game_level_cross_table.h
//	Created 	: 20.02.2003
//  Modified 	: 13.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Cross table between game and level graphs
////////////////////////////////////////////////////////////////////////////

#pragma once

#	include "../xrLevel.h"

#include "alife_space.h"
#include "game_graph_space.h"

#define CROSS_TABLE_NAME					"level.gct"

#define CROSS_TABLE_CHUNK_VERSION			0
#define CROSS_TABLE_CHUNK_DATA				1

class ENGINE_API IGameLevelCrossTable
{
public:
#pragma pack(push,2)
    class CHeader
    {
    public:
        u32 dwVersion;
        u32 dwNodeCount;
        u32 dwGraphPointCount;
        xrGUID m_level_guid;
        xrGUID m_game_guid;
    public:
        IC u32 version() const;
        IC u32 level_vertex_count() const;
        IC u32 game_vertex_count() const;
        IC const xrGUID &level_guid() const;
        IC const xrGUID &game_guid() const;
    };

    class CCell
    {
    public:
        GameGraph::_GRAPH_ID tGraphIndex;
        float fDistance;
    public:
        IC GameGraph::_GRAPH_ID game_vertex_id() const;
        IC float distance() const;
    };
#pragma pack(pop)

public:
    CHeader m_tCrossTableHeader;
    CCell *m_tpaCrossTable;
    xr_vector<CCell> EditorCells;
    void ApplyEditorCells(const xr_vector<CCell>& Cells)
    {
        EditorCells = Cells;
        m_tpaCrossTable = EditorCells.data();
        m_tCrossTableHeader.dwNodeCount = u32(EditorCells.size());
    }

public:
                            IGameLevelCrossTable();
        virtual ~IGameLevelCrossTable();

public:
        const CCell &vertex(u32 level_vertex_id) const;
        const CHeader &header() const;
};

#include "game_level_cross_table.h"
////////////////////////////////////////////////////////////////////////////
//	Module 		: game_level_cross_table.h
//	Created 	: 20.02.2003
//  Modified 	: 13.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Cross table between game and level graphs inline functions
////////////////////////////////////////////////////////////////////////////

IC u32 IGameLevelCrossTable::CHeader::version() const
{
    return (dwVersion);
}

IC u32 IGameLevelCrossTable::CHeader::level_vertex_count() const
{
    return (dwNodeCount);
}

IC u32 IGameLevelCrossTable::CHeader::game_vertex_count() const
{
    return (dwGraphPointCount);
}

IC const xrGUID &IGameLevelCrossTable::CHeader::level_guid() const
{
    return (m_level_guid);
}

IC const xrGUID &IGameLevelCrossTable::CHeader::game_guid() const
{
    return (m_game_guid);
}

IC GameGraph::_GRAPH_ID IGameLevelCrossTable::CCell::game_vertex_id() const
{
    return (tGraphIndex);
}

//#ifndef AI_COMPILER
IC float IGameLevelCrossTable::CCell::distance() const
{
    return (fDistance);
}

//#endif
