////////////////////////////////////////////////////////////////////////////
//	Module 		: level_graph.h
//	Created 	: 02.10.2001
//  Modified 	: 11.11.2003
//	Author		: Oles Shihkovtsov, Dmitriy Iassenev
//	Description : Level graph
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrLevel.h"

#include "alife_space.h"
#include "level_graph_space.h"
#include "game_graph_space.h"

namespace LevelGraph
{
    class CHeader;
    class CVertex;
    struct SSegment;
    struct SContour;

    enum ELineIntersections {
        eLineIntersectionNone = u32(0),
        eLineIntersectionCollinear = u32(0),
        eLineIntersectionIntersect = u32(1),
        eLineIntersectionEqual = u32(2)
    };
}

class CCoverPoint;

class ENGINE_API ILevelGraph
{
private:
    friend class CRenumbererConverter;

public:
    typedef LevelGraph::CPosition CPosition;
    typedef LevelGraph::CHeader CHeader;
    typedef LevelGraph::CVertex CVertex;
    typedef LevelGraph::SSegment SSegment;
    typedef LevelGraph::SContour SContour;
    typedef LevelGraph::ELineIntersections ELineIntersections;

protected:
    CHeader *m_header; // level graph header
    CVertex *m_nodes; // nodes array
    xr_vector<bool> m_access_mask;
    GameGraph::_LEVEL_ID m_level_id; // unique level identifier
    u32 m_row_length;
    u32 m_column_length;
    u32 m_max_x;
    u32 m_max_z;
    xr_vector<CVertex> SearchNodes;
    xr_vector<u32> SearchNodeIDs;
    xr_vector<u8> EditorDeletedNodes;
    mutable u32 OutOfBoxLogCount = 0;
    mutable CVertex EmptyVertex = {};
    CHeader FallbackHeader = {};
    void RebuildSearchIndex();
    u32 SearchNodeID(u32 Index) const { return SearchNodeIDs.empty() ? Index : SearchNodeIDs[Index]; }

protected:
            u32 vertex(const Fvector &position) const;
            u32 guess_vertex_id(u32 const &current_vertex_id, Fvector const &position) const;

public:
    u32 EditorRevision = 0;
    bool HasNativeVertexOrder() const { return SearchNodes.empty(); }
    bool IsEditorNodeEnabled(u32 ID) const { return valid_vertex_id(ID) && (EditorDeletedNodes.empty() || !EditorDeletedNodes[ID]); }
    typedef u32 const_iterator;
    typedef u32 const_spawn_iterator;
    typedef u32 const_death_iterator;
    typedef const CVertex* const_vertex_iterator;

protected:
    struct vertex {
        static IC bool predicate(const u32 &value, const CVertex &vertex)
        {
            return (value < vertex.position().xz());
        }

        static IC bool predicate2(const CVertex &vertex, const u32 &value)
        {
            return (vertex.position().xz() < value);
        }
    };

public:
    ILevelGraph();
    virtual ~ILevelGraph();
    bool Search(u32 start_vertex_id, u32 dest_vertex_id,xr_vector<u32>& OutPath, float MaxRange = type_max(float), u32 MaxIterationCount = 0xFFFFFFFF,u32 MaxVisitedNodeCount = 0xFFFFFFFF) const;
    u32 SearchNearestVertex(u32 VertexID , const Fvector & TargetPosition, float Range) const;
    u32 FindNearestVertex(const Fvector& Position) const { return vertex(Position); }


    IC const_vertex_iterator begin() const;
    IC const_vertex_iterator end() const;

    IC void set_mask(const xr_vector<u32> &mask);
    IC void set_mask_no_check(const xr_vector<u32> &mask);

    IC void set_mask(u32 vertex_id);
    IC void set_mask_no_check(u32 vertex_id);

    IC void clear_mask(const xr_vector<u32> &mask);
    IC void clear_mask_no_check(const xr_vector<u32> &mask);

    IC void clear_mask(u32 vertex_id);
    IC void clear_mask_no_check(u32 vertex_id);

    IC bool is_accessible(const u32 vertex_id) const;
    IC void level_id(const GameGraph::_LEVEL_ID &level_id);
    IC u32 max_x() const;
    IC u32 max_z() const;
    IC void begin(const CVertex &vertex, const_iterator &begin, const_iterator &end) const;
    IC void begin(const CVertex *vertex, const_iterator &begin, const_iterator &end) const;
    IC void begin(u32 vertex_id, const_iterator &begin, const_iterator &end) const;
    IC u32 value(const CVertex &vertex, const_iterator &i) const;
    IC u32 value(const CVertex *vertex, const_iterator &i) const;
    IC u32 value(const u32 vertex_id, const_iterator &i) const;
    IC const CHeader &header() const;
    ICF bool valid_vertex_id(u32 vertex_id) const;
    bool has_nodes() const { return m_nodes != nullptr && m_header != nullptr && m_header->vertex_count() != 0; }
    IC const GameGraph::_LEVEL_ID &level_id() const;
    IC void unpack_xz(const ILevelGraph::CPosition &vertex_position, u32 &x, u32 &z) const;
    IC void unpack_xz(const ILevelGraph::CPosition &vertex_position, int &x, int &z) const;
    IC void unpack_xz(const ILevelGraph::CPosition &vertex_position, float &x, float &z) const;
    template <typename T>
    IC void unpack_xz(const ILevelGraph::CVertex &vertex, T &x, T &z) const;
    template <typename T>
    IC void unpack_xz(const ILevelGraph::CVertex *vertex, T &x, T &z) const;
    ICF CVertex *vertex(u32 vertex_id) const;
    const CVertex* empty_vertex() const { return &EmptyVertex; }
    ICF u32 vertex(const CVertex *vertex_p) const;
    ICF u32 vertex(const CVertex &vertex_r) const;
    IC const Fvector vertex_position(const ILevelGraph::CPosition &source_position) const;
    IC const Fvector &vertex_position(Fvector &dest_position, const ILevelGraph::CPosition &source_position) const;
    IC const ILevelGraph::CPosition &vertex_position(ILevelGraph::CPosition &dest_position, const Fvector &source_position) const;
    IC const ILevelGraph::CPosition vertex_position(const Fvector &position) const;
    IC const Fvector vertex_position(u32 vertex_id) const;
    IC const Fvector vertex_position(const CVertex &vertex) const;
    IC const Fvector vertex_position(const CVertex *vertex) const;
    IC float vertex_plane_y(const CVertex &vertex, const float X, const float Z) const;
    IC float vertex_plane_y(const CVertex *vertex, const float X, const float Z) const;
    IC float vertex_plane_y(const u32 vertex_id, const float X, const float Z) const;
    IC float vertex_plane_y(const CVertex &vertex) const;
    IC float vertex_plane_y(const CVertex *vertex) const;
    IC float vertex_plane_y(const u32 vertex_id) const;
    IC bool inside(const CVertex &vertex, const ILevelGraph::CPosition &vertex_position) const;
    IC bool inside(const CVertex &vertex, const Fvector &vertex_position) const;
    IC bool inside(const CVertex *vertex, const ILevelGraph::CPosition &vertex_position) const;
    IC bool inside(const CVertex *vertex, const Fvector &vertex_position) const;
    IC bool inside(const u32 vertex_id, const ILevelGraph::CPosition &vertex_position) const;
    IC bool inside(const u32 vertex_id, const Fvector &position) const;
    IC bool inside(const u32 vertex_id, const Fvector2 &position) const;
    IC bool inside(const CVertex &vertex, const ILevelGraph::CPosition &vertex_position, const float epsilon) const;
    IC bool inside(const CVertex &vertex, const Fvector &vertex_position, const float epsilon) const;
    IC bool inside(const CVertex *vertex, const ILevelGraph::CPosition &vertex_position, const float epsilon) const;
    IC bool inside(const CVertex *vertex, const Fvector &vertex_position, const float epsilon) const;
    IC bool inside(const u32 vertex_id, const ILevelGraph::CPosition &vertex_position, const float epsilon) const;
    IC bool inside(const u32 vertex_id, const Fvector &position, const float epsilon) const;
    IC void project_point(const Fplane &plane, Fvector &point) const;
    IC u32 row_length() const;
            float distance(const Fvector &position, const CVertex *vertex) const;
            float distance(const Fvector &position, const u32 vertex_id) const;
            float distance(const u32 vertex_id, const Fvector &position) const;
    IC float distance(const Fvector &position, const Fvector &point0, const Fvector &point1) const;
    IC float distance(u32 vertex_id0, u32 vertex_id1) const;
    IC float distance(const CVertex *tpNode0, u32 vertex_id1) const;
    IC float distance(u32 vertex_id0, const CVertex *vertex) const;
    IC float distance(const CVertex *node0, const CVertex *node1) const;
    IC float distance(const u32 vertex_id, const CPosition &position) const;
    IC float distance(const CPosition &position, const u32 vertex_id) const;
    IC ELineIntersections intersect(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float *x, float *y) const;
    IC ELineIntersections intersect_no_check(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float *x, float *y) const;
    IC bool similar(const Fvector &point0, const Fvector &point1) const;
    IC bool inside(const Fvector &point, const SContour &contour) const;
    IC void intersect(SSegment &segment, const SContour &contour0, const SContour &contour1) const;
    IC float nearest(Fvector &destination, const Fvector &position, const Fvector &point0, const Fvector &point1) const;
    IC void contour(SContour &contour, u32 vertex_id) const;
    IC void contour(SContour &contour, const CVertex *vertex) const;
    IC float nearest(Fvector &destination, const Fvector &position, const SContour &contour) const;
    IC bool intersect(Fvector &destination, const Fvector &v1, const Fvector& v2, const Fvector& v3, const Fvector& v4) const;
    IC float square(float a1, float b1, float alpha = PI_DIV_2) const;
    IC float compute_square(float angle, float AOV, float b0, float b1, float b2, float b3) const;
    IC float compute_high_square(float angle, float AOV, const CVertex *vertex) const;
    IC float compute_low_square(float angle, float AOV, const CVertex *vertex) const;
    IC float compute_high_square(float angle, float AOV, u32 dwNodeID) const;
    IC float compute_low_square(float angle, float AOV, u32 dwNodeID) const;
    IC float vertex_high_cover(const ILevelGraph::CVertex *vertex) const;
    IC float vertex_low_cover(const ILevelGraph::CVertex *vertex) const;
    IC float vertex_high_cover(const u32 vertex_id) const;
    IC float vertex_low_cover(const u32 vertex_id) const;
            float cover_in_direction(float angle, float b0, float b1, float b2, float b3) const;
    IC float high_cover_in_direction(float angle, const CVertex *vertex) const;
    IC float low_cover_in_direction(float angle, const CVertex *vertex) const;
    IC float high_cover_in_direction(float angle, u32 vertex_id) const;
    IC float low_cover_in_direction(float angle, u32 vertex_id) const;

