#include "StdAfx.h"
#include "Vehicles/Car/Car.h"
#include "Actor.h"
#include "Level.h"
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_Items.h"
#include "PHSynchronize.h"
#include "../xrPhysics/IPHWorld.h"
#include <limits>

bool CCar::IsMyCar() const
{
    CActor* actor = Actor();
    return actor && actor->Holder() == this;
}

void CCar::net_Save(NET_Packet& P)
{
    inherited::net_Save(P);
    SaveNetState(P);
    P.w_float(m_fuel);
}

bool CCar::net_SaveRelevant()
{
    return TRUE;
}

void CCar::SaveNetState(NET_Packet& P)
{
    CPHSkeleton::SaveNetState(P);
    P.w_vec3(Position());
    Fvector Angle;
    XFORM().getXYZ(Angle);
    P.w_vec3(Angle);
    {
        P.w_u16(u16(m_doors.size()));
        for (auto& Door : m_doors)
        {
            Door.second.SaveNetState(P);
            // Matches CSE_ALifeCar::data_load: the client-save packet carries
            // the maximum after every state so the server entity stores it.
            if (g_SpawnWriteVersion >= SPAWN_VERSION_CAR_PART_MAX_HEALTH)
                P.w_float(Door.second.GetMaxHealth());
        }
    }

    {
        P.w_u16(u16(m_wheels_map.size()));
        for (auto& Wheel : m_wheels_map)
        {
            Wheel.second.SaveNetState(P);
            if (g_SpawnWriteVersion >= SPAWN_VERSION_CAR_PART_MAX_HEALTH)
                P.w_float(Wheel.second.GetMaxHealth());
        }
    }
    P.w_float(GetfHealth());
}

void CCar::RestoreNetState(CSE_PHSkeleton* po)
{
    if (!po->_flags.test(CSE_PHSkeleton::flSavedData))
    {
        return;
    }

    const bool SavedEnabled = po->_flags.test(CSE_PHSkeleton::flActive);

    const bool SavedShellApplied = po->saved_bones.bones.size() == size_t(PHGetSyncItemsNumber());

    const Fvector SavedMin = po->saved_bones.get_min();
    const Fvector SavedMax = po->saved_bones.get_max();
    Fvector SavedRange;
    SavedRange.sub(SavedMax, SavedMin);
    constexpr float MaxSaneSavedRange = 25.f;
    const bool SavedRangeSane =
        SavedRange.x <= MaxSaneSavedRange &&
        SavedRange.y <= MaxSaneSavedRange &&
        SavedRange.z <= MaxSaneSavedRange;
    if (!SavedRangeSane)
    {
        Msg("! [car-load] %s: degraded saved element range (%.1f, %.1f, %.1f); wheels reset, re-save the game",
            cName().c_str(),
            SavedRange.x,
            SavedRange.y,
            SavedRange.z);
    }

    CPHSkeleton::RestoreNetState(po);

    CSE_ALifeCar* co = smart_cast<CSE_ALifeCar*>(po);
    if (co != nullptr)
    {
        size_t DoorIndex = 0;
        for (auto& Door : m_doors)
        {
            if (DoorIndex >= co->door_states.size())
            {
                break;
            }
            Door.second.RestoreNetState(co->door_states[DoorIndex++], true);
        }

        size_t WheelIndex = 0;
        for (auto& Wheel : m_wheels_map)
        {
            if (WheelIndex >= co->wheel_states.size())
            {
                break;
            }
            Wheel.second.RestoreNetState(co->wheel_states[WheelIndex++], true);
        }
    }

    Fmatrix RestoredForm;
    PPhysicsShell()->GetGlobalTransformDynamic(&RestoredForm);
    XFORM().set(RestoredForm);

    const bool SavedWheelsTrusted = RestoreAllElementSpawnLocalTransforms(RestoredForm, SavedRangeSane);
    PPhysicsShell()->GetGlobalTransformDynamic(&RestoredForm);
    XFORM().set(RestoredForm);

    // Rebuild the chain once, before stale leaf positions can distort the
    // load bounds. Further position corrections move the entire shell.
    const bool EngineOn = co && co->health > 0.f && !co->Exploded &&
        (m_has_saved_runtime_state ? m_saved_engine_on : co->Engine != 0);
    for (SEngineDoor& Door : engine_door)
    {
        Door.Place(Door.Target(EngineOn));
    }

    if (!SavedShellApplied || !SavedWheelsTrusted)
    {
        ResolveLoadPenetration();
    }

    if (SavedEnabled)
    {
        PPhysicsShell()->Enable();
    }
    else
    {
        PPhysicsShell()->Disable();
    }

    if (co != nullptr)
    {
        RestoreServerPose(co);
    }

    PPhysicsShell()->GetGlobalTransformDynamic(&RestoredForm);
    XFORM().set(RestoredForm);

    for (auto& Door : m_doors)
    {
        Door.second.FinalizeRestoreAfterLoad();
    }

    ResetVisualSteering();
    PKinematics(Visual())->CalculateBones_Invalidate();
    PKinematics(Visual())->CalculateBones(TRUE);

    PKinematics(Visual())->CalculateBones_Invalidate();
    PKinematics(Visual())->CalculateBones(TRUE);
}

