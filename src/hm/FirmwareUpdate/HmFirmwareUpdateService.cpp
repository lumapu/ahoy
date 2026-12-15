//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "HmFirmwareUpdateService.hpp"

#if defined(ENABLE_IV_FIRMWARE_UPDATE)

    #include <LittleFS.h>
    #include "../../utils/DebugPrint.hpp"

namespace AhoyLib::HmFirmware {
uint8_t nrfFirmwareTxChannel();

Service::Service(IApp* app, HmSystem* system)
    : mApp {app}
    , mSystem {system}
    , mInverter {nullptr}
    , mRadio {nullptr}
    , mFirmwarePartition {nullptr}
    , mFirmwareBuffer {nullptr}
    , mFirmwareSize {0}
    , mFirmwarePos {0}
    , mLineBuffer {}
    , mUpdater {}
    , mState {State::Idle}
    , mError {Error::None}
    , mInverterId {0xff}
    , mPacketIndex {0}
    , mCmtRetryPacketOrder {}
    , mBytesDone {0}
    , mBytesTotal {0}
    , mRowsCompleted {0}
    , mPreflightOk {false}
    , mPreflightRecords {0}
    , mPreflightDataBytes {0}
    , mPreflightFirstAddress {0xffffffffUL}
    , mPreflightLastAddress {0}
    , mPreflightErrorLine {0}
    , mFirmwareIdentitySeen {false}
    , mRecoveryChecked {false}
    , mMarkerOwned {false}
    , mStateSinceMs {0}
    , mPacketSentMs {0}
    , mFirmwareStartMs {0}
    , mFirmwareDurationSec {0}
    , mNrfBootstrapWait {false}
    , mLoaderRecovery {false}
    , mRecoveryFromMarker {false}
    , mRecoveryMarkerInverterId {0xffU}
    , mRecoveryMarkerSerial {0}
    , mRecoveryMarkerHasSerial {false}
    , mNrfBootstrapWaitMs {0}
    , mCmtWorkingChannel {0xffU}
    , mCmtBootChannel {0xffU}
    , mCmtChannelChangeMs {0}
    , mCmtLocalOnBoot {false} {
    // Intel HEX lines are small, but reserving once avoids repeated String
    // reallocations while stepping through thousands of firmware rows.
    mLineBuffer.reserve(600U);
}

void Service::resetPreflightInfo() {
    mPreflightOk           = false;
    mPreflightRecords      = 0;
    mPreflightDataBytes    = 0;
    mPreflightFirstAddress = 0xffffffffUL;
    mPreflightLastAddress  = 0;
    mPreflightErrorLine    = 0;
    mFirmwareIdentitySeen  = false;
}

void Service::detectInterruptedUpdate() {
    if (mRecoveryChecked || active())
        return;

    mRecoveryChecked          = true;
    mRecoveryMarkerInverterId = 0xffU;
    mRecoveryMarkerSerial     = 0;
    mRecoveryMarkerHasSerial  = false;
    if (LittleFS.exists(ActiveMarkerPath)) {
        File marker = LittleFS.open(ActiveMarkerPath, "r");
        if (marker) {
            while (marker.available()) {
                const String line               = marker.readStringUntil('\n');
                unsigned markerIv               = 0xffU;
                unsigned long long markerSerial = 0;
                if (1 == sscanf(line.c_str(), "inverter=%u", &markerIv)) {
                    if (markerIv <= 0xffU)
                        mRecoveryMarkerInverterId = static_cast<uint8_t>(markerIv);
                } else if (1 == sscanf(line.c_str(), "serial=%llx", &markerSerial)) {
                    mRecoveryMarkerSerial    = static_cast<uint64_t>(markerSerial);
                    mRecoveryMarkerHasSerial = true;
                }
            }
            marker.close();
        }

        // The marker only says that an earlier update did not finish cleanly.
        // It is not proof that the inverter is still in the firmware loader.
        // Only the short 0B 00 08 00 loader payload may set loaderActive.
        mRecoveryFromMarker = true;
        mState              = State::RecoveryRequired;
        mError              = Error::InterruptedPreviousUpdate;
    }
}

bool Service::clearRecovery() {
    if (active())
        return false;

    if (LittleFS.exists(ActiveMarkerPath) && !LittleFS.remove(ActiveMarkerPath))
        return false;

    mMarkerOwned              = false;
    mRecoveryChecked          = true;
    mRecoveryFromMarker       = false;
    mRecoveryMarkerInverterId = 0xffU;
    mRecoveryMarkerSerial     = 0;
    mRecoveryMarkerHasSerial  = false;
    mState                    = State::Idle;
    mError                    = Error::None;
    return true;
}

void Service::invalidatePreflight() {
    if (active() || State::RecoveryRequired == mState)
        return;
    resetPreflightInfo();
    mBytesDone     = 0;
    mBytesTotal    = 0;
    mRowsCompleted = 0;
    mInverterId    = 0xff;
    mState         = State::Idle;
    mError         = Error::None;
}

bool Service::validateTarget(uint8_t inverterId) {
    mInverter = mSystem ? mSystem->findInverterById(inverterId) : nullptr;
    if (nullptr == mInverter) {
        mState = State::Error;
        mError = Error::UnsupportedGeneration;
        return false;
    }

    const auto generation = mInverter->getGeneration();
    const bool hmNrf      = generation == AhoyLib::Generation::HM && mInverter->isRadioType(Radio::Type::NRF);
    const bool hmsHmtCmt  = (generation == AhoyLib::Generation::HMS || generation == AhoyLib::Generation::HMT) &&
                           mInverter->isRadioType(Radio::Type::CMT);

    if (!hmNrf && !hmsHmtCmt) {
        mState = State::Error;
        if (generation == AhoyLib::Generation::HM || generation == AhoyLib::Generation::HMS ||
            generation == AhoyLib::Generation::HMT)
            mError = Error::WrongRadio;
        else
            mError = Error::UnsupportedGeneration;
        return false;
    }

    mRadio = mInverter->getRadio();
    if (!mRadio) {
        mState = State::Error;
        mError = Error::RadioUnavailable;
        return false;
    }

    mInverterId = inverterId;
    return true;
}

bool Service::attachAndPreflight(uint8_t inverterId, const esp_partition_t* firmwarePartition,
                                 const uint8_t* firmwareBuffer, size_t firmwareSize, bool keepAttached) {
    detectInterruptedUpdate();
    if (State::RecoveryRequired == mState) {
        Inverter* recoveryIv = mSystem ? mSystem->findInverterById(inverterId) : nullptr;
        if (nullptr == recoveryIv) {
            mError = Error::InterruptedPreviousUpdate;
            return false;
        }

        const bool markerMatchesId = (0xffU == mRecoveryMarkerInverterId) || (inverterId == mRecoveryMarkerInverterId);
        const bool markerMatchesSerial =
            !mRecoveryMarkerHasSerial || (recoveryIv->info.serial.u64 == mRecoveryMarkerSerial);
        if (markerMatchesId && markerMatchesSerial) {
            Log.warn(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate interrupted update marker matches iv=%u; loader state must be confirmed by "
                     "0B 00 08 00",
                     static_cast<unsigned>(inverterId), static_cast<unsigned>(inverterId));
        } else {
            Log.warn(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate interrupted update marker belongs to another inverter -> ignored for iv=%u",
                     static_cast<unsigned>(inverterId), static_cast<unsigned>(inverterId));
        }

        // A marker is only a hint. Do not enter plaintext recovery from the
        // marker alone; InverterProcessor must first observe 0B 00 08 00.
        mState = State::Idle;
        mError = Error::None;
    }
    if (active()) {
        mError = Error::Busy;
        return false;
    }

    mFirmwarePartition = nullptr;
    mFirmwareBuffer    = nullptr;
    mFirmwareSize      = 0;
    mFirmwarePos       = 0;
    mInverter          = nullptr;
    mRadio.reset();
    mUpdater.reset();
    resetPreflightInfo();
    mBytesDone     = 0;
    mRowsCompleted = 0;
    mPacketIndex   = 0;
    mCmtRetryPacketOrder.clear();
    mCmtWorkingChannel  = 0xffU;
    mCmtBootChannel     = 0xffU;
    mCmtChannelChangeMs = 0;
    mCmtLocalOnBoot     = false;
    mLoaderRecovery     = false;
    mError              = Error::None;

    if (!validateTarget(inverterId))
        return false;

    if (0 == firmwareSize || (nullptr == firmwarePartition && nullptr == firmwareBuffer) ||
        (nullptr != firmwarePartition && firmwareSize > firmwarePartition->size)) {
        mState    = State::Error;
        mError    = Error::FirmwareBufferMissing;
        mInverter = nullptr;
        mRadio.reset();
        return false;
    }

    // Firmware storage can either be PSRAM or the inactive APP partition.
    // The APP partition is storage only; boot selection is never changed.
    mFirmwarePartition = firmwarePartition;
    mFirmwareBuffer    = firmwareBuffer;
    mFirmwareSize      = firmwareSize;
    mFirmwarePos       = 0;
    mBytesTotal        = static_cast<uint32_t>(firmwareSize);
    if (!runPreflight()) {
        mFirmwarePartition = nullptr;
        mFirmwareBuffer    = nullptr;
        mFirmwareSize      = 0;
        mFirmwarePos       = 0;
        mInverter          = nullptr;
        mRadio.reset();
        return false;
    }

    if (keepAttached) {
        mFirmwarePos = 0;
    } else {
        mFirmwarePartition = nullptr;
        mFirmwareBuffer    = nullptr;
        mFirmwareSize      = 0;
        mFirmwarePos       = 0;
        mInverter          = nullptr;
        mRadio.reset();
        mState = State::PreflightOk;
    }
    return true;
}

bool Service::preflight(uint8_t inverterId, const esp_partition_t* firmwarePartition, size_t firmwareSize) {
    return attachAndPreflight(inverterId, firmwarePartition, nullptr, firmwareSize, false);
}

bool Service::preflight(uint8_t inverterId, const uint8_t* firmwareBuffer, size_t firmwareSize) {
    return attachAndPreflight(inverterId, nullptr, firmwareBuffer, firmwareSize, false);
}

bool Service::readNextLine(String& line) {
    // Keep the existing String capacity instead of replacing the buffer.
    line.remove(0);
    if ((nullptr == mFirmwarePartition && nullptr == mFirmwareBuffer) || mFirmwarePos >= mFirmwareSize)
        return false;

    static constexpr size_t ChunkSize = 256U;
    uint8_t chunk[ChunkSize];
    bool done = false;

    while (mFirmwarePos < mFirmwareSize && !done) {
        const size_t remaining = mFirmwareSize - mFirmwarePos;
        const size_t toRead    = remaining < ChunkSize ? remaining : ChunkSize;
        if (nullptr != mFirmwareBuffer) {
            memcpy(chunk, mFirmwareBuffer + mFirmwarePos, toRead);
        } else if (ESP_OK != esp_partition_read(mFirmwarePartition, mFirmwarePos, chunk, toRead)) {
            Log.error(DebugPrint::Function::Inverter,
                      "(#%u) FirmwareUpdate storage read failed partition=%s offset=%lu len=%u",
                      static_cast<unsigned>(mInverterId), mFirmwarePartition->label,
                      static_cast<unsigned long>(mFirmwarePos), static_cast<unsigned>(toRead));
            return false;
        }

        size_t consumed = 0;
        for (; consumed < toRead; ++consumed) {
            const uint8_t c = chunk[consumed];
            ++mFirmwarePos;
            if ('\n' == c) {
                done = true;
                ++consumed;
                break;
            }
            line += static_cast<char>(c);
        }
    }

    return true;
}

bool Service::writeActiveMarker() {
    File marker = LittleFS.open(ActiveMarkerPath, "w");
    if (!marker)
        return false;

    marker.printf("inverter=%u\n", static_cast<unsigned>(mInverterId));
    if (mInverter)
        marker.printf("serial=%012llX\n", static_cast<unsigned long long>(mInverter->info.serial.u64));
    marker.printf("bytes=%lu\n", static_cast<unsigned long>(mBytesTotal));
    marker.print("state=active\n");
    marker.close();

    mMarkerOwned     = true;
    mRecoveryChecked = true;
    return true;
}

void Service::removeActiveMarker() {
    if (!mMarkerOwned)
        return;
    if (LittleFS.exists(ActiveMarkerPath))
        LittleFS.remove(ActiveMarkerPath);
    mMarkerOwned = false;
}

bool Service::start(uint8_t inverterId, const esp_partition_t* firmwarePartition, size_t firmwareSize) {
    if (!attachAndPreflight(inverterId, firmwarePartition, nullptr, firmwareSize, true))
        return false;
    return beginAttachedUpdate();
}

bool Service::start(uint8_t inverterId, const uint8_t* firmwareBuffer, size_t firmwareSize) {
    if (!attachAndPreflight(inverterId, nullptr, firmwareBuffer, firmwareSize, true))
        return false;
    return beginAttachedUpdate();
}

bool Service::beginAttachedUpdate() {
    if (!writeActiveMarker()) {
        mFirmwarePartition = nullptr;
        mFirmwareBuffer    = nullptr;
        mFirmwareSize      = 0;
        mFirmwarePos       = 0;
        mInverter          = nullptr;
        mRadio.reset();
        mState = State::Error;
        mError = Error::RecoveryMarkerFailed;
        return false;
    }

    mFirmwareStartMs     = millis();
    mFirmwareDurationSec = 0;

    // Recovery is allowed only after the inverter itself confirmed the loader
    // with the short 0B 00 08 00 status payload. A LittleFS marker alone is
    // never sufficient evidence.
    mLoaderRecovery = mInverter && mInverter->isFirmwareLoaderActive();
    if (mInverter)
        mInverter->encryption.setFirmwarePlaintext(mLoaderRecovery);

    if (mLoaderRecovery) {
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate recovery: loader already active iv=%u -> plaintext bootstrap",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned>(mInverterId));
    }

    Log.info(DebugPrint::Function::Inverter,
             "(#%u) FirmwareUpdate start iv=%u serial=%012llX radio=%d bytes=%lu storage=%s",
             static_cast<unsigned>(mInverterId), static_cast<unsigned>(mInverterId), mInverter->info.serial.u64,
             static_cast<int>(mRadio->getRadioType()), static_cast<unsigned long>(mBytesTotal),
             nullptr != mFirmwareBuffer ? "psram" : "inactive_app");

    mState        = State::WaitingForExclusiveRadio;
    mStateSinceMs = millis();
    mError        = Error::None;

    mApp->setInverterFirmwareUpdateActive(true);
    return true;
}

void Service::abort() {
    if (!active())
        return;
    mUpdater.abort();
    finish(State::Aborted);
}

bool Service::active() const {
    return State::WaitingForExclusiveRadio == mState || State::WaitingForBootChannelAck == mState ||
           State::SendingRow == mState || State::WaitingForAck == mState;
}

uint8_t Service::progressPercent() const {
    if (State::Completed == mState)
        return 100;
    if (0 == mBytesTotal)
        return 0;
    const uint32_t pct = (mBytesDone * 100UL) / mBytesTotal;
    return static_cast<uint8_t>(pct > 99 ? 99 : pct);
}

void Service::loop() {
    detectInterruptedUpdate();

    if (State::RecoveryRequired == mState) {
        // The marker only identifies a possibly interrupted update. Recovery
        // is confirmed exclusively by the 0B 00 08 00 loader payload, which
        // InverterProcessor records as firmwareLoaderActive.
        Inverter* recoveryIv = nullptr;
        if (mSystem && (0xffU != mRecoveryMarkerInverterId))
            recoveryIv = mSystem->findInverterById(mRecoveryMarkerInverterId);

        const bool serialMatches =
            recoveryIv && (!mRecoveryMarkerHasSerial || recoveryIv->info.serial.u64 == mRecoveryMarkerSerial);
        if (serialMatches && recoveryIv->isFirmwareLoaderActive()) {
            Log.warn(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate interrupted update marker confirmed by loader payload iv=%u (0B 00 08 00)",
                     static_cast<unsigned>(mRecoveryMarkerInverterId),
                     static_cast<unsigned>(mRecoveryMarkerInverterId));
        } else {
            Log.warn(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate interrupted update marker found, but loader payload not confirmed",
                     static_cast<unsigned>(mRecoveryMarkerInverterId));
        }

        mState = State::Idle;
        mError = Error::None;
    }

    switch (mState) {
        case State::WaitingForExclusiveRadio:
            if (!mApp->isInverterCommunicationPaused()) {
                if (static_cast<uint32_t>(millis() - mStateSinceMs) >= ExclusiveRadioWaitTimeoutMs)
                    finish(State::Error, Error::ExclusiveRadioTimeout);
                return;
            }
            Log.info(DebugPrint::Function::Inverter, "(#%u) FirmwareUpdate exclusive radio acquired iv=%u",
                     static_cast<unsigned>(mInverterId), static_cast<unsigned>(mInverterId));
            mRadio->takeReceivedFrames();

            if ((Radio::Type::CMT == mRadio->getRadioType()) &&
                (mInverter->getCmtFrequencyIndex() != mRadio->firmwareBootChannel())) {
                if (!startCmtBootChannelChange())
                    return;
                break;
            }

            if (!prepareNextRow())
                return;
            sendNextPacket();
            break;

        case State::WaitingForBootChannelAck:
            checkCmtBootChannelAck();
            break;

        case State::SendingRow:
            if (Radio::Type::CMT == mRadio->getRadioType()) {
                if (!mRadio->firmwareTxReady())
                    return;
                if (static_cast<uint32_t>(millis() - mPacketSentMs) < 40UL)
                    return;
            } else {
                if (static_cast<uint32_t>(millis() - mPacketSentMs) < 10UL)
                    return;
            }
            sendNextPacket();
            break;

        case State::WaitingForAck:
            checkAck();
            break;

        default:
            break;
    }
}

bool Service::frameMatchesInverter(const packet_t& p) const {
    if ((nullptr == mInverter) || (p.len < 5U))
        return false;

    uint8_t expected[4];
    CP_U32_BigEndian(expected, mInverter->info.radioId.u64 >> 8);
    for (uint8_t i = 0; i < 4U; ++i) {
        if (p.packet[1U + i] != expected[i])
            return false;
    }
    return true;
}

bool Service::startCmtBootChannelChange() {
    mCmtWorkingChannel = mInverter->getCmtFrequencyIndex();
    mCmtBootChannel    = mRadio->firmwareBootChannel();
    if (0xffU == mCmtBootChannel) {
        finish(State::Error, Error::BootChannelChangeFailed);
        return false;
    }

    Log.info(DebugPrint::Function::Inverter,
             "(#%u) FirmwareUpdate CMT pre-bootstrap ChannelChange fromCh=%u toBootCh=%u",
             static_cast<unsigned>(mInverterId), static_cast<unsigned>(mCmtWorkingChannel),
             static_cast<unsigned>(mCmtBootChannel));

    if (!mRadio->switchFrequencyCh(mInverter, mCmtWorkingChannel, mCmtBootChannel)) {
        finish(State::Error, Error::BootChannelChangeFailed);
        return false;
    }

    mCmtChannelChangeMs = millis();
    mCmtLocalOnBoot     = false;
    mState              = State::WaitingForBootChannelAck;
    return true;
}

void Service::checkCmtBootChannelAck() {
    if (!mCmtLocalOnBoot) {
        if (!mRadio->firmwareTxReady())
            return;

        mRadio->switchChannel(mCmtBootChannel, true);
        mCmtLocalOnBoot = true;
    }

    auto frames = mRadio->takeReceivedFrames();
    while (!frames.empty()) {
        const packet_t& p = frames.front();
        if ((p.len > 0U) && (p.packet[0] == 0xD6U) && frameMatchesInverter(p)) {
            Log.info(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate CMT pre-bootstrap ChannelChange ACK ch=%u dt=%lums",
                     static_cast<unsigned>(mInverterId), static_cast<unsigned>(p.ch),
                     static_cast<unsigned long>(millis() - mCmtChannelChangeMs));

            mRadio->takeReceivedFrames();
            if (!prepareNextRow())
                return;
            sendNextPacket();
            return;
        }

        if (p.len > 0U) {
            Log.debug(DebugPrint::Function::Inverter,
                      "(#%u) FirmwareUpdate CMT pre-bootstrap ignored cmd=%02X ch=%u len=%u",
                      static_cast<unsigned>(mInverterId), static_cast<unsigned>(p.packet[0]),
                      static_cast<unsigned>(p.ch), static_cast<unsigned>(p.len));
        }
        frames.pop();
    }

    static constexpr uint32_t ChannelChangeAckTimeoutMs = 500UL;
    if (static_cast<uint32_t>(millis() - mCmtChannelChangeMs) >= ChannelChangeAckTimeoutMs) {
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate CMT pre-bootstrap ChannelChange timeout fromCh=%u toBootCh=%u",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned>(mCmtWorkingChannel),
                 static_cast<unsigned>(mCmtBootChannel));
        finish(State::Error, Error::BootChannelChangeTimeout);
    }
}