    template <class _predicate>
    IC float vertex_high_cover_angle(u32 vertex_id, float inc_angle, _predicate compare_predicate) const;
    template <class _predicate>
    IC float vertex_low_cover_angle(u32 vertex_id, float inc_angle, _predicate compare_predicate) const;
    IC void set_invalid_vertex(u32 &vertex_id, CVertex **vertex = NULL) const;
    IC const u32 vertex_id(const ILevelGraph::CVertex *vertex) const;
            u32 vertex_id(const Fvector &position) const;
            u32 vertex(u32 current_vertex_id, const Fvector &position) const;
            void choose_point(const Fvector &start_point, const Fvector &finish_point, const SContour &contour, int vertex_id, Fvector &temp_point, int &saved_index) const;
    IC bool check_vertex_in_direction(u32 start_vertex_id, const Fvector &start_position, u32 finish_vertex_id) const;
    IC u32 check_position_in_direction(u32 start_vertex_id, const Fvector &start_position, const Fvector &finish_position) const;
            float check_position_in_direction(u32 start_vertex_id, const Fvector &start_position, const Fvector &finish_position, const float max_distance) const;
            float mark_nodes_in_direction(u32 start_vertex_id, const Fvector &start_position, const Fvector &direction, float distance, xr_vector<u32> &vertex_stack, xr_vector<bool> *vertex_marks) const;
            float mark_nodes_in_direction(u32 start_vertex_id, const Fvector &start_position, u32 finish_node, xr_vector<u32> &vertex_stack, xr_vector<bool> *vertex_marks) const;
            float mark_nodes_in_direction(u32 start_vertex_id, const Fvector &start_position, const Fvector &finish_point, xr_vector<u32> &vertex_stack, xr_vector<bool> *vertex_marks) const;
            float farthest_vertex_in_direction(u32 start_vertex_id, const Fvector &start_point, const Fvector &finish_point, u32 &finish_vertex_id, xr_vector<bool> *tpaMarks, bool check_accessability = false) const;
            bool create_straight_path(u32 start_vertex_id, const Fvector &start_point, const Fvector &finish_point, xr_vector<Fvector> &tpaOutputPoints, xr_vector<u32> &tpaOutputNodes, bool bAddFirstPoint, bool bClearPath = true) const;
            bool create_straight_path(u32 start_vertex_id, const Fvector2 &start_point, const Fvector2 &finish_point, xr_vector<Fvector> &tpaOutputPoints, xr_vector<u32> &tpaOutputNodes, bool bAddFirstPoint, bool bClearPath = true) const;
    template <bool bAssignY, typename T>
    IC bool create_straight_path(u32 start_vertex_id, const Fvector2 &start_point, const Fvector2 &finish_point, xr_vector<T> &tpaOutputPoints, const T &example, bool bAddFirstPoint, bool bClearPath = true) const;
    template<typename T>
    IC void assign_y_values(xr_vector<T> &path);
    template<typename P>
    IC void iterate_vertices(const Fvector &min_position, const Fvector &max_position, const P &predicate) const;
    IC bool check_vertex_in_direction(u32 start_vertex_id, const Fvector2 &start_position, u32 finish_vertex_id) const;
    IC u32 check_position_in_direction(u32 start_vertex_id, const Fvector2 &start_position, const Fvector2 &finish_position) const;
            bool check_vertex_in_direction_slow(u32 start_vertex_id, const Fvector2 &start_position, u32 finish_vertex_id) const;
            u32 check_position_in_direction_slow(u32 start_vertex_id, const Fvector2 &start_position, const Fvector2 &finish_position) const;
    IC Fvector v3d(const Fvector2 &vector2d) const;
    IC Fvector2 v2d(const Fvector &vector3d) const;
    IC bool valid_vertex_position(const Fvector &position) const;
            bool neighbour_in_direction(const Fvector &direction, u32 start_vertex_id) const;

    IC CVertex* vertices() { return m_nodes; }
    public:

};

IC bool operator< (const ILevelGraph::CVertex &vertex, const u32 &vertex_xz);
IC bool operator> (const ILevelGraph::CVertex &vertex, const u32 &vertex_xz);
IC bool operator== (const ILevelGraph::CVertex &vertex, const u32 &vertex_xz);
IC bool operator< (const u32 &vertex_xz, const ILevelGraph::CVertex &vertex);
IC bool operator> (const u32 &vertex_xz, const ILevelGraph::CVertex &vertex);
IC bool operator== (const u32 &vertex_xz, const ILevelGraph::CVertex &vertex);

#include "level_graph.h"
////////////////////////////////////////////////////////////////////////////
//	Module 		: level_graph.h
//	Created 	: 02.10.2001
//  Modified 	: 11.11.2003
//	Author		: Oles Shihkovtsov, Dmitriy Iassenev
//	Description : Level graph inline functions
////////////////////////////////////////////////////////////////////////////



IC ILevelGraph::const_vertex_iterator ILevelGraph::begin() const
{
    return (m_nodes);
}

IC ILevelGraph::const_vertex_iterator ILevelGraph::end() const
{
    return (m_nodes + header().vertex_count());
}

IC const ILevelGraph::CHeader &ILevelGraph::header() const
{
    return (*m_header);
}

ICF bool ILevelGraph::valid_vertex_id(u32 id) const
{
    bool b = id < header().vertex_count();
    return (b);
}

