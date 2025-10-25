//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SUN_EVENTS_HPP__
#define __SUN_EVENTS_HPP__

#pragma once

#include <cstdint>
#include <functional>
#include "../config/SettingSun.h"

class SunEvents {
    public: /* types */
        using OnSunEvent = std::function<void(uint32_t sunrise, uint32_t sunset, int16_t offsetMorning, int16_t offsetEvening)>;

    public:
        SunEvents();
        virtual ~SunEvents() = default;

        void setup(const SettingSun& config);
        void setCallbacks(OnSunEvent onUpdate, OnSunEvent onSunrise);

        void onTimeUpdate(uint32_t utcTimestamp);

        uint32_t getSunrise() const;
        uint32_t getSunset() const;
        uint32_t getSunriseWithOffset() const;
        uint32_t getSunsetWithOffset() const;

    private:
        void tickCalcSunrise();
        void calculateSunriseSunset(uint32_t utcTs, uint32_t offset, float lat, float lon);

    public:
        SettingSun config;
        uint32_t sunrise;
        uint32_t sunset;
        int32_t calculatedTimezoneOffset;

        OnSunEvent onUpdateCb;
        OnSunEvent onSunriseCb;
};

#endif /*__SUN_EVENTS_HPP__*/