void CCar::SetDefaultNetState(CSE_PHSkeleton* po)
{
    if (po->_flags.test(CSE_PHSkeleton::flSavedData))return;
    for (auto& i : m_doors)
    {
        i.second.SetDefaultNetState();
    }
}

void CCar::net_Export(NET_Packet& P)
{
    inherited::net_Export(P);

    // M_UPDATE is the original CSE update used by ServerSave, not a runtime packet.
    u16 pktype = M_UPDATE;
    if (P.B.data.size() >= sizeof(pktype))
        memcpy(&pktype, P.B.data.data(), sizeof(pktype));
    if (pktype == M_UPDATE)
        return;

    u16 count = m_pPhysicsShell ? PHGetSyncItemsNumber() : 0;
    // Object chunks have a u16 length, including the object ID and header.
    if (u32(count) * 8 + 36 + 23 + (m_passenger_seats.size() + 1) * sizeof(ALife::_OBJECT_ID) + sizeof(ALife::_OBJECT_ID) > std::numeric_limits<u16>::max())
        count = 0;

    P.w_u32(Level().timeServer());
    if (OnServer())
        WriteSeats(P);
    else
        P.w_u8(0);
    P.w_float(GetfHealth());
    P.w_float(m_fuel);
    P.w_float(m_current_rpm);
    P.w_bool(b_engine_on);
    P.w_bool(m_lights.IsOn());
    P.w_u16(u16(m_current_transmission_num));
    P.w_u16(count);

    if (!count)
        return;

    xr_vector<SPHNetState> states(count);
    Fvector min, max;
    PHGetSyncItem(0)->get_State(states.front());
    min = max = states.front().position;

    for (u16 i = 1; i < count; ++i)
    {
        PHGetSyncItem(i)->get_State(states[i]);
        min.min(states[i].position);
        max.max(states[i].position);
    }

    // Ensure each q8 axis is nondegenerate, even at a large world coordinate.
    const float padding = std::max(EPS_L,
        std::max(min.magnitude(), max.magnitude()) * std::numeric_limits<float>::epsilon());
    min.sub(padding);
    max.add(padding);

    P.w_vec3(min);
    P.w_vec3(max);
    P.w_vec3(states.front().linear_vel);
    for (SPHNetState& state : states)
        state.net_Save(P, min, max);
}

