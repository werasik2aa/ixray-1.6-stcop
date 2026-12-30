////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_space.h
//	Created 	: 12.11.2003
//  Modified 	: 12.11.2003
//	Author		: Dmitriy Iassenev
//	Description : AI space class
////////////////////////////////////////////////////////////////////////////

#pragma once

class CGameGraph;
class CGameLevelCrossTable;
class CLevelGraph;
class CGraphEngine;
class CEF_Storage;
class CALifeSimulator;
class CCoverManager;
class CScriptEngine;
class CPatrolPathStorage;
class CStalkerAnimationDataStorage;
class moving_objects;

namespace doors {
    class manager;
} // namespace doors

class CAI_Space {
private:
    friend class CALifeSimulator;
    friend class CALifeGraphRegistry;
    friend class CALifeSpawnRegistry;
    friend class CALifeSpawnRegistry;
    friend class CLevel;

private:
    IGameGraph *m_game_graph;
    ILevelGraph *m_level_graph;
    CEF_Storage *m_ef_storage;
    CALifeSimulator *m_alife_simulator;
    CCoverManager *m_cover_manager;
    CPatrolPathStorage *m_patrol_path_storage;
    moving_objects *m_moving_objects;
    // Lazily created (see doors()): mutable for the const accessor.
    mutable doors::manager *m_doors_manager;
    CScriptEngine* m_script_engine;
    xr_shared_ptr<CScriptEngine> SharedScriptEngine;
    CStalkerAnimationDataStorage* AnimationData = nullptr;
    bool m_owns_script_engine;
    bool m_alife_borrowed = false;
    bool m_game_graph_enabled = true;
    bool m_cross_table_enabled = true;
    IGameLevelCrossTable m_empty_cross_table;
    xr_unique_ptr<IReader> GameGraphData;
    xr_vector<u8> GameGraphBytes;
    mutable xr_unique_ptr<IGameGraph> EmptyGameGraph;
    mutable CLevelGraph* EmptyLevelGraph = nullptr;

private:
            void load(const char* level_name);
            void unload(bool reload = false);
            void unload_level_graph();
            void patrol_path_storage_raw(IReader &stream);
            void patrol_path_storage(IReader &stream);
            void patrol_path_storage(CPatrolPathStorage *Storage);
            void patrol_path_storage_from_editor();
            void set_alife(CALifeSimulator *alife_simulator);
            void game_graph(IGameGraph *game_graph);
            void destroy_game_graph(); // for MP

public:
                                        CAI_Space();
            void StartLevelPreload(const shared_str& LevelName);
            void DropLevelPreload();
    virtual ~CAI_Space();
            void init(bool dedicatedScriptEngine = false);
            void SetAlifeBorrowed(CALifeSimulator* simulator);
            void SetSharedScriptEngine(xr_shared_ptr<CScriptEngine> engine) { SharedScriptEngine = std::move(engine); }
            xr_shared_ptr<CScriptEngine> GetSharedScriptEngine() const { return SharedScriptEngine; }
            bool LoadGameGraph(IReader& stream);
            bool BindCurrentLevel(const char* levelName);
            void UnloadGameGraph();
            void SetGameGraphEnabled(bool enabled);
            void SetCrossTableEnabled(bool enabled) { m_cross_table_enabled = enabled; }
    IC CScriptEngine* get_script_engine() const { return m_script_engine; }
    IC IGameGraph &game_graph() const;
    IC IGameGraph *get_game_graph() const;
    IC ILevelGraph &level_graph() const;
    IC const ILevelGraph *get_level_graph() const;
            const IGameLevelCrossTable &cross_table() const;
            const IGameLevelCrossTable *get_cross_table() const;
    IC const CPatrolPathStorage &patrol_paths() const;
    IC CEF_Storage &ef_storage() const;
    IC CALifeSimulator &alife() const;
    IC CALifeSimulator *get_alife() const;
    IC const CCoverManager &cover_manager() const;
    IC CScriptEngine &script_engine() const;
    IC moving_objects &moving_objects() const;
    IC CStalkerAnimationDataStorage& animation_data() const;
    // Out-of-line (ai_space.cpp): lazily created, needs the full type.
            doors::manager& doors() const;
    IC CPatrolPathStorage& patrol_paths_raw();

#ifdef DEBUG
            void validate(const u32 level_id) const;
#endif
};

IC CAI_Space &ai();

extern CAI_Space *g_ai_space;

////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_space.h
//	Created 	: 12.11.2003
//  Modified 	: 25.11.2003
//	Author		: Dmitriy Iassenev
//	Description : AI space class inline functions
////////////////////////////////////////////////////////////////////////////

