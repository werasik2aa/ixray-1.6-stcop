#include "StdAfx.h"
#include "pch_script.h"
#include "game_cl_single.h"
#include "UIGameSP.h"
#include "Actor.h"
#include "clsid_game.h"
#include "Level.h"
#include "ai_space.h"
#include "alife_simulator.h"
#include "alife_time_manager.h"

using namespace luabind;

ESingleGameDifficulty g_SingleGameDifficulty = egdStalker;

xr_token difficulty_type_token [ ]={
    { "gd_novice", egdNovice },
    { "gd_stalker", egdStalker },
    { "gd_veteran", egdVeteran },
    { "gd_master", egdMaster },
    { 0, 0 }
};

game_cl_Single::game_cl_Single()
{
}

game_cl_Single::~game_cl_Single()
{
    delete_data(m_alife_simulator);
}

void game_cl_Single::Init()
{
    inherited::Init();
    if (OnClient() && !Level().IsDemoPlay() && !Level().UseLocalTransport() && !ai().get_alife() &&
        !xr_strcmp(g_pGamePersistent->m_game_params.m_alife, "alife"))
        m_alife_simulator = new CALifeSimulator(nullptr, &Level().m_caServerOptions);
}

CUIGameCustom* game_cl_Single::createGameUI()
{
    CLASS_ID clsid = CLSID_GAME_UI_SINGLE;
    CUIGameSP* pUIGame = smart_cast<CUIGameSP*> (NEW_INSTANCE(clsid));
    R_ASSERT(pUIGame);
    pUIGame->Load();
    pUIGame->SetClGame(this);
    pUIGame->Init(0);
    pUIGame->Init(1);
    pUIGame->Init(2);
    return pUIGame;
}

char* game_cl_Single::getTeamSection(int Team)
{
    return nullptr;
}

void game_cl_Single::OnDifficultyChanged()
{
    if (CActor* actor = Actor())
        actor->OnDifficultyChanged();
}

void game_cl_Single::SetGameTimeFactor(const float fTimeFactor)
{
    if (OnServer())
        Level().Server->game->SetGameTimeFactor(fTimeFactor);
}

void game_cl_Single::SetEnvironmentGameTimeFactor(const float fTimeFactor)
{
    if (OnServer() && ai().get_alife() && ai().alife().initialized())
        Level().Server->game->SetGameTimeFactor(fTimeFactor);
    else
        inherited::SetEnvironmentGameTimeFactor(fTimeFactor);
}

#pragma optimize("s",on)
template<>
void CScriptGameDifficulty::script_register(lua_State *L)
{
    module(L)
        [
            class_<enum_exporter<ESingleGameDifficulty> >("game_difficulty")
            .enum_("game_difficulty")
            [
                value("novice", int(egdNovice)),
                value("stalker", int(egdStalker)),
                value("veteran", int(egdVeteran)),
                value("master", int(egdMaster))
            ]
        ];
}