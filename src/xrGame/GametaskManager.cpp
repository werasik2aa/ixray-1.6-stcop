#include "StdAfx.h"
#include "pch_script.h"
#include "GametaskManager.h"
#include "alife_registry_wrappers.h"
#include "../../xrUI/xrUIXmlParser.h"
#include "GameTask.h"
#include "Level.h"
#include "map_manager.h"
#include "map_location.h"
#include "Actor.h"
#include "UIGameSP.h"
#include "ui/UIPdaWnd.h"
#include "encyclopedia_article.h"
#include "ui/UIMapWnd.h"

shared_str g_active_task_id[eTaskTypeCount];

struct FindTaskByID{
    shared_str id;
    bool b_only_inprocess;
    FindTaskByID(const shared_str& s, bool search_only_inprocess):id(s),b_only_inprocess(search_only_inprocess){}
    bool operator () (const SGameTaskKey& key)
        {
            if (b_only_inprocess)
                return (id == key.task_id && (key.getGameTask() && key.getGameTask()->GetTaskState() == eTaskStateInProgress));
            else
                return (id==key.task_id);
        }
};

bool task_prio_pred(const SGameTaskKey& k1, const SGameTaskKey& k2)
{
    return k1.getGameTask() && k2.getGameTask() && k1.getGameTask()->m_priority > k2.getGameTask()->m_priority;
}

CGameTaskManager::CGameTaskManager()
{
    m_gametasks_wrapper = new CGameTaskWrapper();
    m_gametasks_wrapper->registry().init(0);// actor's id
    m_flags.zero();
    m_flags.set(eChanged, true);
    m_gametasks = nullptr;

    for (auto& taskId : g_active_task_id)
    {
        if (taskId.size())
        {
            CGameTask* t = HasGameTask(taskId, true);
            if (t)
                SetActiveTask(t);
        }
    }
}

CGameTaskManager::~CGameTaskManager()
{
    delete_data(m_gametasks_wrapper);
    for (auto& taskId : g_active_task_id)
        taskId = nullptr;
}

void CGameTaskManager::ResetStorage()
{
    m_net_snapshot.clear();
    m_gametasks.store(nullptr, std::memory_order_release);
}

void CGameTaskManager::ReleaseStorage()
{
    m_gametasks.store(&m_gametasks_wrapper->registry().objects_local(), std::memory_order_release);
}

vGameTasks& CGameTaskManager::GetGameTasks()
{
    vGameTasks* Selected = m_gametasks.load(std::memory_order_acquire);
    if (Selected == nullptr)
    {
        Selected = &m_gametasks_wrapper->registry().objects();
        m_gametasks.store(Selected, std::memory_order_release);
#ifdef DEBUG
        Msg("m_gametasks size=%d",Selected->size());
#endif // #ifdef DEBUG
    }

    return *Selected;
}

CGameTask* CGameTaskManager::HasGameTask(const shared_str& id, bool only_inprocess)
{
    FindTaskByID key(id, only_inprocess);
    vGameTasks_it it = std::find_if(GetGameTasks().begin(),GetGameTasks().end(),key);
    if (it!=GetGameTasks().end())
        return (*it).getGameTask();

    return 0;
}

CGameTask* CGameTaskManager::GiveGameTaskToActor(const shared_str& id,
    u32 timeToComplete, bool bCheckExisting /*= true*/, u32 timer_ttl /*= 0*/)
{
    if (OnClient())
        return HasGameTask(id, false);

    if (bCheckExisting && HasGameTask(id, false))
        return nullptr;
    CGameTask* t = new CGameTask(id);

    return GiveGameTaskToActor(t, timeToComplete, bCheckExisting, timer_ttl);
}

