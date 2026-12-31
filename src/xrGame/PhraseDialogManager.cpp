///////////////////////////////////////////////////////////////
// PhraseDialogManager.cpp
// Класс, от которого наследуются персонажи, ведущие диалог
// между собой
///////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "PhraseDialogManager.h"
#include "PhraseDialog.h"

#include "ai_space.h"
#include "../xrScripts/script_engine.h"
#include "GameObject.h"
#include "script_game_object.h"
#include "Actor.h"
#include "Level.h"
#include "xrServer.h"
#include "xrServer_Objects.h"
#include "xrMessages.h"
#include "trade.h"
#include "Inventory.h"
#include "inventory_item.h"
#include "inventory_upgrade_manager.h"
#include "inventory_upgrade_root.h"
#include "character_info.h"
#include "game_news.h"
#include "alife_registry_wrappers.h"

CPhraseDialogManager::CPhraseDialogManager(void)
{
}
CPhraseDialogManager::~CPhraseDialogManager(void)
{
}

const DIALOG_SHARED_PTR& CPhraseDialogManager::GetDialogByID(const shared_str& dialog_id) const
{
    R_ASSERT2(HaveAvailableDialog(dialog_id),dialog_id.c_str());
    DIALOG_VECTOR::const_iterator it = m_AvailableDialogs.begin();
    DIALOG_VECTOR::const_iterator it_e = m_AvailableDialogs.end();

    for (; it!=it_e; ++it)
    {
        const DIALOG_SHARED_PTR& dialog = *it;
        if (dialog->GetDialogID()==dialog_id)
            return dialog;
    }
    return m_AvailableDialogs.front();
}

bool CPhraseDialogManager::HaveAvailableDialog(const shared_str& dialog_id) const
{
    DIALOG_VECTOR::const_iterator it = m_AvailableDialogs.begin();
    DIALOG_VECTOR::const_iterator it_e = m_AvailableDialogs.end();

    for (; it!=it_e; ++it)
    {
        const DIALOG_SHARED_PTR& dialog = *it;
        if (dialog->GetDialogID()==dialog_id)
            return true;
    }

    return false;
}

void CPhraseDialogManager::InitDialog(CPhraseDialogManager* dialog_partner, DIALOG_SHARED_PTR& phrase_dialog)
{
    phrase_dialog->Init(this, dialog_partner);
    AddDialog(phrase_dialog);
    dialog_partner->AddDialog(phrase_dialog);
}

void CPhraseDialogManager::AddDialog(DIALOG_SHARED_PTR& phrase_dialog)
{
    DIALOG_VECTOR_IT it = std::find(m_ActiveDialogs.begin(), m_ActiveDialogs.end(), phrase_dialog);
    THROW(m_ActiveDialogs.end() == it);
    m_ActiveDialogs.push_back(phrase_dialog);
}

void CPhraseDialogManager::ReceivePhrase(DIALOG_SHARED_PTR& phrase_dialog)
{
}

void CPhraseDialogManager::SayPhrase(DIALOG_SHARED_PTR& phrase_dialog, const shared_str& phrase_id)
{
    DIALOG_VECTOR_IT it = std::find(m_ActiveDialogs.begin(), m_ActiveDialogs.end(), phrase_dialog);
    THROW(m_ActiveDialogs.end() != it);

    THROW(phrase_dialog->IsWeSpeaking(this));
    if (OnServer())
    {
        CPhraseDialogManager* speaker = this;
        CPhraseDialogManager* other = phrase_dialog->OurPartner(this);
        CActor* actor = cast_inventory_owner() ? cast_inventory_owner()->cast_actor() : nullptr;
        if (!actor)
            actor = other->cast_inventory_owner() ? other->cast_inventory_owner()->cast_actor() : nullptr;
        if (actor && actor->NetDialogActive() && actor->m_net_processing)
        {
            const shared_str text = phrase_dialog->GetPhraseText(phrase_id);
            actor->m_net_answers.push_back({text, speaker == actor});
            if (actor != Actor() && text.size())
            {
                xrCriticalSectionGuard guard(g_gameNewsLock);
                CInventoryOwner* owner = speaker->cast_inventory_owner();
                R_ASSERT(owner);
                GAME_NEWS_DATA data;
                data.m_type = GAME_NEWS_DATA::eTalk;
                data.news_caption = owner->NameReal();
                xr_string line = "%c[250,255,232,208]#";
                line += text.c_str();
                line += "#";
                data.news_text = line.c_str();
                data.texture_name = owner->IconName();
                data.receive_time = Level().GetGameTime();
                actor->game_news_registry->registry().objects().push_back(data);
            }
        }
    }
    bool coninue_talking = CPhraseDialog::SayPhrase(phrase_dialog, phrase_id);

    if (!coninue_talking)
        m_ActiveDialogs.erase(it);
}



