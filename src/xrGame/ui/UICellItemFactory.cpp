#include "StdAfx.h"
#include "UICellItemFactory.h"
#include "UICellCustomItems.h"

CUICellItem* create_cell_item(CInventoryItem* itm)
{
    if (!itm)
        return nullptr;
    if (CWeaponAmmo* ammo = itm->cast_weapon_ammo())
        return new CUIAmmoCellItem(ammo);
    if (CWeapon* weapon = itm->cast_weapon())
        return new CUIWeaponCellItem(weapon);
    return new CUIInventoryCellItem(itm);
}