void CCar::net_Import(NET_Packet& P)
{
    inherited::net_Import(P);

    if (P.r_elapsed() < 23)
        return;
    const u32 stamp = P.r_u32();
    xr_vector<ALife::_OBJECT_ID> seats;
    if (!ReadSeats(P, seats) || P.r_elapsed() < 18)
        return;
    const float health = P.r_float();
    const float fuel = P.r_float();
    const float rpm = P.r_float();
    const bool engine = P.r_bool();
    const bool lights = P.r_bool();
    const u16 gear = P.r_u16();
    const u16 count = P.r_u16();
    const u32 dataSize = count ? 36 + u32(count) * 8 : 0;
    if (dataSize > P.r_elapsed() || (OnServer() && dataSize != P.r_elapsed()))
        return;

    // A car knows its own length from the count; the packet may contain other objects.
    const u32 end = P.r_tell() + dataSize;
    if (OnClient())
        ApplySeatSnapshot(seats, stamp);

    // The host accepts only motion and controls from its validated remote driver.
    // Owner/seat, health and fuel in guest packets are never authoritative.
    if ((m_has_net_update && s32(stamp - m_last_net_update) <= 0) ||
        (OnServer() && (!OwnerActor() || OwnerActor() == Actor())) ||
        !std::isfinite(rpm) || rpm < 0.f || rpm > std::max(m_max_rpm * 10.f, 1.f) ||
        (!m_gear_ratious.empty() && gear >= m_gear_ratious.size()) ||
        (OnClient() && (!std::isfinite(health) || !std::isfinite(fuel))))
    {
        P.r_seek(end);
        return;
    }

    if (count && (!m_pPhysicsShell || count != PHGetSyncItemsNumber()))
    {
        P.r_seek(end);
        return;
    }

    xr_vector<SPHNetState> states(count);
    if (count)
    {
        Fvector min, max, rootVelocity;
        P.r_vec3(min);
        P.r_vec3(max);
        P.r_vec3(rootVelocity);

        if (!_valid(min) || !_valid(max) || !_valid(rootVelocity) ||
            min.x >= max.x || min.y >= max.y || min.z >= max.z ||
            (fsimilar(min.x, max.x) && fsimilar(min.y, max.y) && fsimilar(min.z, max.z)) ||
            min.square_magnitude() > 3.e12f || max.square_magnitude() > 3.e12f ||
            rootVelocity.square_magnitude() > 1.e8f)
        {
            P.r_seek(end);
            return;
        }

        for (SPHNetState& state : states)
        {
            state.net_Load(P, min, max);
            const float lengthSquared = state.quaternion.magnitude();
            if (lengthSquared < 0.81f || lengthSquared > 1.21f || state.position.square_magnitude() > 1.e12f)
            {
                P.r_seek(end);
                return;
            }
            state.quaternion.normalize();
            state.previous_quaternion = state.quaternion;
            state.linear_vel = rootVelocity;
        }
    }

    m_has_net_update = true;
    m_last_net_update = stamp;

    if (OnClient())
    {
        if (!fis_similar(GetfHealth(), health))
            SetfHealth(health);
        m_fuel = std::clamp(fuel, 0.f, m_fuel_tank);

        // The local driver predicts motion, but receives authoritative damage/fuel.
        if (IsMyCar() && IsDriverSeat())
        {
            m_net_states.clear();
            return;
        }
    }

    const bool engine_on = engine && GetfHealth() > 0.f && m_fuel >= EPS;
    if (engine_on != b_engine_on || lights != m_lights.IsOn())
        RestoreEngineAndLights(engine_on, lights);

    m_current_rpm = rpm;
    if (!m_gear_ratious.empty())
    {
        m_current_transmission_num = gear;
        m_current_gear_ratio = m_gear_ratious[gear][0];
    }

    if (!count || !m_pPhysicsShell || !m_pPhysicsShell->isActive() || !physics_world())
    {
        m_net_states.clear();
        return;
    }

    m_net_states.swap(states);
    Level().AddObject_To_Objects4CrPr(this);
    CrPr_SetActivated(false);
    CrPr_SetActivationStep(0);

    // Aggregate updates schedule correction in Level's packet handler. On the
    // host, direct holder updates do not enter the actor-only correction path.
    if (OnServer())
        Level().SetNumCrSteps(Level().CalculateCrPrSteps(P.timeReceive));
}

void CCar::PH_B_CrPr()
{
    if (CrPr_IsActivated() || m_net_states.empty())
        return;

    // A seat change may have occurred between import and the correction pass.
    if (!m_pPhysicsShell || !m_pPhysicsShell->isActive() ||
        m_net_states.size() != PHGetSyncItemsNumber() ||
        (IsMyCar() && IsDriverSeat()) ||
        (OnServer() && !OwnerActor()))
    {
        m_net_states.clear();
        return;
    }

    if (CrPr_GetActivationStep() > physics_world()->StepsNum())
        return;

    CrPr_SetActivated(true);
    PHUnFreeze();
    for (u16 i = 0; i < m_net_states.size(); ++i)
    {
        CPHSynchronize* item = PHGetSyncItem(i);
        SPHNetState old;
        item->get_State(old);

        SPHNetState& state = m_net_states[i];
        state.previous_position = old.position;
        state.previous_quaternion = old.quaternion;
        item->set_State(state);
    }

    m_pPhysicsShell->GetGlobalTransformDynamic(&XFORM());
}

void CCar::PH_I_CrPr()
{
    if (!CrPr_IsActivated() || m_net_states.empty())
        return;

    if (!m_pPhysicsShell || !m_pPhysicsShell->isActive() || m_net_states.size() != PHGetSyncItemsNumber())
    {
        m_net_states.clear();
        CrPr_SetActivated(false);
        return;
    }

    if (Level().InterpolationDisabled())
    {
        PH_A_CrPr();
        return;
    }

    // Preserve the corrected present state before the speculative future steps.
    for (u16 i = 0; i < m_net_states.size(); ++i)
        PHGetSyncItem(i)->get_State(m_net_states[i]);
}

void CCar::PH_A_CrPr()
{
    if (!CrPr_IsActivated() || m_net_states.empty())
        return;

    if (m_pPhysicsShell && m_pPhysicsShell->isActive() && m_net_states.size() == PHGetSyncItemsNumber())
    {
        // Restore the corrected present, not the state advanced into the future.
        if (!Level().InterpolationDisabled())
        {
            for (u16 i = 0; i < m_net_states.size(); ++i)
                PHGetSyncItem(i)->set_State(m_net_states[i]);
        }

        m_pPhysicsShell->GetGlobalTransformDynamic(&XFORM());
        spatial_move();
    }

    m_net_states.clear();
    CrPr_SetActivated(false);
}

