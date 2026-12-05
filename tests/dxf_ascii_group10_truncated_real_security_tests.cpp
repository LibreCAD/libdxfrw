// SPDX-License-Identifier: GPL-2.0-or-later
#include "intern/dxfreader.h"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

class RecordProbe : public DxfReadRecordObserver {
public:
    unsigned calls{0u};
    int code{0};
    DxfReadRecordView::Kind kind{DxfReadRecordView::Text};
    double real{0.0};
    std::int32_t integer{0};

    void observe(const DxfReadRecordView& record) noexcept override {
        ++calls;
        code = record.code;
        kind = record.kind;
        real = record.real;
        integer = record.integer;
    }
};

class ReaderProbe : public dxfReaderAscii {
public:
    using dxfReaderAscii::dxfReaderAscii;

    void replaceStream(std::istream* stream) { filestr = stream; }
    bool hasNoRecordData() const {
        return strData.empty() && rawData.empty();
    }
};

class BinaryReaderProbe : public dxfReaderBinary {
public:
    using dxfReaderBinary::dxfReaderBinary;

    void replaceStream(std::istream* stream) { filestr = stream; }
    bool hasNoRecordData() const {
        return strData.empty() && rawData.empty();
    }
};

static std::string binaryGroup10(std::size_t realBytes) {
    std::string wire("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    wire.push_back(static_cast<char>(10));
    wire.push_back('\0');

    const double real = 100.0;
    std::uint64_t bits = 0;
    std::memcpy(&bits, &real, sizeof(bits));
    for (std::size_t i = 0; i < realBytes; ++i)
        wire.push_back(static_cast<char>((bits >> (i * 8u)) & 0xffu));
    return wire;
}

static std::string binaryGroup90(std::size_t valueBytes) {
    std::string wire("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    wire.push_back(static_cast<char>(90));
    wire.push_back('\0');
    constexpr std::uint32_t value = 0x12345678u;
    for (std::size_t i = 0; i < valueBytes; ++i)
        wire.push_back(static_cast<char>((value >> (i * 8u)) & 0xffu));
    return wire;
}

static std::string binaryStringRecord(bool terminated) {
    std::string wire("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    wire.push_back(static_cast<char>(1));
    wire.push_back('\0');
    wire.append("NAME", 4u);
    if (terminated)
        wire.push_back('\0');
    return wire;
}

static std::string binaryChunk310Record(std::size_t payloadBytes) {
    std::string wire("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    wire.push_back(static_cast<char>(0x36)); // group code 310, little-endian
    wire.push_back(static_cast<char>(0x01));
    wire.push_back(static_cast<char>(3)); // declared binary payload length
    const unsigned char payload[] = {0xA1, 0x00, 0x7F};
    for (std::size_t i = 0; i < payloadBytes; ++i)
        wire.push_back(static_cast<char>(payload[i]));
    return wire;
}

static std::string binaryChunk310LengthTruncatedRecord() {
    std::string wire("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    wire.push_back(static_cast<char>(0x36)); // group code 310, little-endian
    wire.push_back(static_cast<char>(0x01));
    return wire;
}

static std::string binaryChunk310CodeTruncatedRecord() {
    std::string wire("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    wire.push_back(static_cast<char>(0x36)); // first byte of group code 310
    return wire;
}

static bool runBinaryStringTerminator() {
    const std::string complete = binaryStringRecord(true);
    const std::string truncated = binaryStringRecord(false);
    if (complete.size() != truncated.size() + 1u
        || complete.compare(0u, truncated.size(), truncated) != 0)
        return false;

    int code = 0;
    DxfReadRecordView published;
    std::istringstream firstInput(complete, std::ios::in | std::ios::binary);
    firstInput.seekg(22, std::ios::beg);
    BinaryReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);
    if (!reader.readRec(&code) || code != 1
        || reader.type != dxfReader::STRING || reader.getString() != "NAME"
        || !reader.currentRecordView(published) || published.code != 1
        || published.kind != DxfReadRecordView::Text
        || published.text != "NAME" || observer.calls != 1u
        || observer.code != 1 || observer.kind != DxfReadRecordView::Text)
        return false;

    std::istringstream truncatedInput(truncated,
                                      std::ios::in | std::ios::binary);
    truncatedInput.seekg(22, std::ios::beg);
    reader.replaceStream(&truncatedInput);
    if (reader.readRec(&code) || reader.type != dxfReader::INVALID
        || !reader.hasNoRecordData() || !reader.getString().empty()
        || reader.currentRecordView(published) || observer.calls != 1u)
        return false;

    std::istringstream retryInput(complete, std::ios::in | std::ios::binary);
    retryInput.seekg(22, std::ios::beg);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 1
        || reader.type != dxfReader::STRING || reader.getString() != "NAME"
        || !reader.currentRecordView(published) || published.code != 1
        || published.text != "NAME" || observer.calls != 2u
        || observer.code != 1 || observer.kind != DxfReadRecordView::Text)
        return false;
    return true;
}

static bool runBinaryChunkPayloadTruncation() {
    const std::string complete = binaryChunk310Record(3u);
    const std::string truncated = binaryChunk310Record(2u);
    if (complete.size() != truncated.size() + 1u
        || complete.compare(0u, truncated.size(), truncated) != 0)
        return false;

    int code = 0;
    DxfReadRecordView published;
    std::istringstream firstInput(complete, std::ios::in | std::ios::binary);
    firstInput.seekg(22, std::ios::beg);
    BinaryReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);
    if (!reader.readRec(&code) || code != 310
        || reader.type != dxfReader::BINARY || reader.getString() != "A1007F"
        || !reader.currentRecordView(published) || published.code != 310
        || published.kind != DxfReadRecordView::Binary
        || published.text != "A1007F" || observer.calls != 1u
        || observer.code != 310 || observer.kind != DxfReadRecordView::Binary)
        return false;

    std::istringstream truncatedInput(truncated,
                                      std::ios::in | std::ios::binary);
    truncatedInput.seekg(22, std::ios::beg);
    reader.replaceStream(&truncatedInput);
    if (reader.readRec(&code) || reader.type != dxfReader::INVALID
        || !reader.hasNoRecordData() || !reader.getString().empty()
        || reader.currentRecordView(published) || observer.calls != 1u)
        return false;

    std::istringstream retryInput(complete, std::ios::in | std::ios::binary);
    retryInput.seekg(22, std::ios::beg);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 310
        || reader.type != dxfReader::BINARY || reader.getString() != "A1007F"
        || !reader.currentRecordView(published) || published.code != 310
        || published.kind != DxfReadRecordView::Binary
        || published.text != "A1007F" || observer.calls != 2u
        || observer.code != 310 || observer.kind != DxfReadRecordView::Binary)
        return false;
    return true;
}

static bool runBinaryChunkLengthTruncation() {
    const std::string complete = binaryChunk310Record(3u);
    const std::string truncated = binaryChunk310LengthTruncatedRecord();
    if (complete.size() != truncated.size() + 4u
        || complete.compare(0u, truncated.size(), truncated) != 0)
        return false;

    int code = 0;
    DxfReadRecordView published;
    std::istringstream firstInput(complete, std::ios::in | std::ios::binary);
    firstInput.seekg(22, std::ios::beg);
    BinaryReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);
    if (!reader.readRec(&code) || code != 310
        || reader.type != dxfReader::BINARY || reader.getString() != "A1007F"
        || !reader.currentRecordView(published) || published.code != 310
        || published.kind != DxfReadRecordView::Binary
        || published.text != "A1007F" || observer.calls != 1u
        || observer.code != 310 || observer.kind != DxfReadRecordView::Binary)
        return false;

    std::istringstream truncatedInput(truncated,
                                      std::ios::in | std::ios::binary);
    truncatedInput.seekg(22, std::ios::beg);
    reader.replaceStream(&truncatedInput);
    if (reader.readRec(&code) || reader.type != dxfReader::INVALID
        || !reader.hasNoRecordData() || !reader.getString().empty()
        || reader.currentRecordView(published) || observer.calls != 1u)
        return false;

    std::istringstream retryInput(complete, std::ios::in | std::ios::binary);
    retryInput.seekg(22, std::ios::beg);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 310
        || reader.type != dxfReader::BINARY || reader.getString() != "A1007F"
        || !reader.currentRecordView(published) || published.code != 310
        || published.kind != DxfReadRecordView::Binary
        || published.text != "A1007F" || observer.calls != 2u
        || observer.code != 310 || observer.kind != DxfReadRecordView::Binary)
        return false;
    return true;
}