bool Service::validateFirmwareIdentity(const DecodedRow& row) {
    if (row.recordType != 0x11 || row.address != 0 || row.dataLength < 6)
        return true;

    mFirmwareIdentitySeen    = true;
    const uint8_t phase      = (row.bytes[5] >> 4) & 0x0f;
    const uint8_t input      = row.bytes[5] & 0x0f;
    const uint8_t dsp        = (row.bytes[6] >> 4) & 0x0f;
    const uint8_t mib        = row.bytes[7] & 0x0f;
    const uint16_t fwVersion = (static_cast<uint16_t>(row.bytes[8]) << 8) | row.bytes[9];
    const uint16_t prefix    = static_cast<uint16_t>((mInverter->info.serial.u64 >> 32) & 0xffffULL);

    struct Expected {
            uint16_t prefix;
            uint8_t phase;
            uint8_t input;
            uint8_t dsp;
            uint8_t mib;
    };
    static constexpr Expected supported[] = {
        {0x1121, 1, 0, 0, 0}, {0x1141, 1, 1, 0, 0}, {0x1161, 1, 2, 0, 0}, {0x1124, 1, 0, 0, 0}, {0x1125, 1, 0, 0, 1},
        {0x1400, 1, 0, 0, 1}, {0x1143, 1, 1, 1, 1}, {0x1144, 1, 1, 1, 1}, {0x1410, 1, 1, 1, 1}, {0x1164, 1, 2, 1, 0},
        {0x1165, 1, 2, 2, 0}, {0x1166, 1, 2, 1, 1}, {0x1620, 1, 2, 3, 1}, {0x1162, 4, 2, 0, 0}, {0x1361, 3, 5, 0, 0},
        {0x1362, 3, 6, 0, 0}, {0x1382, 3, 3, 0, 0}};

    const Expected* expected = nullptr;
    for (const auto& item : supported) {
        if (item.prefix == prefix) {
            expected = &item;
            break;
        }
    }
    if (nullptr == expected) {
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate preflight: serial prefix %04X is not in firmware allow-list",
                 static_cast<unsigned>(mInverterId), prefix);
        mError = Error::FirmwareSerialUnsupported;
        return false;
    }

    Log.info(DebugPrint::Function::Inverter,
             "(#%u) FirmwareUpdate preflight: IV prefix=%04X identity phase=%u input=%u dsp=%u mib=%u version=%04X",
             static_cast<unsigned>(mInverterId), prefix, phase, input, dsp, mib, fwVersion);

    if (phase != expected->phase || input != expected->input || dsp != expected->dsp || mib != expected->mib) {
        Log.error(DebugPrint::Function::Inverter,
                  "(#%u) FirmwareUpdate target mismatch: expected %u/%u/%u/%u, image %u/%u/%u/%u",
                  static_cast<unsigned>(mInverterId), expected->phase, expected->input, expected->dsp, expected->mib,
                  phase, input, dsp, mib);
        mError = Error::FirmwareTargetMismatch;
        return false;
    }
    return true;
}

