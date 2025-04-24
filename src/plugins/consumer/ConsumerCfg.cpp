//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include <algorithm>
#include <cstring>

#include "ConsumerCfg.hpp"

ConsumerCfg::ConsumerCfg(uint8_t id)
    : id {id}
    , generation {0}

    , enabled {false}

    , pmId {0}
    , pmTarget {targetType::Sum}

    , type {consumerType::None}
    , refresh {5}

    , istwertValue {0}
    , istwertTsp {0}
    , power {0}

    , sollwertValue {0}
    , sollwertTsp {0}

    , previousTsp {0}

    , error {0}
    //    , lastRun {0}
//    , lastRefresh {0}
//    , wait {60000}

{
    memset(name, 0, MaxLengthName);

    memset(urlState, 0, MaxLengthUrl);
    memset(jsonPathState, 0, MaxLengthJsonpath);
    memset(jsonPathPercent, 0, MaxLengthJsonpath);
    memset(jsonPathPower, 0, MaxLengthCred);

    memset(urlSet, 0, MaxLengthCred);
    memset(varState, 0, MaxLengthJsonpath);
    memset(varPercent, 0, MaxLengthJsonpath);

//    memset(user, 0, MaxLengthUser);
//    memset(pass, 0, MaxLengthPass);
//    memset(cred, 0, MaxLengthCred);
}





#endif /*#if defined(PLUGIN_CONSUMER)*/