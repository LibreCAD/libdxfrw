// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(DRW_FieldList& fieldList, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return fieldList.DRW_TableEntry::parseDwg(
            DRW::AC1024, &body, &strings, handleBits);
    }

    static bool parse(DRW_FieldList& fieldList, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return fieldList.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static std::uint32_t objectSize(const DRW_FieldList& fieldList) {
        return fieldList.objSize;
    }

    static bool complete(const DRW_FieldList& fieldList) {
        return fieldList.m_dwgEntriesComplete;
    }

    static bool cleared(const DRW_FieldList& fieldList) {
        return fieldList.handle == 0u && fieldList.name.empty()
            && fieldList.m_unknown == 0 && fieldList.m_fieldHandles.empty()
            && fieldList.reactorHandles.empty()
            && fieldList.parentHandle == 0u && fieldList.xDictHandle == 0u
            && !complete(fieldList);
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kItemCountGuard = 100000u;
constexpr std::uint32_t kObjectHandle = 0x600u;
constexpr std::uint32_t kParentHandle = 0x300u;
constexpr std::uint32_t kFirstFieldHandle = 0x5000u;

struct FieldListObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t fieldCount {0u};
    std::uint64_t bodyEndBit {0u};
    std::uint64_t stringStartBit {0u};
    std::uint64_t stringEndBit {0u};
    std::uint64_t handleStartBit {0u};
};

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

void appendEmptyStringStream(dwgBufferW& object, FieldListObject& result) {
    result.stringStartBit = object.bitCount();
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    result.stringEndBit = object.bitCount();
    object.putRawShort16(7u);
    object.putBit(1u);
    object.alignToByte();
    result.handleStartBit = object.bitCount();
}

FieldListObject makeFieldList(std::uint32_t fieldCount) {
    dwgBufferW object;
    dwgBufferW body;
    dwgBufferW handles;

    body.putBitLong(static_cast<std::int32_t>(fieldCount));
    body.putBit(0u); // Unknown

    object.putObjType(kVersion, 0u); // direct parser control; dispatch is excluded
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // EED terminator
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();

    FieldListObject result;
    result.fieldCount = fieldCount;
    result.bodyEndBit = object.bitCount();
    appendEmptyStringStream(object, result);

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    for (std::uint32_t index = 0u; index < fieldCount; ++index) {
        handles.putHandle(reference(DRW::DwgSoftPointer,
                                    kFirstFieldHandle + index));
    }
    handles.alignToByte();
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    result.bytes = object.data();
    return result;
}

bool inspectHandlesAndCount(const FieldListObject& source,
                            std::uint64_t& remainingBytes,
                            std::uint64_t& bodyTailBitsAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_FieldList common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits))
        return false;

    const std::uint32_t objectSize =
        DwgBlockOwnershipTestAccess::objectSize(common);
    std::uint64_t stringStart = 0u;
    std::uint64_t stringEnd = 0u;
    if (!body.isGood() || objectSize != source.handleStartBit
        || source.bodyEndBit > source.stringStartBit
        || source.stringStartBit != source.bodyEndBit
        || !strings.getR2007StringStreamBounds(objectSize, stringStart,
                                               stringEnd)
        || stringStart != source.stringStartBit
        || stringEnd != source.stringEndBit
        || source.handleStartBit - source.stringEndBit != 17u) {
        std::cerr << "FIELDLIST frame probe mismatch: object=" << objectSize
                  << " handle-start=" << source.handleStartBit
                  << " body-end=" << source.bodyEndBit
                  << " string-start=" << source.stringStartBit << '/'
                  << stringStart << " string-end=" << source.stringEndBit
                  << '/' << stringEnd << " footer-bits="
                  << (source.handleStartBit - source.stringEndBit) << '\n';
        return false;
    }

    const std::int32_t count = body.getBitLong();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    if (!body.isGood()
        || count != static_cast<std::int32_t>(kItemCountGuard + 1u)
        || source.fieldCount != kItemCountGuard + 1u
        || countEndBit >= source.bodyEndBit
        || source.bodyEndBit - countEndBit != 7u
        || remainingBytes < source.fieldCount
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits != totalBits)
        return false;
    bodyTailBitsAfterCount = source.bodyEndBit - countEndBit;

    if (body.getBit())
        return false;
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit) {
        std::cerr << "FIELDLIST body tail mismatch pos="
                  << (body.getPosition() * 8u + body.getBitPos()) << '\n';
        return false;
    }

    if (strings.getPosition() * 8u + strings.getBitPos() != stringStart) {
        std::cerr << "FIELDLIST string start mismatch pos="
                  << (strings.getPosition() * 8u + strings.getBitPos()) << '\n';
        return false;
    }
    while (strings.getPosition() * 8u + strings.getBitPos() < stringEnd) {
        if (strings.getBit() != 0u)
            return false;
    }
    if (!strings.isGood()
        || strings.getPosition() * 8u + strings.getBitPos() != stringEnd) {
        std::cerr << "FIELDLIST string end mismatch pos="
                  << (strings.getPosition() * 8u + strings.getBitPos()) << '\n';
        return false;
    }

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    if (!handles.isGood() || parent.rawCode != DRW::DwgSoftPointer
        || parent.ref64 != kParentHandle) {
        std::cerr << "FIELDLIST parent mismatch code="
                  << static_cast<int>(parent.rawCode) << " ref="
                  << parent.ref64 << '\n';
        return false;
    }
    for (std::uint32_t index = 0u; index < source.fieldCount; ++index) {
        const dwgHandle field = handles.getHandle();
        if (!handles.isGood() || field.rawCode != DRW::DwgSoftPointer
            || field.ref64 != static_cast<std::uint64_t>(
                kFirstFieldHandle + index))
            return false;
    }
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood()
        && handles.getPosition() * 8u + handles.getBitPos() == totalBits;
}