bool Service::runPreflight() {
    if (0 == mBytesTotal) {
        mState = State::Error;
        mError = Error::InvalidHex;
        return false;
    }
    if (mBytesTotal > MaxFirmwareFileSize) {
        mState = State::Error;
        mError = Error::FirmwareTooLarge;
        return false;
    }

    bool sawEof           = false;
    bool sawData          = false;
    uint32_t lineNo       = 0;
    uint32_t upperAddress = 0;

    String line;
    while (readNextLine(line)) {
        ++lineNo;

        DecodedRow row;
        if (!decodeIntelHexRow(line.c_str(), line.length(), row)) {
            mPreflightErrorLine = lineNo;
            switch (row.error) {
                case HexError::Checksum:
                    mError = Error::HexChecksum;
                    break;
                case HexError::UnsupportedRecord:
                    mError = Error::HexRecordType;
                    break;
                case HexError::InvalidRecord:
                    mError = Error::HexRecordInvalid;
                    break;
                default:
                    mError = Error::InvalidHex;
                    break;
            }
            mState = State::Error;
            return false;
        }
        if (RowResult::Skip == row.result)
            continue;
        if (sawEof) {
            mPreflightErrorLine = lineNo;
            mState              = State::Error;
            mError              = Error::HexAfterEof;
            return false;
        }

        ++mPreflightRecords;
        if (!validateFirmwareIdentity(row)) {
            mPreflightErrorLine = lineNo;
            mState              = State::Error;
            return false;
        }
        switch (row.recordType) {
            case 0x00: {
                sawData = sawData || row.dataLength > 0;
                mPreflightDataBytes += row.dataLength;
                if (row.dataLength > 0) {
                    const uint32_t first = upperAddress + row.address;
                    const uint32_t last  = first + row.dataLength - 1U;
                    if (first < mPreflightFirstAddress)
                        mPreflightFirstAddress = first;
                    if (last > mPreflightLastAddress)
                        mPreflightLastAddress = last;
                }
                break;
            }
            case 0x01:
                sawEof = true;
                break;
            case 0x02:
                upperAddress = static_cast<uint32_t>((static_cast<uint16_t>(row.bytes[4]) << 8) | row.bytes[5]) << 4;
                break;
            case 0x04:
                upperAddress = static_cast<uint32_t>((static_cast<uint16_t>(row.bytes[4]) << 8) | row.bytes[5]) << 16;
                break;
            default:
                break;
        }
    }

    if (!sawEof) {
        mPreflightErrorLine = lineNo;
        mState              = State::Error;
        mError              = Error::HexEofMissing;
        return false;
    }
    if (!sawData || 0 == mPreflightDataBytes) {
        mState = State::Error;
        mError = Error::HexNoData;
        return false;
    }
    if (!mFirmwareIdentitySeen) {
        mState = State::Error;
        mError = Error::FirmwareIdentityMissing;
        return false;
    }

    mPreflightOk = true;
    mError       = Error::None;
    return true;
}

