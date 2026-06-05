//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_WIREGUARD)



#include "WireGuard.h"

#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/ip.h"
#include "lwip/netdb.h"

extern "C" {
    #include "wireguardif.h"
    #include "wireguard-platform.h"
}



WireGuardWrapper::WireGuardWrapper(IApp *app, HmSystem *sys)
    : Component(Type::WireGuard)
    , app(app)
    , sys(sys)

    , cfg(nullptr)

    , Address("")
    , PrivateKey("")
    , DNS("")
    , PublicKey("")
    , AllowedIPs("")
    , Endpoint("")

    , Endpoint_Fqdn("")
    , Endpoint_Ip(IPADDR4_INIT(0))

    , Address_Ip(IPADDR4_INIT(0))
    , Address_Mask(IPADDR4_INIT(0))
    , Address_Gateway(IPADDR4_INIT(0))

    , wg_netif(nullptr)
    , wg_netif_prev_default(nullptr)
    , wg_netif_peer_index(0xFF)

    , initialized(false)
    , connected(false)
{
    memset(&wg_netif_struct, 0, sizeof(struct netif));

    MTU = 1300;
    PersistentKeepalive = 25;
    Endpoint_Fqdn_Resolved = false;
    Endpoint_Fqdn_LastResolveAttempt = 0;
    Endpoint_Port = 0;
    LastConnectAttempt = millis() + 30000;
    wg_netif_peer_index = 0xFF;

    this->preventLoopCall = true; // prevent loop call from component control
}



void WireGuardWrapper::setup(SettingWireGuard *cfg, bool networkConnected) {
    this->cfg = cfg;

    if (this->isConnected()) {
        Log.info(DebugPrint::Function::WireGuard, "disconnecting for setup");
        if (this->disconnect()) {
            Log.info(DebugPrint::Function::WireGuard, "disconnected successfully");
        }
    }

    if (this->cfg->enabled) {
        Log.debug(DebugPrint::Function::WireGuard, "initializing...");

        // Interface
        this->Address = this->cfg->interface_address.c_str();
        this->PrivateKey = this->cfg->interface_private_key.c_str();
        this->DNS = "1.1.1.1,1.0.0.1";
        this->MTU = 1300;
        // Peer
        this->PublicKey = this->cfg->peer_public_key.c_str();
        this->AllowedIPs = this->cfg->peer_allowed_ips.c_str();
        this->Endpoint = this->cfg->peer_endpoint.c_str();
        this->PersistentKeepalive = this->cfg->peer_persistent_keepalive;
    }

    this->initialized = true;

    if(networkConnected)
        connect();
}


void WireGuardWrapper::loop() {}


bool WireGuardWrapper::isConnected() {
    return this->connected;
}