ICF ILevelGraph::CVertex *ILevelGraph::vertex(const u32 vertex_id) const
{
    if (m_nodes == nullptr || !valid_vertex_id(vertex_id))
        return &EmptyVertex;
    VERIFY(valid_vertex_id(vertex_id));
    return (m_nodes + vertex_id);
}

ICF u32 ILevelGraph::vertex(const CVertex *vertex_p) const
{
    VERIFY((vertex_p >= m_nodes) && valid_vertex_id(u32(vertex_p - m_nodes)));
    return (u32(vertex_p - m_nodes));
}

ICF u32 ILevelGraph::vertex(const CVertex &vertex_r) const
{
    return (vertex(&vertex_r));
}

IC void ILevelGraph::unpack_xz(const ILevelGraph::CPosition &vertex_position, u32 &x, u32 &z) const
{
    VERIFY(vertex_position.xz() < MAX_AI_NODES);
    x = vertex_position.xz() / m_row_length;
    z = vertex_position.xz() % m_row_length;
}

IC void ILevelGraph::unpack_xz(const ILevelGraph::CPosition &vertex_position, int &x, int &z) const
{
    u32 _x, _z;
    unpack_xz(vertex_position,_x,_z);
    x = (int)_x;
    z = (int)_z;
}

IC void ILevelGraph::unpack_xz(const ILevelGraph::CPosition &vertex_position, float &x, float &z) const
{
    u32 _x,_z;
    unpack_xz(vertex_position,_x,_z);
    x = float(_x)*header().cell_size() + header().box().min.x;
    z = float(_z)*header().cell_size() + header().box().min.z;
}

template <typename T>
IC void ILevelGraph::unpack_xz(const ILevelGraph::CVertex &vertex, T &x, T &z) const
{
    unpack_xz(vertex.position(),x,z);
}

template <typename T>
IC void ILevelGraph::unpack_xz(const ILevelGraph::CVertex *vertex, T &x, T &z) const
{
    unpack_xz(*vertex,x,z);
}

ICF const Fvector ILevelGraph::vertex_position(const ILevelGraph::CPosition &source_position) const
{
    if (m_row_length == 0)
        return {};
    Fvector dest_position;
    unpack_xz(source_position,dest_position.x,dest_position.z);
    dest_position.y = (float(source_position.y())/65535)*header().factor_y() + header().box().min.y;
    return (dest_position);
}

ICF const Fvector &ILevelGraph::vertex_position(Fvector &dest_position, const ILevelGraph::CPosition &source_position) const
{
    return (dest_position = vertex_position(source_position));
}

IC const ILevelGraph::CPosition &ILevelGraph::vertex_position(ILevelGraph::CPosition &dest_position, const Fvector &source_position) const
{
    // Entities can legitimately leave the AI-map box (walked off the edge, a
    // physics shove, an off-box spawn): clamp into the box instead of asserting.
    // Out-of-bounds is a runtime condition, not a programming error.
    const int maxRow = m_row_length != 0 ? int(m_row_length) - 1 : 0;
    const int maxCol = m_column_length != 0 ? int(m_column_length) - 1 : 0;
    const int px0 = iFloor((source_position.x - header().box().min.x)/header().cell_size() + .5f);
    const int pz0 = iFloor((source_position.z - header().box().min.z)/header().cell_size() + .5f);
    int px = px0;
    int pz = pz0;
    clamp(px, 0, maxCol);
    clamp(pz, 0, maxRow);
    if ((px != px0 || pz != pz0) && OutOfBoxLogCount++ == 0)
    {
        Msg("~ [level_graph] position outside AI-map bounds clamped to the nearest node (%.1f %.1f %.1f)",
            source_position.x, source_position.y, source_position.z);
    }
    int pxz = px * int(m_row_length) + pz;
    int py = iFloor(65535.f*(source_position.y - header().box().min.y)/header().factor_y() + EPS_S);
    dest_position.xz(u32(pxz));
    clamp(py,0,65535);
    dest_position.y(u16(py));
    return (dest_position);
}

IC const Fvector ILevelGraph::vertex_position(u32 vertex_id) const
{
    if (!valid_vertex_id(vertex_id))
        return {};
    return vertex_position(vertex(vertex_id));
}

IC const Fvector ILevelGraph::vertex_position(const ILevelGraph::CVertex &vertex) const
{
    if (!has_nodes())
        return {};
    Fvector position;
    vertex_position(position, vertex.position());
    return (position);
}

IC const Fvector ILevelGraph::vertex_position(const ILevelGraph::CVertex *vertex) const
{
    if (vertex == nullptr || !has_nodes())
        return {};
    return (vertex_position(*vertex));
}

IC const ILevelGraph::CPosition ILevelGraph::vertex_position(const Fvector &position) const
{
    ILevelGraph::CPosition _vertex_position;
    return (vertex_position(_vertex_position,position));
}

IC bool ILevelGraph::inside(const ILevelGraph::CVertex &vertex, const ILevelGraph::CPosition &vertex_position) const
{
    return (vertex_position.xz() == vertex.position().xz());
}

IC bool ILevelGraph::inside(const ILevelGraph::CVertex &vertex, const Fvector &position) const
{
    if (!valid_vertex_position(position))
        return (false);
    return (inside(vertex,vertex_position(position)));
}

IC bool ILevelGraph::inside(const CVertex *vertex, const ILevelGraph::CPosition &vertex_position) const
{
    return (inside(*vertex,vertex_position));
}

IC bool ILevelGraph::inside(const CVertex *vertex, const Fvector &position) const
{
    return (inside(*vertex,position));
}

IC bool ILevelGraph::inside(const u32 vertex_id, const ILevelGraph::CPosition &vertex_position) const
{
    return valid_vertex_id(vertex_id) && inside(vertex(vertex_id),vertex_position);
}

IC bool ILevelGraph::inside(const u32 vertex_id, const Fvector &position) const
{
    return valid_vertex_id(vertex_id) && inside(vertex(vertex_id),position);
}

IC bool ILevelGraph::inside(const ILevelGraph::CVertex &vertex, const ILevelGraph::CPosition &_vertex_position, const float epsilon) const
{
    return (inside(vertex,_vertex_position) && (std::abs(vertex_position(vertex).y - vertex_position(_vertex_position).y) <= epsilon));
}

IC bool ILevelGraph::inside(const ILevelGraph::CVertex &vertex, const Fvector &position, const float epsilon) const
{
    if (!valid_vertex_position(position))
        return (false);
    return (inside(vertex,vertex_position(position),epsilon));
}

IC bool ILevelGraph::inside(const CVertex *vertex, const ILevelGraph::CPosition &vertex_position, const float epsilon) const
{
    return (inside(*vertex,vertex_position,epsilon));
}

IC bool ILevelGraph::inside(const CVertex *vertex, const Fvector &position, const float epsilon) const
{
    return (inside(*vertex,position,epsilon));
}

IC bool ILevelGraph::inside(const u32 vertex_id, const ILevelGraph::CPosition &vertex_position, const float epsilon) const
{
    return valid_vertex_id(vertex_id) && inside(vertex(vertex_id),vertex_position,epsilon);
}

IC bool ILevelGraph::inside(const u32 vertex_id, const Fvector &position, const float epsilon) const
{
    return valid_vertex_id(vertex_id) && inside(vertex(vertex_id),position,epsilon);
}

IC bool ILevelGraph::inside(const u32 vertex_id, const Fvector2 &position) const
{
    int pxz = iFloor(((position.x - header().box().min.x)/header().cell_size() + .5f))*m_row_length + iFloor((position.y - header().box().min.z)/header().cell_size() + .5f);
    if (pxz < 0 || pxz >= int(MAX_AI_NODES))
        return false;

    if (!valid_vertex_id(vertex_id))
    {
        Msg("! Invalid vertex id %u at pos xz[%.3f %.3f]", vertex_id, position.x, position.y);
        return false;
    }

    bool b = vertex(vertex_id)->position().xz() == u32(pxz);
    return (b);
}

