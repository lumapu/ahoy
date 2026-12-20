//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __COMPONENTCONTROL_HPP__
    #define __COMPONENTCONTROL_HPP__

    #include <array>
    #include <vector>
    #include <string_view>

    #include <esp_task_wdt.h>
    #if defined(ENABLE_COMPONENT_TIMER)
        #include <esp_timer.h>
    #endif

    #include "core/Component.hpp"
    #include "utils/SemaphoreLock.hpp"
    #include "utils/DebugPrint.hpp"

class ComponentControl {
    public: /* types */
        using Type       = Component::Type;
        using SetupCb    = std::function<void()>;
        using LastWillCb = std::function<void()>;

    private:                                             /* types */
        static constexpr uint8_t WdtFeedThreshold = 100; // [ms]
        static constexpr TickType_t MutexTimeout  = 500; // ms

        struct ComponentInfo {
                Type type;
                std::string_view name;

                constexpr ComponentInfo(Type t, std::string_view n)
                    : type(t)
                    , name(n) {}
        };

        std::array<ComponentInfo, static_cast<size_t>(Type::COUNT)> componentInfo {
            {{Type::Scheduler, "Scheduler"},
             {Type::DebugPrint, "DebugPrint"},
             {Type::Syslog, "Syslog"},
             {Type::DataStore, "Data Store"},
             {Type::Dtu, "DTU"},
             {Type::Radio, "Radio"},
             {Type::NrfRadio, "NrfRadio"},
             {Type::CmtRadio, "CmtRadio"},
             {Type::SunEvents, "SunEvents"},
             {Type::Communication, "Communication"},
             {Type::Network, "Network"},
             {Type::WireGuard, "WireGuard"},
             {Type::NtpUpdate, "NtpUpdate"},
             {Type::Webserver, "Webserver"},
             {Type::Webserial, "Webserial"},
             {Type::Mqtt, "Mqtt"},
             {Type::Display, "Display"},
             {Type::HttpQueue, "HttpQueue"},
             {Type::ZeroExport, "ZeroExport"},
             {Type::Powermeter, "Powermeter"},
             {Type::Consumer, "Consumer"},
             {Type::Battery, "Battery"},
             {Type::Forecast, "Forecast"},
             {Type::Cashflow, "Cashflow"},
             {Type::History, "History"},
             {Type::Led, "LED"}}};

    public:
        ComponentControl() {
            mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
            xSemaphoreGive(mutex);
            this->wdtLastFeed = 0;
        }

        virtual ~ComponentControl() = default;

