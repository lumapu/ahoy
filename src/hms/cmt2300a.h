//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CMT2300A_HPP__
#define __CMT2300A_HPP__

#include <Arduino.h>
#if defined(SPI_HAL)
#include "hms/cmtHal.h"
#else
#include "hms/esp32_3wSpi.h"
#endif

#include <utility>
#include "utils/DebugPrint.hpp"

enum class RegionCfg : uint8_t {
    Europe, USA, Brazil, NUM
};

enum class CmtStatus : uint8_t {
    Success, ErrorSwitchState, ErrorTxPending, FifoEmpty, ErrorRxInFifo
};

#define FREQ_STEP_KHZ       250    // channel step size in kHz

// detailed register infos from AN142_CMT2300AW_Quick_Start_Guide-Rev0.8.pdf
#define CMT2300A_MASK_CFG_RETAIN        0x10
#define CMT2300A_MASK_RSTN_IN_EN        0x20
#define CMT2300A_MASK_LOCKING_EN        0x20
#define CMT2300A_MASK_CHIP_MODE_STA     0x0F

#define CMT2300A_CUS_CMT10              0x09
#define CMT2300A_CUS_TX5                0x59
#define CMT2300A_CUS_TX8                0x5C
#define CMT2300A_CUS_TX9                0x5D
#define CMT2300A_CUS_TX10               0x5E

#define CMT2300A_CUS_MODE_CTL           0x60    // [7] go_switch
                                                // [6] go_tx
                                                // [5] go_tfs
                                                // [4] go_sleep
                                                // [3] go_rx
                                                // [2] go_rfs
                                                // [1] go_stby
                                                // [0] n/a

#define CMT2300A_CUS_MODE_STA           0x61    // [3:0] 0x00 IDLE
                                                //       0x01 SLEEP
                                                //       0x02 STBY
                                                //       0x03 RFS
                                                //       0x04 TFS
                                                //       0x05 RX
                                                //       0x06 TX
                                                //       0x08 UNLOCKED/LOW_VDD
                                                //       0x09 CAL
#define CMT2300A_CUS_EN_CTL             0x62
#define CMT2300A_CUS_FREQ_CHNL          0x63

#define CMT2300A_CUS_IO_SEL             0x65    // [5:4] GPIO3
                                                //       0x00 CLKO
                                                //       0x01 DOUT / DIN
                                                //       0x02 INT2
                                                //       0x03 DCLK
                                                // [3:2]  GPIO2
                                                //       0x00 INT1
                                                //       0x01 INT2
                                                //       0x02 DOUT / DIN
                                                //       0x03 DCLK
                                                // [1:0]  GPIO1
                                                //       0x00 DOUT / DIN
                                                //       0x01 INT1
                                                //       0x02 INT2
                                                //       0x03 DCLK

#define CMT2300A_CUS_INT1_CTL           0x66    // [4:0] INT1_SEL
                                                //       0x00 RX active
                                                //       0x01 TX active
                                                //       0x02 RSSI VLD
                                                //       0x03 Pream OK
                                                //       0x04 SYNC OK
                                                //       0x05 NODE OK
                                                //       0x06 CRC OK
                                                //       0x07 PKT OK
                                                //       0x08 SL TMO
                                                //       0x09 RX TMO
                                                //       0x0A TX DONE
                                                //       0x0B RX FIFO NMTY
                                                //       0x0C RX FIFO TH
                                                //       0x0D RX FIFO FULL
                                                //       0x0E RX FIFO WBYTE
                                                //       0x0F RX FIFO OVF
                                                //       0x10 TX FIFO NMTY
                                                //       0x11 TX FIFO TH
                                                //       0x12 TX FIFO FULL
                                                //       0x13 STATE IS STBY
                                                //       0x14 STATE IS FS
                                                //       0x15 STATE IS RX
                                                //       0x16 STATE IS TX
                                                //       0x17 LED
                                                //       0x18 TRX ACTIVE
                                                //       0x19 PKT DONE

#define CMT2300A_CUS_INT2_CTL           0x67    // [4:0] INT2_SEL