IC float ILevelGraph::vertex_plane_y(const ILevelGraph::CVertex &vertex, const float X, const float Z) const
{
    Fvector DUP, normal, v, v1, P;
    Fplane PL;

    DUP.set(0,1,0);
    pvDecompress(normal,vertex.plane());
    vertex_position(P,vertex.position());
    PL.build(P,normal);
    v.set(X,P.y,Z);
    PL.intersectRayPoint(v,DUP,v1);
    return (v1.y);
}

IC float ILevelGraph::vertex_plane_y(const ILevelGraph::CVertex &vertex) const
{
    float x,z;
    unpack_xz(vertex,x,z);
    return (vertex_plane_y(vertex,x,z));
}

IC float ILevelGraph::vertex_plane_y(const ILevelGraph::CVertex *vertex, const float X, const float Z) const
{
    return (vertex_plane_y(*vertex,X,Z));
}

IC float ILevelGraph::vertex_plane_y(const ILevelGraph::CVertex *vertex) const
{
    return (vertex_plane_y(*vertex));
}

IC float ILevelGraph::vertex_plane_y(const u32 vertex_id, const float X, const float Z) const
{
    return (vertex_plane_y(vertex(vertex_id),X,Z));
}

IC float ILevelGraph::vertex_plane_y(const u32 vertex_id) const
{
    return (vertex_plane_y(vertex(vertex_id)));
}

ICF u32 ILevelGraph::CHeader::version() const
{
    return (hdrNODES::version);
}

ICF u32 ILevelGraph::CHeader::vertex_count() const
{
    return (count);
}

ICF float ILevelGraph::CHeader::cell_size() const
{
    return (size);
}

ICF float ILevelGraph::CHeader::factor_y() const
{
    return (size_y);
}

ICF const Fbox &ILevelGraph::CHeader::box() const
{
    return (aabb);
}

ICF const xrGUID &ILevelGraph::CHeader::guid() const
{
    return (hdrNODES::guid);
}

ICF u32 ILevelGraph::CVertex::link(int index) const
{
    return (UncompressedNode.link(u8(index)));
}

ICF u16 ILevelGraph::CVertex::high_cover(u8 index) const
{
    return (UncompressedNode.high.cover(index));
}

ICF u16 ILevelGraph::CVertex::low_cover(u8 index) const
{
    return (UncompressedNode.low.cover(index));
}

ICF u16 ILevelGraph::CVertex::plane() const
{
    return (UncompressedNode.plane);
}

ICF const ILevelGraph::CPosition &ILevelGraph::CVertex::position() const
{
    return (UncompressedNode.p);
}

ICF bool ILevelGraph::CVertex::operator<(const CVertex& vertex) const
{
    return (position().xz() < vertex.position().xz());
}

ICF bool ILevelGraph::CVertex::operator>(const CVertex& vertex) const
{
    return (position().xz() > vertex.position().xz());
}

ICF bool ILevelGraph::CVertex::operator==(const CVertex& vertex) const
{
    return (position().xz() == vertex.position().xz());
}

IC const GameGraph::_LEVEL_ID &ILevelGraph::level_id() const
{
    return (m_level_id);
}

IC void ILevelGraph::level_id(const GameGraph::_LEVEL_ID &level_id)
{
    m_level_id = level_id;
}

IC void ILevelGraph::begin(const CVertex &vertex, const_iterator &begin, const_iterator &end) const
{
    begin = 0;
    end = 4;
}

IC void ILevelGraph::begin(const CVertex *_vertex, const_iterator &_begin, const_iterator &end) const
{
    begin(*_vertex,_begin,end);
}

IC void ILevelGraph::begin(const u32 vertex_id, const_iterator &_begin, const_iterator &end) const
{
    begin(vertex(vertex_id),_begin,end);
}

IC u32 ILevelGraph::value(const CVertex &vertex, const_iterator &i) const
{
    return (vertex.link(i));
}

IC u32 ILevelGraph::value(const CVertex *vertex, const_iterator &i) const
{
    return (value(*vertex,i));
}

IC u32 ILevelGraph::value(const u32 vertex_id, const_iterator &i) const
{
    return (value(vertex(vertex_id),i));
}

IC bool ILevelGraph::is_accessible(const u32 vertex_id) const
{
    return IsEditorNodeEnabled(vertex_id) && vertex_id < m_access_mask.size() && m_access_mask[vertex_id];
}

IC void ILevelGraph::set_invalid_vertex(u32 &vertex_id, CVertex **vertex) const
{
    vertex_id = u32(-1);
    VERIFY(!valid_vertex_id(vertex_id));
    if (vertex)
        *vertex = NULL;
}

IC const u32 ILevelGraph::vertex_id(const ILevelGraph::CVertex *vertex) const
{
    if (m_nodes == nullptr || vertex == nullptr)
        return u32(-1);
    VERIFY(valid_vertex_id(u32(vertex - m_nodes)));
    return (u32(vertex - m_nodes));
}

IC Fvector ILevelGraph::v3d(const Fvector2 &vector2d) const
{
    return (Fvector().set(vector2d.x,0.f,vector2d.y));
}

IC Fvector2 ILevelGraph::v2d(const Fvector &vector3d) const
{
    return (Fvector2().set(vector3d.x,vector3d.z));
}

template <bool bAssignY, typename T>
IC bool ILevelGraph::create_straight_path(u32 start_vertex_id, const Fvector2 &start_point, const Fvector2 &finish_point, xr_vector<T> &tpaOutputPoints, const T &example, bool bAddFirstPoint, bool bClearPath) const
{
    if (!has_nodes())
        return false;
    if (!valid_vertex_position(v3d(finish_point)))
        return (false);

    u32 cur_vertex_id = start_vertex_id, prev_vertex_id = start_vertex_id;
    Fbox2 box;
    Fvector2 identity, start, dest, dir;
    T path_node = example;

    identity.x = identity.y = header().cell_size()/2.f;
    start = start_point;
    dest = finish_point;
    dir.sub(dest,start);
    u32 dest_xz = vertex_position(v3d(dest)).xz();
    Fvector2 temp;
    Fvector pos3d;
    unpack_xz(vertex(start_vertex_id),temp.x,temp.y);

    if (bClearPath)
        tpaOutputPoints.clear();

    if (bAddFirstPoint) {
        pos3d = v3d(start_point);
        if (bAssignY)
            pos3d.y = vertex_plane_y(start_vertex_id,start_point.x,start_point.y);
        path_node.set_position(pos3d);
        path_node.set_vertex_id(start_vertex_id);
        tpaOutputPoints.push_back(path_node);
    }

    if (vertex(start_vertex_id)->position().xz() == dest_xz) {
        Fvector tIntersectPoint = v3d(dest);
        if (bAssignY)
            tIntersectPoint.y = vertex_plane_y(vertex(cur_vertex_id),tIntersectPoint.x,tIntersectPoint.z);
        path_node.set_position(tIntersectPoint);
        path_node.set_vertex_id(start_vertex_id);
        tpaOutputPoints.push_back(path_node);
        return (true);
    }


    float cur_sqr = _sqr(temp.x - dest.x) + _sqr(temp.y - dest.y);
    for (;;) {
        const_iterator I,E;
        begin(cur_vertex_id,I,E);
        bool found = false;
        for (; I != E; ++I) {
            u32 next_vertex_id = value(cur_vertex_id,I);
            if ((next_vertex_id == prev_vertex_id) || !valid_vertex_id(next_vertex_id))
                continue;
            CVertex *v = vertex(next_vertex_id);
            unpack_xz(v,temp.x,temp.y);
            box.min = box.max = temp;
            box.grow(identity);
            if (box.pick_exact(start,dir)) {
                Fvector2 temp;
                temp.add(box.min,box.max);
                temp.mul(.5f);
                float dist = _sqr(temp.x - dest.x) + _sqr(temp.y - dest.y);
                if ((dist > cur_sqr) && (dest_xz != v->position().xz()))
                    continue;

                if (!is_accessible(next_vertex_id))
                    return (false);

                cur_sqr = dist;

                Fvector2 next1, next2;
#ifdef DEBUG
                next1 = next2 = Fvector2().set(0.f,0.f);
#endif
                Fvector tIntersectPoint;

                switch (I) {
                    case 0 : {
                        next1 = box.max;
                        next2.set(box.max.x,box.min.y);
                        break;
                    }
                    case 1 : {
                        next1 = box.min;
                        next2.set(box.max.x,box.min.y);
                        break;
                    }
                    case 2 : {
                        next1 = box.min;
                        next2.set(box.min.x,box.max.y);
                        break;
                    }
                    case 3 : {
                        next1 = box.max;
                        next2.set(box.min.x,box.max.y);
                        break;
                    }
                    default : NODEFAULT;
                }
#ifdef DEBUG
                VERIFY(_valid(next1));
                VERIFY(_valid(next2));
                u32 dwIntersect =
#endif
                    intersect_no_check(start_point.x,start_point.y,finish_point.x,finish_point.y,next1.x,next1.y,next2.x,next2.y,&tIntersectPoint.x,&tIntersectPoint.z);
#ifdef DEBUG
                VERIFY(dwIntersect);
                VERIFY(_valid(tIntersectPoint.x));
                VERIFY(_valid(tIntersectPoint.z));
#endif

                clamp(tIntersectPoint.x,std::min(next1.x,next2.x),std::max(next1.x,next2.x));
                clamp(tIntersectPoint.z,std::min(next1.y,next2.y),std::max(next1.y,next2.y));
                if (bAssignY)
                    tIntersectPoint.y = vertex_plane_y(vertex(cur_vertex_id),tIntersectPoint.x,tIntersectPoint.z);
                path_node.set_position(tIntersectPoint);
                path_node.set_vertex_id(next_vertex_id);
                tpaOutputPoints.push_back(path_node);

                if (dest_xz == v->position().xz())
                {
                    tIntersectPoint = v3d(dest);
                    if (bAssignY)
                    {
                        tIntersectPoint.y = vertex_plane_y(vertex(cur_vertex_id),tIntersectPoint.x,tIntersectPoint.z);
                    }

                    path_node.set_position(tIntersectPoint);
                    path_node.set_vertex_id(next_vertex_id);
                    tpaOutputPoints.push_back(path_node);
                    return true;
                }
                found = true;
                prev_vertex_id = cur_vertex_id;
                cur_vertex_id = next_vertex_id;
#ifdef DEBUG
                if (tpaOutputPoints.size() > 100000) {
                    Msg(
                        "ILevelGraph::create_straight_path : Loop became infinite (%d,[%f][%f][%f],[%f][%f][%f])",
                        start_vertex_id,
                        VPUSH(v3d(start_point)),
                        VPUSH(v3d(finish_point))
                    );
                    xrLogger::FlushLog();
                    R_ASSERT2(false,"Loop became infinite :-( call Dima and SAVE YOUR LOG!");
                }
#endif
                break;
            }
        }
        if (!found)
            return (false);
    }
}

