////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_simulator_script.cpp
//	Created 	: 25.12.2002
//  Modified 	: 13.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator script export
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "pch_script.h"
#include "alife_simulator.h"
#include "ai_space.h"
#include "alife_object_registry.h"
#include "alife_story_registry.h"
#include "../xrScripts/script_engine.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "restriction_space.h"
#include "alife_graph_registry.h"
#include "alife_spawn_registry.h"
#include "alife_registry_container.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "Level.h"
#include "game_sv_single.h"

#include <luabind/iterator_policy.hpp>
#include <luabind/iterator_pair_policy.hpp>
#include <Actor.h>


using namespace luabind;

typedef xr_vector<std::pair<shared_str,int> > STORY_PAIRS;
typedef STORY_PAIRS SPAWN_STORY_PAIRS;
const char* _INVALID_STORY_ID = "INVALID_STORY_ID";
const char* _INVALID_SPAWN_STORY_ID = "INVALID_SPAWN_STORY_ID";
STORY_PAIRS story_ids;
SPAWN_STORY_PAIRS spawn_story_ids;

namespace ScriptALifeDetail
{
    luabind::object NilForScript(lua_State* state)
    {
        lua_pushnil(state);
        luabind::object nil(state);
        nil.set();
        return nil;
    }

    luabind::object ObjectForScript(lua_State* state, CSE_ALifeDynamicObject* object)
    {
        if (object == nullptr)
            return NilForScript(state);
        if (CSE_ALifeSmartZone* smart = object->cast_smart_zone(); smart != nullptr)
            return { state, smart };
        return { state, object };
    }

    luabind::object ObjectForScript(lua_State* state, CSE_Abstract* entity)
    {
        if (entity == nullptr)
            return NilForScript(state);
        CSE_ALifeDynamicObject* dynamic = entity->cast_alife_dynamic_object();
        CSE_ALifeSmartZone* smart = entity->cast_smart_zone();
        CSE_ALifeObject* base = entity->cast_alife_object();
        if (dynamic != nullptr)
            return ObjectForScript(state, dynamic);
        if (smart != nullptr)
            return { state, smart };
        if (base != nullptr)
            return { state, base };
        return NilForScript(state);
    }
}

CALifeSimulator *alife()
{
    return const_cast<CALifeSimulator*>(ai().get_alife());
}

luabind::object alife_object(const CALifeSimulator *self_, ALife::_OBJECT_ID object_id)
{
    if (self_ == nullptr)
        return ScriptALifeDetail::NilForScript(ai().script_engine().lua());
    lua_State* state = ai().script_engine().lua();
    if (CSE_ALifeDynamicObject* object = self_->objects().object(object_id, true))
        return ScriptALifeDetail::ObjectForScript(state, object);
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);

    xrServer& server = self_->server();
    CSE_Abstract* entity = server.ID_to_entity(object_id);
    if (entity == nullptr && self_->MissingObjectDiagnosticCount++ < 64)
        Msg("* ALife object lookup: id=%u, entity=%p, registry=%zu, online=%u", object_id, entity, self_->objects().objects().size(), server.GetEntitiesNum());
    return ScriptALifeDetail::ObjectForScript(state, entity);
}

const CALifeObjectRegistry::OBJECT_REGISTRY& alife_objects(const CALifeSimulator* self)
{
    VERIFY(self);
    return self->objects().objects();
}

bool valid_object_id(const CALifeSimulator *self_, ALife::_OBJECT_ID object_id)
{
    VERIFY(self_);
    return (object_id != ALife::INVALID_OBJECT_ID);
}

ALife::_OBJECT_ID last_valid_id(const CALifeSimulator *self_)
{
    VERIFY(self_);
    if (g_pGameLevel && OnServer())
        return self_->server().TopValidID();
    const auto& objects = self_->objects().objects();
    return objects.empty() ? ALife::INVALID_OBJECT_ID : objects.rbegin()->first;
}

