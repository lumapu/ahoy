//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __IDNSRESOLVER_HPP__
    #define __IDNSRESOLVER_HPP__

    #include <string>
    #include <cstdint>

// Abstraction over WiFi.hostByName() — injectable to avoid blocking DNS in tests.
class IDnsResolver {
    public:
        virtual ~IDnsResolver() = default;
        // Returns true on success; fills outIpv4 with host-byte-order IPv4 address.
        virtual bool resolve(const std::string& host, uint32_t& outIpv4) = 0;
};

#endif /*__IDNSRESOLVER_HPP__*/
