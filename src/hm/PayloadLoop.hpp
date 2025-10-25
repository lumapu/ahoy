#ifndef __PAYLOAD_LOOP_HPP__
#define __PAYLOAD_LOOP_HPP__

#pragma once

#include "../core/Component.hpp"

#include "HmInverter.hpp"

class PayloadLoop : public Component {
    public: /* types */
        using Callback = std::function<void(uint8_t cmd, Inverter *iv)>;

    public:
        PayloadLoop()
            : Component(Type::PayloadLoop)
        {
            this->payloadQueue = xQueueCreate(25, sizeof(std::pair<Inverter*, uint8_t>));
        }

        void loop() override {
            std::pair<Inverter*, uint8_t> pair;
            if (xQueueReceive(this->payloadQueue, &pair, 0)) {
                Inverter *iv = pair.first;
                uint8_t cmd = pair.second;

                for(auto& listener : this->listeners) {
                    listener(cmd, iv);
                }
            }
        }

        void addListener(std::function<void(uint8_t cmd, Inverter *iv)> listener) {
            this->listeners.push_back(listener);
        }

        /*void removeListener(std::function<void(uint8_t cmd, Inverter *iv)> listener) {
            auto it = std::remove(this->listeners.begin(), this->listeners.end(), listener);
            if (it != this->listeners.end()) {
                this->listeners.erase(it);
            }
        }*/

        void queue(Inverter *iv, uint8_t cmd) {
            std::pair<Inverter*, uint8_t> pair(iv, cmd);
            xQueueSend(this->payloadQueue, &pair, 0);
        }

    private:
        QueueHandle_t payloadQueue;
        std::vector<Callback> listeners;
};

#endif // __PAYLOAD_LOOP_HPP__