template<typename T>
IC void ILevelGraph::assign_y_values(xr_vector<T> &path)
{
    Fvector DUP = {0,1,0}, normal, v1, P = {0,0,0};
    Fplane PL;
    const CVertex *_vertex;
    u32 prev_id = u32(-1);

    auto I = path.begin();
    auto E = path.end();
    for (; I != E; ++I) {
        if (prev_id != (*I).get_vertex_id()) {
            _vertex = vertex((*I).get_vertex_id());
            pvDecompress(normal,_vertex->plane());
            vertex_position(P,_vertex->position());
            PL.build(P,normal);
            prev_id = (*I).get_vertex_id();
        }
        (*I).get_position().y = P.y;
        PL.intersectRayPoint((*I).get_position(),DUP,v1);
        (*I).get_position().y = v1.y;
    }
}

IC u32 ILevelGraph::row_length() const
{
    return (m_row_length);
}

IC bool ILevelGraph::valid_vertex_position(const Fvector &position) const
{
    if ((position.x < header().box().min.x - header().cell_size()*.5f) || (position.x > header().box().max.x + header().cell_size()*.5f) || (position.z < header().box().min.z - header().cell_size()*.5f) || (position.z > header().box().max.z + header().cell_size()*.5f))
        return (false);

    if (!(iFloor((position.z - header().box().min.z)/header().cell_size() + .5f) < (int)m_row_length))
        return (false);

    if (!(iFloor((position.x - header().box().min.x)/header().cell_size() + .5f) < (int)m_column_length))
        return (false);

    return ((vertex_position(position).xz() < MAX_AI_NODES));
}


IC void ILevelGraph::set_mask(const xr_vector<u32> &mask)
{
    xr_vector<u32>::const_iterator I = mask.begin();
    xr_vector<u32>::const_iterator E = mask.end();
    for (; I != E; ++I)
        set_mask(*I);
}

IC void ILevelGraph::set_mask_no_check(const xr_vector<u32> &mask)
{
    xr_vector<u32>::const_iterator I = mask.begin();
    xr_vector<u32>::const_iterator E = mask.end();
    for (; I != E; ++I)
        set_mask_no_check(*I);
}

IC void ILevelGraph::clear_mask(const xr_vector<u32> &mask)
{
    xr_vector<u32>::const_iterator I = mask.begin();
    xr_vector<u32>::const_iterator E = mask.end();
    for (; I != E; ++I)
        clear_mask(*I);
}

IC void ILevelGraph::clear_mask_no_check(const xr_vector<u32> &mask)
{
    xr_vector<u32>::const_iterator I = mask.begin();
    xr_vector<u32>::const_iterator E = mask.end();
    for (; I != E; ++I)
        clear_mask_no_check(*I);
}

IC void ILevelGraph::set_mask(u32 vertex_id)
{
    VERIFY(m_access_mask[vertex_id]);
    set_mask_no_check(vertex_id);
}

IC void ILevelGraph::set_mask_no_check(u32 vertex_id)
{
    m_access_mask[vertex_id] = false;
}

IC void ILevelGraph::clear_mask(u32 vertex_id)
{
    VERIFY(!m_access_mask[vertex_id]);
    clear_mask_no_check(vertex_id);
}

IC void ILevelGraph::clear_mask_no_check(u32 vertex_id)
{
    m_access_mask[vertex_id] = true;
}

template<typename P>
IC void ILevelGraph::iterate_vertices(const Fvector &min_position, const Fvector &max_position, const P &predicate) const
{
    if (!SearchNodes.empty())
    {
        auto Begin = SearchNodes.begin();
        auto End = SearchNodes.end();
        if (valid_vertex_position(min_position))
        {
            Begin = std::lower_bound(Begin, End, vertex_position(min_position).xz(), &vertex::predicate2);
        }
        if (valid_vertex_position(max_position))
        {
            End = std::upper_bound(Begin, End, vertex_position(max_position).xz(), &vertex::predicate);
            if (End != SearchNodes.end())
            {
                ++End;
            }
        }
        for (auto I = Begin; I != End; ++I)
        {
            const u32 ID = SearchNodeIDs[u32(I - SearchNodes.begin())];
            if (IsEditorNodeEnabled(ID))
            {
                predicate(m_nodes[ID]);
            }
        }
        return;
    }
    CVertex *I, *E;

    if (valid_vertex_position(min_position))
        I = std::lower_bound(m_nodes,m_nodes + header().vertex_count(),vertex_position(min_position).xz(),&vertex::predicate2);
    else
        I = m_nodes;

    if (valid_vertex_position(max_position)) {
        E = std::upper_bound(m_nodes,m_nodes + header().vertex_count(),vertex_position(max_position).xz(),&vertex::predicate);
        if (E != (m_nodes + header().vertex_count()))
            ++E;
    }
    else
        E = m_nodes + header().vertex_count();

    for (; I != E; ++I)
    {
        if (IsEditorNodeEnabled(u32(I - m_nodes)))
        {
            predicate(*I);
        }
    }
}

IC u32 ILevelGraph::max_x() const
{
    return (m_max_x);
}

IC u32 ILevelGraph::max_z() const
{
    return (m_max_z);
}

IC bool operator< (const ILevelGraph::CVertex &vertex, const u32 &vertex_xz)
{
    return (vertex.position().xz() < vertex_xz);
}

