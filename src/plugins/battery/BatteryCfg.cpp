//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include <algorithm>
#include <cstring>

#include "BatteryCfg.hpp"

BatteryCfg::BatteryCfg(uint8_t id)
    : id {id}
    , generation {0}

    , enabled {false}
//    , type {PowermeterType::None}
//    , refresh {5}
//    , previousTsp {0}

//    , powerSum {0}
//    , powerL1 {0}
//    , powerL2 {0}
//    , powerL3 {0}
//    , powerNew {0}
//    , consum {0}
//    , deliver {0}
//    , lastRun {0}
//    , lastRefresh {0}
//    , wait {60000}

{
    memset(name, 0, MaxLengthName);
//    memset(url, 0, MaxLengthUrl);
//    memset(jsonPathPowerSum, 0, MaxLengthJsonPath);
//    memset(jsonPathPowerL1, 0, MaxLengthJsonPath);
//    memset(jsonPathPowerL2, 0, MaxLengthJsonPath);
//    memset(jsonPathPowerL3, 0, MaxLengthJsonPath);
//    memset(jsonPathConsum, 0, MaxLengthJsonPath);
//    memset(jsonPathDeliver, 0, MaxLengthJsonPath);
//    memset(user, 0, MaxLengthUser);
//    memset(pass, 0, MaxLengthPass);
//    memset(cred, 0, MaxLengthCred);
}

#endif /* #if defined(PLUGIN_POWERMETER) */