static bool dialog_priority(DIALOG_SHARED_PTR dialog1, DIALOG_SHARED_PTR dialog2)
{
    if (dialog1->Priority() > dialog2->Priority())
        return true;
    else
        return false;
}

void CPhraseDialogManager::UpdateAvailableDialogs(CPhraseDialogManager* partner)
{
    std::sort(m_AvailableDialogs.begin(), m_AvailableDialogs.end(), dialog_priority);
}

bool CPhraseDialogManager::AddAvailableDialog(shared_str dialog_id, CPhraseDialogManager* partner)
{
//	PHRASE_DIALOG_INDEX dialog_index =  CPhraseDialog::IdToIndex(dialog_id);
    if (std::find(m_CheckedDialogs.begin(), m_CheckedDialogs.end(), dialog_id) != m_CheckedDialogs.end())
        return false;
    m_CheckedDialogs.push_back(dialog_id);

    DIALOG_SHARED_PTR phrase_dialog = xr_make_shared<CPhraseDialog>();
    phrase_dialog->Load(dialog_id);

    //вызвать скриптовую присоединенную функцию
    //активируется после сказанной фразы
    const CGameObject* pSpeakerGO1 = smart_cast<const CGameObject*>(this); VERIFY(pSpeakerGO1);
    const CGameObject* pSpeakerGO2 = smart_cast<const CGameObject*>(partner); VERIFY(pSpeakerGO2);

    bool predicate_result = phrase_dialog->Precondition(pSpeakerGO1, pSpeakerGO2);
    if (predicate_result) m_AvailableDialogs.push_back(phrase_dialog);
    return predicate_result;
}
// Dialog callbacks in legacy scripts look up db.actor rather than their explicit speaker.
struct DialogActorScope
{
    luabind::object database;
    luabind::object previous;
    luabind::functor<void> process;

    DialogActorScope(CActor* actor, CInventoryOwner* npc, bool opening)
    {
        lua_State* L = ai().script_engine().lua();
        if (!L)
            return;

        database = luabind::get_globals(L)["db"];
        if (database.is_valid() && database.type() == LUA_TTABLE)
        {
            previous = database["actor"];
            database["actor"] = actor->lua_game_object();
        }

        if (ai().script_engine().functor("_G.process_dialog_mp", process, true))
            process(actor->lua_game_object(), npc->cast_game_object()->lua_game_object(), opening);
    }

    ~DialogActorScope()
    {
        if (process)
            process();
        if (database.is_valid() && database.type() == LUA_TTABLE)
            database["actor"] = previous;
    }
};

void CPhraseDialogManager::NetDialogRequest(CInventoryOwner* npc, u16 type, bool option)
{
    CActor* actor = cast_inventory_owner()->cast_actor();
    if (!actor || !npc)
        return;

    if (OnClient())
    {
        if (actor != Actor())
            return;
        NET_Packet P;
        CGameObject::u_EventGen(P, type, actor->ID());
        P.w_object_id(npc->object_id());
        P.w_bool(option);
        Level().Send(P, net_flags(true, true));
    }
    else
        NetDialogOpen(npc, type == GE_DIALOG_OPEN && option,
            type == GE_TRADE_TECHNIC_OPEN ? (option ? 2 : 1) : 0);
}

