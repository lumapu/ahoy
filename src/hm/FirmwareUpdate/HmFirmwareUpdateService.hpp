//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)

#include "HmFirmwareUpdater.hpp"
#include "../HmSystem.hpp"
#include "../../appInterface.h"
#include <esp_partition.h>

namespace AhoyLib::HmFirmware {

class Service {
    public:
        enum class State : uint8_t {
            Idle,
            PreflightOk,
            WaitingForExclusiveRadio,
            WaitingForBootChannelAck,
            SendingRow,
            WaitingForAck,
            Completed,
            Aborted,
            RecoveryRequired,
            Error
        };

        enum class Error : uint8_t {
            None,
            Busy,
            FirmwareBufferMissing,
            UnsupportedGeneration,
            WrongRadio,
            InvalidHex,
            HexChecksum,
            HexRecordType,
            HexRecordInvalid,
            HexEofMissing,
            HexAfterEof,
            HexNoData,
            FirmwareTooLarge,
            FirmwareIdentityMissing,
            FirmwareSerialUnsupported,
            FirmwareTargetMismatch,
            RadioUnavailable,
            SendFailed,
            AckTimeout,
            AckMismatch,
            RetryLimit,
            ExclusiveRadioTimeout,
            BootChannelChangeFailed,
            BootChannelChangeTimeout,
            InterruptedPreviousUpdate,
            RecoveryMarkerFailed
        };

        Service(IApp* app, HmSystem* system);

        bool preflight(uint8_t inverterId, const esp_partition_t* firmwarePartition, size_t firmwareSize);
        bool preflight(uint8_t inverterId, const uint8_t* firmwareBuffer, size_t firmwareSize);
        bool start(uint8_t inverterId, const esp_partition_t* firmwarePartition, size_t firmwareSize);
        bool start(uint8_t inverterId, const uint8_t* firmwareBuffer, size_t firmwareSize);
        void abort();
        bool clearRecovery();
        void invalidatePreflight();
        void loop();

        bool active() const;
        bool recoveryPending() const { return State::RecoveryRequired == mState; }
        State state() const { return mState; }
        Error error() const { return mError; }
        uint8_t inverterId() const { return mInverterId; }
        uint8_t progressPercent() const;
        uint32_t bytesDone() const { return mBytesDone; }
        uint32_t bytesTotal() const { return mBytesTotal; }
        uint32_t rowsCompleted() const { return mRowsCompleted; }
        uint8_t rowAttempt() const { return mUpdater.attempt(); }
        uint32_t durationSec() const { return mFirmwareDurationSec; }
        bool preflightOk() const { return mPreflightOk; }
        uint32_t preflightRecords() const { return mPreflightRecords; }
        uint32_t preflightDataBytes() const { return mPreflightDataBytes; }
        uint32_t preflightFirstAddress() const { return mPreflightFirstAddress; }
        uint32_t preflightLastAddress() const { return mPreflightLastAddress; }
        uint32_t preflightErrorLine() const { return mPreflightErrorLine; }

        static constexpr uint32_t MaxFirmwareFileSize = 2UL * 1024UL * 1024UL;
        static const char* stateName(State state);
        static const char* errorName(Error error);

    private:
        bool validateTarget(uint8_t inverterId);
        bool attachAndPreflight(uint8_t inverterId, const esp_partition_t* firmwarePartition,
                                const uint8_t* firmwareBuffer, size_t firmwareSize, bool keepAttached);
        bool beginAttachedUpdate();
        bool readNextLine(String& line);
        bool runPreflight();
        bool validateFirmwareIdentity(const DecodedRow& row);
        void resetPreflightInfo();
        void detectInterruptedUpdate();
        bool writeActiveMarker();
        void removeActiveMarker();
        bool prepareNextRow();
        void sendNextPacket();
        bool startCmtBootChannelChange();
        void checkCmtBootChannelAck();
        bool frameMatchesInverter(const packet_t& p) const;
        void checkAck();
        void retryOrFail(Error timeoutError);
        void finish(State state, Error error = Error::None);

        static constexpr const char* ActiveMarkerPath         = "/iv_fwupdate.active";
        static constexpr uint32_t ExclusiveRadioWaitTimeoutMs = 15000UL;

        IApp* mApp;
        HmSystem* mSystem;
        Inverter* mInverter;
        std::shared_ptr<Radio> mRadio;
        const esp_partition_t* mFirmwarePartition;
        const uint8_t* mFirmwareBuffer;
        size_t mFirmwareSize;
        size_t mFirmwarePos;
        String mLineBuffer;
        Updater mUpdater;
        State mState;
        Error mError;
        uint8_t mInverterId;
        size_t mPacketIndex;
        std::vector<size_t> mCmtRetryPacketOrder;
        uint32_t mBytesDone;
        uint32_t mBytesTotal;
        uint32_t mRowsCompleted;
        bool mPreflightOk;
        uint32_t mPreflightRecords;
        uint32_t mPreflightDataBytes;
        uint32_t mPreflightFirstAddress;
        uint32_t mPreflightLastAddress;
        uint32_t mPreflightErrorLine;
        bool mFirmwareIdentitySeen;
        bool mRecoveryChecked;
        bool mMarkerOwned;
        uint32_t mStateSinceMs;
        uint32_t mPacketSentMs;
        uint32_t mFirmwareStartMs;
        uint32_t mFirmwareDurationSec;
        bool mNrfBootstrapWait;
        bool mLoaderRecovery;
        bool mRecoveryFromMarker;
        uint8_t mRecoveryMarkerInverterId;
        uint64_t mRecoveryMarkerSerial;
        bool mRecoveryMarkerHasSerial;
        uint32_t mNrfBootstrapWaitMs;
        uint8_t mCmtWorkingChannel;
        uint8_t mCmtBootChannel;
        uint32_t mCmtChannelChangeMs;
        bool mCmtLocalOnBoot;
};

} // namespace AhoyLib::HmFirmware

#endif /* ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL */
