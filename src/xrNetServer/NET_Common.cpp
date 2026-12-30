
#include "stdafx.h"
#include "NET_Common.h"

//------------------------------------------------------------------------------

#pragma pack( push )
#pragma pack( 1 )
struct MultipacketHeader
{
    u8 tag;
    u32 unpacked_size;
};
#pragma pack( pop )

//------------------------------------------------------------------------------

static NET_Compressor Compressor;
static constexpr u32 MaxFramedPacketSize = NET_PacketSizeLimit - sizeof(MultipacketHeader) - sizeof(u32) - sizeof(u8);

XRNETSERVER_API int psNET_GuaranteedPacketMode = NET_GUARANTEEDPACKET_DEFAULT;

MultipacketSender::MultipacketSender()
{
}

void MultipacketSender::SendPacket(const void* packet_data, u32 packet_sz, u32 flags, u32 timeout)
{
    if (!packet_data || !packet_sz || packet_sz > NET_PacketSizeLimit)
        return;

    xrCriticalSectionGuard guard(_buf_cs);
    Buffer* buf = &_buf;

    switch (psNET_GuaranteedPacketMode)
    {
        case NET_GUARANTEEDPACKET_IGNORE :
        {
            flags &= ~NET_SEND_RELIABLE;
        } break;

        case NET_GUARANTEEDPACKET_SEPARATE :
        {
            if (flags & NET_SEND_RELIABLE)
                buf = &_gbuf;
        } break;
    }

    if (packet_sz > MaxFramedPacketSize)
    {
        _FlushSendBuffer(timeout, buf);
        _SendTo_LL(packet_data, packet_sz, flags, timeout);
        return;
    }

    const u32 old_flags = buf->last_flags & ~NET_SEND_NO_NAGLE;
    const u32 new_flags = flags & ~NET_SEND_NO_NAGLE;
    const bool immediate = (flags & NET_SEND_NO_NAGLE) != 0;

    if (buf->buffer.w_tell() + packet_sz + sizeof(u32) >= NET_PacketBatchSize ||
        old_flags != new_flags || immediate)
        _FlushSendBuffer(timeout, buf);

    buf->buffer.w_u32(packet_sz);
    buf->buffer.w(packet_data, packet_sz);
    buf->last_flags = flags;

    if (buf->buffer.w_tell() >= NET_PacketBatchSize || immediate)
        _FlushSendBuffer(timeout, buf);
}

//------------------------------------------------------------------------------

void MultipacketSender::FlushSendBuffer(u32 timeout)
{
    xrCriticalSectionGuard guard(_buf_cs);
    _FlushSendBuffer(timeout, &_buf);
    _FlushSendBuffer(timeout, &_gbuf);
}

void MultipacketSender::_FlushSendBuffer(u32 timeout, Buffer* buf)
{
    const u32 unpacked_size = buf->buffer.w_tell();
    if (!unpacked_size)
        return;

    const u32 capacity = Compressor.compressed_size(unpacked_size);
    NET_Packet_byte_vector packet_data;
    packet_data.resize(sizeof(MultipacketHeader) + capacity);
    auto* header = reinterpret_cast<MultipacketHeader*>(packet_data.data());
    const u32 comp_sz = Compressor.Compress(packet_data.data() + sizeof(MultipacketHeader), capacity,
        buf->buffer.B.data.data(), unpacked_size);

    header->tag = NET_TAG_MERGED;
    header->unpacked_size = unpacked_size;

#if NET_LOG_PACKETS
    Msg("#send %smulti-packet %u    flags= %08X",
        (buf->last_flags & NET_SEND_NO_NAGLE) ? "IMMEDIATE " : "", unpacked_size, buf->last_flags);
#endif

    if (strstr(Core.Params, "-dump_traffic"))
    {
        static bool first_time = true;
        FILE* dump = fopen("raw-out-traffic.bins", first_time ? "wb" : "ab");
        if (dump)
        {
            if (first_time)
            {
                fwrite("BIN4", 4, 1, dump);
                first_time = false;
            }

            fwrite(&unpacked_size, sizeof(unpacked_size), 1, dump);
            fwrite(buf->buffer.B.data.data(), unpacked_size, 1, dump);
            fclose(dump);
        }
    }

    R_ASSERT(comp_sz + sizeof(MultipacketHeader) <= NET_PacketSizeLimit);
    _SendTo_LL(packet_data.data(), comp_sz + sizeof(MultipacketHeader), buf->last_flags, timeout);
    buf->buffer.B.data.clear();
}

void MultipacketReciever::RecievePacket(const void* packet_data, u32 packet_sz, u32 param)
{
    if (!packet_data || packet_sz < sizeof(u16) || packet_sz > NET_PacketSizeLimit)
        return;

    const u8 tag = *static_cast<const u8*>(packet_data);
    if (tag != NET_TAG_MERGED && tag != NET_TAG_NONMERGED)
    {
        // Raw messages are used only when the framing overhead would exceed the limit.
        if (packet_sz > MaxFramedPacketSize)
            _Recieve(packet_data, packet_sz, param);
        return;
    }

    if (packet_sz <= sizeof(MultipacketHeader))
        return;

    const auto* header = static_cast<const MultipacketHeader*>(packet_data);
    if (header->unpacked_size < sizeof(u16) || header->unpacked_size > NET_PacketSizeLimit)
        return;

    NET_Packet_byte_vector data;
    data.resize(header->unpacked_size);
    const u32 unpacked_size = Compressor.Decompress(data.data(), header->unpacked_size,
        (u8*)packet_data + sizeof(MultipacketHeader), packet_sz - sizeof(MultipacketHeader));

    if (unpacked_size != header->unpacked_size)
    {
        Msg("! Malformed net packet dropped: size %u, unpacked %u, expected %u", packet_sz, unpacked_size, header->unpacked_size);
        return;
    }

#if NET_LOG_PACKETS
    Msg("#receive multi-packet %u", packet_sz);
#endif

    if (strstr(Core.Params, "-dump_traffic"))
    {
        static bool first_time = true;
        FILE* dump = fopen("raw-in-traffic.bins", first_time ? "wb" : "ab");
        if (dump)
        {
            if (first_time)
            {
                fwrite("BIN4", 4, 1, dump);
                first_time = false;
            }
            fwrite(&unpacked_size, sizeof(unpacked_size), 1, dump);
            fwrite(data.data(), unpacked_size, 1, dump);
            fclose(dump);
        }
    }

    if (tag == NET_TAG_NONMERGED)
    {
        _Recieve(data.data(), unpacked_size, param);
        return;
    }

    u32 processed_sz = 0;
    while (processed_sz < unpacked_size)
    {
        u32 size;
        if (unpacked_size - processed_sz < sizeof(size))
            return;

        CopyMemory(&size, data.data() + processed_sz, sizeof(size));
        processed_sz += sizeof(size);
        if (size < sizeof(u16) || size > unpacked_size - processed_sz)
        {
            Msg("! Malformed net packet dropped: sub-packet size %u", size);
            return;
        }

#if NET_LOG_PACKETS
        Msg("  packet %u", size);
#endif

        _Recieve(data.data() + processed_sz, size, param);
        processed_sz += size;
    }
}

void XRNETSERVER_API DumpNetCompressorStats(bool brief)
{
    Compressor.DumpStats(brief);
}
