//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HM_RADIO_H__
#define __HM_RADIO_H__

#include <RF24.h>
#include "SPI.h"
#include "Radio.h"
#include "../config/config.h"
#include "../config/Settings.h"
#if defined(SPI_HAL)
#include "nrfHal.h"
#endif

class NrfRadio : public Radio {
    public: /* types */
        const char* const rf24AmpPowerNames[4] = {"MIN", "LOW", "HIGH", "MAX"};

    private: /* types */
        static constexpr uint64_t DefaultDtuSn = 0x81001765;
        static constexpr uint32_t SpiSpeed = 1000000;
        static constexpr uint8_t RfChannels = 5;

        #if defined(GENERATION_MI_SUPPORT)
        static constexpr uint8_t TxReqDredControl = 0x50;
        static constexpr uint8_t DRED_A5 = 0xa5;
        static constexpr uint8_t DRED_5A = 0x5a;
        static constexpr uint8_t DRED_AA = 0xaa;
        static constexpr uint8_t DRED_55 = 0x55;
        #endif

    public:
        NrfRadio(SettingNrf *cfg);
        virtual ~NrfRadio() = default;

        void setup(bool serialDebug, bool privacyMode, bool printWholeTrace);
        void loop(void);

        Radio::Type getType() const;

        bool isSupported(Generation generation) const;

        bool isChipConnected(void) const override;

        void sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit) override;

        uint8_t getDataRate(void) const override;

        bool isPVariant(void) const;

    private:
        inline bool getReceived(void);

        void sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16=true);

        uint64_t getIvId(Inverter *iv) const override;

        AhoyLib::Generation getIvGen(Inverter *iv) const override;

        inline bool checkIvSerial(const uint8_t buf[], Inverter *iv);

    private:
        SettingNrf *cfg;
        uint64_t dtuRadioId;

        const uint8_t mRfChLst[RfChannels] = {03, 23, 40, 61, 75}; // channel List:2403, 2423, 2440, 2461, 2475MHz
        uint8_t mTxChIdx = 0;
        uint8_t mRxChIdx = 0;
        uint8_t tempRxChIdx = 0;
        bool    mGotLastMsg = false;
        uint32_t mMillis = 0;
        bool tx_ok = false, tx_fail = false, rx_ready = false;
        unsigned long mTimeslotStart = 0;
        unsigned long mLastIrqTime = 0;
        bool mNRFloopChannels = false;
        bool mNRFisInRX = false;
        bool isRxInit = true;
        bool mRxPendular = false;
        uint32_t innerLoopTimeout = DURATION_LISTEN_MIN;
        uint8_t mTxRetries = 15;                            // memorize last setting for mNrf24->setRetries(3, 15);
        uint8_t rxOffset = 3;                               // holds the channel offset between tx and rx channel used for actual inverter

        std::unique_ptr<SPIClass> mSpi;
        std::unique_ptr<RF24> mNrf24;
        #if defined(SPI_HAL)
        nrfHal mNrfHal;
        #endif
        Inverter *mLastIv = NULL;
};

#endif /*__HM_RADIO_H__*/
