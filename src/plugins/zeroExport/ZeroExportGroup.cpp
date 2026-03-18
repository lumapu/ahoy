//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)



#include <algorithm>
#include <cstring>
#include "ZeroExportGroup.hpp"
#include <esp_task_wdt.h>



ZeroExportGroup::ZeroExportGroup(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}
    , enabled {false}

    , state {ZeroExport_State::None}

    // Powermeter
    , pmId {0}
    , pmTarget {Powermeter_DataField::PowerSum}
    , pmFunction {ZeroExport_PowerFunction::GetPower}
    , pmNewValues {1}
    , pmIsChanged {false}

    // Battery
    , batEnabled {false}
    , batId {0}

    // Advanced
    , setPoint {0}
    , minimum {true}
    , powerTolerance {10}
    , powerMax {600}

    , Kp {50}
    , Ki {0}
    , Kd {0}

    , sleep {false}
    , pm_peviousTsp {0}
    , e {0, 0, 0, 0}
    // , RegelabweichungSum {0}
    // , RegelabweichungL1 {0}
    // , RegelabweichungL2 {0}
    // , RegelabweichungL3 {0}
    , powerSum {0}
    , powerL1 {0}
    , powerL2 {0}
    , powerL3 {0}
    , lastRun {0}
    , lastRefresh {0}
    , wait {60000}

    , mainSwitch {false}

    // , eSum {0}
    , eSum {0, 0, 0, 0}
    // , eOld {0}
    , eOld {0, 0, 0, 0}
    , y {0}

    , pmBuffer {{0}}
    , pmBufferPos {0}
    , pmBufferNewValues {0}

    // , InverterStatistics {}
    , inverters {}
{
    memset(name, 0, MaxLengthName);
}



uint8_t ZeroExportGroup::getNumberOfInverters() {
    return this->inverters.size();
}



ZeroExportGroupInverter* ZeroExportGroup::addInverter(uint8_t id) {
    ZeroExportGroupInverter* retval = nullptr;

    std::unique_ptr<ZeroExportGroupInverter> inverter {new ZeroExportGroupInverter(id)};
    retval = this->inverters.emplace_back(std::move(inverter)).get();

    return retval;
}



bool ZeroExportGroup::removeInverter(ZeroExportGroupInverter* inv) {
    bool retval = false;

    uint8_t index = inv->id;
    if (index < (uint8_t)this->inverters.size() && this->inverters[index].get() == inv) {
        auto it = this->inverters.begin();
        std::advance(it, index);
        it = this->inverters.erase(it);
    }

    return retval;
}



void ZeroExportGroup::clearInverters() {
    this->inverters.clear();
}



ZeroExportGroupInverter* ZeroExportGroup::findInverterById(uint8_t id) {
    ZeroExportGroupInverter* retval = nullptr;
    if (auto lookup = std::find_if(this->inverters.begin(), this->inverters.end(), [id](const std::unique_ptr<ZeroExportGroupInverter> &inverter) { return inverter->getId() == id; }); lookup != this->inverters.end())
        retval = lookup->get();
    return retval;
}



void ZeroExportGroup::loopThroughInverters(std::function<bool(ZeroExportGroupInverter* iv)> cb) {
    for(auto&& iv : this->inverters) {
        esp_task_wdt_reset();
        if(!cb(iv.get()))
            break;
    }
}



void ZeroExportGroup::loopThroughInvertersSorted(std::function<bool(ZeroExportGroupInverter* iv)> cb, bool ascending) {
    std::vector<ZeroExportGroupInverter*> sorted;
    sorted.reserve(this->inverters.size());

    for (auto& iv : this->inverters) {
        sorted.push_back(iv.get());
    }

    std::sort(sorted.begin(), sorted.end(), [ascending](ZeroExportGroupInverter* a, ZeroExportGroupInverter* b) {
        if (ascending)
            return a->limitProzent < b->limitProzent;
        else
            return a->limitProzent > b->limitProzent;
    });

    for (auto* iv : sorted) {
        esp_task_wdt_reset();
        if (!cb(iv))
            break;
    }
}



uint8_t ZeroExportGroup::getBufferIndex(Powermeter_DataField target) {
    uint8_t i = 0;
    switch (target) {
        case Powermeter_DataField::PowerL1:
            i = 1;
            break;
        case Powermeter_DataField::PowerL2:
            i = 2;
            break;
        case Powermeter_DataField::PowerL3:
            i = 3;
            break;
        case Powermeter_DataField::PowerSum:
        default:
            i = 0;
            break;
    }
    if (i >= pmBufferFieldsMax) {
        i = 0;
    }
    return i;
}



void ZeroExportGroup::setPower(Powermeter_DataField target, int16_t power) {
    uint8_t i = getBufferIndex(target);
    this->pmBuffer[i][this->pmBufferPos[i]] = power;
    this->pmBufferPos[i] = (this->pmBufferPos[i] + 1) % this->pmBufferMax;
    this->pmBufferNewValues[i]++;
    if (this->pmBufferNewValues[i] >= this->pmNewValues) {
        this->pmIsChanged = true;
    }
}



