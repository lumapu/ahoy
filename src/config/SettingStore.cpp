//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_STORE)

#include "SettingStore.h"

SettingStore::SettingStore()
    : enabled {false}
    , mode {STORE::store_mode_t::STORE_MODE_NONE}
    , size {0}
    , i2cAddress {0}
{}

const char* SettingStore::getKey() {
    constexpr static const char* const key = "store";
    return key;
}

void SettingStore::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]   = this->enabled;
    obj[F("mode")] = (uint8_t)this->mode;
    obj[F("size")] = this->size;
    obj[F("i2cAddress")] = this->i2cAddress;
}

void SettingStore::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getVal<uint8_t>(obj, F("mode"), (uint8_t*)(&this->mode));
    getVal<uint16_t>(obj, F("size"), &this->size);
    getVal<uint8_t>(obj, F("i2cAddress"), &this->i2cAddress);
}

#endif /*UTIL_STORE*/