        void componentSetup() {
            esp_task_wdt_reset();
            this->wdtLastFeed = millis();

            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto& component : components) {
                    unsigned long now = millis();
                    if ((now - this->wdtLastFeed) > WdtFeedThreshold) {
                        esp_task_wdt_reset();
                        this->wdtLastFeed = now;
                    }

                    if (component && nullptr != component->setupCallback) {
                        uint32_t startTime = millis();
                        if (component->getSetupTime() == 0) { // only once during lifetime
                            (component->setupCallback)();
                            const uint32_t elapsed = millis() - startTime;
                            component->setSetupTime(elapsed == 0 ? 1 : elapsed);
                        }
                    }
                    // Log.info(DebugPrint::Function::System, "Registered component: %s, free heap: %u bytes",
                    // component->getName().c_str(), ESP.getFreeHeap());
                }
            }
        }

        void reconfigureComponent(Type type) {
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto& component : components) {
                    if (component && component->getType() == type) {
                        Log.info(DebugPrint::Function::System, "Reconfiguring component: %s",
                                 type2String(component->getType()).data());
                        if (nullptr != component->setupCallback) {
                            uint32_t startTime = millis();
                            (component->setupCallback)();
                            component->setSetupTime(millis() - startTime);
                        }
                        return;
                    }
                }
            }
            yield();
        }

        void componentLoop() {
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                // high prio tasks which notified to run immediately
                for (auto& component : components) {
                    if (component && !component->getPreventLoop() && component->consumeImmediateRun()) {
                        executeComponentLoop(component, millis());
                    }
                }

                // all components
                for (auto& component : components) {
                    unsigned long now = millis();
                    if ((now - this->wdtLastFeed) > WdtFeedThreshold) {
                        esp_task_wdt_reset();
                        this->wdtLastFeed = now;
                    }

                    if (component && !component->getPreventLoop()) {
                        if (static_cast<int32_t>(now - component->nextRun) >= 0) {
                            executeComponentLoop(component, now);
                        }
                    }
                }
            }
            yield();
        }

        void componentLastWill() {
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto& component : components) {
                    unsigned long now = millis();
                    if ((now - this->wdtLastFeed) > WdtFeedThreshold) {
                        esp_task_wdt_reset();
                        this->wdtLastFeed = now;
                    }

                    if (component && (nullptr != component->lastWillCallback)) {
                        (component->lastWillCallback)();
                    }
                }
            }
            yield();
        }

        void registerComponent(Component* component, SetupCb setupCb = nullptr, LastWillCb lastWillCb = nullptr) {
            if (component) {
                SemaphoreLock lock(mutex, MutexTimeout);
                if (lock) {
                    for (auto& comp : components) {
                        if (comp == component) {
                            Log.warn(DebugPrint::Function::System, "Component already registered: %s",
                                     type2String(component->getType()).data());
                            return;
                        }
                    }

                    if (nullptr != setupCb)
                        component->setupCallback = setupCb;

                    if (nullptr != lastWillCb)
                        component->lastWillCallback = lastWillCb;

                    component->nextRun = millis(); // needed if a component is registered after ~12 days uptime
                    components.push_back(component);
                }
            }
        }

        void unregisterComponent(Type type) {
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto it = components.begin(); it != components.end(); ++it) {
                    if ((*it)->getType() == type) {
                        Log.info(DebugPrint::Function::System, "Unregistering component: %s",
                                 type2String((*it)->getType()).data());
                        components.erase(it);
                        return;
                    }
                }
            }
        }

        void componentSetUpdateState() {
            static const std::vector<Type> keeyTypes = {Type::DebugPrint, Type::Scheduler, Type::Network,
                                                        Type::Webserver,  Type::Webserial, Type::HttpQueue};

            SemaphoreLock lock(mutex, MutexTimeout);
            if (!lock)
                return;

            for (auto it = components.begin(); it != components.end();) {
                const Type type = (*it)->getType();
                bool keep = std::any_of(keeyTypes.begin(), keeyTypes.end(), [&](const Type t) { return t == type; });

                if (!keep) {
                    Log.info(DebugPrint::Function::System, "Unregistering component: %s",
                             type2String((*it)->getType()).data());
                    it = components.erase(it); // erase returns the next iterator
                } else
                    ++it; // skip to next
            }
        }

    #if defined(ENABLE_COMPONENT_TIMER)
        void getComponentTimings(JsonObject obj) {
            JsonArray arr              = obj["components"].to<JsonArray>();
            const uint64_t uptimeUs    = esp_timer_get_time();
            const double uptimeSeconds = static_cast<double>(uptimeUs) / 1000000.0;
            std::vector<Component*> sortedComponents;
            {
                SemaphoreLock lock(mutex, MutexTimeout);
                if (lock)
                    sortedComponents = components;
            }

            // sort by name
            std::sort(sortedComponents.begin(), sortedComponents.end(), [this](Component* a, Component* b) {
                return type2String(a->getType()) < type2String(b->getType());
            });
            for (auto& component : sortedComponents) {
                int setuptime            = (component->setupCallback == nullptr) ? -1 : component->getSetupTime();
                JsonObject compObj       = arr.add<JsonObject>();
                const uint64_t callCount = component->getLoopCallCount();
                const bool hasTiming     = callCount > 0;
                compObj["name"]          = type2String(component->getType()).data();
                compObj["total"] = hasTiming && uptimeUs > 0 ? static_cast<double>(component->getTotalLoopTimeUs()) *
                                                                   100.0 / static_cast<double>(uptimeUs)
                                                             : -1.0;
                compObj["calls_s"] =
                    hasTiming && uptimeSeconds > 0.0 ? static_cast<double>(callCount) / uptimeSeconds : -1.0;
                compObj["max_us"] = hasTiming ? static_cast<int>(component->getMaxLoopTimeUs()) : -1;
                compObj["setup"]  = setuptime;
            }
        }
    #endif

    private:
        void executeComponentLoop(Component* component, unsigned long now) {
    #if defined(ENABLE_COMPONENT_TIMER)
            uint32_t startTimeUs = micros();
    #endif

            uint32_t ms        = component->loop();
            component->nextRun = now + ms;

    #if defined(ENABLE_COMPONENT_TIMER)
            const uint32_t loopTimeUs = micros() - startTimeUs;
            component->updateTimeInfo(loopTimeUs);
            if (loopTimeUs > 4000000) {
                Log.info(DebugPrint::Function::System, "LoopTime: %dms, Component: %d", loopTimeUs / 1000,
                         component->getType());
            }
    #endif
        }

        constexpr std::string_view type2String(Type type) {
            for (auto&& c : componentInfo)
                if (c.type == type)
                    return c.name;
            return "Unknown";
        }

    private:
        std::vector<Component*> components;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;

        unsigned long wdtLastFeed;
};

#endif /*__COMPONENTCONTROL_HPP__*/
