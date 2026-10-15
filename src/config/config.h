//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CONFIG_HPP__
    #define __CONFIG_HPP__

    // set EMC_ALLOW_NOT_CONNECTED_PUBLISH flag to 0
    // (https://www.emelis.net/espMqttClient/#compile-time-configuration) to avoid the memory exhaustion when
    // disconnected.
    #ifndef EMC_ALLOW_NOT_CONNECTED_PUBLISH
        #define EMC_ALLOW_NOT_CONNECTED_PUBLISH 0
    #endif

    // globally used
    #define DEF_PIN_OFF 255

    //-------------------------------------
    // WIFI CONFIGURATION
    //-------------------------------------

    // Fallback WiFi Info
    #define FB_WIFI_SSID ""
    #define FB_WIFI_PWD ""

// Access Point Info
// In case there is no WiFi Network or Ahoy can not connect to it, it will act as an Access Point

    #define WIFI_AP_SSID "AHOY-DTU"
    #define WIFI_AP_PWD "esp_8266"

    // If the next line is uncommented, Ahoy will stay in access point mode all the time
    // #define AP_ONLY
    #if defined(AP_ONLY)
        #if defined(ENABLE_MQTT)
            #undef ENABLE_MQTT
        #endif
    #endif

    // timeout for automatic logoff (20 minutes)
    #define LOGOUT_TIMEOUT (20 * 60)

    //-------------------------------------
    // MODULE SELECTOR - done by platform.ini
    //-------------------------------------

    // MqTT connection
    // #define ENABLE_MQTT

    // display plugin
    // #define ENABLE_PLUGIN_DISPLAY

    // history graph (WebUI)
    // #define ENABLE_PLUGIN_HISTORY

    // inverter simulation
    // #define ENABLE_SIMULATOR

    //-------------------------------------
    // CONFIGURATION - COMPILE TIME
    //-------------------------------------

    // ethernet
    #if defined(ETHERNET)
        #define ETH_SPI_HOST SPI2_HOST
        #define ETH_SPI_CLOCK_MHZ 25
        #ifndef DEF_ETH_IRQ_PIN
            #define DEF_ETH_IRQ_PIN 4
        #endif
        #ifndef DEF_ETH_MISO_PIN
            #define DEF_ETH_MISO_PIN 12
        #endif
        #ifndef DEF_ETH_MOSI_PIN
            #define DEF_ETH_MOSI_PIN 13
        #endif
        #ifndef DEF_ETH_SCK_PIN
            #define DEF_ETH_SCK_PIN 14
        #endif
        #ifndef DEF_ETH_CS_PIN
            #define DEF_ETH_CS_PIN 15
        #endif
        #ifndef DEF_ETH_RST_PIN
            #define DEF_ETH_RST_PIN DEF_PIN_OFF
        #endif
    #else /* defined(ETHERNET) */
// time in seconds how long the station info (ssid + pwd) will be tried
        #define WIFI_TRY_CONNECT_TIME 30

