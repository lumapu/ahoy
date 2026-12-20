//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_STORE)

    #include "config/SettingNvs.hpp"

SettingNvs::SettingNvs()
    : /*enabled {false}
    ,*/
    mode {Nvs::Mode::None}
    , size {0}
    , i2cAddress {0} {}

const char* SettingNvs::getKey() {
    constexpr static const char* const key = "store";
    return key;
}

SettingChanges::SettingChange SettingNvs::getChangeFlag() const { return SettingChange::Nvs; }

void SettingNvs::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]         = this->enabled;
    obj[F("mode")]       = (uint8_t)this->mode;
    obj[F("size")]       = this->size;
    obj[F("i2cAddress")] = this->i2cAddress;
}

void SettingNvs::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getVal<uint8_t>(obj, F("mode"), (uint8_t*)(&this->mode));
    getVal<uint16_t>(obj, F("size"), &this->size);
    getVal<uint8_t>(obj, F("i2cAddress"), &this->i2cAddress);
}

#endif /*ENABLE_UTIL_STORE*/
