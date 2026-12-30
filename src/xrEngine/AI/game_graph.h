////////////////////////////////////////////////////////////////////////////
//	Module 		: game_graph.h
//	Created 	: 18.02.2003
//  Modified 	: 13.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Game graph class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "game_graph_space.h"
#include "game_level_cross_table.h"

class ENGINE_API IGameGraph 
{
private:
	friend class CRenumbererConverter;

public:
	typedef GameGraph::_GRAPH_ID    _GRAPH_ID;
	typedef GameGraph::_LEVEL_ID	_LEVEL_ID;
	typedef GameGraph::_LOCATION_ID	_LOCATION_ID;
	typedef GameGraph::SLevel		SLevel;
	typedef GameGraph::CEdge		CEdge;
	typedef GameGraph::CVertex		CVertex;
	typedef GameGraph::CHeader		CHeader;
	typedef GameGraph::CLevelPoint	CLevelPoint;

public:		
	typedef const CEdge				*const_iterator;
	typedef const CLevelPoint		*const_spawn_iterator;
	typedef xr_vector<CLevelPoint>	LEVEL_POINT_VECTOR;
	typedef xr_vector<bool>			ENABLED;

protected:
	CHeader							m_header;
	CVertex							*m_nodes = nullptr;
	// Separate edge storage; nullptr: edge offsets are relative to m_nodes (xrLevelBuilder graphs)
	BYTE							*m_edges = nullptr;
	mutable ENABLED					m_enabled;
	_GRAPH_ID						m_current_level_some_vertex_id;

protected:
	u32								*m_cross_tables;
	IGameLevelCrossTable			*m_current_level_cross_table;

public:
						IGameGraph();
	virtual				~IGameGraph();
	virtual		void	save						(IWriter &stream);
				bool	Search						(u32 start_vertex_id, u32 dest_vertex_id,xr_vector<u32>& OutPath,const xr_vector<GameGraph::STerrainPlace>* VertexTypes = nullptr, float MaxRange = type_max(float), u32 MaxIterationCount = 0xFFFFFFFF,u32 MaxVisitedNodeCount = 0xFFFFFFFF) const;
				bool	SearchNearestVertex			(u32 start_vertex_id,u8 LevelID,u32&Result) const;

	IC	const IGameLevelCrossTable	&cross_table			() const;
	bool has_cross_table() const { return m_current_level_cross_table != nullptr; }

public:
	IC		const CHeader			&header					() const;
	IC		bool					mask					(const FixedVector<_LOCATION_ID,GameGraph::LOCATION_TYPE_COUNT> &M, const _LOCATION_ID E[GameGraph::LOCATION_TYPE_COUNT]) const;
	IC		bool					mask					(const _LOCATION_ID M[GameGraph::LOCATION_TYPE_COUNT], const _LOCATION_ID E[GameGraph::LOCATION_TYPE_COUNT]) const;
	IC		float					distance				(const _GRAPH_ID tGraphID0, const _GRAPH_ID tGraphID1) const;
	IC		bool					accessible				(u32 vertex_id) const;
	IC		void					accessible				(u32 vertex_id, bool value) const;
	IC		bool					valid_vertex_id			(u32 vertex_id) const;
	IC		void					begin					(u32 vertex_id, const_iterator &start, const_iterator &end) const;
	IC		void					begin_spawn				(u32 vertex_id, const_spawn_iterator &start, const_spawn_iterator &end) const;
	IC		const _GRAPH_ID			&value					(u32 vertex_id, const_iterator &i) const;
	IC		const float				&edge_weight			(const_iterator i) const;
	IC		const CVertex			*vertex					(u32 vertex_id) const;
	IC		void					set_invalid_vertex		(_GRAPH_ID &vertex_id) const;
	IC		_GRAPH_ID				vertex_id				(const CVertex *vertex) const;
	virtual		void					set_current_level		(u32 level_id)=0;
	IC		const _GRAPH_ID			&current_level_vertex	() const;
};

#include "../Editor/XrEditorSceneInterface.h"