luabind::object story_object_id(const char* storyId)
{
    lua_State* state = ai().script_engine().lua();
    if (!storyId || !*storyId || !alife())
        return ScriptALifeDetail::NilForScript(state);

    luabind::functor<luabind::object> getRegistry;
    if (!ai().script_engine().functor("story_objects.get_story_objects_registry", getRegistry, true))
        return ScriptALifeDetail::NilForScript(state);

    luabind::object registry = getRegistry();
    luabind::object ids = registry["id_by_story_id"];
    if (ids.type() != LUA_TTABLE)
        return ScriptALifeDetail::NilForScript(state);

    luabind::object value = ids[storyId];
    if (value.type() != LUA_TNUMBER)
        return ScriptALifeDetail::NilForScript(state);

    const ALife::_OBJECT_ID id = luabind::object_cast<ALife::_OBJECT_ID>(value);
    if (id == ALife::INVALID_OBJECT_ID)
        return ScriptALifeDetail::NilForScript(state);
    return { state, id };
}

luabind::object alife_object(const CALifeSimulator *self_, const char* name)
{
    VERIFY(self_);
    if (!name || !name[0])
        return ScriptALifeDetail::NilForScript(ai().script_engine().lua());
    lua_State* state = ai().script_engine().lua();
    for (CALifeObjectRegistry::OBJECT_REGISTRY::const_iterator it = self_->objects().objects().begin(); it != self_->objects().objects().end(); ++it)
    {
        CSE_ALifeDynamicObject* object = it->second;
        if (xr_strcmp(object->name_replace(), name) == 0)
            return ScriptALifeDetail::ObjectForScript(state, object);
    }
    return ScriptALifeDetail::NilForScript(state);
}

luabind::object alife_object(const CALifeSimulator *self_, ALife::_OBJECT_ID id, bool no_assert)
{
    if (self_ == nullptr)
        return ScriptALifeDetail::NilForScript(ai().script_engine().lua());
    lua_State* state = ai().script_engine().lua();
    if (CSE_ALifeDynamicObject* object = self_->objects().object(id, no_assert))
        return ScriptALifeDetail::ObjectForScript(state, object);
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);
    return ScriptALifeDetail::ObjectForScript(state, self_->server().ID_to_entity(id));
}

luabind::object alife_story_object(const CALifeSimulator *self_, ALife::_STORY_ID id)
{
    if (self_ == nullptr)
        return ScriptALifeDetail::NilForScript(ai().script_engine().lua());
    lua_State* state = ai().script_engine().lua();
    return ScriptALifeDetail::ObjectForScript(state, self_->story_objects().object(id, true));
}

template <typename _id_type>
void generate_story_ids
(
    STORY_PAIRS& result,
    _id_type INVALID_ID,
    const char* section_name,
    const char* INVALID_ID_STRING,
    const char* invalid_id_description,
    const char* invalid_id_redefinition,
    const char* duplicated_id_description
)
{
    result.clear();

    CInifile* Ini = pGameIni;

    const char* N, * V;
    u32 k;
    shared_str temp;
    const char* section = section_name;
    R_ASSERT(Ini->section_exist(section));

    for (k = 0; Ini->r_line(section, k, &N, &V); ++k)
    {
        temp = Ini->r_string_wb(section, N);

        R_ASSERT3(!strchr(*temp, ' '), invalid_id_description, *temp);
        R_ASSERT2(xr_strcmp(*temp, INVALID_ID_STRING), invalid_id_redefinition);

        STORY_PAIRS::const_iterator I = result.begin();
        STORY_PAIRS::const_iterator E = result.end();
        for (; I != E; ++I)
            R_ASSERT3((*I).first != temp, duplicated_id_description, *temp);

        result.push_back(std::make_pair(*temp, atoi(N)));
    }

    result.push_back(std::make_pair(INVALID_ID_STRING, INVALID_ID));
}

void kill_entity0(CALifeSimulator *alife, CSE_ALifeMonsterAbstract *monster, const GameGraph::_GRAPH_ID &game_vertex_id)
{
    if (OnClient())
        return;

    alife->kill_entity(monster,game_vertex_id,0);
}

void kill_entity1(CALifeSimulator *alife, CSE_ALifeMonsterAbstract *monster)
{
    if (OnClient())
        return;

    alife->kill_entity(monster,monster->m_tGraphID,0);
}

