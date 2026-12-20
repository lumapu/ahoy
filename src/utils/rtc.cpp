//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTC)

    #include "utils/rtc.h"

    #include <Wire.h>

    #include "utils/i2c.h"
    #include "utils/DebugPrint.hpp"

RTC& RTC::instance() {
    static RTC instance;
    return instance;
}

bool RTC::init() {
    if (I2C::instance().lock(portMAX_DELAY)) {
        uint8_t result = this->_rtc.begin();
        I2C::instance().unlock();
        if (!result)
            Log.error(DebugPrint::Function::System, "RTC.init: failed.");
        if (result == true)
            this->useRtc = true;
        return result;
    }
    Log.error(DebugPrint::Function::System, "RTC.init: I2C lock timeout.");
    return false;
}

uint32_t RTC::getTimestamp() {
    if (!this->useRtc == true)
        return 0;
    if (I2C::instance().lock(portMAX_DELAY)) {
        bool lostPower = this->_rtc.lostPower();
        if (lostPower) {
            I2C::instance().unlock();
            Log.info(DebugPrint::Function::System, "RTC.getTimestamp: no valid time.");
            return 0;
        }
        DateTime now = this->_rtc.now();
        I2C::instance().unlock();
        uint32_t timestamp = now.unixtime();
        return timestamp;
    }
    Log.error(DebugPrint::Function::System, "RTC.getTimestamp: I2C lock timeout.");
    return 0;
}

bool RTC::setTimestamp(const uint32_t timestamp) {
    if (!this->useRtc == true)
        return false;
    if (I2C::instance().lock(portMAX_DELAY)) {
        this->_rtc.adjust(DateTime(timestamp));
        I2C::instance().unlock();
        Log.info(DebugPrint::Function::System, "RTC.setTimestamp: %d", timestamp);
        return true;
    }
    Log.error(DebugPrint::Function::System, "RTC.setTimestamp: I2C lock timeout.");
    return false;
}

tm RTC::getTime() {
    struct tm timeinfo;
    if (!this->useRtc == true)
        return timeinfo;
    if (I2C::instance().lock(portMAX_DELAY)) {
        bool lostPower = this->_rtc.lostPower();
        if (lostPower) {
            I2C::instance().unlock();
            Log.info(DebugPrint::Function::System, "RTC.getTimestamp: no valid time.");
            return timeinfo;
        }
        DateTime now = this->_rtc.now();
        I2C::instance().unlock();
        timeinfo.tm_year = now.year() - 1900;
        timeinfo.tm_mon  = now.month() - 1;
        timeinfo.tm_mday = now.day();
        timeinfo.tm_hour = now.hour();
        timeinfo.tm_min  = now.minute();
        timeinfo.tm_sec  = now.second();
        Log.info(DebugPrint::Function::System, "RTC.getTimestamp: %d-%d-%d %d:%d:%d", timeinfo.tm_year, timeinfo.tm_mon,
                 timeinfo.tm_mday, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        return timeinfo;
    }
    Log.error(DebugPrint::Function::System, "RTC.getTime: I2C lock timeout.");
    return timeinfo;
}

bool RTC::setTime(const struct tm* timeinfo) {
    if (!this->useRtc == true)
        return false;
    DateTime dt(static_cast<uint16_t>(timeinfo->tm_year + 1900), static_cast<uint8_t>(timeinfo->tm_mon + 1),
                static_cast<uint8_t>(timeinfo->tm_mday), static_cast<uint8_t>(timeinfo->tm_hour),
                static_cast<uint8_t>(timeinfo->tm_min), static_cast<uint8_t>(timeinfo->tm_sec));
    if (I2C::instance().lock(portMAX_DELAY)) {
        this->_rtc.adjust(dt);
        I2C::instance().unlock();
        Log.info(DebugPrint::Function::System, "RTC.getTimestamp: %d-%d-%d %d:%d:%d", timeinfo->tm_year,
                 timeinfo->tm_mon, timeinfo->tm_mday, timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec);
        return true;
    }
    Log.error(DebugPrint::Function::System, "RTC.setTime: I2C lock timeout.");
    return false;
}

float RTC::getTemperature() {
    if (!this->useRtc == true)
        return -273.15f;
    if (I2C::instance().lock(portMAX_DELAY)) {
        float temperature = this->_rtc.getTemperature();
        I2C::instance().unlock();
        Log.info(DebugPrint::Function::System, "RTC.getTemperature: %.2f", temperature);
        return temperature;
    }
    Log.error(DebugPrint::Function::System, "RTC.getTemperature: I2C lock timeout.");
    return -273.15f;
}

// Read RTC diagnostics only on demand from the I2C settings page.
bool RTC::readDiagnostics(uint32_t& timestamp, float& temperature, bool& lostPower, bool& eepromFound) {
    if (!this->useRtc || !I2C::instance().lock(pdMS_TO_TICKS(200)))
        return false;

    lostPower   = this->_rtc.lostPower();
    timestamp   = this->_rtc.now().unixtime();
    temperature = this->_rtc.getTemperature();
    Wire.beginTransmission(0x57); // Optional EEPROM: address ACK only, no read/write
    eepromFound = (Wire.endTransmission() == 0);
    I2C::instance().unlock();
    return true;
}

bool RTC::isAvailable() const { return this->useRtc; }

#endif /*ENABLE_UTIL_RTC*/
