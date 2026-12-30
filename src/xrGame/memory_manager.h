////////////////////////////////////////////////////////////////////////////
//	Module 		: memory_manager.h
//	Created 	: 02.10.2001
//  Modified 	: 19.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Memory manager
////////////////////////////////////////////////////////////////////////////

#pragma once

class CVisualMemoryManager;
class CSoundMemoryManager;
class CHitMemoryManager;
class CEnemyManager;
class CItemManager;
class CDangerManager;
class CCreature;
class CAI_Stalker;
class CEntityAlive;
class CSound_UserDataVisitor;

namespace MemorySpace {
    struct CMemoryInfo;
}

class CMemoryManager {
public:
    typedef MemorySpace::CMemoryInfo CMemoryInfo;

protected:
    CVisualMemoryManager *m_visual;
    CSoundMemoryManager *m_sound;
    CHitMemoryManager *m_hit;
    CEnemyManager *m_enemy;
    CItemManager *m_item;
    CDangerManager *m_danger;

protected:
    CCreature *m_object;
    CAI_Stalker *m_stalker;

private:
            void update_enemies(const bool &registered_in_combat);

protected:
    template <typename T>
            void update(const xr_vector<T> &objects, bool add_enemies);

public:
                                CMemoryManager(CEntityAlive *entity_alive, CSound_UserDataVisitor *visitor);
    virtual ~CMemoryManager();
    virtual void Load(const char* section);
    virtual void reinit();
    virtual void reload(const char* section);
    virtual void update(float time_delta);
            void remove_links(CObject *object);
    virtual void on_restrictions_change();

public:
            void enable(const CObject *object, bool enable);
            CMemoryInfo memory(const CObject *object) const;
            u32 memory_time(const CObject *object) const;
            Fvector memory_position(const CObject *object) const;
            void make_object_visible_somewhen(const CEntityAlive *enemy);

public:
    template <typename T, typename _predicate>
    IC void fill_enemies(const xr_vector<T>* objects, const _predicate &predicate) const;
    template <typename _predicate>
    IC void fill_enemies(const _predicate &predicate) const;

public:
    IC CVisualMemoryManager&visual() const;
    IC CSoundMemoryManager &sound() const;
    IC CHitMemoryManager &hit() const;
    IC CEnemyManager &enemy() const;
    IC CItemManager &item() const;
    IC CDangerManager &danger() const;
    IC CCreature &object() const;
    IC CAI_Stalker &stalker() const;

public:
            void save(NET_Packet &packet) const;
            void load(IReader &packet);
            virtual void Serialize(ISaveObject& Object);
            void on_requested_spawn(CObject *object);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: memory_manager.h
//	Created 	: 02.10.2001
//  Modified 	: 19.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Memory manager inline functions
////////////////////////////////////////////////////////////////////////////

#include "enemy_manager.h"
#include "memory_space.h"
#include "visual_memory_manager.h"

template <typename T, typename _predicate>
IC void CMemoryManager::fill_enemies(const xr_vector<T>* objects, const _predicate &predicate) const
{
    if (objects == nullptr)
        return;

    for (auto& member : *objects)
    {
        if (!member.m_enabled)
            continue;

        if (!member.m_object)
            continue;

        CEntityAlive* _enemy = NULL;
        if constexpr(std::is_same_v<T, CVisibleObject> || std::is_same_v<T, CSoundObject>)
            _enemy = const_cast<CGameObject*>(member.m_object)->cast_entity_alive();
        else
            _enemy = const_cast<CEntityAlive*>(member.m_object);

        if (_enemy && enemy().useful(_enemy))
            predicate(_enemy);
    }
}

template <typename _predicate>
IC void CMemoryManager::fill_enemies(const _predicate& predicate) const
{
    if (!m_visual || !m_enemy)
    {
        return;
    }

    fill_enemies(m_visual->objectsPtr(), predicate);
}

IC CVisualMemoryManager &CMemoryManager::visual() const
{
    VERIFY(m_visual);
    return (*m_visual);
}

IC CSoundMemoryManager &CMemoryManager::sound() const
{
    VERIFY(m_sound);
    return (*m_sound);
}

IC CHitMemoryManager &CMemoryManager::hit() const
{
    VERIFY(m_hit);
    return (*m_hit);
}

IC CEnemyManager &CMemoryManager::enemy() const
{
    VERIFY(m_enemy);
    return (*m_enemy);
}

IC CItemManager &CMemoryManager::item() const
{
    VERIFY(m_item);
    return (*m_item);
}

IC CDangerManager &CMemoryManager::danger() const
{
    VERIFY(m_danger);
    return (*m_danger);
}

IC CCreature &CMemoryManager::object() const
{
    VERIFY(m_object);
    return (*m_object);
}

IC CAI_Stalker &CMemoryManager::stalker() const
{
    VERIFY(m_stalker);
    return (*m_stalker);
}
