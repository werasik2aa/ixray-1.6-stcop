#include "StdAfx.h"
#include "pch_script.h"
#include "trade.h"
#include "Actor.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/trader/ai_trader.h"
#include "Artefact.h"
#include "Inventory.h"
#include "InventoryBox.h"
#include "xrMessages.h"
#include "character_info.h"
#include "relation_registry.h"
#include "Level.h"
#include "xrServer.h"
#include "xrServer_Objects.h"
#include "script_game_object.h"
#include "game_object_space.h"
#include "trade_parameters.h"
#include "../xrScripts/script_callback_ex.h"

bool CTrade::CanTrade()
{
    CEntity* pEntity;

    g_SpatialSpace->q_sphere(m_nearest, 0, ESPATIAL_TYPE::STALKER_ALIVE, pThis.base->Position(), 2.f);
    if (!m_nearest.empty())
    {
        for (ISpatialShared& SS : m_nearest)
        {
            ISpatial* S = SS.get();
            if (!S) continue;
            CObject* object = S->dcast_CObject();
            if (!object || object->getDestroy()) continue;
            // Может ли объект торговать
            pEntity = object->cast_entity();
            if (pEntity && !pEntity->g_Alive())
            {
                return false;
            }

            if (SetPartner(pEntity))
            {
                break;
            }
        }
    }

    if (pPartner.base == nullptr)
    {
        return false;
    }

    // Объект рядом
    float dist = pPartner.base->Position().distance_to(pThis.base->Position());
    if (dist < 0.5f || dist > 4.5f)
    {
        RemovePartner();
        return false;
    }

    // Объект смотрит на меня
    float yaw, pitch;
    float yaw2, pitch2;

    pThis.base->Direction().getHP(yaw, pitch);
    pPartner.base->Direction().getHP(yaw2, pitch2);
    yaw = angle_normalize(yaw);
    yaw2 = angle_normalize(yaw2);

    float Res = rad2deg(std::abs(yaw - yaw2) < PI ? std::abs(yaw - yaw2) :
        PI_MUL_2 - std::abs(yaw - yaw2));
    if (Res < 165.f || Res > 195.f)
    {
        RemovePartner();
        return false;
    }

    return true;
}

