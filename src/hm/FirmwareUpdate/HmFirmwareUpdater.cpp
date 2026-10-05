//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)

#include "HmFirmwareUpdater.hpp"

namespace AhoyLib::HmFirmware {

void Updater::reset() {
    mState = State::Ready;
    mError = Error::None;
    mRow   = DecodedRow {};
    mPackets.clear();
    mAttempt = 0;
}

void Updater::abort() { mState = State::Aborted; }

bool Updater::prepareRow(const char* ascii, size_t asciiLength) {
    if (State::Idle == mState)
        reset();

    if (State::Ready != mState && State::Completed != mState) {
        fail(Error::UnexpectedState);
        return false;
    }

    DecodedRow decoded;
    if (!decodeIntelHexRow(ascii, asciiLength, decoded) || RowResult::Error == decoded.result) {
        fail(Error::InvalidHex);
        return false;
    }

    if (RowResult::Skip == decoded.result)
        return true;

    if (0 == decoded.length) {
        fail(Error::EmptyRow);
        return false;
    }

    // Reuse the packet vector capacity from the previous row to avoid
    // heap allocation churn in the hot firmware-update path.
    if (!buildRowPackets(decoded.bytes.data(), decoded.length, mPackets)) {
        fail(Error::PacketBuildFailed);
        return false;
    }

    mRow     = decoded;
    mAttempt = 1;
    mError   = Error::None;
    mState   = State::RowPrepared;
    return true;
}

bool Updater::prepareRow(const std::string& ascii) { return prepareRow(ascii.data(), ascii.size()); }

void Updater::markPacketsSent() {
    if (State::RowPrepared != mState) {
        fail(Error::UnexpectedState);
        return;
    }
    mState = State::WaitingForRowAck;
}

void Updater::acceptRowWithoutAck() {
    if (State::WaitingForRowAck != mState) {
        fail(Error::UnexpectedState);
        return;
    }
    mError = Error::None;
    mState = isEofRow() ? State::Completed : State::Ready;
}

bool Updater::handleAck(uint8_t responseCommand, const uint8_t* payload, size_t payloadLength) {
    if (State::WaitingForRowAck != mState) {
        fail(Error::UnexpectedState);
        return false;
    }

    if (!isRowAck(responseCommand, payload, payloadLength, mRow.bytes.data(), mRow.length)) {
        mError = Error::AckMismatch;
        return false;
    }

    mError = Error::None;
    mState = isEofRow() ? State::Completed : State::Ready;
    return true;
}

bool Updater::retryRow() {
    if (State::WaitingForRowAck != mState && Error::AckMismatch != mError) {
        fail(Error::UnexpectedState);
        return false;
    }

    if (mAttempt >= MaxRowAttempts) {
        fail(Error::RetryLimit);
        return false;
    }

    ++mAttempt;
    mError = Error::None;
    mState = State::RowPrepared;
    return true;
}

void Updater::fail(Error error) {
    mError = error;
    mState = State::Error;
}

} // namespace AhoyLib::HmFirmware

#endif /* #if ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL */