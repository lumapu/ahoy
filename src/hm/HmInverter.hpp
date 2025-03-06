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

#include "hmDefines.h"
#include "AhoyInverterInfo.hpp"
#include "HeuristicInverter.hpp"
#include "../hms/hmsDefines.h"
#include "../appInterface.h"
#include <memory>
#include <queue>
#include <functional>

#include "Radio.hpp"

/**
 * For values which are of interest and not transmitted by the inverter can be
 * calculated automatically.
 * A list of functions can be linked to the assignment and will be executed
 * automatically. Their result does not differ from original read values.
 */
// prototypes
float calcYieldTotalCh0(Inverter *iv, uint8_t arg0);
float calcYieldDayCh0(Inverter *iv, uint8_t arg0);
float calcUdcCh(Inverter *iv, uint8_t arg0);
float calcPowerDcCh0(Inverter *iv, uint8_t arg0);
float calcEffiencyCh0(Inverter *iv, uint8_t arg0);
float calcIrradiation(Inverter *iv, uint8_t arg0);
float calcMaxPowerAcCh0(Inverter *iv, uint8_t arg0);
float calcMaxPowerDc(Inverter *iv, uint8_t arg0);
float calcMaxTemperature(Inverter *iv, uint8_t arg0);

using func_t = float (Inverter *, uint8_t);

struct calcFunc_t {
    uint8_t funcId; // unique id
    func_t*  func;  // function pointer
};

struct record_t {
    byteAssign_t* assign = nullptr; // assignment of bytes in payload
    uint8_t length = 0;             // length of the assignment list
    float *record = nullptr;        // data pointer
    uint32_t ts = 0;                // Timestamp of last received payload
    uint8_t pyldLen = 0;            // expected payload length for plausibility check
};

struct alarm_t {
    uint16_t code;
    uint32_t start;
    uint32_t end;
    alarm_t(uint16_t c, uint32_t s, uint32_t e) : code(c), start(s), end(e) {}
    alarm_t() : code(0), start(0), end(0) {}
};

// list of all available functions, mapped in hmDefines.h
const calcFunc_t calcFunctions[] = {
    { CALC_YT_CH0,   &calcYieldTotalCh0  },
    { CALC_YD_CH0,   &calcYieldDayCh0    },
    { CALC_UDC_CH,   &calcUdcCh          },
    { CALC_PDC_CH0,  &calcPowerDcCh0     },
    { CALC_EFF_CH0,  &calcEffiencyCh0    },
    { CALC_IRR_CH,   &calcIrradiation    },
    { CALC_MPAC_CH0, &calcMaxPowerAcCh0  },
    { CALC_MPDC_CH,  &calcMaxPowerDc     },
    { CALC_MT_CH0,   &calcMaxTemperature }
};

class Inverter {
    public: /*types*/
        static constexpr uint8_t NoIndex = 255;
        static constexpr uint8_t MaxNameLength = 16;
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

        using HmSerial = AhoyLib::HmSerial;
        using Generation = AhoyLib::Generation;
        using AhoyInverterInfo = AhoyLib::AhoyInverterInfo;

    private: /*types*/
        static constexpr uint8_t MaxGridArrayLength = 150;

    public:
        Inverter(const HmSerial &serial);
        ~Inverter();

        void reset(bool clearTs = false);

        void tickSend(std::function<void(uint8_t cmd, bool isDevControl)> cb);

        void setOnStateChangeListener(OnStateChange onStateChange);

        AhoyLib::Generation getGeneration();

        bool hasRadio() const;
        Radio* getRadio() const;
        bool setRadio(Radio *radio);
        Radio::Type getRadioType();
        const bool isRadioType(Radio::Type type) const;
        const AhoyLib::HmSerial& getRadioId() const;
        void printHeuristicsStatus() const;

        bool hasIndex() const;
        uint8_t getIndex() const;
        void setIndex(uint8_t index);

        uint8_t getFrequency();
        void setFrequency(uint8_t frequency);

        uint8_t getPowerLevel();
        void setPowerLevel(uint8_t powerLevel);

        uint8_t getPosByChFld(uint8_t channel, uint8_t fieldId, record_t *rec);
        byteAssign_t *getByteAssign(uint8_t pos, record_t *rec);
        const char *getFieldName(uint8_t pos, record_t *rec);
        const char *getUnit(uint8_t pos, record_t *rec);
        uint8_t getChannel(uint8_t pos, record_t *rec);
        bool setDevControlRequest(uint8_t cmd);
        bool setDevCommand(uint8_t cmd);

