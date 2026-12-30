#include "StdAfx.h"
#include "Level.h"
#include "xrMessages.h"
#include "../xrCore/compression/rtc/rt_compressor.h"

bool g_sv_packet_compression = true;
constexpr u8 NET_PACKET_CODEC_LZO = 2;

void CLevel::CompressPacket(NET_Packet& P)
{
    const u32 size = P.w_tell();
    const u32 header = sizeof(u16) + sizeof(u8) + sizeof(u32);
    if (!g_sv_packet_compression || size <= header || size >= NET_PacketSizeLimit)
        return;

    NET_Packet compressed;
    compressed.w_begin(M_COMPRESSED_PACKET);
    compressed.w_u8(NET_PACKET_CODEC_LZO);
    compressed.w_u32(size);

    const u32 capacity = size + size / 16 + 64 + 3;
    compressed.B.data.reserve(header + capacity);
    Device.Statistic->netServerCompressor.Begin();
    const u32 written = rtc_compress_safe(compressed.B.data.data() + header, capacity, P.B.data.data(), size);
    Device.Statistic->netServerCompressor.End();

    if (!written || header + written >= size)
        return;

    compressed.B.data.resize(header + written);
    std::swap(P.B.data, compressed.B.data);
    P.r_pos = 0;
}

bool CLevel::DecompressPacket(NET_Packet& P)
{
    if (P.r_elapsed() <= sizeof(u8) + sizeof(u32))
        return false;

    const u8 codec = P.r_u8();
    const u32 size = P.r_u32();
    if (codec != NET_PACKET_CODEC_LZO || size < sizeof(u16) || size >= NET_PacketSizeLimit)
        return false;

    NET_Packet decoded;
    decoded.B.data.reserve(size);
    Device.Statistic->netClientCompressor.Begin();
    const u32 written = rtc_decompress_safe(decoded.B.data.data(), size, P.B.data.data() + P.r_tell(), P.r_elapsed());
    Device.Statistic->netClientCompressor.End();
    if (written != size)
        return false;

    decoded.B.data.resize(size);
    std::swap(P.B.data, decoded.B.data);
    P.r_pos = 0;
    return true;
}
