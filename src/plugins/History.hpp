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


class HistoryData {
    public: /*types*/
        constexpr static uint16_t DataLength = 256;

        enum class StorageType : uint8_t {
            Power,
            PowerDay,
            Yield
        };
    private: /*types*/
        enum class GraphState {
            NoTimeSync,
            InPeriod,
            Wait4NewPeriod,
            Wait4Restart
        };

    private:
        struct storage_t {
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
        HistoryData(IApp *app, HmSystem *sys, uint32_t *timestamp);
        virtual ~HistoryData() = default;

        void setup(SettingDtu *config);
        void tickerSecond();

        uint16_t valueAt(StorageType type, uint16_t i);

        uint16_t getMaximumDay() ;
        uint32_t getLastValueTs(StorageType type);
        uint32_t getPeriod(StorageType type);

        bool isDataValid(void) ;

        #if defined(ENABLE_HISTORY_LOAD_DATA)
        void addValue(HistoryStorageType historyType, uint8_t valueType, uint32_t value) ;
        #endif

    private:
        void addValue(storage_t *s, uint16_t value);
        void addValueDay(storage_t *s, uint16_t value);

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        storage_t curPwr;
        storage_t curPwrDay;
        #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
        storage_t mYieldDay;
        #endif

        bool dayStored;
        uint16_t maximumDay;
        uint32_t lastValueTs;

        GraphState powerGraphState;
        uint32_t pwrGraphStartTime;
        uint32_t pwrGraphEndTime;
        uint32_t pwrGraphPeriod;  // seconds
};

#endif /*ENABLE_HISTORY*/
#endif /*__HISTORY_DATA_H__*/
