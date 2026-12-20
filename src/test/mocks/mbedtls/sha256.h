//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

struct mbedtls_sha256_context {
        uint8_t state[32];
        size_t pos;
};

inline void mbedtls_sha256_init(mbedtls_sha256_context* ctx) {
    memset(ctx->state, 0, sizeof(ctx->state));
    ctx->pos = 0;
}

inline void mbedtls_sha256_free(mbedtls_sha256_context*) {}

inline int mbedtls_sha256_starts(mbedtls_sha256_context* ctx, int) {
    for (size_t i = 0; i < 32; ++i) {
        ctx->state[i] = static_cast<uint8_t>(0x5A + i * 17);
    }
    ctx->pos = 0;
    return 0;
}

inline int mbedtls_sha256_update(mbedtls_sha256_context* ctx, const unsigned char* input, size_t ilen) {
    for (size_t i = 0; i < ilen; ++i) {
        size_t idx = (ctx->pos + i) % 32;
        ctx->state[idx] ^= input[i];
        ctx->state[(idx + 7) % 32] = static_cast<uint8_t>(ctx->state[(idx + 7) % 32] + input[i] + idx);
    }
    ctx->pos = (ctx->pos + ilen) % 32;
    return 0;
}

inline int mbedtls_sha256_finish(mbedtls_sha256_context* ctx, unsigned char output[32]) {
    memcpy(output, ctx->state, 32);
    return 0;
}
