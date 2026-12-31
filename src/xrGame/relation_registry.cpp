//////////////////////////////////////////////////////////////////////////
// relation_registry.cpp:	реестр для хранения данных об отношении персонажа к
//							другим персонажам
//////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "relation_registry.h"
#include "InventoryOwner.h"
#include "entity_alive.h"
#include "Level.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "alife_registry_wrappers.h"

#include "character_community.h"
#include "character_reputation.h"
#include "character_rank.h"

#include "alife_object_registry.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "../xrScripts/script_engine.h"


//////////////////////////////////////////////////////////////////////////

SRelation::SRelation()
{
    m_iGoodwill = 0;
}

SRelation::~SRelation() = default;

//////////////////////////////////////////////////////////////////////////

void RELATION_DATA::clear()
{
    personal.clear();
    communities.clear();
}

void RELATION_DATA::load(IReader& stream)
{
    load_data(personal, stream);
    load_data(communities, stream);
}

void RELATION_DATA::save(IWriter& stream)
{
    save_data(personal, stream);
    save_data(communities, stream);
}

void RELATION_DATA::serialize(ISaveObject& Object)
{
    BEGIN_CHUNK(Object, "RELATION_DATA::personal")
    {
        Object << personal;
    }
    BEGIN_CHUNK(Object, "RELATION_DATA::communities")
    {
        Object << communities;
    }
}

//////////////////////////////////////////////////////////////////////////

RELATION_REGISTRY::RELATION_MAP_SPOTS::RELATION_MAP_SPOTS()
{
    spot_names[ALife::eRelationTypeFriend] = "friend_location";
    spot_names[ALife::eRelationTypeNeutral] = "neutral_location";
    spot_names[ALife::eRelationTypeEnemy] = "enemy_location";
    spot_names[ALife::eRelationTypeWorstEnemy] = "enemy_location";
    spot_names[ALife::eRelationTypeLast] = "neutral_location";
}
//////////////////////////////////////////////////////////////////////////

static xrCriticalSection RelationRegistryCS;

CRelationRegistryWrapper* RELATION_REGISTRY::m_relation_registry = nullptr;
RELATION_REGISTRY::FIGHT_VECTOR* RELATION_REGISTRY::m_fight_registry = nullptr;
RELATION_REGISTRY::RELATION_MAP_SPOTS* RELATION_REGISTRY::m_spot_names = nullptr;


//////////////////////////////////////////////////////////////////////////


RELATION_REGISTRY::RELATION_REGISTRY()
{
}

RELATION_REGISTRY::~RELATION_REGISTRY()
{
}

//////////////////////////////////////////////////////////////////////////

extern void load_attack_goodwill();
extern bool IsGameTypeSingle();
CRelationRegistryWrapper& RELATION_REGISTRY::relation_registry()
{
    xrCriticalSectionGuard guard(RelationRegistryCS);
    if (!m_relation_registry){
        m_relation_registry = new CRelationRegistryWrapper();
        load_attack_goodwill();
    }

    return *m_relation_registry;
}


RELATION_REGISTRY::FIGHT_VECTOR& RELATION_REGISTRY::fight_registry()
{
    if (!m_fight_registry)
        m_fight_registry = new FIGHT_VECTOR();

    return *m_fight_registry;
}

void RELATION_REGISTRY::clear_relation_registry()
{
    xr_delete(m_relation_registry);
    xr_delete(m_fight_registry);
    xr_delete(m_spot_names);
}

const shared_str& RELATION_REGISTRY::GetSpotName(ALife::ERelationType& type)
{
    if (!m_spot_names)
        m_spot_names = new RELATION_MAP_SPOTS();
    return m_spot_names->GetSpotName(type);
}

//////////////////////////////////////////////////////////////////////////

void RELATION_REGISTRY::ClearRelations(ALife::_OBJECT_ID person_id)
{
    xrCriticalSectionGuard guard(RelationRegistryCS);
    const RELATION_DATA* relation_data = relation_registry().registry().objects_ptr(person_id);
    if (relation_data)
    {
        relation_registry().registry().objects(person_id).clear();
    }
}



