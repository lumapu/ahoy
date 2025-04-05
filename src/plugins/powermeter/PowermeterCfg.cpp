//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include <algorithm>
#include <cstring>

#include "PowermeterCfg.hpp"

PowermeterCfg::PowermeterCfg(uint8_t id)
    : id {id}

    , enabled {false}
    , type {PowermeterType::None}
    , refresh {5}
    , previousTsp {0}

    , powerSum {0}
    , powerL1 {0}
    , powerL2 {0}
    , powerL3 {0}
    , powerNew {0}
    , consum {0}
    , deliver {0}
//    , lastRun {0}
//    , lastRefresh {0}
//    , wait {60000}

{
    memset(name, 0, MaxLengthName);
    memset(url, 0, MaxLengthUrl);
    memset(jsonPathPowerSum, 0, MaxLengthJsonPath);
    memset(jsonPathPowerL1, 0, MaxLengthJsonPath);
    memset(jsonPathPowerL2, 0, MaxLengthJsonPath);
    memset(jsonPathPowerL3, 0, MaxLengthJsonPath);
    memset(jsonPathConsum, 0, MaxLengthJsonPath);
    memset(jsonPathDeliver, 0, MaxLengthJsonPath);
    memset(user, 0, MaxLengthUser);
    memset(pass, 0, MaxLengthPass);
    memset(cred, 0, MaxLengthCred);
}

void PowermeterCfg::setPower(int16_t power, uint8_t target) {
    powerBuffer[target][powerBufferPos[target]] = power;
    powerBufferPos[target] = (powerBufferPos[target] + 1) % powerBufferMax;
    powerNew++;
}

int16_t PowermeterCfg::getPower(uint8_t target) {
    switch (target) {
        case 0:
            powerNew = 0;
            return powerSum;
        case 1:
            powerNew = 0;
            return powerL1;
        case 2:
            powerNew = 0;
            return powerL2;
        case 3:
            powerNew = 0;
            return powerL3;
    }
    return 0;
}

int16_t PowermeterCfg::getPowerMin(uint8_t target) {
    int16_t min = 0;

    for (uint8_t i = 0; i < powerBufferMax; i++) {
        if (i == 0)
            min = powerBuffer[target][i];
        if (min > powerBuffer[target][i])
            min = powerBuffer[target][i];
    }

    powerNew = 0;
    return min;
}

int16_t PowermeterCfg::getPowerAvg(uint8_t target) {
    int32_t avg = 0;

    for (uint8_t i = 0; i < powerBufferMax; i++) {
        avg += powerBuffer[target][i];
    }
    avg = avg / powerBufferMax;

    powerNew = 0;
    return (int16_t)avg;
}

int16_t PowermeterCfg::getPowerMax(uint8_t target) {
    int16_t max = 0;

    for (uint8_t i = 0; i < powerBufferMax; i++) {
        if (i == 0)
            max = powerBuffer[target][i];
        if (max < powerBuffer[target][i])
            max = powerBuffer[target][i];
    }

    powerNew = 0;
    return max;
}

#endif /* #if defined(PLUGIN_POWERMETER) */