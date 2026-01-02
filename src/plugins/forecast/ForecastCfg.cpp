//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)



#include <algorithm>
#include <cstring>

#include "ForecastCfg.h"



ForecastCfg::ForecastCfg(uint8_t id)
    : id {id}
    , generation {0}

    , state {ForecastState::NONE}
    , errorState {0}

    , enabled {false}
    , name {""}

    , kwp {0.0f}
    , lat {0.0f}
    , lon {0.0f}
    , dec {0.0f}
    , alt {0.0f}

    , service {ForecastService::None}
    , apiKey {""}

    , refresh {5}
    , previousTsp {0}
    , wait {0}
{
}



#endif /* #if defined(ENABLE_PLUGIN_FORECAST) */