//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ESP32)
#include "SettingCmt.h"
#include "../hms/CmtRadio.hpp"

SettingCmt::SettingCmt()
    : enabled {false}
    , pinSclk {DEF_CMT_SCLK}
    , pinSdio {DEF_CMT_SDIO}
    , pinCsb {DEF_CMT_CSB}
    , pinFcsb {DEF_CMT_FCSB}
    , pinIrq {DEF_CMT_IRQ}
{}

const char* SettingCmt::getKey() {
    constexpr static const char* const key = "cmt";
    return key;
}

SettingChanges::SettingChange SettingCmt::getChangeFlag() const {
    return SettingChange::Cmt;
}

void SettingCmt::setup() {
    if(this->enabled) {
        CmtRadio* radio = (CmtRadio*)this->sys->getRadio(Radio::Type::CMT);
        radio->setup();
    }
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

    if(this->enabled) {
        std::unique_ptr<Radio> radio {new CmtRadio(this)};
        this->sys->addRadio(std::move(radio));
    } else {
        this->sys->removeRadio(Radio::Type::CMT);
    }
}
#endif /*ESP32*/