void add_in_restriction(CALifeSimulator *alife, CSE_ALifeMonsterAbstract *monster, ALife::_OBJECT_ID id)
{
    if (OnClient())
        return;

    alife->add_restriction(monster->ID, RestrictionSpace::eRestrictorTypeIn, id);
}

void add_out_restriction(CALifeSimulator *alife, CSE_ALifeMonsterAbstract *monster, ALife::_OBJECT_ID id)
{
    if (OnClient())
        return;

    alife->add_restriction(monster->ID, RestrictionSpace::eRestrictorTypeOut, id);
}

void remove_in_restriction(CALifeSimulator *alife, CSE_ALifeMonsterAbstract *monster, ALife::_OBJECT_ID id)
{
    if (OnClient())
        return;

    alife->remove_restriction(monster->ID, RestrictionSpace::eRestrictorTypeIn, id);
}

void remove_out_restriction(CALifeSimulator *alife, CSE_ALifeMonsterAbstract *monster, ALife::_OBJECT_ID id)
{
    if (OnClient())
        return;

    alife->remove_restriction(monster->ID, RestrictionSpace::eRestrictorTypeOut, id);
}

u32 get_level_id(CALifeSimulator *self_)
{
    return self_->graph().has_level() ? self_->graph().level().level_id() : u32(GameGraph::_LEVEL_ID(-1));
}

luabind::object CALifeSimulator__create(CALifeSimulator *self_, ALife::_SPAWN_ID spawn_id)
{
    lua_State* state = ai().script_engine().lua();
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);
    if (!Level().HasLevelResource(ELevelResource::Spawn))
    {
        Msg("! ALife spawn id[%i] rejected: the spawn resource is disabled", spawn_id);
        return ScriptALifeDetail::NilForScript(state);
    }
    const CALifeSpawnRegistry::SPAWN_GRAPH::CVertex* vertex = ai().alife().spawns().spawns().vertex(spawn_id);
    if (!vertex)
    {
        Msg("! Spawn id[%i] not found in spawns list!", spawn_id);
        g_pScriptEngine->print_stack();
        return ScriptALifeDetail::NilForScript(state);
    }

    CSE_ALifeDynamicObject* spawn = vertex->data()->object().cast_alife_dynamic_object();
    THROW(spawn);

    CSE_ALifeDynamicObject *object;
    self_->create(object,spawn,spawn_id);

    return ScriptALifeDetail::ObjectForScript(state, object);
}

luabind::object CALifeSimulator__spawn_item(CALifeSimulator *self_, const char* section, const Fvector &position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id)
{
    lua_State* state = ai().script_engine().lua();
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);
    THROW(self_);
    if (!pSettings->section_exist(section))
    {
        Msg("! Section [%s] not found in game configs!", section);
        g_pScriptEngine->print_stack();
    }

    CSE_Abstract* result = self_->spawn_item(section, position, level_vertex_id, game_vertex_id, ALife::INVALID_OBJECT_ID);
    if (result == nullptr)
        Msg("! Script ALife spawn returned null for '%s', node=%u, graph=%u", section, level_vertex_id, game_vertex_id);
    return ScriptALifeDetail::ObjectForScript(state, result);
}

CSE_Abstract *CALifeSimulator__spawn_item_build(CALifeSimulator *self_, const char* section, const Fvector &position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID id_parent, const char* build, const char* attach_bone)
{
    if (OnClient())
        return nullptr;

    auto SetAttachBone = [attach_bone](CSE_Abstract* Item)
    {
        CSE_ALifeInventoryItem* InventoryItem = attach_bone && Item ? Item->cast_inventory_item() : nullptr;
        if (InventoryItem)
        {
            InventoryItem->m_attach_bone = attach_bone;
        }
        return Item;
    };

    if (!pSettings->section_exist(section))
    {
        Msg("! Section [%s] not found in game configs!", section);
        g_pScriptEngine->print_stack();
    }

    if (id_parent == ALife::INVALID_OBJECT_ID)
        return self_->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent, true, build);

    CSE_ALifeDynamicObject* object = ai().alife().objects().object(id_parent, true);
    if (!object)
    {
        Msg("! invalid parent id [%d] specified", id_parent);
        return nullptr;
    }
    if (!object->m_bOnline)
        return SetAttachBone(self_->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent, true, build));

    CSE_Abstract* item = SetAttachBone(self_->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent, false));
    if (item == nullptr)
        return nullptr;
    NET_Packet packet;
    item->Spawn_Write(packet, false);
    self_->server().FreeID(item->ID, 0);
    F_entity_Destroy(item);

    ClientID clientID;
    clientID.set(ALife::INVALID_OBJECT_ID);
    u16 dummy;
    packet.r_begin(dummy);
    VERIFY(dummy == M_SPAWN);
    CSE_Abstract* result = self_->server().Process_spawn(packet, clientID);
    if (CSE_ALifeObject* alifeObject = smart_cast<CSE_ALifeObject*>(result))
        alifeObject->spawn_build(build);
    return result;
}

CSE_Abstract *CALifeSimulator__spawn_item2(CALifeSimulator *self_, const char* section, const Fvector &position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID id_parent)
{
    return CALifeSimulator__spawn_item_build(self_, section, position, level_vertex_id, game_vertex_id, id_parent, nullptr, nullptr);
}

luabind::object CALifeSimulator__spawn_item2_script(CALifeSimulator* self_, const char* section, const Fvector& position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID id_parent)
{
    lua_State* state = ai().script_engine().lua();
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);
    CSE_Abstract* result = CALifeSimulator__spawn_item2(self_, section, position, level_vertex_id, game_vertex_id, id_parent);
    luabind::object bound = ScriptALifeDetail::ObjectForScript(state, result);
    if (result == nullptr || bound.type() == LUA_TNIL)
        Msg("! Script ALife parented spawn binding: section=%s, parent=%u, native=%p, lua-type=%d", section, id_parent, result, bound.type());
    return bound;
}

// Allows to call alife():register(se_obj) manually afterward so that packet editing can be done safely when spawning object with a parent
luabind::object CALifeSimulator__spawn_item3(CALifeSimulator *self, const char* section, const Fvector &position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID id_parent, bool reg = true)
{
    lua_State* state = ai().script_engine().lua();
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);
    if (reg == true)
        return CALifeSimulator__spawn_item2_script(self, section, position, level_vertex_id, game_vertex_id, id_parent);

    if (!pSettings->section_exist(section))
    {
        Msg("! Section [%s] not found in game configs!", section);
        g_pScriptEngine->print_stack();
    }

    if (id_parent == ALife::INVALID_OBJECT_ID)
        return ScriptALifeDetail::ObjectForScript(state, self->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent));

    CSE_ALifeDynamicObject *object = ai().alife().objects().object(id_parent, true);
    if (!object) {
        Msg("! invalid parent id [%d] specified", id_parent);
        return ScriptALifeDetail::NilForScript(state);
    }

    if (!object->m_bOnline)
        return ScriptALifeDetail::ObjectForScript(state, self->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent));

    CSE_Abstract *item = self->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent, false);

    return ScriptALifeDetail::ObjectForScript(state, item);
}

