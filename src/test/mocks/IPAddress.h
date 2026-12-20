//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstdint>

class IPAddress {
    public:
        IPAddress() = default;
        IPAddress(uint32_t address)
            : mAddress(address) {}
        operator uint32_t() const { return mAddress; }

    private:
        uint32_t mAddress = 0;
};
