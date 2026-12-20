//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __COMMUNICATION_HPP__
    #define __COMMUNICATION_HPP__

    #include <Arduino.h>
    #include <array>

    #include "appInterface.h"
    #include "core/Component.hpp"
    #include "hm/common/AhoyTypes.hpp" // e.g. AhoyLib::Serial
    #include "hm/CommQueue.hpp"
    #include "hm/InverterProcessor.hpp"
    #include "hm/HmSystem.hpp"
    #include "hm/Radio.hpp"

    #include "dataManager/DataStore.hpp"

class Communication : public CommQueue, public Component {
    public: /* types */
        using PayloadListener = std::function<void(uint8_t, Inverter*)>;
        using Listener        = std::function<void(Inverter*)>;

    private: /* types */
        using InverterStatus = Inverter::InverterStatus;
        using FrameHandler   = bool (Communication::*)(packet_t*, QueueElement*);
        using TxAction       = Inverter::TxAction;
        using TxActionPair   = Inverter::TxActionPair;

        struct FrameHandlerAssign {
                uint8_t cmd;
                FrameHandler handler;
        };

        static constexpr uint32_t DurationTxFrame = 85; // timeout for first transmission and first expected frame (time
                                                        // to first channel switch from tx start!) (ms)
        static constexpr uint32_t DurationRxFrame = 50; // timeout for each expected frame (ms)
        static constexpr uint32_t DurationReserve = 200; // ms

        static constexpr uint32_t DevControlCommunicationTimeoutSeconds = 60;
        static constexpr uint8_t BufferSize                             = 200;
        static constexpr uint8_t MaxPayloadEntries                      = 20;
        static constexpr uint32_t InverterGapTime                       = 50;

        enum class States : uint8_t { Idle, Init, Start, Wait, CheckFrames, CheckPackage };

        struct frame {
                uint8_t buf[MAX_RF_PAYLOAD_SIZE];
                uint8_t len;
                int8_t rssi;
                bool received;
                frame()
                    : buf {}
                    , len {0}
                    , rssi {0}
                    , received {false} {}
                void clear() {
                    memset(buf, 0, MAX_RF_PAYLOAD_SIZE);
                    len      = 0;
                    rssi     = 0;
                    received = false;
                }
        };

    public:
        Communication(IApp& app, HmSystem& sys);
        virtual ~Communication() = default;

        // delete copy constructor
        Communication(const Communication&)            = delete;
        Communication& operator=(const Communication&) = delete;

        void setup(uint16_t sendInterval, bool serialDebug, bool privacyMode, bool printWholeTrace,
                   bool alarmFilterEnabled, const uint16_t* alarmFilterCodes, uint8_t alarmFilterCount,
                   Listener cbApcAck, Listener cbPowerAck, Listener cbRebootAck);

        uint32_t loop();
        void requestPause(bool pause);
        bool isPaused() const;

        bool setControlRequest(Inverter* iv, HmSubControlCmd cmd);
        void zeroInverterData(Inverter* iv);

    #if defined(ENABLE_SIMULATOR)
        bool processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len);
    #endif

    private:
        void getInverterRequests();
        void requestInverter(Inverter* iv);
        inline void innerLoop(QueueElement* q);

        void stateInit(QueueElement* q);
        void stateStart(QueueElement* q);
        void stateCheckFrames(QueueElement* q);
        void stateCheckPackage(QueueElement* q);

        bool onHandshakeResponse(packet_t* p, QueueElement* q);
        bool onGetInfoResponse(packet_t* p, QueueElement* q);
        bool onDevCtrlResponse(packet_t* p, QueueElement* q);
        bool onRfVersionResponse(packet_t* p, QueueElement* q);
        bool onChannelChange(packet_t* p, QueueElement* q);
        bool onGridProfileResponse(packet_t* p, QueueElement* q);
        bool onIvRssiResponse(packet_t* p, QueueElement* q);

        void lastFrameCallback(uint8_t frameNumber);

        void reset(Inverter* iv);

        inline void printRxInfo(QueueElement* q, packet_t* p);
        inline uint8_t getFramesExpected(QueueElement* q);
        inline bool validateIvSerial(const uint8_t buf[], Inverter* iv);
        inline bool checkFrameCrc(uint8_t buf[], uint8_t len);
        inline bool parseFrame(QueueElement* q, packet_t* p);
        inline bool parseDevCtrl(const packet_t* p, QueueElement* q);
        inline bool parseRfVersion(const packet_t* p, QueueElement* q);
        inline bool parseIvRssi(const packet_t* p, QueueElement* q);
        inline bool parseGridProfileAck(const packet_t* p, QueueElement* q);
        inline bool compilePayload(QueueElement* q);
        void sendRetransmit(QueueElement* q, uint8_t i);
        void closeRequest(QueueElement* q, bool crcPass);
        int8_t ivQuality2RadioRSSI(int8_t invQuality);

    private:
        static constexpr FrameHandlerAssign responseHandlers[] = {
            {static_cast<uint8_t>(HmPacketId::SeedExchange) + ALL_FRAMES, &Communication::onHandshakeResponse},
            {static_cast<uint8_t>(HmPacketId::ConfigExchange) + ALL_FRAMES, &Communication::onHandshakeResponse},
            {static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES, &Communication::onGetInfoResponse},
            {static_cast<uint8_t>(HmPacketId::ControlCommand) + ALL_FRAMES, &Communication::onDevCtrlResponse},
            {static_cast<uint8_t>(HmPacketId::GetIvRFVersion) + ALL_FRAMES, &Communication::onRfVersionResponse},
            {static_cast<uint8_t>(HmPacketId::ChannelChange) + ALL_FRAMES, &Communication::onChannelChange},
            {static_cast<uint8_t>(HmPacketId::WriteGridProfile) + ALL_FRAMES, &Communication::onGridProfileResponse},
            {static_cast<uint8_t>(HmPacketId::IvRssi) + ALL_FRAMES, &Communication::onIvRssiResponse},
        };

    private:
        IApp& app;
        HmSystem& sys;
        States state;
        QueueElement el;

        AhoyLib::InverterProcessor inverterProcessor;

        bool privacyMode;
        bool serialDebug;
        bool printWholeTrace;

        uint8_t inverterIntervalId;
        uint8_t radioWaitTimeId;
        std::array<frame, MaxPayloadEntries> localPayloadBuffer;
        bool firstTry;      // see, if we should do a second try
        bool completeRetry; // remember if we did request a complete retransmission
        bool isRetransmit;  // we already had waited one complete cycle
        uint8_t maxFragmentId;
        bool lastFragmentReceived;
        std::array<uint8_t, BufferSize> payload;
        PayloadListener cbPayload;
        Listener cbApcLimitAck;
        Listener cbPwrPowerAck;
        Listener cbPwrRebootAck;
        uint32_t lastEmptyQueueMillis;
        bool pauseRequested;
        bool paused;

        bool printSequenceDuration;
};

#endif /*__COMMUNICATION_HPP__*/
