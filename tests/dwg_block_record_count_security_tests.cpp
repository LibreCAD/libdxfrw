// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <array>
#include <iostream>
#include <string>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(DRW_Block_Record& record, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return record.DRW_TableEntry::parseDwg(DRW::AC1024, &body, &strings,
                                               handleBits);
    }

    static bool parse(DRW_Block_Record& record, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return record.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static bool cleared(const DRW_Block_Record& record) {
        return record.handle == 0u && record.name.empty()
            && record.numReactors == 0u
            && record.block == 0u && record.endBlock == 0u
            && record.entMap.empty() && record.insertHandles.empty()
            && record.insertCount == 0u && record.layoutHandle == 0u
            && record.previewData.empty();
    }

    static std::int32_t reactorCount(const DRW_Block_Record& record) {
        return record.numReactors;
    }

};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kOwnedCountGuard = 0xF00000u;
// Mirrors the separate BLOCK_RECORD INSERT-chain ceiling in drw_objects.cpp.
constexpr std::uint32_t kInsertCountGuard = 0xF00000u;
constexpr std::uint32_t kPreviewSizeGuard = 0xA00000u;
constexpr std::uint32_t kReactorCountGuard = 1000000u;

struct Body {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t countEndBit {0};
    std::uint64_t insertStartBit {0};
    std::size_t insertMarkerCount {0};
    std::uint64_t previewSizeEndBit {0};
    std::uint32_t previewSize {0};
    std::uint64_t reactorCountEndBit {0};
    std::size_t reactorHandleCount {0};
};

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? 0u : role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendStringStream(dwgBufferW& body, const dwgBufferW& strings) {
    const std::uint64_t stringBits = strings.bitCount();
    for (std::uint64_t bit = 0u; bit < stringBits; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (strings.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        body.putBit(value);
    }
    std::uint64_t encodedStringBits = stringBits;
    while ((encodedStringBits & 7u) != 7u) {
        body.putBit(0u);
        ++encodedStringBits;
    }
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1u);
    body.alignToByte();
}

Body makeBlockRecord(std::uint32_t ownedCount,
                     std::size_t paddingBytes = 0u,
                     std::size_t insertMarkers = 0u,
                     std::uint32_t previewSize = 0u,
                     std::size_t previewPayloadBytes = 0u,
                     std::size_t reactorHandleCount = 0u) {
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;

    body.putObjType(kVersion, DRW::DwgBlockRecordObjectType);
    body.putFixedHandle(0u, 2u, 0x200u); // record handle
    body.putBitShort(0u); // EED terminator
    body.putBitLong(static_cast<std::int32_t>(reactorHandleCount));
    const std::uint64_t reactorCountEndBit = body.bitCount();
    body.putBit(0u); // XDictionary handle is present in the handle stream

    strings.putVariableText(kVersion, "GENERATED_SECURITY_BLOCK");
    body.putBitShort(0u); // resolved state
    body.putBit(0u); // anonymous
    body.putBit(0u); // has attributes
    body.putBit(0u); // XREF
    body.putBit(0u); // overlaid XREF
    body.putBit(0u); // XREF loaded state
    body.putBitLong(static_cast<std::int32_t>(ownedCount));
    const std::uint64_t countEndBit = body.bitCount();

    if (paddingBytes != 0u) {
        const std::vector<std::uint8_t> padding(paddingBytes, 0u);
        body.putBytes(padding.data(), padding.size());
    }

    body.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));
    strings.putVariableText(kVersion, ""); // XREF path
    const std::uint64_t insertStartBit = body.bitCount();
    std::array<std::uint8_t, 64u * 1024u> markerChunk {};
    markerChunk.fill(1u);
    std::size_t markersRemaining = insertMarkers;
    while (markersRemaining != 0u) {
        const std::size_t chunkSize =
            markersRemaining < markerChunk.size()
                ? markersRemaining : markerChunk.size();
        body.putBytes(markerChunk.data(), chunkSize);
        markersRemaining -= chunkSize;
    }
    body.putRawChar8(0u); // empty INSERT reference chain
    strings.putVariableText(kVersion, ""); // block description
    body.putBitLong(static_cast<std::int32_t>(previewSize));
    const std::uint64_t previewSizeEndBit = body.bitCount();
    if (previewPayloadBytes != 0u) {
        const std::vector<std::uint8_t> preview(previewPayloadBytes, 0u);
        body.putBytes(preview.data(), preview.size());
    }
    body.putBitShort(0u); // insert units
    body.putBit(1u); // explodable
    body.putRawChar8(0u); // block scaling
    body.alignToByte();
    appendStringStream(body, strings);

    handles.putHandle(reference(DRW::DwgSoftPointer, 0u)); // BLOCK_CONTROL
    for (std::size_t index = 0u; index < reactorHandleCount; ++index)
        handles.putHandle(reference(DRW::DwgSoftPointer, 0x301u));
    handles.putHandle(reference(DRW::DwgNullReference, 0u)); // XDictionary
    handles.putHandle(reference(DRW::DwgHardPointer, 0u)); // XREF block
    handles.putHandle(reference(DRW::DwgHardOwnership, 0u)); // BLOCK entity
    handles.putHandle(reference(DRW::DwgHardOwnership, 0u)); // ENDBLK entity
    handles.putHandle(reference(DRW::DwgHardPointer, 0u)); // LAYOUT
    handles.alignToByte();

    Body result;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    result.countEndBit = countEndBit;
    result.insertStartBit = insertStartBit;
    result.insertMarkerCount = insertMarkers;
    result.previewSizeEndBit = previewSizeEndBit;
    result.previewSize = previewSize;
    result.reactorCountEndBit = reactorCountEndBit;
    result.reactorHandleCount = reactorHandleCount;
    result.bytes = body.data();
    result.bytes.insert(result.bytes.end(), handles.data().begin(),
                        handles.data().end());
    return result;
}

