//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPCLIENTBUFFERSTREAM_HPP__
#define __HTTPCLIENTBUFFERSTREAM_HPP__

#include <Stream.h>
#include <algorithm>

class BufferStream : public Stream {
    public:
        BufferStream(const uint8_t* data, size_t len)
            : data(data)
            , len(len)
            , pos(0)
        {}

        int available() override {
            return this->len - this->pos;
        }

        int read() override {
            return (this->pos < this->len) ? this->data[this->pos++] : -1;
        }

        size_t read(uint8_t* buf, size_t len) {
            size_t toRead = std::min(len, this->len - this->pos);
            memcpy(buf, this->data + this->pos, toRead);
            this->pos += toRead;
            return toRead;
        }

        int peek() override {
            return (this->pos < this->len) ? this->data[this->pos] : -1;
        }

        size_t write(uint8_t) override {
            return 0;
        }

    private:
        const uint8_t* data;
        size_t len;
        size_t pos;
};

#endif /*__HTTPCLIENTBUFFERSTREAM_HPP__*/
