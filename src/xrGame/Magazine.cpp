#include "StdAfx.h"
#include "Magazine.h"
#include "WeaponAmmo.h"
#include "Weapons/Components/HudCartridges.h"

void CMagazine::Load(const char* section)
{
    inherited::Load(section);

    CurrentMagazineDesc = &SMagazineDesc::Registry::Get(section);
}

bool CMagazine::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
        return false;

    CSE_ALifeItemMagazine* E = smart_cast<CSE_ALifeItemMagazine*>(DC);
    Cartridges.clear();
    for (u8 LocalAmmoType : E->m_AmmoIDs)
    {
        if (LocalAmmoType >= MagazineDesc().AmmoTypes.size() || Cartridges.size() >= MagazineDesc().MagSize)
            continue;

        Cartridges.emplace_back().Load(MagazineDesc().AmmoTypes[LocalAmmoType].c_str(), LocalAmmoType);
    }

    if (THudCartridges* HudCartridges = GetComponent<THudCartridges>())
    {
        HudCartridges->Update(Cartridges.size(), Cartridges.empty() ? 0 : Cartridges.back().m_LocalAmmoType);
    }

    return true;
}

void CMagazine::net_Export(NET_Packet& P)
{
    inherited::net_Export(P);

    P.w_u8(u8(Cartridges.size()));

    for (u32 i = 0; i < Cartridges.size(); i++)
    {
        CCartridge& l_cartridge = *(Cartridges.begin() + i);
        P.w_u8(l_cartridge.m_LocalAmmoType);
    }
}

void CMagazine::net_Import(NET_Packet& P)
{
    inherited::net_Import(P);
    u8 AmmoCount = P.r_u8();
    Cartridges.clear();
    for (u32 i = 0; i < AmmoCount; i++)
    {
        u8 LocalAmmoType = P.r_u8();
        if (LocalAmmoType >= MagazineDesc().AmmoTypes.size() || Cartridges.size() >= MagazineDesc().MagSize)
            continue;

        Cartridges.emplace_back().Load(MagazineDesc().AmmoTypes[LocalAmmoType].c_str(), LocalAmmoType);
    }

    if (THudCartridges* HudCartridges = GetComponent<THudCartridges>())
    {
        HudCartridges->Update(Cartridges.size(), Cartridges.empty() ? 0 : Cartridges.back().m_LocalAmmoType);
    }
}

u32 CMagazine::Cost() const
{
    u32 AllCost = inherited::Cost();

    for (const auto& Cart : Cartridges)
    {
        AllCost += Cart.Cost();
    }

    return AllCost;
}

float CMagazine::Weight() const
{
    u32 AllWeight = inherited::Cost();

    for (const auto& Cart : Cartridges)
    {
        AllWeight += Cart.Weight();
    }

    return AllWeight;
}