luabind::object CALifeSimulator__spawn_ammo(CALifeSimulator *self_, const char* section, const Fvector &position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID id_parent, int ammo_to_spawn)
{
    lua_State* state = ai().script_engine().lua();
    if (OnClient())
        return ScriptALifeDetail::NilForScript(state);
    if (!self_)
        return ScriptALifeDetail::NilForScript(state);


    CSE_ALifeDynamicObject* object = nullptr;
    if (id_parent != ALife::INVALID_OBJECT_ID)
    {
        object = ai().alife().objects().object(id_parent, true);
        if (!object)
        {
            Msg("! invalid parent id [%d] specified", id_parent);
            return ScriptALifeDetail::NilForScript(state);
        }
    }

    if (!object || !object->m_bOnline)
    {
        CSE_Abstract* item = self_->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent);
        CSE_ALifeItemAmmo* ammo = item->cast_item_ammo();
        THROW(ammo);
        THROW(ammo->m_boxSize >= ammo_to_spawn);
        ammo->a_elapsed = (u16)ammo_to_spawn;
        return ScriptALifeDetail::ObjectForScript(state, item);
    }

    CSE_Abstract* item = self_->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent, false);
    CSE_ALifeItemAmmo* ammo = item->cast_item_ammo();
    THROW(ammo);
    THROW(ammo->m_boxSize >= ammo_to_spawn);
    ammo->a_elapsed = (u16)ammo_to_spawn;
    NET_Packet packet;
    item->Spawn_Write(packet, false);
    self_->server().FreeID(item->ID, 0);
    F_entity_Destroy(item);

    ClientID clientID;
    clientID.set(ALife::INVALID_OBJECT_ID);
    u16 dummy;
    packet.r_begin(dummy);
    VERIFY(dummy == M_SPAWN);
    return ScriptALifeDetail::ObjectForScript(state, self_->server().Process_spawn(packet, clientID));
}

ALife::_SPAWN_ID CALifeSimulator__spawn_id(CALifeSimulator *self_, ALife::_SPAWN_STORY_ID spawn_story_id)
{
    return (((const CALifeSimulator *)self_)->spawns().spawn_id(spawn_story_id));
}

void CALifeSimulator__release(CALifeSimulator* self_, CSE_Abstract* object)
{
    if (OnClient())
        return;

    VERIFY(self_);

    if (!object)
    {
        return;
    }

    CSE_ALifeObject* alife_object = object->cast_alife_object();

    if (alife_object != nullptr && !alife_object->m_bOnline)
    {
        self_->release(object, true);
        return;
    }

    NET_Packet packet;
    packet.w_begin(M_EVENT);
    packet.w_u32(Level().timeServer());
    packet.w_u16(GE_DESTROY);
    packet.w_object_id(object->ID);
    Level().Send(packet, net_flags(true, true));
}

const char* get_level_name(const CALifeSimulator *self_, int level_id)
{
    if (level_id < 0 || !ai().game_graph().header().level_exist((GameGraph::_LEVEL_ID)level_id))
        return "unknown";
    return *ai().game_graph().header().level((GameGraph::_LEVEL_ID)level_id).name();
}

CSE_ALifeCreatureActor *get_actor(const CALifeSimulator *self_)
{
	THROW(self_);
    return self_->graph().actor();
}

static ALife::_OBJECT_ID info_registry_id(const CALifeSimulator* alife, ALife::_OBJECT_ID id)
{
    if (id == 0 || !IsGameTypeSingle())
        return id;

    CSE_ALifeDynamicObject* object = alife->objects().object(id, true);
    return smart_cast<CSE_ALifeCreatureActor*>(object) ? 0 : id;
}

KNOWN_INFO_CONTAINER* registry(const CALifeSimulator* self_, const ALife::_OBJECT_ID& id)
{
    THROW(self_);
    return self_->registry().get<CInfoPortionRegistry>().object(info_registry_id(self_, id), true);
}

bool has_info(const CALifeSimulator *self_, const ALife::_OBJECT_ID &id, const char* info_id)
{
	KNOWN_INFO_CONTAINER* known_info = registry(self_, id);
	return known_info && known_info->HasInfo(info_id);
}

bool dont_has_info(const CALifeSimulator *self_, const ALife::_OBJECT_ID &id, const char* info_id)
{
    THROW(self_);
    // absurdly, but only because of scriptwriters needs
    return !has_info(self_,id,info_id);
}

void set_objects_per_update(CALifeSimulator* self, u32 count)
{
    self->objects_per_update(count);
}

