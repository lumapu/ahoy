//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ESP32)
#include <WiFi.h>
#else
#include <ESP8266WiFi.h> // get MAC address
#endif
#include <algorithm>

#include "config/SettingBase.h"
#include "config/config.h"

SettingBase::SettingBase() {}

void SettingBase::setDefaultDeviceName(std::string& deviceName) {
    uint8_t mac[6];
    WiFi.macAddress(mac);

    char buf[64];
    snprintf(buf, 64, "%s-%02X%02X%02X", DEF_DEVICE_NAME, mac[3], mac[4], mac[5]);
    deviceName = buf;
}

void SettingBase::setHmSystem(HmSystem *sys) {
    this->sys = sys;
}

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
void SettingBase::setZeroExport(ZeroExport *ze) {
    this->ze = ze;
}
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
void SettingBase::setPowermeter(Powermeter *pm) {
    this->pm = pm;
}
#endif

#if defined(ENABLE_PLUGIN_CONSUMER)
void SettingBase::setConsumer(Consumer *con) {
    this->con = con;
}
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
void SettingBase::setBattery(Battery *bat) {
    this->bat = bat;
}
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
void SettingBase::setForecast(Forecast *fo) {
    this->fo = fo;
}
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
void SettingBase::setCashflow(Cashflow *cf) {
    this->cf = cf;
}
#endif

#if defined(ENABLE_PLUGIN_WIREGUARD)
void SettingBase::setWireGuard(WireGuardWrapper *wg) {
    this->wg = wg;
}
#endif

void SettingBase::ip2Arr(uint8_t ip[], const char *ipStr) {
    uint8_t p = 1;
    memset(ip, 0, 4);
    for(uint8_t i = 0; i < 16; i++) {
        if(ipStr[i] == 0)
            return;
        if(0 == i)
            ip[0] = static_cast<uint8_t>(atoi(ipStr));
        else if(ipStr[i] == '.')
            ip[p++] = static_cast<uint8_t>(atoi(&ipStr[i+1]));
    }
}

void SettingBase::cleanMqttTopic(std::string& str) {
    if (str.empty()) return;

    // check all characters expect the last one
    for (size_t i = 0; i < str.length() - 1; ++i) {
        if (str[i] == ' ' || str[i] == '+' || str[i] == '#') {
            str[i] = '-';
        }
    }

    // check the last character - it is allowed to be '#'
    char& lastChar = str.back();
    if (lastChar == ' ' || lastChar == '+') {
        lastChar = '-';
    }
}

void SettingBase::ip2Char(uint8_t ip[], char *str) {
    if(0 == ip[0])
        str[0] = '\0';
    else
        snprintf(str, 16, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
}

double SettingBase::round1(double value) {
    return (int)(value * 10 + 0.5) / 10.0;
}

double SettingBase::round3(double value) {
    return (int)(value * 1000 + 0.5) / 1000.0;
}

HmSystem* SettingBase::sys = nullptr;

void SettingBase::inverterFromRef(uint64_t ref, uint8_t& index, uint64_t& serial) {
    if (ref <= InvalidInverterIndex) {
        index        = static_cast<uint8_t>(ref);
        Inverter* iv = (nullptr != sys) ? sys->findInverterById(index) : nullptr;
        serial       = (nullptr != iv) ? iv->info.serial.u64 : 0;
        return;
    }

    AhoyLib::HmSerial sn;
    sn.u64       = ref;
    serial       = ref;
    Inverter* iv = (nullptr != sys) ? sys->findInverterBySerial(sn) : nullptr;
    index        = (nullptr != iv) ? iv->getIndex() : InvalidInverterIndex;
}

uint64_t SettingBase::inverterRef(uint8_t index, uint64_t serial) {
    return (0 != serial) ? serial : index;
}

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
ZeroExport* SettingBase::ze = nullptr;
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
Powermeter* SettingBase::pm = nullptr;
#endif

#if defined(ENABLE_PLUGIN_CONSUMER)
Consumer* SettingBase::con = nullptr;
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
Battery* SettingBase::bat = nullptr;
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
Forecast* SettingBase::fo = nullptr;
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
Cashflow* SettingBase::cf = nullptr;
#endif

#if defined(ENABLE_PLUGIN_WIREGUARD)
WireGuardWrapper* SettingBase::wg = nullptr;
#endif