bool Service::prepareNextRow() {
    while (readNextLine(mLineBuffer)) {
        mBytesDone = static_cast<uint32_t>(mFirmwarePos);

        if (!mUpdater.prepareRow(mLineBuffer.c_str(), mLineBuffer.length())) {
            finish(State::Error, Error::InvalidHex);
            return false;
        }

        if (Updater::State::RowPrepared == mUpdater.state()) {
            mPacketIndex = 0;
            mCmtRetryPacketOrder.clear();
            mState = State::SendingRow;
            return true;
        }
    }

    if (Updater::State::Completed == mUpdater.state()) {
        finish(State::Completed);
    } else {
        finish(State::Error, Error::InvalidHex);
    }
    return false;
}

void Service::sendNextPacket() {
    const auto& packets         = mUpdater.packets();
    const bool customRetryOrder = !mCmtRetryPacketOrder.empty();
    const size_t sequenceLength = customRetryOrder ? mCmtRetryPacketOrder.size() : packets.size();
    if (mPacketIndex >= sequenceLength) {
        finish(State::Error, Error::SendFailed);
        return;
    }

    const size_t packetIndex = customRetryOrder ? mCmtRetryPacketOrder[mPacketIndex] : mPacketIndex;
    if (packetIndex >= packets.size()) {
        finish(State::Error, Error::SendFailed);
        return;
    }
    const Packet& packet = packets[packetIndex];

    const uint8_t recordType = mUpdater.row().recordType;
    const bool importantTx =
        (mUpdater.attempt() > 1U) || (recordType == 0x10U) || (recordType == 0x11U) || (recordType == 0x01U);
    if (importantTx) {
        if (Radio::Type::CMT == mRadio->getRadioType()) {
            // Firmware packets use the CMT boot channel; TX has no RSSI.
            String txInfo       = mRadio->describeRxChannel(mRadio->firmwareBootChannel(), 0);
            const int separator = txInfo.indexOf(" | ");
            if (separator >= 0)
                txInfo.remove(separator);
            Log.info(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate TX %s | row=%lu try=%u pkt=%02X len=%u final=%u",
                     static_cast<unsigned>(mInverterId), txInfo.c_str(), static_cast<unsigned long>(mRowsCompleted + 1),
                     static_cast<unsigned>(mUpdater.attempt()), packet.packetId,
                     static_cast<unsigned>(packet.payloadLength), packet.finalPacket ? 1U : 0U);
        }
    }

    if (!mRadio->sendFirmware(mInverter, packet.packetId, packet.payload.data(),
                              static_cast<uint8_t>(packet.payloadLength))) {
        finish(State::Error, Error::SendFailed);
        return;
    }

    if (importantTx && (Radio::Type::NRF == mRadio->getRadioType())) {
        Log.info(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate TX CH=%u | row=%lu try=%u pkt=%02X len=%u final=%u",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned>(nrfFirmwareTxChannel()),
                 static_cast<unsigned long>(mRowsCompleted + 1), static_cast<unsigned>(mUpdater.attempt()),
                 packet.packetId, static_cast<unsigned>(packet.payloadLength), packet.finalPacket ? 1U : 0U);
    }

    mPacketSentMs = millis();
    ++mPacketIndex;
    if (packet.finalPacket) {
        mUpdater.markPacketsSent();

        // A normal plaintext start must use the same loader-entry handshake as
        // the encrypted path. Only a confirmed loader-recovery session may
        // skip the 0x11 protocol ACK.
        if ((mUpdater.row().recordType == 0x11) && (Radio::Type::NRF == mRadio->getRadioType()) && mLoaderRecovery) {
            mUpdater.acceptRowWithoutAck();
            ++mRowsCompleted;
            if (!prepareNextRow())
                return;
            sendNextPacket();
            return;
        }

        if ((mUpdater.row().recordType == 0x10) && (Radio::Type::NRF == mRadio->getRadioType()) &&
            (!mInverter->encryptionEnabled || mLoaderRecovery || mInverter->encryption.isFirmwarePlaintext()) &&
            mRadio->firmwareLastTxAcked()) {
            if (!mRadio->startFirmwareBootstrapRx()) {
                finish(State::Error, Error::RadioUnavailable);
                return;
            }
            mNrfBootstrapWait   = true;
            mNrfBootstrapWaitMs = millis();
            mState              = State::WaitingForAck;
            Log.info(DebugPrint::Function::Inverter,
                     "(#%u) FirmwareUpdate NRF bootstrap 0x10 hardware ACK -> wait protocol ACK",
                     static_cast<unsigned>(mInverterId));
            return;
        }

        mState = State::WaitingForAck;
    } else {
        mState = State::SendingRow;
    }
}

