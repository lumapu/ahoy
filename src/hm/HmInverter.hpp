//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HMINVERTER_HPP__
    #define __HMINVERTER_HPP__

    #if defined(ESP32) && defined(F)
        #undef F
        #define F(sl) (sl)
    #endif

    #include <memory>
    #include <mutex>
    #include <queue>
    #include <functional>

    #include "appInterface.h"

    #include "hm/hmDefines.h"
    #include "hm/HeuristicInverter.hpp"
    #include "hm/HmInverterCommunication.hpp"
    #include "hm/HmEncryption.hpp"
    #include "hm/common/AhoyTypes.hpp"
    #include "hm/common/InverterDataFields.hpp"
    #include "hm/AhoyInverterInfo.hpp"
    #include "hm/AhoyInverterStats.hpp"
    #include "hm/AhoyAlarmParser.hpp"
    #include "plugins/SunEvents.hpp"

    #include "hm/Radio.hpp"

class Inverter : public HmInverterCommunication {
    public: /*types*/
        using TxAction     = std::pair<HmPacketId, uint8_t>;
        using TxActionPair = std::pair<TxAction, TxAction>;

        static constexpr uint8_t NoIndex                     = 255;
        static constexpr uint8_t MaxAlarmNum                 = 30;
        static constexpr uint8_t MaxGridArrayLength          = 150;
        static constexpr uint16_t InactiveThresholdSeconds   = 3 * 60;
        static constexpr uint16_t StatusOffThresholdSeconds  = 5 * 60;
        static constexpr uint16_t InactivePowerthresholdWatt = 0;
        static constexpr uint16_t GetLossRateInterval        = 10;
        static constexpr uint32_t RfFwNoIvRssi               = 0x00B0010A;

        enum class InverterStatus : uint8_t { Off, Starting, Producing, WasProducing, WasOn, Standby };