#define CMT2300A_CUS_INT_EN             0x68    // [7] SL TMO EN
                                                // [6] RX TMO EN
                                                // [5] TX DONE EN
                                                // [4] PREAM OK EN
                                                // [3] SYNC_OK EN
                                                // [2] NODE OK EN
                                                // [1] CRC OK EN
                                                // [0] PKT DONE EN

#define CMT2300A_CUS_FIFO_CTL           0x69    // [7] TX DIN EN
                                                // [6:5] TX DIN SEL
                                                //     0x00 SEL GPIO1
                                                //     0x01 SEL GPIO2
                                                //     0x02 SEL GPIO3
                                                // [4] FIFO AUTO CLR DIS
                                                // [3] FIFO TX RD EN
                                                // [2] FIFO RX TX SEL
                                                // [1] FIFO MERGE EN
                                                // [0] SPI FIFO RD WR SEL

#define CMT2300A_CUS_INT_CLR1           0x6A // clear interrupts Bank1
#define CMT2300A_CUS_INT_CLR2           0x6B // clear interrupts Bank2
#define CMT2300A_CUS_FIFO_CLR           0x6C

#define CMT2300A_CUS_INT_FLAG           0x6D    // [7] LBD FLG
                                                // [6] COL ERR FLG
                                                // [5] PKT ERR FLG
                                                // [4] PREAM OK FLG
                                                // [3] SYNC OK FLG
                                                // [2] NODE OK FLG
                                                // [1] CRC OK FLG
                                                // [0] PKT OK FLG

#define CMT2300A_CUS_RSSI_DBM           0x70

#define CMT2300A_GO_SWITCH              0x80
#define CMT2300A_GO_TX                  0x40
#define CMT2300A_GO_TFS                 0x20
#define CMT2300A_GO_SLEEP               0x10
#define CMT2300A_GO_RX                  0x08
#define CMT2300A_GO_RFS                 0x04
#define CMT2300A_GO_STBY                0x02
#define CMT2300A_GO_EEPROM              0x01

#define CMT2300A_STA_IDLE               0x00
#define CMT2300A_STA_SLEEP              0x01
#define CMT2300A_STA_STBY               0x02
#define CMT2300A_STA_RFS                0x03
#define CMT2300A_STA_TFS                0x04
#define CMT2300A_STA_RX                 0x05
#define CMT2300A_STA_TX                 0x06
#define CMT2300A_STA_EEPROM             0x07
#define CMT2300A_STA_ERROR              0x08
#define CMT2300A_STA_CAL                0x09

#define CMT2300A_INT_SEL_TX_DONE        0x0A

#define CMT2300A_MASK_TX_DONE_FLG       0x08
#define CMT2300A_MASK_PKT_OK_FLG        0x01

class Cmt2300a {
    private: /*types*/
        static constexpr uint8_t CmtTimeoutMs = 40;

    public:
        Cmt2300a()
            : txPending {false}
            , isInRxMode {false}
            , requestedChannel {0xff}
            , currentChannel {0}
            , regionCfg {RegionCfg::Europe}
            , lastMillis {0}
        {}

        void setup(uint8_t pinSclk, uint8_t pinSdio, uint8_t pinCsb, uint8_t pinFcsb) {
            if(!this->spi.isInitialized())
                this->spi.init(pinSdio, pinSclk, pinCsb, pinFcsb);
            init();
        }

