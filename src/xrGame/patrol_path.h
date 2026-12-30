////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path.h
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "graph_abstract.h"
#include "patrol_point.h"

class CPatrolPath : public CGraphAbstractSerialize<CPatrolPoint,float,u32> {
private:
    struct CAlwaysTrueEvaluator {
        IC bool operator() (const Fvector &position) const
        {
            return (true);
        }
    };

protected:
    typedef CGraphAbstractSerialize<CPatrolPoint,float,u32> inherited;

public:
#ifdef DEBUG
    shared_str m_name;
#endif

public:
                            CPatrolPath(shared_str name = "");
    virtual ~CPatrolPath() override;
            CPatrolPath &load_raw(const ILevelGraph *level_graph, const IGameLevelCrossTable *cross, const IGameGraph *game_graph, IReader &stream);
    IC const CVertex *point(shared_str name) const;
    template <typename T>
    IC const CVertex *point(const Fvector &position, const T &evaluator) const;
    IC const CVertex *point(const Fvector &position) const;

#ifdef DEBUG
public:
    virtual void load(IReader &stream) override;
    IC void name(const shared_str &name);
#endif
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path.h
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path inline functions
////////////////////////////////////////////////////////////////////////////


IC const CPatrolPath::CVertex *CPatrolPath::point(shared_str name) const
{
    const_vertex_iterator I = vertices().begin();
    const_vertex_iterator E = vertices().end();
    for (; I != E; ++I)
        if ((*I).second->data().name() == name)
            return ((*I).second);
    return (0);
}

template <typename T>
IC const CPatrolPath::CVertex *CPatrolPath::point(const Fvector &position, const T &evaluator) const
{
    const CPatrolPath::CVertex *nearest = 0;
    float best_distance = flt_max;
    const_vertex_iterator I = vertices().begin();
    const_vertex_iterator E = vertices().end();
    for (; I != E; ++I) {
        if (!evaluator((*I).second->data().position()))
            continue;
        float distance = (*I).second->data().position().distance_to_sqr(position);
        if (distance < best_distance) {
            best_distance = distance;
            nearest = (*I).second;
        }
    }
    return (nearest);
}

IC const CPatrolPath::CVertex *CPatrolPath::point(const Fvector &position) const
{
    return (point(position,CAlwaysTrueEvaluator()));
}

#ifdef DEBUG
IC void CPatrolPath::name(const shared_str &name)
{
    VERIFY(!m_name.size());
    VERIFY(name.size());
    m_name = name;
}
#endif
