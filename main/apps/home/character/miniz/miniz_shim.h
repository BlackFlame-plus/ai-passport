#pragma once
/* Inflate-only shim for the vendored miniz 3.0.2 tinfl sources. */
#define MINIZ_EXPORT
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ZLIB_APIS
/* Keep loads aligned. Host tests run under UBSan, and the ESP32-C3 path matches. */
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 0

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#define MINIZ_LITTLE_ENDIAN 1
#else
#define MINIZ_LITTLE_ENDIAN 0
#endif

#if defined(__LP64__) || defined(_WIN64)
#define MINIZ_HAS_64BIT_REGISTERS 1
#else
#define MINIZ_HAS_64BIT_REGISTERS 0
#endif

typedef unsigned long mz_ulong;

#include "miniz_common.h"
#include "miniz_tinfl.h"
