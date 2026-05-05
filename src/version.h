#ifndef __VERSION_H__
#define __VERSION_H__
#pragma once

#include "defines.h"
#include "config.h"

#define VERSION_MAJOR       0
#define VERSION_MINOR       9
#define VERSION_PATCH       0
#define VERSION_DEV         446

#define STRINGIFY(x)        #x
#define TOSTRING(x)         STRINGIFY(x)

#define VERSION_STRING \
    TOSTRING(VERSION_MAJOR) "." \
    TOSTRING(VERSION_MINOR) "." \
    TOSTRING(VERSION_PATCH) "." \
    TOSTRING(VERSION_DEV)

#endif /* __VERSION_H__ */