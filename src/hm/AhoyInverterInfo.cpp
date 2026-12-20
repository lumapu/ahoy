//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <stdio.h>

#include "hm/AhoyInverterInfo.hpp"

namespace AhoyLib {

AhoyInverterInfo::AhoyInverterInfo(const HmSerial& serial)
    : serial {serial}
    , radioId {0L}
    , generation {Generation::UNKOWN}
    , numCh {0}
    , prodYear {0}
    , prodKw {0}

    , rssi {-128}

    , firmwareVersion {0}
    , firmwareBuild {0, 0, 0}
    , bootloaderVersion {0}

    , partNumber {0}
    , hardwareVersion {0}
    , gridProfileCode {0}
    , gridProfileVersion {0}

    , powerCapacity {0}

    //, radioPID {0}
    , radioHardwareVersion {0}
    , radioFirmwareVersion {0} {
    // generate radio ID
    this->radioId.b[4] = this->serial.b[0];
    this->radioId.b[3] = this->serial.b[1];
    this->radioId.b[2] = this->serial.b[2];
    this->radioId.b[1] = this->serial.b[3];
    this->radioId.b[0] = 0x01;

    // get generation
    switch (this->serial.b[5]) {
        case 0x10:
            switch (this->serial.b[4] & 0x0f) {
                case 0x02:
                    this->generation = Generation::HM;
                    break; // special MI (like HM)
                default:
                    this->generation = Generation::MI;
                    break;
            };
            break;
        case 0x11:
            switch (this->serial.b[4] & 0x0f) {
                default:
                case 0x01:
                    this->generation = Generation::HM;
                    break;
                case 0x04:
                    [[fallthrough]];
                case 0x06:
                    this->generation = Generation::HMS;
                    break; // HMS, including HMS-800 prefix 1146
            }
            break;
        case 0x13:
            this->generation = Generation::HMT;
            break;
        case 0x14:
            this->generation = Generation::HMS;
            if (this->serial.b[4] == 0x10)
                this->numCh = 2; // HMS1000-2T / HMS800-2T
            else if ((this->serial.b[4] == 0x20) || (this->serial.b[4] == 0x21))
                this->numCh = 4; // HMS1600-4T with serial prefixes 1420 / 1421
            break;
        case 0x15:
            // if(this->serial.b[4] == 0x20) {
            this->generation = Generation::MIT;
            this->numCh      = 4; // MIT-5000-8T
            //}
            break;
        default:
            this->generation = Generation::UNKOWN;
            break;
    }

    // get number of channels / inputs
    // Some inverter families use a serial prefix where the high nibble does not
    // encode the RF channel count. Keep a value that was set explicitly above.
    if (0 == this->numCh) {
        switch ((this->serial.b[4] >> 4) & 0x0f) {
            case 0x02:
                this->numCh = 1;
                break;
            case 0x04:
                this->numCh = 2;
                break;
            case 0x06:
                this->numCh = 4;
                break;
            case 0x08:
                this->numCh = 6;
                break;
            default:
                break;
        }
    }

    // HMS-XX00-4T serials with prefixes 1420 / 1421 do not follow the generic
    // channel-count encoding in the high nibble of serial.b[4]. Force the
    // correct number of DC inputs after the generic detection as a safeguard.
    if ((this->serial.b[5] == 0x14) && ((this->serial.b[4] == 0x20) || (this->serial.b[4] == 0x21))) {
        this->generation = Generation::HMS;
        this->numCh      = 4;
    }

    if ((this->serial.b[5] == 0x11) && (this->serial.b[4] == 0x42))
        this->numCh = 4;

    // get production year
    this->prodYear = static_cast<uint16_t>(((this->serial.b[3] >> 4) & 0x0f) + 2014);

    // get number of week
    this->prodKw = static_cast<uint8_t>(((this->serial.b[3] & 0x0f) * 10) + ((this->serial.b[2] >> 4) & 0x0f));
}

} // namespace AhoyLib
