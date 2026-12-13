//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HISTORY_HPP__
#define __HISTORY_HPP__

#if defined(ENABLE_PLUGIN_HISTORY)

#include <array>
#include <AsyncJson.h>

#include "plugins/history/History_Type.hpp"

#include "core/Component.hpp"
#include "appInterface.h"
#include "hm/HmSystem.hpp"
#include "utils/helper.h"
#include "config/SettingDtu.h"
#include "dataManager/Subscriber/HistorySubscriber.hpp"

class HistoryData : public Component {
    public: /*types*/
        #if defined(ENABLE_UTIL_RTCMEMORY)
        constexpr static uint32_t graphPowerRtcSaveIntervalMs = 5UL * 60UL * 1000UL;   // 5 min
        constexpr static uint32_t graphYieldRtcSaveIntervalMs = 5UL * 60UL * 1000UL;   // 5 min
        #endif /*ENABLE_UTIL_RTCMEMORY*/

        enum class StorageType : uint8_t {
            graphPower,
            graphYield
        };

    public: /*types*/
        typedef std::function<void(StorageType type)> OnUpdateEvent;

    private: /*types*/
        using SubscriptionTopic = DataManagement::SubscriptionTopic;

        // Großzügige Obergrenze (W) für die Plausibilitätsprüfung kumulativer Zähler.
        constexpr static uint32_t fallbackMaxPowerW = 20000;

        struct CumulativeFilterState {
            bool initialized = false;
            bool pendingValid = false;
            uint32_t acceptedRawValue = 0;
            uint32_t acceptedValue = 0;
            uint32_t acceptedTimestamp = 0;
            uint32_t pendingRawValue = 0;
            uint32_t pendingTimestamp = 0;
        };

    public:
        HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent);
        virtual ~HistoryData() = default;

        void setup(SettingDtu *config);
        uint32_t loop();

        void getHistoryValues(StorageType type, JsonObject obj);

        void onDataUpdate(std::map<SubscriptionTopic, DataManagement::DataPoint>& data);

    private:
        bool filterCumulative(CumulativeFilterState& s, uint32_t value, uint32_t timestamp, uint32_t maxPowerW, uint32_t historyBaseline);
        uint32_t getSolarMaxPowerW() const;
        uint32_t getSolarHistoryBaseline() const;
        uint32_t getConsumerHistoryBaseline() const;

        // bool getLocalTime(uint32_t utcTs, struct tm &outTm) const;

        #if defined(ENABLE_UTIL_RTCMEMORY)
        bool graphPowerRestoreFromRtc();
        bool graphPowerSaveToRtc();
        #endif /*ENABLE_UTIL_RTCMEMORY*/

        #if defined(ENABLE_UTIL_RTCMEMORY)
        bool graphYieldRestoreFromRtc();
        bool graphYieldSaveToRtc();
        #endif /*ENABLE_UTIL_RTCMEMORY*/

    private:
        IApp *app;
        HmSystem *sys;

        DataManagement::HistorySubscriber subscriber;

        bool isInitialized;

        unsigned long lastRun;

        float globalYieldDay;
        uint32_t globalLastTimestamp;

        Storage_graphPower graphPower;
        bool graphPowerIsDirty;
        int16_t graphPowerLastTimeSlot;
        uint32_t graphPowerLastValue;

        Storage_graphYield graphYield;
        bool graphYieldIsDirty;
        int16_t graphYieldSolarLastTimeSlot;
        int16_t graphYieldConsLastTimeSlot;
        uint32_t graphYieldConsFcLastValue;
        uint32_t graphYieldSolarFcLastValue;
        uint32_t graphYieldConsLastValue;
        uint32_t graphYieldSolarLastValue;

        CumulativeFilterState solarFilter;
        CumulativeFilterState consumerFilter;

        OnUpdateEvent onUpdateEvent;
};

#endif /*ENABLE_PLUGIN_HISTORY*/

#endif /*__HISTORY_HPP__*/
