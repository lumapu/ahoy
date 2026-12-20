//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __STORE_DEFINES_HPP__
    #define __STORE_DEFINES_HPP__

    #if defined(ENABLE_UTIL_STORE)

        #define STORE_STATE 0x00
        #define STORE_STATE__OK 0x01

        #define STORE_VERSION 0x01
        #define STORE_VERSION__001 0x01

        #define STORE_START 0x02

        #define STORE_ENABLE_PLUGIN_BATTERY_MAiNSWITCH 0x02
        #define STORE_ENABLE_PLUGIN_BATTERY_MAiNSWITCH__SIZE 4

        #define STORE_END 0x255

    #endif /*ENABLE_UTIL_STORE*/

#endif /*__STORE_DEFINES_HPP__*/
