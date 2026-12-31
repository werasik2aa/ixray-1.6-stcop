#include "stdafx.h"

#include "net_utils.h"
#include <cstdio>
#include <string_view>

// ---NET_Packet
// reading
void NET_Packet::read_start() { r_pos = 0; INI_W(move_begin());}

u32 NET_Packet::r_begin(u16& type) // returns time of receiving
{
    r_pos = 0;
    if (!inistream)
        r_u16(type);
    else
        inistream->r_u16(type);

    return timeReceive;
}

NET_Packet_byte_vector_pool::~NET_Packet_byte_vector_pool()
{
    for (auto& bucket : buffers)
        while (!bucket.empty())
        {
            xr_free(bucket.front());
            bucket.pop();
        }
}

NET_Packet_byte_vector_pool& NET_Packet_byte_vector_pool::GetInstance()
{
    static NET_Packet_byte_vector_pool instance;
    return instance;
}

void NET_Packet_byte_vector_pool::Allocate(BYTE*& Target, size_t& GivenSize, size_t DesiredSize)
{
    if (Target)
        Deallocate(Target, GivenSize);

    GivenSize = CalculateSize(DesiredSize);
    if (GivenSize <= MaxCachedSize)
    {
        xrCriticalSectionGuard guard(mutex);
        auto& bucket = buffers[CacheClass(GivenSize)];
        if (!bucket.empty())
        {
            Target = bucket.front();
            bucket.pop();
            return;
        }
    }
    Target = xr_alloc<BYTE>(GivenSize);
}

void NET_Packet_byte_vector_pool::Deallocate(BYTE*& Target, size_t& BufferSize)
{
    if (!Target)
        return;

    if (BufferSize <= MaxCachedSize)
    {
        std::memset(Target, 0, BufferSize);
        xrCriticalSectionGuard guard(mutex);
        auto& bucket = buffers[CacheClass(BufferSize)];
        if (bucket.size() < MaxCachedBuffers)
        {
            bucket.push(Target);
            Target = nullptr;
        }
    }
    xr_free(Target);
    BufferSize = 0;
}

NET_Packet_byte_vector::~NET_Packet_byte_vector()
{
    if (Buff)
    {
        NET_Packet_byte_vector_pool::GetInstance().Deallocate(Buff, BuffSize);
    }
}

NET_Packet_byte_vector::NET_Packet_byte_vector(const NET_Packet_byte_vector& other)
{
    if (other.UsedSize)
    {
        reserve(other.UsedSize);
        std::memcpy(Buff, other.Buff, other.UsedSize);
        UsedSize = other.UsedSize;
    }
}

NET_Packet_byte_vector& NET_Packet_byte_vector::operator=(const NET_Packet_byte_vector& other)
{
    if (this == &other)
        return *this;

    reserve(other.UsedSize);
    if (other.UsedSize)
        std::memcpy(Buff, other.Buff, other.UsedSize);
    UsedSize = other.UsedSize;
    return *this;
}

NET_Packet_byte_vector::NET_Packet_byte_vector(NET_Packet_byte_vector&& other) noexcept
{
    Buff = other.Buff;
    BuffSize = other.BuffSize;
    UsedSize = other.UsedSize;
    other.Buff = nullptr;
    other.BuffSize = 0;
    other.UsedSize = 0;
}

NET_Packet_byte_vector& NET_Packet_byte_vector::operator=(NET_Packet_byte_vector&& other) noexcept
{
    if (this == &other)
        return *this;
    if (Buff)
    {
        NET_Packet_byte_vector_pool::GetInstance().Deallocate(Buff, BuffSize);
    }
    Buff = other.Buff;
    BuffSize = other.BuffSize;
    UsedSize = other.UsedSize;
    other.Buff = nullptr;
    other.BuffSize = 0;
    other.UsedSize = 0;
    return *this;
}

void NET_Packet_byte_vector::reserve(size_t size)
{
    if (size <= BuffSize)
        return;

    R_ASSERT(size <= u32(-1));
    const size_t capacity = size_t(std::min<u64>(u32(-1), std::max<u64>(size, u64(BuffSize) * 2)));
    if (BuffSize > NET_Packet_byte_vector_pool::MaxCachedSize)
    {
        Buff = static_cast<BYTE*>(xr_realloc(Buff, capacity));
        BuffSize = capacity;
        return;
    }

    BYTE* newBuffer = nullptr;
    size_t newCapacity = 0;
    NET_Packet_byte_vector_pool::GetInstance().Allocate(newBuffer, newCapacity, capacity);
    if (Buff)
    {
        if (UsedSize)
            std::memcpy(newBuffer, Buff, UsedSize);
        NET_Packet_byte_vector_pool::GetInstance().Deallocate(Buff, BuffSize);
    }
    Buff = newBuffer;
    BuffSize = newCapacity;
}

void NET_Packet_byte_vector::resize(size_t size)
{
    reserve(size);
    UsedSize = size;
}

