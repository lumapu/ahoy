//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HEURISTIC_INVERTER_H__
#define __HEURISTIC_INVERTER_H__

#include <cstdint>
#include "Radio.hpp"

class HeuristicInverter {
    public: /* types */
        static constexpr int8_t RfMaxChannelId = 5;

    private: /* types */
        static constexpr int8_t RfMaxQuality = 4;
        static constexpr int8_t RfMinQuality = -6;
        static constexpr int8_t Rf_NotAvail = - 99;

        static constexpr uint8_t TestPeriodMaxSendCnt = 50;
        static constexpr uint8_t TestPeriodMaxFailCnt = 5;
        static constexpr uint8_t TxTestChannel1stUse = 0xff;

        static constexpr int8_t RfTxChannelQualityGood = 2;
        static constexpr int8_t RfTxChannelQualityOk = 1;
        static constexpr int8_t RfTxChannelQualityLow = -1;
        static constexpr int8_t RfTxChannelQualityBad = -2;

        static constexpr uint8_t channelList[RfMaxChannelId] = {03, 23, 40, 61, 75};

    public:
        HeuristicInverter();

        void clear();

        bool isTxAtMax(void) const;

        uint8_t getTxChannel(Radio* radio);
        void evalTxChQuality(bool crcPass, uint8_t retransmits, uint8_t rxFragments, bool quotaMissed = false);
        void setRetriesGood(bool veryGood);
        void setRetriesBad();

    private:
        inline uint8_t id2Ch(uint8_t id);
        uint8_t getRetries() const;
        bool isNewTxCh() const;
        void updateQuality(uint8_t quality);

    public:
        int8_t  txRfQuality[RfMaxChannelId]; // heuristics tx quality (check 'Heuristics.h')
        uint8_t txRfChId       = 0;             // RF TX channel id
        uint8_t lastBestTxChId = 0;

        uint8_t testPeriodSendCnt  = 0;
        uint8_t testPeriodFailCnt  = 0;
        uint8_t testChId           = 0;
        int8_t  saveOldTestQuality = -6;
        uint8_t lastRxFragments    = 0;
        bool    rxSpeeds[2]        = {false, false}; // is inverter responding very fast respective fast?
        uint8_t rxSpeedCnt[2]      = {0, 0};         // count how many messages had been received very fast respective fast (10 max)
};

#endif /*__HEURISTIC_INVERTER_H__*/
