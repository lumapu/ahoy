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

    , type {0}
{
}



#endif /* #if defined(ENABLE_PLUGIN_FORECAST) */