    private: /*types*/
        static constexpr TxAction NoAction         = {HmPacketId::Undefined, 0};
        static constexpr TxAction LiveData         = {HmPacketId::StatusAndCommand,
                                                      static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug)};
        static constexpr TxAction DevInformAll     = {HmPacketId::StatusAndCommand,
                                                      static_cast<uint8_t>(HmSubCmd::InverterDevInform_All)};
        static constexpr TxAction DevInformSimple  = {HmPacketId::StatusAndCommand,
                                                      static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple)};
        static constexpr TxAction SystemConfigPara = {HmPacketId::StatusAndCommand,
                                                      static_cast<uint8_t>(HmSubCmd::SystemConfigPara)};
        static constexpr TxAction AlarmData = {HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::AlarmData)};
        static constexpr TxAction GetGrid   = {HmPacketId::StatusAndCommand,
                                               static_cast<uint8_t>(HmSubCmd::GridOnProFilePara)};
        static constexpr TxAction GetLoss = {HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::GetLossRate)};
        static constexpr TxAction GetRfVersion = {HmPacketId::GetIvRFVersion, 0};
        static constexpr TxAction GetIvRssi    = {HmPacketId::IvRssi, 0};
        static constexpr TxAction WriteGrid    = {HmPacketId::WriteGridProfile, 0};

        using AlarmEntry = AhoyAlarmParser::AlarmEntry;

        struct CmtSearch {
                static constexpr uint32_t LoopInterval = 1000; // [ms]
                CmtSearch()
                    : active {false}
                    , curChannel {0}
                    , stopChannel {0} {}

                void start(std::pair<uint8_t, uint8_t> range) {
                    this->active      = true;
                    this->curChannel  = range.first;
                    this->stopChannel = range.second;
                }

                void stop() { this->active = false; }

                uint8_t getChannel() {
                    uint8_t retval = this->curChannel;
                    if (++this->curChannel > this->stopChannel)
                        stop();

                    return std::min(retval, this->stopChannel); // prevent overflow
                }

                bool active;
                uint8_t curChannel;
                uint8_t stopChannel;
        };

        struct MultiFrame {
                MultiFrame()
                    : active {false}
                    , offset {0}
                    , len {0}
                    , payload {nullptr}
                    , frameId {1}
                    , pid {HmPacketId::Unknown}
                    , idTimerTimeout {Scheduler::InvalidTimerId} {}

                void start(uint8_t* payload, uint8_t len, HmPacketId pid, uint32_t timeout) {
                    this->active         = true;
                    this->offset         = 0;
                    this->len            = len;
                    this->payload        = payload;
                    this->frameId        = 1;
                    this->pid            = pid;
                    this->idTimerTimeout = Timer.registerMsTimer(timeout);
                }

                void finish() {
                    this->active = false;
                    Timer.unregisterMsTimer(this->idTimerTimeout);
                    this->idTimerTimeout = Scheduler::InvalidTimerId;
                }

                bool isElapsed() {
                    if (Timer.isMsTimerElapsed(this->idTimerTimeout)) {
                        finish();
                        return true;
                    }
                    return false;
                }

                bool active;
                uint8_t offset;
                uint8_t len;
                uint8_t* payload;
                uint8_t frameId;
                HmPacketId pid;
                uint8_t idTimerTimeout;
        };

    public:
        Inverter(const AhoyLib::HmSerial& serial);
        virtual ~Inverter() = default;

        void reset();
        void resetRadioStatistics();

        TxActionPair getNextRequests();
        void checkNightTime(const std::pair<uint32_t, uint32_t> sunEvents);

        AhoyLib::Generation getGeneration();

        std::shared_ptr<Radio> getRadio() const;
        void setRadio(const std::shared_ptr<Radio>& r);
        Radio::Type getRadioType();
        bool isRadioType(Radio::Type type) const;
        const AhoyLib::HmSerial& getRadioId() const;

        void printHeuristicsStatus() const;
        void send(const HmPacketId pid, const uint8_t sub);
        void setChannelHoppingMode(bool enable);

        bool hasIndex() const;
        uint8_t getIndex() const;
        void setIndex(uint8_t index);

        uint8_t getPowerLevel();
        void setPowerLevel(uint8_t powerLevel);

        bool setDevControlRequest(HmSubControlCmd cmd);
        bool setDevCommand(uint8_t cmd);

        InverterStatus& setHeartbeat(uint32_t timestamp);
        bool checkAvailable();
        bool checkProducing();
        InverterStatus getStatus();
        void setStatusStandby();
        bool isNotOff();

        const AhoyLib::Parser& getParser(const HmPacketId pid, const HmSubCmd cmd) const;

        bool parseGetLossRate(const uint8_t pyld[], uint8_t len);
        enum class GridProfileWriteResult : uint8_t { None, Pending, Ok, Error };

        void addGridProfile(const uint8_t* buf, uint8_t length);
        String getGridProfile(void);
        bool setGridProfileWriteRequest();
        const uint8_t* getGridProfileWriteBuffer(uint8_t* length) const;
        void setGridProfileWriteResult(GridProfileWriteResult result);
        GridProfileWriteResult getGridProfileWriteResult() const;

        void addAlarmEntry(AlarmEntry& alarm);
        void setAlarmReadFlag();

        float getYieldTotalCorrection(uint8_t channel);
        float getYieldDayOffset(uint8_t channel);
        void updateYieldDayOffset(uint8_t channel);
        float getYieldDayLastValue(uint8_t channel);
        void setYieldDayLastValue(uint8_t channel, float value);

        void setAcPower(float value);

        void refreshFirmwareDependentParsers();

    private:
        void initSystemConfigParser();
        void initRealtimeDataParser();

    public:
        void enableEncryption(bool enable);
        void setFirmwareLoaderActive(bool active) { firmwareLoaderActive = active; }
        bool isFirmwareLoaderActive() const { return firmwareLoaderActive; }

        /*stored JSON settings*/
        bool enable;
        std::string name;
        bool commEnabled;
        bool disableNightCommunication;
        bool restartAtMidnight;
        bool encryptionEnabled;
        bool hasChannelHopping;
        uint8_t channelHoppingPosition; // CMT
        std::array<float, 6> yieldTotalCorrection;
        std::array<uint16_t, 6> channelMaxPower;
        std::array<std::string, 6> channelName;

        AhoyLib::AhoyInverterInfo info;
        AhoyInverterStats stats;
        statistics_t radioStatistics;

        uint16_t alarmLastReceivedIndex;
        uint16_t alarmLastProcessedIndex;
        std::array<AlarmEntry, MaxAlarmNum> lastAlarm;
        uint8_t alarmCnt;

        std::pair<uint16_t, uint16_t> powerLimitSetPoint;
        uint8_t devControlCmd;

        HmEncryption encryption;
        HeuristicInverter heuristics; // heuristic information / logic

    #if defined(GENERATION_MI_SUPPORT)
        uint8_t mCmd         = InitDataState; // holds the command to send
        uint8_t miMultiParts = 0;             // helper info for MI multiframe msgs
    #endif

        static bool readGrid;
        CmtSearch cmtSearch;
        static inline MultiFrame multiFrame;

        uint16_t mDtuRxCnt       = 0;
        uint16_t mDtuTxCnt       = 0;
        uint8_t mGetLossInterval = 0; // request iv every AHOY_GET_LOSS_INTERVAL RealTimeRunData_Debug
        uint16_t mIvRxCnt        = 0;
        uint16_t mIvTxCnt        = 0;
        uint16_t mAckCount       = 0;
        uint8_t autoCatch        = 0;

        uint32_t lastHeartbeat;
        bool wasZeroed;
        bool evtZeroRealtime;
        bool midnightRestartPending;
        bool firmwareLoaderActive;

    private:
        /*stored JSON settings*/
        uint8_t index;
        uint8_t powerLevel;

        InverterStatus status;
        mutable std::mutex radioMutex; // mutable: there are const methods
        std::weak_ptr<Radio> radio;

        std::array<float, 6> yieldDayOffset;
        std::array<float, 6> yieldDayLast;
        bool mDevControlRequest;
        uint8_t gridLen;
        std::array<uint8_t, MaxGridArrayLength> gridProfile;
        bool writeGridRequest;
        GridProfileWriteResult gridProfileWriteResult;
        uint8_t mAlarmNxtWrPos; // indicates the position in array (rolling buffer)

        bool isProducing;

    private: /* parser */
        AhoyLib::Parser parserRealtimeDebug;
        AhoyLib::Parser parserConfig;
        static constexpr AhoyLib::Parser parserEmtpy {AhoyLib::EmptyAssignment, 0, 0};
        static constexpr AhoyLib::Parser parserInfo {AhoyLib::InfoAssignment, AhoyLib::InfoAssignmentListLength,
                                                     AhoyLib::InfoAssignmentPayloadLength};
        static constexpr AhoyLib::Parser parserSimpleInfo {AhoyLib::SimpleInfoAssignment,
                                                           AhoyLib::SimpleInfoAssignmentListLength,
                                                           AhoyLib::SimpleInfoAssignmentPayloadLength};
        static constexpr AhoyLib::Parser parserAlarm {AhoyLib::AlarmDataAssignment,
                                                      AhoyLib::AlarmDataAssignmentListLength,
                                                      AhoyLib::AlarmDataAssignmentPayloadLength};
        static constexpr AhoyLib::Parser parserRfVersion {AhoyLib::RfVersionAssignment,
                                                          AhoyLib::RfVersionAssignmentListLength,
                                                          AhoyLib::RfVersionAssignmentPayloadLength};
        static constexpr AhoyLib::Parser parserRssi {AhoyLib::RssiAssignment, AhoyLib::RssiAssignmentListLength,
                                                     AhoyLib::RssiAssignmentPayloadLength};
};

#endif /*__HMINVERTER_HPP__*/
