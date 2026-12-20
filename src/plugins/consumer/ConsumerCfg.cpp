//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CONSUMER)

    #include <algorithm>
    #include <cstring>

    #include "plugins/consumer/ConsumerCfg.hpp"

ConsumerCfg::ConsumerCfg(uint8_t id)
    : id {id}
    , pos {0}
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

    , error {0}
    , power {0}

    , costEnabled {false}
    , costMin {0.0}
    , costMax {0.0}

    , istwertTsp {0}
    , istwertValue {0}

    , sollwertTsp {0}
    , sollwertValue {0}

    , previousTsp {0} //    , lastRun {0}
//    , lastRefresh {0}
//    , wait {60000}

{
    //    memset(user, 0, MaxLengthUser);
    //    memset(pass, 0, MaxLengthPass);
    //    memset(cred, 0, MaxLengthCred);
}

#endif /*ENABLE_PLUGIN_CONSUMER*/