void CCar::RequestSeat(CActor* actor, u8 seat)
{
    if (!actor || actor != Actor() || !OnClient() || !IsGameTypeSingle())
        return;

    NET_Packet P;
    CGameObject::u_EventGen(P, seat == ExitSeat ? GEG_PLAYER_DETACH_HOLDER : GEG_PLAYER_ATTACH_HOLDER, actor->ID());
    P.w_object_id(ID());
    if (seat != ExitSeat)
        P.w_u8(seat);
    CGameObject::u_EventSend(P);
}

bool CCar::ApplyReportedSeat(u8 wire_seat, CActor* actor)
{
    if (!actor || !m_pPhysicsShell || !m_pPhysicsShell->isActive() || getDestroy())
        return false;

    if (wire_seat == ExitSeat)
    {
        if (actor->Holder() != this || SeatOf(actor) == InvalidSeat)
            return false;
        if (OnServer() && (ExitLocked() || actor->getDestroy() || !actor->g_Alive()))
            return false;

        actor->detach_Vehicle(true);
        return true;
    }

    if (actor->getDestroy() || !actor->g_Alive() || (actor->Holder() && actor->Holder() != this))
        return false;
    if (OnServer() && !actor->Holder())
    {
        if (EnterLocked() || !(actor->Position().distance_to(Position()) <= Radius() + 5.f))
            return false;

        wire_seat = AutoSeat;
    }

    if (wire_seat == AutoSeat && actor->Holder() == this)
        return true;
    const s16 seat = wire_seat == AutoSeat ? FreeSeat() : s16(wire_seat) - 1;
    if (seat < DriverSeat || seat >= s16(m_passenger_seats.size()))
        return false;
    if (SeatOf(actor) == seat)
        return true;
    if (SeatOccupant(seat))
        return false;
    if (actor->Holder() == this)
        return ApplySeat(actor, seat);

    actor->attach_Vehicle(this, seat);
    return SeatOf(actor) == seat && actor->Holder() == this;
}

void CCar::WriteSeats(NET_Packet& P) const
{
    P.w_u8(u8(m_passenger_seats.size() + 1));
    for (s16 seat = DriverSeat; seat < s16(m_passenger_seats.size()); ++seat)
    {
        const CActor* actor = SeatOccupant(seat);
        P.w_object_id(actor ? actor->ID() : ALife::INVALID_OBJECT_ID);
    }
}

bool CCar::ReadSeats(NET_Packet& P, xr_vector<ALife::_OBJECT_ID>& seats) const
{
    if (P.r_eof())
        return false;
    const u8 count = P.r_u8();
    if (OnServer())
        return count == 0;
    if (count != m_passenger_seats.size() + 1 || P.r_elapsed() < count * sizeof(ALife::_OBJECT_ID))
        return false;
    seats.resize(count);
    for (auto& id : seats)
        id = P.r_object_id();
    return true;
}

void CCar::ApplySeatSnapshot(const xr_vector<ALife::_OBJECT_ID>& seats, u32 stamp)
{
    if (seats.size() != m_passenger_seats.size() + 1 ||
        (m_has_seat_update && s32(stamp - m_last_seat_update) < 0))
        return;
    m_has_seat_update = true;
    m_last_seat_update = stamp;

    // Clear old occupants first, so seat swaps do not depend on iteration order.
    for (s16 seat = DriverSeat; seat < s16(m_passenger_seats.size()); ++seat)
    {
        CActor* actor = SeatOccupant(seat);
        if (actor && actor->ID() != seats[seat + 1])
            ApplyReportedSeat(ExitSeat, actor);
    }
    for (s16 seat = DriverSeat; seat < s16(m_passenger_seats.size()); ++seat)
    {
        const ALife::_OBJECT_ID id = seats[seat + 1];
        if (id != ALife::INVALID_OBJECT_ID)
        {
            CObject* object = Level().Objects.net_Find(id);
            if (CActor* actor = object ? object->cast_actor() : nullptr)
                ApplyReportedSeat(u8(seat + 1), actor);
        }
    }
}

void CCar::SyncServerRuntimeState()
{
    PROF_EVENT("Car.SyncServerRuntimeState");
    if (!IsGameTypeSingle() || Level().Server == nullptr)
        return;

    if (CSE_Abstract* DC = Level().Server->ID_to_entity(ID()))
    {
        if (CSE_ALifeCar* Secar = smart_cast<CSE_ALifeCar*>(DC))
        {
            Secar->Engine = b_engine_on ? 1 : 0;
            Secar->Light = m_lights.IsOn() ? 1 : 0;
            Secar->Exploded = b_exploded ? 1 : 0;
            const bool ExplosionPending = m_zero_health_explosion_timer && CDelayedActionFuse::isActive();
            Secar->ExplosionPending = ExplosionPending ? 1 : 0;
            Secar->ExplosionTime = ExplosionPending ? CDelayedActionFuse::Time() : 0.f;
        }
    }
}
