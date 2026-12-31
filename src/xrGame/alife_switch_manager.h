////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_switch_manager.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator switch manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "alife_simulator_base.h"

class CALifeSwitchManager : public virtual CALifeSimulatorBase, CRandom {
protected:
    typedef CALifeSimulatorBase inherited;
    typedef ALife::OBJECT_VECTOR OBJECT_VECTOR;

protected:
    float m_switch_distance;
    float m_switch_factor;
    float m_online_distance;
    float m_offline_distance;
    mutable xrSRWLock SwitchCentreLock;
    Fvector SwitchCentre;
    bool HasSwitchCentre = false;

protected:
            bool synchronize_location(CSE_ALifeDynamicObject *object);

public:
#if defined(IXRAY_UNIT_TEST)
    struct SSwitchStats
    {
        struct SSnapshot
        {
            u64 Online;
            u64 Offline;
            u64 Candidates;
        };
        std::atomic<u64> Online{ 0 };
        std::atomic<u64> Offline{ 0 };
        std::atomic<u64> Candidates{ 0 };

        SSnapshot Snapshot() const
        {
            return { Online.load(std::memory_order_relaxed), Offline.load(std::memory_order_relaxed), Candidates.load(std::memory_order_relaxed) };
        }
    };
    SSwitchStats SwitchStats;
#endif

public:
            void try_switch_online(CSE_ALifeDynamicObject *object);
            void try_switch_offline(CSE_ALifeDynamicObject *object);
            void switch_online(CSE_ALifeDynamicObject *object);
            void switch_offline(CSE_ALifeDynamicObject *object);
            void remove_online(CSE_ALifeDynamicObject *object, bool update_registries = true);
            void add_online(CSE_ALifeDynamicObject *object, bool update_registries = true);

public:
    IC CALifeSwitchManager(xrServer *server, const char* section);
    virtual ~CALifeSwitchManager() override;
            void switch_object(CSE_ALifeDynamicObject *object);
    IC float online_distance() const;
    IC float offline_distance() const;
    IC float switch_distance() const;
    IC void set_switch_distance(float switch_distance);
    IC void set_switch_factor(float switch_factor);
            void set_switch_centre(const Fvector& centre);
            void clear_switch_centre();
            float nearest_client_distance_sqr(const CSE_ALifeDynamicObject& object) const;
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_switch_manager.h
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator switch manager inline functions
////////////////////////////////////////////////////////////////////////////


IC CALifeSwitchManager::CALifeSwitchManager(xrServer *server, const char* section) :
    inherited(server,section)
{
    m_switch_distance = pSettings->r_float(section,"switch_distance");
    m_switch_factor = pSettings->r_float(section,"switch_factor");
    set_switch_distance(m_switch_distance);
    seed(u32(CPU::QPC() & 0xffffffff));
}

IC float CALifeSwitchManager::online_distance() const
{
    return (m_online_distance);
}

IC float CALifeSwitchManager::offline_distance() const
{
    return (m_offline_distance);
}

IC float CALifeSwitchManager::switch_distance() const
{
    return (m_switch_distance);
}

IC void CALifeSwitchManager::set_switch_distance(float switch_distance)
{
    m_switch_distance = switch_distance;
    m_online_distance = m_switch_distance*(1.f - m_switch_factor);
    m_offline_distance = m_switch_distance*(1.f + m_switch_factor);
}

IC void CALifeSwitchManager::set_switch_factor(float switch_factor)
{
    m_switch_factor = switch_factor;
    set_switch_distance(switch_distance());
}