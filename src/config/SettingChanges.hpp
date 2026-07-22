//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_CHANGES_HPP__
#define __SETTING_CHANGES_HPP__

#pragma once

#include <cstdint>

class SettingChanges {
    public: /* types */
        enum class SettingChange : uint32_t {
            None        = 0,
            System      = 1 << 0,
            Wifi        = 1 << 1,
            Ethernet    = 1 << 2,
            Ip          = 1 << 3,
            Mqtt        = 1 << 4,
            Dtu         = 1 << 5,
            Cmt         = 1 << 6,
            Nrf         = 1 << 7,
            I2c         = 1 << 8,
            Nvs         = 1 << 9,
            Ntp         = 1 << 10,
            Sun         = 1 << 11,
            Serial      = 1 << 12,
            Led         = 1 << 13,
            Display     = 1 << 14,
            Web         = 1 << 15,
            History     = 1 << 16,
            Powermeter  = 1 << 17,
            Consumer    = 1 << 18,
            ZeroExport  = 1 << 19,
            Battery     = 1 << 20,
            Forecast    = 1 << 21,
            Cashflow    = 1 << 22,
            WireGuard   = 1 << 23,
            Syslog      = 1 << 24,
        };

    public:
        SettingChanges() = default;

        explicit SettingChanges(SettingChange change)
            : bits_(static_cast<uint32_t>(change)) {}

        explicit SettingChanges(uint32_t bits)
            : bits_(bits) {}

        void set(SettingChange change) {
            bits_ |= static_cast<uint32_t>(change);
        }

        bool isSet(SettingChange change) const {
            return bits_ & static_cast<uint32_t>(change);
        }

        SettingChanges operator|(const SettingChanges& other) const {
            return SettingChanges(bits_ | other.bits_);
        }

        SettingChanges& operator|=(const SettingChanges& other) {
            bits_ |= other.bits_;
            return *this;
        }

    private:
        uint32_t bits_ = 0;
};


#endif /*__SETTING_CHANGES_HPP__*/