// oga_zlib_compat.h -- uncompress2() for Android below API 28.
//
// PPSSPP v2.0's Core/Util/PSARUnpack.cpp calls zlib's uncompress2(), which
// Bionic's libz only exports (and the NDK's zlib.h only declares) from
// API 28. This app's minSdk is 24, so the call does not compile. The
// overlay force-includes this header into that one TU (see the
// set_source_files_properties block android-apply-overlay.sh generates).
//
// The body is zlib's own uncompr.c uncompress2() (zlib licence), renamed
// so it never collides with libz's export on newer devices, and mapped
// to the upstream name with a macro for this TU only.
#pragma once
#include <zlib.h>

#if defined(__ANDROID__) && defined(__ANDROID_API__) && __ANDROID_API__ < 28
static inline int oga_uncompress2(Bytef *dest, uLongf *destLen,
                                  const Bytef *source, uLong *sourceLen) {
    z_stream stream;
    int err;
    const uInt max = (uInt)-1;
    uLong len, left;
    Byte buf[1];  // for detection of incomplete stream when *destLen == 0

    len = *sourceLen;
    if (*destLen) {
        left = *destLen;
        *destLen = 0;
    } else {
        left = 1;
        dest = buf;
    }

    stream.next_in = (z_const Bytef *)source;
    stream.avail_in = 0;
    stream.zalloc = (alloc_func)0;
    stream.zfree = (free_func)0;
    stream.opaque = (voidpf)0;

    err = inflateInit(&stream);
    if (err != Z_OK) return err;

    stream.next_out = dest;
    stream.avail_out = 0;

    do {
        if (stream.avail_out == 0) {
            stream.avail_out = left > (uLong)max ? max : (uInt)left;
            left -= stream.avail_out;
        }
        if (stream.avail_in == 0) {
            stream.avail_in = len > (uLong)max ? max : (uInt)len;
            len -= stream.avail_in;
        }
        err = inflate(&stream, Z_NO_FLUSH);
    } while (err == Z_OK);

    *sourceLen -= len + stream.avail_in;
    if (dest != buf)
        *destLen = stream.total_out;
    else if (stream.total_out && err == Z_BUF_ERROR)
        left = 1;

    inflateEnd(&stream);
    return err == Z_STREAM_END ? Z_OK :
           err == Z_NEED_DICT ? Z_DATA_ERROR :
           err == Z_BUF_ERROR && left + stream.avail_out ? Z_DATA_ERROR :
           err;
}
#define uncompress2 oga_uncompress2
#endif
