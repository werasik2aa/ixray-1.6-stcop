////////////////////////////////////////////////////////////////////////////
//	Module 		: detailed_path_manager.h
//	Created 	: 02.10.2001
//  Modified 	: 12.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Detail path manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "restricted_object.h"
#include "detail_path_manager_space.h"
#include "../xrCore/Containers/associative_vector.h"

using namespace DetailPathManager;

class CDetailPathManager {
public:
    struct STravelParams {
        float linear_velocity;
        float angular_velocity;
        float real_angular_velocity;

        STravelParams() = default;
        STravelParams(float l, float a) : linear_velocity(l), angular_velocity(a), real_angular_velocity(a) {}
        STravelParams(float l, float a, float ra) : linear_velocity(l), angular_velocity(a), real_angular_velocity(ra) {}
    };

    struct STravelParamsIndex : public STravelParams {
        u32 index;

        STravelParamsIndex() = default;
        STravelParamsIndex(float l, float a, u32 i) : STravelParams(l,a), index(i) {}
    };

    struct STravelPoint {
        Fvector2 position;
        u32 vertex_id;
    };

    struct SPathPoint : public STravelParams, public STravelPoint {
        Fvector2 direction;
    };

    struct SCirclePoint {
        Fvector2 center;
        float radius;
        Fvector2 point;
        float angle;
    };

    struct STrajectoryPoint :
        public SPathPoint,
        public SCirclePoint
    {
    };

    struct SDist {
        u32 index;
        float time;

        bool operator<(const SDist &d1) const
        {
            return (time < d1.time);
        }
    };

private:
    CRestrictedObject *m_restricted_object;

public:
    typedef
        associative_vector<
            u32,
            STravelParams
        > VELOCITIES;

protected:
    VELOCITIES m_movement_params;
    u32 m_current_travel_point;

private:
    enum EDirectionType {
        eDirectionTypeFP = u32(0),
        eDirectionTypeFN = u32(1),
        eDirectionTypeSP = u32(0),
        eDirectionTypeSN = u32(2),
        eDirectionTypePP = eDirectionTypeFP | eDirectionTypeSP, // both linear velocities are positive
        eDirectionTypeNN = eDirectionTypeFN | eDirectionTypeSN, // both linear velocities are negative
        eDirectionTypePN = eDirectionTypeFP | eDirectionTypeSN, // the first linear velocity is positive, the second one - negative
        eDirectionTypeNP = eDirectionTypeFN | eDirectionTypeSP, // the first linear velocity is negative, the second one - positive
    };

private:
    bool m_actuality;
    u32 GraphRevision = 0;
    bool m_failed;
    const char* BuildFailureReason = "none";
    u32 LastFailureLogTime = 0;
    bool HasLoggedFailure = false;
    EDetailPathType m_path_type;

private:
    Fvector m_start_position;
    Fvector m_start_direction;
    Fvector m_dest_position;
    Fvector m_corrected_dest_position;
    Fvector m_dest_direction;

private:
    xr_vector<STravelPathPoint> m_path;
    xr_vector<STravelPoint> m_key_points;
    xr_vector<STravelParamsIndex> m_start_params;
    xr_vector<STravelParamsIndex> m_dest_params;
    xr_vector<STravelPathPoint> m_temp_path;
    u32 m_desirable_mask;
    u32 m_velocity_mask;

private:
    bool m_try_min_time;
    bool m_use_dest_orientation;
    bool m_state_patrol_path;
    u32 m_last_patrol_point;
    u32 m_time_path_built;
    float m_extrapolate_length;

private:
    float m_distance_to_target;
    bool m_distance_to_target_actual;

private:
    u32 m_dest_vertex_id;

private:
    IC STravelPoint compute_better_key_point(const STravelPoint &point0, const STravelPoint &point1, const STravelPoint &point2, bool reverse_order);
    IC bool better_key_point(const STravelPoint &point0, const STravelPoint &point2, const STravelPoint &point10, const STravelPoint &point11);
    IC bool check_mask(u32 mask, u32 test) const;
    IC void adjust_point(const Fvector2 &source, float yaw, float magnitude, Fvector2 &dest) const;
    IC void assign_angle(float &angle, const float start_yaw, const float dest_yaw, const bool positive, const EDirectionType direction_type, const bool start = true) const;
    IC bool compute_circles(STrajectoryPoint &point, SCirclePoint *circles);
            bool compute_tangent(const STrajectoryPoint &start, const SCirclePoint &start_circle, const STrajectoryPoint &dest, const SCirclePoint &dest_circle, SCirclePoint *tangents, const EDirectionType direction_type);
            bool build_circle_trajectory(const STrajectoryPoint &position, xr_vector<STravelPathPoint> *path, u32 *vertex_id, const u32 velocity);
            bool build_line_trajectory(const STrajectoryPoint &start, const STrajectoryPoint &dest, u32 vertex_id, xr_vector<STravelPathPoint> *path, const u32 velocity);
            bool build_trajectory(const STrajectoryPoint &start, const STrajectoryPoint &dest, xr_vector<STravelPathPoint> *path, const u32 velocity1, const u32 velocity2, const u32 velocity3);
            bool build_trajectory(STrajectoryPoint &start, STrajectoryPoint &dest, const SCirclePoint tangents[4][2], const u32 tangent_count, xr_vector<STravelPathPoint> *path, float &time, const u32 velocity1, const u32 velocity2, const u32 velocity3);
            bool compute_trajectory(STrajectoryPoint &start, STrajectoryPoint &dest, xr_vector<STravelPathPoint> *path, float &time, const u32 velocity1, const u32 velocity2, const u32 velocity3, const EDirectionType direction_type);
            bool compute_path(STrajectoryPoint &start, STrajectoryPoint &dest, xr_vector<STravelPathPoint> *m_tpTravelLine, const xr_vector<STravelParamsIndex> &m_start_params, const xr_vector<STravelParamsIndex> &m_dest_params, const u32 straight_line_index, const u32 straight_line_index_negative);
            void validate_vertex_position(STrajectoryPoint &point) const;
            bool init_build(const xr_vector<u32> &level_path, u32 intermediate_index, STrajectoryPoint &start, STrajectoryPoint &dest, u32 &straight_line_index, u32 &straight_line_index_negative);
            bool fill_key_points(const xr_vector<u32> &level_path, u32 intermediate_index, STrajectoryPoint &start, STrajectoryPoint &dest);
            void add_patrol_point();
            void postprocess_key_points(const xr_vector<u32> &level_path, u32 intermediate_index, STrajectoryPoint &start, STrajectoryPoint &dest,xr_vector<STravelParamsIndex> &finish_params, const u32 straight_line_index,const u32 straight_line_index_negative);
            void build_path_via_key_points(STrajectoryPoint &start, STrajectoryPoint &dest, xr_vector<STravelParamsIndex> &finish_params, const u32 straight_line_index,const u32 straight_line_index_negative);
            void build_smooth_path(const xr_vector<u32> &level_path, u32 intermediate_index);

private:
            void update_distance_to_target();

protected:
            void build_path(const xr_vector<u32> &level_path, u32 intermediate_index);

