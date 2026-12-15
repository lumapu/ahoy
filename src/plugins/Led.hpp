//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __LED_HPP__
    #define __LED_HPP__

    #include <cstdint>
    #include "core/Component.hpp"
    #include "config/SettingLed.h"

    #include "appInterface.h"
    #include "hm/HmInverter.hpp"
    #include "publisher/mqtt/PubMqtt.hpp"

class Led : public Component {
    private:                                       /* types */
        static constexpr uint32_t Timeout = 15000; // [ms]

    public:
        Led(IApp& app, HmSystem& sys)
            : Component(Type::Led)
            , app {app}
            , sys {sys}
            , config {}
            , idTimer {Scheduler::InvalidTimerId} {
            this->preventLoopCall = true; // has timer loop
        }

        // delete copy constructor
        Led(const Led&)            = delete;
        Led& operator=(const Led&) = delete;

        virtual ~Led() = default;

        void setup(const SettingLed& config, uint16_t interval) {
            this->config = config;

            // run timer only every 3rd inverter loop
            this->idTimer = Timer.cancelTimer(this->idTimer);
            if (this->config.led[0] != DEF_PIN_OFF || this->config.led[1] != DEF_PIN_OFF ||
                this->config.led[2] != DEF_PIN_OFF) {
                this->idTimer = Timer.every([this]() { innerLoop(); }, interval * 3, "Led");
            }

            uint8_t led_off = (this->config.highActive) ? 0 : 255;
            for (uint8_t i = 0; i < 3; i++) {
                if (this->config.led[i] != DEF_PIN_OFF) {
                    pinMode(this->config.led[i], OUTPUT);
                    analogWrite(this->config.led[i], led_off);
                }
            }
        }
        uint32_t loop() { return 0; } // unused and not called

        void innerLoop() {
            uint8_t led_off = (this->config.highActive) ? 0 : 255;
            uint8_t led_on  = (this->config.highActive) ? (this->config.luminance) : (255 - this->config.luminance);

            bool ivIsOn = false;
            sys.loopThroughInverters([this, &ivIsOn](Inverter* iv) {
                if (Inverter::InverterStatus::Producing == iv->getStatus())
                    ivIsOn = true;
            });

            if (ivIsOn && this->config.led[0] != DEF_PIN_OFF) {
                // turn on when at least one inverter is producing
                analogWrite(this->config.led[0], led_on);
            }

            if (this->config.led[1] != DEF_PIN_OFF) {
    #if defined(ENABLE_MQTT)
                app.getMqttInfos([this, &led_on, &led_off](const bool connected, const uint8_t reason,
                                                           const uint32_t rx, const uint32_t tx,
                                                           const uint32_t notConnected, const uint32_t publishDelay[]) {
                    if (connected && (reason == static_cast<uint8_t>(PubMqtt::DisconnectReason::USER_OK))) {
                        analogWrite(this->config.led[1], led_on);
                    } else {
                        analogWrite(this->config.led[1], led_off);
                    }
                });
    #endif
            }

            uint32_t timestamp = Timer.getTimestamp();
            if (this->config.led[2] != DEF_PIN_OFF) {
                const auto [sunrise, sunset] = this->app.getSunriseSunSetWithOffset();
                if ((timestamp > sunset) || (timestamp < sunrise))
                    analogWrite(this->config.led[2], led_on);
                else
                    analogWrite(this->config.led[2], led_off);
            }
        }

    private:
        IApp& app;
        HmSystem& sys;
        SettingLed config;
        uint8_t idTimer;
};

#endif /*__LED_HPP__*/
