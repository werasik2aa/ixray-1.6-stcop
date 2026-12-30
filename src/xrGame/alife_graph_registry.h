////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_graph_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife graph registry
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "xrServer_Objects_ALife_All.h"
#include "alife_level_registry.h"

class CSE_ALifeCreatureActor;

class CALifeGraphRegistry {
public:
    typedef CSafeMapIterator<
        ALife::_OBJECT_ID,
        CSE_ALifeDynamicObject,
        std::less<
            ALife::_OBJECT_ID
        >,
        false
    > OBJECT_REGISTRY;

public:
    class CGraphPointInfo {
    protected:
        OBJECT_REGISTRY m_objects;

    public:
        IC OBJECT_REGISTRY &objects()
        {
            return (m_objects);
        }

        IC const OBJECT_REGISTRY &objects() const
        {
            return (m_objects);
        }
    };

public:
    typedef xr_vector<CGraphPointInfo> GRAPH_REGISTRY;
    typedef xr_vector<GameGraph::_GRAPH_ID> TERRAIN_REGISTRY;

protected:
    GRAPH_REGISTRY m_objects;
    TERRAIN_REGISTRY m_terrain[GameGraph::LOCATION_TYPE_COUNT][GameGraph::LOCATION_COUNT];
    CALifeLevelRegistry *m_level;
    CSE_ALifeCreatureActor *m_actor;
    float m_process_time;
    u32 m_invalid_vertex_log_count;
    xr_vector<CSE_ALifeDynamicObject*> m_temp;

protected:
            void setup_current_level();
    template <typename F, typename C>
    IC void iterate(C &c, const F& f);

public:
                                        CALifeGraphRegistry();
    virtual ~CALifeGraphRegistry();
            void on_load();
            void update(CSE_ALifeDynamicObject *object);
            void attach(CSE_Abstract &object, CSE_ALifeInventoryItem *item, GameGraph::_GRAPH_ID game_vertex_id, bool alife_query = true, bool add_children = true);
            void detach(CSE_Abstract &object, CSE_ALifeInventoryItem *item, GameGraph::_GRAPH_ID game_vertex_id, bool alife_query = true, bool remove_children = true);
    IC void assign(CSE_ALifeMonsterAbstract *object);
            void add(CSE_ALifeDynamicObject *object, GameGraph::_GRAPH_ID game_vertex_id, bool bUpdateSwitchObjects = true);
            void remove(CSE_ALifeDynamicObject *object, GameGraph::_GRAPH_ID game_vertex_id, bool bUpdateSwitchObjects = true);
    IC void change(CSE_ALifeDynamicObject *object, GameGraph::_GRAPH_ID game_vertex_id, GameGraph::_GRAPH_ID next_game_vertex_id);
    IC CALifeLevelRegistry &level() const;
    IC bool has_level() const { return m_level != nullptr; }
    IC void set_process_time(const float &process_time);
    IC CSE_ALifeCreatureActor *actor() const;
    IC void clear_actor(CSE_ALifeCreatureActor* actor) { if (m_actor == actor) m_actor = nullptr; }
    IC const GRAPH_REGISTRY &objects() const;
    template <typename F>
    IC void iterate_objects(GameGraph::_GRAPH_ID game_vertex_id, const F& f);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_graph_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife graph registry inline functions
////////////////////////////////////////////////////////////////////////////


IC CALifeLevelRegistry &CALifeGraphRegistry::level() const
{
    VERIFY(m_level);
    return (*m_level);
}

IC void CALifeGraphRegistry::change(CSE_ALifeDynamicObject *object, GameGraph::_GRAPH_ID tGraphPointID, GameGraph::_GRAPH_ID tNextGraphPointID)
{
    VERIFY3(object->used_ai_locations()/** && (object->interactive() || object->m_bOnline)/**/,*object->s_name,object->name_replace());
    remove(object,tGraphPointID);
    add(object,tNextGraphPointID);
    object->m_tGraphID = tNextGraphPointID;
    object->o_Position = ai().game_graph().vertex(object->m_tGraphID)->level_point();
    object->m_tNodeID = ai().game_graph().vertex(object->m_tGraphID)->level_vertex_id();
}

IC void CALifeGraphRegistry::assign(CSE_ALifeMonsterAbstract *monster)
{
    monster->m_tNextGraphID = monster->m_tPrevGraphID = monster->m_tGraphID;
    monster->m_fDistanceToPoint = monster->m_fDistance;
    IGameGraph::const_iterator i,e;
    ai().game_graph().begin(monster->m_tNextGraphID,i,e);
    for (; i != e; ++i)
        if ((*i).distance() > monster->m_fDistance) {
            monster->m_fDistanceFromPoint = (*i).distance() - monster->m_fDistance;
            break;
        }
}

IC void CALifeGraphRegistry::set_process_time(const float &process_time)
{
    m_process_time = process_time;
    if (m_level)
        level().set_process_time(m_process_time);
}

IC CSE_ALifeCreatureActor *CALifeGraphRegistry::actor() const
{
    return (m_actor);
}

IC const CALifeGraphRegistry::GRAPH_REGISTRY &CALifeGraphRegistry::objects() const
{
    return (m_objects);
}

template <typename F>
IC void CALifeGraphRegistry::iterate_objects(GameGraph::_GRAPH_ID game_vertex_id, const F& f)
{
    iterate(((CGraphPointInfo&)(objects()[game_vertex_id])).objects(),f);
}

template <typename F, typename C>
IC void CALifeGraphRegistry::iterate(C &c, const F& f)
{
    c.update(f);
}
