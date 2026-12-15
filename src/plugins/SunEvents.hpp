//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SUNEVENTS_HPP__
    #define __SUNEVENTS_HPP__

    #include <cstdint>
    #include <functional>

    #include "core/Component.hpp"

class SunEvents : public Component {
    public: /* types */
        using OnSunEvent =
            std::function<void(uint32_t sunrise, uint32_t sunset, int16_t offsetMorning, int16_t offsetEvening)>;

    public:
        SunEvents();
        virtual ~SunEvents() = default;

        void setup(const float lat, const float lon, const int16_t offsetSecMorning, const int16_t offsetSecEvening);
        void setCallbacks(OnSunEvent onUpdate, OnSunEvent onSunrise);
        uint32_t loop() override { return 0; }

        void onTimeUpdate(uint32_t utcTimestamp);

        uint32_t getSunrise() const;
        uint32_t getSunset() const;
        uint32_t getSunriseWithOffset() const;
        uint32_t getSunsetWithOffset() const;
        std::pair<uint32_t, uint32_t> getSunriseSunSetWithOffset() const;
        std::pair<uint32_t, uint32_t> getSunriseSunSet() const;

    private:
        void tickCalcSunrise();
        void calculateSunriseSunset(uint32_t utcTs, uint32_t offset, float lat, float lon);

    public:
        float lat;
        float lon;
        int16_t offsetSecMorning;
        int16_t offsetSecEvening;

        uint32_t sunrise;
        uint32_t sunset;
        int32_t calculatedTimezoneOffset;

        OnSunEvent onUpdateCb;
        OnSunEvent onSunriseCb;

        uint8_t idTimer;
        uint8_t idTimerMqtt;
};

#endif /*__SUNEVENTS_HPP__*/