bool CTrade::TransferItem(CInventoryItem* pItem, bool bBuying, bool bFree)
{
    if (!pItem || !pThis.inv_owner || !pPartner.inv_owner)
        return false;

    CActor* actor = pPartner.inv_owner->cast_actor();
    if (OnClient())
    {
        if (!actor || actor != Actor())
            return false;
        NET_Packet P;
        CGameObject::u_EventGen(P, GE_TRADE_ITEM_SELLBUY, actor->ID());
        P.w_object_id(pThis.inv_owner->object_id());
        P.w_object_id(pItem->object_id());
        P.w_bool(bBuying);
        P.w_bool(bFree);
        Level().Send(P, net_flags(true, true));
        return false;
    }

    // Guest requests are accepted only for the actual source parent in the
    // server registry: repeated requests cannot charge twice before local GE processing.
    const bool guest = actor && actor != Actor();
    CInventoryOwner* seller = bBuying ? pPartner.inv_owner : pThis.inv_owner;
    CInventoryOwner* buyer = bBuying ? pThis.inv_owner : pPartner.inv_owner;
    if (guest)
    {
        CSE_Abstract* entry = Level().Server->ID_to_entity(pItem->object_id());
        CObject* parent = pItem->object().H_Parent();
        if (!entry || !parent || entry->ID_Parent != parent->ID() ||
            pItem->object().getDestroy() || !pItem->CanTrade())
            return false;

        if (parent->ID() != seller->object_id())
        {
            if (bBuying)
                return false;
            const auto& storages = seller->inventory().GetExternalStorages();
            if (std::none_of(storages.begin(), storages.end(),
                [parent](const auto& storage) { return storage.second && storage.second->ID() == parent->ID(); }))
                return false;
        }

        if (!buyer->inventory().GetTraderExternalStorageMode() && !buyer->inventory().CanTakeItem(pItem))
            return false;

        if (bBuying && !bFree)
        {
            if (pItem->GetCondition() < buyer->trade_parameters().buy_item_condition_factor)
                return false;
            bool enabled = false;
            const char* callback = nullptr;
            LoadCallbackGlobals(enabled, callback, "OnCanMoveToPartner");
            if (enabled)
            {
                luabind::functor<bool> can_move;
                const float item_weight = pItem->m_pInventory ? pItem->m_pInventory->CalcItemWeight(pItem) : pItem->Weight();
                if (!callback || !ai().script_engine().functor(callback, can_move, true) ||
                    !can_move(pThis.base->lua_game_object(), pItem->object().lua_game_object(), 0.f, 0.f,
                        item_weight, buyer->inventory().CalcTotalWeight(), buyer->MaxCarryWeight()))
                    return false;
            }
        }

        if (bFree)
        {
            // The requesting client cannot make a purchase free.
            bool enabled = false;
            const char* callback = nullptr;
            LoadCallbackGlobals(enabled, callback, "OnDonateCurrentItem");
            luabind::functor<bool> donate;
            if (!bBuying || !enabled || !callback || !ai().script_engine().functor(callback, donate, true) ||
                !donate(pThis.base->lua_game_object(), pItem->object().lua_game_object()))
                return false;
        }
    }
    // сумма сделки учитывая ценовой коэффициент
    // актер цену не говорит никогда, все делают за него
    u32 dwTransferMoney = GetItemPrice(pItem, bBuying, bFree);
    if (guest && ((!bFree && !dwTransferMoney) ||
        (!buyer->InfinitiveMoney() && buyer->get_money() < dwTransferMoney) ||
        seller->get_money() > u32(-1) - dwTransferMoney))
        return false;

    CGameObject* O1 = pPartner.inv_owner->cast_game_object();
    CGameObject* O2 = pThis.inv_owner->cast_game_object();

    if (!bBuying)
    {
        swap(O1, O2);
    }
    if (!bBuying)
    {
        IVERIFY(O2->cast_actor());
        if (O1->ID() != pItem->parent_id())
        {
            auto ObjParent = Level().Objects.net_Find(pItem->parent_id());
            if (IVERIFY(ObjParent))
            {
                auto Casted = ObjParent->cast_game_object();
                if (IVERIFY(Casted))
                {
                    O1 = Casted;
                }
            }
        }
    } else
    {
        IVERIFY(O1->cast_actor());
        auto CastedInv = O2->cast_inventory_owner();
        if (IVERIFY(CastedInv))
        {
            CInventory& Inv = CastedInv->inventory();
            if (Inv.GetTraderExternalStorageMode())
            {
                O2 = Inv.FindSuitableStorage(pItem->m_section_id);
                if (!O2)
                    return false;
            }
        }
    }

    seller->on_before_sell(pItem);
    buyer->on_before_buy(pItem);

    if (guest)
    {
        CSE_Abstract* entry = Level().Server->ID_to_entity(pItem->object_id());
        if (!entry || entry->ID_Parent != O1->ID() || pItem->object().getDestroy())
            return false;
    }

    NET_Packet P;
    O1->u_EventGen(P, GE_TRADE_SELL, O1->ID());
    P.w_object_id(pItem->object().ID());
    O1->u_EventSend(P);

    if (guest)
    {
        CSE_Abstract* entry = Level().Server->ID_to_entity(pItem->object_id());
        if (!entry || entry->ID_Parent != ALife::INVALID_OBJECT_ID)
            return false;
    }

    // взять у партнера
    O2->u_EventGen(P, GE_TRADE_BUY, O2->ID());
    P.w_object_id(pItem->object().ID());
    O2->u_EventSend(P);

    if (guest)
    {
        CSE_Abstract* entry = Level().Server->ID_to_entity(pItem->object_id());
        if (!entry || entry->ID_Parent != O2->ID())
        {
            if (entry && entry->ID_Parent == ALife::INVALID_OBJECT_ID)
            {
                O1->u_EventGen(P, GE_TRADE_BUY, O1->ID());
                P.w_object_id(pItem->object_id());
                O1->u_EventSend(P);
            }
            return false;
        }
    }

    seller->set_money(seller->get_money() + dwTransferMoney, false);
    if (bBuying)
    {
        const u32 money = pThis.inv_owner->get_money();
        pThis.inv_owner->set_money(money >= dwTransferMoney ? money - dwTransferMoney : 0, false);
    }
    else
    {
        const u32 money = pPartner.inv_owner->get_money();
        pPartner.inv_owner->set_money(money >= dwTransferMoney ? money - dwTransferMoney : 0, false);
    }


    if (pThis.type == TT_TRADER && bBuying)
    {
        if (CArtefact* pArtefact = pItem->cast_artefact())
        {
            CAI_Trader* pTrader = pThis.base->cast_trader();
            m_bNeedToUpdateArtefactTasks |= pTrader->BuyArtefact(pArtefact);
        }
    }

    if ((pPartner.type == TT_ACTOR) || (pThis.type == TT_ACTOR))
    {
        bool bDir = (pThis.type != TT_ACTOR) && bBuying;
        CActor* tradingActor = pPartner.type == TT_ACTOR ? pPartner.inv_owner->cast_actor() : pThis.inv_owner->cast_actor();
        if (tradingActor)
            tradingActor->callback(GameObject::eTradeSellBuyItem)(pItem->object().lua_game_object(), bDir, dwTransferMoney);
    }
    if (guest)
    {
        OnPerformTrade(bBuying ? 0 : dwTransferMoney, bBuying ? dwTransferMoney : 0);
        pThis.inv_owner->set_money(pThis.inv_owner->get_money(), true);
        pPartner.inv_owner->set_money(pPartner.inv_owner->get_money(), true);
    }
    return true;
}

