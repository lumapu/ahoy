//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "plugins/SunEvents.hpp"
#include "utils/Scheduler.hpp"

// convert degrees and radians for sun calculation
#define SIN(x) (sin(radians(x)))
#define COS(x) (cos(radians(x)))
#define ASIN(x) (degrees(asin(x)))
#define ACOS(x) (degrees(acos(x)))

SunEvents::SunEvents()
    : Component(Component::Type::SunEvents)
    , sunrise {0}
    , sunset {0}
    , calculatedTimezoneOffset {0}
    , onUpdateCb {nullptr}
    , onSunriseCb {nullptr}

    , idTimer {Scheduler::InvalidTimerId}
    , idTimerMqtt {Scheduler::InvalidTimerId} {
    this->preventLoopCall = true; // no loop
}

void SunEvents::setup(const float lat, const float lon, const int16_t offsetSecMorning,
                      const int16_t offsetSecEvening) {
    this->lat              = lat;
    this->lon              = lon;
    this->offsetSecMorning = offsetSecMorning;
    this->offsetSecEvening = offsetSecEvening;
}

void SunEvents::setCallbacks(OnSunEvent onUpdate, OnSunEvent onSunrise) {
    this->onUpdateCb  = onUpdate;
    this->onSunriseCb = onSunrise;
}

void SunEvents::onTimeUpdate(uint32_t utcTimestamp) {
    if ((0 == this->sunrise) && (0.0 != this->lat) && (0.0 != this->lon)) {
        this->calculatedTimezoneOffset = (int8_t)((this->lon >= 0 ? this->lon + 7.5 : this->lon - 7.5) / 15) * 3600;
        tickCalcSunrise();
    }
}

uint32_t SunEvents::getSunrise() const { return this->sunrise; }

uint32_t SunEvents::getSunset() const { return this->sunset; }

uint32_t SunEvents::getSunriseWithOffset() const { return this->sunrise + this->offsetSecMorning; }

uint32_t SunEvents::getSunsetWithOffset() const { return this->sunset + this->offsetSecEvening; }
std::pair<uint32_t, uint32_t> SunEvents::getSunriseSunSetWithOffset() const {
    if (this->sunrise == 0 || this->sunset == 0)
        return {0, 0};
    return {this->sunrise + this->offsetSecMorning, this->sunset + this->offsetSecEvening};
}

std::pair<uint32_t, uint32_t> SunEvents::getSunriseSunSet() const { return {this->sunrise, this->sunset}; }

void SunEvents::tickCalcSunrise() {
    uint32_t timestamp = Timer.getTimestamp();
    if (this->sunrise == 0) // on boot/reboot calc sun values for current time
        calculateSunriseSunset(timestamp, this->calculatedTimezoneOffset, this->lat, this->lon);

    if (timestamp > (this->sunset +
                     this->offsetSecEvening)) // current time is past communication stop, calc sun values for next day
        calculateSunriseSunset(timestamp + 86400, this->calculatedTimezoneOffset, this->lat, this->lon);

    uint32_t nxtTrig =
        this->sunset + this->offsetSecEvening +
        60; // set next trigger to communication stop, +60 for safety that it is certain past communication stop
    Timer.cancelTimer(this->idTimer);
    this->idTimer = Timer.onceAt([this]() { tickCalcSunrise(); }, nxtTrig, "Sunrise");

    if (nullptr != this->onUpdateCb)
        this->onUpdateCb(this->sunrise, this->sunset, this->offsetSecMorning, this->offsetSecEvening);
    nxtTrig = this->sunrise + this->offsetSecMorning + 1; // one second safety to trigger correctly

    Timer.cancelTimer(this->idTimerMqtt);
    this->idTimerMqtt = Timer.onceAt(
        [this]() {
            if (nullptr != this->onSunriseCb)
                this->onSunriseCb(this->sunrise, this->sunset, this->offsetSecMorning, this->offsetSecEvening);
        },
        nxtTrig, "Sunrise MQTT"); // trigger on sunrise to update 'dis_night_comm'
}

void SunEvents::calculateSunriseSunset(uint32_t utcTs, uint32_t offset, float lat, float lon) {
    // Source: https://en.wikipedia.org/wiki/Sunrise_equation#Complete_calculation_on_Earth

    // Julian day since 1.1.2000 12:00
    double n_JulianDay = (utcTs + offset) / 86400 - 10957.0;
    // Mean solar time
    double J = n_JulianDay - lon / 360;
    // Solar mean anomaly
    double M = fmod((357.5291 + 0.98560028 * J), 360);
    // Equation of the center
    double C = 1.9148 * SIN(M) + 0.02 * SIN(2 * M) + 0.0003 * SIN(3 * M);
    // Ecliptic longitude
    double lambda = fmod((M + C + 180 + 102.9372), 360);
    // Solar transit
    double Jtransit = 2451545.0 + J + 0.0053 * SIN(M) - 0.0069 * SIN(2 * lambda);
    // Declination of the sun
    double delta = ASIN(SIN(lambda) * SIN(23.44));
    // Hour angle
    double omega = ACOS((SIN(-0.83) - SIN(lat) * SIN(delta)) / (COS(lat) * COS(delta)));
    // Calculate sunrise and sunset
    double Jrise = Jtransit - omega / 360;
    double Jset  = Jtransit + omega / 360;
    // Julian sunrise/sunset to UTC unix timestamp (days incl. fraction to seconds + unix offset 1.1.2000 12:00)
    this->sunrise = static_cast<uint32_t>((Jrise - 2451545.0) * 86400) +
                    946728000; // OPTIONAL: Add an offset of +-seconds to the end of the line
    this->sunset  = static_cast<uint32_t>((Jset - 2451545.0) * 86400) +
                    946728000; // OPTIONAL: Add an offset of +-seconds to the end of the line
}