        // call as often as possible
        void loop() {
            if(this->txPending) {
                if(CMT2300A_MASK_TX_DONE_FLG == this->spi.readReg(CMT2300A_CUS_INT_CLR1)) {
                    if(cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY)) {
                        this->txPending = false;
                        this->lastMillis = 0;
                        goRx();
                    }
                }
            }
        }

        bool isTxReady() {
            return !this->txPending;
        }

        bool hasPendingTx() const {
            return this->txPending;
        }

        CmtStatus goRx(void) {
            if(this->txPending)
                return CmtStatus::ErrorTxPending;

            if(this->isInRxMode)
                return CmtStatus::Success;

            this->spi.readReg(CMT2300A_CUS_INT1_CTL);
            this->spi.writeReg(CMT2300A_CUS_INT1_CTL, CMT2300A_INT_SEL_TX_DONE);

            uint8_t tmp = this->spi.readReg(CMT2300A_CUS_INT_CLR1);
            if(0x08 == tmp) // first time after TX a value of 0x08 is read
                this->spi.writeReg(CMT2300A_CUS_INT_CLR1, 0x04);
            else
                this->spi.writeReg(CMT2300A_CUS_INT_CLR1, 0x00);

            if(0x10 == tmp)
                this->spi.writeReg(CMT2300A_CUS_INT_CLR2, 0x10);
            else
                this->spi.writeReg(CMT2300A_CUS_INT_CLR2, 0x00);

            this->spi.writeReg(CMT2300A_CUS_FIFO_CTL, 0x02);
            this->spi.writeReg(CMT2300A_CUS_FIFO_CLR, 0x02);
            this->spi.writeReg(0x16, 0x0C); // [4:3]: RSSI_DET_SEL, [2:0]: RSSI_AVG_MODE

            if(!cmtSwitchStatus(CMT2300A_GO_RX, CMT2300A_STA_RX))
                return CmtStatus::ErrorSwitchState;

            this->isInRxMode = true;

            return CmtStatus::Success;
        }

        CmtStatus getRx(uint8_t buf[], uint8_t *rxLen, uint8_t maxlen, int8_t *rssi) {
            if(0x1b != (this->spi.readReg(CMT2300A_CUS_INT_FLAG) & 0x1b))
                return CmtStatus::FifoEmpty;

            // receive ok (pream, sync, node, crc)
            if(!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY))
                return CmtStatus::ErrorSwitchState;

            this->isInRxMode = false;
            this->spi.readFifo(buf, rxLen, maxlen);
            *rssi = static_cast<int8_t>(this->spi.readReg(CMT2300A_CUS_RSSI_DBM) - 128);

            if(!cmtSwitchStatus(CMT2300A_GO_SLEEP, CMT2300A_STA_SLEEP))
                return CmtStatus::ErrorSwitchState;

            if(!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY))
                return CmtStatus::ErrorSwitchState;

            this->spi.readReg(CMT2300A_CUS_INT_FLAG);

            return CmtStatus::Success;
        }

        CmtStatus tx(const uint8_t buf[], uint8_t len) {
            if (this->txPending) {
                while (this->txPending && (CmtTimeoutMs > (millis() - this->lastMillis))) {
                    this->loop();
                    if (this->txPending) {
                        vTaskDelay(1);
                    }
                }
                // If previous TX still did not complete after timeout, recover cleanly and report error
                if (this->txPending) {
                    this->txPending = false;
                    cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY);
                    return CmtStatus::ErrorTxPending;
                }
            }

            if ((CMT2300A_STA_RX == getChipStatus()) || this->isInRxMode) {
                this->isInRxMode = false;
                if (!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY)) {
                    Log.error(DebugPrint::Function::Inverter, "tx: failed to switch to stby");
                    return CmtStatus::ErrorSwitchState;
                }
            }

            this->spi.writeReg(CMT2300A_CUS_INT1_CTL, CMT2300A_INT_SEL_TX_DONE);

            // no data received
            this->spi.readReg(CMT2300A_CUS_INT_CLR1);
            this->spi.writeReg(CMT2300A_CUS_INT_CLR1, 0x00);
            this->spi.writeReg(CMT2300A_CUS_INT_CLR2, 0x00);

            this->spi.writeReg(CMT2300A_CUS_FIFO_CTL, 0x07);
            this->spi.writeReg(CMT2300A_CUS_FIFO_CLR, 0x01);

            this->spi.writeReg(0x45, 0x01);
            this->spi.writeReg(0x46, len); // payload length

            this->spi.writeFifo(buf, len);

            if(0xff != this->requestedChannel) {
                this->currentChannel = this->requestedChannel;
                this->requestedChannel = 0xff;
            }
            //Log.info(DebugPrint::Function::Inverter, "set TX ch: %d", this->currentChannel);
            this->spi.writeReg(CMT2300A_CUS_FREQ_CHNL, this->currentChannel);

            if(!cmtSwitchStatus(CMT2300A_GO_TX, CMT2300A_STA_TX))
                return CmtStatus::ErrorSwitchState;
            this->lastMillis = millis();

            // wait for tx done
            this->txPending = true;

            return CmtStatus::Success;
        }

        // initialize CMT2300A, returns true on success
        bool reset(RegionCfg region) {
            this->regionCfg = region;
            this->txPending = false;
            this->isInRxMode = false;
            this->lastMillis = 0;
            this->spi.writeReg(0x7f, 0xff); // soft reset
            delay(30);

            if(!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY))
                return false;

            this->spi.writeReg(CMT2300A_CUS_MODE_STA, 0x52);
            this->spi.writeReg(0x62, 0x20);
            if(this->spi.readReg(0x62) != 0x20)
                return false; // not connected!

            for(uint8_t i = 0; i < 0x18; i++) {
                this->spi.writeReg(i, cmtConfig[i]);
            }
            for(uint8_t i = 0; i < 8; i++) {
                this->spi.writeReg(0x18 + i, mBaseFreqCfg[static_cast<uint8_t>(region)][i]);
            }
            for(uint8_t i = 0x20; i < 0x60; i++) {
                this->spi.writeReg(i, cmtConfig[i]);
            }

            if(RegionCfg::Europe != region)
                this->spi.writeReg(0x27, 0x0B);


            this->spi.writeReg(CMT2300A_CUS_IO_SEL, 0x20); // -> GPIO3_SEL[1:0] = 0x02

            // interrupt 1 control selection to TX DONE
            if(CMT2300A_INT_SEL_TX_DONE != this->spi.readReg(CMT2300A_CUS_INT1_CTL))
                this->spi.writeReg(CMT2300A_CUS_INT1_CTL, CMT2300A_INT_SEL_TX_DONE);

            // select interrupt 2
            if(0x07 != this->spi.readReg(CMT2300A_CUS_INT2_CTL))
                this->spi.writeReg(CMT2300A_CUS_INT2_CTL, 0x07);

            // interrupt enable (TX_DONE, PREAM_OK, SYNC_OK, CRC_OK, PKT_DONE)
            this->spi.writeReg(CMT2300A_CUS_INT_EN, 0x3B);

            this->spi.writeReg(0x64, 0x64);

            if(0x00 == this->spi.readReg(CMT2300A_CUS_FIFO_CTL))
                this->spi.writeReg(CMT2300A_CUS_FIFO_CTL, 0x02); // FIFO_MERGE_EN

            if(!cmtSwitchStatus(CMT2300A_GO_SLEEP, CMT2300A_STA_SLEEP))
                return false;

            delayMicroseconds(95);

            if(!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY))
                return false;

            if(!cmtSwitchStatus(CMT2300A_GO_SLEEP, CMT2300A_STA_SLEEP))
                return false;

            if(!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY))
                return false;

            //switchDtuFreq(WORK_FREQ_KHZ);

            return true;
        }

        inline uint8_t freq2Chan(const uint32_t freqKhz) {
            if((freqKhz % FREQ_STEP_KHZ) != 0)
                return 0xff; // error

            std::pair<uint16_t, uint16_t> range = getFreqRangeMhz();
            if((freqKhz < (range.first * 1000)) || (freqKhz > (range.second * 1000)))
                return 0xff; // error

            uint8_t ch = (freqKhz - (getBaseFreqMhz() * 1000)) / FREQ_STEP_KHZ;
            if(ch >= this->getMaxChannels())
                return 0xFF;
            return ch;
        }

        inline void switchChannel(uint8_t ch) {
            if(this->currentChannel != ch)
                this->requestedChannel = ch;
        }

        inline void switchChannelImmediately(uint8_t ch) {
            if(!cmtSwitchStatus(CMT2300A_GO_STBY, CMT2300A_STA_STBY))
                return;

            this->currentChannel = ch;
            this->requestedChannel = 0xff;
            this->spi.writeReg(CMT2300A_CUS_FREQ_CHNL, this->currentChannel);
            this->isInRxMode = cmtSwitchStatus(CMT2300A_GO_RX, CMT2300A_STA_RX);
        }

        inline uint32_t getFreqKhz(void) {
            if(0xff != this->requestedChannel)
                return getBaseFreqMhz() * 1000 + (this->requestedChannel * FREQ_STEP_KHZ);
            else
                return getBaseFreqMhz() * 1000 + (this->currentChannel * FREQ_STEP_KHZ);
        }

        inline uint32_t getFreqKhz(uint8_t channel) {
            return getBaseFreqMhz() * 1000 + (channel * FREQ_STEP_KHZ);
        }

        uint8_t getCurrentChannel(void) {
            return this->currentChannel;
        }

        void setPaLevel(int8_t level) {
            if(level < -10)
                level = -10;
            if(level > 20)
                level = 20;

            level += 10; // unsigned value

            if(level >= 15) {
                this->spi.writeReg(CMT2300A_CUS_TX5, 0x07);
                this->spi.writeReg(CMT2300A_CUS_TX10, 0x3f);
            } else {
                this->spi.writeReg(CMT2300A_CUS_TX5, 0x13);
                this->spi.writeReg(CMT2300A_CUS_TX10, 0x18);
            }

            this->spi.writeReg(CMT2300A_CUS_TX8, paLevelList[level][0]);
            this->spi.writeReg(CMT2300A_CUS_TX9, paLevelList[level][1]);
        }

    public:
        uint16_t getBaseFreqMhz(void) {
            uint16_t retval = 860;

            switch(this->regionCfg) {
                default:
                    [[fallthrough]];

                case RegionCfg::Europe:
                    break;

                case RegionCfg::USA:
                    retval = 905;
                    break;

                case RegionCfg::Brazil:
                    retval = 915;
                    break;
            }

            return retval;
        }

        uint8_t getBootCh(void) {
            uint16_t retval = 868;

            switch(this->regionCfg) {
                default:
                    [[fallthrough]];

                case RegionCfg::Europe:
                    break;

                case RegionCfg::USA:
                    retval = 915;
                    break;

                case RegionCfg::Brazil:
                    retval = 915;
                    break;
            }

            return freq2Chan(retval * 1000);
        }

        std::pair<uint16_t,uint16_t> getFreqRangeMhz(void) {
            switch(this->regionCfg) {
                default:
                    [[fallthrough]];
                case RegionCfg::Europe:
                    break;
                case RegionCfg::USA:
                    return std::make_pair(905, 925);
                case RegionCfg::Brazil:
                    return std::make_pair(915, 928);
            }
            return std::make_pair(860, 870); // Europe
        }

        uint8_t getMaxChannels() {
            // Number of valid 250 kHz channels, including both range limits.
            // Europe:  860.00 .. 870.00 MHz -> channels 0 .. 40  (41)
            // USA:     905.00 .. 925.00 MHz -> channels 0 .. 80  (81)
            // Brazil:  915.00 .. 928.00 MHz -> channels 0 .. 52  (53)
            switch(this->regionCfg) {
                default:
                    [[fallthrough]];
                case RegionCfg::Europe:
                    return 41;
                case RegionCfg::USA:
                    return 81;
                case RegionCfg::Brazil:
                    return 53;
            }
        }

    private:
        // this list and the TX5, TX10 registers were compiled from the output of
        // HopeRF RFPDK Tool v1.54
        constexpr static uint8_t paLevelList[31][2] PROGMEM = {
            {0x17, 0x01}, // -10dBm
            {0x1a, 0x01}, // -09dBm
            {0x1d, 0x01}, // -08dBm
            {0x21, 0x01}, // -07dBm
            {0x25, 0x01}, // -06dBm
            {0x29, 0x01}, // -05dBm
            {0x2d, 0x01}, // -04dBm
            {0x33, 0x01}, // -03dBm
            {0x39, 0x02}, // -02dBm
            {0x41, 0x02}, // -01dBm
            {0x4b, 0x02}, //  00dBm
            {0x56, 0x03}, //  01dBm
            {0x63, 0x03}, //  02dBm
            {0x71, 0x04}, //  03dBm
            {0x80, 0x04}, //  04dBm
            {0x22, 0x01}, //  05dBm
            {0x27, 0x04}, //  06dBm
            {0x2c, 0x05}, //  07dBm
            {0x31, 0x06}, //  08dBm
            {0x38, 0x06}, //  09dBm
            {0x3f, 0x07}, //  10dBm
            {0x48, 0x08}, //  11dBm
            {0x52, 0x09}, //  12dBm
            {0x5d, 0x0b}, //  13dBm
            {0x6a, 0x0c}, //  14dBm
            {0x79, 0x0d}, //  15dBm
            {0x46, 0x10}, //  16dBm
            {0x51, 0x10}, //  17dBm
            {0x60, 0x12}, //  18dBm
            {0x71, 0x14}, //  19dBm
            {0x8c, 0x1c}  //  20dBm
        };

        // default CMT parameters
        constexpr static uint8_t cmtConfig[0x60] PROGMEM {
            // 0x00 - 0x0f -- RSSI offset +- 0 and 13dBm
            0x00, 0x66, 0xEC, 0x1C, 0x70, 0x80, 0x14, 0x08,
            0x11, 0x02, 0x02, 0x00, 0xAE, 0xE0, 0x35, 0x00,
            // 0x10 - 0x1f
            0x00, 0xF4, 0x10, 0xE2, 0x42, 0x20, 0x0C, 0x81,
            0x42, 0x32, 0xCF, 0x82, 0x42, 0x27, 0x76, 0x12, // 860MHz as default
            // 0x20 - 0x2f
            0xA6, 0xC9, 0x20, 0x20, 0xD2, 0x35, 0x0C, 0x0A,
            0x9F, 0x4B, 0x29, 0x29, 0xC0, 0x14, 0x05, 0x53,
            // 0x30 - 0x3f
            0x10, 0x00, 0xB4, 0x00, 0x00, 0x01, 0x00, 0x00,
            0x12, 0x1E, 0x00, 0xAA, 0x06, 0x00, 0x00, 0x00,
            // 0x40 - 0x4f
            0x00, 0x48, 0x5A, 0x48, 0x4D, 0x01, 0x1F, 0x00,
            0x00, 0x00, 0x00, 0x00, 0xC3, 0x00, 0x00, 0x60,
            // 0x50 - 0x5f
            0xFF, 0x00, 0x00, 0x1F, 0x10, 0x70, 0x4D, 0x06,
            0x00, 0x07, 0x50, 0x00, 0x5D, 0x0B, 0x3F, 0x7F // TX 13dBm
        };

        constexpr static uint8_t mBaseFreqCfg[static_cast<uint8_t>(RegionCfg::NUM)][8] {
            {0x42, 0x32, 0xCF, 0x82, 0x42, 0x27, 0x76, 0x12}, // 860MHz
            {0x45, 0xA8, 0x31, 0x8A, 0x45, 0x9D, 0xD8, 0x19}, // 905MHz (USA, Indonesia)
            {0x46, 0x6D, 0x80, 0x86, 0x46, 0x62, 0x27, 0x16}  // 915MHz (Brazil)
        };

    private:
        void init() {
            this->txPending = false;
            this->isInRxMode = false;
            this->requestedChannel = 0xff;
            this->currentChannel      = 0x20;
        }

        // CMT state machine, wait for next state, true on success
        bool cmtSwitchStatus(uint8_t cmd, uint8_t waitFor, uint16_t cycles = 40) {
            this->spi.writeReg(CMT2300A_CUS_MODE_CTL, cmd);
            while(cycles--) {
                yield();
                delayMicroseconds(10);
                if(waitFor == getChipStatus())
                    return true;
            }
            //Serial.println("status wait for: " + String(waitFor, HEX) + " read: " + String(getChipStatus(), HEX));
            return false;
        }

        // maybe used in future
        /*inline bool switchDtuFreq(const uint32_t freqKhz) {
            uint8_t toCh = freq2Chan(freqKhz);
            if(0xff == toCh)
                return false;

            switchChannel(toCh);

            return true;
        }*/

        inline uint8_t getChipStatus(void) {
            return this->spi.readReg(CMT2300A_CUS_MODE_STA) & CMT2300A_MASK_CHIP_MODE_STA;
        }

    private:
        #if defined(SPI_HAL)
        cmtHal spi;
        #else
        esp32_3wSpi spi;
        #endif
        bool txPending;
        bool isInRxMode;
        uint8_t requestedChannel;
        uint8_t currentChannel;
        RegionCfg regionCfg;

        uint32_t lastMillis;
};

#endif /*__CMT2300A_HPP__*/
