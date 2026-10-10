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
        uint32_t loop() override;

        Radio::Type getRadioType() const;
        bool isSupported(Generation generation) const;
        bool isChipConnected(void) const override;

        void setExpectedRxFrames(uint8_t frames) override;
        void send(Inverter *iv, const HmPacketId pid, const PacketArgs& args) override;
        #if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)
        bool sendFirmware(Inverter *iv, uint8_t packetId, const uint8_t *payload, uint8_t len) override;
        bool firmwareTxReady() override;
        uint8_t firmwareBootChannel() override { return getBootCh(); }
        #endif

        bool switchFrequencyFromBootCh(Inverter *iv, uint8_t toCh) override;
        bool switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) override;

        void switchChannel(uint8_t channel, bool force) override;
        std::pair<uint16_t,uint16_t> getFreqRangeMhz() override;
        std::pair<uint8_t,uint8_t> getChannelRange() override;
        void setRegion(uint8_t region) override;

        String describeRxChannel(uint8_t ch, int8_t rssi) override;

    private:
        uint8_t getBootCh(void);

        inline void reset(RegionCfg region);
        inline void getRx(void);

    private:
        SettingCmt* cfg;

        Cmt2300a cmt;
        uint8_t frequencyIndex;
        bool cmtAvail;
        bool rqstGetRx;
        uint32_t sendMillis;
        uint32_t hoppingMillis;
        uint8_t hoppingExpectedFrames;
        uint8_t hoppingSteps;

        bool catchForceChannel;
        bool hoppingActive;
        uint8_t* channelHoppingPosition;
        uint8_t channelHoppingPattern[3];
};

#endif /*__CMTRADIO_HPP__*/
