//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)

    #include <algorithm>
    #include <cstring>

    #include "plugins/forecast/Forecast_Cfg.hpp"

Forecast_Cfg::Forecast_Cfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}
    , name {""}

    , kwp {0.0f}
    , lat {0.0f}
    , lon {0.0f}
    , azi {0.0f}
    , ele {0.0f}

    , refresh {refreshDisabled}
    , service {Forecast_Service::None}
    , apiKey {""}

    , state {ForecastState::NONE}
    , url {""}

    , errorState {0}

    , lastRun {0}
    , wait {0}

    , from {0}
    , to {0}
    , toEarn {0}
    , sum {0} {}

#endif /*ENABLE_PLUGIN_FORECAST*/
