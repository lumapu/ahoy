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
    , lastRun {millis()}

    , globalYieldDay {0.0}
    , globalLastTimestamp {0}

    , graphPower {}
    , graphPowerLastTimeSlot {-1}
    , graphPowerLastValue {0}

    , graphYield {}
    , graphYieldLastTimeSlot {-1}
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
    timeSlot = (graphPowerDataLength * secondsSinceMidnight) / 86400;
    if (this->graphPowerLastTimeSlot < 0)
        this->graphPowerLastTimeSlot = timeSlot;

    if (this->graphPowerLastValue > 0) {
        // save
        if (this->graphPower.data[this->graphPowerLastTimeSlot] == 0) {
            this->graphPower.data.fill(this->graphPowerLastValue);
        } else {
            if (this->graphPowerLastValue > this->graphPower.data[this->graphPowerLastTimeSlot]) {
                this->graphPower.data[this->graphPowerLastTimeSlot] = this->graphPowerLastValue;
            }
        }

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
    }

    // graphYield
    timeSlot = (graphYieldDataLength * secondsSinceMidnight) / 86400;
    if (this->graphPowerLastTimeSlot < 0)
        this->graphPowerLastTimeSlot = timeSlot;

        // if ((this->graphYieldConsFcLastValue > 0) && (this->graphYieldSolarFcLastValue > 0) && (this->graphYieldConsLastValue > 0) && (this->graphYieldSolarLastValue > 0)) {
    if (this->graphYieldSolarLastValue > 0) {
        // save
        if (this->graphYield.solar[this->graphYieldLastTimeSlot] == 0) {
            // this->graphYield.consFc.fill(this->graphYieldConsFcLastValue);
            // this->graphYield.solarFc.fill(this->graphYieldSolarFcLastValue);
            // this->graphYield.cons.fill(this->graphYieldConsLastValue);
            this->graphYield.solar.fill(this->graphYieldSolarLastValue);
        } else {
            // if (this->graphYield.consFc[this->graphYieldLastTimeSlot] < this->graphYieldConsFcLastValue) {
            //     this->graphYield.consFc[this->graphYieldLastTimeSlot] = this->graphYieldConsFcLastValue;
            // }
            // if (this->graphYield.solarFc[this->graphYieldLastTimeSlot] < this->graphYieldSolarFcLastValue) {
            //     this->graphYield.solarFc[this->graphYieldLastTimeSlot] = this->graphYieldSolarFcLastValue;
            // }
            // if (this->graphYield.cons[this->graphYieldLastTimeSlot] < this->graphYieldConsLastValue) {
            //     this->graphYield.cons[this->graphYieldLastTimeSlot] = this->graphYieldConsLastValue;
            // }
            if (this->graphYield.solar[this->graphYieldLastTimeSlot] < this->graphYieldSolarLastValue) {
                this->graphYield.solar[this->graphYieldLastTimeSlot] = this->graphYieldSolarLastValue;
            }
        }

        if (timeSlot < graphYieldDataLength) {
            if (timeSlot != this->graphYieldLastTimeSlot) {

                // overflow
                // this->graphYield.consFc[timeSlot] = this->graphYieldConsFcLastValue;
                // this->graphYield.solarFc[timeSlot] = this->graphYieldSolarFcLastValue;
                // this->graphYield.cons[timeSlot] = this->graphYieldConsLastValue;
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



void HistoryData::onUpdateConsFc(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
            if (!point.timestamp) return;

            uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
            if (this->graphYieldConsFcLastValue < value) this->graphYieldConsFcLastValue = value;
        }
    }
}



void HistoryData::onUpdateSolarFc(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
            if (!point.timestamp) return;

            uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
            if (this->graphYieldSolarFcLastValue < value) this->graphYieldSolarFcLastValue = value;
        }
    }
}



void HistoryData::onUpdateCons(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
            if (!point.timestamp) return;

            uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
            if (this->graphYieldConsLastValue < value) this->graphYieldConsLastValue = value;
        }
    }
}



void HistoryData::onUpdateSolar(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if(topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum)) {
            if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
                if (!point.timestamp) return;

                uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
                if (this->globalYieldDay < value) this->globalYieldDay = value;
                if (this->graphPowerLastValue < value) this->graphPowerLastValue = value;
                if (this->graphYieldSolarLastValue < value) this->graphYieldSolarLastValue = value;
            }
        } else { // Forecast
            Log.debug(DebugPrint::Function::Forecast, "got data point @ hour %d with %d", topic.index, point.value);
        }
    }
}



#if defined(ENABLE_UTIL_RTCMEMORY)
bool HistoryData::graphPowerRestoreFromRtc() {
    return RTCmemory::instance().read([this](const RTCstorage& data) {
        this->graphPower = data.graphPower;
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
