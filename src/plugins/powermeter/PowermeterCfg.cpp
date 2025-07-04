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
    , generation {0}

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

void PowermeterCfg::setPower(int16_t power, TargetType target) {
    powerBuffer[(uint8_t)target][powerBufferPos[(uint8_t)target]] = power;
    powerBufferPos[(uint8_t)target] = (powerBufferPos[(uint8_t)target] + 1) % powerBufferMax;
    powerNew++;
}

int16_t PowermeterCfg::getPower(TargetType target) {
    switch (target) {
        case TargetType::L1:
            powerNew = 0;
            return this->powerL1;
        case TargetType::L2:
            powerNew = 0;
            return this->powerL2;
        case TargetType::L3:
            powerNew = 0;
            return this->powerL3;
        default:
        powerNew = 0;
        return this->powerSum;
    }
    return 0;
}

int16_t PowermeterCfg::getPowerMin(TargetType target) {
    int16_t min = 0;

    for (uint8_t i = 0; i < powerBufferMax; i++) {
        if (i == 0)
            min = powerBuffer[(uint8_t)target][i];
        if (min > powerBuffer[(uint8_t)target][i])
            min = powerBuffer[(uint8_t)target][i];
    }

    powerNew = 0;
    return min;
}

int16_t PowermeterCfg::getPowerAvg(TargetType target) {
    int32_t avg = 0;

    for (uint8_t i = 0; i < powerBufferMax; i++) {
        avg += powerBuffer[(uint8_t)target][i];
    }
    avg = avg / powerBufferMax;

    powerNew = 0;
    return (int16_t)avg;
}

int16_t PowermeterCfg::getPowerMax(TargetType target) {
    int16_t max = 0;

    for (uint8_t i = 0; i < powerBufferMax; i++) {
        if (i == 0)
            max = powerBuffer[(uint8_t)target][i];
        if (max < powerBuffer[(uint8_t)target][i])
            max = powerBuffer[(uint8_t)target][i];
    }

    powerNew = 0;
    return max;
}

#endif /* #if defined(PLUGIN_POWERMETER) */