static void ChangeAlifeInfo(const CALifeSimulator* alife, ALife::_OBJECT_ID id, const char* info_id, bool add)
{
    if (!info_id || !*info_id)
        return;

    const shared_str info = info_id;
    const bool story = info_registry_id(alife, id) == 0;
    const bool authority = OnServer();
    if (story && !authority && !CInventoryOwner::IsLocalInfo(info))
    {
        if (Actor())
            Actor()->TransferInfo(info, add);
        return;
    }

    KNOWN_INFO_CONTAINER* known_info = registry(alife, id);
    if (!known_info || known_info->HasInfo(info) == add)
        return;

    const u64 time = Level().GetGameTime();
    if (add)
        known_info->AddInfo(info, time);
    else
        known_info->RemoveInfo(info);

    if (!story || !authority || CInventoryOwner::IsLocalInfo(info) || !Level().game_configured)
        return;

    xrServer& server = alife->server();
    IClient* host = server.GetServerClient();
    if (!host || server.GetClientsCount() <= 1)
        return;

    NET_Packet P;
    P.w_begin(M_SERVER_INFO_PORTIONS);
    P.w_u8(add ? 0 : 2); // Incremental registry add/remove, without replaying callbacks.
    P.w_stringZ(info);
    P.w_u64(time);
    server.SendBroadcast(host->ID, P, net_flags(true, true));
}

void AlifeGiveInfo(const CALifeSimulator* alife, const ALife::_OBJECT_ID& id, const char* info_id)
{
    ChangeAlifeInfo(alife, id, info_id, true);
}

void AlifeRemoveInfo(const CALifeSimulator* alife, const ALife::_OBJECT_ID& id, const char* info_id)
{
    ChangeAlifeInfo(alife, id, info_id, false);
}
void teleport_object(CALifeSimulator* alife, ALife::_OBJECT_ID id, GameGraph::_GRAPH_ID game_vertex_id, u32 level_vertex_id, const Fvector& position)
{
    if (OnClient())
        return;

    alife->teleport_object(id, game_vertex_id, level_vertex_id, position);
}

void IterateInfo(const CALifeSimulator* alife, const ALife::_OBJECT_ID& id, const luabind::functor<bool>& functor)
{
	const KNOWN_INFO_CONTAINER* known_info = registry(alife, id);
    if (!known_info) return;
	// iterate over all known info portions and call the provided functor for each one
    for (const auto& it : known_info->Data)
        if (functor(id, (const char*)(it).info_id.c_str()))
            return;
}

CSE_Abstract* reprocess_spawn(CALifeSimulator* self, CSE_Abstract* object)
{
    if (OnClient() || !self || !object || object->ID == ALife::INVALID_OBJECT_ID)
        return nullptr;

    xrServer& server = self->server();
    if (CSE_Abstract* registered = server.ID_to_entity(object->ID))
        return registered == object ? object : nullptr;
    if (CSE_Abstract* registered = self->objects().object(object->ID, true))
        return registered == object ? object : nullptr;

    NET_Packet P;
    object->Spawn_Write(P, false);

    ClientID clientID(ALife::INVALID_OBJECT_ID);
    if (CSE_Abstract* parent = server.ID_to_entity(object->ID_Parent))
        if (parent->owner)
            clientID = parent->owner->ID;

    server.FreeID(object->ID, 0);
    F_entity_Destroy(object);

    return server.Process_spawn(P, clientID);
}

CSE_Abstract* try_to_clone_object(CALifeSimulator* self, CSE_Abstract* object, const char* section, const Fvector& position, u32 level_vertex_id, GameGraph::_GRAPH_ID game_vertex_id, ALife::_OBJECT_ID id_parent, bool bRegister = true)
{
    if (OnClient() || !self)
        return nullptr;

    CSE_ALifeItemWeaponMagazined* wpnmag = smart_cast<CSE_ALifeItemWeaponMagazined*>(object);
    if (!wpnmag)
        return nullptr;

    CSE_Abstract* absClone = self->spawn_item(section, position, level_vertex_id, game_vertex_id, id_parent, false);
    if (!absClone)
        return nullptr;

    CSE_ALifeItemWeaponMagazined* clone = smart_cast<CSE_ALifeItemWeaponMagazined*>(absClone);
    if (!clone)
    {
        self->server().FreeID(absClone->ID, 0);
        F_entity_Destroy(absClone);
        return nullptr;
    }

    clone->wpn_flags = wpnmag->wpn_flags;
    clone->m_addon_flags = wpnmag->m_addon_flags;
    clone->m_fCondition = wpnmag->m_fCondition;
    clone->a_ammo_type = wpnmag->a_ammo_type;
    clone->m_upgrades = wpnmag->m_upgrades;
    clone->a_elapsed = wpnmag->a_elapsed;

    return bRegister ? reprocess_spawn(self, absClone) : absClone;
}

