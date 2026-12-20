//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

    #include "plugins/display/Display_Oled.h"

    #if defined(DISPLAY_OLED_USED)

        #include "plugins/display/imagedata.h"
        #include "plugins/display/font/OledFontLarge.h"
        #include "version.h"

        #ifdef AHOY_MULTILINGUAL

struct OledTexts {
        const char* offline;
        const char* online;
        const char* noWifi;
        const char* today;
        const char* total;
};

// Status lines use the built-in 5x7 font (6 pixels per character).
inline constexpr OledTexts OledCatalog[] = {{"offline", "Inv. online", "Network not connected", "Day", "Total"},
                                            {"aus", "WR aktiv", "Netzwerk getrennt", "Tag", "Gesamt"},
                                            {"hors ligne", "Ond. en ligne", "reseau deconnecte", "Jour", "Total"},
                                            {"offline", "Omv. online", "geen netwerk", "Vandaag", "Totaal"}};
        #endif

// pixel shift offsets (x, y), burn-in protection
static const int8_t Shift[9][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

bool DisplayOled::initI2c(bool sh1106, uint8_t addr) {
    mOk = mOled.beginI2c(addr, sh1106);
    finishInit();
    return mOk;
}

bool DisplayOled::initSpi(int8_t cs, int8_t dc, int8_t rst, int8_t clk, int8_t mosi) {
    mOk = mOled.beginSpi(cs, dc, rst, clk, mosi);
    finishInit();
    return mOk;
}

void DisplayOled::finishInit() {
    if (!mOk)
        return;

    mOled.setFlip(mFlip);
    mOled.setContrast(mContrast);
    mLastMotion = mLastOnline = millis();
    boot();
    mOled.setPower(mActive);
}

void DisplayOled::config(uint8_t rotation, bool powerSave, bool pixelShift, uint8_t contrast) {
    mFlip       = (2 == (rotation & 3));
    mPowerSave  = powerSave;
    mPixelShift = pixelShift;
    mContrast   = contrast;

    if (mOk) {
        mOled.setFlip(mFlip);
        mOled.setContrast(mContrast);
        mDirty = true;
    }
}

        #ifdef AHOY_MULTILINGUAL
void DisplayOled::setLanguage(const std::string& language) {
    const uint8_t index = language == "de" ? 1 : language == "fr" ? 2 : language == "nl" ? 3 : 0;
    if (mLanguageIndex != index) {
        mLanguageIndex = index;
        mDirty         = true;
    }
}

        #endif

void DisplayOled::setMotionSensor(int8_t pirPin) {
    mPirPin = pirPin;
    if (mPirPin >= 0)
        pinMode(mPirPin, INPUT);
}

void DisplayOled::setDisplayTimeControl(bool enabled, uint16_t startMinutes, uint16_t endMinutes) {
    mDisplayTimeControl = enabled;
    mDisplayOffTime     = startMinutes;
    mDisplayOnTime      = endMinutes;
}

void DisplayOled::setData(float power, float yieldDay, float yieldTotal, uint8_t nrProducing, const String& ip,
                          bool online, const String& name, int8_t wifiRssi, int8_t radioRssi) {
    if (mHasData && (power == mData.power) && (yieldDay == mData.yieldDay) && (yieldTotal == mData.yieldTotal) &&
        (nrProducing == mData.nrProducing) && (online == mData.online) && (wifiRssi == mData.wifiRssi) &&
        (radioRssi == mData.radioRssi) && (ip == mData.ip) && (name == mData.name))
        return;

    mData    = Data {power, yieldDay, yieldTotal, nrProducing, online, wifiRssi, radioRssi, ip, name};
    mHasData = true;
    mDirty   = true;
}

void DisplayOled::loop() {
    if (!mOk)
        return;

    const uint32_t now = millis();

    if (mDisplayTimeControl && mDisplayOffTime != mDisplayOnTime) {
        const time_t timestamp = time(nullptr);
        if (timestamp > 1700000000) {
            struct tm localTime;
            localtime_r(&timestamp, &localTime);
            const uint16_t minute  = localTime.tm_hour * 60 + localTime.tm_min;
            const bool inOffPeriod = (mDisplayOffTime < mDisplayOnTime)
                                         ? (minute >= mDisplayOffTime && minute < mDisplayOnTime)
                                         : (minute >= mDisplayOffTime || minute < mDisplayOnTime);
            if (inOffPeriod) {
                setActive(false);
                return;
            }
        }
    }

    // switch off after inverters were offline for a while
    if (mPowerSave) {
        if (mData.nrProducing > 0)
            mLastOnline = now;
        else if ((now - mLastOnline) > TimeoutMs) {
            setActive(false);
            return;
        }
    }

    if (motionActive()) {
        mLastMotion = now;
        setActive(true);
    } else if ((now - mLastMotion) > TimeoutMs)
        setActive(false);

    if (!mActive || !mHasData)
        return;

    const uint8_t step  = mPixelShift ? ((now / PixelShiftMs) % 9) : 0;
    const bool showName = ((now / TimeoutMs) & 1);
    if ((step != mShiftStep) || (showName != mShowName)) {
        mShiftStep = step;
        mShowName  = showName;
        mDirty     = true;
    }

    if (!mDirty || ((now - mLastDraw) < MinDrawIntervalMs))
        return;

    mDirty    = false;
    mLastDraw = now;
    render();
    mOled.flush();
}

void DisplayOled::setActive(bool on) {
    if (on == mActive)
        return;

    mActive = on;
    mOled.setPower(on);
    if (on)
        mDirty = true;
}

bool DisplayOled::motionActive() const { return (mPirPin < 0) ? true : (HIGH == digitalRead(mPirPin)); }

void DisplayOled::boot() {
    const char* lines[] = {"Ahoy DTU", "ahoydtu.de", VERSION_STRING};
    const int16_t y[]   = {7, 29, 51};

    mOled.clear();
    mOled.bitmap(64, 0, logo_64x64, 64, 64);
    for (uint8_t i = 0; i < 3; i++)
        mOled.text((64 - OledDriver::textWidth(lines[i])) / 2, y[i], lines[i]);
    mOled.flush();
}

void DisplayOled::render() {
    const int16_t dx = Shift[mShiftStep][0];
    const int16_t dy = Shift[mShiftStep][1];
        #ifdef AHOY_MULTILINGUAL
    const auto& texts = OledCatalog[mLanguageIndex];
    char buf[32];
        #else
    char buf[20];
        #endif

    auto put = [&](int16_t x, int16_t y, const char* str, const OledFont* font = nullptr) {
        mOled.text(x + dx, y + dy, str, font);
    };
    // x position to center a string in a region
    auto mid = [](int16_t x, int16_t w, const char* str, const OledFont* font = nullptr) -> int16_t {
        return x + (w - OledDriver::textWidth(str, font)) / 2;
    };
    // label left, value centered, unit right
    auto yield = [&](int16_t y, const char* label, float val, const char* unit, const char* unitBig, uint8_t decimals) {
        char value[16];
        if (val >= 10000) {
            snprintf(value, sizeof(value), "%.*f", decimals, val / 1000.0f);
            unit = unitBig;
        } else
            snprintf(value, sizeof(value), "%.0f", val);

        snprintf(buf, sizeof(buf), "%s:", label);
        put(2, y + 1, buf);
        put(mid(0, 128, value), y + 1, value);
        put(128 - OledDriver::textWidth(unit) - 2, y + 1, unit);
    };

    mOled.clear();

    // header
    const char* header = mData.ip.c_str();
    if (!mData.online)
        #ifdef AHOY_MULTILINGUAL
        header = texts.noWifi;
        #else
        header = STR_NO_WIFI;
        #endif
    else if (mShowName && (mData.name.length() > 0))
        header = mData.name.c_str();
    put(mid(0, 128, header), 1, header);

    // power
    if (mData.power >= 10000)
        snprintf(buf, sizeof(buf), "%.1f kW", mData.power / 1000.0f);
    else if (mData.power > 0)
        snprintf(buf, sizeof(buf), "%.0f W", mData.power);
    else
        #ifdef AHOY_MULTILINGUAL
        snprintf(buf, sizeof(buf), "%s", texts.offline);
    const OledFont* powerFont = OledDriver::textWidth(buf, &OledFontLarge) <= 106 ? &OledFontLarge : nullptr;
    put(mid(10, 108, buf, powerFont), powerFont ? 10 + (24 - powerFont->ascent) / 2 : 19, buf, powerFont);
        #else
        snprintf(buf, sizeof(buf), "%s", STR_OFFLINE);
    put(mid(10, 108, buf, &OledFontLarge), 10 + (24 - OledFontLarge.ascent) / 2, buf, &OledFontLarge);
        #endif

    // signal bars
    drawBars(2 + dx, 12 + dy, mData.wifiRssi, false);
    drawBars(121 + dx, 12 + dy, mData.radioRssi, true);

        #ifdef AHOY_MULTILINGUAL
    yield(34, texts.today, mData.yieldDay, "Wh", "kWh", 1);
    yield(44, texts.total, mData.yieldTotal, "kWh", "MWh", 2);

    // inverter status
    if (mData.nrProducing > 0)
        snprintf(buf, sizeof(buf), "%u %s", static_cast<unsigned>(mData.nrProducing), texts.online);
    else if (mData.name.length() > 0)
        snprintf(buf, sizeof(buf), "%s ", mData.name.c_str());
    else
        snprintf(buf, sizeof(buf), "%s", texts.offline);
    put(mid(0, 128, buf), 55, buf);
        #else
    yield(34, STR_TODAY, mData.yieldDay, "Wh", "kWh", 1);
    yield(44, STR_TOTAL, mData.yieldTotal, "kWh", "MWh", 2);

    // inverter status
    if (mData.nrProducing > 0)
        snprintf(buf, sizeof(buf), "%d Inverter %s", mData.nrProducing, STR_ONLINE);
    else if (mData.name.length() > 0)
        snprintf(buf, sizeof(buf), "%s ", mData.name.c_str());
    else
        snprintf(buf, sizeof(buf), "%s", STR_OFFLINE);
    put(mid(0, 128, buf), 55, buf);
        #endif
}

// four bars (1..4 px wide) stacked bottom up, growing towards the screen center
void DisplayOled::drawBars(int16_t x, int16_t y, int8_t dBm, bool growLeft) {
    // RX RSSI (right): thresholds adapted for CMT/NRF reception; keep WiFi unchanged.
    const uint8_t active = growLeft ? ((dBm >= -55)   ? 4
                                       : (dBm >= -65) ? 3
                                       : (dBm >= -75) ? 2
                                       : (dBm >= -85) ? 1
                                                      : 0)
                                    : ((dBm > -50)   ? 4
                                       : (dBm > -60) ? 3
                                       : (dBm > -70) ? 2
                                       : (dBm > -80) ? 1
                                                     : 0);

    for (uint8_t i = 0; i < active; i++) {
        const int16_t w = i + 1;
        mOled.fillRect(growLeft ? (x + 4 - w) : x, y + 20 - (i + 1) * 5, w, 4);
    }
}

    #endif /*DISPLAY_OLED_USED*/

#endif /*ENABLE_PLUGIN_DISPLAY*/
