//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_WIREGUARD)

    #include "config/plugins/wireguard/SettingWireGuard.h"

SettingWireGuard::SettingWireGuard()
    : enabled {false}
    , interface_address {"0.0.0.0/0"}
    , interface_gateway {"0.0.0.0"}
    , interface_private_key {""}
    , interface_dns {"0.0.0.0"}
    , interface_mtu {1300}
    , peer_public_key {""}
    , peer_allowed_ips {"0.0.0.0/0"}
    , peer_endpoint {"fqdn:51820"}
    , peer_persistent_keepalive {25} {}

const char* SettingWireGuard::getKey() {
    constexpr static const char* const key = "wg";
    return key;
}

SettingChanges::SettingChange SettingWireGuard::getChangeFlag() const { return SettingChange::WireGuard; }

void SettingWireGuard::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"] = this->enabled;

    // Interface
    obj[F("interface_address")] = this->interface_address;
    obj[F("interface_gateway")] = this->interface_gateway;
    obj[F("interface_dns")]     = this->interface_dns;
    obj[F("interface_mtu")]     = this->interface_mtu;
    if (includePassword)
        obj[F("interface_private_key")] = this->interface_private_key;

    // Peer
    obj[F("peer_allowed_ips")]          = this->peer_allowed_ips;
    obj[F("peer_endpoint")]             = this->peer_endpoint;
    obj[F("peer_persistent_keepalive")] = this->peer_persistent_keepalive;
    if (includePassword)
        obj[F("peer_public_key")] = this->peer_public_key;
}

void SettingWireGuard::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "enabled", &this->enabled);
    // Interface
    getString(obj, "interface_address", this->interface_address);
    getString(obj, "interface_gateway", this->interface_gateway);
    getString(obj, "interface_private_key", this->interface_private_key);
    getString(obj, "interface_dns", this->interface_dns);
    getVal<uint16_t>(obj, "interface_mtu", &this->interface_mtu);
    // Peer
    getString(obj, "peer_public_key", this->peer_public_key);
    getString(obj, "peer_allowed_ips", this->peer_allowed_ips);
    getString(obj, "peer_endpoint", this->peer_endpoint);
    getVal<uint8_t>(obj, "peer_persistent_keepalive", &this->peer_persistent_keepalive);
}

#endif /*ENABLE_PLUGIN_WIREGUARD*/
