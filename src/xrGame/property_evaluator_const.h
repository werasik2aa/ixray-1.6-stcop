////////////////////////////////////////////////////////////////////////////
//	Module 		: property_evaluator_const.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property evaluator const
////////////////////////////////////////////////////////////////////////////
#pragma once
#include "property_evaluator.h"

template <typename _object_type>
class CPropertyEvaluatorConst :
    public CPropertyEvaluator<_object_type>
{
protected:
    typedef CPropertyEvaluator<_object_type> inherited;

protected:
    bool m_value;

public:
    IC CPropertyEvaluatorConst(bool value, const char* evaluator_name = "");

    virtual bool evaluate() override
    {
        return (this->m_value);
    }
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: property_evaluator_const.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Property evaluator const inline functions
////////////////////////////////////////////////////////////////////////////


#define TEMPLATE_SPECIALIZATION \
    template <\
        typename _object_type\
    >
#define CEvaluator	CPropertyEvaluatorConst<_object_type>

TEMPLATE_SPECIALIZATION
IC CEvaluator::CPropertyEvaluatorConst(bool value, const char* evaluator_name) :
    m_value(value)
{
#ifdef LOG_ACTION
    this->m_evaluator_name = evaluator_name;
#endif
}

#undef TEMPLATE_SPECIALIZATION
#undef CEvaluator
