//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

    #include "config/plugins/display/SettingDisplay.h"

SettingDisplay::SettingDisplay()
    : type {0}
    , pwrSaveAtIvOffline {false}
    , screenSaver {1}
    , displayTimeControl {false}
    , displayOffTime {22 * 60}
    , displayOnTime {7 * 60}
    , graph_ratio {0}
    , graph_size {2}
    , rot {0} //, wakeUp {0}
              //, sleepAt {0}
    , contrast {140}
    , disp_data {PinDisabled}
    , disp_clk {PinDisabled}
    , disp_cs {PinDisabled}
    , disp_reset {PinDisabled}
    , disp_busy {PinDisabled}
    , disp_dc {PinDisabled}
    , pirPin {PinDisabled} {}

const char* SettingDisplay::getKey() {
    constexpr static const char* const key = "disp";
    return key;
}

SettingChanges::SettingChange SettingDisplay::getChangeFlag() const { return SettingChange::Display; }

void SettingDisplay::toJson(JsonObject obj, bool includePassword) {
    obj[F("type")]               = this->type;
    obj[F("pwrSafe")]            = (bool)this->pwrSaveAtIvOffline;
    obj[F("screenSaver")]        = this->screenSaver;
    obj[F("displayTimeControl")] = this->displayTimeControl;
    obj[F("displayOffTime")]     = this->displayOffTime;
    obj[F("displayOnTime")]      = this->displayOnTime;
    obj[F("graph_ratio")]        = this->graph_ratio;
    obj[F("graph_size")]         = this->graph_size;
    obj[F("rotation")]           = this->rot;
    // obj[F("wake")] = this->wakeUp;
    // obj[F("sleep")] = this->sleepAt;
    obj[F("contrast")] = this->contrast;
    obj[F("data")]     = this->disp_data;
    obj[F("clock")]    = this->disp_clk;
    obj[F("cs")]       = this->disp_cs;
    obj[F("reset")]    = this->disp_reset;
    obj[F("busy")]     = this->disp_busy;
    obj[F("dc")]       = this->disp_dc;
    obj[F("pirPin")]   = this->pirPin;
}

void SettingDisplay::fromJson(JsonObject obj, bool fromFile) {
    getVal<uint8_t>(obj, F("type"), &this->type);
    getVal<bool>(obj, F("pwrSafe"), &this->pwrSaveAtIvOffline);
    getVal<uint8_t>(obj, F("screenSaver"), &this->screenSaver);
    if (!obj[F("displayTimeControl")].isNull())
        getVal<bool>(obj, F("displayTimeControl"), &this->displayTimeControl);
    else if (fromFile)
        getVal<bool>(obj, F("nightOff"), &this->displayTimeControl);
    if (!obj[F("displayOffTime")].isNull())
        getVal<uint16_t>(obj, F("displayOffTime"), &this->displayOffTime);
    else if (fromFile)
        getVal<uint16_t>(obj, F("nightStart"), &this->displayOffTime);
    if (!obj[F("displayOnTime")].isNull())
        getVal<uint16_t>(obj, F("displayOnTime"), &this->displayOnTime);
    else if (fromFile)
        getVal<uint16_t>(obj, F("nightEnd"), &this->displayOnTime);
    if (this->displayOffTime >= 1440)
        this->displayOffTime = 22 * 60;
    if (this->displayOnTime >= 1440)
        this->displayOnTime = 7 * 60;
    getVal<uint8_t>(obj, F("graph_ratio"), &this->graph_ratio);
    getVal<uint8_t>(obj, F("graph_size"), &this->graph_size);
    getVal<uint8_t>(obj, F("rotation"), &this->rot);
    // getVal<uint16_t>(obj, F("wake"), &this->wakeUp);
    // getVal<uint16_t>(obj, F("sleep"), &this->sleepAt);
    getVal<uint8_t>(obj, F("contrast"), &this->contrast);
    getVal<uint8_t>(obj, F("data"), &this->disp_data);
    getVal<uint8_t>(obj, F("clock"), &this->disp_clk);
    getVal<uint8_t>(obj, F("cs"), &this->disp_cs);
    getVal<uint8_t>(obj, F("reset"), &this->disp_reset);
    getVal<uint8_t>(obj, F("busy"), &this->disp_busy);
    getVal<uint8_t>(obj, F("dc"), &this->disp_dc);
    getVal<uint8_t>(obj, F("pirPin"), &this->pirPin);
}

#endif /*ENABLE_PLUGIN_DISPLAY*/
