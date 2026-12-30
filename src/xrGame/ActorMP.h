#pragma once

#include "Actor.h"

class CActorMP : public CActor
{
    using inherited = CActor;

public:
    CActorMP();
    bool net_Relevant() override;
    void UpdateCL() override;
    void shedule_Update(u32 time_delta) override;
    void IR_OnKeyboardHold(int dik) override;
    void IR_OnMouseMove(int dx, int dy) override;
    void IR_OnMouseWheel(int direction) override;
    void StopAnyMove() override;
    void PH_B_CrPr() override;
    void PH_I_CrPr() override;
    void PH_A_CrPr() override;
    void OnEvent(NET_Packet& packet, u16 type) override;
    void Hit(SHit* hit) override;
    void Die(CObject* killer) override;
    void On_SetEntity() override;
    void On_LostEntity() override;

protected:
    void use_booster(NET_Packet& packet);

private:
    float prev_cam_inert_value;
    static const float cam_inert_value;
};
