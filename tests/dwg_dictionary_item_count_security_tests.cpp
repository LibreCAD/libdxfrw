// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(DRW_Dictionary& dictionary, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return dictionary.DRW_TableEntry::parseDwg(
            DRW::AC1024, &body, &strings, handleBits);
    }

    static bool parse(DRW_Dictionary& dictionary, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return dictionary.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static std::uint32_t objectSize(const DRW_Dictionary& dictionary) {
        return dictionary.objSize;
    }

    static bool cleared(const DRW_Dictionary& dictionary) {
        return dictionary.handle == 0u && dictionary.name.empty()
            && dictionary.m_entries.empty() && dictionary.reactorHandles.empty()
            && dictionary.parentHandle == 0u && dictionary.xDictHandle == 0u
            && !dictionary.hasCompleteDwgEntries();
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kItemCountGuard = 100000u;
constexpr std::uint32_t kObjectHandle = 0x700u;
constexpr std::uint32_t kParentHandle = 0x100u;
constexpr std::uint32_t kFirstItemHandle = 0x2000u;

struct DictionaryObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t itemCount {0u};
    std::uint64_t bodyEndBit {0u};
    std::uint64_t stringStartBit {0u};
    std::uint64_t stringPayloadEndBit {0u};
    std::uint64_t stringEndBit {0u};
    std::uint64_t handleStartBit {0u};
};

std::string itemName(std::uint32_t index) {
    return "ENTRY_" + std::to_string(index);
}

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? DRW::DwgNullReference : role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    const std::uint64_t bitCount = source.bitCount();
    for (std::uint64_t bit = 0u; bit < bitCount; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

bool appendStringStream(dwgBufferW& object, const dwgBufferW& strings,
                        DictionaryObject& result) {
    result.stringStartBit = object.bitCount();
    appendBits(object, strings);
    result.stringPayloadEndBit = object.bitCount();
    std::uint64_t encodedStringBits = strings.bitCount();
    while ((encodedStringBits & 7u) != 7u) {
        object.putBit(0u);
        ++encodedStringBits;
    }
    result.stringEndBit = object.bitCount();
    const std::uint64_t highSize = encodedStringBits >> 15u;
    if (highSize > 0xFFFFu)
        return false;
    if (highSize != 0u) {
        object.putRawShort16(static_cast<std::uint16_t>(highSize));
        object.putRawShort16(static_cast<std::uint16_t>(
            (encodedStringBits & 0x7FFFu) | 0x8000u));
    } else {
        object.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    }
    object.putBit(1u);
    object.alignToByte();
    return object.isGood();
}

DictionaryObject makeDictionary(std::uint32_t itemCount) {
    dwgBufferW object;
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;

    body.putBitLong(static_cast<std::int32_t>(itemCount));
    body.putBitShort(0); // cloning mode
    body.putRawChar8(0u); // hard-owner flag
    for (std::uint32_t index = 0u; index < itemCount; ++index)
        strings.putVariableText(kVersion, itemName(index));

    object.putObjType(kVersion, DRW_Dictionary::kDwgFixedType);
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // EED terminator
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();

    DictionaryObject result;
    result.itemCount = itemCount;
    result.bodyEndBit = object.bitCount();
    if (!appendStringStream(object, strings, result))
        return {};
    result.handleStartBit = object.bitCount();

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    for (std::uint32_t index = 0u; index < itemCount; ++index) {
        handles.putHandle(reference(DRW::DwgSoftOwnership,
                                    kFirstItemHandle + index));
    }
    handles.alignToByte();
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    result.bytes = object.data();
    return result;
}

bool inspectItemsAndHandles(const DictionaryObject& source,
                            std::uint64_t& remainingBytes,
                            std::uint64_t& objectBytesAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_Dictionary common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits))
        return false;

    const std::uint32_t objectSize =
        DwgBlockOwnershipTestAccess::objectSize(common);
    std::uint64_t stringStartBit = 0u;
    std::uint64_t stringEndBit = 0u;
    if (!body.isGood() || objectSize != source.handleStartBit
        || source.bodyEndBit > source.stringStartBit
        || source.stringStartBit != source.bodyEndBit
        || !strings.getR2007StringStreamBounds(objectSize, stringStartBit,
                                               stringEndBit)
        || stringStartBit != source.stringStartBit
        || stringEndBit != source.stringEndBit)
        return false;

    const std::int32_t count = body.getBitLong();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    if (!body.isGood()
        || count != static_cast<std::int32_t>(kItemCountGuard + 1u)
        || source.itemCount != kItemCountGuard + 1u
        || countEndBit >= source.bodyEndBit
        || source.bodyEndBit - countEndBit < 10u
        || remainingBytes < source.itemCount
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits
            != static_cast<std::uint64_t>(source.bytes.size()) * 8u)
        return false;
    objectBytesAfterCount = (source.bodyEndBit - countEndBit) / 8u;

    if (body.getBitShort() != 0 || body.getRawChar8() != 0u)
        return false;
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit)
        return false;

    if (strings.getPosition() * 8u + strings.getBitPos() != stringStartBit)
        return false;
    for (std::uint32_t index = 0u; index < source.itemCount; ++index) {
        if (strings.getVariableText(kVersion, false) != itemName(index))
            return false;
    }
    if (!strings.isGood()
        || strings.getPosition() * 8u + strings.getBitPos()
            != source.stringPayloadEndBit)
        return false;
    while (strings.getPosition() * 8u + strings.getBitPos() < stringEndBit) {
        if (strings.getBit() != 0u)
            return false;
    }
    if (!strings.isGood()
        || strings.getPosition() * 8u + strings.getBitPos() != stringEndBit)
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    if (!handles.isGood() || parent.rawCode != DRW::DwgSoftPointer
        || parent.ref64 != kParentHandle)
        return false;
    for (std::uint32_t index = 0u; index < source.itemCount; ++index) {
        const dwgHandle item = handles.getHandle();
        if (!handles.isGood() || item.rawCode != DRW::DwgSoftOwnership
            || item.ref64 != kFirstItemHandle + index)
            return false;
    }
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood()
        && handles.getPosition() * 8u + handles.getBitPos() == totalBits;
}

