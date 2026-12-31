//////////////////////////////////////////////////////////////////////
// inventory_owner_info.h:	для работы с сюжетной информацией
//
//////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "pch_script.h"
#include "InventoryOwner.h"
#include "Actor.h"
#include <string_view>
#include "GameObject.h"
#include "xrMessages.h"
#include "xrServer.h"
#include "ai_space.h"
#include "ai_debug.h"
#include "alife_simulator.h"
#include "alife_registry_container.h"
#include "script_game_object.h"
#include "Level.h"
#include "InfoPortion.h"
#include "alife_registry_wrappers.h"
#include "../xrScripts/script_callback_ex.h"
#include "game_object_space.h"
#include "xrServer_Objects_ALife_Monsters.h"

bool CInventoryOwner::IsLocalInfo(shared_str info_id)
{
    static constexpr std::string_view local_info[] = {
        "inventory_wnd_open", "trade_wnd_open", "upgrade_wnd_open",
        "ui_pda", "ui_pda_hide", "ui_pda_map_local", "ui_pda_news_hide",
        "ui_car_body", "ui_car_body_hide", "ui_inventory", "ui_inventory_hide",
        "ui_talk", "ui_talk_show", "ui_talk_hide", "ui_trade", "ui_trade_hide",
        "dialog_wnd_open", "dialog_wnd_close", "body_search_wnd_open", "body_search_wnd_close"
    };

    return info_id.size() && std::ranges::find(local_info, std::string_view(info_id.c_str())) != std::end(local_info);
}

void CInventoryOwner::OnEvent(NET_Packet& P, u16 type)
{
    switch (type)
    {
    case GE_MONEY:
    {
        u32 amount = P.r_u32();
        if (InfinitiveMoney())
        {
            m_money = std::max(m_money, amount);
        }
        else
        {
            m_money = amount;
        }
    }
    break;
    case GE_INFO_TRANSFER:
    {
        if (P.r_elapsed() < 3)
            break;

        const char* text = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
        if (memchr(text, 0, P.r_elapsed() - 1) != text + P.r_elapsed() - 2)
            break;

        shared_str info_id;
        P.r_stringZ(info_id);
        const bool add_info = P.r_bool();

        CInventoryOwner* owner = this;
        if (IsGameTypeSingle() && cast_actor())
        {
            if (IsLocalInfo(info_id))
                break;
            if (Actor())
                owner = Actor();
        }

        if (OnServer() && IsGameTypeSingle() && cast_actor())
            owner->TransferInfo(info_id, add_info);
        else if (add_info)
            owner->OnReceiveInfo(info_id);
        else
            owner->OnDisableInfo(info_id);
        break;
    }
    }
}

bool CInventoryOwner::OnReceiveInfo(shared_str info_id) const
{
    VERIFY(info_id.size());

    //добавить запись в реестр
    auto& known_info = m_known_info_registry->registry().objects();
    if (known_info.HasInfo(info_id))
    {
        return false;
    }
    known_info.AddInfo(info_id, Level().GetGameTime());

#ifdef DEBUG
    if (psAI_Flags.test(aiInfoPortion))
    {
        Msg("[%s] Received Info [%s]", Name(), *info_id);
}
#endif

    //Запустить скриптовый callback
    const CGameObject* pThisGameObject = smart_cast<const CGameObject*>(this);
    VERIFY(pThisGameObject);

    if (OnClient() && !IsLocalInfo(info_id))
        return true;

    CInfoPortion info_portion;
    info_portion.Load(info_id);

    //запустить скриптовые функции
    info_portion.RunScriptActions(pThisGameObject);

    //выкинуть те info portions которые стали неактуальными
    for (const shared_str& name : info_portion.DisableInfos())
    {
        TransferInfo(name, false);
    }

    return true;
}
#ifdef DEBUG
void CInventoryOwner::DumpInfo() const
{
    const auto& known_info = m_known_info_registry->registry().objects();

    Msg("------------------------------------------");
    Msg("Start KnownInfo dump for [%s]", Name());
    auto it = known_info.Data.begin();
    for (int i = 0; it != known_info.Data.end(); ++it, ++i)
    {
        Msg("known info[%d]:%s", i, it->info_id.c_str());
    }

    Msg("------------------------------------------");

}
#endif

void CInventoryOwner::OnDisableInfo(shared_str info_id) const
{
    VERIFY(info_id.size());
    //удалить запись из реестра

#ifdef DEBUG
    if (psAI_Flags.test(aiInfoPortion))
        Msg("[%s] Disabled Info [%s]", Name(), info_id.c_str());
#endif

    auto& known_info = m_known_info_registry->registry().objects();
    known_info.RemoveInfo(info_id);
}

void CInventoryOwner::TransferInfo(shared_str info_id, bool add_info) const
{
    VERIFY(info_id.size());
    const CGameObject* object = smart_cast<const CGameObject*>(this);
    VERIFY(object);

    if (IsGameTypeSingle() && smart_cast<const CActor*>(this) && Actor() && object != Actor())
    {
        Actor()->TransferInfo(info_id, add_info);
        return;
    }

    if (HasInfo(info_id) == add_info)
        return;

    if (IsLocalInfo(info_id) || OnServer())
    {
        if (add_info)
            OnReceiveInfo(info_id);
        else
            OnDisableInfo(info_id);
    }

    if (IsLocalInfo(info_id))
        return;

    NET_Packet P;
    if (OnServer() && IsGameTypeSingle() && ai().get_alife() && object == Actor())
    {
        // Shared story information belongs to registry 0, not to a network actor ID.
        xrServer* server = Level().Server;
        IClient* host = server->GetServerClient();
        if (!host || server->GetClientsCount() <= 1)
            return;

        P.w_begin(M_SERVER_INFO_PORTIONS);
        P.w_u8(add_info ? 0 : 2);
        P.w_stringZ(info_id);
        P.w_u64(Level().GetGameTime());
        server->SendBroadcast(host->ID, P, net_flags(true, true));
        return;
    }

    CGameObject::u_EventGen(P, GE_INFO_TRANSFER, object->ID());
    P.w_stringZ(info_id);
    P.w_bool(add_info);
    if (OnServer())
    {
        xrServer* server = Level().Server;
        if (IClient* host = server->GetServerClient())
            server->SendBroadcast(host->ID, P, net_flags(true, true));
    }
    else
        Level().Send(P, net_flags(true, true));
}
bool CInventoryOwner::HasInfo(shared_str info_id) const
{
    VERIFY(info_id.size());
    auto known_info = m_known_info_registry->registry().objects_ptr();
    if (!known_info)
    {
        return false;
    }
    return known_info->HasInfo(info_id);
}

bool CInventoryOwner::GetInfo(shared_str info_id, INFO_DATA& info_data) const
{
    VERIFY(info_id.size());

    auto known_info = m_known_info_registry->registry().objects_ptr();
    if (!known_info || !known_info->HasInfo(info_id))
    {
        return false;
    }
    info_data = known_info->GetInfo(info_id);
    return true;
}
