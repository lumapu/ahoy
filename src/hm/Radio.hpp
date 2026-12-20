//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RADIO_HPP__
    #define __RADIO_HPP__

    #include <array>
    #include <atomic>
    #include <queue>
    #include <memory>
    #include <mutex>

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
        using PacketArgs        = HmPacket::PacketArgs;
        using LastFrameCallback = std::function<void(uint8_t frameNumber)>;

    public:
        Radio();
        virtual ~Radio() = default;

        virtual Type getRadioType() const                     = 0;
        virtual bool isSupported(Generation generation) const = 0;

        virtual bool switchFrequencyFromBootCh(Inverter* iv, uint8_t toCh) { return true; }
        virtual bool switchFrequencyCh(Inverter* iv, uint8_t fromCh, uint8_t toCh) { return true; }
        virtual void switchChannel(uint8_t channel, bool force) {}
        virtual bool isChipConnected(void) const { return false; }
        virtual uint8_t getDataRate() const { return 0; }
        virtual void setRegion(uint8_t region) {}
        virtual std::pair<uint16_t, uint16_t> getFreqRangeMhz(void) { return std::make_pair(0, 0); }
        virtual std::pair<uint8_t, uint8_t> getChannelRange(void) { return std::make_pair(0, 0); }
        virtual uint32_t loop(void)                               = 0;
        virtual String describeRxChannel(uint8_t ch, int8_t rssi) = 0;

        void setLastFrameCallback(LastFrameCallback cb);
        void setDebugOptions(bool serialDebug, bool privacyMode, bool printWholeTrace);

        virtual void handleIntr();
        IrqStatus getIrqStatus() const;

        virtual void setExpectedRxFrames(uint8_t frames) { (void)frames; }
        virtual void send(Inverter* iv, const HmPacketId pid, const PacketArgs& args) = 0;

    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        virtual bool sendFirmware(Inverter* iv, uint8_t packetId, const uint8_t* payload, uint8_t len) = 0;
        virtual bool firmwareTxReady() { return true; }
        virtual uint8_t firmwareBootChannel() { return 0xffU; }
        virtual bool firmwareLastTxAcked() const { return false; }
        virtual bool startFirmwareBootstrapRx() { return false; }
        virtual void endFirmwareUpdate() {}
    #endif

        uint32_t getDTUSn(void) const;

        uint8_t getExpectedFrames(void) const;
        std::queue<packet_t> takeReceivedFrames();

    protected:
        void pushReceivedFrame(const packet_t& packet);
        uint32_t generateDtuSn();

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
        std::mutex bufCtrlMutex;
        Inverter* multiFrameInverter;
};

#endif /*__RADIO_HPP__*/