bool inspectOwnedCount(const Body& source, std::uint32_t expected,
                       std::uint64_t& countEndBit,
                       std::uint64_t& remainingBytes) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_Block_Record common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits)) {
        return false;
    }
    std::uint64_t stringStart = 0u;
    std::uint64_t stringEnd = 0u;
    const std::uint64_t objectEndBit =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u
        - source.handleBits;
    const bool hasBounds = strings.getR2007StringStreamBounds(
        objectEndBit, stringStart, stringEnd);
    const std::uint64_t stringCursor =
        strings.getPosition() * 8u + strings.getBitPos();
    if (!hasBounds || stringCursor != stringStart || stringEnd <= stringStart)
        return false;
    const std::string parsedName = strings.getVariableText(kVersion, false);
    if (parsedName != "GENERATED_SECURITY_BLOCK")
        return false;
    if (body.getBitShort() != 0u)
        return false;
    for (unsigned index = 0u; index < 5u; ++index) {
        if (body.getBit() != 0u)
            return false;
    }
    const std::int32_t count = body.getBitLong();
    countEndBit = body.getPosition() * 8u + body.getBitPos();
    remainingBytes = static_cast<std::uint64_t>(body.numRemainingBytes());
    return body.isGood() && count == static_cast<std::int32_t>(expected)
        && countEndBit == source.countEndBit
        && remainingBytes >= expected;
}

bool inspectInsertMarkers(const Body& source,
                          std::uint64_t& remainingBytes) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_Block_Record common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits)
        || strings.getVariableText(kVersion, false)
            != "GENERATED_SECURITY_BLOCK"
        || body.getBitShort() != 0u)
        return false;
    for (unsigned index = 0u; index < 5u; ++index) {
        if (body.getBit() != 0u)
            return false;
    }
    if (body.getBitLong() != 0)
        return false;
    const DRW_Coord basePoint = body.get3BitDouble();
    if (!body.isGood() || basePoint.x != 0.0 || basePoint.y != 0.0
        || basePoint.z != 0.0)
        return false;
    if (strings.getVariableText(kVersion, false) != "")
        return false;
    const std::uint64_t insertStartBit =
        body.getPosition() * 8u + body.getBitPos();
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    if (!body.isGood() || insertStartBit != source.insertStartBit
        || source.insertMarkerCount != static_cast<std::size_t>(kInsertCountGuard) + 1u
        || remainingBytes <= kInsertCountGuard)
        return false;
    for (std::size_t index = 0u; index < source.insertMarkerCount; ++index) {
        if (body.getRawChar8() != 1u || !body.isGood())
            return false;
    }
    return body.getRawChar8() == 0u && body.isGood();
}

