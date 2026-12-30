////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_evaluators.h
//	Created 	: 24.04.2004
//  Modified 	: 24.04.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover evaluators
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "restricted_object.h"
#include "game_graph_space.h"

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorBase
//////////////////////////////////////////////////////////////////////////

class CCoverPoint;
class CAI_Stalker;

namespace smart_cover{
    class cover;
    class loophole;
}

class CCoverEvaluatorBase
{

protected:
    CCoverPoint const *m_selected;
    CCoverPoint const *m_previous_selected;
    u32 m_last_update;
    u32 m_inertia_time;
    float m_best_value;
    float m_best_loophole_value;
    bool m_initialized;
    Fvector m_start_position;
    CRestrictedObject *m_object;
    CAI_Stalker *m_stalker;
    bool m_actuality;
    float m_last_radius;
    smart_cover::loophole *m_loophole;
    bool m_use_smart_covers_only;
    bool m_can_use_smart_covers;

protected:
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) = 0;
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) = 0;

public:
                                CCoverEvaluatorBase(CRestrictedObject *object);
                                virtual ~CCoverEvaluatorBase() = default;

    IC const CCoverPoint *selected() const;
    IC smart_cover::loophole const *loophole() const;
            bool inertia(Fvector const& position, float radius);
    IC bool initialized() const;
    IC void setup();
    IC void set_inertia(u32 inertia_time);
    IC void initialize(const Fvector &start_position, bool fake_call = false);
    virtual void finalize();
    IC bool accessible(const Fvector &position);
    IC bool actual() const;
    IC CRestrictedObject &object() const;
    IC void invalidate();
    IC void ClearSelection();
    IC float best_value() const;
    IC bool use_smart_covers_only() const;
    IC void use_smart_covers_only(bool value);
    IC bool can_use_smart_covers() const;
    IC void can_use_smart_covers(bool value);

            void evaluate(const CCoverPoint *cover_point, float weight);
};

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorCloseToEnemy
//////////////////////////////////////////////////////////////////////////

class CCoverEvaluatorCloseToEnemy : public CCoverEvaluatorBase {
protected:
    typedef CCoverEvaluatorBase inherited;

protected:
    Fvector m_enemy_position;
    float m_min_distance;
    float m_max_distance;
    float m_current_distance;
    float m_deviation;
    float m_best_distance;

public:
    IC CCoverEvaluatorCloseToEnemy(CRestrictedObject *object);
    IC void initialize(const Fvector &start_position, bool fake_call = false);
    IC void setup(const Fvector &enemy_position, float min_enemy_distance, float max_enemy_distance, float deviation = 0.f);
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) override;
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) override;
};

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorFarFromEnemy
//////////////////////////////////////////////////////////////////////////

class CCoverEvaluatorFarFromEnemy : public CCoverEvaluatorCloseToEnemy {
protected:
    typedef CCoverEvaluatorCloseToEnemy inherited;

public:
    IC CCoverEvaluatorFarFromEnemy(CRestrictedObject *object);
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) override;
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) override;
};

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorBest
//////////////////////////////////////////////////////////////////////////

class CCoverEvaluatorBest : public CCoverEvaluatorCloseToEnemy {
protected:
    typedef CCoverEvaluatorCloseToEnemy inherited;

private:
            bool threat_on_the_way(Fvector const& cover_position) const;

public:
    IC CCoverEvaluatorBest(CRestrictedObject *object);
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) override;
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) override;
};

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorAngle
//////////////////////////////////////////////////////////////////////////

class CCoverEvaluatorAngle : public CCoverEvaluatorCloseToEnemy {
protected:
    typedef CCoverEvaluatorCloseToEnemy inherited;

protected:
    Fvector m_direction;
    Fvector m_best_direction;
    float m_best_alpha;
    u32 m_level_vertex_id;

public:
    IC CCoverEvaluatorAngle(CRestrictedObject *object);
    IC void setup(const Fvector &enemy_position, float min_enemy_distance, float max_enemy_distance, u32 level_vertex_id);
            void initialize(const Fvector &start_position, bool fake_call = false);
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) override;
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) override;
};

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorSafe
//////////////////////////////////////////////////////////////////////////

class CCoverEvaluatorSafe : public CCoverEvaluatorBase {
protected:
    typedef CCoverEvaluatorBase inherited;

protected:
    float m_min_distance;

public:
    IC CCoverEvaluatorSafe(CRestrictedObject *object);
    IC void setup(float min_distance);
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) override;
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) override;
};

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorAmbush
//////////////////////////////////////////////////////////////////////////

