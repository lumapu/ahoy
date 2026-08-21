//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ESPOTAFLASHER_HPP__
#define __ESPOTAFLASHER_HPP__

#include <Update.h>
#include "utils/HttpClient/platform/IOtaFlasher.hpp"

class EspOtaFlasher : public IOtaFlasher {
public:
    bool begin(size_t totalSize) override {
        return Update.begin(totalSize);
    }

    size_t write(const uint8_t* data, size_t len) override {
        return Update.write(const_cast<uint8_t*>(data), len);
    }

    bool end(bool evenIfPartial) override {
        return Update.end(evenIfPartial);
    }

    const char* errorString() override {
        return Update.errorString();
    }
};

#endif /*__ESPOTAFLASHER_HPP__*/