        void addValue(uint8_t pos, const uint8_t buf[], record_t *rec);
        bool setValue(uint8_t pos, record_t *rec, float val);
        float getChannelFieldValue(uint8_t channel, uint8_t fieldId, record_t *rec);
        uint32_t getChannelFieldValueInt(uint8_t channel, uint8_t fieldId, record_t *rec);
        float getValue(uint8_t pos, record_t *rec);

        void doCalculations();

        bool checkAvailable();
        bool checkProducing();
        InverterStatus getStatus();

        uint16_t getFwVersion();
        uint16_t getHwVersion();
        uint16_t getMaxPower();
        uint32_t getLastTs(record_t *rec);

        record_t *getRecordStruct(uint8_t cmd);
        void initAssignment(record_t *rec, uint8_t cmd);

        bool parseGetLossRate(const uint8_t pyld[], uint8_t len);
        uint16_t parseAlarmLog(uint8_t id, uint8_t pyld[], uint8_t len);

        static String getAlarmStr(uint16_t alarmCode);
        void addGridProfile(uint8_t buf[], uint8_t length);
        String getGridProfile(void);

    private:
        void addAlarm(uint16_t code, uint32_t start, uint32_t end);
        void toRadioId(void);

    public:
        /*stored JSON settings*/
        bool enable;
        char name[MaxNameLength];
        AhoyInverterInfo info;
        bool disableNightCommunication;
        std::array<double, 6> yieldCorrection;
        std::array<uint16_t, 6> channelMaxPower;
        char **channelName;

        uint8_t curCmtFreq;
        bool commEnabled;
        HmSerial radioId;

        uint16_t      alarmMesIndex = 0;                    // Last recorded Alarm Message Index
        uint16_t      powerLimit[2] = {0xffff, AbsolutNonPersistent}; // limit power output (multiplied by 10)
        uint16_t      actPowerLimit = 0xffff;               // actual power limit
        bool          powerLimitAck = false;                // acknowledged power limit
        uint8_t       devControlCmd = InitDataState;        // carries the requested cmd
        record_t recordMeas;                       // structure for measured values
        record_t recordInfo;                       // structure for info values
        record_t recordHwInfo;                     // structure for simple (hardware) info values
        record_t recordConfig;                     // structure for system config values
        record_t recordAlarm;                      // structure for alarm values
        std::array<alarm_t, MaxAlarmNum> lastAlarm;         // holds last x alarms
        int8_t        rssi = 0;                             // RSSI
        uint16_t      alarmCnt = 0;                         // counts the total number of occurred alarms
        uint16_t      alarmLastId = 0;                      // lastId which was received
        uint8_t       mCmd = InitDataState;                 // holds the command to send
        bool          mGotFragment = false;                 // shows if inverter has sent at least one fragment
        uint8_t       miMultiParts = 0;                     // helper info for MI multiframe msgs
        uint8_t       outstandingFrames = 0;                // helper info to count difference between expected and received frames
        uint8_t       curFrmCnt = 0;                        // count received frames in current loop
        bool          mGotLastMsg = false;                  // shows if inverter has already finished transmission cycle
        bool          mIsSingleframeReq = false;            // indicates this is a missing single frame request

        statistics_t  radioStatistics;                      // information about transmitted, failed, ... packets
        HeuristicInverter heuristics;                           // heuristic information / logic
        uint32_t      tsMaxAcPower = 0;                     // holds the Timestamp when the MaxAC power was seen
        uint32_t      tsMaxTemperature = 0;                 // holds the Timestamp when the max temperature was seen


        static uint32_t *Timestamp; // system timestamp
        static IApp *App;
        static bool readGrid;

        uint16_t mDtuRxCnt = 0;
        uint16_t mDtuTxCnt = 0;
        uint8_t  mGetLossInterval = 0;  // request iv every AHOY_GET_LOSS_INTERVAL RealTimeRunData_Debug
        uint16_t mIvRxCnt  = 0;
        uint16_t mIvTxCnt  = 0;
        uint16_t mAckCount = 0;

    private:
        /*stored JSON settings*/
        uint8_t index;
        uint8_t frequency;
        uint8_t powerLevel;


        InverterStatus status;
        OnStateChange onStateChange;
        Radio* radio;

        float *mOffYD;
        float *mLastYD;
        bool mDevControlRequest = false; // true if change needed
        uint8_t mGridLen = 0;
        std::array<uint8_t, MaxGridArrayLength> mGridProfile;
        uint8_t mAlarmNxtWrPos = 0; // indicates the position in array (rolling buffer)
};


#endif /*__HM_INVERTER_H__*/
