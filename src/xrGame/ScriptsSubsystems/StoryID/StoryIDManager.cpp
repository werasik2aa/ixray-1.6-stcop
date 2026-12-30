#include "StdAfx.h"
#include "ScriptsSubsystems/StoryID/StoryIDManager.h"

#include "alife_object_registry.h"
#include "alife_simulator.h"
#include "xrServer.h"
#include "xrMessages.h"

CScriptStoryIDManager& CScriptStoryIDManager::GetInstance()
{
    static CScriptStoryIDManager instance;
    return instance;
}

void CScriptStoryIDManager::VerifiedRegisterObject(CSE_Abstract* se_obj)
{
    auto& self = CScriptStoryIDManager::GetInstance();
    {
        if (auto Casted = smart_cast<CSE_ALifeDynamicObject*>(se_obj); Casted && Casted->m_script_story_ID.size())
        {
            self.Register(se_obj->ID, Casted->m_script_story_ID);
            return;
        }
    }
    auto& ini = se_obj->spawn_ini();
    if (ini.section_exist("story_object"))
    {
        const char* key;
        const char* value;
        if (!ini.r_line("story_object", 0, &key, &value) || !key)
        {
            R_ASSERT3(false, "There is no 'story_id' field in [story_object] section :object", se_obj->name());
        }
        if (value)
        {
            self.Register(se_obj->ID, value);
        }
        return;
    }
    auto story_id = pSettings->read_if_exists<str_c>(se_obj->name(), "story_id", nullptr);
    if (story_id)
    {
        self.Register(se_obj->ID, story_id);
    }
}

namespace ScriptStoryIDManager
{

    ALife::_OBJECT_ID get(CScriptStoryIDManager& manager, const char* story_id)
    {
       return manager.GetID(story_id);
    }

    const char* get_story_id(CScriptStoryIDManager& manager, ALife::_OBJECT_ID id)
    {
       return manager.GetID(id);
    }

    void Register(CScriptStoryIDManager& manager, ALife::_OBJECT_ID obj_id, const char* story_id, bool registered)
    {
        manager.Register(obj_id, story_id);
    }

    bool IsEngineImplementation()
    {
        return true;
    }
}

void CScriptStoryIDManager::script_register(lua_State* L)
{
    using namespace luabind;

    if (EngineExternal()[EEngineExternalSystem::EngineScriptStoryID])
    {
        module(L, "story_objects_engine")[
            class_<CScriptStoryIDManager>("CScriptStoryIDManager")
                .def("register", &ScriptStoryIDManager::Register)
                .def("unregister_by_id", (void(CScriptStoryIDManager::*)(ALife::_OBJECT_ID))&CScriptStoryIDManager::Unregister)
                .def("unregister_by_story_id", (void(CScriptStoryIDManager::*)(const char*))&CScriptStoryIDManager::Unregister)
                .def("get", &ScriptStoryIDManager::get)
                .def("get_story_id", &ScriptStoryIDManager::get_story_id),
                def("get_story_objects_registry", &CScriptStoryIDManager::GetInstance),
                def("check_spawn_ini_for_story_id", &CScriptStoryIDManager::VerifiedRegisterObject),
                def("is_engine_implementation", &ScriptStoryIDManager::IsEngineImplementation)
            ];
    }
}

void CScriptStoryIDManager::Register(ALife::_OBJECT_ID obj_id, shared_str script_story_id)
{
    R_ASSERT(obj_id != ALife::INVALID_OBJECT_ID && script_story_id.size());
    xrSRWLockGuard guard(m_containers_lock);

    const auto by_id = m_containers_by_id.find(obj_id);
    if (by_id != m_containers_by_id.end())
    {
        R_ASSERT2(by_id->second == script_story_id, "Object already has a different story ID");
        return;
    }

    const auto by_story_id = m_containers_by_script_story_id.find(script_story_id);
    if (by_story_id != m_containers_by_script_story_id.end())
    {
        R_ASSERT2(by_story_id->second == obj_id, "Duplicate script story ID");
        return;
    }

    m_containers_by_id.emplace(obj_id, script_story_id);
    m_containers_by_script_story_id.emplace(script_story_id, obj_id);
    m_dirty = true;
}

