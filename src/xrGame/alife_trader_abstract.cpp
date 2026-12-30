////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_trader_abstract.cpp
//	Created 	: 27.10.2005
//  Modified 	: 27.10.2005
//	Author		: Dmitriy Iassenev
//	Description : ALife trader abstract class
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "alife_simulator.h"
#include "specific_character.h"
#include "ai_space.h"
#include "alife_object_registry.h"
#include "ai_debug.h"
#include "alife_graph_registry.h"
#include "xrServer.h"
#include "alife_schedule_registry.h"

#ifdef DEBUG
extern Flags64 psAI_Flags;
#endif

void CSE_ALifeTraderAbstract::spawn_supplies()
{
    PROF_EVENT("CSE_ALifeTraderAbstract::spawn_supplies");
    CSE_ALifeDynamicObject* dynamic_object = smart_cast<CSE_ALifeDynamicObject*>(this);
    VERIFY(dynamic_object);
    CSE_Abstract* abstract = dynamic_object->alife().spawn_item(pGameGlobals->r_string("actor_item", "pda_item"), base()->o_Position, dynamic_object->m_tNodeID, dynamic_object->m_tGraphID, base()->ID);
    CSE_ALifeItemPDA* pda = abstract->cast_item_pda();
    pda->m_original_owner = base()->ID;

#ifdef XRGAME_EXPORTS
    character_profile();
    m_SpecificCharacter = shared_str();
    m_community_index = s32(-1);
    pda->m_specific_character = specific_character();
#endif

    if (m_SpecificCharacter.size())
    {
        //если в custom data объекта есть
        //секция [dont_spawn_character_supplies]
        //то не вызывать spawn из selected_char.SupplySpawn()
        bool specific_character_supply = true;

        if (xr_strlen(dynamic_object->m_ini_string))
        {
#pragma warning(push)
#pragma warning(disable:4238)
            IReader temp(
                (void*)(*dynamic_object->m_ini_string),
                xr_strlen(dynamic_object->m_ini_string)
            );

            CInifile ini(&temp, FS.get_path(_game_config_)->m_Path);
#pragma warning(pop)

            if (ini.section_exist("dont_spawn_character_supplies"))
                specific_character_supply = false;
        }

        if (specific_character_supply)
        {
            PROF_EVENT("spawn_supplies: character supplies");
            CSpecificCharacter selected_char;
            selected_char.Load(m_SpecificCharacter);
            dynamic_object->spawn_supplies(selected_char.SupplySpawn());
        }
    }
}

void CSE_ALifeTraderAbstract::vfInitInventory()
{
}

void CSE_ALifeDynamicObject::attach(CSE_ALifeInventoryItem *tpALifeInventoryItem, bool bALifeRequest, bool bAddChildren)
{
    if (!bALifeRequest)
        return;

    tpALifeInventoryItem->base()->ID_Parent = ID;

    if (!bAddChildren)
        return;

    R_ASSERT2(std::ranges::find(children,tpALifeInventoryItem->base()->ID) == children.end(),
              "Item is already inside the inventory");
    children.push_back(tpALifeInventoryItem->base()->ID);
}

void CSE_ALifeDynamicObject::detach(CSE_ALifeInventoryItem *tpALifeInventoryItem, ALife::OBJECT_IT *I, bool bALifeRequest, bool bRemoveChildren)
{
    CSE_ALifeDynamicObject *l_tpALifeDynamicObject1 = smart_cast<CSE_ALifeDynamicObject*>(tpALifeInventoryItem);
    R_ASSERT2(l_tpALifeDynamicObject1,"Invalid children objects");
    l_tpALifeDynamicObject1->o_Position = o_Position;
    l_tpALifeDynamicObject1->m_tNodeID = m_tNodeID;
    l_tpALifeDynamicObject1->m_tGraphID = m_tGraphID;
    l_tpALifeDynamicObject1->m_fDistance = m_fDistance;

    if (!bALifeRequest)
        return;

    tpALifeInventoryItem->base()->ID_Parent = ALife::INVALID_OBJECT_ID;

    if (I) {
        children.erase(*I);
        return;
    }

    if (!bRemoveChildren)
        return;

    ALife::OBJECT_IT i = std::ranges::find(children,tpALifeInventoryItem->base()->ID);
    R_ASSERT2(children.end() != i,"Can't detach an item which is not on my own");
    children.erase(i);
}

void CSE_ALifeTraderAbstract::add_online(const bool &update_registries)
{
    CSE_ALifeDynamicObject* object = smart_cast<CSE_ALifeDynamicObject*>(this);
    R_ASSERT(object);
    if (!object)
        return;
    object->CSE_ALifeDynamicObject::add_online(update_registries);
}

void CSE_ALifeTraderAbstract::add_offline(const bool &update_registries)
{
    CSE_ALifeDynamicObject* object = smart_cast<CSE_ALifeDynamicObject*>(this);
    R_ASSERT(object);
    if (!object)
        return;
    object->CSE_ALifeDynamicObject::add_offline(update_registries);
}
