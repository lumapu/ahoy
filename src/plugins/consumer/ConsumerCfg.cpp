//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CONSUMER)



#include <algorithm>
#include <cstring>

#include "ConsumerCfg.hpp"



ConsumerCfg::ConsumerCfg(uint8_t id)
    : id {id}
    , generation {0}

    , enabled {false}
    , name {""}

    , pmId {0}
    , pmTarget {targetType::Sum}

    , type {consumerType::None}
    , refresh {5}

    , urlState {""}
    , jsonPathState {""}
    , jsonPathPercent {""}
    , jsonPathPower {""}

    , urlSet {""}
    , varState {""}
    , varPercent {""}

    , istwertValue {0}
    , istwertTsp {0}

    , sollwertValue {0}
    , sollwertTsp {0}

    , previousTsp {0}

    , error {0}
    , power {0}
    //    , lastRun {0}
//    , lastRefresh {0}
//    , wait {60000}

{
//    memset(user, 0, MaxLengthUser);
//    memset(pass, 0, MaxLengthPass);
//    memset(cred, 0, MaxLengthCred);
}



#endif /* #if defined(ENABLE_PLUGIN_CONSUMER) */