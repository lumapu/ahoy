#ifndef __COMPONENT_CONTROL_HPP__
#define __COMPONENT_CONTROL_HPP__

#pragma once

#include <vector>

#include <esp_task_wdt.h>

#include "Component.hpp"
#include "../utils/SemaphoreLock.hpp"
#include "../utils/DebugPrint.hpp"

class ComponentControl {
    private: /* types */
        static constexpr uint8_t WdtFeedThreshold = 100; // [ms]
        static constexpr TickType_t MutexTimeout = 500; // ms

    public:
        ComponentControl() {
            mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
            xSemaphoreGive(mutex);
        }

        virtual ~ComponentControl() = default;

        void componentSetup() {
            uint32_t lastFeed = 0;

            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto& component : components) {
                    unsigned long now = millis();
                    if((now - lastFeed) > WdtFeedThreshold) {
                        esp_task_wdt_reset();
                        lastFeed = now;
                    }

                    if (component && nullptr != component->setupCallback) {
                        uint32_t startTime = millis();
                        (component->setupCallback)();
                        component->setSetupTime(millis() - startTime);
                    }
                    //Log.info("Registered component: %s, free heap: %u bytes", component->getName().c_str(), ESP.getFreeHeap());
                }
            }
        }

        void reconfigureComponent(const std::string& name) {
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto& component : components) {
                    if (component && component->getName() == name) {
                        Log.info("Reconfiguring component: %s", name.c_str());
                        if (nullptr != component->setupCallback) {
                            uint32_t startTime = millis();
                            (component->setupCallback)();
                            component->setSetupTime(millis() - startTime);
                        }
                        return;
                    }
                }
            }
        }

        void componentLoop() {
            uint32_t lastFeed = 0;

            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for (auto& component : components) {
                    uint32_t now = millis();
                    if((now - lastFeed) > WdtFeedThreshold) {
                        esp_task_wdt_reset();
                        lastFeed = now;
                    }

                    if (component && !component->getPreventLoop()) {
                        uint32_t startTime = millis();
                        component->loop();
                        component->updateTimeInfo(millis() - startTime);
                        yield();
                    }

                }
            }
        }

        void registerComponent(Component* component, std::function<void()> setupCb = nullptr) {
            if (component) {
                SemaphoreLock lock(mutex, MutexTimeout);
                if (lock) {
                    for(auto& comp : components) {
                        if (comp == component) {
                            Log.warn("Component already registered: %s", component->getName().c_str());
                            return;
                        }
                    }
                    if(nullptr != setupCb)
                        component->setupCallback = setupCb;
                    components.push_back(component);
                }
            }
        }

        void unregisterComponent(std::string name) {
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for(auto it = components.begin(); it != components.end(); ++it) {
                    if ((*it)->getName() == name) {
                        Log.info("Unregistering component: %s", name.c_str());
                        components.erase(it);
                        return;
                    }
                }
            }
        }

        void componentSetUpdateState() {
            static const std::vector<std::string> keepNames = { "DebugPrint", "Scheduler", "Network", "WebServer", "Webserial" };

            SemaphoreLock lock(mutex, MutexTimeout);
            if (!lock)
                return;

            for (auto it = components.begin(); it != components.end(); ) {
                const std::string& name = (*it)->getName();
                bool keep = std::any_of(keepNames.begin(), keepNames.end(),
                                        [&](const std::string& n){ return n == name; });

                if (!keep) {
                    Log.info("Unregistering component: %s", name.c_str());
                    it = components.erase(it); // erase returns the next iterator
                } else
                    ++it; // skip to next
            }
        }

        void getComponentTimings(JsonObject obj) {
            JsonArray arr = obj.createNestedArray("components");
            uint32_t millisNow = millis();
            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                for(auto& comp : components) {
                    String setupStr = (comp->setupCallback == nullptr) ? "n/a" : String(comp->getSetupTime()) + "ms";
                    JsonObject compObj = arr.createNestedObject();
                    compObj["name"] = comp->getName();
                    compObj["total"] = (double)comp->getTotalLoopTime() * 100.0f / (double)millisNow;
                    compObj["max"] = comp->getMaxLoopTime();
                    compObj["setup"] = setupStr;
                }
            }
        }

    private:
        std::vector<Component*> components;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

#endif /* __COMPONENT_CONTROL_HPP__ */