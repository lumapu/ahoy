//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#include <algorithm>
#include <cstring>
#include "ZeroExportGroup.hpp"

ZeroExportGroup::ZeroExportGroup(uint8_t id)
    : id {id}
    , enabled {false}

    // Powermeter
//    , pm_refresh {5}
//    , pm_type {PowermeterType::None}
    , pmId {0}
    , pmTarget {PowermeterTarget::Sum}

    // Battery
    , battEnabled {false}
    , battId {0}
//    , battCfg {BatteryCfg::none}
//    , battLimitOn {0}
//    , battLimitOff {0}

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
    , RegelabweichungSum {0}
    , RegelabweichungL1 {0}
    , RegelabweichungL2 {0}
    , RegelabweichungL3 {0}
    , powerSum {0}
    , powerL1 {0}
    , powerL2 {0}
    , powerL3 {0}
    , lastRun {0}
    , lastRefresh {0}
    , wait {60000}

//    , battValue {0}
//    , battSwitchInit {false}
    , mainSwitch {false}

    , eSum {0}
    , eOld {0}
    , y {0}

    , powerMeterBuffer {}
    , powerMeterBufferPos {0}

    , inverters {}
{
    memset(name, 0, MaxLengthName);
//    memset(pm_src, 0, MaxLengthPmSrc);
//    memset(pm_jsonPath, 0, MaxLengthPmJsonPath);
//    memset(pm_user, 0, MaxLengthPmUser);
//    memset(pm_pass, 0, MaxLengthPmPass);
//    memset(pm_cred, 0, MaxLengthPmCred);
//    memset(battTopic, 0, MaxLengthBattTopic);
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
        if(!cb(iv.get()))
            break;
    }
}


#endif /*PLUGIN_ZEROEXPORT*/
