#include "StdAfx.h"
#include "nvg.h"
#include "EffectorNightVision.h"
#include "UICellItem.h"
#include "Actor.h"
#include "Inventory.h"
#include "Level.h"
#include "xrServer.h"

void CNVG::Load(const char* section)
{
    CInventoryItemObject::Load(section);
    IPowerManager::SetSelfObject(cast_inventory_item(), H_Parent());
    IPowerManager::Load(section, cast_inventory_item());
    m_night_vision_effector_section = pSettings->read_if_exists<str_c>(section, "nightvision_sect", "effector_nightvision_1");
}

void CNVG::save(NET_Packet& output_packet)
{
    CInventoryItemObject::save(output_packet);
    IPowerManager::net_save(output_packet);

    output_packet.w_u8(IsNvgEnabled() ? 1 : 0);
}

void CNVG::load(IReader& input_packet)
{
    CInventoryItemObject::load(input_packet);
    IPowerManager::net_load(input_packet);

    SetNvgEnabled(input_packet.r_u8() == 1 ? true : false);
}

void CNVG::Serialize(ISaveObject& Object)
{
    BEGIN_CHUNK(Object, "CNVG::Serialize")
    {
        CInventoryItemObject::Serialize(Object);
        IPowerManager::net_serialize(Object);
        bool NVGEnabled = IsNvgEnabled();
        Object << NVGEnabled;
        if (!Object.IsSave())
        {
            SetNvgEnabled(NVGEnabled);
        }
    }
}

void CNVG::OnFrame()
{
    if (!g_pGameLevel || !Ready() || getDestroy())
        return;

    CActor* actor = H_Parent() ? H_Parent()->cast_actor() : nullptr;
    const bool local = actor && actor == Level().CurrentControlEntity();

    if (OnServer() && IsNvgEnabled() && (!IsNvgEquiped() || !actor ||
        (IPowerManager::IsAllow() && IPowerManager::GetLeftPowerValue() <= 0.f)))
        NVGSwitch(false);

    IPowerManager::SetEnabled(IPowerManager::IsAllow() && IsNvgEnabled() && (OnServer() || local));
    IPowerManager::OnFrame();

    if (!g_dedicated_server && local && actor == Level().CurrentViewEntity() && IsNvgEquiped() && IsNvgEnabled())
        OnNvgStart();
    else
        OnNvgStop();
}

void CNVG::UpdateCL()
{
    CInventoryItemObject::UpdateCL();
}

bool CNVG::StartNvg()
{
    return NVGSwitch(true);
}

bool CNVG::StopNvg()
{
    return NVGSwitch(false);
}

bool CNVG::NVGSwitch(bool state)
{
    if (state == IsNvgEnabled() || !g_pGameLevel || !getReady() || getDestroy())
        return false;

    CActor* actor = H_Parent() ? H_Parent()->cast_actor() : nullptr;
    if (OnClient() && (!actor || actor != Level().CurrentControlEntity()))
        return false;

    if (OnServer())
    {
        if (state && (!actor || !actor->g_Alive() || !IsNvgEquiped() ||
            (IPowerManager::IsAllow() && IPowerManager::GetLeftPowerValue() <= 0.f)))
            return false;

        SetNvgEnabled(state);
    }

    NET_Packet P;
    u_EventGen(P, GE_DEVICE_SWITCH, ID());
    P.w_bool(state);
    if (OnClient())
        u_EventSend(P, net_flags(true, true));
    else if (IClient* host = Level().Server->GetServerClient())
        Level().Server->SendBroadcast(host->ID, P, net_flags(true, true));
    return true;
}

void CNVG::OnEvent(NET_Packet& P, u16 type)
{
    if (type == GE_DEVICE_SWITCH)
    {
        if (OnClient())
        {
            SetNvgEnabled(P.r_bool());
            return;
        }

        if (!getReady() || getDestroy())
            return;

        bool state = P.r_bool();
        const ALife::_OBJECT_ID ownerID = P.r_object_id();
        CActor* actor = H_Parent() ? H_Parent()->cast_actor() : nullptr;
        if (actor && actor->ID() == ownerID && actor->g_Alive())
        {
            if (state && (!IsNvgEquiped() || !actor->inventory().InSlot(this) ||
                (IPowerManager::IsAllow() && IPowerManager::GetLeftPowerValue() <= 0.f)))
                state = false;

            if (NVGSwitch(state))
                return;
        }

        NET_Packet response;
        u_EventGen(response, GE_DEVICE_SWITCH, ID());
        response.w_bool(IsNvgEnabled());
        if (IClient* host = Level().Server->GetServerClient())
            Level().Server->SendBroadcast(host->ID, response, net_flags(true, true));
        return;
    }

    CInventoryItemObject::OnEvent(P, type);
}


void CNVG::OnNvgStart()
{
    CActor* actor = H_Parent() ? H_Parent()->cast_actor() : nullptr;
    if (!actor)
        return;

    CNightVisionEffector* effector = actor->GetNightVisionEffector();
    if (!effector->IsActive())
    {
        const Fcolor Color = pSettings->read_if_exists<Fcolor>(m_night_vision_effector_section, "shader_nvg_color", Fcolor(0.3f, 1.0f, 0.2f));
        effector->Start(m_night_vision_effector_section, true, Color);
        m_effect_active = true;
    }
}

void CNVG::OnNvgStop()
{
    if (!m_effect_active)
        return;

    CActor* actor = H_Parent() ? H_Parent()->cast_actor() : nullptr;
    if (actor)
    {
        CNightVisionEffector* effector = actor->GetNightVisionEffector();
        if (effector->IsActive())
            effector->Stop(100000.0f, true);
    }

    m_effect_active = false;
}

void CNVG::OnH_B_Independent(bool just_before_destroy)
{
    OnItemDrop();
    CInventoryItemObject::OnH_B_Independent(just_before_destroy);
}

void CNVG::net_Destroy()
{
    OnItemDrop();
    CInventoryItemObject::net_Destroy();
}

void CNVG::OnItemRuck()
{
    SetNvgEquiped(false);
    SetNvgEnabled(false);
    IPowerManager::SetEnabled(false);
    OnNvgStop();
}

void CNVG::OnItemToSlot()
{
  // Msg("NVG OnItemToSlot");
    SetNvgEquiped(true);
}

void CNVG::OnItemDrop()
{
    OnItemRuck();
}

bool CNVG::OnVNGPropertiesBoxForUsing(CUIPropertiesBox* m_UIPropertiesBox)
{
    if (IsNvgEquiped())
    {
        if (IsNvgEnabled())
        {
            m_UIPropertiesBox->AddItem(
                "nvg_power_off",
                nullptr,
                NVG_OFF
            );
            return true;
        }
        else
        {
            m_UIPropertiesBox->AddItem(
                "nvg_power_on",
                nullptr,
                NVG_ON
            );
            return true;
        }
    }

    return false;
}

bool CNVG::OnVNGPropertiesBoxClicked(CUIPropertiesBox* m_UIPropertiesBox)
{
    if (IsNvgEquiped())
    {
        switch (m_UIPropertiesBox->GetClickedItem()->GetTAG())
        {
        case NVG_OFF:
            StopNvg();
            return true;

        case NVG_ON:
            StartNvg();
            return true;
        }
    }

    return false;
}
