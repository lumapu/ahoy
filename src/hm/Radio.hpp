//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __RADIO_H__
#define __RADIO_H__

#define TX_REQ_INFO         0x15
#define TX_REQ_DEVCONTROL   0x51
#define ALL_FRAMES          0x80
#define SINGLE_FRAME        0x81

#include <array>
#include <atomic>
#include <queue>
#include "../utils/DebugPrint.hpp"
#include "../defines.h"
#include "../config/config.h"
#include "../utils/crc.h"
#include "../utils/helper.h"
#include "../utils/timemonitor.h"
#include "../hm/hmDefines.h"

#include "common/AhoyTypes.hpp"

enum { IRQ_UNKNOWN = 0, IRQ_OK, IRQ_ERROR };

// forward declaration of inverter class
class Inverter;

// abstract radio interface
class Radio {
    protected:
        using Generation = AhoyLib::Generation;

    public: /* types */
        enum class Type
        {
            UNKNOWN = -1,

            NRF,
            CMT
        };

    public:
        Radio();
        virtual ~Radio() = default;

        virtual Type getType() const = 0;
        virtual bool isSupported(Generation generation) const = 0;

        virtual void sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit) = 0;
        virtual bool switchFrequency(Inverter *iv, uint32_t fromkHz, uint32_t tokHz) { return true; }
        virtual bool switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) { return true; }
        virtual void catchInverter(Inverter *iv, uint8_t toCh) {}
        virtual bool isChipConnected(void) const { return false; }
        virtual uint8_t getDataRate() const { return 0; }
        virtual uint16_t getBaseFreqMhz() { return 0; }
        virtual uint16_t getBootFreqMhz() { return 0; }
        virtual std::pair<uint16_t,uint16_t> getFreqRangeMhz(void) { return std::make_pair(0, 0); }
        virtual void loop(void) = 0;

        void setDebugOptions(bool serialDebug, bool privacyMode, bool printWholeTrace);

        void handleIntr();

        void sendCmdPacket(Inverter *iv, uint8_t mid, uint8_t pid, bool isRetransmit, bool appendCrc16=true);

        void prepareDevInformCmd(Inverter *iv, uint8_t cmd, uint32_t ts, uint16_t alarmMesId, bool isRetransmit, uint8_t reqfld=TX_REQ_INFO);

        uint32_t getDTUSn(void) const;

        void setExpectedFrames(uint8_t framesExpected);

    protected:
        virtual void sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16=true) = 0;
        virtual uint64_t getIvId(Inverter *iv) const = 0;
        virtual Generation getIvGen(Inverter *iv) const = 0;

        void initPacket(uint64_t ivId, uint8_t mid, uint8_t pid);
        void updateCrcs(uint8_t *len, bool appendCrc16=true);

        uint32_t generateDtuSn();


    public:
        std::queue<packet_t> mBufCtrl;
        uint8_t mIrqOk = IRQ_UNKNOWN;
        TimeMonitor mRadioWaitTime = TimeMonitor(0, true);  // start as expired (due to code in RESET state)
        uint8_t txRetriesNext = 15;                        // let heuristics tell us the next reties count (for nRF type radios only)
        uint8_t mFramesExpected = 0x0c;

    protected:
        bool serialDebug;
        bool privacyMode;
        bool printWholeTrace;
        std::atomic<bool> irqRcvd;
        uint32_t dtuSn;

        std::array<uint8_t, MAX_RF_PAYLOAD_SIZE> mTxBuf;
};

#endif /*__RADIO_H__*/
