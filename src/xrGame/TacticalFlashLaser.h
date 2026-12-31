#pragma once

#include "inventory_item_object.h"

class CTacticalFlashLaser final : public CInventoryItemObject
{
    using inherited = CInventoryItemObject;

    enum ELightFlags : u8
    {
        eTorch = 1 << 0,
        eLaser = 1 << 1,
        eBoth = eTorch | eLaser
    };

    void ApplyLights(u8 flags);
    bool Switch(u8 flags, u8 mask);
public:

    CTacticalFlashLaser() = default;
    ~CTacticalFlashLaser() override = default;

    void Load(const char*) override;
    void UpdateCL() override;
    void OnH_A_Chield() override;
    void OnMoveToRuck(const SInvItemPlace& prev) override;
    void UpdateLights();
    void OnEvent(NET_Packet& P, u16 type) override;

    void save(NET_Packet& output_packet) override;
    void load(IReader& input_packet) override;
    void Serialize(ISaveObject& Object) override;

    void SwitchLaser(bool status);
    void SwitchTorch(bool status);
    void SwitchOff();
    void SwitchLights(bool torch, bool laser);
    u8 LightFlags() const { return (TorchStatus ? eTorch : 0) | (LaserStatus ? eLaser : 0); }

    bool TorchStatus = false;
    bool LaserStatus = false;
};