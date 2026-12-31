////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_simulator_base.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator base class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "random32.h"
#include "alife_space.h"
#include "game_graph_space.h"
#include "../xrServerEntities/object_interfaces.h"
#include "../xrCore/client_id.h"

class xrServer;
class CALifeSimulatorHeader;
class CALifeTimeManager;
class CALifeSpawnRegistry;
class CALifeObjectRegistry;
class CALifeGraphRegistry;
class CALifeScheduleRegistry;
class CALifeStoryRegistry;
class CALifeSmartTerrainRegistry;
class CALifeGroupRegistry;
class CALifeRegistryContainer;

class CSE_Abstract;
class CSE_ALifeObject;
class CSE_ALifeDynamicObject;
class CSE_ALifeGroupAbstract;
class CSE_ALifeCreatureAbstract;
class CSE_ALifeMonsterAbstract;

class CALifeSimulatorBase :
    public IPureDestroyableObject
{
protected:
    xrServer *m_server;
    CALifeSimulatorHeader *m_header;
    CALifeTimeManager *m_time_manager;
    CALifeSpawnRegistry *m_spawns;
    CALifeObjectRegistry *m_objects;
    CALifeGraphRegistry *m_graph_objects;
    CALifeScheduleRegistry *m_scheduled;
    CALifeStoryRegistry *m_story_objects;
    CALifeSmartTerrainRegistry *m_smart_terrains;
    CALifeGroupRegistry *m_groups;
    CALifeRegistryContainer *m_registry_container;
    CRandom32 m_random;
    bool m_initialized;
    shared_str *m_server_command_line;
    bool m_can_register_objects;
    // temp
    ALife::SCHEDULE_P_VECTOR m_tpaCombatGroups[2];

public:
    IC CALifeSimulatorHeader &header();
    IC CALifeTimeManager &time();
    IC CALifeSpawnRegistry &spawns();
    IC CALifeObjectRegistry &objects();
    IC CALifeStoryRegistry &story_objects();
    IC CALifeSmartTerrainRegistry &smart_terrains();
    IC CALifeGroupRegistry &groups();
    IC void can_register_objects(const bool &value);
    IC const bool &can_register_objects() const;


    IC CALifeGraphRegistry &graph();
    IC CALifeScheduleRegistry &scheduled();
    IC CALifeTimeManager &time_manager();
    IC CALifeRegistryContainer &registry() const;

public:
                                                CALifeSimulatorBase(xrServer *server, const char* section);
    virtual ~CALifeSimulatorBase() override;
    virtual void destroy() override;
    IC bool initialized() const;
    IC const CALifeSimulatorHeader &header() const;
    IC const CALifeTimeManager &time() const;
    IC const CALifeSpawnRegistry &spawns() const;
    IC const CALifeObjectRegistry &objects() const;
    IC const CALifeGraphRegistry &graph() const;
    IC const CALifeScheduleRegistry &scheduled() const;
    IC const CALifeStoryRegistry &story_objects() const;
    IC const CALifeSmartTerrainRegistry &smart_terrains() const;
    IC const CALifeGroupRegistry &groups() const;
    IC CRandom32 &random();
    IC xrServer &server() const;
    IC const CALifeTimeManager &time_manager() const;
    IC shared_str *server_command_line() const;
    template <typename T>
    IC T &registry(T *t) const;

protected:
            void unload();
    virtual void reload(const char* section);
    IC void setup_command_line(shared_str *command_line);
            void assign_death_position(CSE_ALifeCreatureAbstract *tpALifeCreatureAbstract, GameGraph::_GRAPH_ID tGraphID, CSE_ALifeSchedulable *tpALifeSchedulable = 0);
    virtual void setup_simulator(CSE_ALifeObject *object) = 0;

public:
    struct SSpawnIdentity
    {
        ALife::_STORY_ID StoryId = INVALID_STORY_ID;
        shared_str ScriptStoryId;
        u64 Guid = 0;
    };

            void register_object(CSE_ALifeDynamicObject *object, bool add_object = false);
            void unregister_object(CSE_ALifeDynamicObject *object, bool alife_query = true);
            void set_offline(ALife::_OBJECT_ID id);
            u32 net_Export(NET_Packet& P, u32 start, u32 end) const;
            void net_Import(NET_Packet& P);
            void OnEvent(ALife::_OBJECT_ID dest, u16 type, NET_Packet& P, u32 time, ClientID sender);
            void release(CSE_Abstract *object, bool alife_query = true);
            void create(CSE_ALifeDynamicObject *&object, CSE_ALifeDynamicObject *spawn_object, const ALife::_SPAWN_ID &spawn_id);
            void create(CSE_ALifeObject *object);
            CSE_Abstract *create(CSE_ALifeGroupAbstract *object, CSE_ALifeDynamicObject *j);
            CSE_Abstract *spawn_item(const char* section, const Fvector& position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID parent_id, bool registration = true, const char* build = nullptr, const SSpawnIdentity* identity = nullptr);
            CSE_Abstract *spawn_item_online(const char* section, const Fvector& position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ClientID clientID, const SSpawnIdentity* identity = nullptr);
            void append_item_vector(ALife::OBJECT_VECTOR &tObjectVector, ALife::ITEM_P_VECTOR &tItemList);
            shared_str level_name() const;
    void kill_entity(CSE_ALifeMonsterAbstract* monster, const GameGraph::_GRAPH_ID& vertex, CSE_ALifeSchedulable* schedulable);
            void on_death(CSE_Abstract *killed, CSE_Abstract *killer);

private:
            void replicate_offline(CSE_ALifeDynamicObject* object);
            CSE_Abstract *spawn_item_impl(const char* section, const Fvector& position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID parent_id, bool registration, const char* build, const SSpawnIdentity* identity, const ClientID* onlineClient);

public:
    ALife::ITEM_P_VECTOR m_temp_item_vector;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_simulator_base.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator base inline functions
////////////////////////////////////////////////////////////////////////////

#include "alife_registry_container.h"

IC bool CALifeSimulatorBase::initialized() const
{
    return (m_initialized);
}

IC const CALifeSimulatorHeader &CALifeSimulatorBase::header() const
{
    VERIFY(initialized());
    VERIFY(m_header);
    return (*m_header);
}

IC const CALifeTimeManager &CALifeSimulatorBase::time() const
{
    VERIFY(initialized());
    VERIFY(m_time_manager);
    return (*m_time_manager);
}

IC const CALifeSpawnRegistry &CALifeSimulatorBase::spawns() const
{
    VERIFY(initialized());
    VERIFY(m_spawns);
    return (*m_spawns);
}

IC const CALifeObjectRegistry &CALifeSimulatorBase::objects() const
{
    VERIFY(initialized());
    VERIFY(m_objects);
    return (*m_objects);
}

IC const CALifeGraphRegistry &CALifeSimulatorBase::graph() const
{
    VERIFY(initialized());
    VERIFY(m_graph_objects);
    return (*m_graph_objects);
}

IC const CALifeScheduleRegistry &CALifeSimulatorBase::scheduled() const
{
    VERIFY(initialized());
    VERIFY(m_scheduled);
    return (*m_scheduled);
}

IC const CALifeStoryRegistry &CALifeSimulatorBase::story_objects() const
{
    VERIFY(initialized());
    VERIFY(m_story_objects);
    return (*m_story_objects);
}

IC const CALifeSmartTerrainRegistry &CALifeSimulatorBase::smart_terrains() const
{
    VERIFY(initialized());
    VERIFY(m_smart_terrains);
    return (*m_smart_terrains);
}

IC const CALifeGroupRegistry &CALifeSimulatorBase::groups() const
{
    VERIFY(initialized());
    VERIFY(m_groups);
    return (*m_groups);
}

IC CALifeSimulatorHeader &CALifeSimulatorBase::header()
{
    VERIFY(initialized());
    VERIFY(m_header);
    return (*m_header);
}

IC CALifeTimeManager &CALifeSimulatorBase::time()
{
    VERIFY(initialized());
    VERIFY(m_time_manager);
    return (*m_time_manager);
}

IC CALifeSpawnRegistry &CALifeSimulatorBase::spawns()
{
    VERIFY(initialized());
    VERIFY(m_spawns);
    return (*m_spawns);
}

IC CALifeObjectRegistry &CALifeSimulatorBase::objects()
{
    VERIFY(initialized());
    VERIFY(m_objects);
    return (*m_objects);
}

IC CALifeGraphRegistry &CALifeSimulatorBase::graph()
{
    VERIFY(initialized());
    VERIFY(m_graph_objects);
    return (*m_graph_objects);
}

IC CALifeScheduleRegistry &CALifeSimulatorBase::scheduled()
{
    VERIFY(initialized());
    VERIFY(m_scheduled);
    return (*m_scheduled);
}

IC CALifeStoryRegistry &CALifeSimulatorBase::story_objects()
{
    VERIFY(initialized());
    VERIFY(m_story_objects);
    return (*m_story_objects);
}

IC CALifeSmartTerrainRegistry &CALifeSimulatorBase::smart_terrains()
{
    VERIFY(initialized());
    VERIFY(m_smart_terrains);
    return (*m_smart_terrains);
}

IC CALifeGroupRegistry &CALifeSimulatorBase::groups()
{
    VERIFY(initialized());
    VERIFY(m_groups);
    return (*m_groups);
}

IC CALifeRegistryContainer &CALifeSimulatorBase::registry() const
{
    VERIFY(initialized());
    VERIFY(m_registry_container);
    return (*m_registry_container);
}

IC CRandom32 &CALifeSimulatorBase::random()
{
    return (m_random);
}

IC void CALifeSimulatorBase::setup_command_line(shared_str *command_line)
{
    m_server_command_line = command_line;
}

IC xrServer &CALifeSimulatorBase::server() const
{
    VERIFY(m_server);
    return (*m_server);
}

IC CALifeTimeManager &CALifeSimulatorBase::time_manager()
{
    VERIFY(initialized());
    VERIFY(m_time_manager);
    return (*m_time_manager);
}

IC const CALifeTimeManager &CALifeSimulatorBase::time_manager() const
{
    VERIFY(initialized());
    VERIFY(m_time_manager);
    return (*m_time_manager);
}

IC shared_str *CALifeSimulatorBase::server_command_line() const
{
    VERIFY(m_server_command_line);
    return (m_server_command_line);
}

template <typename T>
IC T& CALifeSimulatorBase::registry(T* t) const
{
    return registry().get<T>();
}

IC void CALifeSimulatorBase::can_register_objects(const bool &value)
{
    VERIFY(m_can_register_objects != value);
    m_can_register_objects = value;
}

IC const bool &CALifeSimulatorBase::can_register_objects() const
{
    return (m_can_register_objects);
}
