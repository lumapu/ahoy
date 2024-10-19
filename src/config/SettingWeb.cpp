//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingWeb.h"

SettingWeb::SettingWeb() {
    memset(this->customLink, 0, MaxLinkLength);
    memset(this->customLinkText, 0, MaxLinkNameLength);
}

const char* SettingWeb::getKey() {
    constexpr static const char* const key = "web";
    return key;
}

void SettingWeb::toJson(JsonObject obj, bool includePassword) {
    obj[F("cst_lnk")] = this->customLink;
    obj[F("cst_lnk_txt")] = this->customLinkText;
}

void SettingWeb::fromJson(JsonObject obj) {
    getChar(obj, F("cst_lnk"), this->customLink, MaxLinkLength);
    getChar(obj, F("cst_lnk_txt"), this->customLinkText, MaxLinkNameLength);
}
