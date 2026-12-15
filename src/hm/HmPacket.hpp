//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <memory>
#include <tuple>
#include <variant>

#include "hmDefines.h"
#include "HmEncryption.hpp"

#include "utils/Util.hpp"
#include "utils/DebugPrint.hpp"
#include "utils/Scheduler.hpp"

class HmPacket {
    public: /* types */
        static constexpr uint8_t ChunkSize = 16;
        using RadioCallback                = std::function<void(const uint8_t* payload, const uint8_t len)>;

        struct WriteMultiFrameArgs {
                uint8_t frameId;
                const uint8_t* payload;
                uint8_t len;
        };
        struct StatusCommandArgs {
                uint8_t sub;
                uint32_t alarmId;
        };
        struct ControlCommandArgs {
                uint8_t cmd;
                uint32_t control;
        };
        struct ChannelChangeArgs {
                uint8_t channel;
        };
        struct EmptyArgs {};
        using PacketArgs =
            std::variant<EmptyArgs, WriteMultiFrameArgs, StatusCommandArgs, ControlCommandArgs, ChannelChangeArgs>;

    private: /* types */
        static constexpr uint8_t TxBufSize   = 32;
        static constexpr uint8_t AllFrames   = 0x80;
        static constexpr uint8_t SingleFrame = 0x81;

    public:
        HmPacket()
            : txBuf {}
            , multiFrameCrc {0xffff} //
        {}

        void setDtuSn(const uint32_t dtuSn) {
            this->txBuf[5] = (dtuSn >> 24) & 0xff;
            this->txBuf[6] = (dtuSn >> 16) & 0xff;
            this->txBuf[7] = (dtuSn >> 8) & 0xff;
            this->txBuf[8] = (dtuSn) & 0xff;
        }

        virtual ~HmPacket() = default;

        bool begin(const uint8_t* ivSn, const HmPacketId pid, const PacketArgs& args, HmEncryption* encryption,
                   RadioCallback cb) {

            if (nullptr == ivSn)
                return false;

            memset(&this->txBuf[9], 0, TxBufSize - 9);

            auto [len, appendCrc16] = [this, pid, &args]() -> std::pair<uint8_t, bool> {
                switch (pid) {
                    case HmPacketId::FirmwareDownload: {
                        const auto* p = std::get_if<WriteMultiFrameArgs>(&args);
                        if (!p)
                            return {0, false};

                        this->txBuf[9] = p->frameId;
                        if ((p->len > ChunkSize) || ((nullptr == p->payload) && (p->len != 0)))
                            return {0, false};
                        if (p->len > 0)
                            memcpy(&this->txBuf[10], p->payload, p->len);
                        return {static_cast<uint8_t>(10 + p->len), false};
                    }

                    case HmPacketId::GetIvRFVersion:
                        return rqstIvRFVersion();

                    case HmPacketId::WriteGridProfile: {
                        const auto* p = std::get_if<WriteMultiFrameArgs>(&args);
                        if (!p)
                            return {0, false};
                        if (p->len > ChunkSize)
                            return {0, false};
                        return writeMultiFrame(p->frameId, p->payload, p->len);
                    }

                    case HmPacketId::SeedExchange:
                        [[fallthrough]];
                    case HmPacketId::ConfigExchange:
                        this->txBuf[9] = SingleFrame;
                        return {26, false};

                    case HmPacketId::StatusAndCommand: {
                        const auto* p = std::get_if<StatusCommandArgs>(&args);
                        if (!p)
                            return {0, false};
                        return rqstStatusAndCommand(p->sub, p->alarmId);
                    }

                    case HmPacketId::ControlCommand: {
                        const auto* p = std::get_if<ControlCommandArgs>(&args);
                        if (!p)
                            return {0, false};
                        return rqstIvControlCommand(p->cmd, p->control);
                    }

                    case HmPacketId::IvRssi:
                        return rqstIvRssi();

                    case HmPacketId::ChannelChange: {
                        const auto* p = std::get_if<ChannelChangeArgs>(&args);
                        if (!p)
                            return {0, false};
                        return rqstIvChannelChange(p->channel);
                    }

                    default:
                        Log.warn(DebugPrint::Function::Inverter, "unknown packet-id: %02X", static_cast<uint8_t>(pid));
                        return {0, false};
                }
            }();

            if (len == 0)
                return false;

            this->txBuf[0] = static_cast<uint8_t>(pid);
            setInverterSN(ivSn);

            if (appendCrc16 && (len > 10)) {
                uint16_t crc16       = Util::crc16(&this->txBuf[10], len - 10);
                this->txBuf[len]     = (crc16 >> 8) & 0xff;
                this->txBuf[len + 1] = (crc16) & 0xff;
                len += 2;
            }

            if (pid == HmPacketId::FirmwareDownload) {
                uint8_t checksum = 0;
                for (uint8_t i = 0; i < len; ++i)
                    checksum ^= this->txBuf[i];
                this->txBuf[len] = checksum;
                ++len;
            } else {
                this->txBuf[len] = Util::crc8(this->txBuf, len);
                len++;
            }

            if ((nullptr != encryption) && !encryption->prepareTx(pid, this->txBuf, len))
                return false;

            cb(this->txBuf, len);
            return true;
        }

