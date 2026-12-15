//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __AHOYALARMPARSER_HPP__
    #define __AHOYALARMPARSER_HPP__

    #include <cstdint>
    #include <functional>
    #include <Arduino.h>

    #include "hm/hmDefines.h"
    #include "hm/common/AhoyTypes.hpp"

class AhoyAlarmParser {
    public: /* types */
        struct AlarmEntry {
                uint16_t id;
                uint16_t code;
                uint16_t seqIdx;
                uint32_t start;
                uint32_t end;

                AlarmEntry()
                    : id {0}
                    , code {0}
                    , seqIdx {0}
                    , start {0}
                    , end {0} {}

                AlarmEntry(uint16_t id, uint16_t c, uint32_t s, uint32_t e, uint16_t seq = 0)
                    : id {id}
                    , code {c}
                    , seqIdx {seq}
                    , start {s}
                    , end {e} {}
        };

        using AlarmCallback = std::function<void(AlarmEntry alarm)>;

    public:
        static void parseAlarmLog(const uint8_t* pyld, uint16_t len, AlarmCallback cb);
        static String getAlarmStr(uint16_t alarmCode, AhoyLib::Generation generation = AhoyLib::Generation::UNKOWN);
};

#endif /*__AHOYALARMPARSER_HPP__*/
