//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingCmt.h"

SettingCmt::SettingCmt()
    : enabled {false}
    , pinSclk {PinDisabled}
    , pinSdio {PinDisabled}
    , pinCsb {PinDisabled}
    , pinFcsb {PinDisabled}
    , pinIrq {PinDisabled}
{}

const char* SettingCmt::getKey() {
    constexpr static const char* const key = "cmt";
    return key;
}

void SettingCmt::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]   = (bool) this->enabled;
    obj[F("clk")]  = this->pinSclk;
    obj[F("dio")]  = this->pinSdio;
    obj[F("csb")]  = this->pinCsb;
    obj[F("fcsb")] = this->pinFcsb;
    obj[F("irq")]  = this->pinIrq;
}

void SettingCmt::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getVal<uint8_t>(obj, F("clk"), &this->pinSclk);
    getVal<uint8_t>(obj, F("dio"), &this->pinSdio);
    getVal<uint8_t>(obj, F("csb"), &this->pinCsb);
    getVal<uint8_t>(obj, F("fcsb"), &this->pinFcsb);
    getVal<uint8_t>(obj, F("irq"), &this->pinIrq);
}