bool parse(DRW_Dictionary& dictionary, const DictionaryObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        dictionary, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "DICTIONARY parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const DictionaryObject valid = makeDictionary(1u);
    DRW_Dictionary dictionary;
    if (!parse(dictionary, valid) || !dictionary.hasCompleteDwgEntries()
        || dictionary.m_entries.size() != 1u
        || dictionary.m_entries[0].m_name != itemName(0u)
        || dictionary.m_entries[0].m_handle != kFirstItemHandle) {
        std::cerr << "valid AC1024 DICTIONARY item-count control failed\n";
        return 1;
    }

    const DictionaryObject oversized =
        makeDictionary(kItemCountGuard + 1u);
    std::uint64_t remainingBytes = 0u;
    std::uint64_t objectBytesAfterCount = 0u;
    if (oversized.bytes.empty()
        || !inspectItemsAndHandles(oversized, remainingBytes,
                                   objectBytesAfterCount)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit DICTIONARY item count and full streams; "
                  << "bytes=" << remainingBytes << " object-bytes="
                  << objectBytesAfterCount << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(dictionary, malformed,
                                          oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(dictionary)) {
        std::cerr << "over-limit AC1024 DICTIONARY item count was not "
                  << "refused/reset\n";
        return 3;
    }

    if (!parse(dictionary, valid) || !dictionary.hasCompleteDwgEntries()
        || dictionary.m_entries.size() != 1u
        || dictionary.m_entries[0].m_name != itemName(0u)
        || dictionary.m_entries[0].m_handle != kFirstItemHandle) {
        std::cerr << "corrected AC1024 DICTIONARY same-instance retry failed\n";
        return 4;
    }

    std::cout << "AC1024 generated DICTIONARY item count "
              << (kItemCountGuard + 1u) << " exceeds the reader guard "
              << kItemCountGuard << " with " << remainingBytes
              << " bytes and " << objectBytesAfterCount
              << " object bytes available; complete name and handle runs; "
                 "reset/retry PASS\n";
    return 0;
}
