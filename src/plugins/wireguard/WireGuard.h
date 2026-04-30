//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_WIREGUARD)

#ifndef __WIREGUARD_H__
#define __WIREGUARD_H__

#include <Arduino.h>
#include <IPAddress.h>
#include <lwip/netif.h>

#include "../../config/plugins/wireguard/SettingWireGuard.h"

#define WGC_RECONNECT_INTERVAL 10000
#define WGC_DNS_RETRY_INTERVAL 5000

//class WireGuard : public Component, public ConfigRegistry<WireGuard_Cfg> {
class WireGuard : public Component {
    private: /* types */
        // constexpr static uint8_t GroupWrLimitMinDiff = 2;

    public:
        WireGuard(IApp *app, HmSystem *sys);
        virtual ~WireGuard() = default;

        void setup(SettingWireGuard *cfg);
        void loop();

        bool isConnected();

    private:
        bool resolveEndpoint(const char* fqdn, ip_addr_t& resolved_ip);

        bool connect();
        bool disconnect();

        bool parseCIDR(const String& cidr, ip_addr_t& ip, ip_addr_t& subnet);
        bool parseCIDR(const String& cidr, IPAddress& ip, IPAddress& subnet);
        bool splitHostPort(const String& fqdn_port, String& fqdn, uint16_t& port);

    private:
        IApp *app;
        HmSystem *sys;

        SettingWireGuard *cfg;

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

        unsigned long LastConnectAttempt;

        struct netif wg_netif_struct;
        struct netif* wg_netif;
        struct netif* wg_netif_prev_default;

        uint8_t wg_netif_peer_index;

        bool initialized;
        bool connected;
};

#endif /*__WIREGUARD_H__*/

#endif /*ENABLE_PLUGIN_WIREGUARD*/