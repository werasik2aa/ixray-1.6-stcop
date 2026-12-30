////////////////////////////////////////////////////////////////////////////
//	Module 		: property_evaluator.h
//	Created 	: 12.03.2004
//  Modified 	: 12.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property evaluator
////////////////////////////////////////////////////////////////////////////

#pragma once
#include "property_storage.h"
#include "../xrScripts/script_export_space.h"

class CScriptGameObject;

template <typename _object_type>
class CPropertyEvaluator
{
public:
    _object_type* m_object;
    CPropertyStorage* m_storage;
#ifdef LOG_ACTION
    const char* m_evaluator_name;
#endif

public:
    CPropertyEvaluator(_object_type* object = 0, const char* evaluator_name = "")
    {
        init(object, evaluator_name);
    }
    virtual ~CPropertyEvaluator() = default;

    IC void init(_object_type* object, const char* evaluator_name);
    IC const bool& property(const u32& condition_id) const;

    virtual void save(NET_Packet& packet) {}
    virtual void load(IReader& packet) {}
    virtual void setup(_object_type* object, CPropertyStorage* storage);
    virtual void Load(const char* section);
    virtual bool evaluate();

    virtual void Serialize(ISaveObject& Object) {}

    DECLARE_SCRIPT_REGISTER_FUNCTION
};
typedef CPropertyEvaluator<CScriptGameObject> CScriptPropertyEvaluator;
////////////////////////////////////////////////////////////////////////////
//	Module 		: property_evaluator.h
//	Created 	: 12.03.2004
//  Modified 	: 12.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property evaluator inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION template <typename _object_type>
#define CEvaluator				CPropertyEvaluator<_object_type>

TEMPLATE_SPECIALIZATION
IC void CEvaluator::init(_object_type *object, const char* evaluator_name)
{
    m_object = object;
#ifdef LOG_ACTION
    m_evaluator_name = evaluator_name;
#endif
    m_storage = 0;
}

TEMPLATE_SPECIALIZATION
void CEvaluator::setup(_object_type *object, CPropertyStorage *storage)
{
    m_object = object;
    m_storage = storage;
}

TEMPLATE_SPECIALIZATION
void CEvaluator::Load(const char* section)
{
}

TEMPLATE_SPECIALIZATION
bool CEvaluator::evaluate()
{
    return (0);
}

TEMPLATE_SPECIALIZATION
IC const bool& CEvaluator::property(const u32& condition_id) const
{
    VERIFY(m_storage);
    return (m_storage->property(condition_id));
}

#undef TEMPLATE_SPECIALIZATION
#undef CEvaluator
