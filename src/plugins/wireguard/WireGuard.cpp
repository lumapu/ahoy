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



WireGuard::WireGuard(IApp *app, HmSystem *sys)
    : Component(Type::WireGuard)
    , app(app)
    , sys(sys)

    , cfg(nullptr)
    // , subscriber {
    //     [this](const uint8_t index, const AhoyLib::InverterField field, const DataManagement::DataPoint& point) { eventInverterDataUpdate(index, field, point); },
    //     [this](const uint8_t index, const Powermeter_DataField field, const DataManagement::DataPoint& point) { eventPowermeterDataUpdate(index, field, point); }
    // }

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
}



void WireGuard::setup(SettingWireGuard *cfg) {
    this->cfg = cfg;

    Log.info(DebugPrint::Function::WireGuard, "wg:setup() ...");

    if (this->isConnected()) {
        Log.info(DebugPrint::Function::WireGuard, "setup(): currently connected, disconnecting first...");
        if (this->disconnect()) {
            Log.info(DebugPrint::Function::WireGuard, "setup(): disconnected successfully");
        }
    }

    if (this->cfg->enabled) {
        Log.info(DebugPrint::Function::WireGuard, "wg:setup(): initializing...");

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

        // this->begin(interface_address_ip, interface_address_subnet, IPAddress(0,0,0,0), this->cfg->interface_private_key.c_str(), peer_endpoint_host.c_str(), this->cfg->peer_public_key.c_str(), peer_endpoint_port, false);


//     this->_setDefaultRoute = setDefaultRoute;

    }

    Log.info(DebugPrint::Function::WireGuard, "wg:setup() completed");

    this->initialized = true;
}



void WireGuard::loop() {
    if ((!this->initialized) || (!this->cfg->enabled)) {
        return; // skip when not initialized or not enabled
    }

    if (!this->connected) {
        this->connect();
    }
}



bool WireGuard::isConnected() {
    return this->connected;
}



