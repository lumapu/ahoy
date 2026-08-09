//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __COMMUNICATION_H__
#define __COMMUNICATION_H__

#include <array>
#include "../core/Component.hpp"
#include "common/AhoyTypes.hpp" // e.g. AhoyLib::Serial
#include "CommQueue.hpp"
#include "InverterProcessor.hpp"
#include <Arduino.h>
#include "../utils/crc.h"
#include "../utils/timemonitor.h"

#include "../hm/NrfRadio.hpp"
#if defined(ESP32)
#include "../hms/CmtRadio.hpp"
#endif

class Communication : public CommQueue, public Component {
    public: /* types */
        using PayloadListener = std::function<void(uint8_t, Inverter*)>;
        using Listener = std::function<void(Inverter*)>;

    private: /* types */
        using InverterStatus = Inverter::InverterStatus;
        static constexpr uint8_t BufferSize = 200;
        static constexpr uint8_t MaxPayloadEntries = 20;

        enum class States : uint8_t {
            IDLE, INIT, START, WAIT, CHECK_FRAMES, CHECK_PACKAGE
        };

        struct frame {
            uint8_t buf[MAX_RF_PAYLOAD_SIZE];
            uint8_t len;
            int8_t rssi;
            frame()
                : buf {}
                , len {0}
                , rssi {0}
            {}
            void clear() {
                len = 0;
                rssi = 0;
            }
        };

        static constexpr uint8_t DurationReserve[2] = {65, 115}; // NRF, CMT

    public:
        Communication();
        virtual ~Communication() = default;

        void setup(bool serialDebug, bool privacyMode, bool printWholeTrace, bool alarmFilterEnabled, const uint16_t* alarmFilterCodes, uint8_t alarmFilterCount);

        void setPowerLimitAckListener(Listener cb);
        void setPowerPowerAckListener(Listener cb);
        void setPowerRebootAckListener(Listener cb);

        void loop();
        void zeroInverterData(Inverter* iv);

        #if defined(ENABLE_SIMULATOR)
        bool processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len);
        #endif

    private:
        inline void innerLoop(QueueElement *q);

        void reset(Inverter* iv);

        inline void printRxInfo(QueueElement *q, packet_t *p);
        inline uint8_t getFramesExpected(QueueElement *q);
        inline bool validateIvSerial(const uint8_t buf[], Inverter *iv);
        inline bool checkFrameCrc(uint8_t buf[], uint8_t len);
        inline bool parseFrame(QueueElement *q, packet_t *p);
        inline bool parseDevCtrl(const packet_t *p, QueueElement *q);
        inline bool parseRfVersion(const packet_t *p, QueueElement *q);
        inline bool parseGridProfileAck(const packet_t *p, QueueElement *q);
        inline bool compilePayload(QueueElement *q);
        void sendRetransmit(QueueElement *q, uint8_t i);
        void closeRequest(QueueElement *q, bool crcPass);
        int8_t ivQuality2RadioRSSI(int8_t invQuality);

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
        States state;
        QueueElement el;

        AhoyLib::InverterProcessor inverterProcessor;

        bool privacyMode;
        bool serialDebug;
        bool printWholeTrace;

        TimeMonitor waitTime;
        std::array<frame, MaxPayloadEntries> localPayloadBuffer;
        bool firstTry;      // see, if we should do a second try
        bool completeRetry; // remember if we did request a complete retransmission
        bool isRetransmit;  // we already had waited one complete cycle
        uint8_t maxFragmentId;
        bool lastFragmentReceived;
        std::array<uint8_t, BufferSize> payload;
        PayloadListener cbPayload;
        Listener cbPwrAck;
        Listener cbPwrPowerAck;
        Listener cbPwrRebootAck;
        uint32_t lastEmptyQueueMillis;

        bool printSequenceDuration;
};

#endif /*__COMMUNICATION_H__*/
