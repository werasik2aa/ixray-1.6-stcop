////////////////////////////////////////////////////////////////////////////
//	Module 		: danger_object.h
//	Created 	: 14.02.2005
//  Modified 	: 14.02.2005
//	Author		: Dmitriy Iassenev
//	Description : Danger object
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "entity_alive.h"

class CDangerObject {
public:
	enum EDangerType {
		eDangerTypeBulletRicochet = u32(0),
		eDangerTypeAttackSound,
		eDangerTypeEntityAttacked,
		eDangerTypeEntityDeath,
		eDangerTypeFreshEntityCorpse,
		eDangerTypeAttacked,
		eDangerTypeGrenade,
		eDangerTypeEnemySound,
		eDangerTypeBurning,
		eDangerTypeDummy = u32(-1),
	};

	enum EDangerPerceiveType {
		eDangerPerceiveTypeVisual = u32(0),
		eDangerPerceiveTypeSound,
		eDangerPerceiveTypeHit,
		eDangerPerceiveTypeDummy = u32(-1),
	};

private:
	const CEntityAlive					*m_object;
	const CObject						*m_dependent_object;
	Fvector								m_position;
	u32									m_time;
	EDangerType							m_type;
	EDangerPerceiveType					m_perceive_type;

public:
	IC									CDangerObject			(const CEntityAlive	*object, const Fvector &position, u32 time, const EDangerType &type, const EDangerPerceiveType &perceive_type, const CObject *dependent_object = 0);
	virtual								~CDangerObject			();
	IC		const CEntityAlive			*object					() const;
	IC		const Fvector				&position				() const;
	IC		u32							time					() const;
	IC		EDangerType					type					() const;
	IC		EDangerPerceiveType			perceive_type			() const;
	IC		const CObject				*dependent_object		() const;
	IC		void						clear_dependent_object	();
	IC		bool						operator==				(const CDangerObject &object) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: danger_object.h
//	Created 	: 14.02.2005
//  Modified 	: 14.02.2005
//	Author		: Dmitriy Iassenev
//	Description : Danger object inline functions
////////////////////////////////////////////////////////////////////////////


IC	CDangerObject::CDangerObject											(
	const CEntityAlive	*object,
	const Fvector &position,
	u32 time,
	const EDangerType &type,
	const EDangerPerceiveType &perceive_type,
	const CObject *dependent_object
)
{
	m_object			= object;
	m_dependent_object	= dependent_object;
	m_position			= position;
	m_time				= time;
	m_type				= type;
	m_perceive_type		= perceive_type;
}

IC	const CEntityAlive *CDangerObject::object								() const
{
	return				(m_object);
}

IC	const Fvector &CDangerObject::position									() const
{
	return				(m_position);
}

IC	u32	CDangerObject::time													() const
{
	return				(m_time);
}

IC	CDangerObject::EDangerType CDangerObject::type							() const
{
	return				(m_type);
}

IC	CDangerObject::EDangerPerceiveType CDangerObject::perceive_type			() const
{
	return				(m_perceive_type);
}

IC	const CObject *CDangerObject::dependent_object							() const
{
	return				(m_dependent_object);
}

IC	void CDangerObject::clear_dependent_object								()
{
	m_dependent_object	= 0;
}

IC	bool CDangerObject::operator==											(const CDangerObject &object) const
{
	if (!m_object && object.object())
		return			(false);

	if (m_object && !object.object())
		return			(false);

	if (m_object && (m_object->ID() != object.object()->ID()))
		return			(false);

	return				((type() == object.type()) &&(perceive_type() == object.perceive_type()));
}