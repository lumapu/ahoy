//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __IMUTEX_HPP__
    #define __IMUTEX_HPP__

    #include <cstdint>

// Abstraction over FreeRTOS binary semaphore — injectable for tests.
class IMutex {
    public:
        virtual ~IMutex()                     = default;
        virtual bool lock(uint32_t timeoutMs) = 0;
        virtual void unlock()                 = 0;
};

// RAII lock guard for any IMutex implementation.
struct MutexLock {
        IMutex& m;
        bool held;
        explicit MutexLock(IMutex& m, uint32_t timeoutMs)
            : m(m)
            , held(m.lock(timeoutMs)) {}
        ~MutexLock() {
            if (held)
                m.unlock();
        }
        explicit operator bool() const { return held; }
};

#endif /*__IMUTEX_HPP__*/