int16_t ZeroExportGroup::getPower(Powermeter_DataField target) {
    uint8_t i = getBufferIndex(target);
    uint8_t j = 0;
    switch (target) {
        case Powermeter_DataField::PowerL1:
            this->pmBufferNewValues[i] = 0;
            this->pmIsChanged = false;
            j = (this->pmBufferPos[i] + 1) % this->pmBufferMax;
            return this->pmBuffer[i][j];
        case Powermeter_DataField::PowerL2:
            this->pmBufferNewValues[i] = 0;
            this->pmIsChanged = false;
            j = (this->pmBufferPos[i] + 1) % this->pmBufferMax;
            return this->pmBuffer[i][j];
        case Powermeter_DataField::PowerL3:
            this->pmBufferNewValues[i] = 0;
            this->pmIsChanged = false;
            j = (this->pmBufferPos[i] + 1) % this->pmBufferMax;
            return this->pmBuffer[i][j];
        case Powermeter_DataField::PowerSum:
        default:
            this->pmBufferNewValues[i] = 0;
            this->pmIsChanged = false;
            j = (this->pmBufferPos[i] + 1) % this->pmBufferMax;
            return this->pmBuffer[i][j];
    }
    return 0;
}



int16_t ZeroExportGroup::getPowerMin(Powermeter_DataField target) {
    uint8_t i = getBufferIndex(target);
    int16_t min = 0;
    for (uint8_t j = 0; j < this->pmBufferMax; j++) {
        if (j == 0)
            min = this->pmBuffer[i][j];
        if (min > this->pmBuffer[i][j])
            min = this->pmBuffer[i][j];
    }
    this->pmBufferNewValues[i] = 0;
    this->pmIsChanged = false;
    return min;
}



int16_t ZeroExportGroup::getPowerAvg(Powermeter_DataField target) {
    uint8_t i = getBufferIndex(target);
    int32_t avg = 0;
    for (uint8_t j = 0; j < this->pmBufferMax; j++) {
        avg += this->pmBuffer[i][j];
    }
    avg = avg / this->pmBufferMax;
    this->pmBufferNewValues[i] = 0;
    this->pmIsChanged = false;
    return (int16_t)avg;
}



int16_t ZeroExportGroup::getPowerMax(Powermeter_DataField target) {
    uint8_t i = getBufferIndex(target);
    int16_t max = 0;
    for (uint8_t j = 0; j < this->pmBufferMax; j++) {
        if (j == 0)
            max = this->pmBuffer[i][j];
        if (max < this->pmBuffer[i][j])
            max = this->pmBuffer[i][j];
    }
    this->pmBufferNewValues[i] = 0;
    this->pmIsChanged = false;
    return max;
}



uint8_t ZeroExportGroup::getPowerNewValues(Powermeter_DataField target) {
    uint8_t i = getBufferIndex(target);
    return this->pmBufferNewValues[i];
}



// void ZeroExportGroup::inverterStatistics_Set(uint8_t invId, uint16_t invPower, uint8_t invPercent, Powermeter_DataField invTarget, uint32_t tsp) {
//     // Update existing entry
//     for (auto &e : this->InverterStatistics) {
//         if (e.invId == invId) {
//             e.invPower = invPower;
//             e.invPercent = invPercent;
//             e.invTarget = invTarget;
//             e.lastUpdate = tsp;
//             return;
//         }
//     }
//     // Insert new entry
//     InverterStatistic e;
//     e.invId = invId;
//     e.invPower = invPower;
//     e.invPercent = invPercent;
//     e.invTarget = invTarget;
//     e.lastUpdate = tsp;
//     this->InverterStatistics.push_back(e);
// }



// uint8_t ZeroExportGroup::inverterStatistics_getInverterToInc(Powermeter_DataField invTarget) {
//     uint8_t minPercent = 100;
//     uint8_t minInvId = -1;
//     for (auto &e : this->InverterStatistics) {
//         if (e.invTarget != invTarget) continue;
//         if (e.invPercent < minPercent) {
//             minPercent = e.invPercent;
//             minInvId = e.invId;
//         }
//     }
//     return minInvId;
// }



// uint8_t ZeroExportGroup::inverterStatistics_getInverterToReduce(Powermeter_DataField invTarget) {
//     uint8_t maxPercent = 0;
//     uint8_t maxInvId = -1;
//     for (auto &e : this->InverterStatistics) {
//         if (e.invTarget != invTarget) continue;
//         if (e.invPercent > maxPercent) {
//             maxPercent = e.invPercent;
//             maxInvId = e.invId;
//         }
//     }
//     return maxInvId;
// }



// void ZeroExportGroup::inverterStatistics_reorg() {
//     this->InverterStatistics.erase(
//         std::remove_if(this->InverterStatistics.begin(), this->InverterStatistics.end(),
//             [&](const InverterStatistic &e)
//             {
//                 return (millis() - e.lastUpdate) > this->InverterStatistics_maxAge;
//             }),
//         this->InverterStatistics.end()
//     );
// }



// int32_t ZeroExportGroup::inverterStatistics_getCfgPower(Powermeter_DataField invTarget) {
//     int32_t power = 0;
//     for (auto &e : this->InverterStatistics) {
//         if (e.invTarget == invTarget) {
//             power += e.invPower;
//         }
//     }
//     return power;
// }



#endif /* #if defined(ENABLE_PLUGIN_ZEROEXPORT) */