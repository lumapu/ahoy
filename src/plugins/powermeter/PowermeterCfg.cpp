//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)



#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <variant>
#include <sstream>
#include <iomanip>

#include "plugins/powermeter/PowermeterCfg.hpp"



PowermeterCfg::PowermeterCfg(uint8_t id)
    : id {id}
    , pos {0}
    , generation {0}

    , enabled {false}

    , name {""}

    , properties {""}
    , values {}

    , state {Powermeter_State::NONE}
    , nextState {Powermeter_State::NONE}
    , errorState {0}

    , type {Powermeter_Type::NONE}
    , refresh {5}
    , lastRun {0}
    , wait {0}
    , nextWait{0}

    , url {""}

    , user {""}
    // , pass {""}
    // , cred {""}

    // , jsonPathPowerSum {""}
    // , jsonPathPowerL1 {""}
    // , jsonPathPowerL2 {""}
    // , jsonPathPowerL3 {""}
    // , jsonPathConsum {""}
    // , jsonPathDeliver {""}

    , powerSum {0}
    , powerL1 {0}
    , powerL2 {0}
    , powerL3 {0}
    , powerNew {0}
    , consum {0}
    , deliver {0}

    , error {0}
{
}



// std::string PowermeterCfg::getValue(const std::string& key) const {
//     std::string value = "---";

//     auto it = values.find(key);
//     if (it != values.end()) {
//         if (const float* f = std::get_if<float>(&it->second)) {
//             std::ostringstream oss;
//             oss << std::fixed << std::setprecision(2) << *f;
//             value = oss.str();
//         } else if (const std::string* s = std::get_if<std::string>(&it->second)) {
//             value = *s;
//         }
//     }

//     return value;
// }



#endif /*ENABLE_PLUGIN_POWERMETER*/
