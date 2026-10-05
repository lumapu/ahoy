//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace AhoyLib::HmFirmware {

constexpr uint8_t CommandDownload = 0x0E;
constexpr uint8_t AnswerDownload  = 0x8E;
constexpr size_t MaxChunkData     = 16;
constexpr size_t RowCrcSize       = 2;
constexpr size_t MaxDecodedRow    = 260;

enum class RowResult : uint8_t { Data, Eof, Skip, Error };
enum class HexError : uint8_t { None, Syntax, Length, Checksum, UnsupportedRecord, InvalidRecord };

struct DecodedRow {
        std::array<uint8_t, MaxDecodedRow> bytes {};
        size_t length      = 0;
        RowResult result   = RowResult::Skip;
        uint8_t recordType = 0xff;
        uint8_t dataLength = 0;
        uint16_t address   = 0;
        HexError error     = HexError::None;
};

struct Packet {
        uint8_t packetId = 0;
        std::array<uint8_t, MaxChunkData + RowCrcSize> payload {};
        size_t payloadLength = 0;
        bool finalPacket     = false;
};

bool decodeIntelHexRow(const char* ascii, size_t asciiLength, DecodedRow& row);
bool decodeIntelHexRow(const std::string& ascii, DecodedRow& row);
const char* hexErrorName(HexError error);

bool buildRowPackets(const uint8_t* rowData, size_t rowLength, std::vector<Packet>& packets);

bool isRowAck(uint8_t responseCommand, const uint8_t* responsePayload, size_t responseLength, const uint8_t* rowData,
              size_t rowLength);

} // namespace AhoyLib::HmFirmware

#endif /*ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL*/