bool inspectPreviewSize(const Body& source,
                        std::uint64_t& remainingBytes,
                        std::uint64_t& bodyBytesAfterSize) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_Block_Record common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits)
        || strings.getVariableText(kVersion, false)
            != "GENERATED_SECURITY_BLOCK"
        || body.getBitShort() != 0u)
        return false;
    for (unsigned index = 0u; index < 5u; ++index) {
        if (body.getBit() != 0u)
            return false;
    }
    if (body.getBitLong() != 0)
        return false;
    const DRW_Coord basePoint = body.get3BitDouble();
    if (!body.isGood() || basePoint.x != 0.0 || basePoint.y != 0.0
        || basePoint.z != 0.0 || strings.getVariableText(kVersion, false) != ""
        || body.getRawChar8() != 0u
        || strings.getVariableText(kVersion, false) != "")
        return false;

    const std::int32_t previewSize = body.getBitLong();
    const std::uint64_t currentBit =
        body.getPosition() * 8u + body.getBitPos();
    const std::uint64_t objectEndBit =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u
        - source.handleBits;
    std::uint64_t stringStart = 0u;
    std::uint64_t stringEnd = 0u;
    if (!strings.getR2007StringStreamBounds(objectEndBit, stringStart,
                                             stringEnd))
        return false;
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    if (!body.isGood() || previewSize < 0
        || static_cast<std::uint32_t>(previewSize) != source.previewSize
        || source.previewSize != kPreviewSizeGuard + 1u
        || currentBit != source.previewSizeEndBit
        || currentBit > stringStart
        || static_cast<std::uint64_t>(previewSize)
            > (stringStart - currentBit) / 8u
        || remainingBytes < static_cast<std::uint64_t>(previewSize))
        return false;
    bodyBytesAfterSize = (stringStart - currentBit) / 8u;
    return bodyBytesAfterSize >= source.previewSize;
}

