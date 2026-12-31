////////////////////////////////////////////////////////////////////////////
//	Module 		: eatable_item.cpp
//	Created 	: 24.03.2003
//  Modified 	: 29.01.2004
//	Author		: Yuri Dobronravin
//	Description : Eatable item
////////////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "eatable_item.h"
#include "xrServer_Objects_ALife_Items.h"
#include "xrServer.h"
#include "../xrCore/Kernel/EngineExternal.h"
#include "xrMessages.h"
#include "physic_item.h"
#include "Level.h"
#include "entity_alive.h"
#include "EntityCondition.h"
#include "InventoryOwner.h"
#include "UIGameCustom.h"
#include "ui/UIActorMenu.h"
#include "Inventory.h"
#include "Actor.h"
#include "ActorCondition.h"
#include "Descs/EatableEffectsDesc.h"

DLL_Pure* CEatableItem::_construct()
{
    m_physic_item = smart_cast<CPhysicItem*>(this);
    return inherited::_construct();
}

void CEatableItem::Load(const char* section)
{
    inherited::Load(section);
    CurrentEatableDesc = &SEatableItemDesc::Registry::Get(section);

    m_iRemainingUses = GetMaxUses();

    m_bRemoveAfterUse = pSettings->read_if_exists<bool>(section, "remove_after_use", true);
    m_fWeightFull = m_weight;
    m_fWeightEmpty = pSettings->read_if_exists<float>(section, "empty_weight", 0.0f);

    if (IsUsingCondition())
    {
        if (GetMaxUses() > 0)
        {
            SetCondition(float(m_iRemainingUses) / GetMaxUses());
        }
        else
        {
            SetCondition(0.0f);
        }
    }
}

void CEatableItem::load(IReader& packet)
{
    inherited::load(packet);
    m_iRemainingUses = packet.r_u8();
}

void CEatableItem::save(NET_Packet& packet)
{
    inherited::save(packet);
    packet.w_u8(m_iRemainingUses);
}

void CEatableItem::Serialize(ISaveObject& Object)
{
    BEGIN_CHUNK(Object,"CEatableItem")
    {
        inherited::Serialize(Object);
        Object << m_iRemainingUses;
    }
}

bool CEatableItem::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
        return false;

    if (OnServer() && Level().Server)
    {
        CSE_Abstract* entity = Level().Server->ID_to_entity(object_id());
        CSE_ALifeInventoryItem* item = entity ? entity->cast_inventory_item() : nullptr;
        if (item)
        {
            if (item->m_iRemainingUses != u8(-1))
                m_iRemainingUses = item->m_iRemainingUses;
            else if (m_iRemainingUses != GetMaxUses())
                item->m_iRemainingUses = m_iRemainingUses;
        }
    }

    if (IsUsingCondition())
    {
        if (GetMaxUses() > 0)
        {
            m_fCondition = float(m_iRemainingUses) / GetMaxUses();
        }
        else
        {
            m_fCondition = 0.0f;
        }
    }

    return true;
}

void CEatableItem::SetRemainingUses(u8 value)
{
    if (g_pGameLevel && Level().game_configured && object().getReady() && OnClient())
        return;
    if (value > GetMaxUses() || value == m_iRemainingUses)
        return;

    m_iRemainingUses = value;
    if (IsUsingCondition())
        m_fCondition = GetMaxUses() ? float(m_iRemainingUses) / GetMaxUses() : 0.0f;

    if (!g_pGameLevel || OnClient() || !object().getReady() || !Level().Server)
        return;

    xrServer* server = Level().Server;
    CSE_Abstract* entity = server->ID_to_entity(object_id());
    CSE_ALifeInventoryItem* item = entity ? entity->cast_inventory_item() : nullptr;
    if (!item)
        return;

    item->m_iRemainingUses = value;
    if (IsUsingCondition())
        item->m_fCondition = m_fCondition;

    // Keep the legacy client_data if a partially used item goes offline.
    if (Level().game_configured && !EngineExternal()[EEngineExternalSystem::AdvancedSerialization] && (value || !CanDelete()))
    {
        NET_Packet saved;
        object().net_Save(saved);
        saved.read_start();
        entity->load(saved);
    }

    if (!Level().game_configured || server->GetClientsCount() <= 1 || !server->GetServerClient())
        return;

    NET_Packet P;
    object().u_EventGen(P, GE_ITEM_UPDATE_REMAINUSE, object_id());
    P.w_u8(value);
    Level().SendBroadcast(server->GetServerClient()->ID, P, net_flags(true, true));
}

bool CEatableItem::Useful() const
{
    if (!inherited::Useful())
    {
        return false;
    }

    //проверить не все ли еще съедено
    if (m_iRemainingUses == 0 && CanDelete())
    {
        return false;
    }

    return true;
}

void CEatableItem::OnH_A_Independent()
{
    inherited::OnH_A_Independent();
    if (!Useful())
    {
        if (object().Local() && OnServer())
        {
            object().DestroyObject();
        }
    }
}

