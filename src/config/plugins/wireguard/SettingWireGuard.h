//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSWIREGUARD_HPP__
    #define __SETTINGSWIREGUARD_HPP__

    #if defined(ENABLE_PLUGIN_WIREGUARD)

        #include "config/SettingBase.h"

class SettingWireGuard : public SettingBase {
    public: /* types */
    public:
        SettingWireGuard();
        virtual ~SettingWireGuard() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        std::string interface_address;
        std::string interface_gateway;
        std::string interface_private_key;
        std::string interface_dns;
        uint16_t interface_mtu;
        std::string peer_public_key;
        std::string peer_allowed_ips;
        std::string peer_endpoint;
        uint8_t peer_persistent_keepalive;
};

    #endif /*ENABLE_PLUGIN_WIREGUARD*/

#endif /*__SETTINGSWIREGUARD_HPP__*/
