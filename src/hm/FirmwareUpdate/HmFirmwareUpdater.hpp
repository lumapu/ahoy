//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)

#include "HmFirmwareProtocol.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace AhoyLib::HmFirmware {

class Updater {
    public:
        enum class State : uint8_t { Idle, Ready, RowPrepared, WaitingForRowAck, Completed, Aborted, Error };

        enum class Error : uint8_t {
            None,
            InvalidHex,
            EmptyRow,
            PacketBuildFailed,
            UnexpectedState,
            AckMismatch,
            RetryLimit
        };

        static constexpr uint8_t MaxRowAttempts = 50;

        void reset();
        void abort();

        bool prepareRow(const char* ascii, size_t asciiLength);
        bool prepareRow(const std::string& ascii);

        const std::vector<Packet>& packets() const { return mPackets; }
        const DecodedRow& row() const { return mRow; }

        void markPacketsSent();
        void acceptRowWithoutAck();
        bool handleAck(uint8_t responseCommand, const uint8_t* payload, size_t payloadLength);
        bool retryRow();

        State state() const { return mState; }
        Error error() const { return mError; }
        uint8_t attempt() const { return mAttempt; }
        bool isEofRow() const { return RowResult::Eof == mRow.result; }

    private:
        void fail(Error error);

        State mState = State::Idle;
        Error mError = Error::None;
        DecodedRow mRow {};
        std::vector<Packet> mPackets;
        uint8_t mAttempt = 0;
};

} // namespace AhoyLib::HmFirmware

#endif /* ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL */