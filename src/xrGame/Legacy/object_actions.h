////////////////////////////////////////////////////////////////////////////
//	Module 		: object_actions.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Object actions
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "action_base.h"

class CAI_Stalker;
class CInventoryItem;
class CFoodItem;
class CWeaponMagazined;
class CWeapon;
//////////////////////////////////////////////////////////////////////////
// CObjectActionBase
//////////////////////////////////////////////////////////////////////////

template <typename _item_type>
class CObjectActionBase : public CActionBase<CAI_Stalker> {
protected:
    typedef CActionBase<CAI_Stalker> inherited;
    typedef GraphEngineSpace::_solver_value_type _value_type;

protected:
    _item_type *m_item;

public:
    IC CObjectActionBase(_item_type *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void initialize();
    IC void set_property(u32 condition_id, _value_type value);
    IC CAI_Stalker &object() const;
            void stop_hiding_operation_if_any() const;
};

class CGameObject;

typedef CObjectActionBase<CGameObject> CSObjectActionBase;

//////////////////////////////////////////////////////////////////////////
// CObjectActionMember
//////////////////////////////////////////////////////////////////////////

template <typename _item_type>
class CObjectActionMember :
    public CObjectActionBase<_item_type>
{
protected:
    typedef CObjectActionBase<_item_type> inherited;

    using _value_type = inherited::_value_type;
protected:
    u32 m_condition_id;
    _value_type m_value;

public:
    IC CObjectActionMember(_item_type *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 condition_id, _value_type value, const char* action_name = "");
    virtual void execute();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionCommand
//////////////////////////////////////////////////////////////////////////

class CObjectActionCommand : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

protected:
    u32 m_command;

public:
                        CObjectActionCommand(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 command, const char* action_name = "");
    virtual void initialize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionShow
//////////////////////////////////////////////////////////////////////////

class CObjectActionShow : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

private:
    CWeapon *m_weapon;

public:
                        CObjectActionShow(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionHide
//////////////////////////////////////////////////////////////////////////

class CObjectActionHide : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

public:
                        CObjectActionHide(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionReload
//////////////////////////////////////////////////////////////////////////

class CObjectActionReload : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

protected:
    u32 m_type;

public:
                        CObjectActionReload(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 type, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionFire
//////////////////////////////////////////////////////////////////////////

class CObjectActionFire : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

protected:
    u32 m_type;

public:
                        CObjectActionFire(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 type, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionFireNoReload
//////////////////////////////////////////////////////////////////////////

class CObjectActionFireNoReload : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

protected:
    u32 m_type;
    bool m_fired;

public:
                        CObjectActionFireNoReload(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 type, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionStrapping
//////////////////////////////////////////////////////////////////////////

class CObjectActionStrapping : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

private:
    bool m_callback_removed;

private:
        void on_animation_end();

public:
                        CObjectActionStrapping(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual ~CObjectActionStrapping();
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionStrappingToIdle
//////////////////////////////////////////////////////////////////////////

class CObjectActionStrappingToIdle : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

private:
    bool m_callback_removed;

private:
        void on_animation_end();

public:
                        CObjectActionStrappingToIdle(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual ~CObjectActionStrappingToIdle();
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionUnstrapping
//////////////////////////////////////////////////////////////////////////

class CObjectActionUnstrapping : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

private:
    bool m_callback_removed;

private:
        void on_animation_end();

public:
                        CObjectActionUnstrapping(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual ~CObjectActionUnstrapping();
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionUnstrappingToIdle
//////////////////////////////////////////////////////////////////////////

class CObjectActionUnstrappingToIdle : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

private:
    bool m_callback_removed;

private:
        void on_animation_end();

public:
                        CObjectActionUnstrappingToIdle(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual ~CObjectActionUnstrappingToIdle();
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionQueueWait
//////////////////////////////////////////////////////////////////////////

class CObjectActionQueueWait : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

protected:
    u32 m_type;
    CWeaponMagazined *m_magazined;

public:
                        CObjectActionQueueWait(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 type, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionSwitch
//////////////////////////////////////////////////////////////////////////

class CObjectActionSwitch : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

protected:
    u32 m_type;

public:
                        CObjectActionSwitch(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 type, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionDrop
//////////////////////////////////////////////////////////////////////////

class CObjectActionDrop : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

public:
                        CObjectActionDrop(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void initialize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionAim
//////////////////////////////////////////////////////////////////////////

class CObjectActionAim : public CObjectActionMember<CInventoryItem> {
protected:
    typedef CObjectActionMember<CInventoryItem> inherited;

private:
    CWeaponMagazined *m_weapon;

public:
                        CObjectActionAim(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 condition_id, _value_type value, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
    virtual void finalize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionIdle
//////////////////////////////////////////////////////////////////////////

class CObjectActionIdle : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

public:
                        CObjectActionIdle(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void initialize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionIdleMissile
//////////////////////////////////////////////////////////////////////////

class CObjectActionIdleMissile : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

public:
                        CObjectActionIdleMissile(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void initialize();
};

//////////////////////////////////////////////////////////////////////////
// CObjectActionThrowMissile
//////////////////////////////////////////////////////////////////////////

class CObjectActionThrowMissile : public CObjectActionBase<CInventoryItem> {
protected:
    typedef CObjectActionBase<CInventoryItem> inherited;

public:
                        CObjectActionThrowMissile(CInventoryItem *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name = "");
    virtual void initialize();
    virtual void execute();
};
////////////////////////////////////////////////////////////////////////////
//	Module 		: object_actions.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Object actions inline functions
////////////////////////////////////////////////////////////////////////////


#include "object_handler.h"
#include "../ObjectHandlerSpace.h"
#include "HudItem.h"

//////////////////////////////////////////////////////////////////////////
// CObjectActionBase
//////////////////////////////////////////////////////////////////////////

template <typename _item_type>
IC CObjectActionBase<_item_type>::CObjectActionBase(_item_type *item, CAI_Stalker *owner, CPropertyStorage *storage, const char* action_name) :
    inherited(owner,action_name),
    m_item(item)
{
    m_storage = storage;
}

template <typename _item_type>
IC void CObjectActionBase<_item_type>::set_property(u32 condition_id, _value_type value)
{
    VERIFY(m_storage);
    m_storage->set_property(condition_id,value);
}

template <typename _item_type>
void CObjectActionBase<_item_type>::initialize()
{
    inherited::initialize();
    set_property(ObjectHandlerSpace::eWorldPropertyAimed1,false);
    set_property(ObjectHandlerSpace::eWorldPropertyAimed2,false);
}

template <typename _item_type>
IC CAI_Stalker &CObjectActionBase<_item_type>::object() const
{
    VERIFY(m_object);
    return (*m_object);
}

template <typename _item_type>
void CObjectActionBase<_item_type>::stop_hiding_operation_if_any() const
{
    CInventoryItem* active_item = object().inventory().ActiveItem();
    CHudItem* const hud_item = active_item != nullptr ? active_item->cast_hud_item() : nullptr;
    VERIFY(hud_item);
    if (!hud_item->IsHidden()) {
        hud_item->StopCurrentAnimWithoutCallback();
        hud_item->SetState(CHUDState::eIdle);
        hud_item->SetNextState(CHUDState::eIdle);
    }
}

//////////////////////////////////////////////////////////////////////////
// CObjectActionMember
//////////////////////////////////////////////////////////////////////////

template <typename _item_type>
IC CObjectActionMember<_item_type>::CObjectActionMember(_item_type *item, CAI_Stalker *owner, CPropertyStorage *storage, u32 condition_id, _value_type value, const char* action_name) :
    inherited(item,owner,storage,action_name),
    m_condition_id(condition_id),
    m_value(value)
{
}

template <typename _item_type>
void CObjectActionMember<_item_type>::execute()
{
    inherited::execute();
    if (this->completed())
        this->set_property(m_condition_id,m_value);
}
