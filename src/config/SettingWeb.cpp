//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingWeb.h"

SettingWeb::SettingWeb()
    : customLink("")
    ,  customLinkText("")
{
}

const char* SettingWeb::getKey() {
    constexpr static const char* const key = "web";
    return key;
}

SettingChanges::SettingChange SettingWeb::getChangeFlag() const {
    return SettingChange::Web;
}

void SettingWeb::toJson(JsonObject obj, bool includePassword) {
    obj[F("cst_lnk")] = this->customLink;
    obj[F("cst_lnk_txt")] = this->customLinkText;
}

void SettingWeb::fromJson(JsonObject obj, bool fromFile) {
    getString(obj, F("cst_lnk"), this->customLink);
    getString(obj, F("cst_lnk_txt"), this->customLinkText);
}
