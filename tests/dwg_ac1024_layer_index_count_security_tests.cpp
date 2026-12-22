// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "support/dwg_extended_string_fixture.h"
#include "intern/drw_textcodec.h"

class TestableLayerIndex : public DRW_LayerIndex {
public:
    using DRW_LayerIndex::parseDwg;
};

class DwgLayerIndexCountSecurityTestAccess {
public:
    static bool parse(TestableLayerIndex& index, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return index.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static bool cleared(const DRW_LayerIndex& index) {
        return index.handle == 0u && index.entries.empty()
            && index.timestamp1 == 0u && index.timestamp2 == 0u
            && index.parentHandle == 0u && index.reactorHandles.empty()
            && index.xDictHandle == 0u;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kEntryCountLimit = 100000u;
constexpr std::uint32_t kObjectHandle = 0xA100u;
constexpr std::uint32_t kParentHandle = 0xA200u;
constexpr std::uint32_t kFirstEntryHandle = 0x10000u;

struct LayerIndexObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits{0u};
    std::uint32_t entryCount{0u};
    std::uint64_t countStartBit{0u};
    std::uint64_t countEndBit{0u};
    std::uint64_t bodyStartBit{0u};
    std::uint64_t bodyEndBit{0u};
    std::uint64_t stringStartBit{0u};
    std::uint64_t stringEndBit{0u};
    std::uint64_t handleStartBit{0u};
};

std::string layerName(std::uint32_t index) {
    return "Layer_" + std::to_string(index);
}

LayerIndexObject makeLayerIndex(
        std::uint32_t count, std::uint8_t role = DRW::DwgHardPointer) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW body(&codec), strings(&codec);

    body.putBitLong(10); // timestamp1.
    body.putBitLong(20); // timestamp2.
    const std::uint64_t countStartInBody = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(count));
    const std::uint64_t countEndInBody = body.bitCount();
    for (std::uint32_t index = 0u; index < count; ++index) {
        body.putBitLong(static_cast<std::int32_t>(index + 1u));
        strings.putVariableText(kVersion, layerName(index));
    }

    dwgBufferW object(&codec);
    object.putObjType(kVersion, DRW_LayerIndex::kDwgClassNum);
    object.putHandle(reference(0u, kObjectHandle));
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // extension dictionary absent.

    LayerIndexObject result;
    result.entryCount = count;
    result.bodyStartBit = object.bitCount();
    result.countStartBit = result.bodyStartBit + countStartInBody;
    result.countEndBit = result.bodyStartBit + countEndInBody;
    appendBits(object, body);
    object.alignToByte();
    result.bodyEndBit = object.bitCount();

    if (!appendExtendedStringStream(object, strings, result))
        return {};

    // Common object references precede the counted entry handles.
    dwgBufferW handleStream(&codec);
    handleStream.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    for (std::uint32_t index = 0u; index < count; ++index) {
        handleStream.putHandle(reference(
            role, kFirstEntryHandle + index));
    }
    handleStream.alignToByte();
    if (!handleStream.isGood() || handleStream.bitCount() > UINT32_MAX)
        return {};
    result.handleBits = static_cast<std::uint32_t>(handleStream.bitCount());
    object.putBytes(handleStream.data().data(), handleStream.size());
    if (!object.isGood())
        return {};
    result.bytes = object.data();
    return result;
}

