//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PID_HPP__
    #define __PID_HPP__

    #include <cstdint>

    #include "utils/SemaphoreLock.hpp"

class Pid {
    private:
        static constexpr TickType_t MutexTimeoutGet = 100; // ms
        static constexpr TickType_t MutexTimeoutSet = 50;  // ms
        static constexpr int32_t EsumMax            = 16000;
        static constexpr int32_t Ymin               = 5;
        static constexpr int32_t Ymax               = 16000;

    public:
        Pid();
        ~Pid() = default;

        void setup(int32_t w, int32_t wTol, uint8_t Kp, uint8_t Ki, uint8_t Kd);
        void loop();

        // void setW(uint32_t w);
        // void setWtol(uint32_t wTol);

        int32_t getX();
        void setX(int32_t x = 0);

        int32_t getE();

        int32_t getY();
        void setY(int32_t y = 0);

    private:
        int32_t W;
        int32_t Wtol;
        int32_t X;
        int32_t E;
        int32_t Esum;
        int32_t Eold;

        uint8_t Kp;
        uint8_t Ki;
        uint8_t Kd;

        unsigned long LastTsp;
        unsigned long Ta;
        int32_t Y;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

#endif /*__PID_HPP__*/