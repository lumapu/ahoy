//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HM_INVERTER_COMMUNICATION_HPP__
#define __HM_INVERTER_COMMUNICATION_HPP__

#include <cstdint>

class HmInverterCommunication {
    public:
        HmInverterCommunication();
        ~HmInverterCommunication();

        void setRssi(int8_t rssi);
        int8_t getRssi();

        void resetCommunicationRegisters();
        void registerFragment();
        bool hasFragment();
        uint8_t getFragmentCnt();
        void registerSingleFragmentMissingRequest();
        bool hasSingleFragmentMissingRequest();

        void setCmtFrequencyIndex(uint8_t index);
        uint8_t getCmtFrequencyIndex();

    private:
        int8_t rssi = 0;
        uint8_t fragmentCnt; // count received frames in current loop
        bool singleFragmentMissingRequest; // indicates this is a missing single frame request
        uint8_t cmtFrequencyIndex;

};

#endif /*__HM_INVERTER_COMMUNICATION_HPP__*/
