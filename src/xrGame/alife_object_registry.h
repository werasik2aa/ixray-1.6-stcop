////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_object_registry.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife object registry
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "xrServer_Objects_ALife.h"
#include "../xrCore/Save/SaveObject.h"

enum class EAlifeActionCallbackType
{
    CESpawned,
    CEDespawned,
    Num
};

struct SAlifeActionBase
{
    virtual ~SAlifeActionBase() = default;
    virtual void Process() = 0;
};

class CALifeObjectRegistry
{
public:
    typedef xr_map<ALife::_OBJECT_ID, CSE_ALifeDynamicObject*> OBJECT_REGISTRY;

    struct ALIFE_OBJECT_ID_S
    {
        static const u16 SIZE = 8;
        ALIFE_OBJECT_ID_S()
        {
            for (u16 i = 0; i < SIZE; ++i)
                ids[i] = ALife::INVALID_OBJECT_ID;
        }
        ALIFE_OBJECT_ID_S(ALife::_OBJECT_ID id)
        {
            ids[0] = id;
            for (u16 i = 1; i < SIZE; ++i)
                ids[i] = ALife::INVALID_OBJECT_ID;
        }
        ALife::_OBJECT_ID ids[SIZE];

        void addId(ALife::_OBJECT_ID id)
        {
            for (u16 i = 0; i < SIZE; ++i)
            {
                if (ids[i] == id)
                    return;
                if (ids[i] == ALife::INVALID_OBJECT_ID)
                {
                    ids[i] = id;
                    return;
                }
            }
        }

        bool removeId(ALife::_OBJECT_ID id)
        {
            u16 validCount = 0;
            for (u16 i = 0; i < SIZE; ++i)
            {
                if (ids[i] == id)
                {
                    ids[i] = ALife::INVALID_OBJECT_ID;
                }
                else if (ids[i] != ALife::INVALID_OBJECT_ID)
                {
                    ++validCount;
                }
            }
            return validCount > 0;
        }
    };
    typedef xr_map<u32, ALIFE_OBJECT_ID_S> NAME_CACHE;

protected:
    OBJECT_REGISTRY m_objects;

    // todo: see search manager, random access iterator must be for using clipper, sadly maps are not usable for this due to linear complexity (and so clipper is useless in such containers)
    // todo: needed to be refactored because Level contains objects as vector so it is better to have vector and some unordered_set for searching id if we want to make searching faster than std::find of vector?
    xr_vector<CSE_ALifeDynamicObject*> m_objects_as_vec;

    mutable NAME_CACHE m_objectsNameCache;
private:
    void save(IWriter &memory_stream, CSE_ALifeDynamicObject *object, u32 &object_count);
    void Serialize(ISaveObject& Object, CSE_ALifeDynamicObject* object, u32& object_count);

    void SerializeElem(ISaveObject& Object, CSE_ALifeDynamicObject* elem);
    u32 m_serializable_object_count = 0;

    xrCriticalSection m_actionsCS;
    xr_vector<xr_map<ALife::_OBJECT_ID, xr_vector<SAlifeActionBase*>>> m_actions;
public:
    void BindAction(EAlifeActionCallbackType Event, ALife::_OBJECT_ID ID, SAlifeActionBase *Action);
    void TriggerActions(EAlifeActionCallbackType Event, ALife::_OBJECT_ID ID);

    static CSE_ALifeDynamicObject *get_object(IReader &file_stream);
    static CSE_ALifeDynamicObject* get_object(ISaveObject& Object);

public:
                                    CALifeObjectRegistry(const char* section);
    virtual ~CALifeObjectRegistry();
    virtual void save(IWriter &memory_stream);
            bool load(IReader &file_stream);
            virtual void Serialize(ISaveObject& Object);
    IC void add(CSE_ALifeDynamicObject *object);
    IC void remove(const ALife::_OBJECT_ID &id, bool no_assert = false);
    IC CSE_ALifeDynamicObject *object(const ALife::_OBJECT_ID &id, bool no_assert = false) const;
    IC static u32 MurmurOAAT_32(const char* str);
    IC NAME_CACHE& objectsNameCache() const;
    IC CSE_ALifeDynamicObject *object(const char* name) const;
    IC const OBJECT_REGISTRY &objects() const;
    IC OBJECT_REGISTRY &objects();
    const xr_vector<CSE_ALifeDynamicObject*> objects_vec() const;
    void PrepareSpawnIni() const;
};

