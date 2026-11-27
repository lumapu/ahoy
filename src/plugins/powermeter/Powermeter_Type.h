//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __POWERMETER_TYPE_HPP__
    #define __POWERMETER_TYPE_HPP__

    #if defined(ENABLE_PLUGIN_POWERMETER)

        #include <cstdint>

enum class Powermeter_Type : uint8_t {
    NONE = 0U
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP)
    ,
    Shelly_3EM_http = 1U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT) && defined(ENABLE_MQTT)
    ,
    Shelly_3EM_mqtt = 2U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP)
    ,
    Shelly_Pro_3EM_http = 3U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT) && defined(ENABLE_MQTT)
    ,
    Shelly_Pro_3EM_mqtt = 4U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP)
    ,
    Shelly_Pro_3EM_ahoyscript_http = 5U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT) && defined(ENABLE_MQTT)
    ,
    Shelly_Pro_3EM_ahoyscript_mqtt = 6U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP)
    ,
    Tasmota_http = 11U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT) && defined(ENABLE_MQTT)
    ,
    Tasmota_mqtt = 12U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP)
    ,
    Tasmota_Ottelo_Tas_http = 13U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT) && defined(ENABLE_MQTT)
    ,
    Tasmota_Ottelo_Tas_mqtt = 14U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP)
    ,
    Tasmota_Ottelo_Tc_http = 15U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT) && defined(ENABLE_MQTT)
    ,
    Tasmota_Ottelo_Tc_mqtt = 16U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP)
    ,
    Tibber_http = 21U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP)
    ,
    Shrdzm_http = 22U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP)
    ,
    Ecotracker_http = 23U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT) && defined(ENABLE_MQTT)
    ,
    Userdefined_mqtt = 240U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP)
    ,
    Userdefined_Json_http = 241U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP*/
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT) && defined(ENABLE_MQTT)
    ,
    Userdefined_Json_mqtt = 242U
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT*/
};

enum class Powermeter_State : uint8_t {
    NONE = 0U,
    ENABLED,
    INIT,
    SEND_REQUEST,
    WAIT_FOR_RESPONSE,
    OK,
    FAILED,
    ERROR,
    DO_NOTHING
};

// if idizies are updated, keep in mind to update setup.html as well
enum class Powermeter_DataField : uint8_t {
    PowerSum = 0,
    PowerL1,
    PowerL2,
    PowerL3,
    EnergyImport,
    EnergyExport,
    All = 0xFF
};

        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP)
typedef struct {
        const unsigned char OBIS[6];
        void (*Fn)(double&);
        float* Arg;
} OBISHandler;
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/

    #endif /*ENABLE_PLUGIN_POWERMETER*/

#endif /*__POWERMETER_TYPE_HPP__*/
