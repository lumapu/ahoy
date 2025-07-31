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
        // static constexpr uint32_t PrintInterval = 60000; // [ms]

    public:
        ComponentControl()
            // : lastPrint {millis()}
        {}

        virtual ~ComponentControl() = default;

        void componentSetup() {
            uint32_t lastFeed = 0;

            for (auto& component : components) {

                unsigned long now = millis();
                if(now - lastFeed > WdtFeedThreshold) {
                    esp_task_wdt_reset();
                    lastFeed = now;
                }

                if (component && nullptr != component->setupCallback) {
                    uint32_t startTime = millis();
                    (component->setupCallback)();
                    component->setSetupTime(millis() - startTime);
                }

                if(millis() - lastFeed > WdtFeedThreshold)
                    esp_task_wdt_reset();
                //Log.info("Registered component: %s, free heap: %u bytes", component->getName().c_str(), ESP.getFreeHeap());
            }
        }

        void reconfigureComponent(const std::string& name) {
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

        void componentLoop() {
            uint32_t lastFeed = 0;

            for (auto& component : components) {

                unsigned long now = millis();
                if(now - lastFeed > WdtFeedThreshold) {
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

            // if(millis() - this->lastPrint > PrintInterval) {
            //     //printComponentTimings();
            //     this->lastPrint = millis();
            // }
        }

        void registerComponent(Component* component, std::function<void()> setupCb = nullptr) {
            if (component) {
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

        void unregisterComponent(std::string name) {
            for(auto it = components.begin(); it != components.end(); ++it) {
                if ((*it)->getName() == name) {
                    Log.info("Unregistering component: %s", name.c_str());
                    components.erase(it);
                    return;
                }
            }
        }

        // /*void printComponentTimings() {
        //     uint32_t millisNow = millis();
        //     Log.info("-----");
        //     Log.info("Component Timings");
        //     for(auto& comp : components) {
        //         String setupStr = (comp->setupCallback == nullptr) ? "   n/a" : String(comp->getSetupTime()) + "ms";
        //         Log.info("-> total: %4.1f%%, max: %4dms, setup: %6s :: %s",
        //             (double)comp->getTotalLoopTime() / millisNow * 100.0f,
        //             comp->getMaxLoopTime(),
        //             setupStr.c_str(),
        //             comp->getName());
        //     }
        //     Log.info("-----");
        // }*/

        void getComponentTimings(JsonObject obj) {
            JsonArray arr = obj.createNestedArray("components");
            uint32_t millisNow = millis();
            for(auto& comp : components) {
                String setupStr = (comp->setupCallback == nullptr) ? "n/a" : String(comp->getSetupTime()) + "ms";
                JsonObject compObj = arr.createNestedObject();
                compObj["name"] = comp->getName();
                compObj["total"] = (double)comp->getTotalLoopTime() / millisNow * 100.0f;
                compObj["max"] = comp->getMaxLoopTime();
                compObj["setup"] = setupStr;
            }
        }

        // /*void reboot() {

        // }*/

    private:
        std::vector<Component*> components;
        // uint32_t lastPrint;
};

#endif /* __COMPONENT_CONTROL_HPP__ */