CGameTask* CGameTaskManager::GiveGameTaskToActor(CGameTask* t, u32 timeToComplete, bool bCheckExisting, u32 timer_ttl)
{
    if (OnClient())
    {
        CGameTask* existing = HasGameTask(t->m_ID, false);
        if (t != existing)
            delete t;
        return existing;
    }

    t->CommitScriptHelperContents();
    if (/* bCheckExisting &&*/ HasGameTask(t->m_ID, true))
    {
        Msg("! task [%s] already inprocess",t->m_ID.c_str());
        VERIFY2(0, make_string<const char*>("give_task : Task [%s] already inprocess!", t->m_ID.c_str()));
        return nullptr;
    }

    m_flags.set(eChanged, true);

    SGameTaskKey& key = GetGameTasks().emplace_back(t->m_ID);
    key.setGameTask(t);
    t->m_ReceiveTime = Level().GetGameTime();
    t->m_TimeToComplete = t->m_ReceiveTime + timeToComplete * 1000; //ms
    t->m_timer_finish = t->m_ReceiveTime + timer_ttl * 1000; //ms

    std::ranges::stable_sort(GetGameTasks(), task_prio_pred);

    ARTICLE_VECTOR& article_vector = Actor()->encyclopedia_registry->registry().objects();


    SGameTaskObjective *obj = nullptr;
    for (u32 i = 0; i < t->GetObjectivesCount(); ++i)
    {
        obj = &t->Objective(i);
        if (obj->m_article_id.size())
        {
            FindArticleByIDPred pred(obj->m_article_id);
            if (std::ranges::find_if(article_vector, pred) == article_vector.end())
            {
                CEncyclopediaArticle article;
                article.Load(obj->m_article_id);
                article_vector.push_back(ARTICLE_DATA(obj->m_article_id, Level().GetGameTime(), article.data()->articleType));
            }
        }

        if (obj->m_map_object_id!=ALife::INVALID_OBJECT_ID && obj->m_map_location.size() && obj->m_def_location_enabled)
        {
            CMapLocation* ml = Level().MapManager().AddMapLocation(obj->m_map_location, obj->m_map_object_id);
            ml->m_owner_task_id = t->m_ID;
            if (obj->m_map_hint.size())
                ml->SetHint(obj->m_map_hint);
            ml->DisablePointer();
            ml->SetSerializable(true);
        }
    }
    t->OnArrived();

    if (!m_flags.test(eMultipleTasks))
        SetActiveTask(t);
    else
    {
        const ETaskType taskType = t->GetTaskType();
        CGameTask* activeTask = ActiveTask(taskType);
        if (taskType == eTaskTypeStoryline || taskType == eTaskTypeAdditional)
        {
            if ((activeTask == nullptr) || (activeTask->m_priority > t->m_priority))
            {
                SetActiveTask(t);
            }
        }
    }

    //установить флажок необходимости прочтения тасков в PDA
    if (CurrentGameUI())
    {
        CurrentGameUI()->UpdatePda();
        CurrentGameUI()->PdaMenu()->PdaContentsChanged(pda_section::quests);
    }
    t->ChangeStateCallback();

    return t;
}

void CGameTaskManager::test_groid()
{
    int a = 0;
}

