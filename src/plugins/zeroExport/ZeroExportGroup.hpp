//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

#ifndef __ZEROEXPORT_GROUP_H__
#define __ZEROEXPORT_GROUP_H__

#include <Arduino.h>
#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

#include "ZeroExportType.h"
#include "../powermeter/PowermeterType.h"
#include "ZeroExportGroupInverter.hpp"

class ZeroExportGroup {
//    public: /*types*/
//        constexpr static uint8_t MaxLengthPmSrc = 100;
//        constexpr static uint8_t MaxLengthPmJsonPath = 100;

    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t PowerMeterBufferLength = 5;
        constexpr static uint8_t pmBufferFieldsMax = 4;
        constexpr static uint8_t pmBufferMax = 5;

        struct InverterStatistic {
            uint16_t invId;
            uint16_t invPower;
            uint8_t invPercent;
            Powermeter_DataField invTarget;
            uint32_t lastUpdate;
        };
        constexpr static uint32_t InverterStatistics_maxAge = 120000; // milliseconds

    public:
        ZeroExportGroup(uint8_t id);
        virtual ~ZeroExportGroup() = default;

        // Non-copyable (unique_ptr makes copying invalid)
        ZeroExportGroup(const ZeroExportGroup&) = delete;
        ZeroExportGroup& operator=(const ZeroExportGroup&) = delete;

        // Movable (std::vector<unique_ptr> supports moving)
        ZeroExportGroup(ZeroExportGroup&&) noexcept = default;
        ZeroExportGroup& operator=(ZeroExportGroup&&) noexcept = default;

        uint8_t getNumberOfInverters();
        ZeroExportGroupInverter* addInverter(uint8_t id);
        bool removeInverter(ZeroExportGroupInverter* inv);
        void clearInverters();
        ZeroExportGroupInverter* findInverterById(uint8_t id);
        void loopThroughInverters(std::function<bool(ZeroExportGroupInverter* iv)> cb);
        void loopThroughInvertersSorted(std::function<bool(ZeroExportGroupInverter* iv)> cb, bool ascending);

        void setPower(Powermeter_DataField target = Powermeter_DataField::PowerSum, int16_t power = 0);
        int16_t getPower(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        int16_t getPowerMin(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        int16_t getPowerAvg(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        int16_t getPowerMax(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        uint8_t getPowerNewValues(Powermeter_DataField target = Powermeter_DataField::PowerSum);

        // void inverterStatistics_Set(uint8_t invId, uint16_t invPower, uint8_t invPercent, Powermeter_DataField invTarget, uint32_t tsp);
        // uint8_t inverterStatistics_getInverterToInc(Powermeter_DataField invTarget);
        // uint8_t inverterStatistics_getInverterToReduce(Powermeter_DataField invTarget);
        // void inverterStatistics_reorg();
        // int32_t inverterStatistics_getCfgPower(Powermeter_DataField invTarget);

    private:
        uint8_t getBufferIndex(Powermeter_DataField target);

    public:
        // json stored settings
        // General
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration
        bool enabled;
        char name[MaxLengthName];

        ZeroExport_State state;

        // Powermeter
        uint8_t pmId;
        Powermeter_DataField pmTarget;
        ZeroExport_PowerFunction pmFunction;
        uint8_t pmNewValues;
        bool pmIsChanged;

        // Battery
        bool batEnabled;
        uint8_t batId;

        // Advanced
        int32_t setPoint;
        bool minimum;
        uint16_t powerTolerance;
        uint16_t powerMax;

        // PID controller
        uint8_t Kp;
        uint8_t Ki;
        uint8_t Kd;

    public:
        // runtime members
        bool sleep;
        uint32_t pm_peviousTsp;
        ZeroExport_PowerData e;
        // int32_t RegelabweichungSum;
        // int32_t RegelabweichungL1;
        // int32_t RegelabweichungL2;
        // int32_t RegelabweichungL3;
        float powerSum;
        float powerL1;
        float powerL2;
        float powerL3;
        uint32_t lastRun;
        uint32_t lastRefresh;
        uint16_t wait;

        bool mainSwitch;

        ZeroExport_PowerData eSum;
        //float eSum;
        ZeroExport_PowerData eOld;
        //float eOld;
        ZeroExport_PowerData y;
        // float y;

    private:
        // Powermeter
        int16_t pmBuffer[pmBufferFieldsMax][pmBufferMax];
        uint8_t pmBufferPos[pmBufferFieldsMax];
        uint8_t pmBufferNewValues[pmBufferFieldsMax];

        // Inverters
        // std::vector<InverterStatistic> InverterStatistics;

        std::vector<std::unique_ptr<ZeroExportGroupInverter>> inverters;

};

#endif /*__ZEROEXPORT_GROUP_H__*/

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/