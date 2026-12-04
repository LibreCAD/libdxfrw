// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(DRW_CellStyleMap& map, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return map.DRW_TableEntry::parseDwg(
            DRW::AC1021, &body, &strings, handleBits);
    }

    static bool parse(DRW_CellStyleMap& map, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return map.parseDwg(DRW::AC1021, &input, handleBits);
    }

    static std::uint32_t objectSize(const DRW_CellStyleMap& map) {
        return map.objSize;
    }

    static bool cleared(const DRW_CellStyleMap& map) {
        return map.handle == 0u && map.name.empty()
            && map.m_cellStyles.empty() && map.parentHandle == 0u
            && map.reactorHandles.empty() && map.xDictHandle == 0u;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1021;
constexpr std::uint32_t kCellStyleCountGuard = 100000u;
constexpr std::uint32_t kObjectHandle = 0xA100u;
constexpr std::uint32_t kOwnerHandle = 0xA200u;

struct CellStyleMapObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t cellStyleCount {0u};
    std::uint64_t bodyEndBit {0u};
    std::uint64_t stringStartBit {0u};
    std::uint64_t stringEndBit {0u};
    std::uint64_t handleStartBit {0u};
};

void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    for (std::uint64_t bit = 0u; bit < source.bitCount(); ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

std::string styleName(std::uint32_t index) {
    return "Style_" + std::to_string(index);
}

CellStyleMapObject frameFromStreams(dwgBufferW& body, dwgBufferW& strings,
                                    dwgBufferW& handles,
                                    std::uint32_t count) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW object(&codec);
    object.putObjType(kVersion, DRW_TableStyle::kDwgClassNum);
    const std::size_t objectSizeBit = object.bitCount();
    object.putRawLong32(0u);
    object.putHandle(reference(0u, kObjectHandle));
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();

    CellStyleMapObject result;
    result.cellStyleCount = count;
    result.bodyEndBit = object.bitCount();
    result.stringStartBit = result.bodyEndBit;
    appendBits(object, strings);
    std::uint64_t encodedStringBits = strings.bitCount();
    while ((encodedStringBits & 7u) != 7u) {
        object.putBit(0u);
        ++encodedStringBits;
    }
    result.stringEndBit = object.bitCount();
    const std::uint64_t highSize = encodedStringBits >> 15u;
    if (highSize > std::numeric_limits<std::uint16_t>::max())
        return {};
    if (highSize != 0u) {
        object.putRawShort16(static_cast<std::uint16_t>(highSize));
        object.putRawShort16(static_cast<std::uint16_t>(
            (encodedStringBits & 0x7FFFu) | 0x8000u));
    } else {
        object.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    }
    object.putBit(1u); // bounded R2007+ string stream
    object.alignToByte();
    result.handleStartBit = object.bitCount();
    object.patchRawLong32AtBit(
        objectSizeBit, static_cast<std::uint32_t>(object.bitCount()));

    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > UINT32_MAX)
        return {};
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return {};
    result.bytes = object.data();
    return result;
}

CellStyleMapObject makeCellStyleMap(std::uint32_t count) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    body.putBitLong(static_cast<std::int32_t>(count));
    for (std::uint32_t index = 0u; index < count; ++index) {
        body.putBitLong(1); // type: title
        body.putBitShort(0u); // no optional cell-style data
        body.putBitLong(static_cast<std::int32_t>(101u + index));
        body.putBitLong(1); // class: data
        strings.putVariableText(kVersion, styleName(index));
    }
    handles.putHandle(reference(DRW::DwgSoftPointer, kOwnerHandle));
    return frameFromStreams(body, strings, handles, count);
}

CellStyleMapObject makeValidCellStyleMap() {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    body.putBitLong(1);
    body.putBitLong(1);
    body.putBitShort(0u);
    body.putBitLong(1);
    body.putBitLong(2);
    strings.putVariableText(kVersion, "Title");
    handles.putHandle(reference(DRW::DwgSoftPointer, kOwnerHandle));
    return frameFromStreams(body, strings, handles, 1u);
}

