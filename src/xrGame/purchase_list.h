////////////////////////////////////////////////////////////////////////////
//	Module 		: purchase_list.h
//	Created 	: 12.01.2006
//  Modified 	: 12.01.2006
//	Author		: Dmitriy Iassenev
//	Description : purchase list class
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../xrCore/Containers/associative_vector.h"

class CInventoryOwner;
class CGameObject;

class CPurchaseList {
public:
    typedef associative_vector<shared_str,float> DEFICITS;

private:
    DEFICITS m_deficits;

private:
            void process(const CGameObject &owner, const shared_str &name, const u32 &count, const float &probability, const shared_str &build);

public:
            void process(CInifile &ini_file, const char* section, CInventoryOwner &owner);

public:
    IC void deficit(const shared_str &section, const float &deficit);
    IC float deficit(const shared_str &section) const;
    IC const DEFICITS &deficits() const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: purchase_list.h
//	Created 	: 12.01.2006
//  Modified 	: 12.01.2006
//	Author		: Dmitriy Iassenev
//	Description : purchase list class inline functions
////////////////////////////////////////////////////////////////////////////


IC float CPurchaseList::deficit(const shared_str &section) const
{
    DEFICITS::const_iterator I = m_deficits.find(section);
    if (I != m_deficits.end())
        return ((*I).second);

    return (1.f);
}

IC const CPurchaseList::DEFICITS &CPurchaseList::deficits() const
{
    return (m_deficits);
}

IC void CPurchaseList::deficit(const shared_str &section, const float &deficit)
{
    DEFICITS::iterator I = m_deficits.find(section);
    if (I != m_deficits.end()) {
        (*I).second = deficit;
        return;
    }

    m_deficits.insert(std::make_pair(section,deficit));
}