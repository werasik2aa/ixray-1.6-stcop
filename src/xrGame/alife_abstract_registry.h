////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_abstract_registry.h
//	Created 	: 30.06.2004
//  Modified 	: 30.06.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife abstract registry
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "object_interfaces.h"
#include "object_broker.h"

template <typename _index_type, typename _data_type>
class CALifeAbstractRegistry : public IPureSerializeObject<IReader,IWriter> {
public:
    typedef xr_map<_index_type,_data_type> OBJECT_REGISTRY;
    typedef typename OBJECT_REGISTRY::iterator iterator;
    typedef typename OBJECT_REGISTRY::const_iterator const_iterator;

protected:
    OBJECT_REGISTRY m_objects;

public:
    using _data = _data_type;

    IC CALifeAbstractRegistry();
    virtual ~CALifeAbstractRegistry() override;
    virtual void save(IWriter &memory_stream) override;
    virtual void load(IReader &file_stream) override;
    void load_legacy_object_ids(IReader& file_stream) requires std::is_same_v<_index_type, ALife::_OBJECT_ID>;
    virtual void serialize(ISaveObject& Object);
    IC const OBJECT_REGISTRY &objects() const;
    IC void add(const _index_type &index, _data_type &data, bool no_assert = false);
    IC void remove(const _index_type &index, bool no_assert = false);
    IC _data_type *object(const _index_type &index, bool no_assert = false);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_abstract_registry.h
//	Created 	: 30.06.2004
//  Modified 	: 30.06.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife abstract registry inline functions
////////////////////////////////////////////////////////////////////////////


namespace SaveSystemDefined
{
    template<typename K, typename V>
    void Serialize(ISaveObject& Object, xr_map<K, V>& Value);
}

#define TEMPLATE_SPECIALIZATION template <typename _index_type, typename _data_type>
#define CSALifeAbstractRegistry CALifeAbstractRegistry<_index_type,_data_type>

TEMPLATE_SPECIALIZATION
IC CSALifeAbstractRegistry::CALifeAbstractRegistry() = default;

TEMPLATE_SPECIALIZATION
CSALifeAbstractRegistry::~CALifeAbstractRegistry()
{
    delete_data(m_objects);
}

TEMPLATE_SPECIALIZATION
void CSALifeAbstractRegistry::save(IWriter &memory_stream)
{
    save_data(m_objects,memory_stream);
}

TEMPLATE_SPECIALIZATION
void CSALifeAbstractRegistry ::load(IReader &file_stream)
{
    load_data(m_objects,file_stream);
}

TEMPLATE_SPECIALIZATION
void CSALifeAbstractRegistry::load_legacy_object_ids(IReader& file_stream) requires std::is_same_v<_index_type, ALife::_OBJECT_ID>
{
    xr_map<u16, _data_type> legacy;
    load_data(legacy, file_stream);
    delete_data(m_objects);
    for (auto& [id, data] : legacy)
        m_objects.emplace(id == u16(-1) ? ALife::INVALID_OBJECT_ID : ALife::_OBJECT_ID(id), std::move(data));
}

TEMPLATE_SPECIALIZATION
void CSALifeAbstractRegistry ::serialize(ISaveObject& Object)
{
    SaveSystemDefined::Serialize(Object, m_objects);
}

TEMPLATE_SPECIALIZATION
IC const typename CSALifeAbstractRegistry::OBJECT_REGISTRY &CSALifeAbstractRegistry::objects() const
{
    return (m_objects);
}

TEMPLATE_SPECIALIZATION
IC void CSALifeAbstractRegistry::add(const _index_type &index, _data_type &data, bool no_assert)
{
    const_iterator I = objects().find(index);
    if (I != objects().end()) {
        THROW2(no_assert,"Specified object has been already found in the specified registry!");
        return;
    }
    m_objects.insert(std::make_pair(index,data));
}

TEMPLATE_SPECIALIZATION
IC void CSALifeAbstractRegistry::remove(const _index_type &index, bool no_assert)
{
    iterator I = m_objects.find(index);
    if (I == objects().end()) {
        THROW2(no_assert,"Specified object hasn't been found in the specified registry!");
        return;
    }
    m_objects.erase(I);
}

TEMPLATE_SPECIALIZATION
IC _data_type *CSALifeAbstractRegistry::object(const _index_type &index, bool no_assert)
{
    iterator I = m_objects.find(index);
    if (I == objects().end()) {
        THROW2(no_assert,"Specified object hasn't been found in the specified registry!");
        return (0);
    }
    return (&(*I).second);
}

#undef TEMPLATE_SPECIALIZATION
