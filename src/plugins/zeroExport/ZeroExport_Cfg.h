//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ZEROEXPORT_CFG_HPP__
    #define __ZEROEXPORT_CFG_HPP__

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)

        #include <Arduino.h>
        #include <cstdint>
        #include <vector>
        #include <memory>
        #include <functional>

        #include "utils/SampleWindow.hpp"
        #include "plugins/zeroExport/ZeroExport_Type.h"
        #include "plugins/zeroExport/ZeroExport_Cfg_Inverter.h"
        #include "plugins/zeroExport/Pid.hpp"
        #include "plugins/powermeter/Powermeter_Type.h"
        #include "plugins/battery/Battery_Type.h"

class ZeroExport_Cfg {
        //    public: /*types*/
        //        constexpr static uint8_t MaxLengthPmSrc = 100;
        //        constexpr static uint8_t MaxLengthPmJsonPath = 100;

    public: /*types*/
        constexpr static uint8_t MaxLengthName          = 25;
        constexpr static uint8_t PowerMeterBufferLength = 5;
        constexpr static uint8_t pmBufferFieldsMax      = 4;
        constexpr static uint8_t pmBufferValuesMax      = 5;

        struct InverterStatistic {
                uint16_t invId;
                uint16_t invPower;
                uint8_t invPercent;
                Powermeter_DataField invTarget;
                uint32_t lastUpdate;
        };
        constexpr static uint32_t InverterStatistics_maxAge = 120000; // milliseconds

    public:
        ZeroExport_Cfg(uint8_t id);
        virtual ~ZeroExport_Cfg() = default;

        // Non-copyable (unique_ptr makes copying invalid)
        ZeroExport_Cfg(const ZeroExport_Cfg&)            = delete;
        ZeroExport_Cfg& operator=(const ZeroExport_Cfg&) = delete;

        // Movable (std::vector<unique_ptr> supports moving)
        ZeroExport_Cfg(ZeroExport_Cfg&&) noexcept            = default;
        ZeroExport_Cfg& operator=(ZeroExport_Cfg&&) noexcept = default;

        uint8_t getNumberOfInverters();
        ZeroExport_Cfg_Inverter* addInverter(uint8_t id);
        bool removeInverter(ZeroExport_Cfg_Inverter* inv);
        void clearInverters();
        ZeroExport_Cfg_Inverter* findInverterById(uint8_t id);
        void loopThroughInverters(std::function<bool(ZeroExport_Cfg_Inverter* iv)> cb);
        void loopThroughInvertersSorted(std::function<bool(ZeroExport_Cfg_Inverter* iv)> cb, SortFilter filter,
                                        bool ascending);

        void setPower(Powermeter_DataField target = Powermeter_DataField::PowerSum, int32_t power = 0);
        int32_t getPower(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        int32_t getPowerMin(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        int32_t getPowerAvg(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        int32_t getPowerMax(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        uint8_t getPowerNewValues(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        void clearPower(Powermeter_DataField target = Powermeter_DataField::PowerSum);

        uint8_t getTemp(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        uint8_t getRedTemp(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        uint8_t getU(Powermeter_DataField target = Powermeter_DataField::PowerSum);
        uint8_t getRedU(Powermeter_DataField target = Powermeter_DataField::PowerSum);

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
        ZeroExport_State nextState;

        // Powermeter
        uint8_t pmId;
        uint8_t pmValues;
        ZeroExport_PowerFunction pmFunction;
        bool pmIsChanged;
        bool pmIsBlocked;

        // Battery
        uint8_t batId;
        bool batEnabled;

        // Advanced
        int32_t setPoint;
        bool minimum;
        uint16_t powerTolerance;
        uint16_t powerMax;

        // PID controller
        uint8_t Kp;
        uint8_t Ki;
        uint8_t Kd;

        //
        SortFilter prioFunction;

    public:
        // runtime members
        bool sleep;
        uint32_t pm_peviousTsp;
        ZeroExport_PowerData e;
        // float powerSum;
        // float powerL1;
        // float powerL2;
        // float powerL3;
        uint32_t lastRun;
        uint32_t lastRefresh;
        uint16_t wait;

        // bool mainSwitch;

        // ZeroExport_PowerData eSum;
        // ZeroExport_PowerData eOld;
        // ZeroExport_PowerData y;

        // Battery
        #if defined(ENABLE_PLUGIN_BATTERY)
        Battery_DataField batType;
        #endif /*ENABLE_PLUGIN_BATTERY*/
        float batValue;
        float batValueOn;
        float batValueOff;
        bool batSwitch;

        Pid pid[4];

    private:
        // Powermeter
        SampleWindow<int32_t, pmBufferValuesMax> pmWindows[pmBufferFieldsMax];
        std::vector<std::unique_ptr<ZeroExport_Cfg_Inverter>> inverters;
};

    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/

#endif /*__ZEROEXPORT_CFG_HPP__*/