void CGameTaskManager::SetTaskState(CGameTask* t, ETaskState state, u16 objective_id /*= ROOT_TASK_OBJECTIVE*/)
{
    if (OnClient())
        return;

    PROF_EVENT("CGameTaskManager::SetTaskState");
    m_flags.set(eChanged, true);

    ETaskType type = eTaskTypeStoryline;
    if (m_flags.test(eMultipleTasks))
        type = t->GetTaskType();

    if (objective_id == ROOT_TASK_OBJECTIVE)
    {
        for (int i = 0; i < t->GetObjectivesCount(); ++i)
        {
            SGameTaskObjective* o = &t->Objective(i);
            CMapLocation* ml = o->LinkedMapLocation();
            if (((state == eTaskStateFail) || (state == eTaskStateCompleted)) && ml)
            {
                Level().MapManager().RemoveMapLocation(o->m_map_location, o->m_map_object_id);
                o->m_map_location = nullptr;
                o->m_map_object_id = ALife::INVALID_OBJECT_ID;
            }
        }
    }
    else
    {
        SGameTaskObjective* o = &t->Objective(objective_id);
        CMapLocation* ml = o->LinkedMapLocation();
        if (((state == eTaskStateFail) || (state == eTaskStateCompleted)) && ml)
        {
            Level().MapManager().RemoveMapLocation(o->m_map_location, o->m_map_object_id);
            o->m_map_location = nullptr;
            o->m_map_object_id = ALife::INVALID_OBJECT_ID;
        }
    }
    t->SetTaskState(state, objective_id);

    const bool isRoot = objective_id == ROOT_TASK_OBJECTIVE;
    const bool isActiveObj = t->ActiveObjectiveIdx() == objective_id;

    CGameTask* pActiveTask = ActiveTask();
    if ((pActiveTask && ((isRoot || !t->HasObjectiveInProgress()) && ActiveTask() == t)))
    {
        g_active_task_id[type] = "";
    }
    else if (isRoot && !t->HasObjectiveInProgress())
    {
        // we must be sure that we clear current task and our current task was completed fully
        if (g_active_task_id[type] == t->m_ID)
        {
            g_active_task_id[type] = "";

            // sadly we can't obtain active task since we finished it off
            if (!pActiveTask)
            {
                vGameTasks& tasks = GetGameTasks();

                for (SGameTaskKey& task : tasks)
                {
                    if (task.getGameTask())
                    {
                        CGameTask* pTask = task.getGameTask();

                        bool isAvaiable = pTask->HasObjectiveInProgress();

                        if (isAvaiable)
                        {
                            SetActiveTask(pTask);
                            break;
                        }
                    }
                }
            }
        }
    }
    else if (!isRoot && isActiveObj && objective_id != t->GetObjectivesCount(true))
    { // not last objective
        t->SetActiveObjective(objective_id + 1);
    }

    if (CurrentGameUI())
    {
        CurrentGameUI()->UpdatePda();
        CurrentGameUI()->PdaMenu()->PdaContentsChanged(pda_section::quests);
    }
}

void CGameTaskManager::SetTaskState(const shared_str& id, ETaskState state, u16 objective_id /*= ROOT_TASK_OBJECTIVE*/)
{
    const bool objectiveSpecified = objective_id != ROOT_TASK_OBJECTIVE;
    CGameTask* t = HasGameTask(id, objectiveSpecified);
    if (!t)
    {
        Msg("! actor does not has task [%s]%s", *id, objectiveSpecified ? "" : " or it is completed");
        return;
    }
    SetTaskState(t, state, objective_id);
}

void CGameTaskManager::UpdateTasks()
{
    if (Device.Paused())
        return;

    PROF_EVENT("CGameTaskManager::UpdateTasks");

    Level().MapManager().DisableAllPointers();

    if (GetGameTasks().empty())
        return;


    if (OnServer())
    {
        typedef buffer_vector<SGameTaskKey> Tasks;
        Tasks tasks(
            _alloca(GetGameTasks().size() * sizeof(SGameTaskKey)), GetGameTasks().size(), GetGameTasks().begin(), GetGameTasks().end());

        for (const SGameTaskKey& taskKey : tasks)
        {
            CGameTask* const t = taskKey.getGameTask();
            if (t->GetTaskState() != eTaskStateInProgress)
                continue;

            const auto objectives = t->GetObjectivesCount();
            for (u16 i = 0; i < objectives; ++i)
            {
                SGameTaskObjective& obj = t->Objective(i);
                if (obj.GetTaskState() != eTaskStateInProgress)
                    continue;

                ETaskState const state = obj.UpdateState();

                if ((state == eTaskStateFail) || (state == eTaskStateCompleted))
                    SetTaskState(t, state, i);
            }
        }
    }

    CMapLocation* userNavigationLocation = Level().MapManager().GetActiveUserNavigationLocation();
    if (userNavigationLocation)
    {
        userNavigationLocation->EnablePointer();
    }
    else
    {
        for (int i = 0; i < eTaskTypeCount; ++i)
        {
            CGameTask* activeTask = ActiveTask(static_cast<ETaskType>(i));
            if (activeTask)
            {
                SGameTaskObjective obj = activeTask->ActiveObjective();
                CMapLocation* ml = obj.LinkedMapLocation();
                if (ml && !ml->PointerEnabled())
                    ml->EnablePointer();
            }
        }
    }

    if (m_flags.test(eChanged))
        UpdateActiveTask();
}


