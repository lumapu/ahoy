//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#ifndef __CONSUMER_H__
#define __CONSUMER_H__

#include "../../config/plugin/zeroExport/SettingConsumer.h"

class Consumer {
   public:
    /** Consumer
     * constructor
     */
    Consumer() {}

    /** ~Consumer
     * destructor
     */
    ~Consumer() {}

    /** setup
     * Initialisierung
     * @param *cfg
     * @param *sys
     * @param *config
     * @param *api
     * @param *mqtt
     * @returns void
     */
    void setup(IApp *app, uint32_t *timestamp, SettingConsumer* cfg, HmSystem* sys, const char mqttTopic[], RestApiType *api, PubMqttType *mqtt) {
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





#endif /*__CONSUMER_H__*/

#endif /* #if defined(PLUGIN_CONSUMER) */
