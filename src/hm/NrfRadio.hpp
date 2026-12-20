//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __NRFRADIO_HPP__
    #define __NRFRADIO_HPP__

    #include "hm/HmInverter.hpp"
    #include "hm/Radio.hpp"
    #include "hm/Nrf24.hpp"
    #include <freertos/task.h>

class NrfRadio : public Radio {
    public: /* types */
        const char* const rf24AmpPowerNames[4]               = {"MIN", "LOW", "HIGH", "MAX"};
        static constexpr uint32_t Rf24TestInterruptTriggerMs = 500; // [ms] after booting

    private:                                       /*types*/
        static constexpr uint8_t TaskPriority = 2; // above the Arduino loop task, so the IRQ wake-up can preempt it
        static constexpr int TaskCoreNumber   = 1; // core 1

        static constexpr uint64_t DefaultDtuSn        = 0x81001765;
        static constexpr uint32_t SpiSpeed            = 5000000;
        static constexpr uint8_t RfChannels           = 5;
        static constexpr uint8_t mRfChLst[RfChannels] = {03, 23, 40, 61,
                                                         75}; // channel List:2403, 2423, 2440, 2461, 2475MHz

    #if defined(GENERATION_MI_SUPPORT)
        static constexpr uint8_t TxReqDredControl = 0x50;
        static constexpr uint8_t DRED_A5          = 0xa5;
        static constexpr uint8_t DRED_5A          = 0x5a;
        static constexpr uint8_t DRED_AA          = 0xaa;
        static constexpr uint8_t DRED_55          = 0x55;
    #endif

    public:
        NrfRadio();
        ~NrfRadio();

        void setup(uint8_t pinMosi, uint8_t pinMiso, uint8_t pinSclk, uint8_t pinCe, uint8_t pinCs, uint8_t pinIrq);

        uint32_t loop(void) override;
        void handleIntr() override;

        Radio::Type getRadioType() const;

        bool isSupported(Generation generation) const;
        bool isChipConnected(void) const override;

        void send(Inverter* iv, const HmPacketId pid, const PacketArgs& args) override;
    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        bool sendFirmware(Inverter* iv, uint8_t packetId, const uint8_t* payload, uint8_t len) override;
        bool firmwareLastTxAcked() const override;
        bool startFirmwareBootstrapRx() override;
        void endFirmwareUpdate() override;
    #endif

        uint8_t getDataRate(void) const override;
        bool isPVariant(void) const;

        String describeRxChannel(uint8_t ch, int8_t rssi) override;

        void setRetriesNext(uint8_t retries);

    private:
        static void startLoop(NrfRadio* c);
        void innerLoop();

        inline bool getReceived(void);
        bool checkIvSerial(const uint8_t buf[], Inverter* iv);
    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        struct FirmwareState;
        void initFirmwareRadio();
        void destroyFirmwareRadio();
        void endFirmwareSession();
        bool handleFirmwareRadioLoop();
        bool getFirmwareReceived();
        uint8_t getFirmwareNextTxChannelIndex();
        void switchFirmwareRxChannel(bool immediately);
    #endif

    private:
        uint64_t dtuRadioId;
        TaskHandle_t taskHandle;

        uint8_t txChannelIndex;
        uint8_t rxChannelIndex;
        uint8_t tempRxChannelIndex;

        bool isRxInit;
        bool rxPendular;
        uint8_t rxOffset; // holds the channel offset between tx and rx channel used for actual inverter

        uint32_t txMillis;
        bool rxReady;
        uint32_t timeslotStart;
        uint32_t lastIrqTime;

    #if defined(GENERATION_MI_SUPPORT)
        bool nrfLoopChannels;
    #endif
        bool nrfIsInRxMode;

        uint32_t innerLoopTimeout;
        HmPacketId activePid;
        int8_t irqPin;
    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        FirmwareState* firmware;
    #endif

        mutable Nrf24 nrf24;
        Inverter* lastIv;
};

#endif /*__NRFRADIO_HPP__*/
