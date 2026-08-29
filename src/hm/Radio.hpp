//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RADIO_HPP__
#define __RADIO_HPP__

#define ALL_FRAMES      0x80
#define SINGLE_FRAME    0x81

#include <array>
#include <atomic>
#include <queue>
#include <memory>

#include "hm/common/AhoyTypes.hpp"
#include "hm/HmPacket.hpp"
#include "core/Component.hpp"
#include "utils/DebugPrint.hpp"
#include "defines.h"
#include "config/config.h"
#include "utils/helper.h"


// forward declaration of inverter class
class Inverter;

// abstract radio interface
class Radio : public Component {
    protected:
        using Generation = AhoyLib::Generation;

    public: /* types */
        enum class Type : int8_t { UNKNOWN = -1, NRF, CMT };
        enum class IrqStatus : uint8_t { Unknown = 0, Ok, Error };
        using PacketArgs = HmPacket::PacketArgs;
        using LastFrameCallback = std::function<void(uint8_t frameNumber)>;

        /*struct MultiFrameRequest {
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
        };*/

    public:
        Radio();
        virtual ~Radio() = default;

        virtual Type getRadioType() const = 0;
        virtual bool isSupported(Generation generation) const = 0;

        virtual bool switchFrequencyFromBootCh(Inverter *iv, uint8_t toCh) { return true; }
        virtual bool switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) { return true; }
        virtual void switchChannel(uint8_t channel, bool force) {}
        virtual bool isChipConnected(void) const { return false; }
        virtual uint8_t getDataRate() const { return 0; }
        virtual void setRegion(uint8_t region) { }
        virtual std::pair<uint16_t,uint16_t> getFreqRangeMhz(void) { return std::make_pair(0, 0); }
        virtual std::pair<uint8_t,uint8_t> getChannelRange(void) { return std::make_pair(0, 0); }
        virtual void loop(void) = 0;
        virtual String describeRxChannel(uint8_t ch, int8_t rssi) = 0;

        void setLastFrameCallback(LastFrameCallback cb);
        void setDebugOptions(bool serialDebug, bool privacyMode, bool printWholeTrace);

        void handleIntr();
        IrqStatus getIrqStatus() const;

        virtual void send(Inverter *iv, const HmPacketId pid, const PacketArgs& args) = 0;
        //void startMultiFramePacket(Inverter *iv, uint8_t mid, const uint8_t *payload, uint16_t len, uint16_t timeout);

        uint32_t getDTUSn(void) const;

        uint8_t getExpectedFrames(void) const;
        std::queue<packet_t> takeReceivedFrames();

    protected:
        uint32_t generateDtuSn();

        /*bool continueMultiFramePacket();  // call after each per-frame TX ACK; true = sequence (incl. terminator) done
        void abortMultiFramePacket();     // call on tx_fail mid-sequence -> no per-frame retry, whole request fails
        bool isMultiFrameActive() const { return this->multiFrameRequest.isActive(); }*/

    private:
        //void sendMultiFrameDataChunk();
        //void sendMultiFrameTerminator();

    protected:
        IrqStatus irqOk;
        HmPacket request;
        bool serialDebug;
        bool privacyMode;
        bool printWholeTrace;
        std::atomic<bool> irqRcvd;
        uint32_t dtuSn;
        LastFrameCallback lastFrameCallback;

        uint8_t txRetriesNext; // let heuristics tell us the next reties count (for nRF type radios only)

        std::queue<packet_t> bufCtrl;
        //MultiFrameRequest multiFrameRequest;
};

#endif /*__RADIO_HPP__*/
