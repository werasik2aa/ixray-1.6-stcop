////////////////////////////////////////////////////////////////////////////
//	Module 		: trade_factor_parameters.h
//	Created 	: 13.01.2006
//  Modified 	: 13.01.2006
//	Author		: Dmitriy Iassenev
//	Description : trade factor parameters class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrCore/Containers/associative_vector.h"
#include "trade_factors.h"

class CTradeFactorParameters
{
public:
    typedef associative_vector<shared_str,CTradeFactors> FACTORS;

private:
    FACTORS m_factors;

public:
    IC CTradeFactorParameters();
    IC void clear();
    IC void enable(const shared_str &section, const CTradeFactors &factors);
    IC bool enabled(const shared_str &section) const;
    IC void remove(const shared_str &section);
    IC const CTradeFactors &factors(const shared_str &section) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: trade_factor_parameters.h
//	Created 	: 13.01.2006
//  Modified 	: 13.01.2006
//	Author		: Dmitriy Iassenev
//	Description : trade factor parameters class inline functions
////////////////////////////////////////////////////////////////////////////


IC CTradeFactorParameters::CTradeFactorParameters() = default;

IC void CTradeFactorParameters::clear()
{
    m_factors.clear();
}

IC void CTradeFactorParameters::enable(const shared_str &section, const CTradeFactors &factors)
{
    FACTORS::const_iterator I = m_factors.find(section);
    VERIFY(I == m_factors.end());
    m_factors.insert(std::make_pair(section,factors));
}

IC bool CTradeFactorParameters::enabled(const shared_str &section) const
{
    FACTORS::const_iterator I = m_factors.find(section);
    return I != m_factors.end();
}

IC void CTradeFactorParameters::remove(const shared_str &section)
{
    m_factors.erase(section);
}

IC const CTradeFactors &CTradeFactorParameters::factors(const shared_str &section) const
{
    FACTORS::const_iterator I = m_factors.find(section);
    VERIFY(I != m_factors.end());
    return I->second;
}