    private:
        std::pair<uint8_t, bool> rqstIvRFVersion() {
            /*
             0  1        5        9 10
            06 11223344 F007BAA1 00 XX
            ^^ ----------------------- PID
               ^^^^^^^^ -------------- Inveter SN
                        ^^^^^^^^ ----- DTU SN
                                 ^^ -- ?
                                    ^^ CRC8
            */
            return {10, false};
        }

        std::pair<uint8_t, bool> rqstStatusAndCommand(uint8_t sub, uint32_t alarmId) {
            /*
             0  1        5        9 10 11 12       16   18   20       24   26
            15 11223344 F007BAA1 80 XX 00 XXXXXXXX 0000 0000 00000000 XXXX XX
            ^^ -------------------------------------------------------------- PID
               ^^^^^^^^ ----------------------------------------------------- Inveter SN
                        ^^^^^^^^ -------------------------------------------- DTU SN
                                 ^^ ----------------------------------------- Single Frame
                                    ^^ -------------------------------------- Sub Command
                                       ^^ ----------------------------------- ?
                                          ^^^^^^^^ -------------------------- timestamp
                                                   ^^^^ --------------------- ?
                                                        ^^^^ ---------------- request Alarm ID offset
                                                             ^^^^^^^^ ------- Password
                                                                      ^^^^ -- CRC16
                                                                           ^^ CRC8
            Retransmit
             0  1        5        9 10   12
            15 11223344 F007BAA1 XX XXXX XX
            ^^ ---------------------------- PID
               ^^^^^^^^ ------------------- Inveter SN
                        ^^^^^^^^ ---------- DTU SN
                                 ^^ ------- Frame to retransmit | 0x80
                                    ^^^^ -- CRC16
                                         ^^ CRC8
            */
            uint8_t len = 10;

            if ((sub & ALL_FRAMES) == ALL_FRAMES) { // retransmit
                this->txBuf[9] = sub;               // frame ID
            } else {
                len             = 24;
                this->txBuf[9]  = AllFrames;
                this->txBuf[10] = sub; // HmSubCmd

                uint32_t ts     = Timer.getTimestamp();
                this->txBuf[12] = (ts >> 24) & 0xff;
                this->txBuf[13] = (ts >> 16) & 0xff;
                this->txBuf[14] = (ts >> 8) & 0xff;
                this->txBuf[15] = (ts) & 0xff;

                this->txBuf[18] = (alarmId >> 8) & 0xff;
                this->txBuf[19] = (alarmId) & 0xff;
            }

            return {len, true};
        }