#include "../xrScripts/script_engine.h"
#include "../xrEngine/IGame_ObjectPool.h"
#include "level_graph.h"

namespace ai_space_detail
{
#if defined(IXRAY_UNIT_TEST)
    // A test may run in a loaded level. Never publish its temporary AI
    // space to the level or to workers that still use the real session.
    inline thread_local CAI_Space* SelfTestSpace = nullptr;
#endif

    class CEmptyGameGraph final : public IGameGraph
    {
    public:
        CEmptyGameGraph()
        {
            m_header.m_version = 0;
            m_header.m_vertex_count = 0;
            m_header.m_edge_count = 0;
            m_header.m_death_point_count = 0;
            m_header.m_levels.clear();
            m_nodes = nullptr;
            m_edges = nullptr;
            m_cross_tables = nullptr;
            m_current_level_some_vertex_id = _GRAPH_ID(-1);
            m_enabled.clear();
            m_emptyCrossTable.m_tpaCrossTable = nullptr;
            m_emptyCrossTable.m_tCrossTableHeader.dwNodeCount = 0;
            m_emptyCrossTable.m_tCrossTableHeader.dwGraphPointCount = 0;
            m_current_level_cross_table = &m_emptyCrossTable;
        }
        void set_current_level(u32) override {}

    private:
        IGameLevelCrossTable m_emptyCrossTable;
    };
}

IC IGameGraph &CAI_Space::game_graph() const
{
    if (m_game_graph)
        return (*m_game_graph);

    if (!EmptyGameGraph)
        EmptyGameGraph.reset(new ai_space_detail::CEmptyGameGraph());
    return *EmptyGameGraph;
}

IC IGameGraph *CAI_Space::get_game_graph() const
{
    return m_game_graph_enabled ? m_game_graph : nullptr;
}

IC ILevelGraph &CAI_Space::level_graph() const
{
    if (m_level_graph)
        return (*m_level_graph);

    if (!EmptyLevelGraph)
        EmptyLevelGraph = new CLevelGraph(CLevelGraph::EmptyTag{});
    return *EmptyLevelGraph;
}

IC const ILevelGraph *CAI_Space::get_level_graph() const
{
    return (m_level_graph);
}

IC CEF_Storage &CAI_Space::ef_storage() const
{
    VERIFY(m_ef_storage);
    return (*m_ef_storage);
}

IC CALifeSimulator &CAI_Space::alife() const
{
    VERIFY(m_alife_simulator);
    return (*m_alife_simulator);
}

IC CALifeSimulator *CAI_Space::get_alife() const
{
    return (m_alife_simulator);
}

IC const CCoverManager &CAI_Space::cover_manager() const
{
    VERIFY(m_cover_manager);
    return (*m_cover_manager);
}

IC CScriptEngine &CAI_Space::script_engine() const
{
    VERIFY2(!IGame_ObjectPool::IsParallelLoad(), "Primary-thread work in a parallel CObject::Load: queue it with IGame_ObjectPool::RunOnPrimaryThread");
    if (m_script_engine)
        return *m_script_engine;
    VERIFY(g_pScriptEngine);
    return *g_pScriptEngine;
}

IC const CPatrolPathStorage &CAI_Space::patrol_paths() const
{
    VERIFY(m_patrol_path_storage);
    return (*m_patrol_path_storage);
}

IC CStalkerAnimationDataStorage& CAI_Space::animation_data() const
{
    VERIFY(AnimationData);
    return *AnimationData;
}

IC moving_objects &CAI_Space::moving_objects() const
{
    VERIFY(m_moving_objects);
    return (*m_moving_objects);
}

IC CAI_Space &ai()
{
#if defined(IXRAY_UNIT_TEST)
    if (ai_space_detail::SelfTestSpace != nullptr)
    {
        return *ai_space_detail::SelfTestSpace;
    }
#endif
    if (g_pGameLevel != nullptr && g_pGameLevel->Services.AI != nullptr)
        return *g_pGameLevel->Services.AI;
    if (!g_ai_space) {
        g_ai_space = new CAI_Space();
        g_ai_space->init();
    }
    if (g_pGameLevel != nullptr && !g_pGameLevel->IsParallel())
        g_pGameLevel->Services.AI = g_ai_space;
    return (*g_ai_space);
}

IC CPatrolPathStorage& CAI_Space::patrol_paths_raw()
{
    VERIFY(m_patrol_path_storage);
    return *m_patrol_path_storage;
}
