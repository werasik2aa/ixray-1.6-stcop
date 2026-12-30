////////////////////////////////////////////////////////////////////////////
//	Module 		: vertex_path.h
//	Created 	: 21.03.2002
//  Modified 	: 02.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Vertex path class
////////////////////////////////////////////////////////////////////////////

#pragma once

template <bool bEuclidianHeuristics = true>
struct CVertexPath {

#pragma pack(push,1)
    template <template <typename _T> class T1>
    struct DataStoragePath {
        struct _vertex : public T1<_vertex> {
        };
    };
#pragma pack(pop)

    template <template <typename _T> class _vertex>
    class CDataStorage {
    public:
        typedef typename DataStoragePath<_vertex>::_vertex CGraphVertex;
        typedef typename CGraphVertex::_index_type _index_type;

    public:
        IC CDataStorage(const u32 vertex_count);
        virtual ~CDataStorage();
        IC void init();
        IC void assign_parent(CGraphVertex &neighbour, CGraphVertex *parent);
        template <typename T>
        IC void assign_parent(CGraphVertex &neighbour, CGraphVertex *parent, const T&);
        IC void update_successors(CGraphVertex &neighbour);
        IC void get_node_path(xr_vector<_index_type> &path, CGraphVertex *best);
    };
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: vertex_path.h
//	Created 	: 21.03.2002
//  Modified 	: 02.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Vertex path class inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION \
    template<bool bEuclidianHeuristics>\
    template <template <typename _T> class _vertex>


#define CVertexPathBuilder		CVertexPath<bEuclidianHeuristics>::CDataStorage<_vertex>

TEMPLATE_SPECIALIZATION
IC CVertexPathBuilder::CDataStorage(const u32 vertex_count)
{
}

TEMPLATE_SPECIALIZATION
CVertexPathBuilder::~CDataStorage()
{
}

TEMPLATE_SPECIALIZATION
IC void CVertexPathBuilder::init()
{
}

TEMPLATE_SPECIALIZATION
IC void CVertexPathBuilder::assign_parent(CGraphVertex &neighbour, CGraphVertex *parent)
{
    neighbour.back() = parent;
}

TEMPLATE_SPECIALIZATION
template <typename T>
IC void CVertexPathBuilder::assign_parent(CGraphVertex &neighbour, CGraphVertex *parent, const T&)
{
    assign_parent(neighbour,parent);
}

TEMPLATE_SPECIALIZATION
IC void CVertexPathBuilder::update_successors(CGraphVertex &tpNeighbour)
{
    NODEFAULT;
}

TEMPLATE_SPECIALIZATION
IC void CVertexPathBuilder::get_node_path(xr_vector<_index_type> &path, CGraphVertex *best)
{
    CGraphVertex *t1 = best, *t2 = best->back();
    u32 i = 1;
    for (; t2; t1 = t2, t2 = t2->back(), ++i) ;

    path.resize(i);

    t1 = best;
    path[--i] = best->index();
    t2 = t1->back();

    typename xr_vector<_index_type>::reverse_iterator I = path.rbegin();
    typename xr_vector<_index_type>::reverse_iterator E = path.rend();
    for (++I ; t2; t2 = t2->back(), ++I)
        *I = t2->index();
}

#undef TEMPLATE_SPECIALIZATION
#undef CVertexPathBuilder
