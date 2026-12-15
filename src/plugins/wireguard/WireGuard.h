//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WIREGUARD_HPP__
    #define __WIREGUARD_HPP__

    #if defined(ENABLE_PLUGIN_WIREGUARD)

    // #define ENABLE_PLUGIN_WIREGUARD_DIAGNOSTICS

        #include <Arduino.h>
        #include <IPAddress.h>

        #include <lwip/netif.h>

        #include "config/plugins/wireguard/SettingWireGuard.h"

        #define WGC_RECONNECT_INTERVAL 10000
        #define WGC_DNS_RETRY_INTERVAL 5000
        #define WGC_MAX_ALLOWED_IP_ROUTES 8

class WireGuardWrapper : public Component {
    public:
        WireGuardWrapper(IApp* app, HmSystem* sys);
        virtual ~WireGuardWrapper() = default;

        void setup(SettingWireGuard* cfg, bool networkConnected);
        uint32_t loop() override;

        bool isConnected();
        bool connect();
        bool disconnect();

        void getInfos(JsonObject obj);

    private:
        struct netif* findPhysicalNetif();

        bool resolveEndpoint(const char* fqdn, ip_addr_t& resolved_ip);
        bool parseCIDR(const String& cidr, ip_addr_t& ip, ip_addr_t& subnet);
        bool parseAllowedIPs(const String& allowedIps, String routes[], uint8_t maxRoutes, uint8_t& routeCount);
        bool splitHostPort(const String& fqdn_port, String& fqdn, uint16_t& port);

    private:
        IApp* app;
        HmSystem* sys;
        SettingWireGuard* cfg;

        String Address;
        String PrivateKey;
        String DNS;
        uint16_t MTU;
        String PublicKey;
        String AllowedIPs;
        String Endpoint;
        uint8_t PersistentKeepalive;

        String Endpoint_Fqdn;
        bool Endpoint_Fqdn_Resolved;
        unsigned long Endpoint_Fqdn_LastResolveAttempt;
        ip_addr_t Endpoint_Ip;
        uint16_t Endpoint_Port;

        ip_addr_t Address_Ip;
        ip_addr_t Address_Mask;
        ip_addr_t Address_Gateway;

        uint32_t LastConnectAttempt;

        struct netif wg_netif_struct;
        struct netif* wg_netif;
        struct netif* wg_netif_prev_default;

        struct netif wg_route_netif_structs[WGC_MAX_ALLOWED_IP_ROUTES];
        struct netif* wg_route_netifs[WGC_MAX_ALLOWED_IP_ROUTES];
        uint8_t wg_route_netif_count;

        uint8_t wg_netif_peer_index;

        bool initialized;
        bool connected;
};

    #endif /*ENABLE_PLUGIN_WIREGUARD*/

#endif /*__WIREGUARD_HPP__*/
