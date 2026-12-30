////////////////////////////////////////////////////////////////////////////
//	Module 		: property_evaluator_member.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property evaluator member
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "property_evaluator.h"

template <typename _object_type>
class CPropertyEvaluatorMember : public CPropertyEvaluator<_object_type> {
protected:
    typedef CPropertyEvaluator<_object_type> inherited;
protected:
    u32 m_condition_id;
    bool m_value;
    bool m_equality;

public:
                        CPropertyEvaluatorMember(CPropertyStorage *storage, u32 condition_id, bool value, bool equality = true, const char* evaluator_name = "");
    virtual void setup(_object_type *object, CPropertyStorage *storage) override;
    virtual bool evaluate() override;
};


////////////////////////////////////////////////////////////////////////////
//	Module 		: property_evaluator_member.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property evaluator member inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION template <typename _object_type>
#define CEvaluator				CPropertyEvaluatorMember<_object_type>

TEMPLATE_SPECIALIZATION
CEvaluator::CPropertyEvaluatorMember(CPropertyStorage *storage, u32 condition_id, bool value, bool equality, const char* evaluator_name) :
    m_condition_id(condition_id),
    m_value(value),
    m_equality(equality)
{
#ifdef LOG_ACTION
    this->m_evaluator_name = evaluator_name;
#endif
    this->m_storage = storage;
}

TEMPLATE_SPECIALIZATION
void CEvaluator::setup(_object_type *object, CPropertyStorage *storage)
{
    inherited::setup(object, this->m_storage ? this->m_storage : storage);
}

TEMPLATE_SPECIALIZATION
bool CEvaluator::evaluate()
{
    return ((this->m_storage->property(m_condition_id) == m_value) == m_equality);
}

#undef TEMPLATE_SPECIALIZATION
#undef CEvaluator
