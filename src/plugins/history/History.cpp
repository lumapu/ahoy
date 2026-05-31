//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_HISTORY)

#include "History.h"

#if defined(ENABLE_UTIL_RTCMEMORY)
#include "utils/RTCmemory.h"
#endif



HistoryData::HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent)
    : Component(Type::History)
    , app {app}
    , sys {sys}

    , subscriber { [this](std::map<SubscriptionTopic, DataManagement::DataPoint>& data) { onUpdateSolar(data); } }

    , isInitialized {false}
    , lastRun {0}

    , globalYieldDay {0.0}
    , globalLastTimestamp {0}

    , graphPower {}
    , graphPowerLastTimeSlot {0}
    , graphPowerLastValue {0}

    , graphYield {}
    , graphYieldLastTimeSlot {0}
    , graphYieldConsFcLastValue {0}
    , graphYieldSolarFcLastValue {0}
    , graphYieldConsLastValue {0}
    , graphYieldSolarLastValue {0}

    , onUpdateEvent {onUpdateEvent}
{}



void HistoryData::setup(SettingDtu *config) {
    Log.info(DebugPrint::Function::History, "setup().");

    // graphPower
    this->graphPower.reset();
    #if defined(ENABLE_UTIL_RTCMEMORY)
    if (this->graphPowerRestoreFromRtc()) {
        Log.info(DebugPrint::Function::History, "setup() - graphPower restore successful.");
    } else {
        Log.info(DebugPrint::Function::History, "setup() - graphPower restore failed.");
    }
    #endif /*ENABLE_UTIL_RTCMEMORY*/

    // graphYield
    this->graphYield.reset();
    #if defined(ENABLE_UTIL_RTCMEMORY)
    if (this->graphYieldRestoreFromRtc()) {
        Log.info(DebugPrint::Function::History, "setup() - graphYield restore successful.");
    } else {
        Log.info(DebugPrint::Function::History, "setup() - graphYield restore failed.");
    }
    #endif /*ENABLE_UTIL_RTCMEMORY*/

    // Global
    Data.subscribe(&this->subscriber);

    this->globalLastTimestamp = Timer.getTimestamp();
    this->isInitialized = true;

    Log.info(DebugPrint::Function::History, "setup() - done.");
}



