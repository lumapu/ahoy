#ifndef __COMPONENT_CONTROL_HPP__
#define __COMPONENT_CONTROL_HPP__

#pragma once

#include <vector>

#include <esp_task_wdt.h>

#include "Component.hpp"
#include "../utils/DebugPrint.hpp"

class ComponentControl {
    private: /* types */
        static constexpr uint8_t WdtFeedThreshold = 100; // [ms]
        static constexpr uint32_t PrintInterval = 60000; // [ms]

    public:
        ComponentControl()
            : lastPrint {millis()}
        {}

        virtual ~ComponentControl() = default;

        //void setup();
        void componentLoop() {
            esp_task_wdt_reset();
            uint32_t lastFeed = millis();
            for (auto& component : components) {
                if (component && !component->getPreventLoop()) {
                    uint32_t startTime = millis();
                    component->loop();
                    component->updateTimeInfo(millis() - startTime);
                    yield();
                }

                if(millis() - lastFeed > WdtFeedThreshold)
                    esp_task_wdt_reset();
            }

            if(millis() - this->lastPrint > PrintInterval) {
                printComponentTimings();
                this->lastPrint = millis();
            }
        }

        void registerComponent(Component* component) {
            if (component) {
                for(auto& comp : components) {
                    if (comp == component) {
                        Log.warn("Component already registered: %s", component->getName().c_str());
                        return;
                    }
                }
                components.push_back(component);
            }
        }

        void unregisterComponent(String name) {
            for(auto it = components.begin(); it != components.end(); ++it) {
                if ((*it)->getName() == name) {
                    Log.info("Unregistering component: %s", name.c_str());
                    components.erase(it);
                    return;
                }
            }
        }

        void printComponentTimings() {
            uint32_t millisNow = millis();
            Log.info("-----");
            Log.info("Component Timings");
            for(auto& comp : components) {
                Log.info("-> total: %4.1f%%, max: %4dms :: %s", (double)comp->getTotalLoopTime() / millisNow * 100.0f, comp->getMaxLoopTime(), comp->getName());
            }
            Log.info("-----");
        }

        /*void reboot() {

        }*/

    private:
        std::vector<Component*> components;
        uint32_t lastPrint;
};

#endif /* __COMPONENT_CONTROL_HPP__ */