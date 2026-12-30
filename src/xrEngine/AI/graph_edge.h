////////////////////////////////////////////////////////////////////////////
//	Module 		: CEdge.h
//	Created 	: 14.01.2004
//  Modified 	: 19.02.2005
//	Author		: Dmitriy Iassenev
//	Description : Graph edge class template
////////////////////////////////////////////////////////////////////////////

#pragma once

template <typename __edge_weight_type, typename __vertex_type>
class CEdgeBase
{
public:
    typedef __edge_weight_type _edge_weight_type;
    typedef __vertex_type _vertex_type;
    typedef _vertex_type::_vertex_id_type _vertex_id_type;

private:
    _edge_weight_type m_weight;
    _vertex_type *m_vertex;

public:
    IC CEdgeBase(const _edge_weight_type &weight, _vertex_type *vertex);
    IC const _edge_weight_type &weight() const;
    IC _vertex_type *vertex() const;
    IC const _vertex_id_type &vertex_id() const;
};

template <typename _edge_weight_type, typename _vertex_type, typename _edge_data_type>
class CEdge :
    public CEdgeBase<_edge_weight_type,_vertex_type>
{
private:
    typedef CEdgeBase<_edge_weight_type,_vertex_type> inherited;

private:
    _edge_data_type m_data;
    using _vertex_id_type = inherited::_vertex_id_type;

public:
    IC CEdge(const _edge_weight_type &weight, _vertex_type *vertex);
    IC bool operator== (const CEdge &obj) const;
    IC const _edge_data_type &data() const;
    IC _edge_data_type &data();

    IC bool operator==(const _vertex_id_type& vertex_id) const {
        return (this->vertex()->vertex_id() == vertex_id);
    }
};

template <typename _edge_weight_type, typename _vertex_type>
class CEdge<_edge_weight_type, _vertex_type, xr_empty> :
    public CEdgeBase<_edge_weight_type,_vertex_type> {
private:
    typedef CEdgeBase<_edge_weight_type,_vertex_type> inherited;
    using _vertex_id_type = inherited::_vertex_id_type;

public:
    IC CEdge(const _edge_weight_type &weight, _vertex_type *vertex);
    IC bool operator== (const CEdge &obj) const;

    IC bool operator==(const _vertex_id_type& vertex_id) const {
        return (this->vertex()->vertex_id() == vertex_id);
    }
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: graph_edge.h
//	Created 	: 14.01.2004
//  Modified 	: 19.02.2005
//	Author		: Dmitriy Iassenev
//	Description : Graph edge class template inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION template <\
    typename _edge_weight_type,\
    typename _vertex_type\
>

#define CSGraphEdge CEdgeBase<_edge_weight_type,_vertex_type>

TEMPLATE_SPECIALIZATION
IC CSGraphEdge::CEdgeBase(const _edge_weight_type &weight, _vertex_type *vertex)
{
    m_weight = weight;
    VERIFY(vertex);
    m_vertex = vertex;
}

TEMPLATE_SPECIALIZATION
IC const CSGraphEdge::_edge_weight_type &CSGraphEdge::weight() const
{
    return (m_weight);
}

TEMPLATE_SPECIALIZATION
IC typename CSGraphEdge::_vertex_type *CSGraphEdge::vertex() const
{
    return (m_vertex);
}

TEMPLATE_SPECIALIZATION
IC const typename CSGraphEdge::_vertex_id_type &CSGraphEdge::vertex_id() const
{
    return (vertex()->vertex_id());
}

#undef TEMPLATE_SPECIALIZATION
#undef CSGraphEdge

////////////////////////////////////////////////////////////////////////////
// class CEdge
////////////////////////////////////////////////////////////////////////////

#define TEMPLATE_SPECIALIZATION template <\
    typename _edge_weight_type,\
    typename _vertex_type,\
    typename _edge_data_type\
>

#define CSGraphEdge CEdge<_edge_weight_type, _vertex_type, _edge_data_type>

TEMPLATE_SPECIALIZATION
IC CSGraphEdge::CEdge(const _edge_weight_type &weight, _vertex_type *vertex) :
    inherited(weight, vertex)
{
}

TEMPLATE_SPECIALIZATION
IC bool CSGraphEdge::operator== (const CEdge &obj) const
{
    if (this->weight() != obj.weight())
        return (false);

    return (this->vertex()->vertex_id() == obj.vertex()->vertex_id());
}

TEMPLATE_SPECIALIZATION
IC const _edge_data_type &CSGraphEdge::data() const
{
    return (m_data);
}

TEMPLATE_SPECIALIZATION
IC _edge_data_type &CSGraphEdge::data()
{
    return (m_data);
}

#undef TEMPLATE_SPECIALIZATION
#undef CSGraphEdge

////////////////////////////////////////////////////////////////////////////
// class CEdge<..., xr_empty>
////////////////////////////////////////////////////////////////////////////

#define TEMPLATE_SPECIALIZATION template <\
    typename _edge_weight_type,\
    typename _vertex_type\
>

#define CSGraphEdge CEdge<_edge_weight_type, _vertex_type, xr_empty>

TEMPLATE_SPECIALIZATION
IC CSGraphEdge::CEdge(const _edge_weight_type &weight, _vertex_type *vertex) :
    inherited(weight, vertex)
{
}

TEMPLATE_SPECIALIZATION
IC bool CSGraphEdge::operator== (const CEdge &obj) const
{
    if (this->weight() != obj.weight())
        return (false);

    return (this->vertex()->vertex_id() == obj.vertex()->vertex_id());
}

#undef TEMPLATE_SPECIALIZATION
#undef CSGraphEdge
