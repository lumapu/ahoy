//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "utils/Failsafe.hpp"

Failsafe::Failsafe()
    : bootErrorCount { 0 }
    , failsafeRequested { false }
    , bootGoodFlag { false }
{}

bool Failsafe::begin(const char* ns) {
    /*if (!prefs.begin(ns, false)) {
        Serial.println("[Failsafe] Failed to init NVS!");
        return false;
    }
    this->bootErrorCount = prefs.getUInt("bootErrors", 0);
    this->failsafeRequested = prefs.getBool("requested", false);

    xTaskCreatePinnedToCore(
        _stableBootTask,
        "StableBootTask",
        2048,
        this,
        TaskPriority,
        nullptr,
        TaskCoreNumber
    );*/

    return true;
}

bool Failsafe::shouldEnterFailsafe() {
    /*esp_reset_reason_t reason = esp_reset_reason();
    if (reason == ESP_RST_PANIC || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT) {
        markBootFailed();
    }
    if (this->failsafeRequested) return true;
    if (this->bootErrorCount >= MaxBootErrors) return true;*/
    return false;
}

void Failsafe::requestFailsafe() {
    /*if (!this->failsafeRequested) {
        this->failsafeRequested = true;
        prefs.putBool("requested", true);
        Serial.println("[Failsafe] Failsafe requested.");
    }*/
}

void Failsafe::clearFailsafeRequest() {
    /*if (this->failsafeRequested) {
        this->failsafeRequested = false;
        prefs.putBool("requested", false);
        Serial.println("[Failsafe] Failsafe cleared.");
    }*/
}

uint32_t Failsafe::getBootErrorCount() const {
    return this->bootErrorCount;
}

bool Failsafe::isFailsafeRequested() const {
    return this->failsafeRequested;
}

void Failsafe::markBootGood() {
    /*if (!this->bootGoodFlag) {
        this->bootGoodFlag = true;
        if (this->bootErrorCount != 0) {
            prefs.putUInt("bootErrors", 0);
            Serial.println("[Failsafe] Boot marked good (stable).");
        }
    }*/
}

void Failsafe::markBootFailed() {
    /*if (this->bootErrorCount < MaxBootErrors) {
        this->bootErrorCount++;
        prefs.putUInt("bootErrors", this->bootErrorCount);
        Serial.printf("[Failsafe] Boot error count increased to %u\n", this->bootErrorCount);
    }*/
}

void Failsafe::_stableBootTask(void* param) {
    /*Failsafe* self = static_cast<Failsafe*>(param);
    vTaskDelay(pdMS_TO_TICKS(BootStableMs));
    self->markBootGood();
    vTaskDelete(nullptr);*/
}