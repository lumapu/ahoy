//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#ifndef __PLUGIN_CONSUMER_CFG_HPP__
#define __PLUGIN_CONSUMER_CFG_HPP__

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

class ConsumerCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthUrl = 100;
        constexpr static uint8_t MaxLengthUser = 25;
        constexpr static uint8_t MaxLengthPass = 25;
        constexpr static uint8_t MaxLengthCred = 64;
        constexpr static uint8_t MaxLengthJsonpath = 100;

        enum class consumerType : uint8_t {
            None = 0U
//            #if defined(CON_TYPE_SHELLY)
            , Shelly = 1U
//            #endif
//            #if defined(CON_TYPE_TASMOTA)
            , Tasmota = 2U
//            #endif
//            #if defined(CON_TYPE_MQTT)
            , Mqtt = 3U
//            #endif
//            #if defined(ZEROEXPORT_POWERMETER_HICHI)
//            , Hichi = 4U
//            #endif
//            #if defined(ZEROEXPORT_POWERMETER_TIBBER)
//            , Tibber = 5U
//            #endif
//            #if defined(ZEROEXPORT_POWERMETER_SHRDZM)
//            , Shrdzm = 6U
//            #endif
        };

    public:
    ConsumerCfg(uint8_t id);
        virtual ~ConsumerCfg() = default;

    public:
        uint8_t id;

        bool enabled;
        char name[MaxLengthName];

uint32_t istwertTsp;
uint8_t istwertValue;

consumerType type;

char url[MaxLengthUrl];
char jsonPathState[MaxLengthUser];
char jsonPathPercent[MaxLengthUser];

        uint8_t refresh;
        uint32_t previousTsp;
        char user[MaxLengthUser];
        char pass[MaxLengthPass];
        char cred[MaxLengthCred];
        char jsonpath[MaxLengthJsonpath];
//        consumerTarget con_target;



};

#endif /*__PLUGIN_CONSUMER_CFG_HPP__*/

#endif /*PLUGIN_CONSUMER*/