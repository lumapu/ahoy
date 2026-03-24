//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)

#ifndef __POWERMETER_TYPE_H__
#define __POWERMETER_TYPE_H__

#include <cstdint>

// if idizies are updated, keep in mind to update setup.html as well
enum class Powermeter_DataField : uint8_t {
    PowerSum = 0,
    PowerL1,
    PowerL2,
    PowerL3,
    EnergyImport,
    EnergyExport,
    All = 0xFF
};

#endif /*__POWERMETER_TYPE_H__*/

#endif /*ENABLE_PLUGIN_POWERMETER*/