static bool runBinaryGroupCodeTruncation() {
    const std::string complete = binaryChunk310Record(3u);
    const std::string truncated = binaryChunk310CodeTruncatedRecord();
    if (complete.size() != truncated.size() + 5u
        || complete.compare(0u, truncated.size(), truncated) != 0)
        return false;

    int code = 0;
    DxfReadRecordView published;
    std::istringstream firstInput(complete, std::ios::in | std::ios::binary);
    firstInput.seekg(22, std::ios::beg);
    BinaryReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);
    if (!reader.readRec(&code) || code != 310
        || reader.type != dxfReader::BINARY || reader.getString() != "A1007F"
        || !reader.currentRecordView(published) || published.code != 310
        || published.kind != DxfReadRecordView::Binary
        || published.text != "A1007F" || observer.calls != 1u
        || observer.code != 310 || observer.kind != DxfReadRecordView::Binary)
        return false;

    std::istringstream truncatedInput(truncated,
                                      std::ios::in | std::ios::binary);
    truncatedInput.seekg(22, std::ios::beg);
    reader.replaceStream(&truncatedInput);
    if (reader.readRec(&code) || reader.type != dxfReader::INVALID
        || !reader.hasNoRecordData() || !reader.getString().empty()
        || reader.currentRecordView(published) || observer.calls != 1u)
        return false;

    std::istringstream retryInput(complete, std::ios::in | std::ios::binary);
    retryInput.seekg(22, std::ios::beg);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 310
        || reader.type != dxfReader::BINARY || reader.getString() != "A1007F"
        || !reader.currentRecordView(published) || published.code != 310
        || published.kind != DxfReadRecordView::Binary
        || published.text != "A1007F" || observer.calls != 2u
        || observer.code != 310 || observer.kind != DxfReadRecordView::Binary)
        return false;
    return true;
}

