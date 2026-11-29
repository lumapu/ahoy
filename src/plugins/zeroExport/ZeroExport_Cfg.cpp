//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

    #include <algorithm>
    #include <cstring>
    #include "plugins/zeroExport/ZeroExport_Cfg.h"
    #include <esp_task_wdt.h>

ZeroExport_Cfg::ZeroExport_Cfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}
    , enabled {false}

    , state {ZeroExport_State::None}
    , nextState {ZeroExport_State::None}

    // Powermeter
    , pmId {0}
    , pmValues {1}
    , pmFunction {ZeroExport_PowerFunction::GetPower}
    , pmIsChanged {false}
    , pmIsBlocked {false}

    // Battery
    , batId {0}
    , batEnabled {false}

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
    , e {0, 0, 0, 0} // , powerSum {0}
                     // , powerL1 {0}
                     // , powerL2 {0}
                     // , powerL3 {0}
    , lastRun {0}
    , lastRefresh {0}
    , wait {60000}

// , mainSwitch {false}

// , eSum {0, 0, 0, 0}
// , eOld {0, 0, 0, 0}
// , y {0, 0, 0, 0}

    #if defined(ENABLE_PLUGIN_BATTERY)
    , batType {Battery_DataField::None}
    #endif /*ENABLE_PLUGIN_BATTERY*/
    , batValue {0}
    , batValueOn {100}
    , batValueOff {0}
    , batSwitch {false}

    , pid {}

    , pmBuffer {{0}}
    , pmBufferPos {0}
    , pmBufferValues {0}

    , inverters {} //
{
    memset(name, 0, MaxLengthName);
}

uint8_t ZeroExport_Cfg::getNumberOfInverters() { return this->inverters.size(); }

ZeroExport_Cfg_Inverter* ZeroExport_Cfg::addInverter(uint8_t id) {
    ZeroExport_Cfg_Inverter* retval = nullptr;

    std::unique_ptr<ZeroExport_Cfg_Inverter> inverter {new ZeroExport_Cfg_Inverter(id)};
    retval = this->inverters.emplace_back(std::move(inverter)).get();

    return retval;
}

bool ZeroExport_Cfg::removeInverter(ZeroExport_Cfg_Inverter* inv) {
    bool retval = false;

    auto it = std::find_if(this->inverters.begin(), this->inverters.end(),
                           [inv](const std::unique_ptr<ZeroExport_Cfg_Inverter>& entry) { return entry.get() == inv; });
    if (it != this->inverters.end()) {
        this->inverters.erase(it);
        retval = true;
    }

    return retval;
}

void ZeroExport_Cfg::clearInverters() { this->inverters.clear(); }

ZeroExport_Cfg_Inverter* ZeroExport_Cfg::findInverterById(uint8_t id) {
    ZeroExport_Cfg_Inverter* retval = nullptr;
    if (auto lookup = std::find_if(
            this->inverters.begin(), this->inverters.end(),
            [id](const std::unique_ptr<ZeroExport_Cfg_Inverter>& inverter) { return inverter->getId() == id; });
        lookup != this->inverters.end())
        retval = lookup->get();
    return retval;
}

void ZeroExport_Cfg::loopThroughInverters(std::function<bool(ZeroExport_Cfg_Inverter* iv)> cb) {
    for (auto&& iv : this->inverters) {
        if (!cb(iv.get()))
            break;
    }
}

void ZeroExport_Cfg::loopThroughInvertersSorted(std::function<bool(ZeroExport_Cfg_Inverter* iv)> cb, SortFilter filter,
                                                bool ascending) {
    std::vector<ZeroExport_Cfg_Inverter*> sorted;
    sorted.reserve(this->inverters.size());

    for (auto& iv : this->inverters) {
        sorted.push_back(iv.get());
    }

    std::sort(sorted.begin(), sorted.end(),
              [filter, ascending](ZeroExport_Cfg_Inverter* a, ZeroExport_Cfg_Inverter* b) {
                  switch (filter) {
                      case SortFilter::Priorize:
                          if (ascending)
                              return a->pos < b->pos;
                          else
                              return a->pos > b->pos;
                          break;
                      // case SortFilter::BattSoC:
                      //     break;
                      case SortFilter::LimitProzent:
                      default:
                          if (ascending)
                              return a->limitProzent < b->limitProzent;
                          else
                              return a->limitProzent > b->limitProzent;
                          break;
                  }
              });

    for (auto* iv : sorted) {
        if (!cb(iv))
            break;
    }
}