void Service::checkAck() {
    if (mNrfBootstrapWait) {
        static constexpr uint32_t NrfBootstrapAckTimeoutMs = 10000UL;
        const uint32_t waitMs                              = static_cast<uint32_t>(millis() - mNrfBootstrapWaitMs);
        auto frames                                        = mRadio->takeReceivedFrames();

        while (!frames.empty()) {
            const packet_t& p = frames.front();
            if (p.len >= 15U && p.packet[0] == AnswerDownload) {
                const uint8_t* payload  = &p.packet[10];
                const size_t payloadLen = p.len - 11U;
                if (payloadLen >= 4U && payload[0] == 0x02U && payload[1] == 0x00U && payload[2] == 0x00U &&
                    payload[3] == 0x10U && mUpdater.handleAck(p.packet[0], payload, payloadLen)) {
                    mNrfBootstrapWait = false;
                    ++mRowsCompleted;
                    Log.info(DebugPrint::Function::Inverter,
                             "(#%u) FirmwareUpdate RX CH=%u | row=%lu type=10 ACK-Time=%lums attempt=%u",
                             static_cast<unsigned>(mInverterId), static_cast<unsigned>(p.ch),
                             static_cast<unsigned long>(mRowsCompleted), static_cast<unsigned long>(waitMs),
                             static_cast<unsigned>(mUpdater.attempt()));
                    if (!prepareNextRow())
                        return;
                    sendNextPacket();
                    return;
                }
            }
            frames.pop();
        }

        if (waitMs < NrfBootstrapAckTimeoutMs)
            return;

        mNrfBootstrapWait = false;
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate NRF bootstrap protocol ACK timeout -> retry 0x10",
                 static_cast<unsigned>(mInverterId));
        retryOrFail(Error::AckTimeout);
        return;
    }

    auto frames = mRadio->takeReceivedFrames();
    while (!frames.empty()) {
        const packet_t& p = frames.front();
        if (p.len >= 15 && p.packet[0] == AnswerDownload) {
            const uint8_t* payload          = &p.packet[10];
            const size_t payloadLen         = p.len - 11;
            const auto& waitingRow          = mUpdater.row();
            const uint8_t waitingRecordType = waitingRow.recordType;
            const uint8_t waitingAttempt    = mUpdater.attempt();
            const uint32_t ackDtMs          = static_cast<uint32_t>(millis() - mPacketSentMs);
            const bool ackAccepted          = mUpdater.handleAck(p.packet[0], payload, payloadLen);

            if (!ackAccepted && mUpdater.attempt() >= 5U) {
                const auto& waitingRowDiag = mUpdater.row();
                const uint32_t ackDtDiagMs = static_cast<uint32_t>(millis() - mPacketSentMs);
                char diag[176];
                int pos = snprintf(diag, sizeof(diag),
                                   "(#%u) FirmwareUpdate ACK MISMATCH row=%lu attempt=%u ch=%u dt=%lums got=",
                                   static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                                   static_cast<unsigned>(mUpdater.attempt()), static_cast<unsigned>(p.ch),
                                   static_cast<unsigned long>(ackDtDiagMs));
                for (size_t i = 0; i < payloadLen && i < 4U && pos > 0 && pos < static_cast<int>(sizeof(diag)); ++i)
                    pos += snprintf(&diag[pos], sizeof(diag) - pos, "%02X ", payload[i]);
                if (pos > 0 && pos < static_cast<int>(sizeof(diag)))
                    pos += snprintf(&diag[pos], sizeof(diag) - pos, "expected=");
                for (size_t i = 0;
                     i < waitingRowDiag.length && i < 4U && pos > 0 && pos < static_cast<int>(sizeof(diag)); ++i)
                    pos += snprintf(&diag[pos], sizeof(diag) - pos, "%02X ", waitingRowDiag.bytes[i]);
                Log.warn(DebugPrint::Function::Inverter, diag);
            }

            if (ackAccepted) {
                if (waitingRecordType == 0x11U) {
                    if (mInverter->encryptionEnabled) {
                        mInverter->encryption.setFirmwarePlaintext(true);
                        Log.info(DebugPrint::Function::Inverter,
                                 "(#%u) FirmwareUpdate loader entered: 0x8E/0x11 received, firmware rows plaintext",
                                 static_cast<unsigned>(mInverterId));
                    }
                }
                ++mRowsCompleted;

                const bool logAck = (waitingRecordType == 0x11) || (waitingRecordType == 0x10) ||
                                    (waitingRecordType == 0x01) || (waitingAttempt > 1U) ||
                                    ((mRowsCompleted % 25UL) == 0UL);
                if (logAck) {
                    if (Radio::Type::CMT == mRadio->getRadioType()) {
                        const String rxInfo = mRadio->describeRxChannel(p.ch, p.rssi);
                        Log.info(DebugPrint::Function::Inverter,
                                 "(#%u) FirmwareUpdate RX %s | row=%lu type=%02X ACK-Time=%lums attempt=%u",
                                 static_cast<unsigned>(mInverterId), rxInfo.c_str(),
                                 static_cast<unsigned long>(mRowsCompleted), static_cast<unsigned>(waitingRecordType),
                                 static_cast<unsigned long>(ackDtMs), static_cast<unsigned>(waitingAttempt));
                    } else {
                        Log.info(DebugPrint::Function::Inverter,
                                 "(#%u) FirmwareUpdate RX CH=%u | row=%lu type=%02X ACK-Time=%lums attempt=%u",
                                 static_cast<unsigned>(mInverterId), static_cast<unsigned>(p.ch),
                                 static_cast<unsigned long>(mRowsCompleted), static_cast<unsigned>(waitingRecordType),
                                 static_cast<unsigned long>(ackDtMs), static_cast<unsigned>(waitingAttempt));
                    }
                }

                if ((mRowsCompleted % 25UL) == 0UL) {
                    Log.info(DebugPrint::Function::Inverter,
                             "(#%u) FirmwareUpdate progress row=%lu bytes=%lu/%lu (%u%%)",
                             static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted),
                             static_cast<unsigned long>(mBytesDone), static_cast<unsigned long>(mBytesTotal),
                             static_cast<unsigned>(progressPercent()));
                }
                if (Updater::State::Completed == mUpdater.state()) {
                    mBytesDone = mBytesTotal;
                    finish(State::Completed);
                    return;
                }
                if (!prepareNextRow())
                    return;
                sendNextPacket();
                return;
            }
        }
        if (p.len > 0 && p.packet[0] == 0xF1U) {
            if ((Radio::Type::NRF == mRadio->getRadioType()) && mInverter->encryptionEnabled &&
                !mInverter->encryption.isFirmwarePlaintext() && (mUpdater.row().recordType == 0x11U)) {
                Log.debug(DebugPrint::Function::Inverter,
                          "(#%u) FirmwareUpdate encrypted 0x11 rejected by F1 attempt=%u",
                          static_cast<unsigned>(mInverterId), static_cast<unsigned>(mUpdater.attempt()));
                retryOrFail(Error::AckMismatch);
                return;
            }

            char diag[192];
            int pos = snprintf(diag, sizeof(diag), "(#%u) FirmwareUpdate RX F1 row=%lu attempt=%u ch=%u len=%u frame=",
                               static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                               static_cast<unsigned>(mUpdater.attempt()), static_cast<unsigned>(p.ch),
                               static_cast<unsigned>(p.len));
            for (size_t i = 0; i < p.len && i < 28U && pos > 0 && pos < static_cast<int>(sizeof(diag)); ++i)
                pos += snprintf(&diag[pos], sizeof(diag) - pos, "%02X ", p.packet[i]);
            Log.debug(DebugPrint::Function::Inverter, diag);

            if (((Radio::Type::CMT == mRadio->getRadioType()) || (Radio::Type::NRF == mRadio->getRadioType())) &&
                (mUpdater.row().recordType == 0x00U) && (p.len >= 25U) &&
                (((p.packet[23] == 0x05U) && (p.packet[24] == 0x02U)) ||
                 ((p.packet[23] == 0x06U) && (p.packet[24] == 0x03U)) ||
                 ((p.packet[23] == 0x04U) && (p.packet[24] == 0xC2U)))) {
                const bool retryBoth            = (p.packet[23] == 0x04U) && (p.packet[24] == 0xC2U);
                const uint8_t requestedPacketId = (p.packet[23] == 0x05U) ? 0x02U : 0x01U;
                const auto& packets             = mUpdater.packets();
                size_t requestedIndex           = packets.size();
                size_t packet02Index            = packets.size();
                size_t finalIndex               = packets.size();
                for (size_t i = 0; i < packets.size(); ++i) {
                    if (packets[i].packetId == requestedPacketId)
                        requestedIndex = i;
                    if (packets[i].packetId == 0x02U)
                        packet02Index = i;
                    if (packets[i].finalPacket)
                        finalIndex = i;
                }

                if ((requestedIndex < packets.size()) && (!retryBoth || (packet02Index < packets.size())) &&
                    (finalIndex < packets.size()) && (requestedIndex != finalIndex) && mUpdater.retryRow()) {
                    mCmtRetryPacketOrder.clear();
                    if (retryBoth)
                        mCmtRetryPacketOrder.push_back(packet02Index);
                    mCmtRetryPacketOrder.push_back(requestedIndex);
                    mCmtRetryPacketOrder.push_back(finalIndex);
                    mPacketIndex = 0;
                    mState       = State::SendingRow;
                    if (retryBoth) {
                        Log.info(DebugPrint::Function::Inverter,
                                 "(#%u) FirmwareUpdate F1 selective retry row=%lu attempt=%u status=%02X %02X "
                                 "order=%02X,%02X,%02X",
                                 static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                                 static_cast<unsigned>(mUpdater.attempt()), static_cast<unsigned>(p.packet[23]),
                                 static_cast<unsigned>(p.packet[24]),
                                 static_cast<unsigned>(packets[packet02Index].packetId),
                                 static_cast<unsigned>(packets[requestedIndex].packetId),
                                 static_cast<unsigned>(packets[finalIndex].packetId));
                    } else {
                        Log.info(DebugPrint::Function::Inverter,
                                 "(#%u) FirmwareUpdate F1 selective retry row=%lu attempt=%u status=%02X %02X "
                                 "order=%02X,%02X",
                                 static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                                 static_cast<unsigned>(mUpdater.attempt()), static_cast<unsigned>(p.packet[23]),
                                 static_cast<unsigned>(p.packet[24]),
                                 static_cast<unsigned>(packets[requestedIndex].packetId),
                                 static_cast<unsigned>(packets[finalIndex].packetId));
                    }
                    sendNextPacket();
                    return;
                }
            }
        } else if (p.len > 0) {
            Log.debug(DebugPrint::Function::Inverter, "(#%u) FirmwareUpdate RX ignored cmd=%02X len=%u",
                      static_cast<unsigned>(mInverterId), p.packet[0], p.len);
        }
        frames.pop();
    }

    if (Radio::Type::CMT == mRadio->getRadioType()) {
        if ((mUpdater.row().recordType == 0x11U) || (mUpdater.row().recordType == 0x10U)) {
            static constexpr uint32_t CmtBootstrapRetryMs = 800UL;
            if (static_cast<uint32_t>(millis() - mPacketSentMs) >= CmtBootstrapRetryMs)
                retryOrFail(Error::AckTimeout);
            return;
        }
    }

    // Mirror the proven encrypted NRF 0x11 entry cadence for a plain-text
    // loader entry. The first attempt gets the normal ACK window; attempts
    // 2..4 are then sent in a short burst. Attempt 5 again uses the normal
    // timeout while waiting for the real 0x8E/0x11 loader acknowledgement.
    if ((Radio::Type::NRF == mRadio->getRadioType()) && (mUpdater.row().recordType == 0x11U) &&
        (!mInverter->encryptionEnabled || mInverter->encryption.isFirmwarePlaintext()) && (mUpdater.attempt() >= 2U) &&
        (mUpdater.attempt() < 5U)) {
        static constexpr uint32_t NrfPlaintextEntryRetryMs = 40UL;
        if (static_cast<uint32_t>(millis() - mPacketSentMs) >= NrfPlaintextEntryRetryMs)
            retryOrFail(Error::AckTimeout);
        return;
    }

    const uint32_t ackTimeoutMs = 350UL;
    if (static_cast<uint32_t>(millis() - mPacketSentMs) >= ackTimeoutMs)
        retryOrFail(Error::AckTimeout);
}

