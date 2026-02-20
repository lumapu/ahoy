//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HM_INVERTER_H__
#define __HM_INVERTER_H__

#if defined(ESP32) && defined(F)
  #undef F
  #define F(sl) (sl)
#endif

#include "HeuristicInverter.hpp"
#include "HmInverterCommunication.hpp"
#include "hmDefines.h"
#include "common/InverterDataFields.hpp"
#include "AhoyInverterInfo.hpp"
#include "AhoyInverterStats.hpp"
#include "AhoyAlarmParser.hpp"
#include "common/AhoyTypes.hpp"
#include "../appInterface.h"
#include <memory>
#include <queue>
#include <functional>

#include "Radio.hpp"

using namespace AhoyLib;
class Inverter : public HmInverterCommunication, AhoyInverterStats {
    public: /*types*/
        static constexpr uint8_t NoIndex = 255;
        #if defined(ESP32)
            static constexpr uint8_t MaxAlarmNum = 50;
        #else
            static constexpr uint8_t MaxAlarmNum = 10;
        #endif
        static constexpr uint16_t InactiveThresholdSeconds = 5*60;
        static constexpr uint16_t StatusOffThresholdSeconds = 10*60;
        static constexpr uint16_t InactivePowerthresholdWatt = 0;
        static constexpr uint16_t GetLossRateInterval = 10;

        enum class InverterStatus : uint8_t {
            OFF,
            STARTING,
            PRODUCING,
            WAS_PRODUCING,
            WAS_ON,
            STANDBY
        };

        using OnStateChange = std::function<void(Inverter *iv, InverterStatus oldState, InverterStatus newState)>;

    private: /*types*/
        static constexpr uint8_t MaxGridArrayLength = 150;
        using AlarmEntry = AhoyAlarmParser::AlarmEntry;

    public:
        Inverter(const HmSerial &serial);
        virtual ~Inverter() = default;

        void reset(bool clearTs = false);

        void tickSend(std::function<void(uint8_t cmd, bool isDevControl)> cb);

        void setOnStateChangeListener(OnStateChange onStateChange);

        Generation getGeneration();

        bool hasRadio() const;
        Radio* getRadio() const;
        void setRadio(Radio *radio);
        Radio::Type getRadioType();
        bool isRadioType(Radio::Type type) const;
        const HmSerial& getRadioId() const;
        bool isRadioTimeout() const;
        void printHeuristicsStatus() const;
        void sendControlPacket(uint8_t cmd, bool isRetransmit, uint16_t timeout);
        void prepareDevInformCmd(uint8_t cmd, uint32_t ts, bool isRetransmit, uint16_t timeout, uint8_t reqfld=TX_REQ_INFO);

        bool hasIndex() const;
        uint8_t getIndex() const;
        void setIndex(uint8_t index);

        uint8_t getPowerLevel();
        void setPowerLevel(uint8_t powerLevel);

        bool setDevControlRequest(uint8_t cmd);
        bool setDevCommand(uint8_t cmd);

        InverterStatus& setHeartbeat(uint32_t timestamp);
        bool checkAvailable();
        bool checkProducing();
        InverterStatus getStatus();
        bool isNotOff();

        const Parser& getParser(uint8_t cmd) const;

        bool parseGetLossRate(const uint8_t pyld[], uint8_t len);
        void addGridProfile(const uint8_t* buf, uint8_t length);
        String getGridProfile(void);

        void addAlarmEntry(AlarmEntry& alarm);
        void setAlarmReadFlag();

        float getYieldTotalCorrection(uint8_t channel);
        float getYieldDayOffset(uint8_t channel);
        void addYieldDayOffset(uint8_t channel, float value);
        float getYieldDayLastValue(uint8_t channel);
        void setYieldDayLastValue(uint8_t channel, float value);

        void setAcPower(float value);

    private:
        void initRealtimeDataParser();

    public:
        /*stored JSON settings*/
        bool enable;
        std::string name;
        AhoyInverterInfo info;
        AhoyInverterStats stats;
        bool commEnabled;
        bool disableNightCommunication;
        bool restartAtMidnight;
        std::array<float, 6> yieldTotalCorrection;
        std::array<uint16_t, 6> channelMaxPower;
        std::array<std::string, 6> channelName;


        uint16_t      alarmMesIndex;                    // Last recorded Alarm Message Index
        uint16_t      powerLimit[2] = {0xffff, AbsolutNonPersistent}; // limit power output (multiplied by 10)
        uint8_t       devControlCmd = InitDataState;        // carries the requested cmd
        std::array<AlarmEntry, MaxAlarmNum> lastAlarm;         // holds last x alarms

        uint16_t      alarmCnt = 0;                         // counts the total number of occurred alarms


        statistics_t  radioStatistics;                      // information about transmitted, failed, ... packets
        HeuristicInverter heuristics;                           // heuristic information / logic
        uint32_t      tsMaxAcPower = 0;                     // holds the Timestamp when the MaxAC power was seen
        uint32_t      tsMaxTemperature = 0;                 // holds the Timestamp when the max temperature was seen

        #if defined(GENERATION_MI_SUPPORT)
        uint8_t       mCmd = InitDataState;                 // holds the command to send
        uint8_t       miMultiParts = 0;                     // helper info for MI multiframe msgs
        #endif

        static bool readGrid;

        uint16_t mDtuRxCnt = 0;
        uint16_t mDtuTxCnt = 0;
        uint8_t  mGetLossInterval = 0;  // request iv every AHOY_GET_LOSS_INTERVAL RealTimeRunData_Debug
        uint16_t mIvRxCnt  = 0;
        uint16_t mIvTxCnt  = 0;
        uint16_t mAckCount = 0;

        uint32_t lastHeartbeat;

    private:
        uint16_t alarmLastId = 0; // lastId which was received

    private:
        /*stored JSON settings*/
        uint8_t index;
        uint8_t powerLevel;

        InverterStatus status;
        OnStateChange onStateChange;
        Radio* radio;

        std::array<float, 6> yieldDayOffset;
        std::array<float, 6> yieldDayLast;
        bool mDevControlRequest = false; // true if change needed
        uint8_t gridLen;
        std::array<uint8_t, MaxGridArrayLength> gridProfile;
        uint8_t mAlarmNxtWrPos = 0; // indicates the position in array (rolling buffer)

        bool isProducing;

    private: /* parser */
        Parser parserRealtimeDebug;
        static constexpr Parser parserEmtpy {EmptyAssignment, 0, 0};
        static constexpr Parser parserInfo {InfoAssignment, InfoAssignmentListLength, InfoAssignmentPayloadLength};
        static constexpr Parser parserSimpleInfo {SimpleInfoAssignment, SimpleInfoAssignmentListLength, SimpleInfoAssignmentPayloadLength};
        static constexpr Parser parserConfig {SystemConfigParaAssignment, SystemConfigParaAssignmentListLength, SystemConfigParaAssignmentPayloadLength};
        static constexpr Parser parserAlarm {AlarmDataAssignment, AlarmDataAssignmentListLength, AlarmDataAssignmentPayloadLength};
};

#endif /*__HM_INVERTER_H__*/
