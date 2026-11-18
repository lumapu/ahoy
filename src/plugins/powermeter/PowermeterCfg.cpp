//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)

    #include <algorithm>
    #include <cstring>
    #include <map>
    #include <string>
    #include <variant>
    #include <sstream>
    #include <iomanip>

    #include "plugins/powermeter/PowermeterCfg.hpp"

PowermeterCfg::PowermeterCfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}

    , name {""}

    , properties {""}
    , values {}

    , state {Powermeter_State::NONE}
    , nextState {Powermeter_State::NONE}
    , errorState {0}
    , previousTsp {0}
    , wait {0}
    , nextWait {0}
    , httpRequestId {0}

    , type {Powermeter_Type::NONE}
    , refresh {5}
    , lastRun {0}

    , config {}

    , url {}

    , powerSum {0}
    , powerL1 {0}
    , powerL2 {0}
    , powerL3 {0}
    , powerNew {0}
    , consum {0}
    , deliver {0}

    , error {0} //
{}

#endif /*ENABLE_PLUGIN_POWERMETER*/
