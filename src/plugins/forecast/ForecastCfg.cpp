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

    , enabled {false}
    , name {""}

    , kwp {0.0f}
    , lat {0.0f}
    , lon {0.0f}
    , dec {0.0f}
    , alt {0.0f}

    , refresh {refreshDisabled}
    , service {ForecastService::None}
    , apiKey {""}

    , state {ForecastState::NONE}
    , url {""}

    , errorState {0}

    , previousTsp {0}
    , wait {0}
{
}



#endif /* #if defined(ENABLE_PLUGIN_FORECAST) */