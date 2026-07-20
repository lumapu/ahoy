//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOY_ALARM_PARSER_HPP__
#define __AHOY_ALARM_PARSER_HPP__

#pragma once

#include <cstdint>
#include <functional>
#include <Arduino.h>

#include "hmDefines.h"
#include "common/AhoyTypes.hpp"

class AhoyAlarmParser {
    public: /* types */
        struct AlarmEntry {
            uint16_t id;
            uint16_t code;
            uint32_t start;
            uint32_t end;

            AlarmEntry()
                : id {0}
                , code {0}
                , start {0}
                , end {0}
            {}

            AlarmEntry(uint16_t id, uint16_t c, uint32_t s, uint32_t e)
                : id {id}
                , code {c}
                , start {s}
                , end {e}
            {}
        };

        using AlarmCallback = std::function<void(AlarmEntry alarm)>;

    public:
        static void parseAlarmLog(const uint8_t* pyld, uint16_t len, AlarmCallback cb);
        static String getAlarmStr(uint16_t alarmCode, AhoyLib::Generation generation = AhoyLib::Generation::UNKOWN);
};

#endif /*__AHOY_ALARM_PARSER_HPP__*/