class CCoverEvaluatorAmbush : public CCoverEvaluatorBase {
protected:
    typedef CCoverEvaluatorBase inherited;

private:
    Fvector m_my_position;
    Fvector m_enemy_position;
    float m_min_enemy_distance;

public:
    IC CCoverEvaluatorAmbush(CRestrictedObject *object);
            void setup(const Fvector &my_position, const Fvector &enemy_position, float min_enemy_distance);
    virtual void evaluate_cover(const CCoverPoint *cover_point, float weight) override;
    virtual void evaluate_smart_cover(smart_cover::cover const *smart_cover, float const &weight) override;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_evaluators.h
//	Created 	: 24.04.2004
//  Modified 	: 24.04.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover evaluators inline functions
////////////////////////////////////////////////////////////////////////////


//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorBase
//////////////////////////////////////////////////////////////////////////
IC const CCoverPoint *CCoverEvaluatorBase::selected() const
{
    return (m_selected);
}

IC smart_cover::loophole const *CCoverEvaluatorBase::loophole() const
{
    return (m_loophole);
}

IC void CCoverEvaluatorBase::set_inertia(u32 inertia_time)
{
    m_inertia_time = inertia_time;
}

IC void CCoverEvaluatorBase::setup()
{
    m_initialized = true;
}

IC void CCoverEvaluatorBase::initialize(const Fvector &start_position, bool fake_call)
{
    VERIFY(initialized());
    m_start_position = start_position;
    m_previous_selected = m_selected;
    m_selected = 0;
    m_best_value = 1000.f;
    m_loophole = 0;
    if (!fake_call)
        m_last_update = Device.dwTimeGlobal;
}

IC void CCoverEvaluatorBase::finalize()
{
    m_initialized = false;
    m_actuality = true;
}

IC bool CCoverEvaluatorBase::initialized() const
{
    return (m_initialized);
}

IC bool CCoverEvaluatorBase::accessible(const Fvector &position)
{
    return (m_object ? object().accessible(position) : true);
}

IC bool CCoverEvaluatorBase::use_smart_covers_only() const
{
    return (m_use_smart_covers_only);
}

IC void CCoverEvaluatorBase::use_smart_covers_only(bool value)
{
    m_use_smart_covers_only = value;
}

IC bool CCoverEvaluatorBase::can_use_smart_covers() const
{
    return (m_can_use_smart_covers);
}

IC void CCoverEvaluatorBase::can_use_smart_covers(bool value)
{
    m_can_use_smart_covers = value;
}

IC CRestrictedObject &CCoverEvaluatorBase::object() const
{
    VERIFY(m_object);
    return (*m_object);
}

IC bool CCoverEvaluatorBase::actual() const
{
    return (m_actuality);
}

IC void CCoverEvaluatorBase::invalidate()
{
    m_last_update = 0;
}

IC void CCoverEvaluatorBase::ClearSelection()
{
    m_selected = nullptr;
    m_previous_selected = nullptr;
    m_loophole = nullptr;
    m_best_value = flt_max;
    m_initialized = false;
    m_last_update = 0;
}

IC float CCoverEvaluatorBase::best_value() const
{
    return (m_best_value);
}

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorCloseToEnemy
//////////////////////////////////////////////////////////////////////////

IC CCoverEvaluatorCloseToEnemy::CCoverEvaluatorCloseToEnemy(CRestrictedObject *object) : inherited(object)
{
    m_enemy_position.set(flt_max,flt_max,flt_max);
    m_deviation = flt_max;
    m_min_distance = flt_max;
    m_max_distance = flt_max;
    m_best_distance = flt_max;
    m_current_distance = flt_max;
}

IC void CCoverEvaluatorCloseToEnemy::initialize(const Fvector &start_position, bool fake_call)
{
    inherited::initialize(start_position,fake_call);
    m_current_distance = m_start_position.distance_to(m_enemy_position);
}

IC void CCoverEvaluatorCloseToEnemy::setup(const Fvector &enemy_position, float min_enemy_distance, float max_enemy_distance, float deviation)
{
    inherited::setup();

//	m_actuality				= m_actuality && m_enemy_position.similar(enemy_position,10.f);
    m_enemy_position = enemy_position;

    m_actuality = m_actuality && fsimilar(m_deviation,deviation);
    m_deviation = deviation;

    m_actuality = m_actuality && fsimilar(m_min_distance,min_enemy_distance);
    m_min_distance = min_enemy_distance;

    m_actuality = m_actuality && fsimilar(m_max_distance,max_enemy_distance);
    m_max_distance = max_enemy_distance;
}

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorAngle
//////////////////////////////////////////////////////////////////////////

IC CCoverEvaluatorAngle::CCoverEvaluatorAngle(CRestrictedObject *object) : inherited(object)
{
    m_direction.set(flt_max,flt_max,flt_max);
    m_best_direction.set(flt_max,flt_max,flt_max);
    m_best_alpha = flt_max;
    m_level_vertex_id = u32(-1);
}

IC void CCoverEvaluatorAngle::setup(const Fvector &enemy_position, float min_enemy_distance, float max_enemy_distance, u32 level_vertex_id)
{
    inherited::setup(enemy_position,min_enemy_distance,max_enemy_distance);
    m_actuality = m_actuality && (m_level_vertex_id == level_vertex_id);
    m_level_vertex_id = level_vertex_id;
}

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorFarFromEnemy
//////////////////////////////////////////////////////////////////////////

IC CCoverEvaluatorFarFromEnemy::CCoverEvaluatorFarFromEnemy(CRestrictedObject *object) : inherited(object)
{
}

IC CCoverEvaluatorBest::CCoverEvaluatorBest(CRestrictedObject *object) : inherited(object)
{
}

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorSafe
//////////////////////////////////////////////////////////////////////////

IC CCoverEvaluatorSafe::CCoverEvaluatorSafe(CRestrictedObject *object) : inherited(object)
{
    m_min_distance = flt_max;
}

IC void CCoverEvaluatorSafe::setup(float min_distance)
{
    inherited::setup();
    m_actuality = m_actuality && fsimilar(m_min_distance,min_distance);
    m_min_distance = min_distance;
}

//////////////////////////////////////////////////////////////////////////
// CCoverEvaluatorAmbush
//////////////////////////////////////////////////////////////////////////

IC CCoverEvaluatorAmbush::CCoverEvaluatorAmbush(CRestrictedObject *object) :
    inherited(object)
{
    m_my_position.set(flt_max,flt_max,flt_max);
    m_enemy_position.set(flt_max,flt_max,flt_max);
    m_min_enemy_distance = flt_max;
}
