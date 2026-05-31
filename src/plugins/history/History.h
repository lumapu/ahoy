//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HISTORY_DATA_H__
#define __HISTORY_DATA_H__

#if defined(ENABLE_PLUGIN_HISTORY)

#include <array>
#include <AsyncJson.h>

#include "History_Type.hpp"

#include "../../core/Component.hpp"
#include "../../appInterface.h"
#include "../../hm/HmSystem.hpp"
#include "../../utils/helper.h"
#include "../../config/SettingDtu.h"
#include "../../dataManager/Subscriber/HistorySubscriber.hpp"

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

    public:
        HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent);
        virtual ~HistoryData() = default;

        void setup(SettingDtu *config);
        void loop();

        void getHistoryValues(StorageType type, JsonObject obj);

        void onUpdateConsFc(std::map<SubscriptionTopic, DataManagement::DataPoint>& data);
        void onUpdateSolarFc(std::map<SubscriptionTopic, DataManagement::DataPoint>& data);
        void onUpdateCons(std::map<SubscriptionTopic, DataManagement::DataPoint>& data);
        void onUpdateSolar(std::map<SubscriptionTopic, DataManagement::DataPoint>& data);

    private:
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
        uint16_t graphPowerLastTimeSlot;
        uint32_t graphPowerLastValue;

        Storage_graphYield graphYield;
        uint16_t graphYieldLastTimeSlot;
        uint32_t graphYieldConsFcLastValue;
        uint32_t graphYieldSolarFcLastValue;
        uint32_t graphYieldConsLastValue;
        uint32_t graphYieldSolarLastValue;

        OnUpdateEvent onUpdateEvent;
};

#endif /*ENABLE_PLUGIN_HISTORY*/

#endif /*__HISTORY_DATA_H__*/
