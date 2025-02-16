//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include <algorithm>
#include <cstring>

#include "powermeterCfg.hpp"

powermeterCfg::powermeterCfg(uint8_t id)
    : id {id}

    , enabled {false}
    , type {powermeterType::None}
    , refresh {5}

//    , pm_peviousTsp {0}
//    , power {0}
//    , lastRun {0}
//    , lastRefresh {0}
//    , wait {60000}

{
    memset(name, 0, MaxLengthName);
    memset(url, 0, MaxLengthUrl);
    memset(jsonpath, 0, MaxLengthJsonpath);
    memset(user, 0, MaxLengthUser);
    memset(pass, 0, MaxLengthPass);
    memset(cred, 0, MaxLengthCred);
}





#endif /* #if defined(PLUGIN_POWERMETER) */