IC const IGameGraph::CHeader &IGameGraph::header					() const
{
	return						(m_header);
}

IC	bool IGameGraph::mask											(const FixedVector<_LOCATION_ID,GameGraph::LOCATION_TYPE_COUNT> &M, const _LOCATION_ID E[GameGraph::LOCATION_TYPE_COUNT]) const
{
	VERIFY(M.size() >= GameGraph::LOCATION_TYPE_COUNT);
	return mask(M.begin(), E);
}

IC	bool IGameGraph::mask											(const _LOCATION_ID M[GameGraph::LOCATION_TYPE_COUNT], const _LOCATION_ID E[GameGraph::LOCATION_TYPE_COUNT]) const
{
	for (int i=0; i<GameGraph::LOCATION_TYPE_COUNT; ++i)
		if ((M[i] != E[i]) && (255 != M[i]))
			return(false);
	return(true);
}

IC	float IGameGraph::distance										(const _GRAPH_ID tGraphID0, const _GRAPH_ID tGraphID1) const
{
	if (!valid_vertex_id(tGraphID0) || !valid_vertex_id(tGraphID1))
		return _GRAPH_ID(-1);
	const_iterator				i, e;
	begin						(tGraphID0,i,e);
	for ( ; i != e; ++i)
		if (value(tGraphID0,i) == tGraphID1)
			return				(edge_weight(i));
	R_ASSERT2					(false,"There is no proper graph point neighbour!");
	return						(_GRAPH_ID(-1));
}

IC	bool IGameGraph::accessible										(u32 const vertex_id) const
{
	return valid_vertex_id(vertex_id) && m_enabled[vertex_id];
}

IC	void IGameGraph::accessible										(u32 const vertex_id, bool value) const
{
	if (valid_vertex_id(vertex_id))
		m_enabled[vertex_id] = value;
}

IC	bool IGameGraph::valid_vertex_id								(u32 const vertex_id) const
{
	return						(vertex_id < header().vertex_count());
}

IC	void IGameGraph::begin(u32 const vertex_id, const_iterator& start, const_iterator& end) const
{
	if (!valid_vertex_id(vertex_id))
	{
		start = nullptr;
		end = nullptr;
		return;
	}
	if (m_edges == nullptr)
	{
		end = (start = (const CEdge*)((BYTE*)m_nodes + vertex(_GRAPH_ID(vertex_id))->edge_offset())) + vertex(_GRAPH_ID(vertex_id))->edge_count();
	}
	else
	{
		// FX: TODO: Разберись!!!Ы
		end = (start = (const CEdge*)(m_edges + vertex(_GRAPH_ID(vertex_id))->edge_offset())) + vertex(_GRAPH_ID(vertex_id))->edge_count();
	}
}

IC	const IGameGraph::_GRAPH_ID &IGameGraph::value					(u32 const vertex_id, const_iterator &i) const
{
	return						(i->vertex_id());
}

IC	const float &IGameGraph::edge_weight							(const_iterator i) const
{
	return						(i->distance());
}

IC	const IGameGraph::CVertex *IGameGraph::vertex					(u32 const vertex_id) const
{
	return valid_vertex_id(vertex_id) ? m_nodes + vertex_id : nullptr;
}

IC	const u8 &IGameGraph::CHeader::version							() const
{
	return						(m_version);
}

IC	GameGraph::_LEVEL_ID GameGraph::CHeader::level_count			() const
{
	VERIFY						(m_levels.size() < (u32(1) << (8*sizeof(GameGraph::_LEVEL_ID))));
	return						((GameGraph::_LEVEL_ID)m_levels.size());
}

IC	const GameGraph::_GRAPH_ID &GameGraph::CHeader::vertex_count	() const
{
	return						(m_vertex_count);
}

IC	const u32 &GameGraph::CHeader::edge_count						() const
{
	return						(m_edge_count);
}

IC	const u32 &GameGraph::CHeader::death_point_count				() const
{
	return						(m_death_point_count);
}

IC	const GameGraph::LEVEL_MAP &GameGraph::CHeader::levels			() const
{
	return						(m_levels);
}