void CPhraseDialogManager::NetDialogReset()
{
    if (!NetDialogActive() || m_net_processing)
        return;

    if (m_net_dialog)
    {
        CPhraseDialogManager* other = m_net_dialog->OurPartner(this);
        auto remove = [&](DIALOG_VECTOR& dialogs)
        {
            dialogs.erase(std::remove(dialogs.begin(), dialogs.end(), m_net_dialog), dialogs.end());
        };
        remove(m_ActiveDialogs);
        if (other)
            remove(other->m_ActiveDialogs);
        m_net_dialog.reset();
    }

    m_net_partner = ALife::INVALID_OBJECT_ID;
    m_net_questions.clear();
    m_net_answers.clear();
    m_net_menu = 0;
    ++m_net_revision;
}

void CPhraseDialogManager::NetDialogStopped()
{
    if (!NetDialogActive() || m_net_processing)
        return;
    CActor* actor = cast_inventory_owner()->cast_actor();
    CObject* object = Level().Objects.net_Find(m_net_partner);
    CInventoryOwner* npc = object ? object->cast_inventory_owner() : nullptr;
    if (npc && npc->GetTrade()->IsInTradeState() && npc->GetTrade()->GetPartner() == actor)
    {
        m_net_processing = true;
        {
            DialogActorScope scope(actor, npc, false);
            npc->GetTrade()->TradeCB(false);
            npc->GetTrade()->StopTrade();
        }
        m_net_processing = false;
    }
    NetDialogReset();
    net_Export();
}

void CPhraseDialogManager::NetDialogOpen(CInventoryOwner* npc, bool disable_break, u8 menu)
{
    CActor* actor = cast_inventory_owner()->cast_actor();
    if (m_net_processing)
    {
        if (menu && npc && m_net_partner == npc->object_id())
            m_net_menu = menu;
        return;
    }
    if (!actor || !npc || npc->cast_actor() || actor == Actor() || !Level().Server ||
        actor->getDestroy() || actor->GetNetID() == u32(-1) || !actor->g_Alive() ||
        !npc->cast_game_object() || npc->cast_game_object()->getDestroy() || !npc->is_alive() ||
        actor->Holder() || !npc->cast_phrase_dialog_manager() ||
        (npc->IsTalking() && npc->GetTalkPartner() != actor) ||
        (actor->IsTalking() && actor->GetTalkPartner() != npc))
        return;

    const xrClientData* client = Level().Server->ID_to_client(ClientID(actor->GetNetID()));
    if (!client || !client->net_Accepted || !client->net_Ready || !client->flags.bConnected ||
        !client->owner || client->owner->ID != actor->ID())
        return;

    if (menu && (!actor->IsTradeEnabled() || !npc->IsTradeEnabled() || (menu == 2 && !npc->IsInvUpgradeEnabled())))
        return;

    if (NetDialogActive())
    {
        if (m_net_partner == npc->object_id() && menu)
        {
            m_net_menu = menu;
            DialogActorScope scope(actor, npc, false);
            if (!npc->GetTrade()->IsInTradeState() || npc->GetTrade()->GetPartner() != actor)
            {
                npc->GetTrade()->StartTradeEx(actor);
                npc->GetTrade()->TradeCB(true);
            }
            net_Export();
        }
        return;
    }

    if (!npc->OfferTalk(actor))
        return;

    actor->StartTalk(npc);
    m_net_partner = npc->object_id();
    m_net_disable_break = EngineExternal().ClearSkyMode() ? disable_break : npc->bDisableBreakDialog;
    m_net_menu = menu;
    m_net_processing = true;

    if (!menu)
        net_Export();

    {
        DialogActorScope scope(actor, npc, true);
        CPhraseDialogManager* partner = npc->cast_phrase_dialog_manager();
        if (!menu)
        {
            partner->UpdateAvailableDialogs(this);
            if (!partner->AvailableDialogs().empty())
            {
                m_net_dialog = partner->AvailableDialogs().front();
                DIALOG_SHARED_PTR dialog = m_net_dialog;
                partner->InitDialog(this, dialog);
                partner->SayPhrase(dialog, "0");
            }
            NetDialogRefresh();
        }
        else
            NetDialogRefresh();

        if (m_net_menu && actor->GetTalkPartner() == npc)
        {
            npc->GetTrade()->StartTradeEx(actor);
            npc->GetTrade()->TradeCB(true);
        }
    }

    m_net_processing = false;
    if (actor->GetTalkPartner() != npc)
        NetDialogReset();
    net_Export();
}

