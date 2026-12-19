//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_WIREGUARD)

    #include "plugins/wireguard/WireGuard.h"

    #include <lwip/err.h>
    #include <lwip/sys.h>
    #include <lwip/ip.h>
    #include <lwip/ip4.h>
    #include <lwip/netdb.h>

extern "C" {
    #include <wireguardif.h>
    #include <wireguard-platform.h>
}

struct WgRouteNetifInitData {
        struct netif* source;
};

static err_t wireguardRouteNetifInit(struct netif* netif) {
    auto* init = static_cast<WgRouteNetifInitData*>(netif->state);
    if ((init == nullptr) || (init->source == nullptr)) {
        return ERR_ARG;
    }

    struct netif* source = init->source;
    netif->state         = source->state;
    netif->name[0]       = 'w';
    netif->name[1]       = 'r';
    netif->output        = source->output;
    netif->linkoutput    = nullptr;
    netif->hwaddr_len    = 0;
    netif->mtu           = source->mtu;
    netif->flags         = source->flags;
    return ERR_OK;
}

WireGuardWrapper::WireGuardWrapper(IApp* app, HmSystem* sys)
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
    , wg_route_netif_count(0)
    , wg_netif_peer_index(0xFF)

    , initialized(false)
    , connected(false) {
    memset(&wg_netif_struct, 0, sizeof(struct netif));
    memset(wg_route_netif_structs, 0, sizeof(wg_route_netif_structs));
    memset(wg_route_netifs, 0, sizeof(wg_route_netifs));

    MTU                              = 1300;
    PersistentKeepalive              = 25;
    Endpoint_Fqdn_Resolved           = false;
    Endpoint_Fqdn_LastResolveAttempt = 0;
    Endpoint_Port                    = 0;
    LastConnectAttempt               = millis() + 30000;
    wg_netif_peer_index              = 0xFF;

    this->preventLoopCall = true; // prevent loop call from component control
}

void WireGuardWrapper::setup(SettingWireGuard* cfg, bool networkConnected) {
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
        this->Address    = this->cfg->interface_address.c_str();
        this->PrivateKey = this->cfg->interface_private_key.c_str();
        this->DNS        = "1.1.1.1,1.0.0.1";
        this->MTU        = 1300;
        // Peer
        this->PublicKey           = this->cfg->peer_public_key.c_str();
        this->AllowedIPs          = this->cfg->peer_allowed_ips.c_str();
        this->Endpoint            = this->cfg->peer_endpoint.c_str();
        this->PersistentKeepalive = this->cfg->peer_persistent_keepalive;
    }

    this->initialized = true;

    if (networkConnected)
        connect();
}

uint32_t WireGuardWrapper::loop() { return 0; }

bool WireGuardWrapper::isConnected() { return this->connected; }

