//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)



#include "ZeroExportGroupInverter.hpp"



ZeroExportGroupInverter::ZeroExportGroupInverter(uint8_t id)
    : id {id}
    , enabled {false}
    , powerMin {10}
    , powerMax {600}
    , turnOff {false}
    , invPmTarget {0}
    , invPmNewValues {1}
    , invPmGetPower {0}

    , action {ZeroExport_Cfg_Inverter_Action::doNone}
    // , actionTimer {0}
    // , actionTimestamp {0}
    , power {0}
    , MaxPower {0}
    , limit {0}
    , limitProzent {0}
    , limitNew {0}
    , waitAck {0}

    , dcVoltage {0}
{

}



uint8_t ZeroExportGroupInverter::getId() {
    return this->id;
}



#endif /* #if defined(ENABLE_PLUGIN_ZEROEXPORT) */