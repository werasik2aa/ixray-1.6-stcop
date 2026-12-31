#pragma once

#include "xrMessages.h"
#include "xrServer_Objects.h"

extern int g_dwEventDelay;

class NET_Event
{
public:
    u16 pktype;
    u32 timestamp = 0;
    u16 type = 0;
    ALife::_OBJECT_ID destination = ALife::INVALID_OBJECT_ID;
    xr_vector<u8> data;
    xr_unique_ptr<CSE_Abstract> spawn;
    xr_vector<shared_str> spawn_visuals;
public:
    bool import(NET_Packet& P);
    void _export(NET_Packet& P)
    {
        u16 ID_ = M_EVENT;
        P.w_begin(ID_);
        P.w_u32(timestamp);
        P.w_u16(type);
        P.w_object_id(destination);
        if (data.size()) P.w(&*data.begin(),(u32)data.size());
    }
    void implication(NET_Packet& P) const
    {
        P.B.data.resize(data.size());
        CopyMemory(P.B.data.data(), data.data(), data.size());
        P.r_pos = 0;
    }
};

IC bool operator < (const NET_Event& A, const NET_Event& B) { return A.timestamp<B.timestamp; }



class NET_Queue_Event
{
public:
    xr_deque<NET_Event> queue;
public:
    IC void insert(NET_Packet& P)
    {
        NET_Event E;
        if (E.import(P))
            queue.push_back(std::move(E));
        else
            Msg("! Invalid network event [%u]", E.pktype);
    }
    IC bool available() const
    {
        return !queue.empty();
    }
    IC const NET_Event& front() const
    {
        return queue.front();
    }
    IC NET_Event get()
    {
        NET_Event event = std::move(queue.front());
        queue.pop_front();
        return event;
    }
};
