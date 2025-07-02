//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PROTECTION_H__
#define __PROTECTION_H__
#pragma once

#include <array>
#include <cstdint>

#include "../config/config.h"
#include "../utils/helper.h"
#include "../utils/Scheduler.hpp"

class Protection {
    protected:
        explicit Protection(const std::string pwd);

    public:
        Protection(const Protection &other) = delete;
        void operator=(const Protection &) = delete;

        static Protection* getInstance(const std::string pwd);
        void tickSecond() ;
        void lock(bool fromWeb);
        char *unlock(const char *clientIp, bool loginFromWeb);
        void updatePassword(const std::string newPwd);

        void resetLockTimeout(void);
        bool isProtected(const char *clientIp, const char *token, bool askedFromWeb) const;

    private:
        void genToken();
        bool isIdentical(const char *clientIp, const std::array<uint8_t, 4> cmp) const;

    protected:
        static Protection *instance;

    private:
        std::string pwd;
        uint16_t logoutTimeout;
        std::array<uint8_t, 4> webIp;
        std::array<uint8_t, 4> apiIp;
        std::string token;
};

#endif /*__PROTECTION_H__*/
