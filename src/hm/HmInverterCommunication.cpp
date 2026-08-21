//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/HmInverterCommunication.hpp"

HmInverterCommunication::HmInverterCommunication()
    : fragmentCnt {0}
    , singleFragmentMissingRequest {false}
    , cmtFrequencyIndex {0}
{

}

HmInverterCommunication::~HmInverterCommunication() {

}

void HmInverterCommunication::resetCommunicationRegisters() {
    this->fragmentCnt = 0;
    this->singleFragmentMissingRequest = false;
}

void HmInverterCommunication::registerFragment() {
    this->fragmentCnt++;
}

bool HmInverterCommunication::hasFragment() {
    return (this->fragmentCnt != 0);
}

uint8_t HmInverterCommunication::getFragmentCnt() {
    return this->fragmentCnt;
}

void HmInverterCommunication::registerSingleFragmentMissingRequest() {
    this->singleFragmentMissingRequest = true;
}

bool HmInverterCommunication::hasSingleFragmentMissingRequest() {
    return this->singleFragmentMissingRequest;
}

void HmInverterCommunication::setCmtFrequencyIndex(uint8_t index) {
    this->cmtFrequencyIndex = index;
}

uint8_t HmInverterCommunication::getCmtFrequencyIndex() {
    return this->cmtFrequencyIndex;
}
