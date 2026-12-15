//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <cstring>
#include "hm/HeuristicInverter.hpp"
#include "hm/HmInverter.hpp"
#include "utils/DebugPrint.hpp"
#include "hm/hmDefines.h"
#include "hm/NrfRadio.hpp"

HeuristicInverter::HeuristicInverter(Inverter& iv, bool enabled)
    : iv {iv}
    , enabled {enabled}
    , txRfQuality {RfMinQuality, RfMinQuality, RfMinQuality, RfMinQuality, RfMinQuality}
    , txRfChId {0}
    , lastBestTxChId {0}

    , testPeriodSendCnt {0}
    , testPeriodFailCnt {0}
    , testChId {0}
    , saveOldTestQuality {RfMinQuality}
    , lastRxFragments {0}
    , rxSpeeds {false, false}
    , rxSpeedCnt {0, 0} {}

void HeuristicInverter::clear() {
    memset(txRfQuality, 0, RfMaxChannelId);
    txRfChId           = 0;
    lastBestTxChId     = 0;
    testPeriodSendCnt  = 0;
    testPeriodFailCnt  = 0;
    testChId           = 0;
    saveOldTestQuality = RfMinQuality;
    lastRxFragments    = 0;

    rxSpeeds[0]   = false;
    rxSpeeds[1]   = false;
    rxSpeedCnt[0] = 0;
    rxSpeedCnt[1] = 0;
}

void HeuristicInverter::setEnabled(bool enabled) { this->enabled = enabled; }

bool HeuristicInverter::isTxAtMax(void) const { return (RfMaxQuality == txRfQuality[txRfChId]); }

void HeuristicInverter::setNextTxChannel() {
    if (!this->enabled)
        return;

    // start with the next index: round robbin in case of same 'best' quality
    uint8_t curId        = (this->txRfChId + 1) % RfMaxChannelId;
    this->lastBestTxChId = this->txRfChId;
    this->txRfChId       = curId;
    curId                = (curId + 1) % RfMaxChannelId;
    for (uint8_t i = 1; i < RfMaxChannelId; i++) {
        if (this->txRfQuality[curId] > this->txRfQuality[this->txRfChId])
            this->txRfChId = curId;
        curId = (curId + 1) % RfMaxChannelId;
    }
    if (this->txRfQuality[this->txRfChId] == RfMinQuality) // all channels are bad, reset...
        clear();

    if (this->testPeriodSendCnt < 0xff)
        this->testPeriodSendCnt++;

    if ((this->txRfChId == this->lastBestTxChId) && (this->testPeriodSendCnt >= TestPeriodMaxSendCnt)) {
        if (this->testPeriodFailCnt > TestPeriodMaxFailCnt) {
            // try round robbin another chan and see if it works even better
            this->testChId = (this->testChId + 1) % RfMaxChannelId;
            if (this->testChId == this->txRfChId)
                this->testChId = (this->testChId + 1) % RfMaxChannelId;

            // give it a fair chance but remember old status in case of immediate fail
            this->saveOldTestQuality          = this->txRfQuality[this->testChId];
            this->txRfQuality[this->testChId] = this->txRfQuality[this->txRfChId];
            this->txRfChId                    = this->testChId;
            this->testChId = TxTestChannel1stUse; // mark the chan as a test and as 1st use during new test period
            Log.info(DebugPrint::Function::Inverter, "Test CH %d"), id2Ch(this->txRfChId);
        }

        // start new test period
        this->testPeriodSendCnt = 0;
        this->testPeriodFailCnt = 0;
    } else if (this->txRfChId != this->lastBestTxChId) {
        // start new test period
        this->testPeriodSendCnt = 0;
        this->testPeriodFailCnt = 0;
    }

    auto r = this->iv.getRadio();
    if (r && r->getRadioType() == Radio::Type::NRF) {
        auto nrf = static_cast<NrfRadio*>(r.get());
        nrf->setRetriesNext(getRetries());
    }
}

uint8_t HeuristicInverter::getMaxRfQuality() const {
    int8_t maxQuality = txRfQuality[0];
    for (uint8_t ch = 1; ch < RfMaxChannelId; ch++) {
        int8_t quality = txRfQuality[ch];
        if (quality > maxQuality)
            maxQuality = quality;
    }

    return maxQuality;
}

uint8_t HeuristicInverter::getRfTxChannelId() const { return this->txRfChId; }

