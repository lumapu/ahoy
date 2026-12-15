//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HEURISTICSINVERTER_HPP__
    #define __HEURISTICSINVERTER_HPP__

    #include <cstdint>
    #include "hm/Radio.hpp"

class Inverter;

class HeuristicInverter {
    private: /* types */
        static constexpr int8_t RfMaxChannelId = 5;
        static constexpr int8_t RfMaxQuality   = 4;
        static constexpr int8_t RfMinQuality   = -6;
        static constexpr int8_t Rf_NotAvail    = -99;

        static constexpr uint8_t TestPeriodMaxSendCnt = 50;
        static constexpr uint8_t TestPeriodMaxFailCnt = 5;
        static constexpr uint8_t TxTestChannel1stUse  = 0xff;

        static constexpr int8_t RfTxChannelQualityGood = 2;
        static constexpr int8_t RfTxChannelQualityOk   = 1;
        static constexpr int8_t RfTxChannelQualityLow  = -1;
        static constexpr int8_t RfTxChannelQualityBad  = -2;

        static constexpr uint8_t channelList[RfMaxChannelId] = {03, 23, 40, 61, 75};

    public:
        HeuristicInverter(Inverter& iv, bool enabled);

        void clear();
        void setEnabled(bool enabled);

        bool isTxAtMax(void) const;

        void setNextTxChannel();
        uint8_t getMaxRfQuality() const;
        uint8_t getRfTxChannelId() const;
        void evalTxChQuality(bool crcPass, uint8_t retransmits, bool quotaMissed = false);
        void setRetriesGood(bool veryGood);
        void setRetriesBad();

        void printStatus(uint8_t inverterId) const;

    private:
        inline uint8_t id2Ch(uint8_t id);
        uint8_t getRetries() const;
        bool isNewTxCh() const;
        void updateQuality(uint8_t quality);

    private:
        Inverter& iv;
        bool enabled;
        int8_t txRfQuality[RfMaxChannelId]; // heuristics tx quality (check 'Heuristics.h')
        uint8_t txRfChId;                   // RF TX channel id
        uint8_t lastBestTxChId;

        uint8_t testPeriodSendCnt;
        uint8_t testPeriodFailCnt;
        uint8_t testChId;
        int8_t saveOldTestQuality;
        uint8_t lastRxFragments;
        bool rxSpeeds[2];      // is inverter responding very fast respective fast?
        uint8_t rxSpeedCnt[2]; // count how many messages had been received very fast respective fast (10 max)
};

#endif /*__HEURISTICSINVERTER_HPP__*/