bool inspectReactorCount(const Body& source,
                         std::uint64_t& remainingBytes,
                         std::uint64_t& objectBytesAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    if (body.getObjType(kVersion) != DRW::DwgBlockRecordObjectType)
        return false;
    const dwgHandle recordHandle = body.getHandle();
    if (!body.isGood() || recordHandle.ref64 != 0x200u
        || body.getBitShort() != 0u)
        return false;
    const std::int32_t count = body.getBitLong();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    if (source.handleBits > totalBits)
        return false;
    const std::uint64_t objectEndBit = totalBits - source.handleBits;
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    if (!body.isGood()
        || count != static_cast<std::int32_t>(kReactorCountGuard + 1u)
        || countEndBit != source.reactorCountEndBit
        || source.reactorHandleCount
            != static_cast<std::size_t>(kReactorCountGuard) + 1u
        || countEndBit >= objectEndBit
        || remainingBytes < source.reactorHandleCount
        || source.handleBits % 8u != 0u)
        return false;
    objectBytesAfterCount = (objectEndBit - countEndBit) / 8u;

    dwgBuffer handles = body;
    if (!handles.setPosition(objectEndBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(objectEndBit % 8u));
    const dwgHandle parent = handles.getHandle();
    if (!handles.isGood() || parent.ref64 != 0u)
        return false;
    for (std::size_t index = 0u; index < source.reactorHandleCount; ++index) {
        const dwgHandle reactor = handles.getHandle();
        if (!handles.isGood() || reactor.rawCode != DRW::DwgSoftPointer
            || reactor.ref64 != 0x301u)
            return false;
    }
    for (unsigned index = 0u; index < 5u; ++index) {
        if (handles.getHandle().ref64 != 0u || !handles.isGood())
            return false;
    }
    return true;
}

bool parse(DRW_Block_Record& record, const Body& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        record, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "BLOCK_RECORD parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "expected --security-owned-count, --security-insert-count, "
                     "--security-preview-size, or --security-reactor-count\n";
        return 2;
    }
    const std::string mode(argv[1]);
    if (mode == "--security-reactor-count") {
        const Body valid = makeBlockRecord(0u);
        DRW_Block_Record record;
        if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
            || record.handle != 0x200u
            || DwgBlockOwnershipTestAccess::reactorCount(record) != 0) {
            std::cerr << "valid AC1024 BLOCK_RECORD reactor-count control failed\n";
            return 30;
        }

        const Body oversized = makeBlockRecord(
            0u, 0u, 0u, 0u, 0u,
            static_cast<std::size_t>(kReactorCountGuard) + 1u);
        std::uint64_t remainingBytes = 0u;
        std::uint64_t objectBytesAfterCount = 0u;
        if (!inspectReactorCount(oversized, remainingBytes,
                                 objectBytesAfterCount)) {
            std::cerr << "independent prefix probe did not verify the exact "
                      << "over-limit reactor count and handle sequence; bytes="
                      << remainingBytes << " object-bytes="
                      << objectBytesAfterCount << '\n';
            return 31;
        }

        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                            &codec);
        if (DwgBlockOwnershipTestAccess::parse(
                record, malformed, oversized.handleBits)
            || malformed.isGood()
            || !DwgBlockOwnershipTestAccess::cleared(record)) {
            std::cerr << "over-limit AC1024 BLOCK_RECORD reactor count was "
                         "not refused/reset\n";
            return 32;
        }
        if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
            || record.handle != 0x200u
            || DwgBlockOwnershipTestAccess::reactorCount(record) != 0) {
            std::cerr << "corrected AC1024 BLOCK_RECORD reactor-count retry failed\n";
            return 33;
        }
        std::cout << "AC1024 generated BLOCK_RECORD reactor count "
                  << (kReactorCountGuard + 1u) << " exceeds the reader guard "
                  << kReactorCountGuard << " with " << remainingBytes
                  << " bytes and " << objectBytesAfterCount
                  << " object bytes available; reset/retry PASS\n";
        return 0;
    }
    if (mode == "--security-preview-size") {
        const Body valid = makeBlockRecord(0u);
        DRW_Block_Record record;
        if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
            || record.handle != 0x200u || !record.previewData.empty()) {
            std::cerr << "valid AC1024 BLOCK_RECORD preview-size control failed\n";
            return 20;
        }

        const Body oversized = makeBlockRecord(
            0u, 0u, 0u, kPreviewSizeGuard + 1u,
            static_cast<std::size_t>(kPreviewSizeGuard) + 128u);
        std::uint64_t remainingBytes = 0u;
        std::uint64_t bodyBytesAfterSize = 0u;
        if (!inspectPreviewSize(oversized, remainingBytes, bodyBytesAfterSize)) {
            std::cerr << "independent prefix probe did not verify the exact "
                      << "over-limit preview size; remaining-bytes="
                      << remainingBytes << " body-bytes="
                      << bodyBytesAfterSize << '\n';
            return 21;
        }

        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                            &codec);
        if (DwgBlockOwnershipTestAccess::parse(
                record, malformed, oversized.handleBits)
            || malformed.isGood()
            || !DwgBlockOwnershipTestAccess::cleared(record)) {
            std::cerr << "over-limit AC1024 BLOCK_RECORD preview was not "
                         "refused/reset\n";
            return 22;
        }
        if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
            || record.handle != 0x200u || !record.previewData.empty()) {
            std::cerr << "corrected AC1024 BLOCK_RECORD preview retry failed\n";
            return 23;
        }
        std::cout << "AC1024 generated BLOCK_RECORD preview size "
                  << (kPreviewSizeGuard + 1u) << " exceeds the reader guard "
                  << kPreviewSizeGuard << " with " << remainingBytes
                  << " bytes and " << bodyBytesAfterSize
                  << " body bytes available; reset/retry PASS\n";
        return 0;
    }
    if (mode == "--security-insert-count") {
        const Body valid = makeBlockRecord(0u);
        DRW_Block_Record record;
        if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
            || record.handle != 0x200u || record.insertCount != 0u) {
            std::cerr << "valid AC1024 BLOCK_RECORD insert-count control failed\n";
            return 10;
        }

        const Body oversized = makeBlockRecord(
            0u, 0u, static_cast<std::size_t>(kInsertCountGuard) + 1u);
        std::uint64_t remainingBytes = 0u;
        if (!inspectInsertMarkers(oversized, remainingBytes)) {
            std::cerr << "independent prefix probe did not verify the exact "
                      << "over-limit INSERT marker run; remaining-bytes="
                      << remainingBytes << '\n';
            return 11;
        }

        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                            &codec);
        if (DwgBlockOwnershipTestAccess::parse(
                record, malformed, oversized.handleBits)
            || malformed.isGood()
            || !DwgBlockOwnershipTestAccess::cleared(record)) {
            std::cerr << "over-limit AC1024 BLOCK_RECORD INSERT chain was not "
                      << "refused/reset\n";
            return 12;
        }
        if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
            || record.handle != 0x200u || record.insertCount != 0u) {
            std::cerr << "corrected AC1024 BLOCK_RECORD INSERT retry failed\n";
            return 13;
        }
        std::cout << "AC1024 generated BLOCK_RECORD INSERT chain exceeds "
                  << kInsertCountGuard << " after " << remainingBytes
                  << " bytes remain; reset/retry PASS\n";
        return 0;
    }
    if (mode != "--security-owned-count") {
        std::cerr << "unknown security mode: " << mode << '\n';
        return 2;
    }

    const Body valid = makeBlockRecord(0u);
    std::uint64_t validCountEnd = 0u;
    std::uint64_t validRemaining = 0u;
    if (!inspectOwnedCount(valid, 0u, validCountEnd, validRemaining)) {
        std::cerr << "valid count prefix probe failed at " << validCountEnd
                  << " remaining=" << validRemaining << '\n';
        return 6;
    }
    DRW_Block_Record record;
    if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
        || record.handle != 0x200u || record.entityMapCount() != 0u) {
        std::cerr << "valid AC1024 BLOCK_RECORD control failed\n";
        return 1;
    }

    const Body oversized = makeBlockRecord(kOwnedCountGuard,
                                           kOwnedCountGuard + 128u);
    std::uint64_t countEndBit = 0u;
    std::uint64_t remainingBytes = 0u;
    if (!inspectOwnedCount(oversized, kOwnedCountGuard, countEndBit,
                           remainingBytes)) {
        std::cerr << "independent prefix probe did not reach the exact count;"
                  << " count-end-bit=" << countEndBit
                  << " remaining-bytes=" << remainingBytes << '\n';
        return 3;
    }

    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size());
    if (DwgBlockOwnershipTestAccess::parse(
            record, malformed, oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(record)) {
        std::cerr << "over-limit AC1024 BLOCK_RECORD count was not refused/reset\n";
        return 4;
    }
    if (!parse(record, valid) || record.name != "GENERATED_SECURITY_BLOCK"
        || record.handle != 0x200u || record.entityMapCount() != 0u) {
        std::cerr << "corrected AC1024 BLOCK_RECORD same-instance retry failed\n";
        return 5;
    }

    std::cout << "AC1024 generated BLOCK_RECORD owned count "
              << kOwnedCountGuard << " reaches the count guard with "
              << remainingBytes << " bytes remaining; reset/retry PASS\n";
    return 0;
}
