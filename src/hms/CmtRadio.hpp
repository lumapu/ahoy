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

    public:
        CmtRadio(SettingCmt *cfg);
        virtual ~CmtRadio() = default;

        void setup(bool serialDebug, bool privacyMode, bool printWholeTrace, uint8_t region = 0);
        void loop() override;

        Radio::Type getType() const;
        bool isSupported(Generation generation) const;
        bool isChipConnected(void) const override;

        void sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit) override;
        bool switchFrequency(Inverter *iv, uint32_t fromkHz, uint32_t tokHz) override;
        bool switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) override;

        void catchInverter(Inverter *iv, uint8_t toCh) override;
        void catchInverterLoop();

        uint16_t getBaseFreqMhz(void) override;
        uint16_t getBootFreqMhz(void) override;
        std::pair<uint16_t,uint16_t> getFreqRangeMhz(void) override;

        void setFrequencyIndex(uint8_t index);
        uint8_t getFrequencyIndex();

    private:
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
        uint32_t lastMillis;

        Inverter *catchIv;
        uint8_t catchIvCh;
        uint8_t catchIvToCh;
};

#endif /*__HMS_RADIO_H__*/
