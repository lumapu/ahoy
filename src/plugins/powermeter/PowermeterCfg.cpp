//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)



#include <algorithm>
#include <cstring>

#include "plugins/powermeter/PowermeterCfg.hpp"



PowermeterCfg::PowermeterCfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}

    , name {""}

    , state {state_t::NONE}
    , errorState {0}

    , type {PowermeterType::None}
    , refresh {5}
    , previousTsp {0}
    , wait {0}

    , url {""}

    , user {""}
    , pass {""}
    , cred {""}

    , jsonPathPowerSum {""}
    , jsonPathPowerL1 {""}
    , jsonPathPowerL2 {""}
    , jsonPathPowerL3 {""}
    , jsonPathConsum {""}
    , jsonPathDeliver {""}

    , powerSum {0}
    , powerL1 {0}
    , powerL2 {0}
    , powerL3 {0}
    , powerNew {0}
    , consum {0}
    , deliver {0}

    , error {0}
{
}



#endif /*ENABLE_PLUGIN_POWERMETER*/
