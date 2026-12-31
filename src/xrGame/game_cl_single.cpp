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
#include "xrMessages.h"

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
    DestroyALife();
}

void game_cl_Single::DestroyALife()
{
    if (m_alife_simulator)
    {
        m_alife_simulator->destroy();
        xr_delete(m_alife_simulator);
    }
}

void game_cl_Single::Init()
{
    inherited::Init();
    if (OnClient() && !Level().IsDemoPlay() && !ai().get_alife() &&
        !xr_strcmp(g_pGamePersistent->m_game_params.m_alife, "alife"))
        m_alife_simulator = new CALifeSimulator(nullptr, &Level().m_caServerOptions);
}

CUIGameCustom* game_cl_Single::createGameUI()
{
    m_game_ui_custom = smart_cast<CUIGameSP*>(NEW_INSTANCE(CLSID_GAME_UI_SINGLE));
    R_ASSERT(m_game_ui_custom);
    m_game_ui_custom->Load();
    m_game_ui_custom->SetClGame(this);
    return m_game_ui_custom;
}

char* game_cl_Single::getTeamSection(int Team)
{
    return nullptr;
}

void game_cl_Single::OnEvent(u16 event, NET_Packet& P)
{
    CALifeSimulator* alife = OnClient() ? ai().get_alife() : nullptr;
    if (!alife || P.r_elapsed() < sizeof(ALife::_OBJECT_ID) + sizeof(u8))
        return;

    const ALife::_OBJECT_ID id = P.r_object_id();
	const RestrictionSpace::ERestrictorTypes type = RestrictionSpace::ERestrictorTypes(P.r_u8());

    switch (event)
	{
		case M_ADD_RESTRICTION:
		{
			alife->add_restriction(id, type, P.r_object_id());
			break;
		}
		case M_REMOVE_RESTRICTION:
		{
			alife->remove_restriction(id, type, P.r_object_id());
			break;
		}
		case M_REMOVE_ALL_RESTRICTIONS:
		{
			alife->remove_all_restrictions(id, type);
			break;
		}
    }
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