void Service::retryOrFail(Error timeoutError) {
    if (!mUpdater.retryRow()) {
        finish(State::Error, Updater::Error::RetryLimit == mUpdater.error() ? Error::RetryLimit : timeoutError);
        return;
    }

    const uint8_t retryAttempt = mUpdater.attempt();

    if ((retryAttempt == 5U) && (Radio::Type::NRF == mRadio->getRadioType()) && mInverter->encryptionEnabled &&
        !mInverter->encryption.isFirmwarePlaintext() && (mUpdater.row().recordType == 0x11U)) {
        mInverter->encryption.setFirmwarePlaintext(true);
        mInverter->encryption.resetSession();
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate encrypted 0x11 rejected repeatedly -> crypto session reset, retry plaintext",
                 static_cast<unsigned>(mInverterId));
    }

    if ((retryAttempt == 2U) || (retryAttempt == 5U) || (retryAttempt == 10U) || (retryAttempt == 20U) ||
        (retryAttempt == 50U) || (retryAttempt == 100U)) {
        Log.warn(DebugPrint::Function::Inverter, "(#%u) FirmwareUpdate retry row=%lu attempt=%u",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                 static_cast<unsigned>(retryAttempt));

        if (mUpdater.attempt() >= 5U) {
            const auto& waitingRowDiag = mUpdater.row();
            char diag[128];
            int pos = snprintf(diag, sizeof(diag), "(#%u) FirmwareUpdate ACK WAIT row=%lu attempt=%u expected=",
                               static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                               static_cast<unsigned>(mUpdater.attempt()));
            for (size_t i = 0; i < waitingRowDiag.length && i < 4U && pos > 0 && pos < static_cast<int>(sizeof(diag));
                 ++i)
                pos += snprintf(&diag[pos], sizeof(diag) - pos, "%02X ", waitingRowDiag.bytes[i]);
            Log.warn(DebugPrint::Function::Inverter, diag);
        }
    }

    const bool cmtRecovery = (retryAttempt == 5U) && (Radio::Type::CMT == mRadio->getRadioType()) &&
                             (mUpdater.row().recordType != 0x10U) && (mUpdater.row().recordType != 0x11U);
    if (cmtRecovery) {
        const uint8_t targetCh = mRadio->firmwareBootChannel();
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate CMT recovery ChannelChange row=%lu attempt=%u targetCh=%u",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned long>(mRowsCompleted + 1),
                 static_cast<unsigned>(retryAttempt), static_cast<unsigned>(targetCh));
        if (!mRadio->switchFrequencyFromBootCh(mInverter, targetCh)) {
            finish(State::Error, Error::SendFailed);
            return;
        }
        delay(150);
        mRadio->takeReceivedFrames();
    }

    mRadio->takeReceivedFrames();
    mCmtRetryPacketOrder.clear();

    if ((Radio::Type::CMT == mRadio->getRadioType()) && (mUpdater.row().recordType == 0x00U)) {
        const auto& packets = mUpdater.packets();
        if (!packets.empty()) {
            if (retryAttempt <= 10U) {
                // Repeat the final fragment first; retry the complete row only after that.
                mCmtRetryPacketOrder.push_back(packets.size() - 1U);
            } else {
                // Full retransmits preserve the original packet order: 01, 02, 83.
                for (size_t i = 0U; i < packets.size(); ++i)
                    mCmtRetryPacketOrder.push_back(i);
            }
        }
    }

    mPacketIndex = 0;
    mState       = State::SendingRow;
    // Let the radio loop complete the asynchronous ChannelChange TX first.
    if (cmtRecovery)
        return;
    sendNextPacket();
}