//////////////////////////////////////////////////////////////////////////
s32 RELATION_REGISTRY::GetGoodwill(ALife::_OBJECT_ID from, ALife::_OBJECT_ID to) const
{
    xrCriticalSectionGuard guard(RelationRegistryCS);
    const RELATION_DATA* relation_data = relation_registry().registry().objects_ptr(from);

    if (relation_data)
    {
        PERSONAL_RELATION_MAP::const_iterator it = relation_data->personal.find(to);
        if (relation_data->personal.end() != it)
        {
            const SRelation& relation = (*it).second;
            return relation.Goodwill();
        }
    }
    //если отношение еще не задано, то возвращаем нейтральное
    return 0;
}

void RELATION_REGISTRY::SetGoodwill(ALife::_OBJECT_ID from, ALife::_OBJECT_ID to, s32 goodwill)
{
    if (g_pGameLevel && Level().game_configured && OnClient())
        return;
    xrCriticalSectionGuard guard(RelationRegistryCS);
    RELATION_DATA& relation_data = relation_registry().registry().objects(from);

    static Ivector2 gw_limits = pSettings->r_ivector2(ACTIONS_POINTS_SECT, "personal_goodwill_limits");
    clamp(goodwill, gw_limits.x, gw_limits.y);

    relation_data.personal[to].SetGoodwill(goodwill);
}

void RELATION_REGISTRY::ForceSetGoodwill(ALife::_OBJECT_ID from, ALife::_OBJECT_ID to, s32 goodwill)
{
    if (g_pGameLevel && Level().game_configured && OnClient())
        return;
    xrCriticalSectionGuard guard(RelationRegistryCS);
    RELATION_DATA& relation_data = relation_registry().registry().objects(from);

    CSE_ALifeTraderAbstract* from_obj = smart_cast<CSE_ALifeTraderAbstract*>(ai().alife().objects().object(from));
    CSE_ALifeTraderAbstract* to_obj = smart_cast<CSE_ALifeTraderAbstract*>(ai().alife().objects().object(to));

    if (!from_obj||!to_obj){
        ai().script_engine().script_log(ScriptStorage::eLuaMessageTypeError,"RELATION_REGISTRY::ForceSetGoodwill  : cannot convert obj to CSE_ALifeTraderAbstract!");
        return;
    }
    s32 community_to_obj_goodwill = GetCommunityGoodwill(from_obj->Community(), to);
    s32 community_to_community_goodwill = GetCommunityRelation(from_obj->Community(), to_obj->Community());

    relation_data.personal[to].SetGoodwill(goodwill - community_to_obj_goodwill - community_to_community_goodwill);
}


void RELATION_REGISTRY::ChangeGoodwill(ALife::_OBJECT_ID from, ALife::_OBJECT_ID to, s32 delta_goodwill)
{
    if (g_pGameLevel && Level().game_configured && OnClient())
        return;
    xrCriticalSectionGuard guard(RelationRegistryCS);
    s32 new_goodwill = GetGoodwill(from, to)+ delta_goodwill;
    SetGoodwill(from, to, new_goodwill);
}

//////////////////////////////////////////////////////////////////////////
s32 RELATION_REGISTRY::GetCommunityGoodwill(s32 from_community, ALife::_OBJECT_ID to_character) const
{
    xrCriticalSectionGuard guard(RelationRegistryCS);
    const RELATION_DATA* relation_data = relation_registry().registry().objects_ptr(to_character);

    if (relation_data)
    {
        COMMUNITY_RELATION_MAP::const_iterator it = relation_data->communities.find(from_community);
        if (relation_data->communities.end() != it)
        {
            const SRelation& relation = it->second;
            return relation.Goodwill();
        }
    }
    //если отношение еще не задано, то возвращаем нейтральное
    return 0;
}

void RELATION_REGISTRY::SetCommunityGoodwill(s32 from_community, ALife::_OBJECT_ID to_character, s32 goodwill)
{
    if (g_pGameLevel && Level().game_configured && OnClient())
        return;
    xrCriticalSectionGuard guard(RelationRegistryCS);
    static Ivector2 gw_limits = pSettings->r_ivector2(ACTIONS_POINTS_SECT, "community_goodwill_limits");
    clamp(goodwill, gw_limits.x, gw_limits.y);
    RELATION_DATA& relation_data = relation_registry().registry().objects(to_character);

    relation_data.communities[from_community].SetGoodwill(goodwill);
}

void RELATION_REGISTRY::ChangeCommunityGoodwill(s32 from_community, ALife::_OBJECT_ID to_character, s32 delta_goodwill)
{
    if (g_pGameLevel && Level().game_configured && OnClient())
        return;
    xrCriticalSectionGuard guard(RelationRegistryCS);
    s32 gw = GetCommunityGoodwill(from_community, to_character)+ delta_goodwill;
    SetCommunityGoodwill(from_community, to_character, gw);
}
//////////////////////////////////////////////////////////////////////////