        std::pair<uint8_t, bool> rqstIvControlCommand(uint8_t cmd, uint32_t control) {
            /* Control (Power on/off, restart)
             0  1        5        9 10 11 12   14
            51 11223344 F007BAA1 81 XX 00 XXXX XX
            ^^ ---------------------------------- PID
               ^^^^^^^^ ------------------------- Inveter SN
                        ^^^^^^^^ ---------------- DTU SN
                                 ^^ ------------- All Frames
                                    ^^ ---------- Sub Command (0 = on, 1 = off, 2 = restart)
                                       ^^ ------- ?
                                          ^^^^ -- CRC16
                                               ^^ CRC8

            Active Power Control
             0  1        5        9 10 11 12   14   16   18
            51 11223344 F007BAA1 81 0B 00 XXXX XXXX XXXX XX
            ^^ -------------------------------------------- PID
               ^^^^^^^^ ----------------------------------- Inveter SN
                        ^^^^^^^^ -------------------------- DTU SN
                                 ^^ ----------------------- All Frames
                                    ^^ -------------------- Sub Command
                                       ^^ ----------------- ?
                                          ^^^^ ------------ limit
                                               ^^^^ ------- limit type
                                                    ^^^^ -- CRC16
                                                         ^^ CRC8
            */

            uint8_t len     = 12;
            this->txBuf[9]  = SingleFrame;
            this->txBuf[10] = cmd;

            if ((cmd == static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr)) ||
                (cmd == static_cast<uint8_t>(HmSubControlCmd::ReactivePowerContr)) ||
                (cmd == static_cast<uint8_t>(HmSubControlCmd::PFSet))) {
                this->txBuf[10] = 0x0b;
                this->txBuf[12] = (control >> 24) & 0xff;
                this->txBuf[13] = (control >> 16) & 0xff;
                this->txBuf[14] = (control >> 8) & 0xff;
                this->txBuf[15] = (control) & 0xff;
                len             = 16;
            } else if (cmd > 0x02) // prevent unknown commands
                return {0, false};

            return {len, true};
        }

        std::pair<uint8_t, bool> rqstIvRssi() {
            /*
             0  1        5        9 10
            53 11223344 F007BAA1 00 XX
            ^^ ----------------------- PID
               ^^^^^^^^ -------------- Inveter SN
                        ^^^^^^^^ ----- DTU SN
                                 ^^ -- ?
                                    ^^ CRC8
            */
            return {10, false};
        }

        std::pair<uint8_t, bool> rqstIvChannelChange(uint8_t channel) {
            /*
             0  1        5        9 10 11 12 13 14
            56 11223344 F007BAA1 02 15 21 XX 14 XX
            ^^ ----------------------------------- PID
               ^^^^^^^^ -------------------------- Inveter SN
                        ^^^^^^^^ ----------------- DTU SN
                                 ^^ -------------- ?
                                    ^^ ----------- Band? 15 = 868, 17 = 900
                                       ^^ -------- Band? 21 = 868, 3c = 900
                                          ^^ ----- channel
                                             ^^ -- ?
                                                ^^ CRC8
            */

            this->txBuf[9]  = 0x02;
            this->txBuf[10] = 0x15;
            this->txBuf[11] = 0x21;
            this->txBuf[12] = channel;
            this->txBuf[13] = 0x14;

            return {14, false};
        }

        std::pair<uint8_t, bool> writeMultiFrame(const uint8_t frameId, const uint8_t* payload, const uint8_t len) {
            /* 0A: write grid profile
             0  1        5        9 10   12   14   16   18   20   22   24   26
            0A 11223344 F007BAA1 XX PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP XX
            ^^ --------------------------------------------------------------- PID
               ^^^^^^^^ ------------------------------------------------------ Inveter SN
                        ^^^^^^^^ --------------------------------------------- DTU SN
                                 ^^ ------------------------------------------ Frame ID
                                    ^^^^ ^^^^ ^^^^ ^^^^ ^^^^ ^^^^ ^^^^ ^^^^ -- up to 16 Byte Payload, CRC16 in last
            frame
                                                                            ^^ CRC8
            */

            bool lastFrame = ((frameId & ALL_FRAMES) != 0);

            if (frameId == 0x01)
                this->multiFrameCrc = 0xffff;

            this->multiFrameCrc = Util::crc16(payload, len, this->multiFrameCrc);

            this->txBuf[9] = frameId;
            memcpy(&this->txBuf[10], payload, std::min(len, ChunkSize));
            if (lastFrame) {
                this->txBuf[10 + len] = (this->multiFrameCrc >> 8) & 0xff;
                this->txBuf[11 + len] = (this->multiFrameCrc) & 0xff;
                return {len + 12, false};
            } else
                return {26, false};
        }

        void setInverterSN(const uint8_t* ivSn) {
            this->txBuf[1] = ivSn[3]; // (sn      ) & 0xff;
            this->txBuf[2] = ivSn[2]; // (sn >>  8) & 0xff;
            this->txBuf[3] = ivSn[1]; // (sn >> 16) & 0xff;
            this->txBuf[4] = ivSn[0]; // (sn >> 24) & 0xff;
        }

    private:
        uint8_t txBuf[TxBufSize];
        uint16_t multiFrameCrc;
};
