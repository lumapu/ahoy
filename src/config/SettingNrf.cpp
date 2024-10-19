//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingNrf.h"

SettingNrf::SettingNrf()
    : enabled {false}
    , pinCs {PinDisabled}
    , pinCe {PinDisabled}
    , pinSclk {PinDisabled}
    , pinMiso {PinDisabled}
    , pinMosi {PinDisabled}
    , pinIrq {PinDisabled}
{}

const char* SettingNrf::getKey() {
    constexpr static const char* const key = "nrf";
    return key;
}

void SettingNrf::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]        = this->enabled;
    obj[F("cs")]        = this->pinCs;
    obj[F("ce")]        = this->pinCe;
    obj[F("sclk")]      = this->pinSclk;
    obj[F("mosi")]      = this->pinMosi;
    obj[F("miso")]      = this->pinMiso;
    obj[F("irq")]       = this->pinIrq;
}

void SettingNrf::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getVal<uint8_t>(obj, F("cs"), &this->pinCs);
    getVal<uint8_t>(obj, F("ce"), &this->pinCe);
    getVal<uint8_t>(obj, F("sclk"), &this->pinSclk);
    getVal<uint8_t>(obj, F("mosi"), &this->pinMosi);
    getVal<uint8_t>(obj, F("miso"), &this->pinMiso);
    getVal<uint8_t>(obj, F("irq"), &this->pinIrq);
}
