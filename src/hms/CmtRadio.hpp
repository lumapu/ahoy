//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HMS_RADIO_H__
#define __HMS_RADIO_H__

#include "cmt2300a.h"
#include "../hm/Radio.hpp"
#include "../config/SettingCmt.h"

class CmtRadio : public Radio {
    private: /* types */
        static constexpr uint64_t DefaultDtuSn = 0x81001765;
        static constexpr int8_t channelHoppingPattern[3] = {-1, 1, 1}; // the array holds the change to prior sent channel

    public:
        CmtRadio(SettingCmt *cfg);
        virtual ~CmtRadio() = default;

        void setup();
        void loop() override;

        void setRegion(uint8_t region = 0);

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
        float channel2FreqMHz(uint8_t ch);

    private:
        uint8_t getBootCh(void);
        void sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16=true) override;
        uint64_t getIvId(Inverter *iv) const override;
        Generation getIvGen(Inverter *iv) const override;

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
        uint8_t channelHoppingPosition;
};

#endif /*__HMS_RADIO_H__*/