uint8_t ZeroExport_Cfg::getBufferIndex(Powermeter_DataField target) {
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

void ZeroExport_Cfg::setPower(Powermeter_DataField target, int32_t power) {
    uint8_t i                               = getBufferIndex(target);
    this->pmBufferPos[i]                    = (this->pmBufferPos[i] + 1) % this->pmBufferValuesMax;
    this->pmBuffer[i][this->pmBufferPos[i]] = power;
    // if (!this->pmIsBlocked) {
    this->pmBufferValues[i]++;
    if (this->pmBufferValues[i] >= this->pmValues) {
        this->pmIsChanged = true;
    }
    // }
}

int32_t ZeroExport_Cfg::getPower(Powermeter_DataField target) {
    uint8_t i               = getBufferIndex(target);
    uint8_t j               = this->pmBufferPos[i];
    this->pmBufferValues[i] = 0;
    this->pmIsChanged       = false;
    // switch (target) {
    //     case Powermeter_DataField::PowerL1:
    return this->pmBuffer[i][j];
    //     case Powermeter_DataField::PowerL2:
    //         return this->pmBuffer[i][j];
    //     case Powermeter_DataField::PowerL3:
    //         return this->pmBuffer[i][j];
    //     case Powermeter_DataField::PowerSum:
    //     default:
    //         return this->pmBuffer[i][j];
    // }
    // return 0;
}

int32_t ZeroExport_Cfg::getPowerMin(Powermeter_DataField target) {
    uint8_t i   = getBufferIndex(target);
    int32_t min = 0;
    for (uint8_t j = 0; j < this->pmBufferValuesMax; j++) {
        if (j == 0)
            min = this->pmBuffer[i][j];
        if (min > this->pmBuffer[i][j])
            min = this->pmBuffer[i][j];
    }
    this->pmBufferValues[i] = 0;
    this->pmIsChanged       = false;
    return min;
}

int32_t ZeroExport_Cfg::getPowerAvg(Powermeter_DataField target) {
    uint8_t i   = getBufferIndex(target);
    int64_t avg = 0;
    for (uint8_t j = 0; j < this->pmBufferValuesMax; j++) {
        avg += this->pmBuffer[i][j];
    }
    avg                     = avg / this->pmBufferValuesMax;
    this->pmBufferValues[i] = 0;
    this->pmIsChanged       = false;
    return (int32_t)avg;
}

int32_t ZeroExport_Cfg::getPowerMax(Powermeter_DataField target) {
    uint8_t i   = getBufferIndex(target);
    int32_t max = 0;
    for (uint8_t j = 0; j < this->pmBufferValuesMax; j++) {
        if (j == 0)
            max = this->pmBuffer[i][j];
        if (max < this->pmBuffer[i][j])
            max = this->pmBuffer[i][j];
    }
    this->pmBufferValues[i] = 0;
    this->pmIsChanged       = false;
    return max;
}

uint8_t ZeroExport_Cfg::getPowerNewValues(Powermeter_DataField target) {
    uint8_t i = getBufferIndex(target);
    return this->pmBufferValues[i];
}

uint8_t ZeroExport_Cfg::getTemp(Powermeter_DataField target) { return 0; }

uint8_t ZeroExport_Cfg::getRedTemp(Powermeter_DataField target) { return 0; }

uint8_t ZeroExport_Cfg::getU(Powermeter_DataField target) { return 230; }

uint8_t ZeroExport_Cfg::getRedU(Powermeter_DataField target) { return 0; }

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