IC	const GameGraph::SLevel &GameGraph::CHeader::level				(const _LEVEL_ID &id) const
{
	LEVEL_MAP::const_iterator	I = levels().find(id);
	R_ASSERT2					(I != levels().end(),make_string<const char*>("there is no specified level in the game graph : %d",id));
	return						((*I).second);
}

IC const GameGraph::SLevel& GameGraph::CHeader::level(const char* level_name) const
{
	const SLevel* found = level(level_name, true);
	R_ASSERT3(found, "There is no specified level in the game graph!", level_name);
	return found ? *found : levels().begin()->second;
}

IC	const GameGraph::SLevel *GameGraph::CHeader::level				(const char* level_name, bool) const
{
	LEVEL_MAP::const_iterator	I = levels().begin();
	LEVEL_MAP::const_iterator	E = levels().end();
	for ( ; I != E; ++I)
		if (!xr_strcmp((*I).second.name(),level_name))
			return				(&(*I).second);

	return						(0);
}

IC	const xrGUID &IGameGraph::CHeader::guid							() const
{
	return						(m_guid);
}

IC	const Fvector &GameGraph::CVertex::level_point					() const
{
	return						(tLocalPoint);
}

IC	const Fvector &GameGraph::CVertex::game_point					() const
{
	return						(tGlobalPoint);
}

IC	GameGraph::_LEVEL_ID GameGraph::CVertex::level_id				() const
{
	return						(tLevelID);
}

IC	u32 GameGraph::CVertex::level_vertex_id							() const
{
	return						(tNodeID);
}

IC	const u8 *GameGraph::CVertex::vertex_type						() const
{
	return						(tVertexTypes);
}

IC	const u8 &GameGraph::CVertex::edge_count						() const
{
	return						(tNeighbourCount);
}

IC	const u8 &GameGraph::CVertex::death_point_count					() const
{
	return						(tDeathPointCount);
}

IC	const u32 &GameGraph::CVertex::edge_offset						() const
{
	return						(dwEdgeOffset);
}

IC	const u32 &GameGraph::CVertex::death_point_offset				() const
{
	return						(dwPointOffset);
}

IC	const GameGraph::_GRAPH_ID &GameGraph::CEdge::vertex_id			() const
{
	return						(m_vertex_id);
}

IC	const float &GameGraph::CEdge::distance							() const
{
	return						(m_path_distance);
}

IC	void IGameGraph::begin_spawn									(u32 const vertex_id, const_spawn_iterator &start, const_spawn_iterator &end) const
{
	const CVertex				*object = vertex(vertex_id);
	if (!object)
	{
		start = nullptr;
		end = nullptr;
		return;
	}
	start						= (const_spawn_iterator)((u8*)m_nodes + object->death_point_offset());
	end							= start + object->death_point_count();
}

IC	void IGameGraph::set_invalid_vertex								(_GRAPH_ID &vertex_id) const
{
	vertex_id					= _GRAPH_ID(-1);
	VERIFY						(!valid_vertex_id(vertex_id));
}

IC	GameGraph::_GRAPH_ID IGameGraph::vertex_id						(const IGameGraph::CVertex *vertex) const
{
	VERIFY						(valid_vertex_id(_GRAPH_ID(vertex - m_nodes)));
	return						(_GRAPH_ID(vertex - m_nodes));
}

IC	const GameGraph::_GRAPH_ID &IGameGraph::current_level_vertex	() const
{
	VERIFY						(valid_vertex_id(m_current_level_some_vertex_id));
	return						(m_current_level_some_vertex_id);
}

IC const IGameLevelCrossTable &IGameGraph::cross_table	() const
{
	VERIFY						(m_current_level_cross_table);
	return						(*m_current_level_cross_table);
}

IC bool GameGraph::CHeader::level_exist(const _LEVEL_ID& id) const
{
	return levels().find(id) != levels().end();
}

IC bool GameGraph::CHeader::level_exist(const char* level_name) const
{
	return level(level_name, true) != nullptr;
}