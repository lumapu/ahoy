//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY)

    #include <algorithm>
    #include <cstring>

    #include "defines.h"
    #include "plugins/battery/Battery_Cfg.h"

BatteryCfg::BatteryCfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}
    , name {""}

    , type {Battery_Type::None}
    , ivId {0}
    , ivSerial {0}
    , topicSoC {""}
    , topicU {""}
    , topicP {""}
    , limitOn {0}
    , limitOff {100}

    , state {tristate::Invalid}

    , value {0}
    , valueIsValid {false}

    , SoC {0}
    , U {0}
    , P {0} {}

#endif /*ENABLE_PLUGIN_BATTERY*/