static bool runBinaryGroup90Int32Truncation() {
    constexpr std::int32_t value = 0x12345678;
    const std::string complete = binaryGroup90(4u);
    int code = 0;
    DxfReadRecordView published;
    std::istringstream firstInput(complete, std::ios::in | std::ios::binary);
    firstInput.seekg(22, std::ios::beg);
    BinaryReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);
    if (!reader.readRec(&code) || code != 90
        || reader.type != dxfReader::INT32 || reader.getInt32() != value
        || !reader.currentRecordView(published) || published.code != 90
        || published.kind != DxfReadRecordView::Integer
        || published.integer != value || observer.calls != 1u
        || observer.code != 90 || observer.kind != DxfReadRecordView::Integer
        || observer.integer != value)
        return false;

    for (std::size_t valueBytes = 0u; valueBytes < 4u; ++valueBytes) {
        const std::string truncated = binaryGroup90(valueBytes);
        if (truncated.size() != 24u + valueBytes
            || complete.compare(0u, truncated.size(), truncated) != 0)
            return false;

        std::istringstream truncatedInput(
            truncated, std::ios::in | std::ios::binary);
        truncatedInput.seekg(22, std::ios::beg);
        reader.replaceStream(&truncatedInput);
        if (reader.readRec(&code) || reader.type != dxfReader::INVALID
            || !reader.hasNoRecordData() || reader.getInt32() != 0
            || reader.getUInt32() != 0u
            || reader.currentRecordView(published)
            || observer.calls != 1u)
            return false;
    }

    std::istringstream retryInput(complete, std::ios::in | std::ios::binary);
    retryInput.seekg(22, std::ios::beg);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 90
        || reader.type != dxfReader::INT32 || reader.getInt32() != value
        || !reader.currentRecordView(published) || published.code != 90
        || published.kind != DxfReadRecordView::Integer
        || published.integer != value || observer.calls != 2u
        || observer.code != 90 || observer.kind != DxfReadRecordView::Integer
        || observer.integer != value)
        return false;
    return true;
}