bool inspectCellStylesAndOwner(const CellStyleMapObject& source,
                               std::uint64_t& remainingBytes,
                               std::uint64_t& objectBytesAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_CellStyleMap common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits))
        return false;

    const std::uint32_t objectSize =
        DwgBlockOwnershipTestAccess::objectSize(common);
    std::uint64_t stringStart = 0u;
    std::uint64_t stringEnd = 0u;
    if (!body.isGood() || objectSize != source.handleStartBit
        || source.bodyEndBit != source.stringStartBit
        || !strings.getR2007StringStreamBounds(objectSize, stringStart,
                                               stringEnd)
        || stringStart != source.stringStartBit
        || stringEnd != source.stringEndBit)
        return false;

    const std::int32_t count = body.getBitLong();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    if (!body.isGood()
        || count != static_cast<std::int32_t>(kCellStyleCountGuard + 1u)
        || source.cellStyleCount != kCellStyleCountGuard + 1u
        || countEndBit >= source.bodyEndBit
        || source.bodyEndBit - countEndBit < source.cellStyleCount * 2u
        || remainingBytes < source.cellStyleCount
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits
            != static_cast<std::uint64_t>(source.bytes.size()) * 8u)
        return false;
    objectBytesAfterCount = (source.bodyEndBit - countEndBit) / 8u;

    for (std::uint32_t index = 0u; index < source.cellStyleCount; ++index) {
        const std::int32_t type = body.getBitLong();
        const std::uint16_t hasData = body.getBitShort();
        const std::int32_t id = body.getBitLong();
        const std::int32_t styleClass = body.getBitLong();
        if (!body.isGood() || type != 1 || hasData != 0u
            || id != static_cast<std::int32_t>(101u + index)
            || styleClass != 1)
            return false;
        if (strings.getVariableText(kVersion, false) != styleName(index))
            return false;
    }
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    while (strings.getPosition() * 8u + strings.getBitPos()
           < source.stringEndBit) {
        if (strings.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit
        || !strings.isGood()
        || strings.getPosition() * 8u + strings.getBitPos()
            != source.stringEndBit)
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle owner = handles.getHandle();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood() && owner.rawCode == DRW::DwgSoftPointer
        && owner.ref64 == kOwnerHandle
        && handles.getPosition() * 8u + handles.getBitPos() == totalBits;
}

bool parse(DRW_CellStyleMap& map, const CellStyleMapObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        map, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "CELLSTYLEMAP parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const CellStyleMapObject valid = makeValidCellStyleMap();
    DRW_CellStyleMap map;
    if (!parse(map, valid) || map.m_cellStyles.size() != 1u
        || map.handle != kObjectHandle || map.parentHandle != kOwnerHandle
        || map.m_cellStyles[0].m_name != "Title") {
        std::cerr << "valid AC1021 CELLSTYLEMAP count control failed\n";
        return 1;
    }

    const CellStyleMapObject oversized =
        makeCellStyleMap(kCellStyleCountGuard + 1u);
    std::uint64_t remainingBytes = 0u;
    std::uint64_t objectBytesAfterCount = 0u;
    if (oversized.bytes.empty()
        || !inspectCellStylesAndOwner(oversized, remainingBytes,
                                      objectBytesAfterCount)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit CELLSTYLEMAP count and complete streams; "
                  << "bytes=" << remainingBytes << " object-bytes="
                  << objectBytesAfterCount << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(map, malformed,
                                          oversized.handleBits)
        || malformed.isGood() || !DwgBlockOwnershipTestAccess::cleared(map)) {
        std::cerr << "over-limit AC1021 CELLSTYLEMAP count was not "
                  << "refused/reset\n";
        return 3;
    }

    if (!parse(map, valid) || map.m_cellStyles.size() != 1u
        || map.handle != kObjectHandle || map.parentHandle != kOwnerHandle
        || map.m_cellStyles[0].m_id != 1
        || map.m_cellStyles[0].m_styleClass != 2
        || map.m_cellStyles[0].m_name != "Title") {
        std::cerr << "corrected AC1021 CELLSTYLEMAP same-instance retry failed\n";
        return 4;
    }

    std::cout << "AC1021 generated CELLSTYLEMAP count "
              << (kCellStyleCountGuard + 1u) << " exceeds the reader guard "
              << kCellStyleCountGuard << " with " << remainingBytes
              << " bytes and " << objectBytesAfterCount
              << " object bytes available; complete style and name runs, "
                 "owner reference, reset/retry PASS\n";
    return 0;
}