bool verifyGeneratedOverflow(const LayerIndexObject& source) {
    if (source.entryCount != kEntryCountLimit + 1u
        || source.countStartBit >= source.countEndBit
        || source.countEndBit >= source.bodyEndBit
        || source.handleStartBit + source.handleBits
            != static_cast<std::uint64_t>(source.bytes.size()) * 8u)
        return false;
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    std::uint64_t stringStartBit = 0u;
    std::uint64_t stringEndBit = 0u;
    if (!body.getR2007StringStreamBounds(source.handleStartBit,
                                         stringStartBit, stringEndBit)
        || stringStartBit != source.stringStartBit
        || stringEndBit != source.stringEndBit
        || !body.setPosition(source.countStartBit / 8u))
        return false;
    body.setBitPos(static_cast<std::uint8_t>(source.countStartBit % 8u));
    if (body.getBitLong() != static_cast<std::int32_t>(source.entryCount)
        || body.getPosition() * 8u + body.getBitPos() != source.countEndBit)
        return false;
    for (std::uint32_t index = 0u; index < source.entryCount; ++index) {
        if (body.getBitLong() != static_cast<std::int32_t>(index + 1u)
            || !body.isGood())
            return false;
    }
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit)
        return false;

    dwgBuffer strings(source.bytes.data(), source.bytes.size(), &codec);
    if (!strings.setPosition(source.stringStartBit / 8u))
        return false;
    for (std::uint32_t index = 0u; index < source.entryCount; ++index) {
        if (strings.getVariableText(kVersion, false) != layerName(index))
            return false;
    }
    if (!strings.isGood())
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    if (!handles.isGood() || parent.code != DRW::DwgSoftPointer
        || parent.ref != kParentHandle)
        return false;
    for (std::uint32_t index = 0u; index < source.entryCount; ++index) {
        const dwgHandle entry = handles.getHandle();
        if (!handles.isGood() || entry.code != DRW::DwgHardPointer
            || entry.ref != kFirstEntryHandle + index)
            return false;
    }
    return handles.getPosition() * 8u + handles.getBitPos()
        == source.handleStartBit + source.handleBits;
}

bool parse(TestableLayerIndex& index, const LayerIndexObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    return DwgLayerIndexCountSecurityTestAccess::parse(
        index, input, source.handleBits);
}

} // namespace

int main() {
    const LayerIndexObject overLimit = makeLayerIndex(kEntryCountLimit + 1u);
    const LayerIndexObject valid = makeLayerIndex(1u);
    const LayerIndexObject wrongRole = makeLayerIndex(1u, DRW::DwgSoftPointer);
    if (overLimit.bytes.empty() || valid.bytes.empty()
        || !verifyGeneratedOverflow(overLimit)) {
        std::cerr << "generated AC1024 LAYER_INDEX count controls are invalid\n";
        return 1;
    }

    TestableLayerIndex index;
    if (!parse(index, valid) || index.entries.size() != 1u
        || index.entries.front().indexLong != 1
        || index.entries.front().name != layerName(0u)
        || index.entries.front().entryHandle != kFirstEntryHandle) {
        std::cerr << "AC1024 LAYER_INDEX one-entry control did not parse\n";
        return 1;
    }
    if (wrongRole.bytes.empty() || parse(index, wrongRole)
        || !DwgLayerIndexCountSecurityTestAccess::cleared(index)) {
        std::cerr << "LAYER_INDEX soft pointer was published as a hard pointer\n";
        return 1;
    }
    if (parse(index, overLimit)
        || !DwgLayerIndexCountSecurityTestAccess::cleared(index)) {
        std::cerr << "AC1024 LAYER_INDEX over-limit count was not refused and reset\n";
        return 1;
    }
    if (!parse(index, valid) || index.entries.size() != 1u
        || index.entries.front().entryHandle != kFirstEntryHandle) {
        std::cerr << "AC1024 LAYER_INDEX corrected same-object retry failed\n";
        return 1;
    }

    const std::uint64_t objectBytesAfterCount =
        (overLimit.bodyEndBit - overLimit.countEndBit) / 8u;
    const std::uint64_t stringBytes =
        (overLimit.stringEndBit - overLimit.stringStartBit) / 8u;
    std::cout << "AC1024 generated LAYER_INDEX count 100001 is refused at the "
                 "100000 reader ceiling; " << overLimit.bytes.size()
              << " source bytes contain " << objectBytesAfterCount
              << " object bytes after the count, " << stringBytes
              << " bounded string-data bytes and " << overLimit.handleBits
              << " handle bits; all indexed records, names and hard-pointer "
                 "references are present; state reset and corrected "
                 "same-object retry PASS\n";
    return 0;
}
