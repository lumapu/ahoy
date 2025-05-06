//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_I2C)

#include "SettingI2C.h"

SettingI2C::SettingI2C()
    : enabled {false}
//    , pinSDA {DEF_I2C_SDA_PIN}
//    , pinSCL {DEF_I2C_SCL_PIN}
    , pinSDA {PinDisabled}
    , pinSCL {PinDisabled}
    , freq {0U}
//    , pinMosi {DEF_ETH_MOSI_PIN}
//    , pinIrq {DEF_ETH_IRQ_PIN}
//    , pinRst {DEF_ETH_RST_PIN}
{}

const char* SettingI2C::getKey() {
    constexpr static const char* const key = "i2c";
    return key;
}

void SettingI2C::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]   = this->enabled;
    obj[F("pinSDA")] = this->pinSDA;
    obj[F("pinSCL")] = this->pinSCL;
    obj[F("freq")] = this->freq;
//    obj[F("mosi")] = this->pinMosi;
//    obj[F("irq")]  = this->pinIrq;
//    obj[F("rst")]  = this->pinRst;
}

void SettingI2C::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getVal<uint8_t>(obj, F("pinSDA"), &this->pinSDA);
    getVal<uint8_t>(obj, F("pinSCL"), &this->pinSCL);
    getVal<uint32_t>(obj, F("freq"), &this->freq);
//    getVal<uint8_t>(obj, F("mosi"), &this->pinMosi);
//    getVal<uint8_t>(obj, F("irq"), &this->pinIrq);
//    getVal<uint8_t>(obj, F("rst"), &this->pinRst);
}

#endif /*UTIL_I2C*/