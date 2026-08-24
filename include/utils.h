#ifndef __UTILS_H__
#define __UTILS_H__

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define U16B(x)			(x)
#define U32B(x)			(x)
#define U64B(x)			(x)
#define U16L(x)			__builtin_bswap16(x)
#define U32L(x)			__builtin_bswap32(x)
#define U64L(x)			__builtin_bswap64(x)
#else
#define U16B(x)			__builtin_bswap16(x)
#define U32B(x)			__builtin_bswap32(x)
#define U64B(x)			__builtin_bswap64(x)
#define U16L(x)			(x)
#define U32L(x)			(x)
#define U64L(x)			(x)
#endif

#endif
