//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <ESPAsyncWebServer.h>

// Effective color theme of a request: the cookie "theme=dark|bright", which the
// browser sets with the toggle icon, overrides the device setting (sys.darkMode).
inline bool themeIsDark(AsyncWebServerRequest* request, bool deviceDefault) {
    if ((nullptr == request) || !request->hasHeader("Cookie"))
        return deviceDefault;

    const String c = request->header("Cookie");
    if (c.indexOf("theme=dark") >= 0)
        return true;
    if (c.indexOf("theme=bright") >= 0)
        return false;
    return deviceDefault;
}
