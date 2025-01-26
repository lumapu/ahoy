//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HISTORY_DATA_H__
#define __HISTORY_DATA_H__

#if defined(ENABLE_HISTORY)

#include <array>
#include "../appInterface.h"
#include "../hm/HmSystem.hpp"
#include "../utils/helper.h"
#include "../config/SettingDtu.h"
#include "AsyncJson.h"


class HistoryData {
    public: /*types*/
        constexpr static uint16_t DataLength = 256;
        constexpr static const char* const StoragePath = "/history.bin";

        enum class StorageType : uint8_t {
            Power,
            PowerDay,
            Yield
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

    private:
        struct Storage {
            uint16_t refreshCycle = 0;
            uint16_t loopCnt = 0;
            uint16_t listIdx = 0; // index for next Element to write into WattArr
            // ring buffer for watt history
            std::array<uint16_t, (DataLength + 1)> data;

            void reset() {
                loopCnt = 0;
                listIdx = 0;
                data.fill(0);
            }
        };

    public:
        HistoryData(IApp *app, HmSystem *sys, uint32_t *timestamp, OnUpdateEvent onUpdateEvent);
        virtual ~HistoryData() = default;

        void setup(SettingDtu *config);
        void tickerSecond();

        uint16_t valueAt(StorageType type, uint16_t i);
        void getValues(StorageType type, JsonArray obj);
        //String getEncodedValues(StorageType type);

        bool isDataValid(void) ;
        uint16_t getMaximumDay() ;
        uint32_t getLastValueTs(StorageType type);
        uint32_t getPeriod(StorageType type);

        void backupToFile();

    private:
        void addValue(Storage *s, uint16_t value);
        void addValueDay(Storage *s, uint16_t value);
        void calcPeriodDay();

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        Storage curPwr;
        Storage curPwrDay;
        #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
        Storage mYieldDay;
        #endif

        bool dayStored;
        uint16_t maximumDay;
        uint32_t lastValueTs;

        GraphState powerGraphState;
        uint32_t pwrGraphStartTime;
        uint32_t pwrGraphEndTime;
        uint32_t pwrGraphPeriod;  // seconds
        bool initialCalcDone;
        bool periodDay24h;

        OnUpdateEvent onUpdateEvent;
};

#endif /*ENABLE_HISTORY*/
#endif /*__HISTORY_DATA_H__*/
