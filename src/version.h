//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __VERSION_HPP__
    #define __VERSION_HPP__

    #include "defines.h"
    #include "config/config.h"

    #define VERSION_MAJOR 0
    #define VERSION_MINOR 9
    #define VERSION_PATCH 0
    #define VERSION_DEV 672002

    #define STRINGIFY(x) #x
    #define TOSTRING(x) STRINGIFY(x)

    #define VERSION_STRING                                                                                             \
        TOSTRING(VERSION_MAJOR) "." TOSTRING(VERSION_MINOR) "." TOSTRING(VERSION_PATCH) "." TOSTRING(VERSION_DEV)

#endif /*__VERSION_HPP__*/
