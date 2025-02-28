//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_SERIAL_H__
#define __PUB_SERIAL_H__

#include "../utils/DebugPrint.hpp"
#include "../config/Settings.h"
#include "../hm/HmSystem.hpp"

template<class HMSYSTEM>
class PubSerial {
    public: /* types */
        using InverterStatus = Inverter::InverterStatus;

    public:
        void setup(SettingSerial *cfg, HMSYSTEM *sys, uint32_t *utcTs) {
            mCfg = cfg;
            mSys = sys;
            mUtcTimestamp = utcTs;
        }

        void tick(void) {
            if (mCfg->showIv) {
                mSys->loopThroughInverters([this](Inverter* iv) {
                    char topic[32 + MAX_NAME_LENGTH], val[40];
                    record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
                    if (InverterStatus::OFF != iv->getStatus()) {
                        Log.info("Inverter #%d:", iv->getIndex());
                        for (uint8_t i = 0; i < rec->length; i++) {
                            if (0.0f != iv->getValue(i, rec)) {
                                snprintf(topic, 32 + MAX_NAME_LENGTH, "%s/ch%d/%s", iv->name, rec->assign[i].ch, iv->getFieldName(i, rec));
                                snprintf(val, 40, "%.3f %s", iv->getValue(i, rec), iv->getUnit(i, rec));
                                Log.info("%s: %.1f", topic, val);
                            }
                            yield();
                        }
                    }
                });

            }
        }

    private:
        SettingSerial *mCfg = nullptr;
        HMSYSTEM *mSys = nullptr;
        uint32_t *mUtcTimestamp = nullptr;
};


#endif /*__PUB_SERIAL_H__*/