#include "alife_object_registry.h"
////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_object_registry_רעהרעף.h
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife object registry inline functions
////////////////////////////////////////////////////////////////////////////




IC void CALifeObjectRegistry::add(CSE_ALifeDynamicObject* object)
{
    const auto [entry, inserted] = m_objects.try_emplace(object->ID, object);
    if (!inserted) {
        THROW2(entry->second == object, "The specified object is already presented in the Object Registry!");
        THROW2(entry->second != object, "Object with the specified ID is already presented in the Object Registry!");
        return;
    }

    m_objects_as_vec.push_back(object);

    if (object->name_replace() && object->name_replace()[0])
    {
        auto h = MurmurOAAT_32(object->name_replace());
        auto it = m_objectsNameCache.find(h);
        if (it != m_objectsNameCache.end())
        {
            it->second.addId(object->ID);
        }
        else
        {
            m_objectsNameCache.insert(std::make_pair(h, ALIFE_OBJECT_ID_S(object->ID)));
        }
    }
}

IC void CALifeObjectRegistry::remove(const ALife::_OBJECT_ID& id, bool no_assert)
{
    OBJECT_REGISTRY::iterator I = m_objects.find(id);
    if (I == m_objects.end()) {
        THROW2(no_assert, "The specified object hasn't been found in the Object Registry!");
        return;
    }

    if (I->second->name_replace() && I->second->name_replace()[0])
    {
        auto h = MurmurOAAT_32(I->second->name_replace());
        auto it = m_objectsNameCache.find(h);
        if (it != m_objectsNameCache.end())
        {
            if (!it->second.removeId(id))
            {
                m_objectsNameCache.erase(it);
            }
        }
    }

    m_objects.erase(I);
    auto to_delete = std::find_if(m_objects_as_vec.begin(), m_objects_as_vec.end(), [id](const CSE_ALifeDynamicObject* pObject) {
        return pObject->ID == id;
        });

    m_objects_as_vec.erase(to_delete);
}

IC CSE_ALifeDynamicObject *CALifeObjectRegistry::object(const ALife::_OBJECT_ID &id, bool no_assert) const
{
    PROF_EVENT("ALife/objects::object")
    OBJECT_REGISTRY::const_iterator I = objects().find(id);

    if (objects().end() == I)
    {
#ifdef DEBUG
        if (!no_assert)
            Msg("There is no object with id %d!",id);
#endif
        THROW2(no_assert,"Specified object hasn't been found in the object registry!");
        return (nullptr);
    }

    return (I->second);
}

IC CALifeObjectRegistry::NAME_CACHE& CALifeObjectRegistry::objectsNameCache() const
{
    return m_objectsNameCache;
}

IC u32 CALifeObjectRegistry::MurmurOAAT_32(const char* str)
{
    u32 h = 0x12345678;
    for (; *str; ++str)
    {
        h ^= (u8)*str;
        h *= 0x5bd1e995;
        h ^= h >> 15;
    }
    return h;
}

IC CSE_ALifeDynamicObject* CALifeObjectRegistry::object(const char* name) const
{
    if (!name || !name[0])
        return nullptr;

    auto h = MurmurOAAT_32(name);
    auto itc = m_objectsNameCache.find(h);
    if (itc != m_objectsNameCache.end())
    {
        for (u16 i = 0; i < ALIFE_OBJECT_ID_S::SIZE; ++i)
        {
            if (itc->second.ids[i] != ALife::INVALID_OBJECT_ID)
            {
                auto ito = m_objects.find(itc->second.ids[i]);
                if (ito != m_objects.end() && xr_strcmp(ito->second->name_replace(), name) == 0)
                {
                    return ito->second;
                }
            }
        }
    }
    return nullptr;
}

IC const CALifeObjectRegistry::OBJECT_REGISTRY &CALifeObjectRegistry::objects() const
{
    return (m_objects);
}

IC CALifeObjectRegistry::OBJECT_REGISTRY &CALifeObjectRegistry::objects()
{
    return (m_objects);
}

inline const xr_vector<CSE_ALifeDynamicObject*> CALifeObjectRegistry::objects_vec() const
{
    return m_objects_as_vec;
}