bool WireGuardWrapper::connect() {
    if(!this->cfg->enabled)
        return false;

    if(this->connected)
        return true;

    unsigned long now = millis();

    if (now - this->LastConnectAttempt < WGC_RECONNECT_INTERVAL) {
        return false;
    }
    this->LastConnectAttempt = now;

    Log.info(DebugPrint::Function::WireGuard, "connecting");

    if (!this->Endpoint_Fqdn_Resolved) {
        Log.info(DebugPrint::Function::WireGuard, "EP '%s'", this->Endpoint.c_str());
        if (!splitHostPort(this->Endpoint.c_str(), this->Endpoint_Fqdn, this->Endpoint_Port)) {
            Log.error(DebugPrint::Function::WireGuard, "Invalid host:port format for endpoint");
            return false;
        }
        Log.info(DebugPrint::Function::WireGuard, "EP -> fqdn '%s'", this->Endpoint_Fqdn.c_str());
        Log.info(DebugPrint::Function::WireGuard, "EP -> port '%d'", this->Endpoint_Port);

        if (!this->resolveEndpoint(this->Endpoint_Fqdn.c_str(), this->Endpoint_Ip)) {
            Log.error(DebugPrint::Function::WireGuard, "resolve EP failed for fqdn '%s'", this->Endpoint_Fqdn.c_str());
            return false;
        }

        this->Endpoint_Fqdn_Resolved = true;
        Log.info(DebugPrint::Function::WireGuard, "EP -> ip %s", ipaddr_ntoa(&this->Endpoint_Ip));

        if (!this->Endpoint_Fqdn_Resolved)
            return false;
    }

    // Tunnel Network configuration
    Log.info(DebugPrint::Function::WireGuard, "network '%s'", this->cfg->interface_address.c_str());
    if (!parseCIDR(this->Address.c_str(), this->Address_Ip, this->Address_Mask)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid CIDR format for interface_address");
        return false;
    }
    if (!ipaddr_aton(this->cfg->interface_gateway.c_str(), &this->Address_Gateway)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid IP format for interface_gateway");
        return false;
    }

    Log.info(DebugPrint::Function::WireGuard, "ip '%s', mask '%s', gateway '%s'", ipaddr_ntoa(&this->Address_Ip), ipaddr_ntoa(&this->Address_Mask), ipaddr_ntoa(&this->Address_Gateway));

	// Setup the WireGuard device structure
    struct wireguardif_init_data wg;
    struct wireguardif_peer peer;

    if (!this->PrivateKey || this->PrivateKey.length() != 44) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid private key");
        return false;
    }
    wg.private_key = this->PrivateKey.c_str();

    // local port (Automatically assigned by lwIP if set to 0)
    wg.listen_port = 0;

    wg.bind_netif = this->findPhysicalNetif();

    if (wg.bind_netif == nullptr) {
        Log.error(DebugPrint::Function::WireGuard,
            "no physical device available");
        return false;
    }


    // initialize peer-structure
    wireguardif_peer_init(&peer);

    // WireGuard-Netif bei lwIP registrieren
    this->wg_netif = netif_add(
        &this->wg_netif_struct,
        ip_2_ip4(&this->Address_Ip),
        ip_2_ip4(&this->Address_Mask),
        ip_2_ip4(&this->Address_Gateway),
        &wg,
        &wireguardif_init,
        &ip_input
    );

    if (this->wg_netif == nullptr) {
        Log.error(DebugPrint::Function::WireGuard, "failed to initialize WG netif.");
        return false;
    }

    netif_set_up(this->wg_netif);
    netif_set_link_up(this->wg_netif);

    peer.public_key = this->PublicKey.c_str();
    if (peer.public_key == NULL || strlen(peer.public_key) != 44) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid public key");
        return false;
    }

    peer.preshared_key = NULL;

    Log.info(DebugPrint::Function::WireGuard, "allowedIPs '%s'", this->AllowedIPs.c_str());
    if (!parseCIDR(this->AllowedIPs.c_str(), peer.allowed_ip, peer.allowed_mask)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid CIDR format for AllowedIPs");
        return false;
    }
    Log.info(DebugPrint::Function::WireGuard, "allowedIPs -> ip '%s', mask '%s'",   ipaddr_ntoa(&peer.allowed_ip), ipaddr_ntoa(&peer.allowed_mask));

    peer.endpoint_ip   = this->Endpoint_Ip;
    peer.endpoint_port = this->Endpoint_Port;

    wireguard_platform_init();

    // register peer at the Netif
    wireguardif_add_peer(wg_netif, &peer, &wg_netif_peer_index);

    if ((wg_netif_peer_index != WIREGUARDIF_INVALID_INDEX) && !ip_addr_isany(&peer.endpoint_ip)) {
        Log.info(DebugPrint::Function::WireGuard, "connecting wireguard...");
        wireguardif_connect(wg_netif, wg_netif_peer_index);
    }

    // log all netifs
    struct netif *n;
    for (n = netif_list; n != NULL; n = n->next) {
        char ip_str[16], mask_str[16], gw_str[16];
        ip4addr_ntoa_r(ip_2_ip4(&n->ip_addr),  ip_str,   sizeof(ip_str));
        ip4addr_ntoa_r(ip_2_ip4(&n->netmask),  mask_str, sizeof(mask_str));
        ip4addr_ntoa_r(ip_2_ip4(&n->gw),       gw_str,   sizeof(gw_str));
        Log.info(DebugPrint::Function::WireGuard,
            "netif %c%c%d  IP: %s  Mask: %s  GW: %s",
            n->name[0], n->name[1], n->num, ip_str, mask_str, gw_str);
    }

    Log.info(DebugPrint::Function::WireGuard, "connected");

    this->connected = true;
    return true;
}



