//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "plugins/zeroExport/Pid.hpp"

#include "utils/DebugPrint.hpp"

Pid::Pid()
    : W {0}
    , Wtol {0}
    , X {0}
    , E {0}
    , Esum {0}
    , Eold {0}

    , Kp {0}
    , Ki {0}
    , Kd {0}
    , LastTsp {0}

    , Ta {0}
    , Y {0} //
{
    mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(mutex);
}

void Pid::setup(int32_t w, int32_t wtol, uint8_t kp, uint8_t ki, uint8_t kd) {
    SemaphoreLock lock(mutex, MutexTimeoutSet);
    if (lock) {
        this->W    = w;
        this->Wtol = wtol;
        this->E    = 0;
        this->Esum = 0;
        this->Eold = 0;

        this->Kp = kp;
        this->Ki = ki;
        this->Kd = kd;

        this->LastTsp = millis();
        this->Ta      = 0;
    }
}

void Pid::loop() {
    int32_t x        = 0;
    unsigned long ta = 0;

    SemaphoreLock lock(mutex, MutexTimeoutGet);
    if (lock) {
        if (this->Ta == 0) {
            return;
        }
        x        = this->X;
        ta       = this->Ta;
        this->Ta = 0;
        Log.info(DebugPrint::Function::ZeroExport, "Pid::loop: x = %d, ta = %d", x, ta);

        if (ta <= 0)
            return;

        this->E = this->W - x;

        if ((-this->Wtol < this->E) && (this->E < this->Wtol)) {
            this->E = 0;
            Log.verbose(DebugPrint::Function::ZeroExport, "Pid::loop: limit E = %d because Wtol = %d", this->E,
                        this->Wtol);
        }

        int32_t yp = 0;
        if (this->Kp > 0)
            yp = this->Kp * -0.01 * this->E;

        int32_t yi = 0;
        if (this->Ki > 0) {
            this->Esum += E;
            if (-this->EsumMax > this->Esum) {
                this->Esum = -this->EsumMax;
                Log.verbose(DebugPrint::Function::ZeroExport, "Pid::loop: limit Esum = %d", this->Esum);
            }
            if (this->Esum > this->EsumMax) {
                this->Esum = this->EsumMax;
                Log.verbose(DebugPrint::Function::ZeroExport, "Pid::loop: limit Esum = %d", this->Esum);
            }
            yi = this->Ki * -0.001 * ta * this->Esum;
        }

        int32_t yd = 0;
        if (this->Kd > 0) {
            yd         = this->Kd * -0.001 * (this->E - this->Eold) / ta;
            this->Eold = E;
        }

        this->Y = yp + yi + yd;
        if ((-this->Ymin < this->Y) && (this->Y < this->Ymin)) {
            this->Y = 0;
        }
        if (-this->Ymax > this->Y) {
            this->Y = -this->Ymax;
            Log.verbose(DebugPrint::Function::ZeroExport, "Pid::loop: Y = %d limit to %d ", this->Y, -this->Ymax);
        }
        if (this->Y > this->Ymax) {
            this->Y = this->Ymax;
            Log.verbose(DebugPrint::Function::ZeroExport, "Pid::loop: Y = %d limit to %d ", this->Y, this->Ymax);
        }

        Log.info(DebugPrint::Function::ZeroExport, "Pid::loop: E = %d Yp = %d Yi = %d Yd = %d Y = %d", this->E, yp, yi,
                 yd, this->Y);
    }
}

// void Pid::setW(uint32_t w) { this->W = w; }

// void Pid::setWtol(uint32_t wTol) { this->Wtol = wTol; };

int32_t Pid::getX() { return this->X; }

void Pid::setX(int32_t x) {
    SemaphoreLock lock(mutex, MutexTimeoutSet);
    if (lock) {
        unsigned long tsp = millis();
        this->X           = x;
        this->Ta          = tsp - this->LastTsp;
        this->LastTsp     = tsp;
        Log.info(DebugPrint::Function::ZeroExport, "setX() X = %d, Ta = %d", this->X, this->Ta);
    }
}

int32_t Pid::getE() { return this->E; }

int32_t Pid::getY() { return this->Y; }

void Pid::setY(int32_t y) { this->Y = y; }
