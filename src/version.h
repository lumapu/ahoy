#ifndef __VERSION_H__
#define __VERSION_H__
#pragma once

#include "defines.h"
#include "config.h"

#define VERSION_MAJOR       0
#define VERSION_MINOR       9
#define VERSION_PATCH       0
#define VERSION_DEV         28905

#define STRINGIFY(x)        #x
#define TOSTRING(x)         STRINGIFY(x)

#define VERSION_STRING \
    TOSTRING(VERSION_MAJOR) "." \
    TOSTRING(VERSION_MINOR) "." \
    TOSTRING(VERSION_PATCH) "." \
    TOSTRING(VERSION_DEV)

#ifdef ENABLE_PROMETHEUS_EP
    #define MODULE_P "P"
#else
    #define MODULE_P ""
#endif

#ifdef ENABLE_MQTT
    #define MODULE_M "M"
#else
    #define MODULE_M ""
#endif

#ifdef ENABLE_PLUGIN_DISPLAY
    #define MODULE_D "D"
#else
    #define MODULE_D ""
#endif

#ifdef ENABLE_PLUGIN_HISTORY
    #define MODULE_H "H"
#else
    #define MODULE_H ""
#endif

#ifdef ENABLE_SYSLOG
    #define MODULE_Y "Y"
#else
    #define MODULE_Y ""
#endif

#ifdef ENABLE_SIMULATOR
    #define MODULE_S "S"
#else
    #define MODULE_S ""
#endif


#ifdef LANG_DE
    #define MODULE_LANG "de"
#else
    #define MODULE_LANG "en"
#endif

#define MODULE_VERSION_STRING MODULE_P MODULE_M MODULE_D MODULE_H MODULE_Y MODULE_S "-" MODULE_LANG


#endif /* __VERSION_H__ */