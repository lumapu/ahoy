//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "../../config//plugin/zeroExport/SettingPowermeter.h"

#ifndef __POWERMETER_H__
#define __POWERMETER_H__

class Powermeter {
   public:
    /** Powermeter
     * constructor
     */
    Powermeter() {}

    /** ~Powermeter
     * destructor
     */
    ~Powermeter() {}

    /** setup
     * Initialisierung
     * @param *cfg
     * @param *sys
     * @param *config
     * @param *api
     * @param *mqtt
     * @returns void
     */
    void setup(IApp *app, uint32_t *timestamp, SettingPowermeter* cfg, HmSystem* sys, const char mqttTopic[], RestApiType *api, PubMqttType *mqtt) {
    }

    /** loop
     * Arbeitsschleife
     * @param void
     * @returns void
     * @todo emergency
     */
    void loop(void) {
    }

   private:
};





#endif /*__POWERMETER_H__*/

#endif /* #if defined(PLUGIN_POWERMETER) */
