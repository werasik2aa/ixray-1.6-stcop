////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_monster_base.cpp
//	Created 	: 07.02.2007
//  Modified 	: 07.02.2007
//	Author		: Dmitriy Iassenev
//	Description : ALife mnster base class
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "alife_simulator.h"
#include "xrServer.h"
#include "alife_monster_brain.h"
#include "ai_space.h"
#include "alife_object_registry.h"
#include "alife_graph_registry.h"
#include "specific_character.h"
#include "alife_schedule_registry.h"

void CSE_ALifeMonsterBase::on_spawn()
{
    inherited1::on_spawn();

    if (!pSettings->line_exist(s_name, "Spawn_Inventory_Item_Section"))
        return;

    const char* item_sections = pSettings->r_string(s_name, "Spawn_Inventory_Item_Section");
    const char* item_probabilities = pSettings->r_string(s_name, "Spawn_Inventory_Item_Probability");

    xr_vector<float> probabilities;
    xr_vector<shared_str> sections;

    string128 buf;
    int count = _GetItemCount(item_sections);

    for (int i = 0; i < count; ++i)
    {
        sections.push_back(_GetItem(item_sections, i, buf));
        probabilities.push_back(static_cast<float>(atof(_GetItem(item_probabilities, i, buf))));
    }

    for (size_t i = 0; i < sections.size(); ++i)
    {
        float probability = randF();

        if ((probability >= probabilities[i]) && !fsimilar(probabilities[i], 1.f))
            continue;

        alife().spawn_item(*sections[i], o_Position, m_tNodeID, m_tGraphID, ID)->ID_Parent = ID;
    }
}

void CSE_ALifeMonsterBase::add_online(const bool &update_registries)
{
    CSE_ALifeDynamicObject* object = smart_cast<CSE_ALifeDynamicObject*>(this);
    R_ASSERT(object);
    if (!object)
        return;
    object->CSE_ALifeDynamicObject::add_online(update_registries);
    if (update_registries)
        brain().on_switch_online();
}

void CSE_ALifeMonsterBase::add_offline(const bool &update_registries)
{
    CSE_ALifeDynamicObject* object = smart_cast<CSE_ALifeDynamicObject*>(this);
    R_ASSERT(object);
    if (!object)
        return;
    object->CSE_ALifeDynamicObject::add_offline(update_registries);
    if (update_registries)
        brain().on_switch_offline();
}
