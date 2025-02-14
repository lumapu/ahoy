//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#ifndef __PLUGIN_ZEROEXPORT_CFG_HPP__
#define __PLUGIN_ZEROEXPORT_CFG_HPP__

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

class powermeterCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthUrl = 100;
        constexpr static uint8_t MaxLengthUser = 25;
        constexpr static uint8_t MaxLengthPass = 25;
        constexpr static uint8_t MaxLengthCred = 64;
        constexpr static uint8_t MaxLengthJsonpath = 100;

        enum class PowermeterType : uint8_t {
            None = 0U
            #if defined(ZEROEXPORT_POWERMETER_SHELLY)
            , Shelly = 1U
            #endif
            #if defined(ZEROEXPORT_POWERMETER_TASMOTA)
            , Tasmota = 2U
            #endif
            #if defined(ZEROEXPORT_POWERMETER_HICHI)
            , Mqtt = 3U
            #endif
            #if defined(ZEROEXPORT_POWERMETER_HICHI)
            , Hichi = 4U
            #endif
            #if defined(ZEROEXPORT_POWERMETER_TIBBER)
            , Tibber = 5U
            #endif
            #if defined(ZEROEXPORT_POWERMETER_SHRDZM)
            , Shrdzm = 6U
            #endif
        };

    public:
        powermeterCfg(uint8_t id);
        virtual ~powermeterCfg() = default;

    public:
        uint8_t id;

        bool enabled;
        char name[MaxLengthName];

        PowermeterType type;
        uint8_t refresh;
        char url[MaxLengthUrl];
        char user[MaxLengthUser];
        char pass[MaxLengthPass];
        char cred[MaxLengthCred];
        char jsonpath[MaxLengthJsonpath];
//        PowermeterTarget pm_target;



};

#endif /*__PLUGIN_ZEROEXPORT_CFG_HPP__*/

#endif /*PLUGIN_ZEROEXPORT*/