//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SCHEDULER_HPP__
#define __SCHEDULER_HPP__

#include <functional>
#include <array>
#include <string>

#include <AsyncJson.h>

#include "core/Component.hpp"

class Scheduler : public Component {
    public: /* types */
        enum class Type {
            Sunrise,
            SunriseMqtt,
            Midnight,
            Reboot,
            Heartbeat,
            Webserial,
            Save,
            Network,
            WifiReconnect,
            Ntp,
            Rtc,
            DisableAp,
            InverterInterval,
            InverterCommunication,
            DevControlCmd,
            ZeroValues,
            Protection,
            Uart,
            MqttMinute,
            Display,
            MqttDiscovery,
            ZeroExport,
            OnlineStatistics,
            #if defined(ENABLE_SIMULATOR)
            Simulator,
            #endif
            Unknown,
            COUNT
        };

    private: /* types */
        struct TimerInfo {
            Type type;
            std::string_view name;

            constexpr TimerInfo(Type t, std::string_view n)
                : type(t)
                , name(n)
            {}
        };

        std::array<TimerInfo, static_cast<size_t>(Type::COUNT)> timerInfo {{
            { Type::Sunrise, "Sunrise Update" },
            { Type::SunriseMqtt, "Sunrise MQTT" },
            { Type::Midnight, "Midnight" },
            { Type::Reboot, "Reboot" },
            { Type::Heartbeat, "Heartbeat" },
            { Type::Webserial, "Webserial" },
            { Type::Save, "Save" },
            { Type::Network, "Network" },
            { Type::WifiReconnect, "Wifi reconnect"},
            { Type::Ntp, "Ntp" },
            { Type::Rtc, "Rtc" },
            { Type::DisableAp, "DisableAp" },
            { Type::InverterInterval, "Inverter" },
            { Type::InverterCommunication, "Inv. Communication"},
            { Type::DevControlCmd, "DevControlCmd"},
            { Type::ZeroValues, "Zero Values" },
            { Type::Protection, "Protection" },
            { Type::Uart, "Uart" },
            { Type::MqttMinute, "MQTT Minute" },
            { Type::Display, "Display" },
            { Type::MqttDiscovery, "MQTT Discovery" },
            { Type::ZeroExport, "Zero Export" },
            { Type::OnlineStatistics, "Online Statistics" },
            #if defined(ENABLE_SIMULATOR)
            { Type::Simulator, "Simulator" },
            #endif
            { Type::Unknown, "Unknown" }
        }};

        constexpr static uint8_t MaxNumberOfTickers = 50;

        enum class TimeStep {
            Second = 1,
            Minute = 60,
            Hour = 3600,
            HalfDay = 43200,
            Day = 86400
        };

        using Callback = std::function<void()>;

        struct tickerEntry {
            Callback cb;
            uint32_t timeout;
            uint32_t reload;
            bool isTimestamp;
            Type type;

            tickerEntry()
                : cb(NULL)
                , timeout(0)
                , reload(0)
                , isTimestamp(false)
                , type(Type::Unknown)
            {}

            tickerEntry(Callback cb, uint32_t tmt, uint32_t rl, bool its, Type type)
                : cb(cb)
                , timeout(tmt)
                , reload(rl)
                , isTimestamp(its)
                , type {type}
            {}
        };

    public:
        Scheduler();
        ~Scheduler() = default;

        void setup();
        void loop();
        uint8_t once(Callback cb, uint32_t timeout, Type type);
        uint8_t onceAt(Callback cb, uint32_t timestamp, Type type);
        uint8_t every(Callback cb, uint32_t interval, Type type);
        uint8_t every(Callback cb, TimeStep interval, Type type);

        uint8_t everySec(Callback cb, Type type);
        uint8_t everyMin(Callback cb, Type type);
        uint8_t everyHour(Callback cb, Type type);
        uint8_t every12h(Callback cb, Type type);
        uint8_t everyDay(Callback cb, Type type);

        void setTimestamp(uint32_t ts);
        uint32_t getTimestamp();
        bool resetTickerByType(Type type);
        uint32_t getUptime();
        uint64_t getTimestampMs();
        void resetTicker();

        void getTimerList(JsonObject obj);

    private:
        uint8_t addTicker(Callback c, uint32_t timeout, uint32_t reload, bool isTimestamp, Type type);
        inline void checkTicker();
        constexpr std::string_view type2String(Type type) {
            for (auto&& c : timerInfo)
                if (c.type == type)
                    return c.name;
            return "Unknown";
        }

    private:
        uint32_t timestamp;
        uint32_t uptime;
        uint16_t tsMillis;

        std::array<tickerEntry, MaxNumberOfTickers> ticker;
        std::array<bool, MaxNumberOfTickers> tickerInUse;
        uint32_t localMillis;
        uint32_t prevMillis;
        uint32_t diff;
        uint8_t diffSeconds;
        bool fastTicker;
};

extern Scheduler Timer;

#endif /*__SCHEDULER_HPP__*/
