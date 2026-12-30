#ifndef  PHNETSTATE_H
#define  PHNETSTATE_H

#include "../xrCore/Save/SaveObject.h"
#include "../xrEngine/VisMask.h"

class NET_Packet;

struct SPHNetState
{
    Fvector linear_vel = {};
    Fvector angular_vel = {};
    Fvector force = {};
    Fvector torque = {};
    Fvector position = {};
    Fvector previous_position = {};

    union
    {
        Fquaternion quaternion = {};
        struct
        {
            Fvector accel;
            float max_velocity;
        } Motion;
    };

    Fquaternion previous_quaternion = {};

    bool enabled = false;

    enum ItemFlags : u8
    {
        inventory_item_state_enabled = 1 << 0,
        inventory_item_angular_null = 1 << 1,
        inventory_item_linear_null = 1 << 2
    };
    union mask_num_items
    {
        struct
        {
            u8 num_items : 5;
            u8 mask : 3;
        };
        u8 common;
    };

    mask_num_items update_mask(u16 count) const;
    void net_Export(NET_Packet& P, u8 mask) const;
    void net_Import(NET_Packet& P, u8 mask, u16 version);
    void net_Export(NET_Packet& P);
    void net_Import(NET_Packet& P);
    void net_Import(IReader& P);
    void net_Save(NET_Packet& P);
    void net_Load(NET_Packet& P);
    void net_Load(IReader& P);
    void net_Save(NET_Packet& P, const Fvector& min, const Fvector& max);
    void net_Load(NET_Packet& P, const Fvector& min, const Fvector& max);
    void net_Load(IReader& P, const Fvector& min, const Fvector& max);
    void net_Serialize(ISaveObject& Object);
    void net_Serialize(ISaveObject& Object, const Fvector& min, const Fvector& max);
private:

    template<typename src>
    void read(src& P);
    template<typename src>
    void read(src& P, const Fvector& min, const Fvector& max);
};

using PHNETSTATE_VECTOR = xr_vector<SPHNetState>;
using PHNETSTATE_I = PHNETSTATE_VECTOR::iterator;

struct SPHBonesData
{
    VisMask bones_mask;
    u16 root_bone;
    PHNETSTATE_VECTOR bones;
    Fvector m_min;
    Fvector m_max;
public:
    SPHBonesData() ;
    void net_Save(NET_Packet& P);
    void net_Load(NET_Packet& P);
    void net_Load(IReader& P);
    void net_Serialize(ISaveObject& Object);
    void set_min_max(const Fvector& _min, const Fvector& _max);
    const Fvector& get_min() const {return m_min;}
    const Fvector& get_max() const {return m_max;}
private:
    void PerElemAction(ISaveObject& Object, SPHNetState& Elem) { Elem.net_Serialize(Object, get_min(), get_max()); }
};
#endif