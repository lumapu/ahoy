//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/HmEncryption.hpp"

#include <cstring>
#include <mbedtls/aes.h>
#include <mbedtls/sha256.h>
#include <esp_system.h>

#include "utils/DebugPrint.hpp"
#include "utils/Scheduler.hpp"
#include "utils/Util.hpp"

HmEncryption::HmEncryption()
    : enabled(false)
    , state(State::Disabled)
    , seed {}
    , configKey {}
    , configIv {}
    , sessionKey {}
    , sessionIv {}
    , bucket(UINT32_MAX)
    , sessionFailures(0)
    , firmwarePlaintext(false) //
{}

void HmEncryption::setEnabled(bool value) {
    if (enabled == value)
        return;
    enabled = value;
    resetSession();
}

bool HmEncryption::canUseSession() const { return state == State::PendingConfirmation || state == State::Confirmed; }

void HmEncryption::resetSession() {
    memset(seed, 0, sizeof(seed));
    memset(configKey, 0, sizeof(configKey));
    memset(configIv, 0, sizeof(configIv));
    memset(sessionKey, 0, sizeof(sessionKey));
    memset(sessionIv, 0, sizeof(sessionIv));
    bucket          = UINT32_MAX;
    sessionFailures = 0;
    state           = enabled ? State::NeedSeed : State::Disabled;
}

bool HmEncryption::registerRequestFailure() {
    if (!canUseSession() || ++sessionFailures < 3)
        return false;
    resetSession();
    return true;
}

HmPacketId HmEncryption::getHandshakePacketId() const {
    if (!enabled)
        return HmPacketId::Undefined;
    if (state == State::NeedSeed || state == State::WaitSeed)
        return HmPacketId::SeedExchange;
    if (state == State::NeedConfig || state == State::WaitConfig)
        return HmPacketId::ConfigExchange;
    return HmPacketId::Undefined;
}

void HmEncryption::generateSeed() {
    esp_fill_random(seed, 14);
    const uint16_t crc = Util::crc16(seed, 14);
    seed[14]           = crc >> 8;
    seed[15]           = crc;
}

void HmEncryption::tripleSha256_16(const uint8_t* input, size_t len, uint8_t out[16]) {
    uint8_t h1[32] {};
    uint8_t h2[32] {};
    uint8_t h3[32] {};

    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);

    mbedtls_sha256_starts(&ctx, 0);
    mbedtls_sha256_update(&ctx, input, len);
    mbedtls_sha256_finish(&ctx, h1);

    mbedtls_sha256_starts(&ctx, 0);
    mbedtls_sha256_update(&ctx, h1, sizeof(h1));
    mbedtls_sha256_finish(&ctx, h2);

    mbedtls_sha256_starts(&ctx, 0);
    mbedtls_sha256_update(&ctx, h2, sizeof(h2));
    mbedtls_sha256_finish(&ctx, h3);

    mbedtls_sha256_free(&ctx);
    memcpy(out, h3, 16);
}

bool HmEncryption::aesCbcEncrypt(uint8_t* data, const uint8_t key[16], const uint8_t iv[16]) {
    uint8_t localIv[16];
    memcpy(localIv, iv, sizeof(localIv));

    mbedtls_aes_context ctx;
    mbedtls_aes_init(&ctx);
    if (mbedtls_aes_setkey_enc(&ctx, key, 128) != 0) {
        mbedtls_aes_free(&ctx);
        return false;
    }

    const int rc = mbedtls_aes_crypt_cbc(&ctx, MBEDTLS_AES_ENCRYPT, 16, localIv, data, data);
    mbedtls_aes_free(&ctx);
    return rc == 0;
}

bool HmEncryption::aesCbcDecrypt(uint8_t* data, const uint8_t key[16], const uint8_t iv[16]) {
    uint8_t localIv[16];
    memcpy(localIv, iv, sizeof(localIv));

    mbedtls_aes_context ctx;
    mbedtls_aes_init(&ctx);
    if (mbedtls_aes_setkey_dec(&ctx, key, 128) != 0) {
        mbedtls_aes_free(&ctx);
        return false;
    }

    const int rc = mbedtls_aes_crypt_cbc(&ctx, MBEDTLS_AES_DECRYPT, 16, localIv, data, data);
    mbedtls_aes_free(&ctx);
    return rc == 0;
}

