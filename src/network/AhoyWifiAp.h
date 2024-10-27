//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOY_WIFI_AP_H__
#define __AHOY_WIFI_AP_H__

#include "../utils/dbg.h"
#include <Arduino.h>
#include "../config/settings.h"
#include "AhoyNetworkHelper.h"

class AhoyWifiAp {
    public:
        AhoyWifiAp() : mIp(192, 168, 4, 1) {}

        void setup(SettingWifi *cfg) {
            mCfg = cfg;
        }

        void loop() {
            if(mEnabled)
                mDns.processNextRequest();

            if (WiFi.softAPgetStationNum() != mLast) {
                mLast = WiFi.softAPgetStationNum();
                if(mLast > 0)
                    DBGPRINTLN(F("AP client connected"));
            }
        }

        void enable() {
            if(mEnabled)
                return;

            ah::welcome(mIp.toString(), String(F("Password: ") + String(mCfg->apPwd)));

            WiFi.mode(WIFI_AP_STA);
            WiFi.softAPConfig(mIp, mIp, IPAddress(255, 255, 255, 0));
            WiFi.softAP(WIFI_AP_SSID, mCfg->apPwd);

            mDns.setErrorReplyCode(DNSReplyCode::NoError);
            mDns.start(53, "*", mIp);

            mEnabled = true;
            loop();
        }

        void disable(bool force) {
            if(!mEnabled)
                return;

            DPRINTLN(DBG_INFO, F("disabled AP"));

            if(!force) {
                if(WiFi.softAPgetStationNum() > 0)
                    return;
            }

            WiFi.softAPdisconnect();
            yield();
            mDns.stop();
            WiFi.mode(WIFI_STA);

            mEnabled = false;
        }

        bool isEnabled() const {
            return mEnabled;
        }

    private:
        SettingWifi *mCfg = nullptr;
        DNSServer mDns;
        IPAddress mIp;
        bool mEnabled = false;
        uint8_t mLast = 0;
};

#endif /*__AHOY_WIFI_AP_H__*/
