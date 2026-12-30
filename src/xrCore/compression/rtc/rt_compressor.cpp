#include "stdafx.h"

#include "lzo/lzo1x.h"


#define HEAP_ALLOC(var,size) \
	lzo_align_t __LZO_MMODEL var [ ((size) + (sizeof(lzo_align_t) - 1)) / sizeof(lzo_align_t) ]

__declspec(thread) HEAP_ALLOC(rtc_wrkmem,LZO1X_1_MEM_COMPRESS);


void	rtc_initialize	()
{
	VERIFY			(lzo_init()==LZO_E_OK);
}

u32		rtc_csize		(u32 in)
{
	VERIFY			(in);
	return			in + in/64 + 16 + 3;
}

size_t rtc_compress(void *dst, u32 dst_len, const void* src, u32 src_len)
{
	lzo_uint out_size = dst_len;
	int r = lzo1x_1_compress	( 
		(const lzo_byte *) src, (lzo_uint)	src_len, 
		(lzo_byte*) dst, &out_size,
		rtc_wrkmem);
	VERIFY	(r==LZO_E_OK);
	return	out_size;
}

size_t rtc_decompress(void* dst, u32 dst_len, const void* src, u32 src_len) {
	lzo_uint out_size = dst_len;
	int r = lzo1x_decompress	( 
		(const lzo_byte *) src, (lzo_uint)	src_len,
		(lzo_byte*) dst, &out_size,
		rtc_wrkmem);
	VERIFY	(r==LZO_E_OK);
	return	out_size;
}

u32 rtc_compress_safe(void* dst, u32 dst_len, const void* src, u32 src_len)
{
    if (!dst || !src || !src_len || dst_len < size_t(src_len) + src_len / 16 + 64 + 3)
        return 0;

    lzo_uint out_size = dst_len;
    const int result = lzo1x_1_compress(
        static_cast<const lzo_byte*>(src), src_len, static_cast<lzo_byte*>(dst), &out_size, rtc_wrkmem);
    return result == LZO_E_OK && out_size <= dst_len ? u32(out_size) : 0;
}

u32 rtc_decompress_safe(void* dst, u32 dst_len, const void* src, u32 src_len)
{
    if (!dst || !src || !dst_len || !src_len)
        return 0;

    lzo_uint out_size = dst_len;
    const int result = lzo1x_decompress_safe(
        static_cast<const lzo_byte*>(src), src_len, static_cast<lzo_byte*>(dst), &out_size, rtc_wrkmem);
    return result == LZO_E_OK && out_size <= dst_len ? u32(out_size) : 0;
}
