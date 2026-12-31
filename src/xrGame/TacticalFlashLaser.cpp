#include "StdAfx.h"
#include "TacticalFlashLaser.h"
#include "HudTorchLight.h"
#include "InventoryOwner.h"
#include "Inventory.h"
#include "Level.h"
#include "xrServer.h"

void CTacticalFlashLaser::Load(const char* section)
{
    inherited::Load(section);

    if (pSettings->read_if_exists<bool>(section, "torch_installed", false))
    {
        THudLightTorch& LightTorch = CreateComponent<THudLightTorch>();
        LightTorch.NewTorchlight(section);
    }

    if (pSettings->read_if_exists<bool>(section, "laser_installed", false))
    {
        THudLightLaser& LightLaser = CreateComponent<THudLightLaser>();
        LightLaser.NewTorchlight(section);
    }
}

void CTacticalFlashLaser::UpdateCL()
{
    inherited::UpdateCL();
    UpdateLights();
}

void CTacticalFlashLaser::OnH_A_Chield()
{
    inherited::OnH_A_Chield();
    UpdateLights();
}

void CTacticalFlashLaser::OnMoveToRuck(const SInvItemPlace& prev)
{
    inherited::OnMoveToRuck(prev);
    UpdateLights();
}

void CTacticalFlashLaser::UpdateLights()
{
    if (g_dedicated_server || !g_pGameLevel)
        return;

    if (THudLightTorch* LightTorch = GetComponent<THudLightTorch>())
    {
        LightTorch->UpdateTorch(this, TorchStatus);
        LightTorch->UpdateTorchFromObject();
    }

    if (THudLightLaser* LightLaser = GetComponent<THudLightLaser>())
    {
        LightLaser->UpdateLaser(this, LaserStatus);
        LightLaser->UpdateTorchFromObject();
    }
}

void CTacticalFlashLaser::ApplyLights(u8 flags)
{
    TorchStatus = (flags & eTorch) && GetComponent<THudLightTorch>();
    LaserStatus = (flags & eLaser) && GetComponent<THudLightLaser>();
    UpdateLights();
}

bool CTacticalFlashLaser::Switch(u8 flags, u8 mask)
{
    if (!g_pGameLevel || getDestroy())
        return false;

    if (OnClient())
    {
        CInventoryItem* root = AttachRoot();
        if (!getReady() || root == this || !Level().CurrentControlEntity() ||
            root->object().H_Parent() != Level().CurrentControlEntity())
            return false;
    }
    else
    {
        const u8 previous = LightFlags();
        ApplyLights((previous & ~mask) | (flags & mask));
        if (LightFlags() == previous || !getReady())
            return false;
    }

    NET_Packet P;
    u_EventGen(P, GE_DEVICE_SWITCH, ID());
    P.w_u8(OnServer() ? LightFlags() : flags);
    if (OnClient())
        P.w_u8(mask);
    Level().SendBroadcast(Level().GetClientID(), P, net_flags(true, true));
    return true;
}

void CTacticalFlashLaser::OnEvent(NET_Packet& P, u16 type)
{
    if (type != GE_DEVICE_SWITCH)
    {
        inherited::OnEvent(P, type);
        return;
    }

    if (OnClient())
    {
        ApplyLights(P.r_u8());
        return;
    }

    if (!getReady() || getDestroy() || P.r_elapsed() != 2 * sizeof(u8) + sizeof(ALife::_OBJECT_ID))
        return;

    const u8 flags = P.r_u8();
    const u8 mask = P.r_u8();
    if (!mask || mask > eBoth || (flags & ~mask))
        return;

    const ALife::_OBJECT_ID ownerID = P.r_object_id();
    CInventoryItem* root = AttachRoot();
    CObject* parent = root != this ? root->object().H_Parent() : nullptr;
    CInventoryOwner* owner = parent ? parent->cast_inventory_owner() : nullptr;
    if (owner && parent->ID() == ownerID)
    {
        const bool equipped = (root->cast_helmet() && owner->inventory().InSlot(root)) ||
            (root->cast_weapon() && owner->inventory().ActiveItem() == root);
        if (Switch(equipped ? flags : 0, mask))
            return;
    }

    NET_Packet response;
    u_EventGen(response, GE_DEVICE_SWITCH, ID());
    response.w_u8(LightFlags());
    Level().SendBroadcast(Level().GetClientID(), response, net_flags(true, true));
}

void CTacticalFlashLaser::SwitchLaser(bool status)
{
    if (GetComponent<THudLightLaser>())
        Switch(status ? eLaser : 0, eLaser);
}

void CTacticalFlashLaser::SwitchTorch(bool status)
{
    if (GetComponent<THudLightTorch>())
        Switch(status ? eTorch : 0, eTorch);
}

void CTacticalFlashLaser::SwitchLights(bool torch, bool laser)
{
    Switch((torch ? eTorch : 0) | (laser ? eLaser : 0), eBoth);
}

void CTacticalFlashLaser::SwitchOff()
{
    if (g_pGameLevel && OnServer() && !getDestroy())
        Switch(0, eBoth);
    else
        ApplyLights(0);
}

void CTacticalFlashLaser::save(NET_Packet& output_packet)
{
    inherited::save(output_packet);
    output_packet.w_u8(TorchStatus ? 1 : 0);
    output_packet.w_u8(LaserStatus ? 1 : 0);
}

void CTacticalFlashLaser::load(IReader& input_packet)
{
    inherited::load(input_packet);
    TorchStatus = !!input_packet.r_u8() && GetComponent<THudLightTorch>();
    LaserStatus = !!input_packet.r_u8() && GetComponent<THudLightLaser>();
}

void CTacticalFlashLaser::Serialize(ISaveObject& Object)
{
    BEGIN_CHUNK(Object, "CTacticalFlashLaser::Serialize")
    {
        inherited::Serialize(Object);
        Object << TorchStatus << LaserStatus;
        if (!Object.IsSave())
        {
            TorchStatus &= GetComponent<THudLightTorch>() != nullptr;
            LaserStatus &= GetComponent<THudLightLaser>() != nullptr;
        }
    }
}