IC bool operator> (const ILevelGraph::CVertex &vertex, const u32 &vertex_xz)
{
    return (vertex.position().xz() > vertex_xz);
}

IC bool operator== (const ILevelGraph::CVertex &vertex, const u32 &vertex_xz)
{
    return (vertex.position().xz() == vertex_xz);
}

IC bool operator< (const u32 &vertex_xz, const ILevelGraph::CVertex &vertex)
{
    return (vertex_xz < vertex.position().xz());
}

IC bool operator> (const u32 &vertex_xz, const ILevelGraph::CVertex &vertex)
{
    return (vertex_xz > vertex.position().xz());
}

IC bool operator== (const u32 &vertex_xz, const ILevelGraph::CVertex &vertex)
{
    return (vertex_xz == vertex.position().xz());
}
////////////////////////////////////////////////////////////////////////////
//	Module 		: level_graph.h
//	Created 	: 02.10.2001
//  Modified 	: 11.11.2003
//	Author		: Oles Shihkovtsov, Dmitriy Iassenev
//	Description : Level graph vertex inline functions
////////////////////////////////////////////////////////////////////////////


IC float ILevelGraph::distance(const Fvector &position, const Fvector &point0, const Fvector &point1) const
{
    Fvector c, V;
    c.sub(position, point0);
    V.sub(point1, point0);

    float d = V.magnitude();

    V.div(d);
    float t = V.dotproduct(c);

    if (t <= 0.0f)
        return position.distance_to_sqr(point0);
    if (t >= d)
        return position.distance_to_sqr(point1);

    Fvector R;
    R.mad(point0,V,t);
    return (position.distance_to_sqr(R));
}

IC void ILevelGraph::project_point(const Fplane &plane, Fvector &point) const
{
    point.y -= plane.classify(point)/plane.n.y;
}

IC float ILevelGraph::distance(u32 vertex_id0, u32 vertex_id1) const
{
    return (distance(vertex(vertex_id0),vertex(vertex_id1)));
}

IC float ILevelGraph::distance(const ILevelGraph::CVertex *_node, u32 vertex_id1) const
{
    return (distance(_node,vertex(vertex_id1)));
}

IC float ILevelGraph::distance(u32 vertex_id0, const ILevelGraph::CVertex *_node) const
{
    return (distance(vertex(vertex_id0),_node));
}

IC float ILevelGraph::distance(const ILevelGraph::CVertex *node0, const ILevelGraph::CVertex *node1) const
{
    return (vertex_position(node0).distance_to(vertex_position(node1)));
}

IC float ILevelGraph::distance(const Fvector &position, const u32 vertex_id) const
{
    return (distance(position,vertex(vertex_id)));
}

IC float ILevelGraph::distance(const u32 vertex_id, const Fvector &position) const
{
    return (distance(position,vertex_id));
}

IC float ILevelGraph::distance(const u32 vertex_id, const CPosition &position) const
{
    return (distance(vertex_position(position),vertex_id));
}

IC float ILevelGraph::distance(const CPosition &position, const u32 vertex_id) const
{
    return (distance(vertex_position(position),vertex_id));
}

IC ILevelGraph::ELineIntersections ILevelGraph::intersect(
                       float x1, float y1, /* First line segment */
                       float x2, float y2,
                       float x3, float y3, /* Second line segment */
                       float x4, float y4,
                       float *x, float *y /* Output value: point of intersection */
        ) const
{
    float a1, a2, b1, b2, c1, c2; /* Coefficients of line eqns. */
    float r1, r2, r3, r4; /* 'Sign' values */
    float denom, num; /* Intermediate values */

    /* Compute a1, b1, c1, where line joining points 1 and 2
    * is "a1 x  +  b1 y  +  c1  =  0".
    */

    a1 = y2 - y1;
    b1 = x1 - x2;
    c1 = x2 * y1 - x1 * y2;

    /* Compute r3 and r4.
    */

    r3 = a1 * x3 + b1 * y3 + c1;
    r4 = a1 * x4 + b1 * y4 + c1;

    /* Check signs of r3 and r4.  If both point 3 and point 4 lie on
    * same side of line 1, the line segments do not intersect.
    */

    if ((r3*r4 > EPS) && !fis_zero(r3,EPS_L) && !fis_zero(r4,EPS_L)) return (LevelGraph::eLineIntersectionNone);

    /* Compute a2, b2, c2 */

    a2 = y4 - y3;
    b2 = x3 - x4;
    c2 = x4 * y3 - x3 * y4;

    /* Compute r1 and r2 */

    r1 = a2 * x1 + b2 * y1 + c2;
    r2 = a2 * x2 + b2 * y2 + c2;

    /* Check signs of r1 and r2.  If both point 1 and point 2 lie
    * on same side of second line segment, the line segments do
    * not intersect.
    */

    if ((r1*r2 > EPS) && !fis_zero(r1,EPS_L) && !fis_zero(r2,EPS_L)) return (LevelGraph::eLineIntersectionNone);

    // Check for equality
    if (fis_zero(r1*r2) && fis_zero(r3*r4)) return LevelGraph::eLineIntersectionEqual;

    /* Line segments intersect: compute intersection point.
    */

    denom = a1 * b2 - a2 * b1;
    if (fis_zero(denom)) return (LevelGraph::eLineIntersectionCollinear);

    num = b1 * c2 - b2 * c1;
    *x = num / denom;

    num = a2 * c1 - a1 * c2;
    *y = num / denom;

    return (LevelGraph::eLineIntersectionIntersect);
} /* lines_intersect */

IC ILevelGraph::ELineIntersections ILevelGraph::intersect_no_check(
                       float x1, float y1, /* First line segment */
                       float x2, float y2,
                       float x3, float y3, /* Second line segment */
                       float x4, float y4,
                       float *x, float *y /* Output value: point of intersection */
        ) const
{
    float a1, a2, b1, b2, c1, c2; /* Coefficients of line eqns. */
    float r1, r2, r3, r4; /* 'Sign' values */
    float denom, num; /* Intermediate values */

    /* Compute a1, b1, c1, where line joining points 1 and 2
    * is "a1 x  +  b1 y  +  c1  =  0".
    */

    a1 = y2 - y1;
    b1 = x1 - x2;
    c1 = x2 * y1 - x1 * y2;

    /* Compute r3 and r4.
    */

    r3 = a1 * x3 + b1 * y3 + c1;
    r4 = a1 * x4 + b1 * y4 + c1;

    /* Check signs of r3 and r4.  If both point 3 and point 4 lie on
    * same side of line 1, the line segments do not intersect.
    */

    /* Compute a2, b2, c2 */

    a2 = y4 - y3;
    b2 = x3 - x4;
    c2 = x4 * y3 - x3 * y4;

    /* Compute r1 and r2 */

    r1 = a2 * x1 + b2 * y1 + c2;
    r2 = a2 * x2 + b2 * y2 + c2;

    /* Check signs of r1 and r2.  If both point 1 and point 2 lie
    * on same side of second line segment, the line segments do
    * not intersect.
    */

    // Check for equality
    if (fis_zero(r1*r2) && fis_zero(r3*r4)) {
        *x = x4;
        *y = y4;
        return (LevelGraph::eLineIntersectionEqual);
    }

    /* Line segments intersect: compute intersection point.
    */

    denom = a1 * b2 - a2 * b1;
    if (fis_zero(denom)) {
        *x = x4;
        *y = y4;
        return (LevelGraph::eLineIntersectionEqual);
    }

    num = b1 * c2 - b2 * c1;
    *x = num / denom;

    num = a2 * c1 - a1 * c2;
    *y = num / denom;

    return (LevelGraph::eLineIntersectionIntersect);
} /* lines_intersect */

IC bool ILevelGraph::similar(const Fvector &tPoint0, const Fvector &tPoint1) const
{
    return((std::abs(tPoint0.x - tPoint1.x) < EPS_L) && (std::abs(tPoint0.z - tPoint1.z) < EPS_L));
}

IC bool ILevelGraph::inside(const Fvector &tPoint, const ILevelGraph::SContour &tContour) const
{
    return((tContour.v1.x - EPS_L <= tPoint.x) && (tContour.v1.z - EPS_L <= tPoint.z) && (tContour.v3.x + EPS_L >= tPoint.x) && (tContour.v3.z + EPS_L >= tPoint.z));
}