void HistoryData::loop() {
    if (!this->isInitialized) return;

    unsigned long tsp = millis();
    if ((tsp - this->lastRun) < 5000) return;
    this->lastRun = tsp;

    uint32_t nowTs = Timer.getTimestamp();
    if (!nowTs) return;

    this->globalLastTimestamp = nowTs;
    uint32_t secondsSinceMidnight = nowTs % 86400; // 0 - 86399

    uint16_t timeSlot;

    // graphPower
    // save
    if (this->graphPower.data[this->graphPowerLastTimeSlot] == 0) {
        this->graphPower.data.fill(this->graphPowerLastValue);
    } else {
        if (this->graphPowerLastValue > this->graphPower.data[this->graphPowerLastTimeSlot]) {
            this->graphPower.data[this->graphPowerLastTimeSlot] = this->graphPowerLastValue;
        }
    }

    timeSlot = (graphPowerDataLength * secondsSinceMidnight) / 86400;
    if (timeSlot < graphPowerDataLength) {
        if (timeSlot != this->graphPowerLastTimeSlot) {
            // overflow
            this->graphPower.data[timeSlot] = this->graphPowerLastValue;

            // dirty
            #if defined(ENABLE_UTIL_RTCMEMORY)
            Log.verbose(DebugPrint::Function::System, "loop(): save graphPowerSaveToRtc");
            if (this->graphPowerSaveToRtc()) {
                Log.debug(DebugPrint::Function::System, "loop(): saved graphPowerSaveToRtc");
            }
            #endif /*ENABLE_UTIL_RTCMEMORY*/

            // slot
            this->graphPowerLastTimeSlot = timeSlot;
        }
    }

    // event
    if (nullptr != onUpdateEvent) {
        onUpdateEvent(StorageType::graphPower);
    }

    // graphYield
    // save
    if (this->graphYield.solar[this->graphYieldLastTimeSlot] == 0) {
        this->graphYield.consFc.fill(this->graphYieldConsFcLastValue);
        this->graphYield.solarFc.fill(this->graphYieldSolarFcLastValue);
        this->graphYield.cons.fill(this->graphYieldConsLastValue);
        this->graphYield.solar.fill(this->graphYieldSolarLastValue);
    } else {
        if (this->graphYieldConsFcLastValue > this->graphYield.consFc[this->graphYieldLastTimeSlot]) {
            this->graphYield.consFc[this->graphYieldLastTimeSlot] = this->graphYieldConsFcLastValue;
        }
        if (this->graphYieldSolarFcLastValue > this->graphYield.solarFc[this->graphYieldLastTimeSlot]) {
            this->graphYield.solarFc[this->graphYieldLastTimeSlot] = this->graphYieldSolarFcLastValue;
        }
        if (this->graphYieldConsLastValue > this->graphYield.cons[this->graphYieldLastTimeSlot]) {
            this->graphYield.cons[this->graphYieldLastTimeSlot] = this->graphYieldConsLastValue;
        }
        if (this->graphYieldSolarLastValue > this->graphYield.solar[this->graphYieldLastTimeSlot]) {
            this->graphYield.solar[this->graphYieldLastTimeSlot] = this->graphYieldSolarLastValue;
        }
    }

    timeSlot = (graphYieldDataLength * secondsSinceMidnight) / 86400;
    if (timeSlot < graphYieldDataLength) {
        if (timeSlot != this->graphYieldLastTimeSlot) {

            // overflow
            this->graphYield.consFc[timeSlot] = this->graphYieldConsFcLastValue;
            this->graphYield.solarFc[timeSlot] = this->graphYieldSolarFcLastValue;
            this->graphYield.cons[timeSlot] = this->graphYieldConsLastValue;
            this->graphYield.solar[timeSlot] = this->graphYieldSolarLastValue;

            // dirty
            #if defined(ENABLE_UTIL_RTCMEMORY)
            Log.verbose(DebugPrint::Function::System, "loop(): save graphYieldSaveToRtc");
            if (this->graphYieldSaveToRtc()) {
                Log.debug(DebugPrint::Function::System, "loop(): saved graphYieldSaveToRtc");
            }
            #endif /*ENABLE_UTIL_RTCMEMORY*/

            // slot
            this->graphYieldLastTimeSlot = timeSlot;
        }
    }

    // event
    if (nullptr != onUpdateEvent) {
        onUpdateEvent(StorageType::graphYield);
    }
}



void HistoryData::getHistoryValues(StorageType type, JsonObject obj) {
    obj["lastValueTs"] = this->globalLastTimestamp;
    obj["offsetHours"] = -2;

    obj["globalYieldDay"] = ah::round2(this->globalYieldDay);

    JsonArray data = obj.createNestedArray("value");
    switch (type) {
        case StorageType::graphPower:
            for (uint16_t i = 0; i < graphPowerDataLength; i++) {
                data[i] = this->graphPower.data[i];
            }
            break;
        case StorageType::graphYield:
            for (uint8_t i = 0; i < graphYieldDataLength; i++) {
                JsonObject obj = data.createNestedObject();
                obj["consFc"]  = this->graphYield.consFc[i];
                obj["solarFc"] = this->graphYield.solarFc[i];
                obj["cons"]    = this->graphYield.cons[i];
                obj["solar"]   = this->graphYield.solar[i];
            }
            break;
        default:
            break;
    }
}



// bool HistoryData::getLocalTime(uint32_t utcTs, struct tm &outTm) const {
//     time_t ts = static_cast<time_t>(utcTs);
//     if (nullptr != localtime_r(&ts, &outTm)) {
//         return true;
//     }

