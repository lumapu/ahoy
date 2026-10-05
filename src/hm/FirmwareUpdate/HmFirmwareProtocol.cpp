//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)

#include "HmFirmwareProtocol.hpp"

#include "../../utils/Util.hpp"

#include <algorithm>
#include <cstring>

namespace AhoyLib::HmFirmware {
namespace {

int hexNibble(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F')
        return 10 + (c - 'A');
    return -1;
}

} // namespace

bool decodeIntelHexRow(const char* ascii, size_t asciiLength, DecodedRow& row) {
    row        = DecodedRow {};
    row.result = RowResult::Skip;

    if (nullptr == ascii) {
        row.result = RowResult::Error;
        row.error  = HexError::Syntax;
        return false;
    }

    while (asciiLength > 0) {
        const char c = ascii[asciiLength - 1];
        if (c != '\r' && c != '\n' && c != ' ' && c != '\t')
            break;
        --asciiLength;
    }

    while (asciiLength > 0 && (ascii[0] == ' ' || ascii[0] == '\t')) {
        ++ascii;
        --asciiLength;
    }

    if (0 == asciiLength) {
        row.result = RowResult::Skip;
        return true;
    }

    if (':' != ascii[0]) {
        row.result = RowResult::Error;
        row.error  = HexError::Syntax;
        return false;
    }

    if (asciiLength < 11 || ((asciiLength - 1) & 1U)) {
        row.result = RowResult::Error;
        row.error  = HexError::Length;
        return false;
    }

    const size_t encodedBytes = (asciiLength - 1) / 2;
    if (encodedBytes < 5 || encodedBytes > row.bytes.size() + 1) {
        row.result = RowResult::Error;
        row.error  = HexError::Length;
        return false;
    }

    std::array<uint8_t, MaxDecodedRow + 1> decoded {};
    uint8_t checksum = 0;
    for (size_t i = 0; i < encodedBytes; ++i) {
        const int hi = hexNibble(ascii[1 + i * 2]);
        const int lo = hexNibble(ascii[2 + i * 2]);
        if (hi < 0 || lo < 0) {
            row.result = RowResult::Error;
            row.error  = HexError::Syntax;
            return false;
        }
        decoded[i] = static_cast<uint8_t>((hi << 4) | lo);
        checksum   = static_cast<uint8_t>(checksum + decoded[i]);
    }

    const uint8_t byteCount = decoded[0];
    if (encodedBytes != static_cast<size_t>(byteCount) + 5U) {
        row.result = RowResult::Error;
        row.error  = HexError::Length;
        return false;
    }

    if (0 != checksum) {
        row.result = RowResult::Error;
        row.error  = HexError::Checksum;
        return false;
    }

    row.recordType = decoded[3];
    row.dataLength = byteCount;
    row.address    = static_cast<uint16_t>((static_cast<uint16_t>(decoded[1]) << 8) | decoded[2]);

    if (0x01 == row.recordType && (0 != byteCount || 0 != row.address)) {
        row.result = RowResult::Error;
        row.error  = HexError::InvalidRecord;
        return false;
    }

    row.length = encodedBytes - 1;
    std::copy_n(decoded.begin(), row.length, row.bytes.begin());
    row.result = (0x01 == row.recordType) ? RowResult::Eof : RowResult::Data;
    row.error  = HexError::None;
    return true;
}

bool decodeIntelHexRow(const std::string& ascii, DecodedRow& row) {
    return decodeIntelHexRow(ascii.data(), ascii.size(), row);
}

const char* hexErrorName(HexError error) {
    switch (error) {
        case HexError::None:
            return "none";
        case HexError::Syntax:
            return "hex_syntax";
        case HexError::Length:
            return "hex_length";
        case HexError::Checksum:
            return "hex_checksum";
        case HexError::UnsupportedRecord:
            return "hex_record_type";
        case HexError::InvalidRecord:
            return "hex_record_invalid";
    }
    return "hex_unknown";
}

bool buildRowPackets(const uint8_t* rowData, size_t rowLength, std::vector<Packet>& packets) {
    packets.clear();
    if (nullptr == rowData || 0 == rowLength)
        return false;

    const uint16_t crc   = Util::crc16(rowData, rowLength);
    size_t offset        = 0;
    uint8_t packetNumber = 1;

    auto appendFragment = [&packets, crc](uint8_t frameNumber, const uint8_t* data, uint8_t dataLength,
                                          bool finalFrame) -> bool {
        if (frameNumber == 0 || frameNumber >= 0x80 || dataLength > MaxChunkData ||
            ((nullptr == data) && (dataLength != 0)))
            return false;

        Packet packet;
        packet.packetId      = static_cast<uint8_t>(frameNumber | (finalFrame ? 0x80 : 0x00));
        packet.payloadLength = dataLength;
        packet.finalPacket   = finalFrame;

        if (dataLength > 0)
            std::copy_n(data, dataLength, packet.payload.begin());

        if (finalFrame) {
            packet.payload[packet.payloadLength++] = static_cast<uint8_t>((crc >> 8) & 0xff);
            packet.payload[packet.payloadLength++] = static_cast<uint8_t>(crc & 0xff);
        }

        packets.push_back(packet);
        return true;
    };

    while (offset < rowLength) {
        const size_t remaining    = rowLength - offset;
        const uint8_t chunkLength = static_cast<uint8_t>(std::min(MaxChunkData, remaining));
        const bool lastDataChunk  = (chunkLength == remaining);
        const bool crcFits        = lastDataChunk && chunkLength <= (MaxChunkData - RowCrcSize);

        if (!appendFragment(packetNumber, rowData + offset, chunkLength, crcFits))
            return false;

        offset += chunkLength;
        ++packetNumber;
    }

    if (!packets.back().finalPacket) {
        if (!appendFragment(packetNumber, nullptr, 0, true))
            return false;
    }

    return true;
}

bool isRowAck(uint8_t responseCommand, const uint8_t* responsePayload, size_t responseLength, const uint8_t* rowData,
              size_t rowLength) {
    if (AnswerDownload != responseCommand || nullptr == responsePayload || nullptr == rowData)
        return false;
    if (responseLength < 4 || rowLength < 4)
        return false;
    return 0 == std::memcmp(responsePayload, rowData, 4);
}

} // namespace AhoyLib::HmFirmware

#endif /*ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL*/