void CGameTaskManager::UpdateActiveTask()
{
    std::stable_sort(GetGameTasks().begin(), GetGameTasks().end(), task_prio_pred);

    bool bHasSpotPointer = false;

    for (u32 tType = eTaskTypeStoryline; tType < eTaskTypeCount; ++tType)
    {
        CGameTask* activeTask = ActiveTask(static_cast<ETaskType>(tType));
        if (!activeTask)
        {
            CGameTask* frontTask = IterateGet(nullptr, eTaskStateInProgress, static_cast<ETaskType>(tType), true);
            if (frontTask)
                SetActiveTask(frontTask);
        }
        else
        {
            if (activeTask->Objective(0).GetTaskState() != eTaskStateInProgress)
                continue;

            for (u32 i = 0; i < activeTask->GetObjectivesCount(); ++i)
            {
                SGameTaskObjective& obj = activeTask->Objective(i);

                if (i == 0)
                    continue;

                //1-st enable hidden locations
                if (OnServer() && (!obj.m_def_location_enabled) &&
                    (obj.GetTaskState() == eTaskStateInProgress) &&
                    (activeTask->Objective(i - 1).GetTaskState() == eTaskStateCompleted))
                {
                    if (obj.m_map_object_id != ALife::INVALID_OBJECT_ID && *obj.m_map_location)
                    {
                        CMapLocation* ml = Level().MapManager().AddMapLocation(obj.m_map_location, obj.m_map_object_id);
                        ml->m_owner_task_id = activeTask->m_ID;
                        if (obj.m_map_hint.size())
                            ml->SetHint(obj.m_map_hint);
                        ml->DisablePointer();
                        ml->SetSerializable(true);
                    }
                }
                bHasSpotPointer = bHasSpotPointer || (ActiveObjective() == &activeTask->Objective(i));
            }
        }
    }
    // highlight new spot pointer
    if (!bHasSpotPointer)
    {
        bool bDone =false;
        for (u32 tType = eTaskTypeStoryline; tType < eTaskTypeCount; ++tType)
        {
            CGameTask* activeTask = ActiveTask(static_cast<ETaskType>(tType));

            if (!activeTask || activeTask->Objective(0).GetTaskState()!=eTaskStateInProgress)
                continue;

            for (u16 i = 0; (i < activeTask->GetObjectivesCount())&&(!bDone) ;++i)
            {
                if ((i == 0) || (activeTask->Objective(i).GetTaskState() != eTaskStateInProgress))
                    continue;

                SetActiveTask(activeTask);
                activeTask->SetActiveObjective(i);
                bDone = true;
            }
        }
    }

    m_flags.set(eChanged, false);
    m_actual_frame = Device.dwFrame;
}

CGameTask* CGameTaskManager::ActiveTask(ETaskType type)
{
    ETaskType t = eTaskTypeStoryline;
    if (m_flags.test(eMultipleTasks))
        t = type;

    shared_str& t_id = g_active_task_id[t];

    if (!t_id.size())
        return nullptr;

    return HasGameTask(t_id, true);
}
/*
void CGameTaskManager::SetActiveTask(const shared_str& id, ETaskType type)
{
    ETaskType t = eTaskTypeStoryline;
    if (m_flags.test(eMultipleTasks))
        t = type;

    g_active_task_id[t] = id;
    m_flags.set(eChanged, true);
    m_read = true;
}*/

void CGameTaskManager::SetActiveTask(CGameTask* task, u16 objective_id)
{
    VERIFY(task);
    if (task)
    {
        ETaskType type = eTaskTypeStoryline;
        if (m_flags.test(eMultipleTasks))
            type = task->GetTaskType();

        g_active_task_id[type] = task->m_ID;
        task->SetActiveObjective(objective_id);


        Level().MapManager().DisableAllPointers();
        if (ActiveObjective() && !Level().MapManager().HasActiveUserNavigationLocation())
        {
            CMapLocation* ml = ActiveObjective()->LinkedMapLocation();
            if (ml)
                ml->EnablePointer();
        }
        m_flags.set(eChanged, true);
        task->m_read = true;
    }
}

