//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_HISTORY)

#include "plugins/history/History.h"

#include <algorithm>

#if defined(ENABLE_UTIL_RTCMEMORY)
#include "utils/RTCmemory.h"
#endif /*ENABLE_UTIL_RTCMEMORY*/



// Aktualisiert den aktuellen Slot einer kumulativen Reihe und füllt beim
// Slotwechsel alle übersprungenen Slots flach mit dem letzten Wert.
// Rückgabe true, wenn der Slot gewechselt hat (Daten geändert -> speichern).
template <size_t N>
static bool advanceSeries(std::array<uint32_t, N>& arr, int16_t& lastSlot, uint16_t timeSlot, uint32_t value) {
    if (value == 0) return false;

    if (std::all_of(arr.begin(), arr.end(), [](uint32_t v) { return v == 0; }))
        arr.fill(value);
    else if (arr[lastSlot] < value)
        arr[lastSlot] = value;

    if (timeSlot == lastSlot) return false;

    for (uint16_t slot = (lastSlot + 1) % N; ; slot = (slot + 1) % N) {
        arr[slot] = value;
        if (slot == timeSlot) break;
    }
    lastSlot = timeSlot;
    return true;
}



// Liefert nach einem Neustart den zuletzt beschriebenen Slot einer wiederhergestellten
// Reihe (Ende des Maximum-Plateaus im Ring). Damit füllt advanceSeries() die Ausfallzeit
// flach auf, statt Vortageswerte stehen zu lassen (Spike im ersten Slot nach dem Neustart).
// Ohne verwertbare Daten wird der aktuelle Slot verwendet.
template <size_t N>
static int16_t findLastWrittenSlot(const std::array<uint32_t, N>& arr, uint16_t timeSlot) {
    const uint32_t maxValue = *std::max_element(arr.begin(), arr.end());
    if (maxValue == 0) return timeSlot;

    for (uint16_t slot = 0; slot < N; slot++) {
        if ((arr[slot] == maxValue) && (arr[(slot + 1) % N] < maxValue))
            return slot;
    }
    return timeSlot;
}



static bool isPlausibleStep(uint32_t fromValue, uint32_t fromTs, uint32_t toValue, uint32_t toTs, uint32_t maxPowerW) {
    if (toValue < fromValue) return false;

    const uint32_t elapsedSeconds = (toTs > fromTs) ? (toTs - fromTs) : 1;
    constexpr uint32_t toleranceWh = 20;
    const uint64_t allowedIncreaseWh = ((uint64_t)maxPowerW * elapsedSeconds + 3599ULL) / 3600ULL + toleranceWh;

    return (uint64_t)(toValue - fromValue) <= allowedIncreaseWh;
}



HistoryData::HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent)
    : Component(Type::History)
    , app {app}
    , sys {sys}

    , subscriber { [this](std::map<SubscriptionTopic, DataManagement::DataPoint>& data) { onDataUpdate(data); } }

    , isInitialized {false}
    , lastRun {millis()}

    , globalYieldDay {0.0}
    , globalLastTimestamp {0}

    , graphPower {}
    , graphPowerIsDirty {false}
    , graphPowerLastTimeSlot {-1}
    , graphPowerLastValue {0}

    , graphYield {}
    , graphYieldIsDirty {false}
    , graphYieldSolarLastTimeSlot {-1}
    , graphYieldConsLastTimeSlot {-1}
    , graphYieldConsFcLastValue {0}
    , graphYieldSolarFcLastValue {0}
    , graphYieldConsLastValue {0}
    , graphYieldSolarLastValue {0}

    , solarFilter {}
    , consumerFilter {}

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



