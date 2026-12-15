//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CASHFLOW)

    #include <algorithm>
    #include <cstring>

    #include "plugins/cashflow/CashflowCfg.h"

CashflowCfg::CashflowCfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}

    , name {""} {}

#endif /*ENABLE_PLUGIN_CASHFLOW*/
