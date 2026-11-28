//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSYSTEM_HPP__
#define __SETTINGSYSTEM_HPP__

#include "config/SettingBase.h"

class SettingSystem : public SettingBase {
    public: /* types */
        constexpr static uint8_t MaxPasswordLength = 65;
        constexpr static uint8_t MaxDeviceNameLength = 65;
        constexpr static uint8_t RegionEurope = 0; // cmt2300a -> RegionCfg::Europe
        constexpr static const char* Timezone = "064_CET-1CEST,M3.5.0,M10.5.0/3";

        constexpr static uint16_t DefaultProtectionIndex =   0x0001;
        constexpr static uint16_t DefaultProtectionLive =    0x0000;
        constexpr static uint16_t DefaultProtectionSerial =  0x0004;
        constexpr static uint16_t DefaultProtectionSetup =   0x0008;
        constexpr static uint16_t DefaultProtectionUpdate =  0x0010;
        constexpr static uint16_t DefaultProtectionSystem =  0x0020;
        constexpr static uint16_t DefaultProtectionHistory = 0x0000;
        constexpr static uint16_t DefaultProtectionApi =     0x0000;
        constexpr static uint16_t DefaultProtectionMqtt =    0x0000;

        constexpr static uint16_t ProtectionMaskIndex =   0x0001;
        constexpr static uint16_t ProtectionMaskLive =    0x0002;
        constexpr static uint16_t ProtectionMaskSerial =  0x0004;
        constexpr static uint16_t ProtectionMaskSetup =   0x0008;
        constexpr static uint16_t ProtectionMaskUpdate =  0x0010;
        constexpr static uint16_t ProtectionMaskSystem =  0x0020;
        constexpr static uint16_t ProtectionMaskHistory = 0x0040;
        constexpr static uint16_t ProtectionMaskApi =     0x0080;
        constexpr static uint16_t ProtectionMaskMqtt =    0x0100;

        constexpr static uint8_t DefaultProtectionMask = 0x00
            | DefaultProtectionIndex
            | DefaultProtectionLive
            | DefaultProtectionSerial
            | DefaultProtectionSetup
            | DefaultProtectionUpdate
            | DefaultProtectionSystem
            | DefaultProtectionHistory
            | DefaultProtectionApi
            | DefaultProtectionMqtt;


    public:
        SettingSystem();
        virtual ~SettingSystem() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;
        String generateUUIDv4();

    public:
        std::string deviceName;
        std::string adminPwd;
        std::string language;
        uint16_t protectionMask;
        bool darkMode;
        bool schedReboot;
        uint8_t region;
        std::string timezone;
        bool onlineUpdate;
        bool anonymousStatistics;
        std::string uuid;
};

#endif /*__SETTINGSYSTEM_HPP__*/
