//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "web/Protection.h"

Protection* Protection::instance = nullptr;

Protection::Protection(const std::string pwd)
    : pwd(pwd)
    , logoutTimeout(0)
    , webIp {0, 0, 0, 0}
    , apiIp {0, 0, 0, 0}
    , token {}
    , idTimer {Scheduler::InvalidTimerId} {
    this->idTimer = Timer.everySec([this]() { tickSecond(); }, "Protection");
}

Protection* Protection::getInstance(const std::string pwd) {
    if (nullptr == instance)
        instance = new Protection(pwd);

    return instance;
}

void Protection::tickSecond() { // auto logout
    if (0 != this->logoutTimeout) {
        if (0 == --this->logoutTimeout) {
            if (this->pwd.length() > 0) // only lock if a password is set
                lock(false);
        }
    }
}

void Protection::lock(bool fromWeb) {
#if defined(AHOY_MULTILINGUAL)
    this->adminWebSession = false;
#endif
    this->webIp.fill(0);
    if (fromWeb)
        return;

    this->apiIp.fill(0);
    this->token.clear();
    this->token.resize(16);
}

char* Protection::unlock(const char* clientIp, bool loginFromWeb) {
    this->logoutTimeout = LogoutTimeout;

    if (loginFromWeb) {
#if defined(AHOY_MULTILINGUAL)
        this->adminWebSession = false;
#endif
        ah::ip2Arr(static_cast<uint8_t*>(this->webIp.data()), clientIp);
    } else {
        ah::ip2Arr(static_cast<uint8_t*>(this->apiIp.data()), clientIp);
        genToken();
    }

    return reinterpret_cast<char*>(this->token.data());
}
#if defined(AHOY_MULTILINGUAL)
void Protection::unlockAdminWeb(const char* clientIp) {
    unlock(clientIp, true);
    this->adminWebSession = !this->pwd.empty();
}

bool Protection::hasAdminWebSession(const char* clientIp) const {
    return this->adminWebSession && !isProtected(clientIp, nullptr, true);
}
#endif

void Protection::updatePassword(const std::string newPwd) {
#if defined(AHOY_MULTILINGUAL)
    if (this->pwd != newPwd)
        this->adminWebSession = false;
#endif
    this->pwd = newPwd;
    if (newPwd.length() == 0) {
        // no password set, reset lock
        this->logoutTimeout = 0;
        this->lock(false); // clears everything
    }
}

void Protection::resetLockTimeout(void) {
    if (0 != this->logoutTimeout)
        this->logoutTimeout = LogoutTimeout;
}

bool Protection::isProtected(const char* clientIp, const char* token, bool askedFromWeb) const {
    if (this->pwd.length() == 0) // no password set
        return false;

    if (askedFromWeb)
        return !isIdentical(clientIp, this->webIp);

    if (nullptr == token)
        return true;

    if ('*' == token[0]) // call from WebUI
        return !isIdentical(clientIp, this->webIp);

    if (isIdentical(clientIp, this->apiIp))
        return (0 != this->token.compare(token));

    return true;
}

void Protection::genToken() {
    this->token.clear();
    this->token.resize(16);

    for (uint8_t i = 0; i < 16; i++) {
        char c = random(1, 35);
        // convert to ascii number 1-9 (zero isn't allowed) or upper
        // case character A-Z
        c += (c < 10) ? 0x30 : 0x37;
        this->token[i] = c;
    }
}

bool Protection::isIdentical(const char* clientIp, const std::array<uint8_t, 4> cmp) const {
    std::array<uint8_t, 4> ip;
    ah::ip2Arr(static_cast<uint8_t*>(ip.data()), clientIp);
    for (uint8_t i = 0; i < 4; i++) {
        if (cmp[i] != ip[i])
            return false;
    }
    return true;
}
