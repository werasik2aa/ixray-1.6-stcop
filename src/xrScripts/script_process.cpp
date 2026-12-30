////////////////////////////////////////////////////////////////////////////
//	Module 		: script_process.cpp
//	Created 	: 19.09.2003
//  Modified 	: 29.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Script process class
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "script_engine.h"
#include "script_process.h"
#include "script_thread.h"
#include "../xrServerEntities/object_broker.h"

SCRIPTS_API string4096 g_ca_stdout;

CScriptProcess::CScriptProcess(CScriptEngine& engine, shared_str name, shared_str scripts) :
    Owner(&engine),
    m_name(name)
{
#ifdef DEBUG
    Msg("* Initializing %s script process",*m_name);
#endif

    string256 I;
    for (u32 i=0, n = _GetItemCount(*scripts); i<n; ++i)
        add_script(_GetItem(*scripts,i,I),false,false);

    m_iterator = 0;
}

CScriptProcess::~CScriptProcess()
{
    DestroyScripts();
}

void CScriptProcess::DestroyScripts()
{
    if (m_scripts.empty())
    {
        return;
    }

    delete_data(m_scripts);
}

void CScriptProcess::run_scripts()
{
    while (!m_scripts_to_run.empty())
    {
        CScriptToRun script_to_run = std::move(m_scripts_to_run.back());
        m_scripts_to_run.pop_back();

        CScriptThread* script = new CScriptThread(*Owner, script_to_run.m_script_name.c_str(), script_to_run.m_do_string, script_to_run.m_reload);

        if (script->active())
            m_scripts.push_back(script);
        else
            xr_delete(script);
    }
}

// Oles:
//		changed to process one script per-frame
//		changed log-output to stack-based buffer (avoid persistent 4K storage)
void CScriptProcess::update()
{
    PROF_EVENT("CScriptProcess::update");
#ifdef DBG_DISABLE_SCRIPTS
    m_scripts_to_run.clear();
    return;
#endif

    run_scripts();

    if (m_scripts.empty())
        return;

    // update script
    g_ca_stdout[0] = 0;
    u32 _id = (++m_iterator)%m_scripts.size();
    if (!m_scripts[_id]->update()) {
        xr_delete(m_scripts[_id]);
        m_scripts.erase(m_scripts.begin() + _id);
        --m_iterator; // try to avoid skipping
    }

    if (g_ca_stdout[0]) {
        fputc(0,stderr);
        Owner->script_log(ScriptStorage::eLuaMessageTypeInfo,"%s",g_ca_stdout);
        fflush(stderr);
    }

#if defined(DEBUG)
    try {
#pragma todo ("Dima cant find this function 'lua_setgcthreshold' ")
        lua_gc(Owner->lua(), LUA_GCSTEP, 0);
    }
    catch (...) {
    }
#endif
}

void CScriptProcess::add_script(const char* script_name,bool do_string, bool reload)
{
    m_scripts_to_run.emplace_back(script_name, do_string, reload);
}