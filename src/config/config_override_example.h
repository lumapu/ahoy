//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CONFIG_OVERRIDE_EXAMPLE_HPP__
    #define __CONFIG_OVERRIDE_EXAMPLE_HPP__

    // each override must be preceded with an #undef statement
    #undef FB_WIFI_SSID
    #define FB_WIFI_SSID "MY_SSID"

    // each override must be preceded with an #undef statement
    #undef FB_WIFI_PWD
    #define FB_WIFI_PWD "MY_WIFI_KEY"

    // ESP32-S3 example pinout
    #undef DEF_CS_PIN
    #define DEF_CS_PIN 37
    #undef DEF_CE_PIN
    #define DEF_CE_PIN 38
    #undef DEF_IRQ_PIN
    #define DEF_IRQ_PIN 47
    #undef DEF_MISO_PIN
    #define DEF_MISO_PIN 48
    #undef DEF_MOSI_PIN
    #define DEF_MOSI_PIN 35
    #undef DEF_SCLK_PIN
    #define DEF_SCLK_PIN 36

// To enable the endpoint for prometheus to scrape data from at /metrics
// #define ENABLE_PROMETHEUS_EP

#endif /*__CONFIG_OVERRIDE_EXAMPLE_HPP__*/
