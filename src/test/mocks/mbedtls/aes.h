//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

#define MBEDTLS_AES_ENCRYPT 1
#define MBEDTLS_AES_DECRYPT 0

struct mbedtls_aes_context {
    uint8_t key[16];
};

inline void mbedtls_aes_init(mbedtls_aes_context* ctx) {
    memset(ctx->key, 0, sizeof(ctx->key));
}

inline void mbedtls_aes_free(mbedtls_aes_context*) {}

inline int mbedtls_aes_setkey_enc(mbedtls_aes_context* ctx, const unsigned char* key, unsigned int keybits) {
    if (keybits != 128) return -1;
    memcpy(ctx->key, key, 16);
    return 0;
}

inline int mbedtls_aes_setkey_dec(mbedtls_aes_context* ctx, const unsigned char* key, unsigned int keybits) {
    if (keybits != 128) return -1;
    memcpy(ctx->key, key, 16);
    return 0;
}

inline int mbedtls_aes_crypt_cbc(mbedtls_aes_context* ctx,
                                 int mode,
                                 size_t length,
                                 unsigned char iv[16],
                                 const unsigned char* input,
                                 unsigned char* output) {
    if (length % 16 != 0) return -1;

    for (size_t i = 0; i < length; ++i) {
        size_t k = i % 16;
        uint8_t mask = ctx->key[k] ^ iv[k];
        if (mode == MBEDTLS_AES_ENCRYPT) {
            output[i] = input[i] ^ mask;
            iv[k] = output[i]; // Update IV like real CBC mode
        } else {
            uint8_t cipherByte = input[i];
            output[i] = cipherByte ^ mask;
            iv[k] = cipherByte; // Update IV like real CBC mode
        }
    }
    return 0;
}