void CGameTaskManager::SetActiveTask(CGameTask* task)
{
    SetActiveTask(task, task->ActiveObjectiveIdx());
}

CUIMapWnd* GetMapWnd();

void CGameTaskManager::MapLocationRelcase(CMapLocation* ml)
{
    if (!ml)
        return;

    CUIMapWnd* mwnd = GetMapWnd();
    if (mwnd)
        mwnd->MapLocationRelcase(ml);

    for (const auto& key : GetGameTasks())
    {
        CGameTask* task = key.getGameTask();
        if (!task)
            continue;
        for (u16 i = 0; i < task->GetObjectivesCount(); ++i)
        {
            auto& objective = task->Objective(i);
            if (objective.m_linked_map_location == ml || objective.LinkedMapLocation() == ml)
                objective.RemoveMapLocations(true);
        }
    }
}

CGameTask* CGameTaskManager::HasGameTask(const CMapLocation* ml, bool only_inprocess)
{
    vGameTasks_it it = GetGameTasks().begin();
    vGameTasks_it it_e = GetGameTasks().end();

    for (; it!=it_e; ++it)
    {
        CGameTask* gt = (*it).getGameTask();
        if (gt->LinkedMapLocation()==ml)
        {
            if (only_inprocess && gt->GetTaskState()!=eTaskStateInProgress)
                continue;

            return gt;
        }
    }
    return nullptr;
}

CGameTask* CGameTaskManager::IterateGet(CGameTask* t, ETaskState state, ETaskType type, bool bForward)
{
    vGameTasks& v = GetGameTasks();
    u32 cnt = (u32)v.size();
    for (u32 i=0; i<cnt; ++i)
    {
        CGameTask* gt = v[i].getGameTask();
        if (gt==t || nullptr==t)
        {
            bool allow;
            if (bForward)
            {
                if (t) ++i;
                allow = i < cnt;
            }else
            {
                allow = (i>0) && (--i >= 0);
            }
            if (allow)
            {
                CGameTask* found = v[i].getGameTask();
                if (found->GetTaskState() == state && found->GetTaskType() == type)
                    return found;
                else
                    return IterateGet(found, state, type, bForward);
            }else
                return nullptr;
        }
    }
    return nullptr;
}

u32 CGameTaskManager::GetTaskIndex(CGameTask* t, ETaskState state, ETaskType type)
{
    if (!t)
    {
        return 0;
    }

    vGameTasks& v = GetGameTasks();
    u32 cnt = (u32)v.size();
    u32 res = 0;
    for (u32 i = 0; i < cnt; ++i)
    {
        CGameTask* gt = v[i].getGameTask();
        if (gt->GetTaskType() == type && gt->GetTaskState() == state)
        {
            ++res;
            if (gt == t)
            {
                return res;
            }
        }
    }
    return 0;
}

u32 CGameTaskManager::GetTaskCount(ETaskState state, ETaskType type)
{
    vGameTasks& v = GetGameTasks();
    u32 cnt = (u32)v.size();
    u32 res = 0;
    for (u32 i = 0; i < cnt; ++i)
    {
        CGameTask* gt = v[i].getGameTask();
        if (gt->GetTaskType() == type && gt->GetTaskState() == state)
        {
            ++res;
        }
    }
    return res;
}

constexpr const char* sTaskStates[] =
{
    "TaskStateFail",
    "TaskStateInProgress",
    "TaskStateCompleted",
    "TaskStateDummy"
};
constexpr const char* sTaskTypes[] =
{
    "TaskTypeStoryline",
    "TaskTypeAdditional",
    "TaskTypeInsignificant",
};

