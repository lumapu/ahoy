//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __IOTAFLASHER_HPP__
    #define __IOTAFLASHER_HPP__

    #include <cstdint>
    #include <cstdlib>

// Abstraction over ESP32 Update.* OTA API — injectable for tests.
class IOtaFlasher {
    public:
        virtual ~IOtaFlasher()                                = default;
        virtual bool begin(size_t totalSize)                  = 0;
        virtual size_t write(const uint8_t* data, size_t len) = 0;
        virtual bool end(bool evenIfPartial)                  = 0;
        virtual const char* errorString()                     = 0;
};

#endif /*__IOTAFLASHER_HPP__*/