void NET_Packet::w_seek(u32 pos, const void* p, u32 count)
{
    R_ASSERT(p && count && pos <= B.data.size() && count <= B.data.size() - pos);
    CopyMemory(B.data.data() + pos,p,count);
//.	INI_ASSERT		(w_seek)
}

void NET_Packet::r_seek(u32 pos)
{
    INI_ASSERT(r_seek)
    // Seeking to the end is valid: scripts rewind empty packets with r_seek(0).
    R_ASSERT(pos <= r_end());
    r_pos = pos;
}

u32 NET_Packet::r_tell()
{
    INI_ASSERT(r_tell)
    return r_pos;
}

bool NET_Packet::r_eof()
{
    INI_ASSERT(r_eof)
    return r_pos >= r_end();
}

u32 NET_Packet::r_elapsed()
{
    INI_ASSERT(r_elapsed)
    return r_pos <= r_end() ? r_end() - r_pos : 0;
}

void NET_Packet::r_advance(u32 size)
{
    INI_ASSERT(r_advance)
    R_ASSERT(r_pos <= r_end() && size <= r_end() - r_pos);
    r_pos += size;
}

// reading - utilities
void NET_Packet::r_vec3(Fvector& A)
{
    if (!inistream)
        r(&A,sizeof(Fvector));
    else
        inistream->r_vec3(A);
} // vec3

void NET_Packet::r_vec4(Fvector4& A)
{
    if (!inistream)
        r(&A,sizeof(Fvector4));
    else
        inistream->r_vec4(A);
} // vec4

void NET_Packet::r_float(float& A)
{
    if (!inistream)
        r(&A,sizeof(float));
    else
        inistream->r_float(A);
} // float

void NET_Packet::r_u64(u64& A)
{
    if (!inistream)
        r(&A,sizeof(u64));
    else
        inistream->r_u64(A);
} // qword (8b)

void NET_Packet::r_s64(s64& A)
{
    if (!inistream)
        r(&A,sizeof(s64));
    else
        inistream->r_s64(A);
} // qword (8b)

void NET_Packet::r_u32(u32& A)
{
    if (!inistream)
        r(&A,sizeof(u32));
    else
        inistream->r_u32(A);
} // dword (4b)

void NET_Packet::r_s32(s32& A)
{
    if (!inistream)
        r(&A,sizeof(s32));
    else
        inistream->r_s32(A);
} // dword (4b)

void NET_Packet::r_u16(u16& A)
{
    if (!inistream)
        r(&A,sizeof(u16));
    else
        inistream->r_u16(A);
} // word (2b)

void NET_Packet::r_s16(s16& A)
{
    if (!inistream)
        r(&A,sizeof(s16));
    else
        inistream->r_s16(A);
} // word (2b)

void NET_Packet::r_u8(u8& A)
{
    if (!inistream)
        r(&A,sizeof(u8));
    else
        inistream->r_u8(A);
} // byte (1b)

void NET_Packet::r_s8(s8& A)
{
    if (!inistream)
        r(&A,sizeof(s8));
    else
        inistream->r_s8(A);
} // byte (1b)

// IReader compatibility
Fvector NET_Packet::r_vec3()
{
    Fvector A;
    r_vec3(A);
    return (A);
}

Fvector4 NET_Packet::r_vec4()
{
    Fvector4 A;
    r_vec4(A);
    return (A);
}

float NET_Packet::r_float_q8(float min,float max)
{
    float A;
    r_float_q8(A,min,max);
    return A;
}

float NET_Packet::r_float_q16(float min, float max)
{
    float A;
    r_float_q16(A,min,max);
    return A;
}

float NET_Packet::r_float()
{
    float A;
    r_float(A);
    return (A);
} // float

u64 NET_Packet::r_u64()
{
    u64 A;
    r_u64(A);
    return (A);
} // qword (8b)

s64 NET_Packet::r_s64()
{
    s64 A;
    r_s64(A);
    return (A);
} // qword (8b)

u32 NET_Packet::r_u32()
{
    u32 A;
    r_u32(A);
    return (A);
} // dword (4b)

s32 NET_Packet::r_s32()
{
    s32 A;
    r_s32(A);
    return (A);
} // dword (4b)

u16 NET_Packet::r_u16()
{
    u16 A;
    r_u16(A);
    return (A);
} // word (2b)

s16 NET_Packet::r_s16()
{
    s16 A;
    r_s16(A);
    return (A);
} // word (2b)

u8 NET_Packet::r_u8()
{
    u8 A;
    r_u8(A);
    return (A);
} // byte (1b)

s8 NET_Packet::r_s8()
{
    s8 A;
    r_s8(A);
    return (A);
}

ALife::_OBJECT_ID NET_Packet::r_object_id()
{
    return r_u32();
}

void NET_Packet::r_object_id(ALife::_OBJECT_ID& id)
{
    r_u32(id);
}

void NET_Packet::r_float_q16(float& A, float min, float max)
{
    u16 val;
    r_u16(val);
    A = (float(val)*(max-min))/65535.f + min; // floating-point-error possible
    VERIFY((A >= min-EPS_S) && (A <= max+EPS_S));
}

void NET_Packet::r_float_q8(float& A, float min, float max)
{
    u8 val;
    r_u8(val);
    A = (float(val)/255.0001f) *(max-min) + min; // floating-point-error possible
    VERIFY((A >= min) && (A <= max));
}

void NET_Packet::r_angle16(float& A)
{
    r_float_q16(A,0,PI_MUL_2);
}

void NET_Packet::r_angle8(float& A)
{
    r_float_q8(A,0,PI_MUL_2);
}

void NET_Packet::r_dir(Fvector& A)
{
    u16 t;
    r_u16(t);
    pvDecompress(A,t);
}

void NET_Packet::r_sdir(Fvector& A)
{
    u16 t;
    float s;
    r_u16(t);
    r_float(s);
    pvDecompress(A,t);
    A.mul(s);
}

u32 NET_Packet::r_stringZ_size()
{
    const u32 remaining = r_elapsed();
    if (remaining)
    {
        const auto* data = B.data.data() + r_pos;
        const auto* end = static_cast<const BYTE*>(memchr(data, 0, remaining));
        if (end)
            return u32(end - data) + 1;
    }

    // A malformed object string must not consume the next object's chunk.
    r_pos = r_end();
    return 0;
}

void NET_Packet::r_stringZ(LPSTR S)
{
    if (!inistream)
    {
        const u32 size = r_stringZ_size();
        if (size)
            r(S, size);
        else
            S[0] = 0;
    }
    else
        inistream->r_string(S, 4096);
}

void NET_Packet::r_stringZ(xr_string& dest)
{
    if (!inistream)
    {
        const u32 size = r_stringZ_size();
        if (!size)
        {
            dest.clear();
            return;
        }
        dest = reinterpret_cast<const char*>(B.data.data() + r_pos);
        r_advance(size);
    }
    else
    {
        string4096 buff;
        inistream->r_string(buff, sizeof(buff));
        dest = buff;
    }
}

void NET_Packet::r_stringZ(shared_str& dest)
{
    if (!inistream)
    {
        const u32 size = r_stringZ_size();
        if (!size)
        {
            dest = "";
            return;
        }
        dest = reinterpret_cast<const char*>(B.data.data() + r_pos);
        r_advance(size);
    }
    else
    {
        string4096 buff;
        inistream->r_string(buff, sizeof(buff));
        dest = buff;
    }
}

void NET_Packet::skip_stringZ()
{
    if (!inistream)
    {
        const u32 size = r_stringZ_size();
        if (size)
            r_advance(size);
    }
    else
        inistream->skip_stringZ();
}

void NET_Packet::r_matrix(Fmatrix& M)
{
    r_vec3(M.i); M._14_ = 0;
    r_vec3(M.j); M._24_ = 0;
    r_vec3(M.k); M._34_ = 0;
    r_vec3(M.c); M._44_ = 1;
}

void NET_Packet::r_clientID(ClientID& C)
{
    u32 tmp;
    r_u32(tmp);
    C.set(tmp);
}

void NET_Packet::r_stringZ_s(LPSTR string, u32 const size)
{
    if (inistream)
    {
        inistream->r_string(string, size);
        return;
    }

    const u32 length = r_stringZ_size();
    if (!length)
    {
        if (size)
            string[0] = 0;
        return;
    }

    R_ASSERT2(length <= size, "buffer overrun");
    r(string, length);
}
// A stable engine-specific identifier, not the raw OS machine ID or an authentication token.
u64 xr_get_machine_guid()
{
    char machine_id[64] = {};
#if defined(_WIN32)
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
        return 0;
    DWORD size = sizeof(machine_id);
    const LSTATUS result = RegGetValueA(key, nullptr, "MachineGuid", RRF_RT_REG_SZ, nullptr, machine_id, &size);
    RegCloseKey(key);
    if (result != ERROR_SUCCESS)
        return 0;
#elif defined(__linux__)
    FILE* file = fopen("/etc/machine-id", "r");
    if (!file)
        file = fopen("/var/lib/dbus/machine-id", "r");
    if (!file)
        return 0;
    const bool read = fgets(machine_id, sizeof(machine_id), file) != nullptr;
    fclose(file);
    if (!read)
        return 0;
#else
    return 0;
#endif

    u64 hash = 14695981039346656037ull;
    for (const char c : std::string_view("ixray-lan-player-v1"))
        hash = (hash ^ u8(c)) * 1099511628211ull;

    u32 digits = 0;
    bool nonzero = false;
    for (char c : machine_id)
    {
        if (!c || c == '\r' || c == '\n')
            break;
        if (c == '-')
            continue;
        if (c >= 'A' && c <= 'F')
            c += 'a' - 'A';
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f'))
            return 0;
        ++digits;
        nonzero |= c != '0';
        hash = (hash ^ u8(c)) * 1099511628211ull;
    }
    if (digits != 32 || !nonzero)
        return 0;
    return hash;
}
