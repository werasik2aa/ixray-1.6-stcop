#include "StdAfx.h"
#include "pch_script.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "Level.h"
#include "game_cl_base.h"
#include "game_sv_mp.h"
#include "game_cl_base_weapon_usage_statistic.h"
#include "ai_space.h"
#include "object_broker.h"
#include "file_transfer.h"
#include "screenshot_server.h"
#include "xrServer_info.h"
#include "xrServer_Objects.h"
#include "../xrCore/ConnectionSecrets.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <functional>

#include "SaveObjectHelpers.h"
#pragma warning(pop)
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "game_sv_single.h"

#include "ui/UIInventoryUtilities.h"

#include "FreeMP/game_sv_freemp.h"


#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/x_ray.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrEngine/string_table.h"

#ifdef DEBUG_DRAW
#	define USE_DESIGNER_KEY
#endif

#ifdef USE_DESIGNER_KEY
#	include "xrServer_Objects_ALife_Monsters.h"
#endif


#ifdef DEBUG
void xrServer::VerifyIDDebug()
{
    size_t result = 0;
    for (auto& elem1 : m_id_chunks)
    {
        for (auto& elem2 : elem1->data)
        {
            for (auto& elem3 : elem2.pack)
            {
                result += elem3.bset.n1;
                result += elem3.bset.n2;
                result += elem3.bset.n3;
                result += elem3.bset.n4;
                result += elem3.bset.n5;
                result += elem3.bset.n6;
                result += elem3.bset.n7;
                result += elem3.bset.n8;
            }
        }
    }
    VERIFY(result == DebugIDCount);
}
#endif

void xrServer::clear_ids()
{
    xrCriticalSectionGuard g(m_id_chunksCS);
    m_id_chunks.clear();
#ifdef DEBUG
    DebugIDCount = 0;
    DebugUsedIDs.clear();
#endif
}

ALife::_OBJECT_ID xrServer::PerformIDgen(ALife::_OBJECT_ID ID)
{
    xrCriticalSectionGuard g(m_id_chunksCS);
    // Clean-up too old pending ID
    if (m_id_chunks.empty()) // whatever the reason is, this means that all IDs (including pending) are invalidated
    {
        m_pending_delete_id_set.clear();
        while (!m_pending_delete_id_queue.empty()){
            m_pending_delete_id_queue.pop();
        }
    }
    else
    {
        IVERIFY(m_pending_delete_id_queue.size() >= m_pending_delete_id_set.size());
        while (!m_pending_delete_id_queue.empty())
        {
            auto& elem = m_pending_delete_id_queue.front();
            auto CurTime = Device.TimerAsync();
            if (elem.first + ID_delete_delay > CurTime)
            {
                break;
            }
            if (auto pending = m_pending_delete_id_set.find(elem.second); pending != m_pending_delete_id_set.end() && pending->second == elem.first)
            {
                if (OwnerLevel != nullptr && OwnerLevel->Objects.net_Find(elem.second) != nullptr)
                {
                    auto PostponedID = elem.second;
                    m_pending_delete_id_queue.pop();
                    m_pending_delete_id_queue.emplace(CurTime, PostponedID);
                    m_pending_delete_id_set[PostponedID] = CurTime;
                    continue;
                }
                FreeIDImpl(elem.second);
                m_pending_delete_id_set.erase(elem.second);
            }
            m_pending_delete_id_queue.pop();
        }
    }

    // ID generation itself
    auto Result = ALife::INVALID_OBJECT_ID;
    size_t i1 = ID/i1Shift;
    size_t i2 = (ID%i1Shift)/i2Shift;
    size_t i3 = ((ID%i1Shift)%i2Shift)/i3Shift;
    const u8 Mod = ((ID%i1Shift)%i2Shift)%i3Shift;
    if (ID == ALife::INVALID_OBJECT_ID)
    {
        for (i1 = 0; i1 < m_id_chunks.size(); ++i1)
        {
            VERIFY(i1 < m_id_chunks.size());
            auto& Chunk = *m_id_chunks[i1];
            if (!Chunk.empty)
            {
                continue;
            }
            for (i2 = 0; i2 < 255; ++i2)
            {
                auto& LLChunk = Chunk.data[i2];
                if (!LLChunk.empty)
                {
                    continue;
                }
                for (i3 = 0; i3 < 255; ++i3)
                {
                    auto& Pack = LLChunk.pack[i3];
                    if (Pack.set == 255)
                    {
                        continue;
                    }
                    auto CalcID = [&](u8 shift) -> ALife::_OBJECT_ID
                    {
                        return ALife::_OBJECT_ID(i1*i1Shift)
                            + ALife::_OBJECT_ID(i2*i2Shift)
                            + ALife::_OBJECT_ID(i3*i3Shift)
                            + shift;
                    };
#ifdef DEBUG
#define PackAcquire(num) \
    if(!Pack.bset.n##num){ \
        Result = CalcID(num-1);\
        VERIFY(!DebugUsedIDs.contains(Result)); \
        Pack.bset.n##num = true; \
    }
#else
#define PackAcquire(num) \
    if(!Pack.bset.n##num){ \
    Result = CalcID(num-1);\
    Pack.bset.n##num = true; \
}
#endif
                    PackAcquire(1)
                    else PackAcquire(2)
                    else PackAcquire(3)
                    else PackAcquire(4)
                    else PackAcquire(5)
                    else PackAcquire(6)
                    else PackAcquire(7)
                    else PackAcquire(8)
#undef PackAcquire
                    if (IVERIFY(Result != ALife::INVALID_OBJECT_ID))
                    {
                        if (Pack.set == 255)
                        {
                            IVERIFY(LLChunk.empty);
                            --LLChunk.empty;
                            if (!LLChunk.empty)
                            {
                                IVERIFY(Chunk.empty);
                                --Chunk.empty;
                            }
                        }
                        break;
                    }
                }
                if (IVERIFY(Result != ALife::INVALID_OBJECT_ID))
                {
                    break;
                }
            }
            if (IVERIFY(Result != ALife::INVALID_OBJECT_ID))
            {
                break;
            }
        }
        if (Result == ALife::INVALID_OBJECT_ID)
        {
            m_id_chunks.push_back(xr_make_unique<IDChunkSet>());
            auto& Chunk = *m_id_chunks.back();
            auto& LLChunk = Chunk.data[0];
            auto& Pack = LLChunk.pack[0];
            Pack.bset.n1 = true;
            Result = i1Shift*(m_id_chunks.size()-1);
            VERIFY(!DebugUsedIDs.contains(Result));
        }
        R_ASSERT(Result != ALife::INVALID_OBJECT_ID);
        if (Result > m_TopValidID || m_TopValidID == ALife::INVALID_OBJECT_ID)
        {
            m_TopValidID = Result;
        }
#ifdef DEBUG
        DebugIDCount++;
        VerifyIDDebug();
        DebugUsedIDs.insert(Result);
#endif
        return Result;
    }
    {
        if (m_pending_delete_id_set.contains(ID))
        {
            m_pending_delete_id_set.erase(ID); // if we here, we need this ID right now, suppose it's safe to use
            return ID; // we haven't changed storage state for this ID, we can skip update and just return id
        }
        while (i1 >= m_id_chunks.size())
        {
            m_id_chunks.push_back(xr_make_unique<IDChunkSet>());
        }
        auto& Chunk = *(m_id_chunks[i1]);
        auto& LLChunk = Chunk.data[i2];
        auto& Pack = LLChunk.pack[i3];
        if (I_ASSERT_M(!(Pack.set & (1 << Mod)), "ID [%d] is already used!", ID))
        {
            Pack.set |= 1 << Mod;
            Result = ID;
#ifdef DEBUG
            DebugIDCount++;
            VerifyIDDebug();
            DebugUsedIDs.insert(Result);
#endif
            if (Pack.set == 255)
            {
                IVERIFY(LLChunk.empty);
                --LLChunk.empty;
                if (!LLChunk.empty)
                {
                    IVERIFY(Chunk.empty);
                    --Chunk.empty;
                }
            }
        }
    }
    IVERIFY(ID == Result);
    if (Result > m_TopValidID || m_TopValidID == ALife::INVALID_OBJECT_ID)
    {
        m_TopValidID = Result;
    }
    return Result;
}

