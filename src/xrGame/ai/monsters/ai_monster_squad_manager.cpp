#include "StdAfx.h"
#include "ai_monster_squad_manager.h"
#include "ai_monster_squad.h"
#include "../../Entity.h"
#include "../../Level.h"

//////////////////////////////////////////////////////////////////////////
// SQUAD MANAGER Implementation
//////////////////////////////////////////////////////////////////////////
CMonsterSquadManager *g_monster_squad = 0;

CMonsterSquadManager::CMonsterSquadManager() = default;
CMonsterSquadManager::~CMonsterSquadManager()
{
    for (auto& squads : team)
        for (auto& groups : squads)
            for (CMonsterSquad*& squad : groups)
                xr_delete(squad);
}

void CMonsterSquadManager::register_member(u8 team_id, u8 squad_id, u8 group_id, CEntity *e)
{
    LinksCleanupFrame = u32(-1);
    if (team_id >= team.size())
        team.resize(team_id + 1);
    auto& squads = team[team_id];
    if (squad_id >= squads.size())
        squads.resize(squad_id + 1);
    auto& groups = squads[squad_id];
    if (group_id >= groups.size())
        groups.resize(group_id + 1, nullptr);

    CMonsterSquad*& squad = groups[group_id];
    if (!squad)
        squad = new CMonsterSquad();
    squad->RegisterMember(e);
}

void CMonsterSquadManager::remove_member(u8 team_id, u8 squad_id, u8 group_id, CEntity *e)
{
    if (CMonsterSquad* squad = get_squad(team_id, squad_id, group_id))
        squad->RemoveMember(e);
}

CMonsterSquad *CMonsterSquadManager::get_squad(u8 team_id, u8 squad_id, u8 group_id)
{
    if (team_id >= team.size() || squad_id >= team[team_id].size() || group_id >= team[team_id][squad_id].size())
        return nullptr;
    return team[team_id][squad_id][group_id];
}

CMonsterSquad *CMonsterSquadManager::get_squad(const CEntity *entity)
{
    return entity ? get_squad(u8(entity->g_Team()), u8(entity->g_Squad()), u8(entity->g_Group())) : nullptr;
}

void CMonsterSquadManager::update(CEntity *entity)
{
    PROF_EVENT("Update Squad");

    CMonsterSquad *squad = get_squad(entity);
    if (squad && squad->SquadActive() && (squad->GetLeader() == entity)) {
        squad->UpdateSquadCommands();
    }
}

void CMonsterSquadManager::remove_links(CObject *O)
{
    if (g_pGameLevel && Level().IsWorldTeardown())
    {
        return;
    }
    // No polling on ordinary frames. Deduplicate only deletion broadcasts;
    // every recipient continues to remove its own private references.
    if (LinksCleanupFrame != Device.dwFrame)
    {
        LinksCleanupFrame = Device.dwFrame;
        CleanedLinks.clear();
    }
    if (!CleanedLinks.insert(O).second)
    {
        return;
    }
    for (u32 team_id=0; team_id<team.size();team_id++) {
        for (u32 squad_id=0; squad_id<team[team_id].size(); squad_id++) {
            for (u32 group_id=0; group_id<team[team_id][squad_id].size(); group_id++) {
                CMonsterSquad *squad = team[team_id][squad_id][group_id];
                if (squad) squad->remove_links(O);
            }
        }
    }

}

void CMonsterSquadManager::ClearLinksForTeardown()
{
    for (auto& Team : team)
    {
        for (auto& Squad : Team)
        {
            for (auto* Group : Squad)
            {
                if (Group)
                {
                    Group->ClearLinksForTeardown();
                }
            }
        }
    }
    xr_hash_set<const CObject*>().swap(CleanedLinks);
    LinksCleanupFrame = u32(-1);
}
