//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ESP32)
    #include "config/SettingEthernet.h"

SettingEthernet::SettingEthernet()
    : enabled {false}
    , pinCs {DEF_ETH_CS_PIN}
    , pinSclk {DEF_ETH_SCK_PIN}
    , pinMiso {DEF_ETH_MISO_PIN}
    , pinMosi {DEF_ETH_MOSI_PIN}
    , pinIrq {DEF_ETH_IRQ_PIN}
    , pinRst {DEF_ETH_RST_PIN} {}

const char* SettingEthernet::getKey() {
    constexpr static const char* const key = "eth";
    return key;
}

SettingChanges::SettingChange SettingEthernet::getChangeFlag() const { return SettingChange::Ethernet; }

void SettingEthernet::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]   = this->enabled;
    obj[F("cs")]   = this->pinCs;
    obj[F("sclk")] = this->pinSclk;
    obj[F("miso")] = this->pinMiso;
    obj[F("mosi")] = this->pinMosi;
    obj[F("irq")]  = this->pinIrq;
    obj[F("rst")]  = this->pinRst;
}

void SettingEthernet::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getVal<uint8_t>(obj, F("cs"), &this->pinCs);
    getVal<uint8_t>(obj, F("sclk"), &this->pinSclk);
    getVal<uint8_t>(obj, F("miso"), &this->pinMiso);
    getVal<uint8_t>(obj, F("mosi"), &this->pinMosi);
    getVal<uint8_t>(obj, F("irq"), &this->pinIrq);
    getVal<uint8_t>(obj, F("rst"), &this->pinRst);
}
#endif /*ESP32*/