    friend class CScriptEntity;
    friend class CMovementManager;
    friend class stalker_movement_manager_obstacles;
    friend class CPoltergeisMovementManager;
    friend class CDetailPathBuilder;
#ifdef DEBUG_DRAW
    friend class CLevelGraph;
    friend class CCreature;
#endif

public:
                    CDetailPathManager(CRestrictedObject *object);
    virtual ~CDetailPathManager();
    virtual void reinit();
            bool valid() const;
            Fvector direction() const;
            bool try_get_direction(Fvector& direction) const;
            bool actual() const;
            IC void make_inactual();
            IC bool failed() const;
            IC bool completed(const Fvector& position, bool bRealCompleted, const u32& travel_point_point_index) const;
            IC bool completed(const Fvector& position, bool bRealCompleted = true) const;
            bool valid(const Fvector &position) const;
    IC bool has_next_travel_point() const;
    IC u32 curr_travel_point_index() const;

public:
    IC const xr_vector<STravelPathPoint> &path() const;
    IC xr_vector<STravelPathPoint> &path();
    IC const STravelPathPoint &curr_travel_point() const;
    IC const Fvector &start_position() const;
    IC const Fvector &start_direction() const;
    IC const Fvector &dest_position() const;
    IC const Fvector &dest_direction() const;
    IC const u32 velocity_mask() const;
    IC const u32 desirable_mask() const;
    IC const bool try_min_time() const;
    IC const bool use_dest_orientation() const;
    IC const u32 time_path_built() const;
    IC const STravelParams &velocity(const u32 &velocity_id) const;
    IC const VELOCITIES &velocities() const;
    IC void add_velocity(const u32 &velocity_id, const STravelParams &params);
    IC void set_start_position(const Fvector &start_position);
    IC void set_start_direction(const Fvector &start_direction);
    IC void set_dest_position(const Fvector &dest_position);
    IC void set_dest_direction(const Fvector &dest_direction);
    IC void set_path_type(const EDetailPathType path_type);
    IC void set_velocity_mask(const u32 mask);
    IC void set_desirable_mask(const u32 mask);
    IC void set_try_min_time(const bool try_min_time);
    IC void set_use_dest_orientation(const bool use_dest_orientation);
    IC void set_state_patrol_path(const bool state_patrol_path);
    IC bool state_patrol_path() const;
    IC void extrapolate_length(float extrapolate_length);
    IC float extrapolate_length() const;

public:
            void on_travel_point_change(const u32 &previous_travel_point_index);
    IC const float &distance_to_target();
            u32 location_on_path(const CGameObject *object, float distance, Fvector &result) const;
    IC const u32 &dest_vertex_id() const;
    IC const u32 &last_patrol_point() const;
    IC void last_patrol_point(const u32 &last_patrol_point);
    IC xr_vector<STravelPoint> &key_points();
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: detailed_path_manager_inline.h
//	Created 	: 02.10.2001
//  Modified 	: 12.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Detail path manager inline functions
////////////////////////////////////////////////////////////////////////////


#include "ai_space.h"

IC void CDetailPathManager::make_inactual()
{
    m_actuality = false;
}

IC bool CDetailPathManager::failed() const
{
    return (m_failed);
}

IC bool CDetailPathManager::completed(const Fvector &position, bool bRealCompleted, const u32 &travel_point_point_index) const
{
    if (m_path.empty())
        return true;

    if (bRealCompleted || !m_state_patrol_path)
    {
        u32 const path_size = (u32)m_path.size();
        return travel_point_point_index == (path_size - 1);
    }
    else
    {
        return travel_point_point_index >= m_last_patrol_point;
    }
}

IC bool CDetailPathManager::completed(const Fvector &position, bool bRealCompleted) const
{
    return (completed(position,bRealCompleted,m_current_travel_point));
}

IC const xr_vector<DetailPathManager::STravelPathPoint> &CDetailPathManager::path() const
{
    return (m_path);
}

IC xr_vector<DetailPathManager::STravelPathPoint> &CDetailPathManager::path()
{
    return (m_path);
}

IC const DetailPathManager::STravelPathPoint &CDetailPathManager::curr_travel_point() const
{
    return (m_path[curr_travel_point_index()]);
}

IC bool CDetailPathManager::has_next_travel_point() const
{
    return !m_path.empty() && m_current_travel_point < m_path.size() - 1;
}

IC u32 CDetailPathManager::curr_travel_point_index() const
{
    VERIFY2(
        !m_path.empty() && (m_current_travel_point < m_path.size()),
        make_string<const char*>("path[%d], current[%d]",m_path.size(),m_current_travel_point)
    );
    return (m_current_travel_point);
}

IC void CDetailPathManager::set_start_position(const Fvector &start_position)
{
    m_start_position = start_position;
}

IC void CDetailPathManager::set_start_direction(const Fvector &start_direction)
{
    m_start_direction = start_direction;
}

IC void CDetailPathManager::set_dest_position(const Fvector &dest_position)
{
    if (ai().get_level_graph() == nullptr || !ai().level_graph().has_nodes())
    {
        m_actuality = false;
        m_failed = true;
        m_dest_position = dest_position;
        m_corrected_dest_position = dest_position;
        m_path.clear();
        return;
    }
    THROW2(!m_restricted_object || m_restricted_object->accessible(dest_position),"Old movement destination is not accessible after changing restrictions!");

    bool value = !!m_dest_position.similar(dest_position,.1f);
    if (!value)
        m_corrected_dest_position = dest_position;

    m_actuality = m_actuality && value;
    m_dest_position = dest_position;
}

IC void CDetailPathManager::set_dest_direction(const Fvector &dest_direction)
{
    m_actuality = m_actuality && m_dest_direction.similar(dest_direction);
    m_dest_direction = dest_direction;
}

IC const Fvector &CDetailPathManager::start_position() const
{
    return (m_start_position);
}

IC const Fvector &CDetailPathManager::start_direction() const
{
    return (m_start_direction);
}

IC const Fvector &CDetailPathManager::dest_position() const
{
    return (m_dest_position);
}

IC const Fvector &CDetailPathManager::dest_direction() const
{
    return (m_dest_direction);
}

IC void CDetailPathManager::set_path_type(const EDetailPathType path_type)
{
    m_actuality = m_actuality && (path_type == m_path_type);
    m_path_type = path_type;
}

IC void CDetailPathManager::adjust_point(
    const Fvector2 &source,
    float yaw,
    float magnitude,
    Fvector2 &dest
) const
{
    dest.x = -std::sin(yaw);
    dest.y = std::cos(yaw);
    dest.mad(source,dest,magnitude);
}

IC void CDetailPathManager::assign_angle(
    float &angle,
    const float start_yaw,
    const float dest_yaw,
    const bool positive,
    const EDirectionType direction_type,
    const bool start
) const
{
    if (positive)
    {
        if (dest_yaw >= start_yaw)
            angle = dest_yaw - start_yaw;
        else
            angle = PI_MUL_2 - start_yaw + dest_yaw;
    }
    else
    {
        if (dest_yaw <= start_yaw)
            angle = dest_yaw - start_yaw;
        else
            angle = dest_yaw - start_yaw - PI_MUL_2;
    }
    if (!start && ((direction_type == eDirectionTypePP) || (direction_type == eDirectionTypeNN)))
    {
        if (angle <= 0.f)
        {
            angle = angle + PI_MUL_2;
        }
        else
        {
            angle = angle - PI_MUL_2;
        }
    }
    VERIFY(_valid(angle));
}

IC bool CDetailPathManager::compute_circles(
    STrajectoryPoint &point,
    SCirclePoint *circles
)
{
    if (fis_zero(point.angular_velocity)) {
        VERIFY2(0, "point.angular_velocity is zero");
        return false;
    }

    point.radius = std::abs(point.linear_velocity)/point.angular_velocity;
    circles[0].radius = circles[1].radius = point.radius;
    VERIFY(fsimilar(point.direction.square_magnitude(),1.f));
    circles[0].center.x = point.direction.y*point.radius + point.position.x;
    circles[0].center.y = -point.direction.x*point.radius + point.position.y;
    circles[1].center.x = -point.direction.y*point.radius + point.position.x;
    circles[1].center.y = point.direction.x*point.radius + point.position.y;
    return true;
}

IC void CDetailPathManager::set_velocity_mask(const u32 velocity_mask)
{
    m_actuality = m_actuality && (velocity_mask == m_velocity_mask);
    m_velocity_mask = velocity_mask;
}

IC const u32 CDetailPathManager::velocity_mask() const
{
    return (m_velocity_mask);
}

IC void CDetailPathManager::set_desirable_mask(const u32 desirable_mask)
{
    m_actuality = m_actuality && (desirable_mask == m_desirable_mask);
    m_desirable_mask = desirable_mask;
}

IC const u32 CDetailPathManager::desirable_mask() const
{
    return (m_desirable_mask);
}

IC void CDetailPathManager::set_try_min_time(const bool try_min_time)
{
    m_actuality = m_actuality && (try_min_time == m_try_min_time);
    m_try_min_time = try_min_time;
}

IC const bool CDetailPathManager::try_min_time() const
{
    return (m_try_min_time);
}

IC void CDetailPathManager::set_use_dest_orientation(const bool use_dest_orientation)
{
    m_actuality = m_actuality && (use_dest_orientation == m_use_dest_orientation);
    m_use_dest_orientation = use_dest_orientation;
}

IC const bool CDetailPathManager::use_dest_orientation() const
{
    return (m_use_dest_orientation);
}

IC bool CDetailPathManager::check_mask(u32 mask, u32 test) const
{
    return ((mask & test) == test);
}

IC void CDetailPathManager::set_state_patrol_path(const bool state_patrol_path)
{
    m_actuality = m_actuality && (state_patrol_path == m_state_patrol_path);
    m_state_patrol_path = state_patrol_path;
}

IC bool CDetailPathManager::state_patrol_path() const
{
    return (m_state_patrol_path);
}

IC const u32 CDetailPathManager::time_path_built() const
{
    return (m_time_path_built);
}

IC const CDetailPathManager::STravelParams &CDetailPathManager::velocity(const u32 &velocity_id) const
{
    VELOCITIES::const_iterator I = m_movement_params.find(velocity_id);
    VERIFY(m_movement_params.end() != I);
    return ((*I).second);
}

IC void CDetailPathManager::add_velocity(const u32 &velocity_id, const STravelParams &params)
{
    m_movement_params.insert(std::make_pair(velocity_id,params));
}

IC void CDetailPathManager::extrapolate_length(float extrapolate_length)
{
    m_actuality = m_actuality && (fsimilar(m_extrapolate_length,extrapolate_length));
    m_extrapolate_length = extrapolate_length;
}

IC float CDetailPathManager::extrapolate_length() const
{
    return (m_extrapolate_length);
}

IC const CDetailPathManager::VELOCITIES &CDetailPathManager::velocities() const
{
    return (m_movement_params);
}

IC const float &CDetailPathManager::distance_to_target()
{
    if (m_distance_to_target_actual)
        return (m_distance_to_target);

    update_distance_to_target();
    return (m_distance_to_target);
}

IC const u32 &CDetailPathManager::dest_vertex_id() const
{
    return (m_dest_vertex_id);
}

IC const u32 &CDetailPathManager::last_patrol_point() const
{
    return (m_last_patrol_point);
}

IC void CDetailPathManager::last_patrol_point(const u32 &last_patrol_point)
{
    m_last_patrol_point = last_patrol_point;
}

#ifdef DEBUG
IC xr_vector<CDetailPathManager::STravelPoint> &CDetailPathManager::key_points()
{
    return (m_key_points);
}
#endif // DEBUG
