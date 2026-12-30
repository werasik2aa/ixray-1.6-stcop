////////////////////////////////////////////////////////////////////////////
//	Module 		: trade_action_parameters.h
//	Created 	: 13.01.2006
//  Modified 	: 13.01.2006
//	Author		: Dmitriy Iassenev
//	Description : trade action parameters class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "trade_factor_parameters.h"
#include "trade_bool_parameters.h"

class CTradeActionParameters {
private:
	CTradeFactorParameters	m_enabled;
	CTradeBoolParameters	m_disabled;
	CTradeFactors			m_default;

public:
	IC						CTradeActionParameters	(const CTradeFactors &default_factors = CTradeFactors());
	IC	void				clear					();
	IC	void				enable					(const shared_str &section, const CTradeFactors &trade_factors);
	IC	void				disable					(const shared_str &section);
	IC	bool				enabled					(const shared_str &section) const;
	IC	bool				disabled				(const shared_str &section) const;
	IC	const CTradeFactors	&factors				(const shared_str &section) const;
	IC	const CTradeFactors	&default_factors		() const;
	IC	void				default_factors			(const CTradeFactors &trade_factors);
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: trade_action_parameters.h
//	Created 	: 13.01.2006
//  Modified 	: 13.01.2006
//	Author		: Dmitriy Iassenev
//	Description : trade action parameters class inline functions
////////////////////////////////////////////////////////////////////////////


IC	CTradeActionParameters::CTradeActionParameters				(const CTradeFactors &default_factors)
{
	m_default			= default_factors;
}

IC	void CTradeActionParameters::clear							()
{
	m_enabled.clear		();
	m_disabled.clear	();
}

IC	void CTradeActionParameters::enable							(const shared_str &section, const CTradeFactors &trade_factors)
{
	if (m_disabled.disabled(section))
	{
		m_disabled.remove(section);
	}
	m_enabled.enable(section,trade_factors);
}

IC	void CTradeActionParameters::disable						(const shared_str &section)
{
	if (m_enabled.enabled(section))
	{
		m_enabled.remove(section);
	}
	m_disabled.disable(section);
}

IC	bool CTradeActionParameters::enabled						(const shared_str &section) const
{
	return				(m_enabled.enabled(section));
}

IC	bool CTradeActionParameters::disabled						(const shared_str &section) const
{
	return				(m_disabled.disabled(section));
}

IC	const CTradeFactors &CTradeActionParameters::factors		(const shared_str &section) const
{
	return				(m_enabled.factors(section));
}

IC	const CTradeFactors &CTradeActionParameters::default_factors() const
{
	return				(m_default);
}

IC	void CTradeActionParameters::default_factors				(const CTradeFactors &trade_factors)
{
	m_default			 =trade_factors;
}