void CScriptStoryIDManager::Unregister(ALife::_OBJECT_ID obj_id)
{
    xrSRWLockGuard guard(m_containers_lock);
    const auto it = m_containers_by_id.find(obj_id);
    if (it == m_containers_by_id.end())
        return;

    m_containers_by_script_story_id.erase(it->second);
    m_containers_by_id.erase(it);
    m_dirty = true;
}

void CScriptStoryIDManager::Unregister(const char* script_story_id)
{
    xrSRWLockGuard guard(m_containers_lock);
    const auto it = m_containers_by_script_story_id.find(script_story_id);
    if (it == m_containers_by_script_story_id.end())
        return;

    m_containers_by_id.erase(it->second);
    m_containers_by_script_story_id.erase(it);
    m_dirty = true;
}

void CScriptStoryIDManager::net_Export(xrServer& server, ClientID id, bool broadcast)
{
    decltype(m_containers_by_id) snapshot;
    {
        xrSRWLockGuard guard(m_containers_lock);
        if (broadcast && !m_dirty)
            return;

        snapshot = m_containers_by_id;
        if (broadcast)
            m_dirty = false;
    }

    NET_Packet P;
    P.w_begin(M_SV_STORY_IDS);
    P.w_bool(true);

    for (const auto& [object_id, story_id] : snapshot)
    {
        const u32 size = sizeof(ALife::_OBJECT_ID) + story_id.size() + 1;
        if (size + sizeof(u16) + sizeof(u8) >= NET_PacketBatchSize)
        {
            Msg("! Script story ID exceeds network packet limit: %u", object_id);
            continue;
        }

        if (P.w_tell() + size >= NET_PacketBatchSize)
        {
            if (broadcast)
                server.SendBroadcast(id, P, net_flags(true, true));
            else
                server.SendTo(id, P, net_flags(true, true));

            P.w_begin(M_SV_STORY_IDS);
            P.w_bool(false);
        }

        P.w_object_id(object_id);
        P.w_stringZ(story_id);
    }

    if (broadcast)
        server.SendBroadcast(id, P, net_flags(true, true));
    else
        server.SendTo(id, P, net_flags(true, true));
}

void CScriptStoryIDManager::net_Import(NET_Packet& P)
{
    if (P.r_eof())
        return;

    const u8 reset = P.r_u8();
    if (reset > 1)
        return;

    xr_vector<std::pair<ALife::_OBJECT_ID, shared_str>> entries;
    while (!P.r_eof())
    {
        if (P.r_elapsed() <= sizeof(ALife::_OBJECT_ID))
            return;

        const ALife::_OBJECT_ID id = P.r_object_id();
        const char* text = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
        if (id == ALife::INVALID_OBJECT_ID || !*text || !memchr(text, 0, P.r_elapsed()))
            return;

        shared_str story_id;
        P.r_stringZ(story_id);
        entries.emplace_back(id, story_id);
    }

    xrSRWLockGuard guard(m_containers_lock);
    if (reset)
    {
        m_containers_by_id.clear();
        m_containers_by_script_story_id.clear();
    }

    for (const auto& [id, story_id] : entries)
    {
        if (m_containers_by_id.contains(id) || m_containers_by_script_story_id.contains(story_id))
            continue;

        m_containers_by_id.emplace(id, story_id);
        m_containers_by_script_story_id.emplace(story_id, id);
    }
}

ALife::_OBJECT_ID CScriptStoryIDManager::GetID(const char* script_story_id) const
{
    xrSRWLockGuard guard(m_containers_lock, true);
    VERIFY(m_containers_by_id.size() == m_containers_by_script_story_id.size());
    auto Finally = xr_scope_exit([this]()
    {
        VERIFY(m_containers_by_id.size() == m_containers_by_script_story_id.size());
    });
    auto it = m_containers_by_script_story_id.find(script_story_id);
    return it != m_containers_by_script_story_id.end() ? it->second : ALife::_OBJECT_ID(-1);
}

const char* CScriptStoryIDManager::GetID(ALife::_OBJECT_ID obj_id) const
{
    xrSRWLockGuard guard(m_containers_lock, true);
    VERIFY(m_containers_by_id.size() == m_containers_by_script_story_id.size());
    auto Finally = xr_scope_exit([this]()
    {
        VERIFY(m_containers_by_id.size() == m_containers_by_script_story_id.size());
    });
    auto it = m_containers_by_id.find(obj_id);
    return it != m_containers_by_id.end() ? it->second.c_str() : nullptr;
}
