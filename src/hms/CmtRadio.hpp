//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CMTRADIO_HPP__
#define __CMTRADIO_HPP__

#include "hms/cmt2300a.h"
#include "hm/Radio.hpp"
#include "config/SettingCmt.h"

class CmtRadio : public Radio {
    private: /* types */
        static constexpr uint64_t DefaultDtuSn = 0x81001765;

    public:
        CmtRadio(SettingCmt *cfg);
        virtual ~CmtRadio() = default;

        void setup(uint8_t region = 0);
        void loop() override;
        uint8_t getDurationReserve() const override {
            return 115;
        }

        Radio::Type getRadioType() const;
        bool isSupported(Generation generation) const;
        bool isChipConnected(void) const override;

        void sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit, uint16_t timeout) override;
        bool switchFrequencyFromBootCh(Inverter *iv, uint8_t toCh) override;
        bool switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) override;

        void catchInverterFromCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) override;
        void catchInverter(Inverter *iv, uint8_t toCh) override;
        void catchInverterLoop();
        std::pair<uint16_t,uint16_t> getFreqRangeMhz(void) override;
        void setRegion(uint8_t region) override;

        String describeRxChannel(uint8_t ch, int8_t rssi) override;

    private:
        uint8_t getBootCh(void);
        void sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16=true) override;

        inline void reset(RegionCfg region);
        inline void sendSwitchChCmd(Inverter *iv, uint8_t ch);
        inline void getRx(void);

    private:
        SettingCmt* cfg;

        Cmt2300a cmt;
        uint8_t frequencyIndex;
        bool cmtAvail;
        bool rqstGetRx;
        uint32_t sendMillis;
        uint32_t hoppingMillis;

        Inverter *catchIv;
        uint8_t catchIvCh;
        uint8_t catchIvToCh;
        bool catchForceChannel;
        bool hoppingActive;
        uint8_t* channelHoppingPosition;
        uint8_t channelHoppingPattern[3];
};

#endif /*__CMTRADIO_HPP__*/