// time during the ESP will act as access point on connection failure (to
// station) in seconds
        #define WIFI_AP_ACTIVE_TIME 60
    #endif /* defined(ETHERNET) */

    // default device name
    #define DEF_DEVICE_NAME "AHOY-DTU"

    // default pinout (GPIO Number)
    #if defined(ESP32)
        // this is the default ESP32 (son-S) pinout on the WROOM modules for VSPI,
        // for the ESP32-S3 there is no sane 'default', as it has full flexibility
        // to map its two HW SPIs anywhere and PCBs differ materially,
        // so it has to be selected in the Web UI
        #ifndef DEF_NRF_CS_PIN
            #define DEF_NRF_CS_PIN 5
        #endif
        #ifndef DEF_NRF_CE_PIN
            #define DEF_NRF_CE_PIN 4
        #endif
        #ifndef DEF_NRF_IRQ_PIN
            #define DEF_NRF_IRQ_PIN 16
        #endif
        #ifndef DEF_NRF_MISO_PIN
            #define DEF_NRF_MISO_PIN 19
        #endif
        #ifndef DEF_NRF_MOSI_PIN
            #define DEF_NRF_MOSI_PIN 23
        #endif
        #ifndef DEF_NRF_SCLK_PIN
            #define DEF_NRF_SCLK_PIN 18
        #endif

        #if defined(ETHERNET) && !defined(SPI_HAL)
            #ifndef DEF_CMT_SPI_HOST
                #define DEF_CMT_SPI_HOST SPI3_HOST
            #endif
        #else
            #ifndef DEF_CMT_SPI_HOST
                #define DEF_CMT_SPI_HOST SPI2_HOST
            #endif
        #endif /* defined(ETHERNET) */

        #ifndef DEF_CMT_SCLK
            #define DEF_CMT_SCLK 12
        #endif
        #ifndef DEF_CMT_SDIO
            #define DEF_CMT_SDIO 14
        #endif
        #ifndef DEF_CMT_CSB
            #define DEF_CMT_CSB 27
        #endif
        #ifndef DEF_CMT_FCSB
            #define DEF_CMT_FCSB 26
        #endif
        #ifndef DEF_CMT_IRQ
            #define DEF_CMT_IRQ 34
        #endif
        #ifndef DEF_MOTION_SENSOR_PIN
            #define DEF_MOTION_SENSOR_PIN DEF_PIN_OFF
        #endif
    #else // ESP8266
        #ifndef DEF_NRF_CS_PIN
            #define DEF_NRF_CS_PIN 15
        #endif
        #ifndef DEF_NRF_CE_PIN
            #define DEF_NRF_CE_PIN 0
        #endif
        #ifndef DEF_NRF_IRQ_PIN
            #define DEF_NRF_IRQ_PIN 2
        #endif
        // these are given to relay the correct values via API
        // they cannot actually be moved for ESP82xx models
        #ifndef DEF_NRF_MISO_PIN
            #define DEF_NRF_MISO_PIN 12
        #endif
        #ifndef DEF_NRF_MOSI_PIN
            #define DEF_NRF_MOSI_PIN 13
        #endif
        #ifndef DEF_NRF_SCLK_PIN
            #define DEF_NRF_SCLK_PIN 14
        #endif
        #ifndef DEF_MOTION_SENSOR_PIN
            #define DEF_MOTION_SENSOR_PIN A0
        #endif
    #endif

    #ifndef DEF_I2C_SDA_PIN
        #define DEF_I2C_SDA_PIN 255
    #endif
    #ifndef DEF_I2C_SCL_PIN
        #define DEF_I2C_SCL_PIN 255
    #endif

    #ifndef DEF_LED0
        #define DEF_LED0 DEF_PIN_OFF
    #endif
    #ifndef DEF_LED1
        #define DEF_LED1 DEF_PIN_OFF
    #endif
    #ifndef DEF_LED2
        #define DEF_LED2 DEF_PIN_OFF
    #endif
    #ifdef LED_ACTIVE_HIGH
        #define LED_HIGH_ACTIVE true
    #else
        #define LED_HIGH_ACTIVE false
    #endif

    // number of packets hold in buffer
    #define PACKET_BUFFER_SIZE 30

    // default send interval
    #define SEND_INTERVAL 15

    // maximum human readable inverter name length
    #define MAX_NAME_LENGTH 16

    // maximum buffer length of packet received / sent to RF24 module
    #define MAX_RF_PAYLOAD_SIZE 32

    // Timezone
    #define TIMEZONE 1

    // default NTP server uri
    #define DEF_NTP_SERVER_NAME "pool.ntp.org"

    // default NTP server port
    #define DEF_NTP_PORT 123

    // NTP refresh interval in ms (default 12h)
    #define NTP_REFRESH_INTERVAL 12 * 3600 * 1000

    // default mqtt interval
    #define MQTT_INTERVAL 90

    // default MQTT broker uri
    #define DEF_MQTT_BROKER "\0"

    // default zero-export uri
    #define DEF_ZEXPORT "\0"

    // default MQTT port
    #define DEF_MQTT_PORT 1883

    // default MQTT user
    #define DEF_MQTT_USER "\0"

    // default MQTT pwd
    #define DEF_MQTT_PWD "\0"

    // default MQTT topic
    #define DEF_MQTT_TOPIC "inverter"

    // discovery prefix
    #define MQTT_DISCOVERY_PREFIX "homeassistant"

    // reconnect delay
    #define MQTT_RECONNECT_DELAY 5000

    // maximum custom link length
    #define MAX_CUSTOM_LINK_LEN 100
    #define MAX_CUSTOM_LINK_TEXT_LEN 32
    #if __has_include("config_override.h")
        #include "config_override.h"
    #endif

#endif /*__CONFIG_HPP__*/