void Service::finish(State state, Error error) {
    mNrfBootstrapWait          = false;
    const bool loaderWasActive = mInverter && mInverter->isFirmwareLoaderActive();
    if (mInverter) {
        mInverter->encryption.setFirmwarePlaintext(false);
        if (State::Completed == state)
            mInverter->setFirmwareLoaderActive(false);

        if (loaderWasActive)
            mInverter->encryption.resetSession();
    }
    const uint32_t durationSec = mFirmwareStartMs ? static_cast<uint32_t>(millis() - mFirmwareStartMs) / 1000UL : 0UL;
    mFirmwareDurationSec       = durationSec;
    const uint32_t durationMin = durationSec / 60UL;
    const uint32_t durationRemSec = durationSec % 60UL;

    if (State::Completed == state) {
        Log.info(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate SUCCESS iv=%u rows=%lu bytes=%lu/%lu (100%%) duration=%lum%02lus",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned>(mInverterId),
                 static_cast<unsigned long>(mRowsCompleted), static_cast<unsigned long>(mBytesTotal),
                 static_cast<unsigned long>(mBytesTotal), static_cast<unsigned long>(durationMin),
                 static_cast<unsigned long>(durationRemSec));
    } else if (State::Error == state) {
        Log.error(DebugPrint::Function::Inverter,
                  "(#%u) FirmwareUpdate FAILED iv=%u row=%lu attempt=%u bytes=%lu/%lu error=%s duration=%lum%02lus",
                  static_cast<unsigned>(mInverterId), static_cast<unsigned>(mInverterId),
                  static_cast<unsigned long>(mRowsCompleted + 1), static_cast<unsigned>(mUpdater.attempt()),
                  static_cast<unsigned long>(mBytesDone), static_cast<unsigned long>(mBytesTotal), errorName(error),
                  static_cast<unsigned long>(durationMin), static_cast<unsigned long>(durationRemSec));
    } else if (State::Aborted == state) {
        Log.warn(DebugPrint::Function::Inverter,
                 "(#%u) FirmwareUpdate ABORTED iv=%u row=%lu bytes=%lu/%lu duration=%lum%02lus",
                 static_cast<unsigned>(mInverterId), static_cast<unsigned>(mInverterId),
                 static_cast<unsigned long>(mRowsCompleted + 1), static_cast<unsigned long>(mBytesDone),
                 static_cast<unsigned long>(mBytesTotal), static_cast<unsigned long>(durationMin),
                 static_cast<unsigned long>(durationRemSec));
    }

    if (mRadio)
        mRadio->endFirmwareUpdate();

    mFirmwarePartition = nullptr;
    mFirmwareBuffer    = nullptr;
    mFirmwareSize      = 0;
    mFirmwarePos       = 0;
    if (mApp)
        mApp->setInverterFirmwareUpdateActive(false);

    // A failed/aborted update keeps the marker as a hint because the inverter
    // may have been left in the loader. The marker itself never sets
    // loaderActive; that still requires observing 0B 00 08 00 afterwards.
    if (State::Completed == state)
        removeActiveMarker();
    else
        mRecoveryFromMarker = true;

    mState           = state;
    mError           = error;
    mPacketIndex     = 0;
    mPacketSentMs    = 0;
    mFirmwareStartMs = 0;
    mRadio.reset();
    mInverter       = nullptr;
    mLoaderRecovery = false;
    if (State::Completed == state)
        mRecoveryFromMarker = false;
}

