#pragma once

#include "PhraseDialogDefs.h"
#include "../xrEngine/AI/alife_space.h"

class NET_Packet;

class CInventoryOwner;
class CAI_PhraseDialogManager;

class CPhraseDialogManager
{
public:
                                    CPhraseDialogManager(void);
    virtual ~CPhraseDialogManager(void);

    virtual void InitDialog(CPhraseDialogManager* dialog_partner, DIALOG_SHARED_PTR& phrase_dialog);
    virtual void AddDialog(DIALOG_SHARED_PTR& phrase_dialog);

    //получение фразы, виртуальная функция,
    //должна быть переопределена для сталкеров и актера
    virtual void ReceivePhrase(DIALOG_SHARED_PTR& phrase_dialog);
    //ответить на сказанную фразу в диалоге
    virtual void SayPhrase(DIALOG_SHARED_PTR& phrase_dialog, const shared_str& phrase_id);

    //виртуальная функция, заполняет массив, тем диалогами, которые
    //персонаж может инициировать в данный момент
    virtual void UpdateAvailableDialogs(CPhraseDialogManager* partner);

    using DIALOG_VECTOR = xr_vector<DIALOG_SHARED_PTR>;
    using DIALOG_VECTOR_IT = DIALOG_VECTOR::iterator;

    const DIALOG_VECTOR& AvailableDialogs() {return m_AvailableDialogs;}
    const DIALOG_SHARED_PTR& GetDialogByID(const shared_str& dialog_id) const;
    bool HaveAvailableDialog(const shared_str& dialog_id) const;

    virtual CPhraseDialogManager* cast_phrase_dialog_manager() { return this; }
    virtual CInventoryOwner* cast_inventory_owner() { return nullptr; }
    virtual CAI_PhraseDialogManager* cast_ai_phrase_dialog_manager() { return nullptr; }

public:
    // Host owns the dialog graph; clients receive only the current options and answers.
    bool NetDialogActive() const { return m_net_partner != ALife::INVALID_OBJECT_ID; }
    void NetDialogOpen(CInventoryOwner* npc, bool disable_break, u8 menu = 0);
    void NetDialogRequest(CInventoryOwner* npc, u16 type, bool option = false);
    void NetDialogEvent(NET_Packet& P, u16 type);
    void NetDialogReset();
    void NetDialogStopped();

protected:
    void net_Export();
    void NetDialogRefresh();
    struct NetQuestion
    {
        shared_str id;
        shared_str text;
        shared_str icon;
        bool icon_ltx;
        bool finalizer;
    };
    struct NetAnswer
    {
        shared_str text;
        bool actor;
    };
    ALife::_OBJECT_ID m_net_partner = ALife::INVALID_OBJECT_ID;
    DIALOG_SHARED_PTR m_net_dialog;
    xr_vector<NetQuestion> m_net_questions;
    xr_vector<NetAnswer> m_net_answers;
    u32 m_net_revision = 0;
    bool m_net_disable_break = false;
    bool m_net_processing = false;
    u8 m_net_menu = 0;

    virtual bool AddAvailableDialog(shared_str dialog_id, CPhraseDialogManager* partner);

    //буфферный список диалогов, которые были проверены
    //во время UpdateAvailableDialogs
    DIALOG_ID_VECTOR m_CheckedDialogs;

    //список активных диалогов
    DIALOG_VECTOR m_ActiveDialogs;
    //список доступных диалогов
    DIALOG_VECTOR m_AvailableDialogs;
};