void xrServer::FreeID(ALife::_OBJECT_ID ID, u32 time)
{
    xrCriticalSectionGuard g(m_id_chunksCS);
    //Msg("Put ID [%u] in delay free [current time: %u]", ID, time);
    m_pending_delete_id_set[ID] = time;
    m_pending_delete_id_queue.emplace(time, ID);
}

ALife::_OBJECT_ID xrServer::TopValidID() const
{
    R_ASSERT(m_TopValidID != ALife::INVALID_OBJECT_ID);
    return m_TopValidID + 1;
}

void xrServer::FreeIDImpl(ALife::_OBJECT_ID ID)
{
    size_t i1 = ID/i1Shift;
    size_t i2 = (ID%i1Shift)/i2Shift;
    size_t i3 = ((ID%i1Shift)%i2Shift)/i3Shift;
    u8 Mod = ((ID%i1Shift)%i2Shift)%i3Shift;
    if (IVERIFY(i1 < m_id_chunks.size()))
    {
        auto& Chunk = *m_id_chunks[i1];
        auto& LLChunk = Chunk.data[i2];
        auto& Pack = LLChunk.pack[i3];
        bool PackBecameFree = Pack.set == 255;
        bool LLChunkBecameFree = !LLChunk.empty;
        if (IVERIFY((Pack.set & (1 << Mod))))
        {
            Pack.set &= ~(1 << Mod);
#ifdef DEBUG
            DebugIDCount--;
            VerifyIDDebug();
            DebugUsedIDs.erase(ID);
#endif
        }
        if (PackBecameFree)
        {
            ++LLChunk.empty;
        }
        if (LLChunkBecameFree)
        {
            ++Chunk.empty;
        }
    }
}

#ifdef DEBUG
bool xrServer::IsIDUsed(ALife::_OBJECT_ID ID)
{
    xrCriticalSectionGuard g(m_id_chunksCS);
    size_t i1 = ID/i1Shift;
    size_t i2 = (ID%i1Shift)/i2Shift;
    size_t i3 = ((ID%i1Shift)%i2Shift)/i3Shift;
    u8 Mod = ((ID%i1Shift)%i2Shift)%i3Shift;
    if (IVERIFY(i1 < m_id_chunks.size()))
    {
        auto& Chunk = *m_id_chunks[i1];
        IVERIFY(Chunk.empty != 255);
        auto& LLChunk = Chunk.data[i2];
        IVERIFY(LLChunk.empty != 255);
        auto& Pack = LLChunk.pack[i3];
        if (IVERIFY((Pack.set & (1 << Mod))))
        {
            return Pack.set & (1 << Mod);
        }
    }
    return false;
}
#endif
