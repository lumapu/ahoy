//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

    #include "plugins/zeroExport/ZeroExport_Cfg_Inverter.h"

ZeroExport_Cfg_Inverter::ZeroExport_Cfg_Inverter(uint8_t id)
    : id {id}
    , serial {0}
    , pos {0}
    , enabled {false}
    , powerMin {10}
    , powerMax {600}
    , turnOff {false}
    , invPmTarget {0}
    , invPmNewValues {1}
    , invPmGetPower {0}
    , ivBatEnabled {false}
    , ivBatId {0}

    , action {ZeroExport_Cfg_Inverter_Action::doNone} // , actionTimer {0}
                                                      // , actionTimestamp {0}
    , power {0}
    , MaxPower {0}
    , limit {0}
    , limitProzent {0}
    , limitNew {0}
    , waitAck {0}
    , countTurnOnOff {0}

    , dcVoltage {0}

    , temperature {0}
    , temperatureMax {70}
    , powerMaxTemperatureProzent {100}
    , powerMaxTemperature {0} {}

uint8_t ZeroExport_Cfg_Inverter::getId() { return this->id; }

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
