////////////////////////////////////////////////////////////////////////////
//	Module 		: abstract_location_selector.h
//	Created 	: 02.10.2001
//  Modified 	: 19.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Abstract location selector
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "restricted_object.h"

template <
    typename _Graph,
    typename _VertexEvaluator,
    typename _vertex_id_type
>
class CAbstractLocationSelector {
protected:
    bool m_failed;
    _VertexEvaluator *m_evaluator;
    _vertex_id_type m_selected_vertex_id;
    const _Graph *m_graph;
    u32 m_last_query_time;
    u32 m_query_interval;
    xr_vector<_vertex_id_type> *m_path;
    _vertex_id_type *dest_vertex_id;
    CRestrictedObject *m_restricted_object;

protected:
    IC void perform_search(const _vertex_id_type game_vertex_id);
    IC virtual void before_search(_vertex_id_type &vertex_id);
    IC virtual void after_search();

public:
    IC CAbstractLocationSelector(CRestrictedObject *object);
    IC virtual ~CAbstractLocationSelector();
    IC virtual void reinit(const _Graph *graph = 0);

    IC _vertex_id_type get_selected_vertex_id() const;

    IC void set_query_interval(const u32 query_interval);

    IC void set_evaluator(_VertexEvaluator *evaluator);

    IC bool failed() const;
    IC bool actual(const _vertex_id_type start_vertex_id, bool path_completed);
    IC bool used() const;
    IC void select_location(const _vertex_id_type start_vertex_id, bool path_completed);
    // При поиске ноды сохранить найденный _кратчайший_ путь и найденную ноду
    IC void set_dest_path(xr_vector<_vertex_id_type> &path);
    IC void set_dest_vertex(_vertex_id_type &vertex_id);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: location_selector_abstract_inline.h
//	Created 	: 02.10.2001
//  Modified 	: 19.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Abstract location selector inline functions
////////////////////////////////////////////////////////////////////////////


#include "ai_space.h"

#define TEMPLATE_SPECIALIZATION template <\
    typename _Graph,\
    typename _VertexEvaluator,\
    typename _vertex_id_type\
>

#define CSelectorTemplate CAbstractLocationSelector<_Graph,_VertexEvaluator,_vertex_id_type>

TEMPLATE_SPECIALIZATION
IC CSelectorTemplate::CAbstractLocationSelector(CRestrictedObject *object)
{
    m_restricted_object = object;
    VERIFY(m_restricted_object);
}

TEMPLATE_SPECIALIZATION
IC CSelectorTemplate::~CAbstractLocationSelector()
{
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::reinit(const _Graph *graph)
{
    m_failed = false;
    m_selected_vertex_id = _vertex_id_type(-1);
    m_evaluator = 0;
    m_last_query_time = 0;
    m_query_interval = 0;
    m_graph = graph;
    m_path = 0;
    dest_vertex_id = 0;
}

TEMPLATE_SPECIALIZATION
IC _vertex_id_type CSelectorTemplate::get_selected_vertex_id() const
{
    VERIFY(m_graph->valid_vertex_id(m_selected_vertex_id));
    return (m_selected_vertex_id);
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::set_evaluator(_VertexEvaluator *evaluator)
{
    m_evaluator = evaluator;
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::set_query_interval(const u32 query_interval)
{
    m_query_interval = query_interval;
}

TEMPLATE_SPECIALIZATION
IC bool CSelectorTemplate::actual(const _vertex_id_type start_vertex_id, bool path_completed)
{
    if (!used() || (((m_last_query_time + m_query_interval) > Device.dwTimeGlobal) && !path_completed))
        return (true);

    perform_search(start_vertex_id);
    if (!failed() && dest_vertex_id)
        *dest_vertex_id = m_selected_vertex_id;

    return (failed());
}

TEMPLATE_SPECIALIZATION
IC bool CSelectorTemplate::failed() const
{
    return (m_failed);
}

TEMPLATE_SPECIALIZATION
IC bool CSelectorTemplate::used() const
{
    return (m_evaluator && m_graph);
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::select_location(const _vertex_id_type start_vertex_id, bool path_completed)
{
    if (used() && (((m_last_query_time + m_query_interval) <= Device.dwTimeGlobal) || path_completed)) {
        perform_search(start_vertex_id);
        if (!failed() && dest_vertex_id)
            *dest_vertex_id = m_selected_vertex_id;
    }
    else m_failed = false;
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::perform_search(const _vertex_id_type vertex_id)
{
    PROF_EVENT("Build Path/Selector Path");
    VERIFY(!"Not Used");
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::set_dest_path(xr_vector<_vertex_id_type> &path)
{
    m_path = &path;
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::set_dest_vertex(_vertex_id_type &vertex_id)
{
    dest_vertex_id = &vertex_id;
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::before_search(_vertex_id_type &vertex_id)
{
}

TEMPLATE_SPECIALIZATION
IC void CSelectorTemplate::after_search()
{
}


#undef CSelectorTemplate
#undef TEMPLATE_SPECIALIZATION

template <
    typename _Graph,
    typename _VertexEvaluator,
    typename _vertex_id_type
>
class
    CBaseLocationSelector :
    public CAbstractLocationSelector <
        _Graph,
        _VertexEvaluator,
        _vertex_id_type
    >
{
};
