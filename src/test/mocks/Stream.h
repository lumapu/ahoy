//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

class Stream {
    public:
        virtual ~Stream()             = default;
        virtual int available()       = 0;
        virtual int read()            = 0;
        virtual int peek()            = 0;
        virtual size_t write(uint8_t) = 0;
};
