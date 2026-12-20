//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CASHFLOWCFG_HPP__
    #define __CASHFLOWCFG_HPP__

    #if defined(ENABLE_PLUGIN_CASHFLOW)

        // #include <cstdint>
        // #include <vector>
        #include <memory>
        // #include <functional>
        #include <atomic>

class CashflowCfg {
        //    public: /*types*/

    public:
        CashflowCfg(uint8_t id);
        CashflowCfg(const CashflowCfg&)            = delete;  // copy constructor
        CashflowCfg(CashflowCfg&&)                 = default; // move constructor
        CashflowCfg& operator=(const CashflowCfg&) = delete;  // copy assignment operator
        CashflowCfg& operator=(CashflowCfg&&)      = default; // move assignment operator
        virtual ~CashflowCfg()                     = default;

    public:
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        bool enabled;
        std::string name;
};

    #endif /*ENABLE_PLUGIN_CASHFLOW*/

#endif /*__CASHFLOWCFG_HPP__*/
