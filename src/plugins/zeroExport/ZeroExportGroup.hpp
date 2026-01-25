//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

#ifndef __ZEROEXPORT_GROUP_H__
#define __ZEROEXPORT_GROUP_H__

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

#include "ZeroExportGroupInverter.hpp"

class ZeroExportGroup {
//    public: /*types*/
//        constexpr static uint8_t MaxLengthPmSrc = 100;
//        constexpr static uint8_t MaxLengthPmJsonPath = 100;

    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t PowerMeterBufferLength = 5;

        enum class PowermeterTarget : uint8_t {
            Sum,
            L1,
            L2,
            L3
        };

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

    public:
        // json stored settings
        // General
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration
        bool enabled;
        char name[MaxLengthName];

        // Powermeter
        uint8_t pmId;
        PowermeterTarget pmTarget;

        // Battery
        bool batEnabled;
        uint8_t batId;

        // Advanced
        int16_t setPoint;
        bool minimum;
        uint8_t powerTolerance;
        uint16_t powerMax;

        // PID controller
        uint8_t Kp;
        uint8_t Ki;
        uint8_t Kd;

    public:
        // runtime members
        bool sleep;
        uint32_t pm_peviousTsp;
        int16_t RegelabweichungSum;
        int16_t RegelabweichungL1;
        int16_t RegelabweichungL2;
        int16_t RegelabweichungL3;
        float powerSum;
        float powerL1;
        float powerL2;
        float powerL3;
        uint32_t lastRun;
        uint32_t lastRefresh;
        uint16_t wait;

        bool mainSwitch;

        float eSum;
        float eOld;
        float y;


        float powerMeterBuffer[PowerMeterBufferLength];
        uint8_t powerMeterBufferPos;

    private:
        std::vector<std::unique_ptr<ZeroExportGroupInverter>> inverters;

};

#endif /*__ZEROEXPORT_GROUP_H__*/

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/