//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PROTECTION_HPP__
    #define __PROTECTION_HPP__

    #include <array>
    #if defined(AHOY_MULTILINGUAL)
        #include <atomic>
    #endif
    #include <cstdint>

    #include "config/config.h"
    #include "utils/helper.h"
    #include "utils/Scheduler.hpp"

class Protection {
    private:                                               /* types */
        static constexpr uint32_t LogoutTimeout = 20 * 60; // in minutes

    protected:
        explicit Protection(const std::string pwd);

    public:
        Protection(const Protection& other) = delete;
        void operator=(const Protection&)   = delete;

        static Protection* getInstance(const std::string pwd);
        void tickSecond();
        void lock(bool fromWeb);
        char* unlock(const char* clientIp, bool loginFromWeb);
    #if defined(AHOY_MULTILINGUAL)
        void unlockAdminWeb(const char* clientIp);
        bool hasAdminWebSession(const char* clientIp) const;
    #endif
        void updatePassword(const std::string newPwd);

        void resetLockTimeout(void);
        bool isProtected(const char* clientIp, const char* token, bool askedFromWeb) const;

    private:
        void genToken();
        bool isIdentical(const char* clientIp, const std::array<uint8_t, 4> cmp) const;

    protected:
        static Protection* instance;

    private:
    #if defined(AHOY_MULTILINGUAL)
        std::atomic<bool> adminWebSession {false};
    #endif
        std::string pwd;
        uint16_t logoutTimeout;
        std::array<uint8_t, 4> webIp;
        std::array<uint8_t, 4> apiIp;
        std::string token;
        uint8_t idTimer;
};

#endif /*__PROTECTION_HPP__*/
