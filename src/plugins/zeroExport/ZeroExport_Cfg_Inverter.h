//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ZEROEXPORT_CFG_INVERTER_HPP__
    #define __ZEROEXPORT_CFG_INVERTER_HPP__

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)

        #include <cstdint>

        #include "plugins/powermeter/Powermeter_Type.h"
        #include "plugins/powermeter/PowermeterCfg.hpp"
        #include "plugins/zeroExport/ZeroExport_Type.h"

class ZeroExport_Cfg_Inverter {
    public:
        ZeroExport_Cfg_Inverter(uint8_t id);
        virtual ~ZeroExport_Cfg_Inverter() = default;

        uint8_t getId();

    public:
        // json stored settings
        uint8_t id;
        uint64_t serial;
        uint8_t pos;
        bool enabled;
        uint16_t powerMin;
        uint16_t powerMax;
        bool turnOff;
        Powermeter_DataField invPmTarget;
        uint8_t invPmNewValues;
        ZeroExport_PowerFunction invPmGetPower;
        bool ivBatEnabled;
        uint8_t ivBatId;

        // runtime members
        ZeroExport_Cfg_Inverter_Action action;
        uint16_t power;
        uint16_t MaxPower;
        uint16_t limit;
        uint8_t limitProzent;
        uint16_t limitNew;
        uint8_t waitAck;
        int8_t countTurnOnOff;

        float dcVoltage;

        int16_t temperature;
        int16_t temperatureMax;
        uint8_t powerMaxTemperatureProzent;
        uint16_t powerMaxTemperature;
};

    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/

#endif /*__ZEROEXPORT_CFG_INVERTER_HPP__*/
