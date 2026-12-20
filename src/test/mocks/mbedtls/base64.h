//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstddef>
#include <cstdint>

#define MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL -0x002A
#define MBEDTLS_ERR_BASE64_INVALID_CHARACTER -0x002C

inline int mbedtls_base64_encode(unsigned char* dst, size_t dlen, size_t* olen, const unsigned char* src, size_t slen) {
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    if (slen == 0) {
        *olen = 0;
        return 0;
    }

    const size_t needed = (slen + 2) / 3 * 4;
    if (dlen < needed + 1) { // room for the terminating NUL, like mbedTLS
        *olen = needed + 1;
        return MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL;
    }

    unsigned char* p = dst;
    size_t i         = 0;
    for (; i + 2 < slen; i += 3) {
        const uint32_t v = (uint32_t(src[i]) << 16) | (uint32_t(src[i + 1]) << 8) | src[i + 2];
        *p++             = table[(v >> 18) & 63];
        *p++             = table[(v >> 12) & 63];
        *p++             = table[(v >> 6) & 63];
        *p++             = table[v & 63];
    }
    if (i < slen) {
        uint32_t v = uint32_t(src[i]) << 16;
        if (i + 1 < slen)
            v |= uint32_t(src[i + 1]) << 8;
        *p++ = table[(v >> 18) & 63];
        *p++ = table[(v >> 12) & 63];
        *p++ = (i + 1 < slen) ? table[(v >> 6) & 63] : '=';
        *p++ = '=';
    }
    *p    = '\0';
    *olen = static_cast<size_t>(p - dst);
    return 0;
}

inline int mbedtls_base64_decode(unsigned char* dst, size_t dlen, size_t* olen, const unsigned char* src, size_t slen) {
    auto value = [](unsigned char c) -> int {
        if (c >= 'A' && c <= 'Z')
            return c - 'A';
        if (c >= 'a' && c <= 'z')
            return c - 'a' + 26;
        if (c >= '0' && c <= '9')
            return c - '0' + 52;
        if (c == '+')
            return 62;
        if (c == '/')
            return 63;
        return -1;
    };

    size_t out   = 0;
    uint32_t acc = 0;
    int bits     = 0;
    for (size_t i = 0; i < slen; ++i) {
        if (src[i] == '=')
            break;
        const int v = value(src[i]);
        if (v < 0)
            return MBEDTLS_ERR_BASE64_INVALID_CHARACTER;
        acc = (acc << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (out >= dlen) {
                *olen = out + 1;
                return MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL;
            }
            dst[out++] = static_cast<unsigned char>((acc >> bits) & 0xFF);
        }
    }
    *olen = out;
    return 0;
}
