//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HISTORY_DATA_H__
#define __HISTORY_DATA_H__

#if defined(ENABLE_PLUGIN_HISTORY)

#include <array>
#include "../../appInterface.h"
#include "../../hm/HmSystem.hpp"
#include "../../utils/helper.h"
#include "../../config/SettingDtu.h"
#include "AsyncJson.h"


#include "../../dataManager/Subscriber/HistorySubscriber.hpp"

class HistoryData {
    public: /*types*/
        constexpr static uint16_t DataLength = 256;
        constexpr static const char* const StoragePath = "/history.bin";

        enum class StorageType : uint8_t {
            PowerDay,
            YieldHour
        };

    public: /*types*/
        typedef std::function<void(StorageType type)> OnUpdateEvent;

    private: /*types*/
        enum class GraphState {
            NoTimeSync,
            InPeriod,
            Wait4NewPeriod,
            Wait4Restart
        };
        using SubscriptionTopic = DataManagement::SubscriptionTopic;

    private:
        struct Storage {
            uint16_t refreshCycle = 0;
            uint32_t lastTimestamp = 0;
            uint16_t listIdx = 0; // index for next Element to write into WattArr
            // ring buffer for watt history
            std::array<uint16_t, (DataLength + 1)> data;

            void reset() {
                lastTimestamp = 0;
                listIdx = 0;
                data.fill(0);
            }
        };

    public:
        HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent);
        virtual ~HistoryData() = default;

        void setup(SettingDtu *config);

        void getHistoryValues(StorageType type, JsonObject obj);
        bool isDataValid(void);
        void backupToFile();
        void tickMidnight();

    private:
        void onDataUpdate(std::map<SubscriptionTopic, DataManagement::DataPoint>&);
        void addValueDay(Storage *s, uint16_t value);
        void calcPeriodDay();
        uint32_t getPeriod(StorageType type);
        void getValues(StorageType type, JsonArray data);
        bool getLocalTime(uint32_t utcTs, struct tm &outTm) const;
#if defined(ENABLE_UTIL_RTCMEMORY)
        bool restoreFromRtc();
        void savePowerDayToRtc(const char *reason);
        void saveYieldHourToRtc(const char *reason);
#endif

    private:
        IApp *app;
        HmSystem *sys;

        DataManagement::HistorySubscriber subscriber;

        Storage curPwrDay;
        Storage yieldHour;

        float yieldDaySum;
        uint32_t lastHistoryTs;
        uint32_t yieldHourDayKey;
        uint8_t yieldHourCurrentHour;
        float yieldHourStartValue;
        uint16_t yieldHourCurrentValue = 0;

        GraphState powerGraphState;
        uint32_t pwrGraphStartTime;
        uint32_t pwrGraphEndTime;
        uint32_t pwrGraphPeriod;  // seconds
        bool initialCalcDone;
        bool periodDay24h;

#if defined(ENABLE_UTIL_RTCMEMORY)
        uint32_t lastRtcSavePowerMs = 0;
        uint32_t lastRtcSaveYieldMs = 0;
        bool rtcPowerDirty = false;
        bool rtcYieldDirty = false;
        bool rtcRestored = false;
        uint32_t rtcBootLogAtMs = 0;
        bool rtcDelayedLogDone = false;
#endif

        OnUpdateEvent onUpdateEvent;
};

#endif /*ENABLE_PLUGIN_HISTORY*/
#endif /*__HISTORY_DATA_H__*/