IC void ILevelGraph::intersect(SSegment &tSegment, const SContour &tContour0, const SContour &tContour1) const
{
    bool bFound = false;

    if (inside(tContour0.v1,tContour1)) {
        tSegment.v1 = tContour0.v1;
        bFound = true;
    }

    if (inside(tContour0.v2,tContour1)) {
        if (!bFound) {
            tSegment.v1 = tContour0.v2;
            bFound = true;
        }
        else {
            tSegment.v2 = tContour0.v2;
            return;
        }
    }
    if (inside(tContour0.v3,tContour1)) {
        if (!bFound) {
            tSegment.v1 = tContour0.v3;
            bFound = true;
        }
        else {
            tSegment.v2 = tContour0.v3;
            return;
        }
    }
    if (inside(tContour0.v4,tContour1)) {
        if (!bFound) {
            tSegment.v1 = tContour0.v4;
            bFound = true;
        }
        else {
            tSegment.v2 = tContour0.v4;
            return;
        }
    }
    if (bFound) {
        if (inside(tContour1.v1,tContour0) && (!(similar(tSegment.v1,tContour1.v1)))) {
            tSegment.v2 = tContour1.v1;
            return;
        }
        if (inside(tContour1.v2,tContour0) && (!(similar(tSegment.v1,tContour1.v2)))) {
            tSegment.v2 = tContour1.v2;
            return;
        }
        if (inside(tContour1.v3,tContour0) && (!(similar(tSegment.v1,tContour1.v3)))) {
            tSegment.v2 = tContour1.v3;
            return;
        }
        if (inside(tContour1.v4,tContour0) && (!(similar(tSegment.v1,tContour1.v4)))) {
            tSegment.v2 = tContour1.v4;
            return;
        }
    }
    else {
        if (inside(tContour1.v1,tContour0)) {
            tSegment.v1 = tContour1.v1;
            bFound = true;
        }
        if (inside(tContour1.v2,tContour0)) {
            if (!bFound) {
                tSegment.v1 = tContour1.v2;
                bFound = true;
            }
            else {
                tSegment.v2 = tContour1.v2;
                return;
            }
        }
        if (inside(tContour1.v3,tContour0)) {
            if (!bFound) {
                tSegment.v1 = tContour1.v3;
                bFound = true;
            }
            else {
                tSegment.v2 = tContour1.v3;
                return;
            }
        }
        if (inside(tContour1.v4,tContour0)) {
            if (!bFound) {
                tSegment.v1 = tContour1.v4;
                bFound = true;
            }
            else {
                tSegment.v2 = tContour1.v4;
                return;
            }
        }
    }

    if (bFound) {
        tSegment.v2 = tSegment.v1;
        Log("! AI_PathNodes: segment has null length");
    }
    else
        Log("! AI_PathNodes: Can't find intersection segment");
}

IC float ILevelGraph::nearest(Fvector& Dest, const Fvector& P, const Fvector& A, const Fvector& B) const
{
    // Determine t (the length of the xr_vector from ‘a’ to ‘p’)
    Fvector c; c.sub(P,A);
    Fvector V; V.sub(B,A);

    float d = V.magnitude();

    V.div(d);
    float t = V.dotproduct(c);

    // Check to see if ‘t’ is beyond the extents of the line segment
    if (t <= 0.0f) { Dest.set(A); return P.distance_to_sqr(Dest); }
    if (t >= d) { Dest.set(B); return P.distance_to_sqr(Dest); }

    // Return the point between ‘a’ and ‘b’
    // set length of V to t. V is normalized so this is easy
    Dest.mad(A,V,t);
    return P.distance_to_sqr(Dest);
}

IC void ILevelGraph::contour(ILevelGraph::SContour &_contour, u32 vertex_id) const
{
    contour(_contour,vertex(vertex_id));
}

IC void ILevelGraph::contour(ILevelGraph::SContour &_contour, const ILevelGraph::CVertex *vertex) const
{
    Fvector vertex_position = this->vertex_position(vertex->UncompressedNode.p);

    // decompress plane
    Fplane plane;
    pvDecompress(plane.n,vertex->plane());
    plane.d = - plane.n.dotproduct(vertex_position);

    // create vertices
    float st = header().cell_size()/2;

    _contour.v1.set(vertex_position.x - st, vertex_position.y, vertex_position.z-st);
    _contour.v2.set(vertex_position.x + st, vertex_position.y, vertex_position.z-st);
    _contour.v3.set(vertex_position.x + st, vertex_position.y, vertex_position.z+st);
    _contour.v4.set(vertex_position.x - st, vertex_position.y, vertex_position.z+st);

    project_point(plane,_contour.v1); // minX,minZ
    project_point(plane,_contour.v2); // maxX,minZ
    project_point(plane,_contour.v3); // maxX,maxZ
    project_point(plane,_contour.v4); // minX,maxZ
}

IC float ILevelGraph::nearest(Fvector &destination, const Fvector &position, const ILevelGraph::SContour &contour) const
{
    // calculate minimal distance
    Fvector T;
    float best,dist;

    best = nearest(destination,position,contour.v1,contour.v2);

    dist = nearest(T,position,contour.v2,contour.v3);
    if (dist<best) {
        best = dist;
        destination.set(T);
    }

    dist = nearest(T,position,contour.v3,contour.v4);
    if (dist<best) {
        best = dist;
        destination.set(T);
    }

    dist = nearest(T,position,contour.v4,contour.v1);
    if (dist<best) {
        best = dist;
        destination.set(T);
    }

    return (best);
}

const float corner_r = 0.05f;

IC bool ILevelGraph::intersect(Fvector& dst, const Fvector& v1, const Fvector& v2, const Fvector& v3, const Fvector& v4) const
{
    // corner check (v4 - end, v1-v2 - segm)
    if (v4.similar(v1,corner_r)) {
        dst.set(v1);
        return (true);
    }

    if (v4.similar(v2,corner_r)){
        dst.set(v2);
        return (true);
    }

    if (v3.similar(v1,corner_r)){
        dst.set(v1);
        return (true);
    }

    if (v3.similar(v2,corner_r)){
        dst.set(v2);
        return (true);
    }

    // projected intersection
    Fvector T;
    if (LevelGraph::eLineIntersectionIntersect !=
        intersect(v1.x,v1.z,v2.x,v2.z,v3.x,v3.z,v4.x,v4.z,&T.x,&T.z))
        return (false);

    // unproject into 3D
    float lx = (v2.x-v1.x);
    float lz = (v2.z-v1.z);
    float bary1 = (T.x-v1.x)/lx;
    float bary2 = (T.z-v1.z)/lz;

    if (fis_zero(lx,EPS_L))
        bary1 = bary2;

    if (fis_zero(lz,EPS_L))
        bary2 = bary1;

    float bary = (bary1+bary2)/2;
    dst.x = T.x;
    dst.y = v1.y + bary*(v2.y-v1.y);
    dst.z = T.z;

    return (true);
}

IC float ILevelGraph::square(float a1, float b1, float fAlpha) const
{
    float a = 2*(b1 - a1)/PI, b = a1;
    return(fAlpha*fAlpha*fAlpha*a*a/6 + fAlpha*fAlpha*a*b/2 + fAlpha*b*b/2);
}

#define NORMALIZE_NODE_COVER_HIGH(a,b) (float(a->high_cover(b))/15.f)
#define NORMALIZE_NODE_COVER_LOW(a,b)  (float(a->low_cover(b))/15.f)

