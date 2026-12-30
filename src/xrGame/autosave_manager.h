////////////////////////////////////////////////////////////////////////////
//	Module 		: autosave_manager.h
//	Created 	: 04.11.2004
//  Modified 	: 04.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Autosave manager
////////////////////////////////////////////////////////////////////////////

#pragma once

class CAutosaveManager : public ISheduled {
private:
    typedef ISheduled inherited;

private:
    u32 m_last_autosave_time;
    u32 m_delay_autosave_interval;
    u32 m_not_ready_count;
    shared_str save_str;
public:
                        CAutosaveManager();
    virtual ~CAutosaveManager() override;
    virtual shared_str shedule_Name() const override { return shared_str("autosave_manager"); }
    virtual void shedule_Update(u32 dt) override;
    virtual float shedule_Scale() override;
    virtual bool shedule_Needed() override { return true; }
            void on_game_loaded();

public:
    IC u32 last_autosave_time() const;
    IC u32 not_ready_count() const;
    IC void inc_not_ready();
    IC void dec_not_ready();
    IC void update_autosave_time();
    IC void delay_autosave();
    IC bool ready_for_autosave();
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: autosave_manager.h
//	Created 	: 04.11.2004
//  Modified 	: 04.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Autosave manager inline functions
////////////////////////////////////////////////////////////////////////////


IC u32 CAutosaveManager::last_autosave_time() const
{
    return (m_last_autosave_time);
}

IC void CAutosaveManager::update_autosave_time()
{
    m_last_autosave_time = Device.dwTimeGlobal;
}

IC void CAutosaveManager::delay_autosave()
{
    m_last_autosave_time += m_delay_autosave_interval;
}

IC u32 CAutosaveManager::not_ready_count() const
{
    return (m_not_ready_count);
}

IC void CAutosaveManager::inc_not_ready()
{
    ++m_not_ready_count;
}

IC void CAutosaveManager::dec_not_ready()
{
    VERIFY(m_not_ready_count);
    --m_not_ready_count;
}

IC bool CAutosaveManager::ready_for_autosave()
{
    return (!m_not_ready_count);
}