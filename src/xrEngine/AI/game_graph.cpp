#include "stdafx.h"
#include "game_graph.h"
IGameGraph::IGameGraph()
{
    m_nodes = nullptr;
    m_edges = nullptr;
    m_cross_tables = nullptr;
    m_current_level_cross_table = nullptr;
    m_current_level_some_vertex_id = _GRAPH_ID(-1);
}
IGameGraph::~IGameGraph()
{
}
void IGameGraph::save(IWriter& stream)
{
    m_header.save(&stream);

    u8* buffer = (u8*)m_nodes;
    stream.w(buffer, header().vertex_count() * sizeof(CVertex));
    buffer += header().vertex_count() * sizeof(CVertex);

    stream.w(buffer, header().edge_count() * sizeof(IGameGraph::CEdge));
    buffer += header().edge_count() * sizeof(IGameGraph::CEdge);

    stream.w(buffer, header().death_point_count() * sizeof(CLevelPoint));
    buffer += header().death_point_count() * sizeof(CLevelPoint);

    VERIFY((u8*)m_cross_tables == buffer);

    GameGraph::LEVEL_MAP::const_iterator I = header().levels().begin();
    GameGraph::LEVEL_MAP::const_iterator E = header().levels().end();
    for (; I != E; ++I) {
        u32 size = *(u32*)buffer;
        stream.w(buffer, size);
        buffer += size;
    }
}

bool IGameGraph::Search(u32 start_vertex_id, u32 dest_vertex_id, xr_vector<u32>& OutPath,const xr_vector<GameGraph::STerrainPlace>* VertexTypes, float MaxRange, u32 MaxIterationCount,u32 MaxVisitedNodeCount) const
{
    thread_local xr_vector<std::pair<float, u32>> TempPriorityNode;
    thread_local xr_map<u32, u32> TempCameFrom;
    thread_local xr_map<u32, float> TempCostSoFar;

    TempPriorityNode.clear();
    TempCameFrom.clear();
    TempCostSoFar.clear();
    OutPath.clear();

    const u32 FromID = start_vertex_id;
    const u32 ToID = dest_vertex_id;
    if (!valid_vertex_id(FromID) || !valid_vertex_id(ToID))
        return false;

    if (FromID == ToID)
    {
        OutPath.push_back(start_vertex_id);
        return true;
    }

    const Fvector& Goal = vertex(ToID)->game_point();
    TempPriorityNode.push_back({0.f, FromID});
    TempCameFrom.insert({FromID, FromID});
    TempCostSoFar.insert({FromID, 0.f});


    while (!TempPriorityNode.empty())
    {
        u32 CurrentNodeID = TempPriorityNode.back().second;
        TempPriorityNode.pop_back();
        if (CurrentNodeID == ToID)
        {
            u32 NextNode = ToID;
            while (NextNode != FromID)
            {
                OutPath.push_back(NextNode);
                NextNode = TempCameFrom.at(NextNode);
            }
            OutPath.push_back(FromID);
            std::reverse(OutPath.begin(), OutPath.end());
            return true;
        }

        const float CurrentCost = TempCostSoFar.at(CurrentNodeID);
        IGameGraph::const_iterator i,e;
        begin(CurrentNodeID,i,e);

        for (; i != e && MaxIterationCount; ++i)
        {
            const u32 NeighborID = i->vertex_id();
            if (!accessible(NeighborID))
                continue;

            const CVertex* Neighbor = vertex(NeighborID);
            if (VertexTypes && !VertexTypes->empty())
            {
                bool matches = false;
                for (const GameGraph::STerrainPlace& terrain : *VertexTypes)
                {
                    if (mask(terrain.tMask, Neighbor->vertex_type()))
                    {
                        matches = true;
                        break;
                    }
                }
                if (!matches)
                    continue;
            }
            --MaxIterationCount;
            const float NewCost = CurrentCost + i->distance();
            auto TempCostSoFarIterator = TempCostSoFar.find(NeighborID);
            if ((TempCostSoFarIterator != TempCostSoFar.end() &&TempCostSoFarIterator->second > NewCost)|| (TempCostSoFarIterator == TempCostSoFar.end() &&MaxVisitedNodeCount > TempCostSoFar.size()))
            {
                const float Distance = Goal.distance_to(Neighbor->game_point());
                if (Distance>MaxRange)
                {
                    continue;
                }

                if (TempCostSoFarIterator!=TempCostSoFar.end())
                {
                    TempCostSoFarIterator->second = NewCost;
                }
                else
                {
                    TempCostSoFar.insert({NeighborID,NewCost});
                }

                float priority = NewCost + Distance;
                TempPriorityNode.insert(std::upper_bound(TempPriorityNode.begin(),TempPriorityNode.end(),std::pair<float, u32>{priority,NeighborID},[](const std::pair<float, u32>& Left, const std::pair<float, u32>& Right) {return Left.first > Right.first; }),{priority,NeighborID});


                TempCameFrom.insert_or_assign(NeighborID, CurrentNodeID);
            }
        }
    }
    return false;
}

