//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __COMM_QUEUE_H__
#define __COMM_QUEUE_H__

#include <array>
#include <functional>
#include "HmInverter.hpp"
#include "../utils/DebugPrint.hpp"

#if !defined(ESP32)
    #if !defined(vSemaphoreDelete)
        #define vSemaphoreDelete(a)
        #define xSemaphoreTake(a, b) { while(a) { yield(); } a = true; }
        #define xSemaphoreGive(a) { a = false; }
    #endif
#endif

class CommQueue {
    protected: /* types */
        static constexpr uint8_t DefaultAttempts = 5;
        static constexpr uint8_t MoreAttemptsAlarmData = 3;
        static constexpr uint8_t MoreAttemptsGridProfile = 0;
        static constexpr uint8_t QueueSize = 200;

    protected:
        struct QueueElement {
            Inverter *iv;
            uint8_t cmd;
            uint8_t attempts;
            uint8_t attemptsMax;
            uint32_t ts;
            bool isDevControl;
            uint32_t nextTryTs; // used for newer firmwares which need some time to apply dev control commands

            QueueElement()
                : iv {nullptr}
                , cmd {0}
                , attempts {0}
                , attemptsMax {0}
                , ts {0}
                , isDevControl {false}
                , nextTryTs {0}
            {}

            QueueElement(Inverter *iv, uint8_t cmd, bool devCtrl)
                : iv {iv}
                , cmd {cmd}
                , attempts {DefaultAttempts}
                , attemptsMax {DefaultAttempts}
                , ts {0}
                , isDevControl {devCtrl}
                , nextTryTs {0}
            {}

            QueueElement(const QueueElement&) = delete;

            QueueElement(QueueElement&& other) : QueueElement{} {
                this->swap(other);
            }

            void changeCmd(uint8_t cmd) {
                this->cmd = cmd;
                this->isDevControl = false;
            }

            void setTs(const uint32_t ts) {
                this->ts = ts;
            }

            void setAttempt() {
                if(this->attempts)
                    this->attempts--;
            }

            void incrAttempt(uint8_t attempts = 1) {
                int newAttempts = this->attempts + attempts;
                if(newAttempts < 0xff)
                    this->attempts = static_cast<uint8_t>(newAttempts);
                else
                    this->attempts = 0xff;

                if (this->attempts > this->attemptsMax)
                    this->attemptsMax = this->attempts;
            }

            QueueElement& operator=(const QueueElement&) = delete;

            QueueElement& operator = (QueueElement&& other) {
                this->swap(other);
                return *this;
            }

            void swap(QueueElement& other) {
                std::swap(this->iv, other.iv);
                std::swap(this->cmd, other.cmd);
                std::swap(this->attempts, other.attempts);
                std::swap(this->attemptsMax, other.attemptsMax);
                std::swap(this->ts, other.ts);
                std::swap(this->isDevControl, other.isDevControl);
                std::swap(this->nextTryTs, other.nextTryTs);
            }
        };

    public:
        CommQueue();
        ~CommQueue();
        void addImportant(Inverter *iv, uint8_t cmd);
        void add(Inverter *iv, uint8_t cmd);
        uint8_t getFillState(void) const;
        uint8_t getMaxFill(void) const;

    protected:
        inline bool hasPending(void) const {
            return this->pendingCount != 0;
        }

        void add(QueueElement q);
        void add(QueueElement *q, bool rstAttempts = false);
        void get(std::function<void(bool valid, QueueElement *q)> cb);
        void cmdReset(QueueElement *q);
        void cmdRequeue(QueueElement *q);

    private:
        void inc(uint8_t *ptr);
        void dec(uint8_t *ptr);

        bool isIncluded(const QueueElement *q);

    protected:
        std::array<QueueElement, QueueSize> queue;

    private:
        uint8_t wrPtr;
        uint8_t rdPtr;
        // Updated only while holding mutex. Reading this byte is used as a
        // cheap hint in Communication::loop() to avoid locking an empty queue.
        volatile uint8_t pendingCount;
        #if defined(ESP32)
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutex_buffer;
        #else
        bool mutex;
        #endif
};


#endif /*__COMM_QUEUE_H__*/
