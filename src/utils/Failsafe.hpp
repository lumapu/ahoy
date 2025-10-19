//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __FAILSAFE_HPP__
#define __FAILSAFE_HPP__

#pragma once
#include <Arduino.h>
#include <Preferences.h>

class Failsafe {
    private: /* types */
        static constexpr uint32_t MaxBootErrors = 5;
        static constexpr uint32_t BootStableMs  = 30000;
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1

    public:
        Failsafe();

        bool begin(const char* ns = "failsafe");
        bool shouldEnterFailsafe();
        void requestFailsafe();
        void clearFailsafeRequest();
        uint32_t getBootErrorCount() const;
        bool isFailsafeRequested() const;

    private:
        void markBootGood();
        void markBootFailed();
        static void _stableBootTask(void* param);

    private:
        Preferences prefs;
        uint32_t bootErrorCount;
        bool failsafeRequested;
        bool bootGoodFlag;
};

#endif /* __FAILSAFE_HPP__ */