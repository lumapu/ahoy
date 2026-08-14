//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __LED_HPP__
#define __LED_HPP__
#pragma once

#include <cstdint>
#include "../core/Component.hpp"
#include "../config/SettingLed.h"

#include "../appInterface.h"
#include "../hm/HmInverter.hpp"
#include "../publisher/mqtt/PubMqtt.hpp"

class Led : public Component {
    private: /* types */
        static constexpr uint32_t Timeout = 15000; // [ms]

    public:
        Led(IApp *app)
            : Component(Type::Led)
            , app { app }
            , config {}
            , timeout {0}
            , loopDivider {0}
        {
        }

        virtual ~Led() = default;

        void setup(const SettingLed& config) {
            this->config = config;

            uint8_t led_off = (this->config.highActive) ? 0 : 255;
            for(uint8_t i = 0; i < 3; i ++) {
                if (this->config.led[i] != DEF_PIN_OFF) {
                    pinMode(this->config.led[i], OUTPUT);
                    analogWrite(this->config.led[i], led_off);
                }
            }
        }

        void loop() {
            if(this->config.led[0] == DEF_PIN_OFF)
                return;

            
            if((++loopDivider & 0x3f) != 0)
                return;

            const uint32_t now = millis();
            if(this->timeout < now) {
                this->timeout = now + Timeout;
                uint8_t led_off = (this->config.highActive) ? 0 : 255;
                // turn off when no update was published within defined 'Timeout'
                analogWrite(this->config.led[0], led_off);
            }
        }

        void updateLed(Inverter* iv) {
            uint8_t led_off = (this->config.highActive) ? 0 : 255;
            uint8_t led_on = (this->config.highActive) ? (this->config.luminance) : (255-this->config.luminance);

            this->timeout = millis() + Timeout;
            if (this->config.led[0] != DEF_PIN_OFF) {
                if (Inverter::InverterStatus::Producing == iv->getStatus()) {
                    // turn on when at least one inverter is producing
                    analogWrite(this->config.led[0], led_on);
                }
            }

            if (this->config.led[1] != DEF_PIN_OFF) {
                #if defined(ENABLE_MQTT)
                app->getMqttInfos([this, &led_on, &led_off](const bool connected, const uint8_t reason, const uint32_t rx, const uint32_t tx, const uint32_t notConnected, const uint32_t publishDelay[]) {
                    if(connected && (reason == static_cast<uint8_t>(PubMqtt::DisconnectReason::USER_OK))) {
                        analogWrite(this->config.led[1], led_on);
                    } else {
                        analogWrite(this->config.led[1], led_off);
                    }
                });
                #endif
            }

            uint32_t timestamp = Timer.getTimestamp();
            if (this->config.led[2] != DEF_PIN_OFF) {
                auto [sunrise, sunset] = this->app->getSunEventsWithOffset();
                if((timestamp > sunset) || (timestamp < sunrise))
                    analogWrite(this->config.led[2], led_on);
                else
                    analogWrite(this->config.led[2], led_off);
            }
        }

    private:
        IApp* app;
        SettingLed config;

        uint32_t timeout;
	uint8_t loopDivider;
};

#endif /* __LED_HPP__ */