bool CGameTaskManager::net_Export(NET_Packet& P, bool onlyChanged)
{
    xrCriticalSectionGuard guard(Level().MapManager().UpdateCS);
    const u32 start = P.w_tell();
    const auto& tasks = GetGameTasks();
    const u32 count = u32(std::count_if(tasks.begin(), tasks.end(),
        [](const SGameTaskKey& key) { return key.getGameTask() != nullptr; }));
    P.w_u32(count);
    for (const auto& key : tasks)
    {
        if (!key.getGameTask())
            continue;
        key.getGameTask()->net_Export(P);
        if (P.w_tell() > NET_PacketSizeLimit - 32)
            return false;
    }

    if (onlyChanged)
    {
        const u8* data = P.B.data.data() + start;
        const size_t size = P.B.data.size() - start;
        if (m_net_snapshot.size() == size && !memcmp(m_net_snapshot.data(), data, size))
            return false;
        m_net_snapshot.assign(data, data + size);
    }
    return true;
}

void CGameTaskManager::net_Import(NET_Packet& P)
{
    xrCriticalSectionGuard guard(Level().MapManager().UpdateCS);
    if (P.r_elapsed() < sizeof(u32))
        return;
    const u32 count = P.r_u32();
    if (count > P.r_elapsed() / 64)
        return;

    const u8* cursor = P.B.data.data() + P.r_tell();
    const u8* end = P.B.data.data() + P.B.data.size();
    const auto skipString = [&]()
    {
        const auto* terminator = static_cast<const u8*>(memchr(cursor, 0, end - cursor));
        if (!terminator)
            return false;
        cursor = terminator + 1;
        return true;
    };
    const auto skip = [&](size_t size)
    {
        if (size > size_t(end - cursor))
            return false;
        cursor += size;
        return true;
    };
    const auto skipObjective = [&]()
    {
        for (int i = 0; i < 6; ++i)
            if (!skipString())
                return false;
        return skip(16) && skipString() && skip(41);
    };
    for (u32 i = 0; i < count; ++i)
    {
        if (!skipString() || !skip(sizeof(u32)) || !skipObjective() || !skip(sizeof(u16)))
            return;
        u16 objectives;
        memcpy(&objectives, cursor - sizeof(objectives), sizeof(objectives));
        for (u16 j = 0; j < objectives; ++j)
            if (!skipObjective())
                return;
    }
    if (cursor != end)
        return;

    auto& tasks = GetGameTasks();
    // A task ID may occur several times; reuse each existing instance at most once.
    vGameTasks imported;
    imported.reserve(count);
    for (u32 i = 0; i < count; ++i)
    {
        shared_str id;
        P.r_stringZ(id);
        auto it = std::find_if(tasks.begin(), tasks.end(), [&id](const SGameTaskKey& key)
        {
            return key.getGameTask() && key.task_id == id;
        });

        CGameTask* task;
        if (it != tasks.end())
        {
            task = it->getGameTask();
            tasks.erase(it);
        }
        else
        {
            task = new CGameTask();
            task->m_ID = id;
        }

        task->net_Import(P);
        imported.emplace_back(id).setGameTask(task);
    }
    for (auto& key : tasks)
        key.destroy();
    tasks.swap(imported);

    m_flags.set(eChanged, true);
    if (CurrentGameUI())
    {
        CurrentGameUI()->UpdatePda();
        CurrentGameUI()->PdaMenu()->PdaContentsChanged(pda_section::quests);
    }
}

void CGameTaskManager::DumpTasks()
{
    for (auto& it : GetGameTasks())
    {
        const CGameTask* gt = it.getGameTask();
        Msg(" ID=[%s] state=[%s] prio=[%d] ",
            gt->m_ID.c_str(),
            sTaskTypes[gt->GetTaskType()],
            sTaskStates[gt->GetTaskState()],
            gt->m_priority);
    }
}

CGameTaskManager* get_task_manager() { return Level().GameTaskManager(); }

void CGameTaskManager::script_register(lua_State* pState)
{
    if (pState)
    {
        luabind::module(pState)
            [
                // register class
                luabind::class_<CGameTaskManager>("game_task_manager")
                    .def("give_task", (CGameTask* (CGameTaskManager::*)(CGameTask*, u32, bool, u32))(&CGameTaskManager::GiveGameTaskToActor)),

                // register globals
                luabind::def("get_game_task_manager", get_task_manager)
            ];
    }
}

SGameTaskObjective* CGameTaskManager::ActiveObjective()
{
    CGameTask* t = ActiveTask();

    return (t) ? &t->ActiveObjective() : nullptr;
}