void HmEncryption::deriveConfigCrypto(const uint8_t packetId[4]) {
    uint8_t keyMaterial[16], ivMaterial[12];
    memcpy(keyMaterial, packetId, 4);
    memcpy(keyMaterial + 4, seed, 12);
    tripleSha256_16(keyMaterial, sizeof(keyMaterial), configKey);
    memcpy(ivMaterial, packetId, 4);
    memcpy(ivMaterial + 4, seed + 8, 8);
    tripleSha256_16(ivMaterial, sizeof(ivMaterial), configIv);
}

void HmEncryption::ensureSessionCrypto(const uint8_t packetId[4], uint32_t timestamp) {
    uint32_t ts              = (timestamp) ? timestamp : Timer.getTimestamp();
    const uint32_t newBucket = ts / 300U;
    if (this->bucket == newBucket)
        return;

    uint8_t bucketBytes[4] = {0x00, static_cast<uint8_t>(newBucket >> 16), static_cast<uint8_t>(newBucket >> 8),
                              static_cast<uint8_t>(newBucket)};

    uint8_t keyMaterial[20];
    memcpy(&keyMaterial[0], packetId, 4);
    memcpy(&keyMaterial[4], &this->seed[0], 12);
    memcpy(&keyMaterial[16], bucketBytes, 4);
    tripleSha256_16(keyMaterial, sizeof(keyMaterial), this->sessionKey);

    uint8_t ivMaterial[16];
    memcpy(&ivMaterial[0], packetId, 4);
    memcpy(&ivMaterial[4], &this->seed[8], 4);
    memcpy(&ivMaterial[8], bucketBytes, 4);
    memcpy(&ivMaterial[12], &this->seed[12], 4);
    tripleSha256_16(ivMaterial, sizeof(ivMaterial), this->sessionIv);

    if (this->bucket != UINT32_MAX)
        Log.debug(DebugPrint::Function::Inverter, "encryption rekey bucket ..%02X -> ..%02X",
                  static_cast<uint8_t>(this->bucket), static_cast<uint8_t>(newBucket));
    this->bucket = newBucket;
}

bool HmEncryption::prepareTx(HmPacketId pid, uint8_t* frame, uint8_t& len) {
    if (!enabled)
        return true;
    const uint8_t packetId[4] = {frame[1], frame[2], frame[3], frame[4]};

    if (pid == HmPacketId::SeedExchange) {
        if (state == State::NeedSeed) {
            generateSeed();
            state = State::WaitSeed;
        }
        if (state != State::WaitSeed)
            return false;
        frame[9] = 0x81;
        memcpy(frame + 10, seed, 16);
        len       = 27;
        frame[26] = Util::crc8(frame, 26);
        return true;
    }

    if (pid == HmPacketId::ConfigExchange) {
        if (state == State::NeedConfig) {
            deriveConfigCrypto(packetId);
            state = State::WaitConfig;
        }
        if (state != State::WaitConfig && state != State::PendingConfirmation)
            return false;
        uint8_t plain[16] {};
        uint32_t ts        = Timer.getTimestamp();
        plain[0]           = (ts >> 24) & 0xff;
        plain[1]           = (ts >> 16) & 0xff;
        plain[2]           = (ts >> 8) & 0xff;
        plain[3]           = (ts) & 0xff;
        plain[4]           = 1;
        const uint16_t crc = Util::crc16(plain, 14);
        plain[14]          = crc >> 8;
        plain[15]          = crc;
        frame[9]           = 0x81;
        memcpy(frame + 10, plain, 16);
        if (!aesCbcEncrypt(frame + 10, configKey, configIv))
            return false;
        len       = 27;
        frame[26] = Util::crc8(frame, 26);
        state     = State::PendingConfirmation;
        return true;
    }

    if (pid == HmPacketId::FirmwareDownload) {
        if (firmwarePlaintext)
            return true;
        if (!canUseSession())
            return false;
        ensureSessionCrypto(packetId);
        const uint8_t plainLen = len - 1;
        if (plainLen < 10 || plainLen > 26)
            return false;
        const uint8_t used = plainLen - 10;
        if (!used || used > 16)
            return false;
        const uint8_t pad = 16 - used;
        if (pad)
            memset(frame + plainLen, pad, pad);
        if (!aesCbcEncrypt(frame + 10, sessionKey, sessionIv))
            return false;
        len       = 27;
        frame[26] = Util::crc8(frame, 26);
        Log.info(DebugPrint::Function::Inverter, "FW encrypted row");
        return true;
    }

    const bool status = pid == HmPacketId::StatusAndCommand;
    const bool write  = pid == HmPacketId::ControlCommand || pid == HmPacketId::WriteGridProfile;
    if (!status && !write)
        return true;
    if (!canUseSession())
        return false;
    if (status && len == 11 && (frame[9] & 0x80))
        return true;

    ensureSessionCrypto(packetId);
    const uint8_t plainLen = len - 1;
    if (plainLen < 10 || plainLen > 26)
        return false;
    if (write) {
        const uint8_t used = plainLen - 10;
        if (!used || used > 16)
            return false;
        const uint8_t pad = 16 - used;
        if (pad)
            memset(frame + plainLen, pad, pad);
    } else if (plainLen < 26) {
        memset(frame + plainLen, 0, 26 - plainLen);
    }
    if (!aesCbcEncrypt(frame + 10, sessionKey, sessionIv))
        return false;
    len       = 27;
    frame[26] = Util::crc8(frame, 26);
    return true;
}

