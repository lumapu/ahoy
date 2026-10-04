//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <Arduino.h>
#include <cstdint>

#include "hm/hmDefines.h"

class HmEncryption {
    public:
        enum class State : uint8_t {
            Disabled,
            NeedSeed,
            WaitSeed,
            NeedConfig,
            WaitConfig,
            PendingConfirmation,
            Confirmed
        };

        HmEncryption();
        void setEnabled(bool enabled);
        bool canUseSession() const;
        HmPacketId getHandshakePacketId() const;
        bool prepareTx(HmPacketId pid, uint8_t* frame, uint8_t& len);
        bool prepareRx(uint8_t* frame, uint8_t len, uint32_t timestamp);
        void resetSession();
        void setFirmwarePlaintext(bool value) { this->firmwarePlaintext = value; }
        bool isFirmwarePlaintext() const { return this->firmwarePlaintext; }
        bool registerRequestFailure();
        void registerRequestSuccess() { sessionFailures = 0; }

    private:
        void generateSeed();
        void deriveConfigCrypto(const uint8_t packetId[4]);
        void ensureSessionCrypto(const uint8_t packetId[4], uint32_t timestamp = 0);
        static void tripleSha256_16(const uint8_t* input, size_t len, uint8_t out[16]);
        static bool aesCbcEncrypt(uint8_t* data, const uint8_t key[16], const uint8_t iv[16]);
        static bool aesCbcDecrypt(uint8_t* data, const uint8_t key[16], const uint8_t iv[16]);

        bool enabled;
        State state;
        uint8_t seed[16];
        uint8_t configKey[16];
        uint8_t configIv[16];
        uint8_t sessionKey[16];
        uint8_t sessionIv[16];
        uint32_t bucket;
        uint8_t sessionFailures;
        bool firmwarePlaintext;
};
