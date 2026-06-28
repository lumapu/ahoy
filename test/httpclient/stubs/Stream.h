#pragma once
// Minimal Arduino Stream stub for PC compilation of HttpClientBufferStream.hpp
#include <cstdint>
#include <cstdlib>

class Stream {
public:
    virtual int    available() = 0;
    virtual int    read() = 0;
    virtual int    peek() = 0;
    virtual size_t write(uint8_t) = 0;
    virtual ~Stream() = default;
};