bool HmEncryption::prepareRx(uint8_t* frame, uint8_t len, uint32_t timestamp) {
    if (!enabled)
        return true;
    if (len < 2 || Util::crc8(frame, len - 1) != frame[len - 1])
        return false;

    if (frame[0] == 0xB5 && state == State::WaitSeed) {
        if (len != 27 || memcmp(frame + 10, seed, 16))
            return false;
        state = State::NeedConfig;
        return true;
    }

    if (frame[0] == 0xB6 && (state == State::WaitConfig || state == State::PendingConfirmation)) {
        if (len != 27)
            return false;
        uint8_t plain[16];
        memcpy(plain, frame + 10, 16);
        if (!aesCbcDecrypt(plain, configKey, configIv))
            return false;
        const uint16_t rx = (static_cast<uint16_t>(plain[4]) << 8) | plain[5];
        if (Util::crc16(plain, 4) != rx) {
            Log.warn(DebugPrint::Function::Inverter,
                     "B6 payload validation failed, awaiting encrypted session confirmation");
            state = State::PendingConfirmation;
            return true;
        }
        state  = State::Confirmed;
        bucket = UINT32_MAX;
        Log.info(DebugPrint::Function::Inverter, "encryption session confirmed");
        return true;
    }

    if (!canUseSession())
        return true;
    constexpr uint8_t STATUS  = static_cast<uint8_t>(HmPacketId::StatusAndCommand) | 0x80;
    constexpr uint8_t CONTROL = static_cast<uint8_t>(HmPacketId::ControlCommand) | 0x80;
    constexpr uint8_t GRID    = static_cast<uint8_t>(HmPacketId::WriteGridProfile) | 0x80;
    const bool f1             = frame[0] == 0xF1;
    if (frame[0] != STATUS && frame[0] != CONTROL && frame[0] != GRID && !f1)
        return true;
    if (frame[0] == GRID && len != 27)
        return true;
    if (len != 27)
        return false;

    const uint8_t packetId[4] = {frame[1], frame[2], frame[3], frame[4]};
    ensureSessionCrypto(packetId, timestamp);
    uint8_t original[16];
    const bool plain95 = frame[0] == STATUS && frame[9] == 0x81;
    if (plain95)
        memcpy(original, frame + 10, 16);
    if (!aesCbcDecrypt(frame + 10, sessionKey, sessionIv))
        return false;

    if (plain95) {
        const auto validCrc16 = [](const uint8_t* p) {
            return Util::crc16(p, 14) == ((static_cast<uint16_t>(p[14]) << 8) | p[15]);
        };
        if (!validCrc16(frame + 10) && validCrc16(original)) {
            memcpy(frame + 10, original, 16);
            Log.debug(DebugPrint::Function::Inverter, "mixed-mode plaintext 0x95 single-frame response accepted");
        }
    }

    if (state == State::PendingConfirmation) {
        state = State::Confirmed;
        Log.info(DebugPrint::Function::Inverter, "encryption session confirmed by encrypted response");
    }
    if (f1)
        frame[0] = CONTROL;
    frame[26] = Util::crc8(frame, 26);
    return true;
}
