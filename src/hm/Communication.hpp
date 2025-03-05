//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __COMMUNICATION_H__
#define __COMMUNICATION_H__

#include <array>
#include "common/AhoyTypes.hpp" // e.g. AhoyLib::Serial
#include "CommQueue.hpp"
#include <Arduino.h>
#include "../utils/crc.h"
#include "../utils/timemonitor.h"
#include "Heuristic.h"

#if defined(ESP32)
#include "../hms/CmtRadio.hpp"
#endif

#define MAX_BUFFER          200

typedef std::function<void(uint8_t, Inverter*)> payloadListenerType;
typedef std::function<void(Inverter*)> powerLimitAckListenerType;
typedef std::function<void(Inverter *)> powerPowerAckListenerType;
typedef std::function<void(Inverter *)> powerRebootAckListenerType;
typedef std::function<void(Inverter*)> alarmListenerType;

class Communication : public CommQueue {
    public: /* types */
        using InverterStatus = Inverter::InverterStatus;

    public:
        Communication(uint32_t *timestamp);
        virtual ~Communication() = default;

        void setup(bool *serialDebug, bool *privacyMode, bool *printWholeTrace);

        void addPayloadListener(payloadListenerType cb);
        void addPowerLimitAckListener(powerLimitAckListenerType cb);
        void addPowerPowerAckListener(powerPowerAckListenerType cb);
        void addPowerRebootAckListener(powerRebootAckListenerType cb);
        void addAlarmListener(alarmListenerType cb);

        void loop();

    private:
        inline void innerLoop(QueueElement *q);
        inline void printRxInfo(QueueElement *q, packet_t *p);
        inline uint8_t getFramesExpected(QueueElement *q);
        inline bool validateIvSerial(const uint8_t buf[], Inverter *iv);
        inline bool checkFrameCrc(uint8_t buf[], uint8_t len);
        inline bool parseFrame(QueueElement *q, packet_t *p);
        inline bool parseDevCtrl(const packet_t *p, QueueElement *q);
        inline bool compilePayload(QueueElement *q);
        void sendRetransmit(QueueElement *q, uint8_t i);
        void closeRequest(QueueElement *q, bool crcPass);

        #if defined(GENERATION_MI_SUPPORT)
        inline void parseMiFrame(packet_t *p, QueueElement *q) ;
        inline void miHwDecode(packet_t *p, QueueElement *q);
        inline void miGPFDecode(packet_t *p, QueueElement *q);
        inline void miDataDecode(packet_t *p, QueueElement *q);
        void miNextRequest(uint8_t cmd, QueueElement *q);
        void miRepeatRequest(QueueElement *q);
        void miStsConsolidate(QueueElement *q, uint8_t stschan,  record_t *rec, uint8_t uState, uint8_t uEnum, uint8_t lState = 0, uint8_t lEnum = 0);
        void miComplete(Inverter *iv);
        #endif /* defined(GENERATION_MI_SUPPORT)*/

    private:
        enum class States : uint8_t {
            IDLE, INIT, START, WAIT, CHECK_FRAMES, CHECK_PACKAGE
        };

        typedef struct {
            uint8_t buf[MAX_RF_PAYLOAD_SIZE];
            uint8_t len;
            int8_t rssi;
        } frame_t;

    private:
        uint32_t *mTimestamp;
        States mState;
        QueueElement el;
        bool *mPrivacyMode;
        bool *mSerialDebug;
        bool *mPrintWholeTrace;
        TimeMonitor mWaitTime = TimeMonitor(0, true);  // start as expired (due to code in RESET state)
        std::array<frame_t, MAX_PAYLOAD_ENTRIES> mLocalBuf;
        bool mFirstTry = false;      // see, if we should do a second try
        bool mCompleteRetry = false; // remember if we did request a complete retransmission
        bool mIsRetransmit = false;  // we already had waited one complete cycle
        uint8_t mMaxFrameId = 0;
        uint8_t mFramesExpected = 12; // 0x8c was highest last frame for alarm data
        uint16_t mTimeout = 0;       // calculating that once should be ok
        std::array<uint8_t, MAX_BUFFER> mPayload;
        payloadListenerType mCbPayload = nullptr;
        powerLimitAckListenerType mCbPwrAck = nullptr;
        powerPowerAckListenerType mCbPwrPowerAck = nullptr;
        powerRebootAckListenerType mCbPwrRebootAck = nullptr;
        alarmListenerType mCbAlarm = nullptr;
        Heuristic mHeu;
        uint32_t mLastEmptyQueueMillis = 0;
        bool mPrintSequenceDuration = false;
};

#endif /*__COMMUNICATION_H__*/