uint32_t HistoryData::loop() {
    if (!this->isInitialized) return 0;

    unsigned long tsp = millis();
    if ((tsp - this->lastRun) < 5000) return 0;
    this->lastRun = tsp;

    uint32_t nowTs = Timer.getTimestamp();
    if (!nowTs) return 0;

    this->globalLastTimestamp = nowTs;
    uint32_t secondsSinceMidnight = nowTs % 86400; // 0 - 86399

    uint16_t timeSlot;

    // graphPower
    // Lücken (Kommunikationsausfall, Nacht) werden flach mit dem letzten
    // gefilterten Wert gefüllt, statt einen großen Sprung in einem Slot zu erzeugen.
    timeSlot = (graphPowerDataLength * secondsSinceMidnight) / 86400;
    if (this->graphPowerLastTimeSlot < 0)
        this->graphPowerLastTimeSlot = findLastWrittenSlot(this->graphPower.data, timeSlot);

    if (advanceSeries(this->graphPower.data, this->graphPowerLastTimeSlot, timeSlot, this->graphPowerLastValue))
        this->graphPowerIsDirty = true;

    if (this->graphPowerLastValue > 0) {
        if (this->graphPowerIsDirty) {
            #if defined(ENABLE_UTIL_RTCMEMORY)
            Log.verbose(DebugPrint::Function::System, "loop(): save graphPowerSaveToRtc");
            if (this->graphPowerSaveToRtc()) {
                this->graphPowerIsDirty = false;
                Log.debug(DebugPrint::Function::System, "loop(): saved graphPowerSaveToRtc");
            }
            #endif /*ENABLE_UTIL_RTCMEMORY*/
        }

        if (nullptr != onUpdateEvent) {
            onUpdateEvent(StorageType::graphPower);
        }
    }

    // graphYield
    // Verbrauch und Solar sind unabhängige Zähler mit unterschiedlicher
    // Verfügbarkeit (z. B. WR schläft, Zähler meldet weiter) -> eigene Slots.
    timeSlot = (graphYieldDataLength * secondsSinceMidnight) / 86400;
    if (this->graphYieldSolarLastTimeSlot < 0)
        this->graphYieldSolarLastTimeSlot = findLastWrittenSlot(this->graphYield.solar, timeSlot);
    if (this->graphYieldConsLastTimeSlot < 0)
        this->graphYieldConsLastTimeSlot = findLastWrittenSlot(this->graphYield.cons, timeSlot);

    if (advanceSeries(this->graphYield.cons, this->graphYieldConsLastTimeSlot, timeSlot, this->graphYieldConsLastValue))
        this->graphYieldIsDirty = true;
    if (advanceSeries(this->graphYield.solar, this->graphYieldSolarLastTimeSlot, timeSlot, this->graphYieldSolarLastValue))
        this->graphYieldIsDirty = true;

    if (this->graphYieldSolarLastValue > 0 || this->graphYieldConsLastValue > 0) {
        if (this->graphYieldIsDirty) {
            #if defined(ENABLE_UTIL_RTCMEMORY)
            Log.verbose(DebugPrint::Function::System, "loop(): save graphYieldSaveToRtc");
            if (this->graphYieldSaveToRtc()) {
                this->graphYieldIsDirty = false;
                Log.debug(DebugPrint::Function::System, "loop(): saved graphYieldSaveToRtc");
            }
            #endif /*ENABLE_UTIL_RTCMEMORY*/
        }

        if (nullptr != onUpdateEvent) {
            onUpdateEvent(StorageType::graphYield);
        }
    }

    return 0;
}