void CPhraseDialogManager::NetDialogRefresh()
{
    m_net_questions.clear();
    CInventoryOwner* owner = cast_inventory_owner();
    CInventoryOwner* npc = owner->GetTalkPartner();
    if (!NetDialogActive() || !npc || npc->object_id() != m_net_partner)
        return;
    CPhraseDialogManager* partner = npc->cast_phrase_dialog_manager();
    if (!partner)
        return;

    // Dummy replies are committed on the host, never rerun on the client.
    for (u32 i = 0; i < 64 && m_net_dialog && !m_net_dialog->IsFinished() &&
        m_net_dialog->IsWeSpeaking(this) && !m_net_dialog->PhraseList().empty() &&
        m_net_dialog->allIsDummy(); ++i)
    {
        DIALOG_SHARED_PTR dialog = m_net_dialog;
        SayPhrase(dialog, dialog->PhraseList()[Random.randI(dialog->PhraseList().size())]->GetID());
    }

    if (m_net_dialog && m_net_dialog->IsFinished())
    {
        auto remove = [&](DIALOG_VECTOR& dialogs)
        {
            dialogs.erase(std::remove(dialogs.begin(), dialogs.end(), m_net_dialog), dialogs.end());
        };
        remove(m_ActiveDialogs);
        remove(partner->m_ActiveDialogs);
        m_net_dialog.reset();
    }

    if (!m_net_dialog)
    {
        UpdateAvailableDialogs(partner);
        for (const DIALOG_SHARED_PTR& dialog : AvailableDialogs())
        {
            CPhrase* phrase = dialog->GetPhrase("0");
            m_net_questions.push_back({dialog->GetDialogID(), dialog->DialogCaption(), phrase->GetIconName(),
                phrase->GetIconUsingLTX(), phrase->IsFinalizer()});
        }
    }
    else if (m_net_dialog->IsWeSpeaking(this))
    {
        for (CPhrase* phrase : m_net_dialog->PhraseList())
            m_net_questions.push_back({phrase->GetID(), m_net_dialog->GetPhraseText(phrase->GetID()),
                phrase->GetIconName(), phrase->GetIconUsingLTX(), phrase->IsFinalizer()});
    }
}

void CPhraseDialogManager::net_Export()
{
    CActor* actor = cast_inventory_owner()->cast_actor();
    if (!actor || !Level().Server || actor->GetNetID() == u32(-1))
        return;

    NET_Packet P;
    P.w_begin(M_COOP_DIALOG);
    P.w_object_id(m_net_partner);
    P.w_u32(++m_net_revision);
    P.w_bool(m_net_disable_break);
    P.w_u8(m_net_menu);

    P.w_u16(u16(m_net_answers.size()));
    for (const NetAnswer& answer : m_net_answers)
    {
        P.w_bool(answer.actor);
        P.w_stringZ(answer.text);
    }

    P.w_u16(u16(m_net_questions.size()));
    for (const NetQuestion& question : m_net_questions)
    {
        P.w_stringZ(question.text);
        P.w_stringZ(question.icon);
        P.w_bool(question.icon_ltx);
        P.w_bool(question.finalizer);
    }

    Level().Server->SendTo(ClientID(actor->GetNetID()), P, net_flags(true, true));
    m_net_answers.clear();
    m_net_menu = 0;
}