xr_vector<ALife::_OBJECT_ID>& get_children(const CALifeSimulator* self, CSE_Abstract* object)
{
    VERIFY(self);
    return object->children;
}

void set_start_position_from_smart(const char* smartName)
{
    string64 tmp;
    xr_sprintf(tmp, "%s", smartName);
    g_start_position_smart = tmp;
}
void set_start_position(Fvector& pos)
{
    g_start_position = pos;
}
void set_start_game_vertex_id(int id)
{
    g_start_game_vertex_id = id;
}

// Degraded sessions (sandbox/viewer) have no alife simulator; scripts still
// marshal their storage through these hooks, so keep a process-local fallback
// buffer to let the script-side save/load round-trip correctly.
static xr_vector<char> g_marshal_fallback_data;

int get_marshalized_data(lua_State* L)
{
    if (ai().get_alife() == nullptr)
    {
        lua_pushlstring(L, (const char*)g_marshal_fallback_data.data(), g_marshal_fallback_data.size());
        return 1;
    }
    auto& buf = ai().alife().marshal_save_data;
    lua_pushlstring(L, (const char*)buf.data(), buf.size());
    return 1;
}

void set_marshalized_data(lua_State* L)
{
    size_t len;
    const char *data = lua_tolstring(L, 1, &len);
    if (!data)
    {
        return;
    }
    if (ai().get_alife() != nullptr)
    {
        auto& buf = const_cast<CALifeSimulator&>(ai().alife()).marshal_save_data;
        buf.resize(len);
        std::memcpy(buf.data(), data, len);
    }
    else
    {
        g_marshal_fallback_data.assign(data, data + len);
    }
}

