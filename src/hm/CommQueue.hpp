//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __COMMQUEUE_HPP__
#define __COMMQUEUE_HPP__

#include <Arduino.h>
#include <array>
#include <functional>
#include "hm/HmInverter.hpp"
#include "utils/DebugPrint.hpp"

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
            HmPacketId pid;
            uint8_t sub;
            uint8_t attempts;
            uint8_t attemptsMax;
            uint32_t ts;
            uint32_t nextTryTs; // used for newer firmwares which need some time to apply dev control commands
            uint8_t expectedFrames;

            QueueElement()
                : iv {nullptr}
                , pid {HmPacketId::Undefined}
                , sub {0}
                , attempts {0}
                , attemptsMax {0}
                , ts {0}
                , nextTryTs {0}
                , expectedFrames {1}
            {}

            QueueElement(Inverter *iv, HmPacketId pid, uint8_t sub)
                : iv {iv}
                , pid {pid}
                , sub {sub}
                , attempts {DefaultAttempts}
                , attemptsMax {DefaultAttempts}
                , ts {0}
                , nextTryTs {0}
                , expectedFrames {1}
            {}

            QueueElement(const QueueElement&) = delete;

            QueueElement(QueueElement&& other) : QueueElement{} {
                this->swap(other);
            }

            void changeCmd(uint8_t sub) {
                this->sub = sub;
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
                std::swap(this->pid, other.pid);
                std::swap(this->sub, other.sub);
                std::swap(this->attempts, other.attempts);
                std::swap(this->attemptsMax, other.attemptsMax);
                std::swap(this->ts, other.ts);
                std::swap(this->nextTryTs, other.nextTryTs);
                std::swap(this->expectedFrames, other.expectedFrames);
            }
        };

    public:
        CommQueue();
        ~CommQueue();
        void addPriorityCommand(Inverter *iv,  HmPacketId pid, uint8_t sub);
        void addCommand(Inverter *iv,  HmPacketId pid, uint8_t sub);

    protected:
        uint8_t getPendingCount() const;
        uint8_t getQueueSize() const;
        inline bool hasPending(void) const {
            return this->pendingCount != 0;
        }

        void add(QueueElement q);
        void add(QueueElement *q, bool rstAttempts = false);
        void get(std::function<void(QueueElement *q)> cb);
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
        volatile uint8_t pendingCount; // updated only while holding mutex
        #if defined(ESP32)
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutex_buffer;
        #else
        bool mutex;
        #endif
};

#endif /*__COMMQUEUE_HPP__*/