bool WireGuardWrapper::disconnect() {
    if (!this->initialized) {
        return true;
    }

    if (wg_netif) {
        wireguardif_disconnect(wg_netif, wg_netif_peer_index);
        wireguardif_remove_peer(wg_netif, wg_netif_peer_index);
        wireguardif_shutdown(wg_netif);
        netif_remove(wg_netif);
        wg_netif = nullptr;
    }

    this->connected = false;
    return true;
}


void WireGuardWrapper::getInfos(JsonObject obj) {
    obj["en"] = this->cfg->enabled;
    obj["con"] = this->connected;
    obj["ip"] = this->cfg->interface_address.c_str();
}


struct netif* WireGuardWrapper::findPhysicalNetif() {
    // find best interface for WireGuard
    struct netif* fallback = nullptr;

    for (struct netif* n = netif_list; n != nullptr; n = n->next) {
        // skip wireguard interface
        if (n->name[0] == 'w' && n->name[1] == 'g') continue;

        // the interface has to be UP and the link as well
        if (!netif_is_up(n) || !netif_is_link_up(n)) continue;

        // it has to have a valid IP address
        if (ip4_addr_isany(netif_ip4_addr(n))) continue;

        // skip loopback adapter
        if (ip4_addr_isloopback(netif_ip4_addr(n))) continue;

        // prioritize ethernet: 'en'
        if (n->name[0] == 'e' && n->name[1] == 'n')
            return n;

        // fallback to WiFi
        if (n->name[0] == 's' && n->name[1] == 't')
            if (fallback == nullptr) fallback = n;

        // other interfaces are the last fallback
        if (fallback == nullptr) fallback = n;
    }

    return fallback;
}



bool WireGuardWrapper::resolveEndpoint(const char* fqdn, ip_addr_t& resolved_ip) {
    struct addrinfo hint = {};
    struct addrinfo* res = nullptr;

    int err = lwip_getaddrinfo(fqdn, NULL, &hint, &res);
    if (err != 0) {
        Log.error(DebugPrint::Function::WireGuard, "DNS resolution failed for %s, error: %d", fqdn, err);
        return false;
    }

    struct sockaddr_in* addr = (struct sockaddr_in*)res->ai_addr;
    inet_addr_to_ip4addr(ip_2_ip4(&resolved_ip), &addr->sin_addr);

    lwip_freeaddrinfo(res);

    return true;
}



bool WireGuardWrapper::parseCIDR(const String& cidr, ip_addr_t& ip, ip_addr_t& subnet) {
    int slashIndex = cidr.indexOf('/');
    if (slashIndex == -1) return false;

    String ipPart = cidr.substring(0, slashIndex);
    if (!ipaddr_aton(ipPart.c_str(), &ip)) return false;

    int prefixLength = cidr.substring(slashIndex + 1).toInt();
    if (prefixLength < 0 || prefixLength > 32) return false;

    uint32_t mask = (prefixLength == 0) ? 0 : (0xFFFFFFFF << (32 - prefixLength));

    ip4_addr_t subnet4;
    ip4_addr_set_u32(&subnet4, htonl(mask));
    ip_addr_copy_from_ip4(subnet, subnet4);

    // Prüfe, dass Host-Bits 0 sind (Netzwerkadresse)
    const ip4_addr_t* ip4 = ip_2_ip4(&ip);
    uint32_t ip_uint = ip4_addr_get_u32(ip4);
    uint32_t mask_uint = htonl(mask);

    if ((ip_uint & ~mask_uint) != 0) return false;

    return true;
}



bool WireGuardWrapper::splitHostPort(const String& fqdn_port, String& fqdn, uint16_t& port) {
    fqdn = "";
    port = 0;

    if (fqdn_port.length() == 0) return false;

    int colonIndex = fqdn_port.lastIndexOf(':');
    if (colonIndex == -1) return false;

    fqdn = fqdn_port.substring(0, colonIndex);

    String portStr = fqdn_port.substring(colonIndex + 1);
    if (portStr.length() == 0) return false;

    int portInt = portStr.toInt();
    if (portInt <= 0 || portInt > 65535) return false;

    port = (uint16_t)portInt;

    return true;
}



#endif /*ENABLE_PLUGIN_WIREGUARD*/
