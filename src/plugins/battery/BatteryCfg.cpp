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
    , type {BatteryType_t::None}
    , ivId {0}
    , limitOn {0}
    , limitOff {100}

    , value {0}
    , mainSwitch {false}
    , mainSwitchInitialized {false}
{
    memset(name, 0, MaxLengthName);
    memset(topicSoC, 0, MaxLengthTopic);
    memset(topicU, 0, MaxLengthTopic);
    memset(topicP, 0, MaxLengthTopic);
}

#endif /* #if defined(PLUGIN_POWERMETER) */