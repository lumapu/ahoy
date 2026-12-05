//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <string>
#include <utility>

#include "hm/common/AhoyTypes.hpp"
#include "hm/HmPacket.hpp"
#include "hm/HmEncryption.hpp"

class Inverter {
public:
    enum class InverterStatus : uint8_t;

    union SerialUnion {
        uint64_t u64 = 0;
        uint8_t b[8];
    };

    struct Info {
        uint16_t firmwareVersion = 0;
        uint16_t powerCapacity = 0;
        AhoyLib::Generation generation = AhoyLib::Generation::HM;
        SerialUnion serial{};
        SerialUnion radioId{};
    } info;

    struct MultiFrame {
        bool active = false;
        HmPacketId pid = HmPacketId::Undefined;
        bool elapsed = false;
        bool isElapsed() const { return elapsed; }
    } multiFrame;

    struct Heuristics {
        uint8_t txChannelId = 0;
        uint8_t getRfTxChannelId() const { return txChannelId; }
    } heuristics;

    HmPacket::Encryption encryption{};

    bool enable = true;
    std::string name;
    std::pair<uint16_t, uint16_t> powerLimitSetPoint{};
    bool available = true;
    bool producing = true;
    uint32_t mAckCount = 0;
    uint32_t mDtuTxCnt = 0;
    uint8_t powerLevel = 0;
    bool singleFragmentMissing = false;
    uint32_t fragmentCount = 0;
    uint32_t sendCallCount = 0;
    HmPacketId lastSentPid = HmPacketId::Undefined;

    bool checkAvailable() const { return available; }
    bool checkProducing() const { return producing; }

    explicit Inverter(uint8_t index = 0) : mIndex(index) {}

    void setIndex(uint8_t index) { mIndex = index; }
    uint8_t getIndex() const { return mIndex; }

    uint8_t getPowerLevel() const { return powerLevel; }
    void registerFragment() { ++fragmentCount; }
    bool hasSingleFragmentMissingRequest() const { return singleFragmentMissing; }
    void send(HmPacketId pid, uint8_t subCmd) {
        (void)subCmd;
        lastSentPid = pid;
        ++sendCallCount;
    }

private:
    uint8_t mIndex;
};