void HeuristicInverter::evalTxChQuality(bool crcPass, uint8_t retransmits, bool quotaMissed) {
    if (!this->enabled)
        return;

    Log.debug(DebugPrint::Function::Inverter, "eval %d, %d, %d, %d", crcPass, retransmits, this->iv.getFragmentCnt(),
              this->lastRxFragments);
    if (quotaMissed) // we got not enough frames on this attempt, but iv was answering
        updateQuality((this->iv.getFragmentCnt() > 3
                           ? RfTxChannelQualityGood
                           : (this->iv.getFragmentCnt() > 1 ? RfTxChannelQualityOk : RfTxChannelQualityLow)));

    else if (this->lastRxFragments == this->iv.getFragmentCnt()) {
        if (crcPass)
            updateQuality(RfTxChannelQualityGood);
        else if (!retransmits || isNewTxCh()) { // nothing received: send probably lost
            if (TxTestChannel1stUse == this->testChId) {
                // switch back to original quality
                Log.info(DebugPrint::Function::Inverter, "Test failed (-2)");
                this->txRfQuality[this->txRfChId] = this->saveOldTestQuality;
            }
            updateQuality(RfTxChannelQualityBad);
            if (this->testPeriodFailCnt < 0xff)
                this->testPeriodFailCnt++;
        }
    } else if (!this->lastRxFragments && crcPass) {
        if (!retransmits || isNewTxCh()) {
            // every fragment received successfull immediately
            updateQuality(RfTxChannelQualityGood);
        } else {
            // every fragment received successfully
            updateQuality(RfTxChannelQualityOk);
        }
    } else if (crcPass) {
        if (isNewTxCh()) {
            // last Fragment successfully received on new send channel
            updateQuality(RfTxChannelQualityOk);
        }
    } else if (!retransmits || isNewTxCh()) {
        // no complete receive for this send channel
        if ((this->iv.getFragmentCnt() - this->lastRxFragments) > 2) {
            // graceful evaluation for big inverters that have to send 4 answer packets
            updateQuality(RfTxChannelQualityOk);
        } else if ((this->iv.getFragmentCnt() - this->lastRxFragments) < 2) {
            if (TxTestChannel1stUse == this->testChId) {
                // switch back to original quality
                Log.info(DebugPrint::Function::Inverter, "Test failed (-1)");
                this->txRfQuality[this->txRfChId] = this->saveOldTestQuality;
            }
            updateQuality(RfTxChannelQualityLow);
            if (this->testPeriodFailCnt < 0xff)
                this->testPeriodFailCnt++;
        } // else: _QUALITY_NEUTRAL, keep any test channel
    } // else: dont overestimate burst distortion

    this->testChId        = this->txRfChId; // reset to best
    this->lastRxFragments = this->iv.getFragmentCnt();
}

void HeuristicInverter::setRetriesGood(bool veryGood) {
    if (!this->enabled)
        return;

    if (this->rxSpeedCnt[veryGood] > 9)
        return;
    this->rxSpeedCnt[veryGood]++;
    this->rxSpeeds[veryGood] = true;
}

void HeuristicInverter::setRetriesBad() {
    if (!this->enabled)
        return;

    if (this->rxSpeedCnt[0]) {
        this->rxSpeedCnt[0]--;
        return;
    }
    if (this->rxSpeeds[0]) {
        this->rxSpeeds[0] = false;
        return;
    }

    if (this->rxSpeedCnt[1]) {
        this->rxSpeedCnt[1]--;
        return;
    }
    if (this->rxSpeeds[1]) {
        this->rxSpeeds[1] = false;
        return;
    }
}

void HeuristicInverter::printStatus(uint8_t inverterId) const {
    if (this->enabled)
        Log.info(DebugPrint::Function::Inverter, "(#%d) Radio infos: %d %d %d %d %d", inverterId, this->txRfQuality[0],
                 this->txRfQuality[1], this->txRfQuality[2], this->txRfQuality[3], this->txRfQuality[4]);
}

inline uint8_t HeuristicInverter::id2Ch(uint8_t id) {
    if (id < RfMaxChannelId)
        return channelList[id];
    else
        return 3; // standard
}

uint8_t HeuristicInverter::getRetries() const {
    if (rxSpeeds[0])
        return RETRIES_VERYFAST_IV;
    if (rxSpeeds[1])
        return RETRIES_FAST_IV;
    return 15;
}

bool HeuristicInverter::isNewTxCh() const { return this->txRfChId != this->lastBestTxChId; }

void HeuristicInverter::updateQuality(uint8_t quality) {
    this->txRfQuality[this->txRfChId] += quality;
    if (this->txRfQuality[this->txRfChId] > RfMaxQuality)
        this->txRfQuality[this->txRfChId] = RfMaxQuality;
    else if (this->txRfQuality[this->txRfChId] < RfMinQuality)
        this->txRfQuality[this->txRfChId] = RfMinQuality;
}