IC float ILevelGraph::compute_square(float fAngle, float fAngleOfView, float b1, float b0, float b3, float b2) const
{
    fAngle = angle_normalize(fAngle - 0*PI_DIV_2);

    if (fAngle < PI_DIV_2)
        ;
    else
        if (fAngle < PI) {
            fAngle -= PI_DIV_2;
            b3 = b0;
            b0 = b1;
            b1 = b2;
        }
        else
            if (fAngle < 3*PI_DIV_2) {
                fAngle -= PI;
                b0 = b2;
                float bx = b1;
                b1 = b3;
                b3 = bx;
            }
            else {
                fAngle -= 3*PI_DIV_2;
                b1 = b0;
                b0 = b3;
                b3 = b2;
            }

    float fSquare;

    if (fAngle + fAngleOfView >= PI_DIV_2) {
        fSquare = square(b1,b2,fAngleOfView + fAngle - PI_DIV_2);
        if (fAngle - fAngleOfView < 0) {
            fSquare += square(b0,b1);
            fSquare += square(b0,b3,fAngleOfView - fAngle);
        }
        else
            fSquare += square(b1,b0,PI_DIV_2 - (fAngle - fAngleOfView));
    }
    else {
        fSquare = square(b0,b1,fAngle + fAngleOfView);
        if (fAngle - fAngleOfView < 0)
            fSquare += square(b0,b3,fAngleOfView - fAngle);
        else
            fSquare -= square(b0,b1,fAngle - fAngleOfView);
    }

    return (fSquare);
}

IC float ILevelGraph::compute_high_square(float fAngle, float fAngleOfView, const ILevelGraph::CVertex *vertex) const
{
    return(
        compute_square(
            fAngle,
            fAngleOfView,
            NORMALIZE_NODE_COVER_HIGH(vertex,0),
            NORMALIZE_NODE_COVER_HIGH(vertex,1),
            NORMALIZE_NODE_COVER_HIGH(vertex,2),
            NORMALIZE_NODE_COVER_HIGH(vertex,3)
        )
    );
}

IC float ILevelGraph::compute_low_square(float fAngle, float fAngleOfView, const ILevelGraph::CVertex *vertex) const
{
    return(
        compute_square(
            fAngle,
            fAngleOfView,
            NORMALIZE_NODE_COVER_LOW(vertex,0),
            NORMALIZE_NODE_COVER_LOW(vertex,1),
            NORMALIZE_NODE_COVER_LOW(vertex,2),
            NORMALIZE_NODE_COVER_LOW(vertex,3)
        )
    );
}

IC float ILevelGraph::compute_high_square(float fAngle, float fAngleOfView, u32 dwNodeID) const
{
    return(compute_high_square(fAngle, fAngleOfView,vertex(dwNodeID)));
}

IC float ILevelGraph::compute_low_square(float fAngle, float fAngleOfView, u32 dwNodeID) const
{
    return(compute_low_square(fAngle, fAngleOfView,vertex(dwNodeID)));
}

IC float ILevelGraph::vertex_high_cover(const ILevelGraph::CVertex *vertex) const
{
    float _cover = 0.f;
    _cover += square(NORMALIZE_NODE_COVER_HIGH(vertex,0),NORMALIZE_NODE_COVER_HIGH(vertex,1));
    _cover += square(NORMALIZE_NODE_COVER_HIGH(vertex,1),NORMALIZE_NODE_COVER_HIGH(vertex,2));
    _cover += square(NORMALIZE_NODE_COVER_HIGH(vertex,2),NORMALIZE_NODE_COVER_HIGH(vertex,3));
    _cover += square(NORMALIZE_NODE_COVER_HIGH(vertex,3),NORMALIZE_NODE_COVER_HIGH(vertex,0));
    return (_cover);
}

IC float ILevelGraph::vertex_low_cover(const ILevelGraph::CVertex *vertex) const
{
    float _cover = 0.f;
    _cover += square(NORMALIZE_NODE_COVER_LOW(vertex,0),NORMALIZE_NODE_COVER_LOW(vertex,1));
    _cover += square(NORMALIZE_NODE_COVER_LOW(vertex,1),NORMALIZE_NODE_COVER_LOW(vertex,2));
    _cover += square(NORMALIZE_NODE_COVER_LOW(vertex,2),NORMALIZE_NODE_COVER_LOW(vertex,3));
    _cover += square(NORMALIZE_NODE_COVER_LOW(vertex,3),NORMALIZE_NODE_COVER_LOW(vertex,0));
    return (_cover);
}

IC float ILevelGraph::vertex_high_cover(const u32 vertex_id) const
{
    return (vertex_high_cover(vertex(vertex_id)));
}

IC float ILevelGraph::vertex_low_cover(const u32 vertex_id) const
{
    return (vertex_low_cover(vertex(vertex_id)));
}

IC float ILevelGraph::high_cover_in_direction(float angle, const ILevelGraph::CVertex *vertex) const
{
    return (
        cover_in_direction(
            angle,
            NORMALIZE_NODE_COVER_HIGH(vertex,0),
            NORMALIZE_NODE_COVER_HIGH(vertex,1),
            NORMALIZE_NODE_COVER_HIGH(vertex,2),
            NORMALIZE_NODE_COVER_HIGH(vertex,3)
        )
    );
}

IC float ILevelGraph::low_cover_in_direction(float angle, const ILevelGraph::CVertex *vertex) const
{
    return (
        cover_in_direction(
            angle,
            NORMALIZE_NODE_COVER_LOW(vertex,0),
            NORMALIZE_NODE_COVER_LOW(vertex,1),
            NORMALIZE_NODE_COVER_LOW(vertex,2),
            NORMALIZE_NODE_COVER_LOW(vertex,3)
        )
    );
}

#undef NORMALIZE_NODE_COVER_HIGH
#undef NORMALIZE_NODE_COVER_LOW

IC float ILevelGraph::high_cover_in_direction(float angle, u32 vertex_id) const
{
    return (high_cover_in_direction(angle, vertex(vertex_id)));
}

IC float ILevelGraph::low_cover_in_direction(float angle, u32 vertex_id) const
{
    return (low_cover_in_direction(angle, vertex(vertex_id)));
}

IC u32 ILevelGraph::check_position_in_direction(u32 start_vertex_id, const Fvector2 &start_position, const Fvector2 &finish_position) const
{
    if (!valid_vertex_id(start_vertex_id))
        return u32(-1);
    if (inside(start_vertex_id,finish_position))
        return (start_vertex_id);
    return (check_position_in_direction_slow(start_vertex_id,start_position,finish_position));
}

IC bool ILevelGraph::check_vertex_in_direction(u32 start_vertex_id, const Fvector2 &start_position, u32 finish_vertex_id) const
{
    if (start_vertex_id == finish_vertex_id)
        return (true);
    return (check_vertex_in_direction_slow(start_vertex_id,start_position,finish_vertex_id));
}

IC u32 ILevelGraph::check_position_in_direction(u32 start_vertex_id, const Fvector &start_position, const Fvector &finish_position) const
{
    return (check_position_in_direction(start_vertex_id,Fvector2().set(start_position.x,start_position.z),Fvector2().set(finish_position.x,finish_position.z)));
}

IC bool ILevelGraph::check_vertex_in_direction(u32 start_vertex_id, const Fvector &start_position, u32 finish_vertex_id) const
{
    return (check_vertex_in_direction(start_vertex_id,Fvector2().set(start_position.x,start_position.z),finish_vertex_id));
}

template <class _predicate>
float ILevelGraph::vertex_high_cover_angle(u32 vertex_id, float inc_angle, _predicate compare_predicate) const
{
    float best_angle = 0.f;
    float best_value = compute_high_square(best_angle, PI_DIV_2, vertex_id);

    for (float angle = inc_angle; angle <= PI_MUL_2; angle += inc_angle) {
        float cover = compute_high_square(angle, PI_DIV_2, vertex_id);
        if (compare_predicate(cover,best_value)) {
            best_value = cover;
            best_angle = angle;
        }
    }

    return best_angle;
}

template <class _predicate>
float ILevelGraph::vertex_low_cover_angle(u32 vertex_id, float inc_angle, _predicate compare_predicate) const
{
    float best_angle = 0.f;
    float best_value = compute_low_square(best_angle, PI_DIV_2, vertex_id);

    for (float angle = inc_angle; angle <= PI_MUL_2; angle += inc_angle) {
        float cover = compute_low_square(angle, PI_DIV_2, vertex_id);
        if (compare_predicate(cover,best_value)) {
            best_value = cover;
            best_angle = angle;
        }
    }

    return best_angle;
}