bool WireGuard::connect() {
    unsigned long now = millis();

    if (now - this->LastConnectAttempt < WGC_RECONNECT_INTERVAL) {
        return false;
    }
    this->LastConnectAttempt = now;

    Log.info(DebugPrint::Function::WireGuard, "wg:connect()");

    if (!this->Endpoint_Fqdn_Resolved) {

        // Endpoint -> Endpoint_Fqdn and Endpoint_Port
        Log.info(DebugPrint::Function::WireGuard, "wg:connect(): Endpoint '%s'", this->Endpoint.c_str());
        if (!splitHostPort(this->Endpoint.c_str(), this->Endpoint_Fqdn, this->Endpoint_Port)) {
            Log.error(DebugPrint::Function::WireGuard, "Invalid host:port format for endpoint");
            return false;
        }
        Log.info(DebugPrint::Function::WireGuard, "wg:connect(): Endpoint -> fqdn '%s'", this->Endpoint_Fqdn.c_str());
        Log.info(DebugPrint::Function::WireGuard, "wg:connect(): Endpoint -> port '%d'", this->Endpoint_Port);

        // Endpoint_Fqdn -> Endpoint_Ip
        if (now - this->Endpoint_Fqdn_LastResolveAttempt < WGC_DNS_RETRY_INTERVAL) {
            return false;
        }
        this->Endpoint_Fqdn_LastResolveAttempt = now;

        if (!this->resolveEndpoint(this->Endpoint_Fqdn.c_str(), this->Endpoint_Ip)) {
            Log.error(DebugPrint::Function::WireGuard, "connect(): resolveEndpoint() failed for fqdn '%s'", this->Endpoint_Fqdn.c_str());
            return false;
        }

        this->Endpoint_Fqdn_Resolved = true;
        Log.info(DebugPrint::Function::WireGuard, "wg:connect(): Endpoint -> ip %s", ipaddr_ntoa(&this->Endpoint_Ip));
        return false;
    }

    // Tunnel Network configuration
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): network '%s'", this->cfg->interface_address.c_str());
    if (!parseCIDR(this->Address.c_str(), this->Address_Ip, this->Address_Mask)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid CIDR format for interface_address");
        return false;
    }
    if (!ipaddr_aton(this->cfg->interface_gateway.c_str(), &this->Address_Gateway)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid IP format for interface_gateway");
        return false;
    }

    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): network -> ip '%s'", ipaddr_ntoa(&this->Address_Ip));
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): network -> mask '%s'", ipaddr_ntoa(&this->Address_Mask));
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): network -> gateway '%s'", ipaddr_ntoa(&this->Address_Gateway));

	// Setup the WireGuard device structure
    struct wireguardif_init_data wg;
	struct wireguardif_peer peer;

    // privatKey
    if (!this->PrivateKey || this->PrivateKey.length() != 44) {
        Log.error(DebugPrint::Function::WireGuard, "connect(): Invalid private key");
        return false;
    }
    wg.private_key = this->PrivateKey.c_str();

    // local port (Automatically assigned by lwIP if set to 0)
    wg.listen_port = 0;

	wg.bind_netif = NULL;

	// Initialise the first WireGuard peer structure
	wireguardif_peer_init(&peer);

    // Register the new WireGuard network interface with lwIP
	this->wg_netif = netif_add(&this->wg_netif_struct, ip_2_ip4(&this->Address_Ip), ip_2_ip4(&this->Address_Mask), ip_2_ip4(&this->Address_Gateway), &wg, &wireguardif_init, &ip_input);
	if (this->wg_netif == nullptr) {
		Log.info(DebugPrint::Function::WireGuard, "wg:failed to initialize WG netif.");
		return false;
	}
	// Mark the interface as administratively up, link up flag is set automatically when peer connects
	netif_set_up(this->wg_netif);
    netif_set_link_up(wg_netif);

	peer.public_key = this->PublicKey.c_str();
    if (peer.public_key == NULL || strlen(peer.public_key) != 44) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid public key");
        return false;
    }

	peer.preshared_key = NULL;

    // AllowedIPs
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): allowedIPs '%s'", this->AllowedIPs.c_str());
    if (!parseCIDR(this->AllowedIPs.c_str(), peer.allowed_ip, peer.allowed_mask)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid CIDR format for AllowedIPs");
        return false;
    }
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): allowedIPs -> ip '%s'", ipaddr_ntoa(&peer.allowed_ip));
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): allowedIPs -> mask '%s'", ipaddr_ntoa(&peer.allowed_mask));

	peer.endpoint_ip = this->Endpoint_Ip;
	peer.endport_port = this->Endpoint_Port;

    // Initialize the platform
    wireguard_platform_init();

    // Register the new WireGuard peer with the netwok interface
	wireguardif_add_peer(wg_netif, &peer, &wg_netif_peer_index);
    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): peer index: %d", wg_netif_peer_index);
	if ((wg_netif_peer_index != WIREGUARDIF_INVALID_INDEX) && !ip_addr_isany(&peer.endpoint_ip)) {
		// Start outbound connection to peer
        Log.info(DebugPrint::Function::WireGuard, "wg:connect(): connecting wireguard...");
		wireguardif_connect(wg_netif, wg_netif_peer_index);
    	// Save the current default interface for restoring when shutting down the WG interface.
		// wg_netif_prev_default = netif_default;
		// Set default interface to WG device.
        // netif_set_default(wg_netif);
	}

    // Log
    struct netif *n;
    for (n = netif_list; n != NULL; n = n->next) {
        char ip_str[16], mask_str[16], gw_str[16];

        ip4addr_ntoa_r(ip_2_ip4(&n->ip_addr),  ip_str,   sizeof(ip_str));
        ip4addr_ntoa_r(ip_2_ip4(&n->netmask),  mask_str, sizeof(mask_str));
        ip4addr_ntoa_r(ip_2_ip4(&n->gw),       gw_str,   sizeof(gw_str));

        Log.info(DebugPrint::Function::WireGuard, "wg:connect(): netif Interface: %c%c%d, IP: %s, Mask: %s, Gateway: %s",
            n->name[0], n->name[1], n->num,
            ip_str, mask_str, gw_str
        );
    }

    Log.info(DebugPrint::Function::WireGuard, "wg:connect(): done");

	this->connected = true;
	return true;
}



bool WireGuard::disconnect() {
    if (!this->initialized) {
        return true;
    }

//     if (_setDefaultRoute && _prev_default) {
//         netif_set_default(_prev_default);
//     }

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



bool WireGuard::resolveEndpoint(const char* fqdn, ip_addr_t& resolved_ip) {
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



bool WireGuard::parseCIDR(const String& cidr, ip_addr_t& ip, ip_addr_t& subnet) {
    int slashIndex = cidr.indexOf('/');
    if (slashIndex == -1) return false;

    // IP-Teil extrahieren
    String ipPart = cidr.substring(0, slashIndex);

    if (!ipaddr_aton(ipPart.c_str(), &ip)) return false;

    // Präfix (z.B. 24) extrahieren
    int prefixLength = cidr.substring(slashIndex + 1).toInt();
    if (prefixLength < 0 || prefixLength > 32) return false;

    // Subnetzmaske berechnen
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



bool WireGuard::splitHostPort(const String& fqdn_port, String& fqdn, uint16_t& port) {
    fqdn = "";
    port = 0;

    if (fqdn_port.length() == 0) {
        return false;
    }

    int colonIndex = fqdn_port.lastIndexOf(':');

    // Kein Port angegeben
    if (colonIndex == -1) {
        return false;
    }

    // FQDN extrahieren
    fqdn = fqdn_port.substring(0, colonIndex);

    // Port extrahieren
    String portStr = fqdn_port.substring(colonIndex + 1);

    if (portStr.length() == 0) {
        return false;
    }

    int portInt = portStr.toInt();

    // Ungültiger Port
    if (portInt <= 0 || portInt > 65535) {
        return false;
    }

    port = (uint16_t)portInt;

    return true;
}



#endif /*ENABLE_PLUGIN_WIREGUARD*/