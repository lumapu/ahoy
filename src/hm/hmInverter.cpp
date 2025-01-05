//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hmInverter.h"


bool Inverter::readGrid {0};
uint32_t* Inverter::Timestamp {nullptr};
IApp* Inverter::App {nullptr};


/**
 * To calculate values which are not transmitted by the unit there is a generic
 * list of functions which can be linked to the assignment.
 * The special command 0xff (CMDFF) must be used.
 */

float calcYieldTotalCh0(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcYieldTotalCh0"));
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float yield = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            yield += iv->getChannelFieldValue(i, FLD_YT, rec);
        }
        return yield;
    }
    return 0.0;
}

float calcYieldDayCh0(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcYieldDayCh0"));
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float yield = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            yield += iv->getChannelFieldValue(i, FLD_YD, rec);
        }
        return yield;
    }
    return 0.0;
}

float calcUdcCh(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcUdcCh"));
    // arg0 = channel of source
    record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
    for(uint8_t i = 0; i < rec->length; i++) {
        if((FLD_UDC == rec->assign[i].fieldId) && (arg0 == rec->assign[i].ch)) {
            return iv->getValue(i, rec);
        }
    }

    return 0.0;
}

float calcPowerDcCh0(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcPowerDcCh0"));
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float dcPower = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            dcPower += iv->getChannelFieldValue(i, FLD_PDC, rec);
        }
        return dcPower;
    }
    return 0.0;
}

float calcEffiencyCh0(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcEfficiencyCh0"));
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float acPower = iv->getChannelFieldValue(CH0, FLD_PAC, rec);
        float dcPower = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            dcPower += iv->getChannelFieldValue(i, FLD_PDC, rec);
        }
        if(dcPower > 0)
            return acPower / dcPower * 100.0f;
    }
    return 0.0;
}

float calcIrradiation(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcIrradiation"));
    // arg0 = channel
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        if(iv->channelMaxPower[arg0-1] > 0)
            return iv->getChannelFieldValue(arg0, FLD_PDC, rec) / iv->channelMaxPower[arg0-1] * 100.0f;
    }
    return 0.0;
}

float calcMaxPowerAcCh0(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcMaxPowerAcCh0"));
    float acMaxPower = 0.0;
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float acPower = iv->getChannelFieldValue(arg0, FLD_PAC, rec);

        for(uint8_t i = 0; i < rec->length; i++) {
            if((FLD_MP == rec->assign[i].fieldId) && (0 == rec->assign[i].ch)) {
                acMaxPower = iv->getValue(i, rec);
            }
        }
        if(acPower > acMaxPower) {
            iv->tsMaxAcPower = *iv->Timestamp;
            return acPower;
        }
    }
    return acMaxPower;
}

float calcMaxPowerDc(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcMaxPowerDc"));
    // arg0 = channel
    float dcMaxPower = 0.0;
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float dcPower = iv->getChannelFieldValue(arg0, FLD_PDC, rec);

        for(uint8_t i = 0; i < rec->length; i++) {
            if((FLD_MP == rec->assign[i].fieldId) && (arg0 == rec->assign[i].ch)) {
                dcMaxPower = iv->getValue(i, rec);
            }
        }
        if(dcPower > dcMaxPower)
            return dcPower;
    }
    return dcMaxPower;
}

float calcMaxTemperature(Inverter *iv, uint8_t arg0) {
    DPRINTLN(DBG_VERBOSE, F("hmInverter.h:calcMaxTemperature"));
    // arg0 = channel
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float temp = iv->getChannelFieldValue(arg0, FLD_T, rec);
        float maxTemp = iv->getChannelFieldValue(arg0, FLD_MT, rec);

        if(temp > maxTemp) {
            iv->tsMaxTemperature = *iv->Timestamp;
            return temp;
        }
        return maxTemp;
    }
    return 0;
}