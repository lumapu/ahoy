//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HMINVERTERCOMMUNICATION_HPP__
    #define __HMINVERTERCOMMUNICATION_HPP__

    #include <cstdint>

class HmInverterCommunication {
    public:
        HmInverterCommunication();
        ~HmInverterCommunication();

        void resetCommunicationRegisters();
        void registerFragment();
        bool hasFragment();
        uint8_t getFragmentCnt();
        void registerSingleFragmentMissingRequest();
        bool hasSingleFragmentMissingRequest();

        void setCmtFrequencyIndex(uint8_t index);
        uint8_t getCmtFrequencyIndex();

    private:
        uint8_t fragmentCnt;               // count received frames in current loop
        bool singleFragmentMissingRequest; // indicates this is a missing single frame request
        uint8_t cmtFrequencyIndex;
};

#endif /*__HMINVERTERCOMMUNICATION_HPP__*/
