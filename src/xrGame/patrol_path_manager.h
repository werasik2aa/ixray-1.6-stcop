////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path_manager.h
//	Created 	: 03.12.2003
//  Modified 	: 03.12.2003
//	Author		: Dmitriy Iassenev
//	Description : Patrol path manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Level.h"
#include "../xrScripts/script_engine.h"
#include "patrol_path_storage.h"
#include "patrol_path.h"
#include "patrol_path_manager_space.h"
#include "../xrScripts/script_callback_ex.h"

template <typename _return_type>
class CScriptCallbackEx;

class CRestrictedObject;
class CGameObject;

using namespace PatrolPathManager;

class CPatrolPathManager {
private:
    friend struct CAccessabilityEvaluator;

private:
    typedef CScriptCallbackEx<bool> CExtrapolateCallback;

private:
    xr_shared_ptr<const CPatrolPath> m_path;
    shared_str m_path_name;
    EPatrolStartType m_start_type;
    EPatrolRouteType m_route_type;
    bool m_actuality;
    bool m_failed;
    bool m_completed;
    bool m_random;
    u32 m_curr_point_index;
    u32 m_prev_point_index;
    u32 m_start_point_index;
    Fvector m_dest_position;
    CExtrapolateCallback m_extrapolate_callback;
    CRestrictedObject *m_object;
    CGameObject *m_game_object;

protected:
    IC bool random() const;
    IC bool accessible(const Fvector &position) const;
    IC bool accessible(u32 vertex_id) const;
    IC bool accessible(const CPatrolPath::CVertex *vertex) const;

public:
    IC CPatrolPathManager(CRestrictedObject *object, CGameObject *game_object);
        virtual ~CPatrolPathManager();
        virtual void reinit();
    IC CExtrapolateCallback&extrapolate_callback();
    IC void make_inactual();
    IC const CPatrolPath *get_path() const;
    IC void set_path(const CPatrolPath *path, shared_str path_name);
    IC void set_path(xr_shared_ptr<const CPatrolPath> path, shared_str path_name);
    IC void set_path(shared_str path_name);
    IC void set_path(shared_str path_name, const EPatrolStartType patrol_start_type = ePatrolStartTypeNearest, const EPatrolRouteType patrol_route_type = ePatrolRouteTypeContinue, bool random = true);
    IC void set_start_type(const EPatrolStartType patrol_start_type);
    IC void set_route_type(const EPatrolRouteType patrol_route_type);
    IC void set_random(bool random);
    IC bool actual() const;
                shared_str path_name() const;
                void set_previous_point(int point_index);
                void set_start_point(int point_index);
    IC bool completed() const;
    IC bool failed() const;
                void select_point(const Fvector &position, u32 &dest_vertex_id);
    IC const Fvector &destination_position() const;
    IC u32 get_current_point_index() const;
    IC CRestrictedObject &object() const;
                bool extrapolate_path();

private:
                u32 get_next_point(u32 prev_point_index);
                void reset();
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path_manager.h
//	Created 	: 03.12.2003
//  Modified 	: 03.12.2003
//	Author		: Dmitriy Iassenev
//	Description : Patrol path manager inline functions
////////////////////////////////////////////////////////////////////////////

#include "ai_space.h"

IC CPatrolPathManager::CPatrolPathManager(CRestrictedObject *object, CGameObject *game_object)
{
    m_object = object;
    VERIFY(game_object);
    m_game_object = game_object;
    m_path = 0;
    m_path_name = "";
    m_start_type = ePatrolStartTypeDummy;
    m_route_type = ePatrolRouteTypeDummy;
    m_actuality = true;
    m_failed = false;
    m_completed = true;
    m_random = false;
    m_curr_point_index = u32(-1);
    m_prev_point_index = u32(-1);
    m_start_point_index = u32(-1);
    m_dest_position.set(flt_max,flt_max,flt_max);
}

IC bool CPatrolPathManager::actual() const
{
    return (m_actuality);
}

IC bool CPatrolPathManager::failed() const
{
    return (m_failed);
}

IC const CPatrolPath *CPatrolPathManager::get_path() const
{
    return (m_path.get());
}

IC bool CPatrolPathManager::completed() const
{
    return (m_completed);
}

IC bool CPatrolPathManager::random() const
{
    return (m_random);
}

IC const Fvector &CPatrolPathManager::destination_position() const
{
    VERIFY(_valid(m_dest_position));
    return (m_dest_position);
}

IC void CPatrolPathManager::set_path(const CPatrolPath *path, shared_str path_name)
{
    if (m_path.get() == path)
        return;
    if (path == nullptr)
    {
        set_path(xr_shared_ptr<const CPatrolPath>{}, path_name);
        return;
    }

    xr_shared_ptr<const CPatrolPath> sharedPath = ai().patrol_paths().shared_path(path_name, true);
    if (sharedPath.get() != path)
    {
        Msg("! CPatrolPathManager::set_path: path %p is not registered as '%s'; assignment rejected", path, path_name.c_str());
        return;
    }
    set_path(std::move(sharedPath), path_name);
}

IC void CPatrolPathManager::set_start_type(const EPatrolStartType patrol_start_type)
{
    m_actuality = m_actuality && (m_start_type == patrol_start_type);
    m_completed = m_completed && m_actuality;
    m_start_type = patrol_start_type;
}

IC void CPatrolPathManager::set_route_type(const EPatrolRouteType patrol_route_type)
{
    m_actuality = m_actuality && (m_route_type == patrol_route_type);
    m_completed = m_completed && m_actuality;
    m_route_type = patrol_route_type;
}

IC void CPatrolPathManager::set_random(bool random)
{
    m_random = random;
}

IC void CPatrolPathManager::make_inactual()
{
    m_actuality = false;
    m_completed = false;
}

IC void CPatrolPathManager::set_path(xr_shared_ptr<const CPatrolPath> path, shared_str path_name)
{
    if (m_path == path)
        return;
    m_path = std::move(path);
    m_path_name = path_name;
    m_actuality = false;
    m_completed = false;
    reset();
}

IC void CPatrolPathManager::set_path(shared_str path_name)
{
    set_path(ai().patrol_paths().shared_path(path_name, true), path_name);
}

IC void CPatrolPathManager::set_path(shared_str path_name, const EPatrolStartType patrol_start_type, const EPatrolRouteType patrol_route_type, bool random)
{
    set_path(ai().patrol_paths().shared_path(path_name), path_name);
    set_start_type(patrol_start_type);
    set_route_type(patrol_route_type);
    set_random(random);
}
IC u32 CPatrolPathManager::get_current_point_index() const
{
    return (m_curr_point_index);
}

IC CRestrictedObject &CPatrolPathManager::object() const
{
    VERIFY(m_object);
    return (*m_object);
}

IC CPatrolPathManager::CExtrapolateCallback &CPatrolPathManager::extrapolate_callback()
{
    return (m_extrapolate_callback);
}
