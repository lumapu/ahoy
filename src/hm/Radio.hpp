//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __RADIO_H__
#define __RADIO_H__

#define TX_GET_RF_VERSION        0x06
#define TX_REQ_SET_GRID_PROFILE  0x0A
#define TX_REQ_INFO              0x15
#define TX_REQ_DEVCONTROL        0x51
#define ALL_FRAMES               0x80
#define SINGLE_FRAME             0x81

#include <array>
#include <atomic>
#include <queue>
#include <memory>

#include "../core/Component.hpp"
#include "../utils/DebugPrint.hpp"
#include "../defines.h"
#include "../config/config.h"
#include "../utils/crc.h"
#include "../utils/helper.h"
#include "../utils/timemonitor.h"

#include "common/AhoyTypes.hpp"


// forward declaration of inverter class
class Inverter;

// abstract radio interface
class Radio : public Component {
    protected:
        using Generation = AhoyLib::Generation;

    public: /* types */
        enum class Type : int8_t { UNKNOWN = -1, NRF, CMT };
        enum class IrqStatus : uint8_t { Unknown = 0, Ok, Error };

        struct MultiFrameRequest {
            static constexpr uint8_t ChunkSize = 16;
            enum class Phase : uint8_t { Idle, Data, Terminator };

            Inverter *iv = nullptr;
            const uint8_t *payload = nullptr;
            uint16_t len = 0;
            uint16_t offset = 0;
            uint8_t mid = 0;
            uint16_t crc = 0xffff;
            uint8_t frameId = 0;
            Phase phase = Phase::Idle;

            bool isActive() const { return Phase::Idle != phase; }
        };

    public:
        Radio();
        virtual ~Radio() = default;

        virtual Type getRadioType() const = 0;
        virtual bool isSupported(Generation generation) const = 0;

        virtual void sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit, uint16_t timeout) = 0;
        virtual bool switchFrequencyFromBootCh(Inverter *iv, uint8_t toCh) { return true; }
        virtual bool switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) { return true; }
        virtual void catchInverter(Inverter *iv, uint8_t toCh) {}
        virtual void catchInverterFromCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) {}
        virtual bool isChipConnected(void) const { return false; }
        virtual uint8_t getDataRate() const { return 0; }
        virtual void setRegion(uint8_t region) { }
        virtual std::pair<uint16_t,uint16_t> getFreqRangeMhz(void) { return std::make_pair(0, 0); }
        virtual void loop(void) = 0;
        virtual uint8_t getDurationReserve() const = 0;
        virtual String describeRxChannel(uint8_t ch, int8_t rssi) = 0;

        void setDebugOptions(bool serialDebug, bool privacyMode, bool printWholeTrace);

        void handleIntr();
        IrqStatus getIrqStatus() const;

        void sendCmdPacket(Inverter *iv, uint8_t mid, uint8_t pid, bool isRetransmit, uint16_t timeout, bool appendCrc16=true);
        void prepareDevInformCmd(Inverter *iv, uint8_t cmd, uint32_t ts, uint16_t alarmMesId, bool isRetransmit, uint16_t timeout, uint8_t reqfld=TX_REQ_INFO);
        void startMultiFramePacket(Inverter *iv, uint8_t mid, const uint8_t *payload, uint16_t len, uint16_t timeout);

        uint32_t getDTUSn(void) const;

        void setExpectedFrames(uint8_t framesExpected);
        uint8_t getExpectedFrames(void) const;
        std::queue<packet_t> takeReceivedFrames();
        bool isTimeout() const;

    protected:
        virtual void sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16=true) = 0;

        void initPacket(uint64_t ivId, uint8_t mid, uint8_t pid);
        void updateCrcs(uint8_t *len, bool appendCrc16=true);

        uint32_t generateDtuSn();

        bool continueMultiFramePacket();  // call after each per-frame TX ACK; true = sequence (incl. terminator) done
        void abortMultiFramePacket();     // call on tx_fail mid-sequence -> no per-frame retry, whole request fails
        bool isMultiFrameActive() const { return this->multiFrameRequest.isActive(); }

    private:
        void sendMultiFrameDataChunk();
        void sendMultiFrameTerminator();

    protected:
        IrqStatus irqOk;
        bool serialDebug;
        bool privacyMode;
        bool printWholeTrace;
        std::atomic<bool> irqRcvd;
        uint32_t dtuSn;

        uint8_t txRetriesNext; // let heuristics tell us the next reties count (for nRF type radios only)
        uint8_t framesExpected;
        TimeMonitor radioWaitTime;  // start as expired

        std::queue<packet_t> bufCtrl;
        std::array<uint8_t, MAX_RF_PAYLOAD_SIZE> mTxBuf;
        MultiFrameRequest multiFrameRequest;
};

#endif /*__RADIO_H__*/