void CEatableItem::CancelUseAnimation()
{
    CObject* parent = object().H_Parent();
    CActor* actor = parent ? parent->cast_actor() : nullptr;
    if (actor && actor->HudAnimator())
        actor->HudAnimator()->ItemAnimator()->ClearLeftCallback({this, &CEatableItem::EatableEffects});
}

void CEatableItem::net_Destroy()
{
    CancelUseAnimation();
    inherited::net_Destroy();
}

void CEatableItem::OnH_B_Independent(bool just_before_destroy)
{
    CancelUseAnimation();
    if (!Useful())
    {
        object().setVisible(false);
        object().setEnabled(false);
        if (m_physic_item != nullptr)
        {
            m_physic_item->m_ready_to_destroy = true;
        }
    }

    inherited::OnH_B_Independent(just_before_destroy);
}

bool CEatableItem::UseBy(CEntityAlive* entity_alive)
{
    if (object().getDestroyPending())
    {
        return false;
    }

    CInventoryOwner* IO = entity_alive != nullptr ? entity_alive->cast_inventory_owner() : nullptr;
    R_ASSERT(IO);
    R_ASSERT(m_pInventory == IO->m_inventory);
    R_ASSERT(object().H_Parent()->ID() == entity_alive->ID());

    CActor* actor = IO->cast_actor();

    const SEatableItemDesc& Desc = EatableDesc();
    const bool use_animator = Desc.m_sUseAnimator.size() > 0 && !g_dedicated_server && actor == Actor();

    if (!use_animator || !actor)
    {
        const SEatableEffectsDesc& Effects = SEatableEffectsDesc::Registry::Get(m_section_id);

        entity_alive->conditions().ApplyInfluence(Effects.Influence, m_section_id, !use_animator);

        for (const SBooster& Booster : Effects.Boosters)
        {
            entity_alive->conditions().ApplyBooster(Booster, m_section_id, !use_animator);
        }
    }

    if (!g_dedicated_server)
    {
        if (use_animator)
        {
            if (actor && actor->HudAnimator())
            {
                actor->StartAnimator(Desc.m_iMaxUses > 1 && m_iRemainingUses == 1 && Desc.m_sLastUseAnimator.size() > 0 ? Desc.m_sLastUseAnimator : Desc.m_sUseAnimator);
                actor->HudAnimator()->ItemAnimator()->SetLeftCallback({ this, &CEatableItem::EatableEffects });
            }
        }
    }

    if (OnServer())
    {
        xrServer* server = Level().Server;
        CSE_Abstract* entity = server->ID_to_entity(entity_alive->ID());
        if (entity && entity->owner && entity->owner != server->GetServerClient())
        {
            NET_Packet tmp_packet;
            CGameObject::u_EventGen(tmp_packet, GEG_PLAYER_USE_BOOSTER, entity_alive->ID());
            tmp_packet.w_object_id(object_id());
            server->SendTo(entity->owner->ID, tmp_packet, net_flags(true, true));
        }
    }

    if (!use_animator || !actor)
    {
        if (m_iRemainingUses != u8(-1) && m_iRemainingUses > 0)
            SetRemainingUses(m_iRemainingUses - 1);

        if (actor == Actor() && CurrentGameUI() && CurrentGameUI()->GetActiveInventoryWindow() && GetMaxUses() > 1)
        {
            CurrentGameUI()->GetActiveInventoryWindow()->RefreshCurrentItemCell();
        }
    }

    return true;
}

void CEatableItem::EatableEffects()
{
    CObject* parent = object().H_Parent();
    CActor* actor = parent ? parent->cast_actor() : nullptr;

    if (actor == nullptr)
    {
        return;
    }

    const SEatableEffectsDesc& Effects = SEatableEffectsDesc::Registry::Get(m_section_id);

    actor->conditions().ApplyInfluence(Effects.Influence, m_section_id, false);

    for (const SBooster& Booster : Effects.Boosters)
    {
        actor->conditions().ApplyBooster(Booster, m_section_id, false);
    }

    if (m_iRemainingUses != u8(-1) && m_iRemainingUses > 0)
        SetRemainingUses(m_iRemainingUses - 1);

    if (CurrentGameUI() && CurrentGameUI()->GetActiveInventoryWindow() && GetMaxUses() > 1)
    {
        CurrentGameUI()->GetActiveInventoryWindow()->RefreshCurrentItemCell();
    }

    if (Empty() && CanDelete())
    {
        object().DestroyObject();
    }
}

float CEatableItem::Weight() const
{
    float res = inherited::Weight();

    if (IsUsingCondition())
    {
        float net_weight = m_fWeightFull - m_fWeightEmpty;
        float use_weight = GetMaxUses() > 0 ? (net_weight / GetMaxUses()) : 0.0f;

        res = m_fWeightEmpty + (m_iRemainingUses * use_weight);
    }

    return res;
}

void CEatableItem::Hit(SHit* pHDS)
{
    //Предмет получает урон и не стакается по использованиям, поэтому функция пустая
}
