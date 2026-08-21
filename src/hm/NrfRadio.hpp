//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HM_RADIO_H__
#define __HM_RADIO_H__

#include <RF24.h>
#include "SPI.h"

#include "HmInverter.hpp"
#include "Radio.hpp"
#if defined(SPI_HAL)
#include "NrfHal.hpp"
#endif
#include <memory>
#include <freertos/task.h>

class NrfRadio : public Radio {
    public: /* types */
        const char* const rf24AmpPowerNames[4] = {"MIN", "LOW", "HIGH", "MAX"};
        static constexpr uint32_t Rf24TestInterruptTriggerMs = 500; // [ms] after booting

    private: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1

        static constexpr uint64_t DefaultDtuSn = 0x81001765;
        static constexpr uint32_t SpiSpeed = 1000000;
        static constexpr uint8_t RfChannels = 5;
        static constexpr uint8_t mRfChLst[RfChannels] = {03, 23, 40, 61, 75}; // channel List:2403, 2423, 2440, 2461, 2475MHz

        #if defined(GENERATION_MI_SUPPORT)
        static constexpr uint8_t TxReqDredControl = 0x50;
        static constexpr uint8_t DRED_A5 = 0xa5;
        static constexpr uint8_t DRED_5A = 0x5a;
        static constexpr uint8_t DRED_AA = 0xaa;
        static constexpr uint8_t DRED_55 = 0x55;
        #endif

    public:
        NrfRadio();
        ~NrfRadio();

        #if defined(SPI_HAL)
        void setup(uint8_t pinMosi, uint8_t pinMiso, uint8_t pinSclk, uint8_t pinCe, uint8_t pinCs, uint8_t pinIrq);
        #else
        void setup(SPIClass *spi, uint8_t pinCe, uint8_t pinCs, uint8_t pinIrq);
        #endif

        void loop(void) override;
        uint8_t getDurationReserve() const override {
            return 65;
        }

        Radio::Type getRadioType() const;

        bool isSupported(Generation generation) const;
        bool isChipConnected(void) const override;

        void send(Inverter *iv, const HmPacketId pid, const uint8_t sub, const uint32_t sub2) override;
        void stopListen() override;

        uint8_t getDataRate(void) const override;
        bool isPVariant(void) const;

        String describeRxChannel(uint8_t ch, int8_t rssi) override;

        void setRetriesNext(uint8_t retries);

    private:
        static void startLoop(NrfRadio* c);
        void innerLoop();

        inline bool getReceived(void);
        void sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16=true);
        inline bool checkIvSerial(const uint8_t buf[], Inverter *iv);

    private:
        uint64_t dtuRadioId;
        TaskHandle_t taskHandle;

        uint8_t txChannelIndex;
        uint8_t rxChannelIndex;
        uint8_t tempRxChannelIndex;

        bool isRxInit;
        bool rxPendular;
        uint8_t txRetries; // memorize last setting for mNrf24->setRetries(3, 15);
        uint8_t rxOffset; // holds the channel offset between tx and rx channel used for actual inverter

        uint32_t txMillis;
        uint32_t findIrqMillis;
        bool rxReady;
        uint32_t timeslotStart;
        uint32_t lastIrqTime;

        #if defined(GENERATION_MI_SUPPORT)
        bool nrfLoopChannels;
        #endif
        bool nrfIsInRxMode;

        uint32_t innerLoopTimeout;

        std::unique_ptr<SPIClass> spi;
        std::unique_ptr<RF24> nrf24;
        #if defined(SPI_HAL)
        NrfHal nrfHal;
        #endif
        Inverter *lastIv;
};

#endif /*__HM_RADIO_H__*/
