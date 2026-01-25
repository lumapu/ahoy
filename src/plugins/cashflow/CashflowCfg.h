//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CASHFLOW)

#ifndef __ENABLE_PLUGIN_CASHFLOW_CFG_HPP__
#define __ENABLE_PLUGIN_CASHFLOW_CFG_HPP__

//#include <cstdint>
//#include <vector>
#include <memory>
//#include <functional>
#include <atomic>

class CashflowCfg {
//    public: /*types*/

    public:
        CashflowCfg(uint8_t id);
        CashflowCfg(const CashflowCfg&) = delete; // copy constructor
        CashflowCfg(CashflowCfg&&) = default; // move constructor
        CashflowCfg& operator=(const CashflowCfg&) = delete; // copy assignment operator
        CashflowCfg& operator=(CashflowCfg&&) = default; // move assignment operator
        virtual ~CashflowCfg() = default;

    public:
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        bool enabled;
        std::string name;

};

#endif /*__ENABLE_PLUGIN_CASHFLOW_CFG_HPP__*/

#endif /*ENABLE_PLUGIN_CASHFLOW*/