bool IGameGraph::SearchNearestVertex(u32 start_vertex_id, u8 LevelID, u32& Result) const
{
    if (!valid_vertex_id(start_vertex_id))
        return false;

    thread_local xr_vector<std::pair<float, u32>> TempPriorityNode;
    thread_local xr_map<u32, float> TempCostSoFar;
    TempPriorityNode.clear();
    TempCostSoFar.clear();
    TempPriorityNode.emplace_back(0.f, start_vertex_id);
    TempCostSoFar.emplace(start_vertex_id, 0.f);

    while (!TempPriorityNode.empty())
    {
        const u32 CurrentNodeID = TempPriorityNode.back().second;
        TempPriorityNode.pop_back();
        if (vertex(CurrentNodeID)->level_id() == LevelID)
        {
            Result = CurrentNodeID;
            return true;
        }

        const float CurrentCost = TempCostSoFar.at(CurrentNodeID);
        const_iterator i, e;
        begin(CurrentNodeID, i, e);
        for (; i != e; ++i)
        {
            const u32 NeighborID = i->vertex_id();
            if (!accessible(NeighborID))
                continue;

            const float NewCost = CurrentCost + i->distance();
            auto [cost, inserted] = TempCostSoFar.try_emplace(NeighborID, NewCost);
            if (!inserted && !(cost->second > NewCost))
                continue;
            cost->second = NewCost;
            TempPriorityNode.insert(std::upper_bound(TempPriorityNode.begin(), TempPriorityNode.end(), std::pair<float, u32>{NewCost, NeighborID},
                [](const auto& left, const auto& right) { return left.first > right.first; }), {NewCost, NeighborID});
        }
    }
    return false;
}

void GameGraph::SLevel::load(IReader *reader)
{
    reader->r_stringZ(m_name);
    reader->r_fvector3(m_offset);
    reader->r(&m_id,sizeof(m_id));
    reader->r_stringZ(m_section);
    reader->r(&m_guid,sizeof(m_guid));
}

void GameGraph::SLevel::save(IWriter *writer)
{
    writer->w_stringZ(m_name);
    writer->w_fvector3(m_offset);
    writer->w(&m_id,sizeof(m_id));
    writer->w_stringZ(m_section);
    writer->w(&m_guid,sizeof(m_guid));
}

void GameGraph::CHeader::load(IReader *reader)
{
    reader->r(&m_version, sizeof(m_version));
    reader->r(&m_vertex_count, sizeof(m_vertex_count));
    reader->r(&m_edge_count, sizeof(m_edge_count));
    reader->r(&m_death_point_count, sizeof(m_death_point_count));
    reader->r(&m_guid, sizeof(m_guid));

    u32 level_count = reader->r_u8();

    m_levels.clear();
    for (u32 i=0; i<level_count; ++i) {
        SLevel l_tLevel;
        l_tLevel.load(reader);
        m_levels.insert({l_tLevel.id(),l_tLevel});
    }
}

void GameGraph::CHeader::save(IWriter *writer)
{
    writer->w(&m_version, sizeof(m_version));
    writer->w(&m_vertex_count, sizeof(m_vertex_count));
    writer->w(&m_edge_count, sizeof(m_edge_count));
    writer->w(&m_death_point_count, sizeof(m_death_point_count));
    writer->w(&m_guid, sizeof(m_guid));

    VERIFY(m_levels.size() < u32((1) << (8*sizeof(u8))));
    writer->w_u8((u8)m_levels.size());

    LEVEL_MAP::iterator I = m_levels.begin();
    LEVEL_MAP::iterator E = m_levels.end();
    for (; I != E; ++I)
        (*I).second.save(writer);
}