s32 RELATION_REGISTRY::GetCommunityRelation(s32 index1, s32 index2) const
{
    xrCriticalSectionGuard guard(RelationRegistryCS);
    return CHARACTER_COMMUNITY::relation(index1, index2);
}

s32 RELATION_REGISTRY::GetRankRelation(s32 rank1, s32 rank2) const
{
    CHARACTER_RANK rank_from, rank_to;
    rank_from.set(rank1);
    rank_to.set(rank2);
    return CHARACTER_RANK::relation(rank_from.index(), rank_to.index());
}

s32 RELATION_REGISTRY::GetReputationRelation(s32 rep1, s32 rep2) const
{
    CHARACTER_REPUTATION rep_from, rep_to;
    rep_from.set(rep1);
    rep_to.set(rep2);
    return CHARACTER_REPUTATION::relation(rep_from.index(), rep_to.index());
}

//////////////////////////////////////////////////////////////////////////

void RELATION_REGISTRY::SetCommunityRelation(s32 index1, s32 index2, s32 goodwill)
{
    if (g_pGameLevel && Level().game_configured && OnClient())
        return;
    xrCriticalSectionGuard guard(RelationRegistryCS);
    CHARACTER_COMMUNITY::set_relation(index1, index2, goodwill);
}


enum class RelationNetField : u8
{
    Personal,
    CommunityGoodwill,
    CommunityRelation,
    Character
};

constexpr u32 RelationRecordSize = sizeof(u8) + 2 * sizeof(u32) + sizeof(s32);
constexpr u32 CharacterRecordSize = RelationRecordSize + 2 * sizeof(s32);

void RELATION_REGISTRY::net_Export(ClientID recipient)
{
    if (!g_pGameLevel || !Level().Server || !ai().get_alife())
        return;

    xrServer& server = *Level().Server;
    IClient* host = server.GetServerClient();
    xr_vector<ClientID> recipients;
    auto collect = [&](IClient* client)
    {
        xrClientData* CL = static_cast<xrClientData*>(client);
        if (CL != host && CL->flags.bConnected && CL->net_Accepted && CL->net_Ready &&
            (!recipient.value() || recipient == CL->ID))
            recipients.push_back(CL->ID);
    };
    server.ForEachClientDo(collect);
    if (recipients.empty())
        return;

    xr_vector<NET_Packet> packets;
    packets.emplace_back();
    packets.back().w_begin(M_SV_RELATION_UPDATE);
    packets.back().w_bool(true); // Only the first chunk replaces the old registry.

    auto packet = [&](u32 size) -> NET_Packet&
    {
        if (packets.back().w_tell() + size > NET_PacketBatchSize)
        {
            packets.emplace_back();
            packets.back().w_begin(M_SV_RELATION_UPDATE);
            packets.back().w_bool(false);
        }
        return packets.back();
    };
    auto write = [&](RelationNetField field, u32 first, u32 second, s32 value)
    {
        NET_Packet& P = packet(RelationRecordSize);
        P.w_u8(u8(field));
        P.w_u32(first);
        P.w_u32(second);
        P.w_s32(value);
    };

    {
        xrCriticalSectionGuard guard(RelationRegistryCS);
        const auto& registry = ai().alife().registry().get<CRelationRegistry>().objects();
        for (const auto& [owner, data] : registry)
        {
            for (const auto& [target, relation] : data.personal)
                if (relation.Goodwill())
                    write(RelationNetField::Personal, owner, target, relation.Goodwill());
            for (const auto& [community, relation] : data.communities)
                if (relation.Goodwill())
                    write(RelationNetField::CommunityGoodwill, owner, community, relation.Goodwill());
        }

        const s32 count = CHARACTER_COMMUNITY::GetMaxIndex() + 1;
        for (s32 from = 0; from < count; ++from)
            for (s32 to = 0; to < count; ++to)
                write(RelationNetField::CommunityRelation, from, to, CHARACTER_COMMUNITY::relation(from, to));
    }

    // These values are already in CSE STATE, but change during gameplay.
    // Use the same authoritative source for both online and offline characters.
    for (const auto& [id, object] : ai().alife().objects().objects())
    {
        if (CSE_ALifeTraderAbstract* trader = object->cast_trader_abstract())
        {
            if (!object->s_name.size())
                continue;
            NET_Packet& P = packet(CharacterRecordSize);
            P.w_u8(u8(RelationNetField::Character));
            P.w_object_id(id);
            P.w_u32(object->s_name._get()->dwCRC);
            P.w_s32(trader->m_rank);
            P.w_s32(trader->m_reputation);
            P.w_s32(trader->m_community_index);
        }
    }

    for (NET_Packet& P : packets)
        for (ClientID id : recipients)
            server.SendTo(id, P, net_flags(true, true));
}

