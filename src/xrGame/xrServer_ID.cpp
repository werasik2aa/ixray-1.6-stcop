#include "StdAfx.h"
#include "xrServer.h"

// ID generation based on CID_Generator by Dmitriy Iassenev and Oles' Shyshkovtsov.

void xrServer::clear_ids()
{
    xrCriticalSectionGuard g(m_idCS);
    m_used_ids.clear();
    m_next_id = 0;
}

ALife::_OBJECT_ID xrServer::PerformIDgen(ALife::_OBJECT_ID ID)
{
    xrCriticalSectionGuard g(m_idCS);

    if (ID != ALife::INVALID_OBJECT_ID)
    {
        const bool inserted = m_used_ids.insert(ID).second;
        R_ASSERT2(inserted, "Requesting ID has already been used!");
        if (!inserted)
            return ALife::INVALID_OBJECT_ID;
    }
    else
    {
        R_ASSERT2(m_used_ids.size() < ALife::INVALID_OBJECT_ID, "Not enough IDs");
        if (m_used_ids.size() >= ALife::INVALID_OBJECT_ID)
            return ALife::INVALID_OBJECT_ID;

        do
        {
            ID = m_next_id;
            m_next_id = m_next_id == ALife::INVALID_OBJECT_ID - 1 ? 0 : m_next_id + 1;
        }
        while (!m_used_ids.insert(ID).second);
    }

    return ID;
}

void xrServer::FreeID(ALife::_OBJECT_ID ID, u32 /*time*/)
{
    xrCriticalSectionGuard g(m_idCS);
    const bool erased = m_used_ids.erase(ID) != 0;
    R_ASSERT2(erased, "Freeing an ID which is not allocated!");
}

ALife::_OBJECT_ID xrServer::TopValidID()
{
    xrCriticalSectionGuard g(m_idCS);
    return m_used_ids.empty() ? 0 : *m_used_ids.rbegin() + 1;
}

#ifdef DEBUG
bool xrServer::IsIDUsed(ALife::_OBJECT_ID ID)
{
    xrCriticalSectionGuard g(m_idCS);
    return m_used_ids.contains(ID);
}
#endif
