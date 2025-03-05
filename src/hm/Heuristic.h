//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HEURISTIC_H__
#define __HEURISTIC_H__

#include "../utils/DebugPrint.hpp"
#include "common/AhoyTypes.hpp" // e.g. AhoyLib::Serial
#include "HmInverter.hpp"
#include "HeuristicInverter.hpp"

class Heuristic {
    public:
        uint8_t getTxCh(Inverter *iv) {
            if(Radio::Type::NRF != iv->getRadioType())
                return 0; // not used for other than nRF inverter types

            return  iv->heuristics.getTxChannel(iv->getRadio());
        }

        void evalTxChQuality(Inverter *iv, bool crcPass, uint8_t retransmits, uint8_t rxFragments, bool quotaMissed = false) {
            iv->heuristics.evalTxChQuality(crcPass, retransmits, rxFragments, quotaMissed);
        }

        void printStatus(Inverter *iv) {
            if((AhoyLib::Generation::HMS != iv->info.generation) && (AhoyLib::Generation::HMT != iv->info.generation)) {
                Log.info("(#%d) Radio infos: %d %d %d %d %d", iv->getIndex(), iv->heuristics.txRfQuality[0], iv->heuristics.txRfQuality[1], iv->heuristics.txRfQuality[2], iv->heuristics.txRfQuality[3], iv->heuristics.txRfQuality[4]);
            }

            uint8_t powerLevel = iv->getPowerLevel();
            if((AhoyLib::Generation::HMS == iv->info.generation) || (AhoyLib::Generation::HMT == iv->info.generation))
                powerLevel -= 10;

            Log.info("(#%d) Radio infos: t: %d, s: %d, f: %d, n: %d | p: %d", iv->getIndex(), iv->radioStatistics.txCnt, iv->radioStatistics.rxSuccess, iv->radioStatistics.rxFail, iv->radioStatistics.rxFailNoAnswer, powerLevel);
        }

        void setIvRetriesGood(Inverter *iv, bool veryGood) {
            if(Radio::Type::NRF != iv->getRadioType())
                return; // not used for other than nRF inverter types

            iv->heuristics.setRetriesGood(veryGood);
        }

        void setIvRetriesBad(Inverter *iv) {
            if(Radio::Type::NRF != iv->getRadioType())
                return; // not used for other than nRF inverter types

            iv->heuristics.setRetriesBad();
        }
};

#endif /*__HEURISTIC_H__*/