static bool run() {
    const std::string complete = "10\n1e+2\n";
    std::string truncated = complete;
    truncated.erase(truncated.size() - 2u, 1u);
    if (truncated != "10\n1e+\n")
        return false;

    std::istringstream firstInput(complete);
    ReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);

    int code = 0;
    DxfReadRecordView published;
    if (!reader.readRec(&code) || code != 10
        || reader.type != dxfReader::DOUBLE || reader.getDouble() != 100.0
        || !reader.currentRecordView(published) || observer.calls != 1u
        || observer.code != 10 || observer.real != 100.0)
        return false;

    std::istringstream truncatedInput(truncated);
    reader.replaceStream(&truncatedInput);
    if (reader.readRec(&code) || reader.type != dxfReader::INVALID
        || !reader.hasNoRecordData()
        || reader.getDouble() != 0.0 || reader.currentRecordView(published)
        || observer.calls != 1u)
        return false;

    std::istringstream retryInput(complete);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 10
        || reader.type != dxfReader::DOUBLE || reader.getDouble() != 100.0
        || !reader.currentRecordView(published) || published.code != 10
        || observer.calls != 2u || observer.code != 10
        || observer.real != 100.0)
        return false;

    const std::string binaryComplete = binaryGroup10(8u);
    const std::string binaryTruncated = binaryGroup10(7u);
    std::istringstream firstBinaryInput(
        binaryComplete, std::ios::in | std::ios::binary);
    firstBinaryInput.seekg(22, std::ios::beg);
    BinaryReaderProbe binaryReader(&firstBinaryInput);
    RecordProbe binaryObserver;
    binaryReader.exchangeRecordObserver(&binaryObserver);

    if (!binaryReader.readRec(&code) || code != 10
        || binaryReader.type != dxfReader::DOUBLE
        || binaryReader.getDouble() != 100.0
        || binaryObserver.calls != 1u || binaryObserver.code != 10
        || binaryObserver.real != 100.0)
        return false;

    std::istringstream truncatedBinaryInput(
        binaryTruncated, std::ios::in | std::ios::binary);
    truncatedBinaryInput.seekg(22, std::ios::beg);
    binaryReader.replaceStream(&truncatedBinaryInput);
    if (binaryReader.readRec(&code) || binaryReader.type != dxfReader::INVALID
        || !binaryReader.hasNoRecordData()
        || binaryReader.getDouble() != 0.0
        || binaryReader.currentRecordView(published)
        || binaryObserver.calls != 1u)
        return false;

    std::istringstream retryBinaryInput(
        binaryComplete, std::ios::in | std::ios::binary);
    retryBinaryInput.seekg(22, std::ios::beg);
    binaryReader.replaceStream(&retryBinaryInput);
    if (!binaryReader.readRec(&code) || code != 10
        || binaryReader.type != dxfReader::DOUBLE
        || binaryReader.getDouble() != 100.0
        || !binaryReader.currentRecordView(published) || published.code != 10
        || binaryObserver.calls != 2u || binaryObserver.code != 10
        || binaryObserver.real != 100.0)
        return false;

    if (!runBinaryStringTerminator())
        return false;
    if (!runBinaryChunkPayloadTruncation())
        return false;
    if (!runBinaryChunkLengthTruncation())
        return false;
    if (!runBinaryGroupCodeTruncation())
        return false;
    if (!runBinaryGroup90Int32Truncation())
        return false;

    std::cout << "ASCII/Binary DXF group 10 and Binary DXF string/chunk truncation: PASS"
              << " removedBytes=1 malformedPublished=0 retrySameReader=1\n";
    return true;
}

int main(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--binary-group90-int32-truncation") {
        if (!runBinaryGroup90Int32Truncation()) {
            std::cerr << "Binary DXF group 90 Int32 truncation and retry: FAIL\n";
            return 1;
        }
        std::cout << "Binary DXF group 90 Int32 truncation and retry: PASS"
                  << " valueTruncations=4 malformedPublished=0 retrySameReader=1\n";
        return 0;
    }
    if (argc != 1)
        return 2;
    if (!run()) {
        std::cerr << "ASCII DXF group 10 truncated real field and retry: FAIL\n";
        return 1;
    }
    return 0;
}
