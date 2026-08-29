//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <memory>
#include <tuple>

#include "hmDefines.h"

#include "../utils/Util.hpp"
#include "../utils/DebugPrint.hpp"
#include "../utils/Scheduler.hpp"


class HmPacket {
    private: /* types */
        static constexpr uint8_t ChunkSize   = 16;
        static constexpr uint8_t TxBufSize   = 32;
        static constexpr uint8_t AllFrames   = 0x80;
        static constexpr uint8_t SingleFrame = 0x81;

    public: /* types */
        using Callback = std::function<void(const uint8_t* payload, const uint8_t len)>;

    public:
        HmPacket() {}

        void setDtuSn(const uint32_t dtuSn) {
            this->txBuf[5] = (dtuSn >> 24) & 0xff;
            this->txBuf[6] = (dtuSn >> 16) & 0xff;
            this->txBuf[7] = (dtuSn >>  8) & 0xff;
            this->txBuf[8] = (dtuSn      ) & 0xff;
        }

        virtual ~HmPacket() = default;

        bool begin(const uint8_t* ivSn, const HmPacketId pid, uint8_t sub, uint32_t sub2, Callback cb) {
            uint8_t len = 0;
            bool appendCrc16 = false;

            memset(&this->txBuf[9], 0, TxBufSize - 9);

            switch(pid) {
                case HmPacketId::GetIvRFVersion:
                    std::tie(len, appendCrc16) = rqstIvRFVersion();
                    break;

                /*case HmPacketId::WriteGridProfile:
                    len = writeGrid();
                    break;*/

                case HmPacketId::StatusAndCommand:
                    std::tie(len, appendCrc16) = rqstStatusAndCommand(sub, sub2);
                    break;

                case HmPacketId::ControlCommand:
                    std::tie(len, appendCrc16) = rqstIvControlCommand(sub, sub2);
                    break;

                case HmPacketId::IvRssi:
                    std::tie(len, appendCrc16) = rqstIvRssi();
                    break;

                case HmPacketId::ChannelChange:
                    std::tie(len, appendCrc16) = rqstIvChannelChange(sub); // sub = channel
                    break;

                default:
                    Log.warn(DebugPrint::Function::Inverter, "unknown packet-id: %02X", static_cast<uint8_t>(pid));
                    break;
            }

            if(len == 0)
                return false;

            this->txBuf[0] = static_cast<uint8_t>(pid);
            setInverterSN(ivSn);

            if(appendCrc16 && (len > 10)) {
                uint16_t crc16 = Util::crc16(&this->txBuf[10], len - 10);
                this->txBuf[len]     = (crc16 >> 8) & 0xff;
                this->txBuf[len + 1] = (crc16     ) & 0xff;
                len += 2;
            }

            this->txBuf[len] = Util::crc8(this->txBuf, len);
            len++;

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

            if((sub & ALL_FRAMES) == ALL_FRAMES) { // retransmit
                this->txBuf[9] = sub; // frame ID
            } else {
                len = 24;
                this->txBuf[9]  = AllFrames;
                this->txBuf[10] = sub; // HmSubCmd

                uint32_t ts = Timer.getTimestamp();
                this->txBuf[12] = (ts >> 24) & 0xff;
                this->txBuf[13] = (ts >> 16) & 0xff;
                this->txBuf[14] = (ts >>  8) & 0xff;
                this->txBuf[15] = (ts      ) & 0xff;

                this->txBuf[18] = (alarmId >> 8) & 0xff;
                this->txBuf[19] = (alarmId     ) & 0xff;
            }

            return {len, true};
        }

        std::pair<uint8_t, bool>  rqstIvControlCommand(uint8_t cmd, uint32_t control) {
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

            uint8_t len = 12;
            this->txBuf[9]  = SingleFrame;
            this->txBuf[10] = control & 0x03; // prevent unknown commands

            if((cmd == static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))
                || (cmd == static_cast<uint8_t>(HmSubControlCmd::ReactivePowerContr))
                || (cmd == static_cast<uint8_t>(HmSubControlCmd::PFSet)))
            {
                this->txBuf[10] = 0x0b;
                this->txBuf[12] = (control >> 24) & 0xff;
                this->txBuf[13] = (control >> 16) & 0xff;
                this->txBuf[14] = (control >>  8) & 0xff;
                this->txBuf[15] = (control      ) & 0xff;
                len = 16;
            }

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

        void setInverterSN(const uint8_t* ivSn) {
            this->txBuf[1] = ivSn[3]; // (sn      ) & 0xff;
            this->txBuf[2] = ivSn[2]; // (sn >>  8) & 0xff;
            this->txBuf[3] = ivSn[1]; // (sn >> 16) & 0xff;
            this->txBuf[4] = ivSn[0]; // (sn >> 24) & 0xff;
        }

    private:
        uint8_t txBuf[TxBufSize];
};