bool WireGuardWrapper::connect() {
    if (!this->cfg->enabled)
        return false;

    if (this->connected)
        return true;

    unsigned long now = millis();

    if (now - this->LastConnectAttempt < WGC_RECONNECT_INTERVAL) {
        return false;
    }
    this->LastConnectAttempt = now;

    Log.info(DebugPrint::Function::WireGuard, "connecting");

    bool wgNetifAdded = false;
    auto failConnect  = [this, &wgNetifAdded]() {
        for (uint8_t i = 0; i < this->wg_route_netif_count; i++) {
            if (this->wg_route_netifs[i]) {
                netif_remove(this->wg_route_netifs[i]);
                this->wg_route_netifs[i] = nullptr;
            }
        }
        this->wg_route_netif_count = 0;

        if (wgNetifAdded && this->wg_netif) {
            wireguardif_shutdown(this->wg_netif);
            netif_remove(this->wg_netif);
            this->wg_netif            = nullptr;
            this->wg_netif_peer_index = WIREGUARDIF_INVALID_INDEX;
        }

        this->connected = false;
        return false;
    };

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

    int slashIndex     = this->Address.lastIndexOf('/');
    int ifacePrefixLen = (slashIndex >= 0) ? this->Address.substring(slashIndex + 1).toInt() : -1;
    if (ifacePrefixLen <= 0 || ifacePrefixLen > 32) {
        Log.error(DebugPrint::Function::WireGuard, "Refusing unsafe interface prefix '/%d' for interface_address '%s'",
                  ifacePrefixLen, this->Address.c_str());
        return false;
    }

    if (!ipaddr_aton(this->cfg->interface_gateway.c_str(), &this->Address_Gateway)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid IP format for interface_gateway");
        return false;
    }

    Log.info(DebugPrint::Function::WireGuard, "ip '%s', mask '%s', gateway '%s'", ipaddr_ntoa(&this->Address_Ip),
             ipaddr_ntoa(&this->Address_Mask), ipaddr_ntoa(&this->Address_Gateway));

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
        Log.error(DebugPrint::Function::WireGuard, "no physical device available");
        return false;
    }

    // initialize peer-structure
    wireguardif_peer_init(&peer);

    // netif structs may contain stale state after reconnect attempts.
    memset(&this->wg_netif_struct, 0, sizeof(this->wg_netif_struct));
    memset(this->wg_route_netif_structs, 0, sizeof(this->wg_route_netif_structs));
    memset(this->wg_route_netifs, 0, sizeof(this->wg_route_netifs));
    this->wg_route_netif_count = 0;

    // WireGuard-Netif bei lwIP registrieren
    this->wg_netif = netif_add(&this->wg_netif_struct, ip_2_ip4(&this->Address_Ip), ip_2_ip4(&this->Address_Mask),
                               ip_2_ip4(&this->Address_Gateway), &wg, &wireguardif_init, &ip_input);

    if (this->wg_netif == nullptr) {
        Log.error(DebugPrint::Function::WireGuard, "failed to initialize WG netif.");
        return false;
    }
    wgNetifAdded = true;

    netif_set_up(this->wg_netif);
    netif_set_link_up(this->wg_netif);

    peer.public_key = this->PublicKey.c_str();
    if (peer.public_key == NULL || strlen(peer.public_key) != 44) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid public key");
        return failConnect();
    }

    peer.preshared_key = NULL;

    peer.endpoint_ip   = this->Endpoint_Ip;
    peer.endpoint_port = this->Endpoint_Port;
    peer.keep_alive    = this->PersistentKeepalive;

    wireguard_platform_init();

    Log.info(DebugPrint::Function::WireGuard, "allowedIPs '%s'", this->AllowedIPs.c_str());
    constexpr uint8_t maxAllowedIpRoutes =
        (WGC_MAX_ALLOWED_IP_ROUTES < WIREGUARD_MAX_SRC_IPS) ? WGC_MAX_ALLOWED_IP_ROUTES : WIREGUARD_MAX_SRC_IPS;
    String allowedIpRoutes[maxAllowedIpRoutes];
    uint8_t allowedIpRouteCount = 0;

    if (!parseAllowedIPs(this->AllowedIPs.c_str(), allowedIpRoutes, maxAllowedIpRoutes, allowedIpRouteCount)) {
        Log.error(DebugPrint::Function::WireGuard, "Invalid AllowedIPs format or too many entries (max %u)",
                  maxAllowedIpRoutes);
        return failConnect();
    }

    uint8_t firstPeerIndex = WIREGUARDIF_INVALID_INDEX;
    for (uint8_t i = 0; i < allowedIpRouteCount; i++) {
        if (!parseCIDR(allowedIpRoutes[i], peer.allowed_ip, peer.allowed_mask)) {
            Log.error(DebugPrint::Function::WireGuard, "Invalid AllowedIPs CIDR token '%s'",
                      allowedIpRoutes[i].c_str());
            return failConnect();
        }

        uint8_t peerIndex = WIREGUARDIF_INVALID_INDEX;
        err_t addResult   = wireguardif_add_peer(wg_netif, &peer, &peerIndex);
        if (addResult != ERR_OK) {
            Log.error(DebugPrint::Function::WireGuard, "Failed to add AllowedIPs route '%s' (err=%d)",
                      allowedIpRoutes[i].c_str(), addResult);
            return failConnect();
        }

        if (firstPeerIndex == WIREGUARDIF_INVALID_INDEX) {
            firstPeerIndex = peerIndex;
        }

        Log.info(DebugPrint::Function::WireGuard, "allowedIPs[%u] -> ip '%s', mask '%s'", i,
                 ipaddr_ntoa(&peer.allowed_ip), ipaddr_ntoa(&peer.allowed_mask));
    }

    this->wg_netif_peer_index = firstPeerIndex;

    this->wg_route_netif_count = 0;
    bool gatewayHostRouteAdded = false;
    for (uint8_t i = 0; i < allowedIpRouteCount; i++) {
        ip_addr_t routeIp;
        ip_addr_t routeMask;
        if (!parseCIDR(allowedIpRoutes[i], routeIp, routeMask)) {
            Log.error(DebugPrint::Function::WireGuard, "Invalid route CIDR token '%s'", allowedIpRoutes[i].c_str());
            return failConnect();
        }

        // Avoid broad routes that include our own interface address. For /32
        // tunnel interfaces this can create ambiguous local routing behavior.
        // Keep a precise host route to the configured tunnel gateway instead.
        if (ip_addr_netcmp(&this->Address_Ip, &routeIp, ip_2_ip4(&routeMask))) {
            if (!gatewayHostRouteAdded && !ip_addr_isany(&this->Address_Gateway)) {
                routeIp = this->Address_Gateway;

                ip4_addr_t hostMask4;
                ip4_addr_set_u32(&hostMask4, htonl(0xFFFFFFFF));
                ip_addr_copy_from_ip4(routeMask, hostMask4);

                gatewayHostRouteAdded = true;
                Log.info(DebugPrint::Function::WireGuard,
                         "AllowedIPs '%s' includes local tunnel IP; using gateway host route %s/32 instead",
                         allowedIpRoutes[i].c_str(), ipaddr_ntoa(&routeIp));
            } else {
                Log.info(DebugPrint::Function::WireGuard, "Skipping overlapping local AllowedIPs route '%s'",
                         allowedIpRoutes[i].c_str());
                continue;
            }
        }

        ip_addr_t routeGw = IPADDR4_INIT(0);

        ip_addr_t routeNetifIp = routeIp;

        WgRouteNetifInitData routeInit {this->wg_netif};
        struct netif* routeNetif =
            netif_add(&this->wg_route_netif_structs[i], ip_2_ip4(&routeNetifIp), ip_2_ip4(&routeMask),
                      ip_2_ip4(&routeGw), &routeInit, &wireguardRouteNetifInit, &ip_input);

        if (routeNetif == nullptr) {
            Log.error(DebugPrint::Function::WireGuard, "failed to create route netif for AllowedIPs '%s'",
                      allowedIpRoutes[i].c_str());
            return failConnect();
        }

        netif_set_up(routeNetif);
        netif_set_link_up(routeNetif);

        this->wg_route_netifs[this->wg_route_netif_count++] = routeNetif;

        char routeIpStr[16];
        char routeIfIpStr[16];
        char routeMaskStr[16];
        ip4addr_ntoa_r(ip_2_ip4(&routeIp), routeIpStr, sizeof(routeIpStr));
        ip4addr_ntoa_r(ip_2_ip4(&routeNetifIp), routeIfIpStr, sizeof(routeIfIpStr));
        ip4addr_ntoa_r(ip_2_ip4(&routeMask), routeMaskStr, sizeof(routeMaskStr));
        Log.info(DebugPrint::Function::WireGuard, "route-netif %c%c%d for AllowedIPs[%u]: route %s mask %s if-ip %s",
                 routeNetif->name[0], routeNetif->name[1], routeNetif->num, i, routeIpStr, routeMaskStr, routeIfIpStr);
    }

    if ((wg_netif_peer_index != WIREGUARDIF_INVALID_INDEX) && !ip_addr_isany(&peer.endpoint_ip)) {
        Log.info(DebugPrint::Function::WireGuard, "connecting wireguard...");
        wireguardif_connect(wg_netif, wg_netif_peer_index);
    }

    // log all netifs
    struct netif* n;
    for (n = netif_list; n != NULL; n = n->next) {
        char ip_str[16], mask_str[16], gw_str[16];
        ip4addr_ntoa_r(ip_2_ip4(&n->ip_addr), ip_str, sizeof(ip_str));
        ip4addr_ntoa_r(ip_2_ip4(&n->netmask), mask_str, sizeof(mask_str));
        ip4addr_ntoa_r(ip_2_ip4(&n->gw), gw_str, sizeof(gw_str));
        Log.info(DebugPrint::Function::WireGuard, "netif %c%c%d  IP: %s  Mask: %s  GW: %s", n->name[0], n->name[1],
                 n->num, ip_str, mask_str, gw_str);
    }

    Log.info(DebugPrint::Function::WireGuard, "connected");

    this->connected = true;
    return true;
}

