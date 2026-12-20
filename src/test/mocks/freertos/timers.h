//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include "FreeRTOS.h"

#ifndef pdMS_TO_TICKS
    #define pdMS_TO_TICKS(ms) (static_cast<TickType_t>(ms))
#endif