CInventory& CTrade::GetTradeInv(SInventoryOwner owner)
{
    R_ASSERT(TT_NONE != owner.type);

    //return ((TT_TRADER == owner.type) ? (*owner.inv_owner->m_trade_storage) : (owner.inv_owner->inventory()));
    return owner.inv_owner->inventory();
}

CTrade* CTrade::GetPartnerTrade()
{
    return pPartner.inv_owner->GetTrade();
}
CInventory* CTrade::GetPartnerInventory()
{
    return &GetTradeInv(pPartner);
}

CInventoryOwner* CTrade::GetPartner()
{
    return pPartner.inv_owner;
}

u32 CTrade::GetItemPrice(CInventoryItem* pItem, bool b_buying, bool b_free)
{
    if (b_free)
        return 0;

    CArtefact* pArtefact = pItem->cast_artefact();

    // computing base_cost
    float base_cost = 0.0f;
    if (pArtefact != nullptr && (pThis.type == TT_ACTOR) && (pPartner.type == TT_TRADER))
    {
        CAI_Trader* pTrader = pPartner.inv_owner->cast_trader();
        VERIFY(pTrader);
        base_cost = (float)pTrader->ArtefactPrice(pArtefact);
    }
    else
    {
        base_cost = (float)pItem->Cost();
    }

    // computing condition factor
    // for "dead" weapon we use 10% from base cost, for "good" weapon we use full base cost
    float condition_factor = powf(pItem->GetCondition() * 0.9f + .1f, 0.75f);

    // computing relation factor
    float relation_factor = 0.0f;

    s32 attitude = RELATION_REGISTRY().GetAttitude(pThis.inv_owner, pPartner.inv_owner);

    if (-type_max(s32) != attitude)
    {
        relation_factor = float(attitude + 1000.f) / 2000.f;
    }

    clamp(relation_factor, 0.0f, 1.0f);

    bool buying = true;
    bool is_actor = (pThis.type == TT_ACTOR) || (pPartner.type == TT_ACTOR);

    if (is_actor)
    {
        buying = b_buying;
    }

    // computing action factor
    const CTradeFactors* p_trade_factors = nullptr;

    if (buying)
    {
        if (!pThis.inv_owner->trade_parameters().enabled(CTradeParameters::action_buy(0), pItem->object().cNameSect()))
        {
            return 0;
        }

        p_trade_factors = &pThis.inv_owner->trade_parameters().factors(CTradeParameters::action_buy(0), pItem->object().cNameSect());
    }
    else
    {
        if (!pThis.inv_owner->trade_parameters().enabled(CTradeParameters::action_sell(0), pItem->object().cNameSect()))
        {
            return 0;
        }

        p_trade_factors = &pThis.inv_owner->trade_parameters().factors(CTradeParameters::action_sell(0), pItem->object().cNameSect());
    }
    const CTradeFactors& trade_factors = *p_trade_factors;

    float action_factor = 0.0f;

    if (trade_factors.friend_factor() <= trade_factors.enemy_factor())
    {
        action_factor = trade_factors.friend_factor() + (trade_factors.enemy_factor() - trade_factors.friend_factor()) * (1.f - relation_factor);
    }
    else
    {
        action_factor = trade_factors.enemy_factor() + (trade_factors.friend_factor() - trade_factors.enemy_factor()) * relation_factor;
    }

    clamp(action_factor, std::min(trade_factors.enemy_factor(), trade_factors.friend_factor()), std::max(trade_factors.enemy_factor(), trade_factors.friend_factor()));

    if (action_factor == 0.0f)
    {
        return 0;
    }

    // computing deficit_factor
    float deficit_factor = 1.f;

    // total price calculation
    u32 result = iFloor(base_cost * condition_factor * action_factor * deficit_factor);
    // use some script discounts
    luabind::functor<float> func;

    if (b_buying)
    {
        ai().script_engine().functor("trade_manager.get_buy_discount", func, true);
    }
    else
    {
        ai().script_engine().functor("trade_manager.get_sell_discount", func, true);
    }

    if (func)
    {
        result = iFloor(result * func(pThis.inv_owner->cast_game_object()->ID()));
    }

    clamp<u32>(result, 1, 1000000);
    return result;
}
