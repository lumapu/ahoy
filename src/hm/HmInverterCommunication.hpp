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

    private:
        int8_t rssi = 0;
        uint8_t fragmentCnt; // count received frames in current loop

};

#endif /*__HM_INVERTER_COMMUNICATION_HPP__*/
