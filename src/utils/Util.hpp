//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __UTIL_HPP__
    #define __UTIL_HPP__

    #include <cstdint>
    #include <cstddef>

class Util {
    public: /* types */
        enum class DumpMode : uint8_t { Serial, PrivateSerial, Unformated };

    protected: /* types */
        static constexpr uint8_t Crc8Init   = 0x00;
        static constexpr uint8_t Crc8Poly   = 0x01;
        static constexpr uint16_t Crc16Poly = 0xA001; // Modbus

    public:
        Util()          = delete;
        virtual ~Util() = default;

        static constexpr uint8_t crc8(const uint8_t buf[], uint8_t len) {
            uint8_t crc = Crc8Init;
            for (uint8_t i = 0; i < len; i++) {
                crc ^= buf[i];
                for (uint8_t b = 0; b < 8; b++) {
                    crc = (crc << 1) ^ ((crc & 0x80) ? Crc8Poly : 0x00);
                }
            }
            return crc;
        }

        static constexpr uint16_t crc16(const uint8_t buf[], size_t len, uint16_t start = 0xFFFF) {
            uint16_t crc = start;
            for (size_t i = 0; i < len; i++) {
                crc ^= buf[i];
                for (uint8_t bit = 0; bit < 8; bit++) {
                    if (crc & 0x0001)
                        crc = (crc >> 1) ^ Crc16Poly;
                    else
                        crc >>= 1;
                }
            }
            return crc;
        }

        static constexpr uint32_t crc32(const uint8_t* buf, uint32_t length) {
            uint32_t crc = 0xFFFFFFFF;
            while (length--) {
                crc ^= *buf++;
                for (int i = 0; i < 8; i++) {
                    crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
                }
            }
            return ~crc;
        }

        static constexpr uint8_t dumpPayload(char msgBuf[], const uint16_t maxLength, const uint8_t* buf,
                                             const uint8_t len, DumpMode mode) {
            uint8_t pos  = 0;
            uint8_t offs = 0;

            if (mode == DumpMode::Serial) {
                pos = snprintf(msgBuf, maxLength, "%02X ", buf[0]);
                for (uint8_t i = 0; i < 4; i++) {
                    pos += snprintf(&msgBuf[pos], maxLength - pos, "%02X ", buf[i + 1]) - 1;
                }
                pos++;
                for (uint8_t i = 0; i < 4; i++) {
                    pos += snprintf(&msgBuf[pos], maxLength - pos, "%02X ", buf[i + 5]) - 1;
                }
                pos++;
                offs = 9;
            } else if (mode == DumpMode::PrivateSerial) {
                pos  = snprintf(msgBuf, maxLength, "%02X ******** ******** ", buf[0]);
                offs = 9;
            }

            for (uint8_t i = offs; i < len; i++) {
                pos += snprintf(&msgBuf[pos], maxLength - pos, "%02X ", buf[i]);
            }

            return (maxLength - pos);
        }
};

#endif /* __UTIL_HPP__ */