const char* Service::stateName(State state) {
    switch (state) {
        case State::Idle:
            return "idle";
        case State::PreflightOk:
            return "preflight_ok";
        case State::WaitingForExclusiveRadio:
            return "waiting_for_radio";
        case State::WaitingForBootChannelAck:
            return "waiting_boot_channel_ack";
        case State::SendingRow:
            return "sending";
        case State::WaitingForAck:
            return "waiting_ack";
        case State::Completed:
            return "completed";
        case State::Aborted:
            return "aborted";
        case State::RecoveryRequired:
            return "recovery_required";
        case State::Error:
            return "error";
    }
    return "unknown";
}

const char* Service::errorName(Error error) {
    switch (error) {
        case Error::None:
            return "none";
        case Error::Busy:
            return "busy";
        case Error::FirmwareBufferMissing:
            return "firmware_buffer_missing";
        case Error::UnsupportedGeneration:
            return "unsupported_generation";
        case Error::WrongRadio:
            return "wrong_radio";
        case Error::InvalidHex:
            return "invalid_hex";
        case Error::HexChecksum:
            return "hex_checksum";
        case Error::HexRecordType:
            return "hex_record_type";
        case Error::HexRecordInvalid:
            return "hex_record_invalid";
        case Error::HexEofMissing:
            return "hex_eof_missing";
        case Error::HexAfterEof:
            return "hex_after_eof";
        case Error::HexNoData:
            return "hex_no_data";
        case Error::FirmwareTooLarge:
            return "firmware_too_large";
        case Error::FirmwareIdentityMissing:
            return "firmware_identity_missing";
        case Error::FirmwareSerialUnsupported:
            return "firmware_serial_unsupported";
        case Error::FirmwareTargetMismatch:
            return "firmware_target_mismatch";
        case Error::RadioUnavailable:
            return "radio_unavailable";
        case Error::SendFailed:
            return "send_failed";
        case Error::AckTimeout:
            return "ack_timeout";
        case Error::AckMismatch:
            return "ack_mismatch";
        case Error::RetryLimit:
            return "retry_limit";
        case Error::ExclusiveRadioTimeout:
            return "exclusive_radio_timeout";
        case Error::BootChannelChangeFailed:
            return "boot_channel_change_failed";
        case Error::BootChannelChangeTimeout:
            return "boot_channel_change_timeout";
        case Error::InterruptedPreviousUpdate:
            return "interrupted_previous_update";
        case Error::RecoveryMarkerFailed:
            return "recovery_marker_failed";
    }
    return "unknown";
}

} // namespace AhoyLib::HmFirmware

#endif /* ENABLE_IV_FIRMWARE_UPDATE */
