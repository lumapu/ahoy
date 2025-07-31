//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingNrf.h"
#include "../hm/NrfRadio.hpp"

SettingNrf::SettingNrf()
    : enabled {false}
    , pinCs {DEF_NRF_CS_PIN}
    , pinCe {DEF_NRF_CE_PIN}
    , pinSclk {DEF_NRF_SCLK_PIN}
    , pinMiso {DEF_NRF_MISO_PIN}
    , pinMosi {DEF_NRF_MOSI_PIN}
    , pinIrq {DEF_NRF_IRQ_PIN}
{}

const char* SettingNrf::getKey() {
    constexpr static const char* const key = "nrf";
    return key;
}

SettingChanges::SettingChange SettingNrf::getChangeFlag() const {
    return SettingChange::Nrf;
}

void SettingNrf::setup() {
    if(!this->enabled)
        return;

    NrfRadio* radio = (NrfRadio*)this->sys->getRadio(Radio::Type::NRF);
    #if defined(SPI_HAL)
    radio->setup(
        this->pinMosi,
        this->pinMiso,
        this->pinSclk,
        this->pinCe,
        this->pinCs,
        this->pinIrq
    );
    #else
        #if defined(ESP32)
            #if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3
                #define SPI_CLASS SPIClass(HSPI)
            #else
                #define SPI_CLASS SPIClass(VSPI)
            #endif
            radio->setup(new SPI_CLASS,
            this->pinCe,
            this->pinCs,
            this->pinIrq);
        #endif
    #endif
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

    if(this->enabled) {
        std::unique_ptr<Radio> radio {new NrfRadio()};
        this->sys->addRadio(std::move(radio));
    } else {
        this->sys->removeRadio(Radio::Type::NRF);
    }
}
