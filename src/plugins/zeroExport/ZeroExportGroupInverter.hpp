//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#ifndef __ZEROEXPORT_GROUP_INVERTER_H__
#define __ZEROEXPORT_GROUP_INVERTER_H__

#include <cstdint>

class ZeroExportGroupInverter {
    public: /* types */
        enum class Action : uint8_t {
            doNone = 0,
            doRestart,
            doTurnOn,
            doTurnOff,
            doActivePowerContr
        };

    public:
        ZeroExportGroupInverter(uint8_t id);
        virtual ~ZeroExportGroupInverter() = default;

        uint8_t getId();

    public:
        // json stored settings
        uint8_t id;
        bool enabled;
        uint16_t powerMin;
        uint16_t powerMax;
        bool turnOff;
        uint8_t invPmTarget;
        uint8_t invPmNewValues;
        uint8_t invPmGetPower;

        // runtime members
        Action action;
        int8_t actionTimer;
        uint32_t actionTimestamp;
        uint16_t power;
        uint16_t MaxPower;
        int32_t limit;
        int32_t limitNew;
        uint8_t waitAck;

        float dcVoltage;


};

#endif /*__ZEROEXPORT_GROUP_INVERTER_H__*/

#endif /*PLUGIN_ZEROEXPORT*/