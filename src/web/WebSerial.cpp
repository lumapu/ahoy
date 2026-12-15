//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(FEATURE_WEBSERIAL)

    #include "web/WebSerial.hpp"

    #include <AsyncJson.h>

    #include "utils/Scheduler.hpp"

WebSerial::WebSerial(Callback send2Websocket)
    : Component(Type::Webserial)
    , buffer {false}
    , lastAddTime {0}
    , lastConsumeTime {0}
    , logPending {false}
    , send2Websocket {send2Websocket}
    , networkState {false}
    , idTimer {Scheduler::InvalidTimerId} {}

void WebSerial::setup() {
    // heartbeat
    Timer.cancelTimer(this->idTimer);
    this->idTimer = Timer.everySec(
        [this]() {
            if ((millis() - this->lastAddTime) > HeartBeatTimeout)
                this->send2Websocket("hb");
        },
        "Webserial");
}

uint32_t WebSerial::loop() {
    if (!this->requested.load(std::memory_order_acquire)) {
        if (this->buffer.isActive())
            this->buffer.release();
        this->logPending.store(false, std::memory_order_release);
        return 0;
    }
    if (!this->buffer.isActive() && !this->buffer.allocate())
        return 0;

    if (!this->logPending.load(std::memory_order_acquire))
        return 0;

    const uint32_t now = millis();

    if (now - this->lastAddTime.load(std::memory_order_relaxed) < Timeout &&
        now - this->lastConsumeTime < MaxBatchDelay)
        return 0;

    if ((now - this->lastConsumeTime) < Timeout)
        return 0;

    this->lastConsumeTime = now;

    this->logPending.store(false, std::memory_order_release);
    auto [buf, lostCnt, overflowCnt] = this->buffer.consume();

    if (!this->networkState)
        return 0;

    if (ESP.getMaxAllocHeap() < JsonBufSize)
        return 0;

    if (!buf.empty()) {
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        String json;

        for (const auto& msg : buf) {
            JsonObject it = arr.add<JsonObject>();
            it["level"]   = DebugPrint::levelToString(msg.level);
            it["ts"]      = msg.timestamp;
            it["func"]    = DebugPrint::getFunctionStr(msg.function);
            it["msg"]     = static_cast<const char*>(msg.text);
            if (ThesholdSend > (JsonBufSize - measureJson(doc))) {
                serializeJson(doc, json);
                send2Websocket(json);
                doc.clear();
                arr = doc.to<JsonArray>();
            }
        }

        if (!arr.isNull()) {
            serializeJson(doc, json);
            send2Websocket(json);
        }

        if (lostCnt || overflowCnt) {
            char msg[100];
            snprintf(msg, 100, "buffer loss (%d mutex, %d overflow)", lostCnt, overflowCnt);
            doc.clear();
            arr           = doc.to<JsonArray>();
            JsonObject it = arr.add<JsonObject>();
            it["level"]   = "W";
            it["ts"]      = Timer.getTimestampMs();
            it["func"]    = "System";
            it["msg"]     = msg;
            serializeJson(doc, json);
            send2Websocket(json);
        }
    }

    return 0;
}

void WebSerial::add(LogMessage msg) {
    if (this->networkState) {
        this->buffer.add(std::move(msg));
        this->lastAddTime = millis();
        this->logPending.store(true, std::memory_order_release);
    }
}

void WebSerial::activate() { this->requested.store(true, std::memory_order_release); }

void WebSerial::deactivate() { this->requested.store(false, std::memory_order_release); }

void WebSerial::setNetworkState(bool connected) { this->networkState = connected; }

#endif /*FEATURE_WEBSERIAL*/
