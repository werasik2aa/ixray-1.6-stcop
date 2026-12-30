////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_manager.h
//	Created 	: 24.03.2004
//  Modified 	: 24.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover manager class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "quadtree.h"

#include <luabind/luabind.hpp>

class CCoverPoint;
class ILevelGraph;

namespace LevelGraph {
    class CVertex;
}

namespace smart_cover {
    class cover;
    class storage;
    class object;
}

class CCoverManager {
public:
    typedef CQuadTree<CCoverPoint> CPointQuadTree;
    typedef xr_vector<CCoverPoint*> PointVector;
    typedef smart_cover::storage Storage;
    typedef smart_cover::cover Cover;
    typedef xr_vector<Cover*> SmartCovers;

protected:
    CPointQuadTree *m_covers;
    xr_vector<u8> m_temp;
    PointVector EditorRetiredCovers;
    mutable PointVector m_nearest;

private:
    Storage *m_smart_covers_storage;
    mutable SmartCovers m_smart_covers;
    mutable bool m_smart_covers_actual;


protected:
    IC bool edge_vertex(const ILevelGraph& Graph, u32 index) const;
    IC bool cover(const ILevelGraph& Graph, LevelGraph::CVertex *v, u32 index0, u32 index1) const;
    IC bool critical_point(const ILevelGraph& Graph, LevelGraph::CVertex *v, u32 index, u32 index0, u32 index1) const;
    IC bool critical_cover(const ILevelGraph& Graph, u32 index) const;

private:
    template <typename _evaluator_type, typename _restrictor_type>
    IC bool inertia(Fvector const& position, float radius, _evaluator_type &evaluator, const _restrictor_type &restrictor) const;

    static void clear_covers(PointVector &covers, bool preserveSmartCovers = false);
            void remove_nearby_covers(smart_cover::cover const &cover, smart_cover::object const &object) const;
            void actualize_smart_covers() const;
            void DestroySmartCover(Cover* cover);

public:
                                    CCoverManager();
    virtual ~CCoverManager();
            void compute_static_cover();
            void compute_static_cover(const ILevelGraph& Graph);
            void TakeStaticCover(CCoverManager& Source);
            void RefreshStaticCoverForEditor();
            IC CPointQuadTree& covers() const;
            IC CPointQuadTree* get_covers() const;
            IC Storage* smart_covers_storage() const;
            void clear(bool preserveSmartCovers = false);
    template <typename _evaluator_type, typename _restrictor_type>
    IC const CCoverPoint *best_cover(const Fvector &position, float radius, _evaluator_type &evaluator, const _restrictor_type &restrictor) const;
    template <typename _evaluator_type>
    IC const CCoverPoint *best_cover(const Fvector &position, float radius, _evaluator_type &evaluator) const;
    IC bool operator() (const CCoverPoint *) const;
    IC float weight(const CCoverPoint *) const;
    IC void finalize(const CCoverPoint *) const;
            Cover const *add_smart_cover(const char* table_name, smart_cover::object const &object, bool const &is_combat_cover, bool const &can_fire, luabind::object const &loopholes) const;
            void RemoveSmartCover(Cover const* cover);
            u32 SmartCoverCount() const { return u32(m_smart_covers.size()); }
            Cover *smart_cover(shared_str const &cover_id) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_manager.h
//	Created 	: 24.03.2004
//  Modified 	: 24.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover manager class inline functions
////////////////////////////////////////////////////////////////////////////


#include "cover_point.h"

IC CCoverManager::CPointQuadTree &CCoverManager::covers() const
{
    VERIFY(m_covers);
    return (*m_covers);
}

IC CCoverManager::CPointQuadTree *CCoverManager::get_covers() const
{
    return (m_covers);
}

IC smart_cover::storage *CCoverManager::smart_covers_storage() const
{
    return m_smart_covers_storage;
}

template <typename _evaluator_type, typename _restrictor_type>
IC bool CCoverManager::inertia(Fvector const& position, float radius, _evaluator_type &evaluator, const _restrictor_type &restrictor) const
{
    // check if evaluator has no inertion or it's time to reevaluate
    if (!evaluator.inertia(position,radius))
        return (false);

    // so, evaluator has inertion and it's not time to search
    // check if we didn't select cover last time
    if (!evaluator.selected())
        return (true);

    // so, evaluator has inertion and it's not time to search
    // so, evaluator did select cover last time
    // check if this cover is still accessible
    if (!evaluator.accessible(evaluator.selected()->position()))
        return (false);

    // so, evaluator has inertion and it's not time to search
    // so, evaluator did select cover last time
    // so, cover is still accessible
    // check if restrictor still allows this cover
    if (!restrictor(evaluator.selected()))
        return (false);

    // so, evaluator has inertion and it's not time to search
    // so, evaluator did select cover last time
    // so, cover is still accessible
    // so, restrictor still allows this cover
    // therefore inertion is played
    return (true);
}

template <typename _evaluator_type, typename _restrictor_type>
IC const CCoverPoint *CCoverManager::best_cover(const Fvector &position, float radius, _evaluator_type &evaluator, const _restrictor_type &restrictor) const
{
    PROF_EVENT("Covers/best_cover")

    if (m_covers == nullptr)
        return nullptr;
    if (inertia(position,radius,evaluator,restrictor))
        return (evaluator.selected());

    const CCoverPoint *last = evaluator.selected();

    evaluator.initialize(position);

    if (last) {
        if (position.distance_to_sqr(last->position()) < _sqr(3*radius)) {
            if (evaluator.accessible(last->position()))
                if (restrictor(last))
                    evaluator.evaluate(last,restrictor.weight(last));
        }
    }

    covers().nearest(position,radius,m_nearest);

    float radius_sqr = _sqr(radius);

    xr_vector<CCoverPoint*>::const_iterator I = m_nearest.begin();
    xr_vector<CCoverPoint*>::const_iterator E = m_nearest.end();
    for (; I != E; ++I) {
        if (radius_sqr < position.distance_to_sqr((*I)->position()))
            continue;

        if (std::abs(position.y - (*I)->position().y) > 3.f)
            continue;

        if (!evaluator.accessible((*I)->position()))
            continue;

        if (!restrictor(*I))
            continue;

        evaluator.evaluate(*I,restrictor.weight(*I));
    }

    evaluator.finalize();

    restrictor.finalize(evaluator.selected());

    return (evaluator.selected());
}

template <typename _evaluator_type>
IC const CCoverPoint *CCoverManager::best_cover(const Fvector &position, float radius, _evaluator_type &evaluator) const
{
    return (best_cover<_evaluator_type,CCoverManager>(position,radius,evaluator,*this));
}

IC bool CCoverManager::operator() (const CCoverPoint *) const
{
    return (true);
}

IC float CCoverManager::weight(const CCoverPoint *) const
{
    return (1.f);
}

IC void CCoverManager::finalize(const CCoverPoint *) const
{
}