#pragma optimize("s",on)
void CALifeSimulator::script_register(lua_State *L)
{
    module(L)
    [
        class_<CALifeSimulator>("alife_simulator")
            .def("last_valid_id", &last_valid_id)
            .def("valid_object_id", &valid_object_id)
            .def("level_id", &get_level_id)
            .def("level_name", &get_level_name)
            .def("object", (luabind::object(*) (const CALifeSimulator*, ALife::_OBJECT_ID))(alife_object))
            .def("object", (luabind::object(*) (const CALifeSimulator*, const char*))(alife_object))
            .def("object", (luabind::object(*) (const CALifeSimulator*, ALife::_OBJECT_ID, bool))(alife_object))
            .def("story_object", (luabind::object(*) (const CALifeSimulator *,ALife::_STORY_ID))(alife_story_object))
            .def("set_switch_online", (void (CALifeSimulator::*) (ALife::_OBJECT_ID,bool))(&CALifeSimulator::set_switch_online))
            .def("set_switch_offline", (void (CALifeSimulator::*) (ALife::_OBJECT_ID,bool))(&CALifeSimulator::set_switch_offline))
            .def("set_interactive", (void (CALifeSimulator::*) (ALife::_OBJECT_ID,bool))(&CALifeSimulator::set_interactive))
            .def("kill_entity", &CALifeSimulator::kill_entity)
            .def("kill_entity", &kill_entity0)
            .def("kill_entity", &kill_entity1)
            .def("add_in_restriction", &add_in_restriction)
            .def("add_out_restriction", &add_out_restriction)
            .def("remove_in_restriction", &remove_in_restriction)
            .def("remove_out_restriction", &remove_out_restriction)
            .def("remove_all_restrictions", &CALifeSimulator::remove_all_restrictions)
            .def("create", &CALifeSimulator__create)
            .def("create", &CALifeSimulator__spawn_item2_script)
            .def("create", &CALifeSimulator__spawn_item)
            .def("create", &CALifeSimulator__spawn_item3)
            .def("create_ammo", &CALifeSimulator__spawn_ammo)
            .def("release", &CALifeSimulator__release)
            .def("release", +[](CALifeSimulator* self, CSE_Abstract* object, bool) { CALifeSimulator__release(self, object); })
            .def("spawn_id", &CALifeSimulator__spawn_id)
            .def("actor", &get_actor)
            .def("has_info", &has_info)
            .def("dont_has_info", &dont_has_info)
            .def("give_info", &AlifeGiveInfo)
            .def("disable_info", &AlifeRemoveInfo)
            .def("switch_distance", &CALifeSimulator::switch_distance)
            .def("set_switch_distance", &CALifeSimulator::set_switch_distance)
            .def("objects", &alife_objects, return_stl_pair_iterator)
            .def("jump_to_level", (void (CALifeSimulator::*) (const char*))(&CALifeSimulator::jump_to_level))

            .def("teleport_object", &::teleport_object)
            .def("iterate_info", &IterateInfo)
            .def("clone_weapon", &try_to_clone_object)
            .def("register", &reprocess_spawn)
            .def("set_objects_per_update", &set_objects_per_update)
            .def("set_process_time", &CALifeSimulator::set_process_time)
            .def("get_children", &get_children, return_stl_iterator),

        def("alife", &alife),
        def("get_story_object_id", &story_object_id),
        def("story_object_id", &story_object_id),
        def("set_start_position_from_smart", &set_start_position_from_smart),
        def("set_start_position", &set_start_position),
        def("set_start_game_vertex_id", &set_start_game_vertex_id),
        def("get_marshalized_data", &get_marshalized_data, raw<1>()),
        def("set_marshalized_data", &set_marshalized_data, raw<1>())
    ];

    module(L, "alife_const")[
        def("dummy_alife", &alife)
    ];
    object alife_consts = get_globals(L)["alife_const"];
    alife_consts["invalid_object_id"] = ALife::INVALID_OBJECT_ID;

    {
        if (story_ids.empty())
            generate_story_ids(
                story_ids,
                INVALID_STORY_ID,
                "story_ids",
                "INVALID_STORY_ID",
                "Invalid story id description (contains spaces)!",
                "INVALID_STORY_ID redifinition!",
                "Duplicated story id description!"
            );

        luabind::class_<class_exporter<CALifeSimulator> > instance("story_ids");

        for (const auto& pair : story_ids)
            instance = std::move(instance).enum_("_story_ids")[luabind::value(*pair.first, pair.second)];

        luabind::module(L)[std::move(instance)];
    }

    {
        if (spawn_story_ids.empty())
            generate_story_ids(
                spawn_story_ids,
                INVALID_SPAWN_STORY_ID,
                "spawn_story_ids",
                "INVALID_SPAWN_STORY_ID",
                "Invalid spawn story id description (contains spaces)!",
                "INVALID_SPAWN_STORY_ID redifinition!",
                "Duplicated spawn story id description!"
            );

        luabind::class_<class_exporter<class_exporter<CALifeSimulator> > > instance("spawn_story_ids");

        for (const auto& pair : spawn_story_ids)
            instance = std::move(instance).enum_("_spawn_story_ids")[luabind::value(*pair.first, pair.second)];

        luabind::module(L)[std::move(instance)];
    }
}

#if 0//def DEBUG
struct dummy {
    int count;
    lua_State* state;
    int ref;
};

void CALifeSimulator::validate()
{
    typedef CALifeSpawnRegistry::SPAWN_GRAPH::const_vertex_iterator const_vertex_iterator;
    const_vertex_iterator I = spawns().spawns().vertices().begin();
    const_vertex_iterator E = spawns().spawns().vertices().end();
    for (; I != E; ++I) {
        luabind::wrap_base *base = smart_cast<luabind::wrap_base*>(&(*I).second->data()->object());
        if (!base)
            continue;

        if (!base->m_self.m_impl)
            continue;

        dummy *_dummy = (dummy*)((void*)base->m_self.m_impl);
        lua_State **_state = &_dummy->state;
        VERIFY2(
            base->m_self.state(),
            make_string(
                "0x%08x name[%s] name_replace[%s]",
                *(int*)&_state,
                (*I).second->data()->object().name(),
                (*I).second->data()->object().name_replace()
            )
        );
    }
}
#endif //DEBUG