bool WireGuardWrapper::disconnect() {
    if (!this->initialized) {
        return true;
    }

    for (uint8_t i = 0; i < this->wg_route_netif_count; i++) {
        if (this->wg_route_netifs[i]) {
            netif_remove(this->wg_route_netifs[i]);
            this->wg_route_netifs[i] = nullptr;
        }
    }
    this->wg_route_netif_count = 0;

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
    #if defined(ENABLE_PLUGIN_WIREGUARD_DIAGNOSTICS)
    auto netifName = [](const struct netif* n) -> String {
        if (n == nullptr) {
            return "none";
        }
        return String(n->name[0]) + String(n->name[1]) + String(n->num);
    };

    auto netifIp = [](const struct netif* n, char* out, size_t outSize) {
        if (n == nullptr) {
            strncpy(out, "0.0.0.0", outSize);
            out[outSize - 1] = '\0';
            return;
        }
        ip4addr_ntoa_r(ip_2_ip4(&n->ip_addr), out, outSize);
    };
    #endif

    obj["en"]      = this->cfg->enabled;
    obj["con"]     = this->connected;
    obj["ip"]      = this->cfg->interface_address.c_str();
    obj["allowed"] = this->AllowedIPs;

    #if defined(ENABLE_PLUGIN_WIREGUARD_DIAGNOSTICS)
    obj["route_cnt"] = this->wg_route_netif_count;
    obj["peer_idx"]  = this->wg_netif_peer_index;

    JsonObject endpointObj         = obj["endpoint"].to<JsonObject>();
    endpointObj["cfg"]             = this->Endpoint;
    endpointObj["fqdn"]            = this->Endpoint_Fqdn;
    endpointObj["port"]            = this->Endpoint_Port;
    endpointObj["resolved"]        = this->Endpoint_Fqdn_Resolved;
    endpointObj["last_dns_try_ms"] = this->Endpoint_Fqdn_LastResolveAttempt;
    endpointObj["resolved_ip"]     = ipaddr_ntoa(&this->Endpoint_Ip);

    JsonObject diagObj             = obj["diag"].to<JsonObject>();
    diagObj["last_connect_try_ms"] = this->LastConnectAttempt;
    diagObj["default_if"]          = netifName(netif_default);
    diagObj["selected_phys_if"]    = netifName(findPhysicalNetif());

    JsonObject wgObj = diagObj["wg_if"].to<JsonObject>();
    wgObj["name"]    = netifName(this->wg_netif);
    wgObj["up"]      = (this->wg_netif != nullptr) ? netif_is_up(this->wg_netif) : false;
    wgObj["link"]    = (this->wg_netif != nullptr) ? netif_is_link_up(this->wg_netif) : false;
    if (this->wg_netif != nullptr) {
        char ipStr[16];
        char maskStr[16];
        char gwStr[16];
        ip4addr_ntoa_r(ip_2_ip4(&this->wg_netif->ip_addr), ipStr, sizeof(ipStr));
        ip4addr_ntoa_r(ip_2_ip4(&this->wg_netif->netmask), maskStr, sizeof(maskStr));
        ip4addr_ntoa_r(ip_2_ip4(&this->wg_netif->gw), gwStr, sizeof(gwStr));
        wgObj["ip"]   = ipStr;
        wgObj["mask"] = maskStr;
        wgObj["gw"]   = gwStr;
    }

    JsonObject underlayObj = diagObj["underlay_if"].to<JsonObject>();
    struct netif* underlay = findPhysicalNetif();
    underlayObj["name"]    = netifName(underlay);
    underlayObj["up"]      = (underlay != nullptr) ? netif_is_up(underlay) : false;
    underlayObj["link"]    = (underlay != nullptr) ? netif_is_link_up(underlay) : false;
    char underlayIp[16];
    netifIp(underlay, underlayIp, sizeof(underlayIp));
    underlayObj["ip"] = underlayIp;

    JsonObject peerObj    = diagObj["peer"].to<JsonObject>();
    bool peerApiUsable    = (this->wg_netif != nullptr) && (this->wg_netif_peer_index != WIREGUARDIF_INVALID_INDEX);
    peerObj["api_usable"] = peerApiUsable;
    peerObj["index"]      = this->wg_netif_peer_index;
    if (peerApiUsable) {
        ip_addr_t currentIp = IPADDR4_INIT(0);
        u16_t currentPort   = 0;
        err_t peerState  = wireguardif_peer_is_up(this->wg_netif, this->wg_netif_peer_index, &currentIp, &currentPort);
        peerObj["state"] = peerState;
        peerObj["up"]    = (peerState == ERR_OK);
        peerObj["endpoint_ip"]   = ipaddr_ntoa(&currentIp);
        peerObj["endpoint_port"] = currentPort;

        Log.info(DebugPrint::Function::WireGuard, "getInfos peer api=%d idx=%u state=%d up=%d ep=%s:%u",
                 peerApiUsable ? 1 : 0, this->wg_netif_peer_index, peerState, (peerState == ERR_OK) ? 1 : 0,
                 ipaddr_ntoa(&currentIp), static_cast<unsigned>(currentPort));
    } else {
        peerObj["state"]         = ERR_ARG;
        peerObj["up"]            = false;
        peerObj["endpoint_ip"]   = "0.0.0.0";
        peerObj["endpoint_port"] = 0;

        Log.info(DebugPrint::Function::WireGuard, "getInfos peer api=%d idx=%u state=%d up=0 ep=0.0.0.0:0",
                 peerApiUsable ? 1 : 0, this->wg_netif_peer_index, ERR_ARG);
    }

    Log.info(DebugPrint::Function::WireGuard, "getInfos en=%d", this->cfg->enabled ? 1 : 0);
    Log.info(DebugPrint::Function::WireGuard, "getInfos con=%d", this->connected ? 1 : 0);
    Log.info(DebugPrint::Function::WireGuard, "getInfos ip=%s", this->cfg->interface_address.c_str());
    Log.info(DebugPrint::Function::WireGuard, "getInfos allowed=%s", this->AllowedIPs.c_str());
    Log.info(DebugPrint::Function::WireGuard, "getInfos route_cnt=%u", this->wg_route_netif_count);

    JsonArray routeArr = obj["routes"].to<JsonArray>();
    for (uint8_t i = 0; i < this->wg_route_netif_count; i++) {
        if (this->wg_route_netifs[i] == nullptr) {
            continue;
        }

        JsonObject routeObj = routeArr.add<JsonObject>();
        routeObj["idx"]     = i;
        routeObj["if"]      = String(this->wg_route_netifs[i]->name[0]) + String(this->wg_route_netifs[i]->name[1]) +
                              String(this->wg_route_netifs[i]->num);

        char ipStr[16];
        char maskStr[16];
        char gwStr[16];
        ip4addr_ntoa_r(ip_2_ip4(&this->wg_route_netifs[i]->ip_addr), ipStr, sizeof(ipStr));
        ip4addr_ntoa_r(ip_2_ip4(&this->wg_route_netifs[i]->netmask), maskStr, sizeof(maskStr));
        ip4addr_ntoa_r(ip_2_ip4(&this->wg_route_netifs[i]->gw), gwStr, sizeof(gwStr));
        routeObj["ip"]   = ipStr;
        routeObj["mask"] = maskStr;
        routeObj["gw"]   = gwStr;
        routeObj["up"]   = netif_is_up(this->wg_route_netifs[i]);
        routeObj["link"] = netif_is_link_up(this->wg_route_netifs[i]);

        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].idx=%u", i, i);
        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].if=%s", i, routeObj["if"].as<const char*>());
        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].ip=%s", i, ipStr);
        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].mask=%s", i, maskStr);
        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].gw=%s", i, gwStr);
        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].up=%d", i,
                 netif_is_up(this->wg_route_netifs[i]) ? 1 : 0);
        Log.info(DebugPrint::Function::WireGuard, "getInfos routes[%u].link=%d", i,
                 netif_is_link_up(this->wg_route_netifs[i]) ? 1 : 0);
    }

    constexpr uint8_t maxAllowedIpRoutes =
        (WGC_MAX_ALLOWED_IP_ROUTES < WIREGUARD_MAX_SRC_IPS) ? WGC_MAX_ALLOWED_IP_ROUTES : WIREGUARD_MAX_SRC_IPS;
    String allowedIpRoutes[maxAllowedIpRoutes];
    uint8_t allowedIpRouteCount = 0;
    if (parseAllowedIPs(this->AllowedIPs.c_str(), allowedIpRoutes, maxAllowedIpRoutes, allowedIpRouteCount)) {
        Log.info(DebugPrint::Function::WireGuard, "getInfos route_probe.count=%u", allowedIpRouteCount);
        JsonArray probeArr = obj["route_probe"].to<JsonArray>();
        for (uint8_t i = 0; i < allowedIpRouteCount; i++) {
            ip_addr_t routeIp;
            ip_addr_t routeMask;
            if (!parseCIDR(allowedIpRoutes[i], routeIp, routeMask)) {
                Log.info(DebugPrint::Function::WireGuard, "getInfos route_probe[%u] skipped: invalid CIDR '%s'", i,
                         allowedIpRoutes[i].c_str());
                continue;
            }

            ip4_addr_t probeIp4 = *ip_2_ip4(&routeIp);
            uint32_t mask       = lwip_ntohl(ip4_addr_get_u32(ip_2_ip4(&routeMask)));
            uint32_t hostBits   = (~mask);
            if (hostBits > 0) {
                uint32_t base  = lwip_ntohl(ip4_addr_get_u32(&probeIp4));
                uint32_t probe = base + 1;
                if ((probe & mask) == base) {
                    ip4_addr_set_u32(&probeIp4, lwip_htonl(probe));
                }
            }

            struct netif* selected = ip4_route(&probeIp4);

            char probeIpStr[16];
            ip4addr_ntoa_r(&probeIp4, probeIpStr, sizeof(probeIpStr));

            JsonObject probeObj  = probeArr.add<JsonObject>();
            probeObj["allowed"]  = allowedIpRoutes[i];
            probeObj["probe_ip"] = probeIpStr;
            if (selected != nullptr) {
                probeObj["if"] = String(selected->name[0]) + String(selected->name[1]) + String(selected->num);
            } else {
                probeObj["if"] = "none";
            }

            Log.info(DebugPrint::Function::WireGuard, "getInfos route_probe[%u].allowed=%s", i,
                     allowedIpRoutes[i].c_str());
            Log.info(DebugPrint::Function::WireGuard, "getInfos route_probe[%u].probe_ip=%s", i, probeIpStr);
            Log.info(DebugPrint::Function::WireGuard, "getInfos route_probe[%u].if=%s", i,
                     probeObj["if"].as<const char*>());
        }
    } else {
        Log.info(DebugPrint::Function::WireGuard, "getInfos route_probe skipped: AllowedIPs parse failed");
    }
    #endif
}