void RELATION_REGISTRY::net_Import(NET_Packet& P)
{
    if (!g_pGameLevel || !OnClient() || !ai().get_alife() || P.r_eof())
        return;

    const u32 start = P.r_tell();
    const bool reset = P.r_bool();
    // Validate complete record boundaries before replacing the client registry.
    while (!P.r_eof())
    {
        const auto field = static_cast<RelationNetField>(P.r_u8());
        if (field > RelationNetField::Character)
            return;
        const u32 size = (field == RelationNetField::Character ? CharacterRecordSize : RelationRecordSize) - sizeof(u8);
        if (P.r_elapsed() < size)
            return;
        P.r_seek(P.r_tell() + size);
    }
    P.r_seek(start + sizeof(u8));
    auto& registry = ai().alife().registry().get<CRelationRegistry>();
    if (reset)
    {
        xrCriticalSectionGuard guard(RelationRegistryCS);
        while (!registry.objects().empty())
            registry.remove(registry.objects().begin()->first);
    }

    const s32 communities = CHARACTER_COMMUNITY::GetMaxIndex() + 1;
    while (!P.r_eof())
    {
        const auto field = static_cast<RelationNetField>(P.r_u8());
        const u32 first = P.r_u32();
        const u32 second = P.r_u32();
        const s32 value = P.r_s32();
        switch (field)
        {
        case RelationNetField::Personal:
        case RelationNetField::CommunityGoodwill:
        {
            if (first == ALife::INVALID_OBJECT_ID ||
                (field == RelationNetField::Personal && second == ALife::INVALID_OBJECT_ID) ||
                (field == RelationNetField::CommunityGoodwill && second >= u32(communities)))
                break;
            xrCriticalSectionGuard guard(RelationRegistryCS);
            RELATION_DATA& data = relation_registry().registry().objects(first);
            if (field == RelationNetField::Personal)
                data.personal[second].SetGoodwill(value);
            else
                data.communities[second].SetGoodwill(value);
            break;
        }
        case RelationNetField::CommunityRelation:
        {
            if (first < u32(communities) && second < u32(communities) && value != -type_max(s32))
            {
                xrCriticalSectionGuard guard(RelationRegistryCS);
                CHARACTER_COMMUNITY::set_relation(first, second, value);
            }
            break;
        }
        case RelationNetField::Character:
        {
            const s32 rank = value;
            const s32 reputation = P.r_s32();
            const s32 community = P.r_s32();
            const bool valid_community = community >= 0 && community < communities;
            CSE_ALifeDynamicObject* entity = ai().alife().objects().object(first, true);
            if (entity && entity->s_name.size() && entity->s_name._get()->dwCRC == second)
            {
                if (CSE_ALifeTraderAbstract* trader = entity->cast_trader_abstract())
                {
                    if (rank != -type_max(s32))
                        trader->m_rank = rank;
                    if (reputation != -type_max(s32))
                        trader->m_reputation = reputation;
                    if (valid_community)
                        trader->m_community_index = community;
                }
            }

            CObject* object = Level().Objects.net_Find(first);
            if (!object || object->getDestroy() || !object->cNameSect().size() ||
                object->cNameSect()._get()->dwCRC != second)
                break;
            CInventoryOwner* owner = object->cast_inventory_owner();
            if (!owner)
                break;
            if (rank != -type_max(s32))
                owner->CharacterInfo().SetRank(rank);
            if (reputation != -type_max(s32))
                owner->CharacterInfo().SetReputation(reputation);
            if (valid_community && owner->Community() != community)
            {
                owner->CharacterInfo().SetCommunity(community);
                CEntityAlive* alive = owner->cast_entity_alive();
                if (alive && alive->g_Alive() && alive->registered_member())
                    alive->ChangeTeam(owner->CharacterInfo().Community().team(), alive->g_Squad(), alive->g_Group());
            }
            break;
        }
        }
    }
}