void CPhraseDialogManager::NetDialogEvent(NET_Packet& P, u16 type)
{
    if (!OnServer() || P.r_elapsed() < sizeof(ALife::_OBJECT_ID) || m_net_processing)
        return;

    CActor* actor = cast_inventory_owner()->cast_actor();
    const ALife::_OBJECT_ID npc_id = P.r_object_id();
    CObject* object = Level().Objects.net_Find(npc_id);
    CInventoryOwner* npc = object ? object->cast_inventory_owner() : nullptr;
    if (!actor || actor == Actor() || actor->getDestroy())
        return;

    if (type == GE_INSTALL_UPGRADE_REQUEST || type == GE_REPAIR_ITEM_REQUEST)
    {
        const bool repair = type == GE_REPAIR_ITEM_REQUEST;
        if (P.r_elapsed() < sizeof(ALife::_OBJECT_ID))
            return;

        const ALife::_OBJECT_ID item_id = P.r_object_id();
        shared_str upgrade_id;
        if (repair)
        {
            if (!P.r_eof())
                return;
        }
        else
        {
            if (P.r_eof() || P.r_elapsed() > 256)
                return;
            const char* name = reinterpret_cast<const char*>(P.B.data.data() + P.r_tell());
            if (memchr(name, 0, P.r_elapsed()) != name + P.r_elapsed() - 1 || !*name)
                return;
            P.r_stringZ(upgrade_id);
        }

        CObject* item_object = Level().Objects.net_Find(item_id);
        CInventoryItem* item = item_object ? item_object->cast_inventory_item() : nullptr;
        bool accepted = false;
        if (item && !item_object->getDestroy() && npc && !object->getDestroy() &&
            npc_id == m_net_partner && actor->GetTalkPartner() == npc && actor->g_Alive() &&
            npc->is_alive() && npc->IsInvUpgradeEnabled() && item_object->H_Parent() == actor &&
            actor->Position().distance_to_sqr(object->Position()) <= 4.5f * 4.5f && Level().Server)
        {
            CSE_Abstract* entity = Level().Server->ID_to_entity(item_id);
            auto* manager = Level().m_upgrade_manager;
            auto* root = !repair && manager ? manager->get_root(item->m_section_id) : nullptr;
            const float condition = item->GetCondition();
            const char* section = item->m_section_id.c_str();
            const bool valid_repair = repair && condition >= 0.f && condition <= 0.99f &&
                (!item->cast_eatable_item() || pSettings->read_if_exists<bool>(section, "allow_repair", false));
            const bool valid_upgrade = root && root->contain_upgrade(upgrade_id) &&
                manager->get_upgrade(upgrade_id) && !item->has_upgrade(upgrade_id);

            if (entity && entity->cast_inventory_item() && entity->ID_Parent == actor->ID() &&
                (valid_repair || valid_upgrade))
            {
                m_net_processing = true;
                {
                    DialogActorScope scope(actor, npc, false);
                    const char* mechanic = npc->CharacterInfo().Profile().c_str();

                    // Initialize the same mechanic pricing context used by SetupUpgradeItem.
                    luabind::functor<void> discount;
                    if (ai().script_engine().functor("inventory_upgrades.mech_discount", discount, true))
                        discount(1.f);
                    luabind::functor<bool> can_upgrade;
                    if (ai().script_engine().functor("inventory_upgrades.can_upgrade_item", can_upgrade, true))
                    {
                        const bool upgrade_allowed = can_upgrade(section, mechanic, npc->cast_game_object()->cNameSect_str());
                        if (repair)
                        {
                            luabind::functor<bool> can_repair;
                            luabind::functor<void> effect;
                            if (ai().script_engine().functor("inventory_upgrades.can_repair_item", can_repair, true) &&
                                ai().script_engine().functor("inventory_upgrades.effect_repair_item", effect, true) &&
                                can_repair(section, condition, mechanic))
                            {
                                // No price or condition comes from the client: native script checks and charges the guest.
                                effect(section, condition);
                                if (!item_object->getDestroy() && item_object->H_Parent() == actor)
                                    item->Repair();
                                accepted = true;
                            }
                        }
                        else if (upgrade_allowed)
                        {
                            accepted = manager->upgrade_install(*item, upgrade_id, false);
                            luabind::functor<void> effect;
                            if (accepted && ai().script_engine().functor("inventory_upgrades.effect_upgrade_item", effect, true))
                                effect(item->object().lua_game_object(), upgrade_id);
                        }
                    }
                }
                m_net_processing = false;
                if (actor->GetTalkPartner() != npc)
                    NetDialogStopped();
            }
        }
        NET_Packet reply;
        CGameObject::u_EventGen(reply, type, actor->ID());
        reply.w_object_id(npc_id);
        reply.w_object_id(item_id);
        reply.w_bool(accepted);
        if (Level().Server && actor->GetNetID() != u32(-1))
            Level().Server->SendTo(ClientID(actor->GetNetID()), reply, net_flags(true, true));
        return;
    }

    if (type == GE_TRADE_ITEM_SELLBUY)
    {
        if (P.r_elapsed() != sizeof(ALife::_OBJECT_ID) + 2 * sizeof(u8))
            return;

        const ALife::_OBJECT_ID item_id = P.r_object_id();
        const bool buying = P.r_bool();
        const bool free = P.r_bool();
        CObject* item_object = Level().Objects.net_Find(item_id);
        CInventoryItem* item = item_object ? item_object->cast_inventory_item() : nullptr;
        bool accepted = false;
        if (item && npc && !object->getDestroy() && npc_id == m_net_partner &&
            actor->GetTalkPartner() == npc && actor->g_Alive() && npc->is_alive() &&
            actor->IsTradeEnabled() && npc->IsTradeEnabled() &&
            actor->Position().distance_to_sqr(object->Position()) <= 4.5f * 4.5f)
        {
            m_net_processing = true;
            {
                DialogActorScope scope(actor, npc, false);
                CTrade* trade = npc->GetTrade();
                if (trade->IsInTradeState() && trade->GetPartner() == actor)
                    accepted = trade->TransferItem(item, buying, free);
            }
            m_net_processing = false;
            if (actor->GetTalkPartner() != npc)
                NetDialogStopped();
        }

        NET_Packet reply;
        CGameObject::u_EventGen(reply, GE_TRADE_ITEM_SELLBUY, actor->ID());
        reply.w_object_id(npc_id);
        reply.w_object_id(item_id);
        reply.w_bool(accepted);
        if (Level().Server && actor->GetNetID() != u32(-1))
            Level().Server->SendTo(ClientID(actor->GetNetID()), reply, net_flags(true, true));
        return;
    }

    if (!npc || object->getDestroy())
        return;

    if (type == GE_DIALOG_OPEN || type == GE_TRADE_TECHNIC_OPEN)
    {
        if (P.r_elapsed() != sizeof(u8) || actor->Position().distance_to_sqr(object->Position()) > 4.5f * 4.5f)
            return;
        const bool option = P.r_bool();
        const u8 menu = type == GE_TRADE_TECHNIC_OPEN ? (option ? 2 : 1) : 0;
        NetDialogOpen(npc, !menu && option, menu);
        return;
    }

    if (npc_id != m_net_partner || actor->GetTalkPartner() != npc)
        return;

    if (type == GE_DIALOG_CLOSE)
    {
        if (!P.r_eof())
            return;

        actor->DetachTalkPartner(); // Releases both sides and publishes the closed dialog.
        if (NetDialogActive())
            NetDialogStopped();
        return;
    }

    if (!actor->g_Alive() || !npc->is_alive())
        return;

    if (type == GE_DIALOG_SELECT)
    {
        if (P.r_elapsed() != sizeof(u32) + sizeof(u16))
            return;
        const u32 revision = P.r_u32();
        const u16 index = P.r_u16();
        if (revision != m_net_revision || index >= m_net_questions.size())
        {
            net_Export();
            return;
        }

        m_net_processing = true;
        {
            DialogActorScope scope(actor, npc, false);
            const shared_str id = m_net_questions[index].id;
            if (!m_net_dialog && HaveAvailableDialog(id))
            {
                m_net_dialog = GetDialogByID(id);
                DIALOG_SHARED_PTR dialog = m_net_dialog;
                InitDialog(npc->cast_phrase_dialog_manager(), dialog);
                SayPhrase(dialog, "0");
            }
            else if (m_net_dialog && m_net_dialog->IsWeSpeaking(this))
            {
                DIALOG_SHARED_PTR dialog = m_net_dialog;
                SayPhrase(dialog, id);
            }
            NetDialogRefresh();
            if (m_net_menu && actor->GetTalkPartner() == npc &&
                (!npc->GetTrade()->IsInTradeState() || npc->GetTrade()->GetPartner() != actor))
            {
                npc->GetTrade()->StartTradeEx(actor);
                npc->GetTrade()->TradeCB(true);
            }
        }
        m_net_processing = false;
        if (actor->GetTalkPartner() != npc)
            NetDialogReset();
        net_Export();
    }
}