//     time_t localTs = static_cast<time_t>(utcTs + this->app->getTimezoneOffset());
//     struct tm *tmPtr = gmtime(&localTs);
//     if (nullptr == tmPtr) {
//         return false;
//     }
//     outTm = *tmPtr;
//     return true;
// }



void HistoryData::onUpdateConsFc(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
//             if (!point.timestamp) return;
// if (this->globalYieldDay <= (uint32_t)((point.value * 1000) + 0.5f) + 1000) return;
            this->graphYieldConsFcLastValue = (uint32_t)((point.value * 1000) + 0.5f);
        }
    }
}



void HistoryData::onUpdateSolarFc(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
//             if (!point.timestamp) return;
// if (this->globalYieldDay <= (uint32_t)((point.value * 1000) + 0.5f) + 1000) return;
            this->graphYieldSolarFcLastValue = (uint32_t)((point.value * 1000) + 0.5f);
        }
    }
}



void HistoryData::onUpdateCons(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
//             if (!point.timestamp) return;
// if (this->globalYieldDay <= (uint32_t)((point.value * 1000) + 0.5f) + 1000) return;
            this->graphYieldConsLastValue = (uint32_t)((point.value * 1000) + 0.5f);
        }
    }
}



void HistoryData::onUpdateSolar(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
//             if (!point.timestamp) return;
// if (this->globalYieldDay <= (uint32_t)((point.value * 1000) + 0.5f) + 1000) return;
            this->globalYieldDay = (uint32_t)((point.value * 1000) + 0.5f);
            this->graphPowerLastValue = (uint32_t)((point.value * 1000) + 0.5f);
            this->graphYieldSolarLastValue = (uint32_t)((point.value * 1000) + 0.5f);
        }
    }
}



#if defined(ENABLE_UTIL_RTCMEMORY)
bool HistoryData::graphPowerRestoreFromRtc() {
    return RTCmemory::instance().read([this](const RTCstorage& data) {
        this->graphPower = data.graphPower;
        // for (uint8_t i = 0; i < graphPowerDataLength; i++) {
        //     if (this->graphPower.data[i] >= this->graphPowerLastValue)
        //         this->graphPowerLastValue = this->graphPower.data[i];
        // }
    });
}
#endif /*ENABLE_UTIL_RTCMEMORY*/



#if defined(ENABLE_UTIL_RTCMEMORY)
bool HistoryData::graphPowerSaveToRtc() {
    return RTCmemory::instance().modify([this](RTCstorage& data) {
        data.graphPower = this->graphPower;
    });
}
#endif /*ENABLE_UTIL_RTCMEMORY*/



#if defined(ENABLE_UTIL_RTCMEMORY)
bool HistoryData::graphYieldRestoreFromRtc() {
    return RTCmemory::instance().read([this](const RTCstorage& data) {
        this->graphYield = data.graphYield;
        // for (uint8_t i = 0; i < graphYieldDataLength; i++) {
        //     if (this->graphYield.consFc[i] >= this->graphYieldConsFcLastValue)
        //         this->graphYieldConsFcLastValue = this->graphYield.consFc[i];
        //     if (this->graphYield.solarFc[i] >= this->graphYieldSolarFcLastValue)
        //         this->graphYieldSolarFcLastValue = this->graphYield.solarFc[i];
        //     if (this->graphYield.cons[i] >= this->graphYieldConsLastValue)
        //         this->graphYieldConsLastValue = this->graphYield.cons[i];
        //     if (this->graphYield.solar[i] >= this->graphYieldSolarLastValue)
        //         this->graphYieldSolarLastValue = this->graphYield.solar[i];
        // }
    });
}
#endif /*ENABLE_UTIL_RTCMEMORY*/



#if defined(ENABLE_UTIL_RTCMEMORY)
bool HistoryData::graphYieldSaveToRtc() {
    return RTCmemory::instance().modify([this](RTCstorage& data) {
        data.graphYield = this->graphYield;
    });
}
#endif /*ENABLE_UTIL_RTCMEMORY*/



#endif /*ENABLE_PLUGIN_HISTORY*/