bool parse(DRW_FieldList& fieldList, const FieldListObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        fieldList, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "FIELDLIST parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const FieldListObject valid = makeFieldList(1u);
    DRW_FieldList fieldList;
    if (!parse(fieldList, valid)
        || !DwgBlockOwnershipTestAccess::complete(fieldList)
        || fieldList.m_fieldHandles.size() != 1u
        || fieldList.m_fieldHandles[0] != kFirstFieldHandle) {
        std::cerr << "valid AC1024 FIELDLIST count control failed\n";
        return 1;
    }

    const FieldListObject oversized = makeFieldList(kItemCountGuard + 1u);
    std::uint64_t remainingBytes = 0u;
    std::uint64_t bodyTailBitsAfterCount = 0u;
    if (!inspectHandlesAndCount(oversized, remainingBytes,
                                bodyTailBitsAfterCount)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit FIELDLIST count and complete handle stream; "
                  << "remaining-bytes=" << remainingBytes << " body-tail-bits="
                  << bodyTailBitsAfterCount << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(fieldList, malformed,
                                          oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(fieldList)) {
        std::cerr << "over-limit FIELDLIST count did not refuse/reset\n";
        return 3;
    }
    if (!parse(fieldList, valid)
        || !DwgBlockOwnershipTestAccess::complete(fieldList)
        || fieldList.m_fieldHandles.size() != 1u
        || fieldList.m_fieldHandles[0] != kFirstFieldHandle) {
        std::cerr << "corrected FIELDLIST same-object retry failed\n";
        return 4;
    }

    std::cout << "AC1024 generated FIELDLIST count " << oversized.fieldCount
              << " exceeds the reader guard " << kItemCountGuard << " with "
              << remainingBytes << " source bytes remaining at the count, "
              << bodyTailBitsAfterCount << " body tail bits and all "
              << oversized.fieldCount << " soft-pointer handles present; "
              << "reset/retry PASS\n";
    return 0;
}