struct netif* WireGuardWrapper::findPhysicalNetif() {
    // find best interface for WireGuard
    struct netif* fallback = nullptr;

    for (struct netif* n = netif_list; n != nullptr; n = n->next) {
        // skip wireguard interface
        if (n->name[0] == 'w' && n->name[1] == 'g')
            continue;

        // the interface has to be UP and the link as well
        if (!netif_is_up(n) || !netif_is_link_up(n))
            continue;

        // it has to have a valid IP address
        if (ip4_addr_isany(netif_ip4_addr(n)))
            continue;

        // skip loopback adapter
        if (ip4_addr_isloopback(netif_ip4_addr(n)))
            continue;

        // prioritize ethernet: 'en'
        if (n->name[0] == 'e' && n->name[1] == 'n')
            return n;

        // fallback to WiFi
        if (n->name[0] == 's' && n->name[1] == 't')
            if (fallback == nullptr)
                fallback = n;

        // other interfaces are the last fallback
        if (fallback == nullptr)
            fallback = n;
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
    if (slashIndex == -1)
        return false;

    String ipPart = cidr.substring(0, slashIndex);
    if (!ipaddr_aton(ipPart.c_str(), &ip))
        return false;

    int prefixLength = cidr.substring(slashIndex + 1).toInt();
    if (prefixLength < 0 || prefixLength > 32)
        return false;

    uint32_t maskHostOrder = (prefixLength == 0) ? 0u : (0xFFFFFFFFu << (32 - prefixLength));

    ip4_addr_t subnet4;
    IP4_ADDR(&subnet4, (maskHostOrder >> 24) & 0xFF, (maskHostOrder >> 16) & 0xFF, (maskHostOrder >> 8) & 0xFF,
             maskHostOrder & 0xFF);
    ip_addr_copy_from_ip4(subnet, subnet4);

    // Validate that host bits are zero (network address only).
    const ip4_addr_t* ip4 = ip_2_ip4(&ip);
    uint32_t ipHostOrder  = lwip_ntohl(ip4_addr_get_u32(ip4));
    if ((ipHostOrder & ~maskHostOrder) != 0)
        return false;

    return true;
}

bool WireGuardWrapper::parseAllowedIPs(const String& allowedIps, String routes[], uint8_t maxRoutes,
                                       uint8_t& routeCount) {
    String normalized = allowedIps;
    normalized.replace(',', ' ');
    normalized.replace(';', ' ');
    normalized.replace('\n', ' ');
    normalized.replace('\r', ' ');
    normalized.trim();

    routeCount = 0;

    if (normalized.length() == 0) {
        return false;
    }

    int start = 0;
    while (start < normalized.length()) {
        while (start < normalized.length() && normalized[start] == ' ') {
            start++;
        }

        if (start >= normalized.length()) {
            break;
        }

        int end = start;
        while (end < normalized.length() && normalized[end] != ' ') {
            end++;
        }

        String token = normalized.substring(start, end);

        ip_addr_t unusedIp;
        ip_addr_t unusedMask;
        if (!parseCIDR(token, unusedIp, unusedMask)) {
            Log.error(DebugPrint::Function::WireGuard, "Invalid AllowedIPs CIDR token '%s'", token.c_str());
            return false;
        }

        if (routeCount >= maxRoutes) {
            Log.error(DebugPrint::Function::WireGuard, "Too many AllowedIPs entries (%u max)", maxRoutes);
            return false;
        }

        routes[routeCount++] = token;
        start                = end + 1;
    }

    return (routeCount > 0);
}

bool WireGuardWrapper::splitHostPort(const String& fqdn_port, String& fqdn, uint16_t& port) {
    fqdn = "";
    port = 0;

    if (fqdn_port.length() == 0)
        return false;

    int colonIndex = fqdn_port.lastIndexOf(':');
    if (colonIndex == -1)
        return false;

    fqdn = fqdn_port.substring(0, colonIndex);

    String portStr = fqdn_port.substring(colonIndex + 1);
    if (portStr.length() == 0)
        return false;

    int portInt = portStr.toInt();
    if (portInt <= 0 || portInt > 65535)
        return false;

    port = (uint16_t)portInt;

    return true;
}

#endif /*ENABLE_PLUGIN_WIREGUARD*/