void HistoryData::getHistoryValues(StorageType type, JsonObject obj) {
    obj["lastValueTs"] = this->globalLastTimestamp;
    obj["offsetHours"] = -2;

    obj["globalYieldDay"] = ah::round2(this->globalYieldDay);

    JsonArray data = obj["value"].to<JsonArray>();
    switch (type) {
        case StorageType::graphPower:
            for (uint16_t i = 0; i < graphPowerDataLength; i++) {
                data[i] = this->graphPower.data[i];
            }
            break;
        case StorageType::graphYield:
            for (uint8_t i = 0; i < graphYieldDataLength; i++) {
                JsonObject obj = data.add<JsonObject>();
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
// Filtert einen kumulativen Zähler (A = letzter akzeptierter, B = Kandidat, C = neuer Wert).
// Ergebnis in state.acceptedValue (historienkontinuierlich) und state.acceptedRawValue (roh).
// Rückgabe true, wenn ein neuer Wert akzeptiert wurde.
bool HistoryData::filterCumulative(CumulativeFilterState& s, uint32_t value, uint32_t timestamp, uint32_t maxPowerW, uint32_t historyBaseline) {
    // Unveränderte Werte sendet die DataRegistry erst nach TTL * FactorResentTtl erneut
    // (Inverter 100 s, Powermeter 150 s). Die Lückengrenze muss deutlich darüber liegen,
    // sonst wird bei Schwachlast jeder Wh-Schritt als Lücke verworfen.
    constexpr uint32_t gapResyncSeconds = 2UL
        * DataManagement::DataRegistry::DefaultTtlPowermeter
        * DataManagement::DataRegistry::FactorResentTtl;   // 300 s

    // Erster Wert legt nur die Basis fest; B wird erst mit C beurteilt.
    if (!s.initialized) {
        s.initialized = true;
        s.acceptedRawValue = value;
        s.acceptedValue = (historyBaseline > 0) ? historyBaseline : value;
        s.acceptedTimestamp = timestamp;
        return false;
    }

    if (!s.pendingValid) {
        s.pendingRawValue = value;
        s.pendingTimestamp = timestamp;
        s.pendingValid = true;
        return false;
    }

    bool changed = false;
    const bool abPlausible = isPlausibleStep(s.acceptedRawValue, s.acceptedTimestamp, s.pendingRawValue, s.pendingTimestamp, maxPowerW);

    // B übernehmen, wenn von A erreichbar oder durch C bestätigt (Zähler-/Summenwechsel).
    // Sonst ist B ein Ausreißer bzw. noch unklar: A bleibt, C wird neuer Kandidat.
    if (abPlausible || isPlausibleStep(s.pendingRawValue, s.pendingTimestamp, value, timestamp, maxPowerW)) {
        const bool abGap = (s.pendingTimestamp > s.acceptedTimestamp)
                        && ((s.pendingTimestamp - s.acceptedTimestamp) > gapResyncSeconds);

        // Nur ein lückenloser, plausibler Schritt zählt als Energie. Nach einer Lücke
        // oder einem bestätigten Sprung wird nur neu synchronisiert (kein Spike).
        if (abPlausible && !abGap)
            s.acceptedValue += s.pendingRawValue - s.acceptedRawValue;

        s.acceptedRawValue = s.pendingRawValue;
        s.acceptedTimestamp = s.pendingTimestamp;
        changed = true;
    }

    s.pendingRawValue = value;
    s.pendingTimestamp = timestamp;
    return changed;
}



uint32_t HistoryData::getSolarMaxPowerW() const {
    uint32_t totalPowerW = 0;

    this->sys->loopThroughInverters([&totalPowerW](Inverter* iv) {
        if (!iv->enable) return;
        for (uint16_t channelPowerW : iv->channelMaxPower)
            totalPowerW += channelPowerW;
    });

    // Fehlende Kanalleistung darf den Filter nicht zu streng machen.
    return (totalPowerW > 0) ? totalPowerW : fallbackMaxPowerW;
}



uint32_t HistoryData::getSolarHistoryBaseline() const {
    return std::max(*std::max_element(this->graphPower.data.begin(), this->graphPower.data.end()),
                    *std::max_element(this->graphYield.solar.begin(), this->graphYield.solar.end()));
}



uint32_t HistoryData::getConsumerHistoryBaseline() const {
    return *std::max_element(this->graphYield.cons.begin(), this->graphYield.cons.end());
}




void HistoryData::onDataUpdate(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if (!this->isInitialized) return;

    for (auto& [topic, point] : data) {
        if (!point.timestamp) continue;

        // solar
        if (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum)) {
            if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal)) {
                uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
                if (value == 0) continue;

                const uint32_t baseline = this->solarFilter.initialized ? 0 : this->getSolarHistoryBaseline();
                if (this->filterCumulative(this->solarFilter, value, point.timestamp, this->getSolarMaxPowerW(), baseline)) {
                    if (this->globalYieldDay < this->solarFilter.acceptedRawValue) this->globalYieldDay = this->solarFilter.acceptedRawValue;
                    if (this->graphPowerLastValue < this->solarFilter.acceptedValue) this->graphPowerLastValue = this->solarFilter.acceptedValue;
                    if (this->graphYieldSolarLastValue < this->solarFilter.acceptedValue) this->graphYieldSolarLastValue = this->solarFilter.acceptedValue;
                }
                Log.verbose(DebugPrint::Function::History, "onDataUpdate(): solar: yield: %d Wh", value);
            }
            continue;
        }

        // solarFc
        if (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Forecast)) {
#if defined(ENABLE_PLUGIN_FORECAST)
            if (topic.field == static_cast<uint8_t>(Forecast::ForecastField::Hourly)) {
                if (topic.index >= graphYieldDataLength) continue;
                uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
                this->graphYield.solarFc[topic.index] = value;
                Log.verbose(DebugPrint::Function::History, "onDataUpdate(): solarFc: hour: %d forecast: %d Wh.", topic.index, value);
                this->graphYieldIsDirty = true;
            }
#endif /*ENABLE_PLUGIN_FORECAST*/
            continue;
        }

        // cons
        if (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Powermeter)) {
#if defined(ENABLE_PLUGIN_POWERMETER)
            if (topic.field == static_cast<uint8_t>(Powermeter_DataField::EnergyImport)) {
                if (topic.index >= graphYieldDataLength) continue;
// TODO: Vergleich topic.index == Config.Powermeter.Cfg.Id == Verbrauchszähler
                uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
                if (value == 0) continue;

                const uint32_t baseline = this->consumerFilter.initialized ? 0 : this->getConsumerHistoryBaseline();
                if (this->filterCumulative(this->consumerFilter, value, point.timestamp, fallbackMaxPowerW, baseline))
                    this->graphYieldConsLastValue = this->consumerFilter.acceptedValue;

                Log.verbose(DebugPrint::Function::History, "onDataUpdate(): cons: yield: %.0f Wh", value);
            }
#endif /*ENABLE_PLUGIN_POWERMETER*/
            continue;
        }

        // consFc
        // uint32_t value = (uint32_t)((point.value * 1000) + 0.5f);
        // if (this->graphYieldConsFcLastValue < value) this->graphYieldConsFcLastValue = value;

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
