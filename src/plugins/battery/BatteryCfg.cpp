//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY)



#include <algorithm>
#include <cstring>

#include "BatteryCfg.hpp"



BatteryCfg::BatteryCfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}
    , name {""}

    , type {BatteryType_t::None}
    , ivId {0}
    , topicSoC {""}
    , topicU {""}
    , topicP {""}
    , limitOn {0}
    , limitOff {100}

    , state {false}

    , value {0}
    , mainSwitch {false}
    , mainSwitchInitialized {false}

    , SoC {0}
    , U {0}
    , P {0}
{
}



#endif /* #if defined(ENABLE_PLUGIN_BATTERY) */