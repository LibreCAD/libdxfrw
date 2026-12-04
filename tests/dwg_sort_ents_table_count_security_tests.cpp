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
    static bool parseCommon(DRW_SortEntsTable& table, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return table.DRW_TableEntry::parseDwg(
            DRW::AC1024, &body, &strings, handleBits);
    }

    static bool parse(DRW_SortEntsTable& table, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return table.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static std::uint32_t objectSize(const DRW_SortEntsTable& table) {
        return table.objSize;
    }

    static bool complete(const DRW_SortEntsTable& table) {
        return table.m_dwgEntriesComplete;
    }

    static bool cleared(const DRW_SortEntsTable& table) {
        return table.handle == 0u && table.name.empty()
            && table.m_sortHandles.empty() && table.m_entityHandles.empty()
            && table.m_blockOwnerHandle == DRW::NoHandle
            && table.reactorHandles.empty() && table.parentHandle == 0u
            && table.xDictHandle == 0u && !complete(table);
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kEntryCountGuard = 100000u;
constexpr std::uint32_t kObjectHandle = 0x600u;
constexpr std::uint32_t kParentHandle = 0x300u;
constexpr std::uint32_t kBlockOwnerHandle = 0x400u;
constexpr std::uint32_t kFirstSortHandle = 0x5000u;
constexpr std::uint32_t kFirstEntityHandle = 0x20000u;

struct SortEntsObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t entryCount {0u};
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

void appendEmptyStringStream(dwgBufferW& object, SortEntsObject& result) {
    result.stringStartBit = object.bitCount();
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    result.stringEndBit = object.bitCount();
    object.putRawShort16(7u);
    object.putBit(1u);
    object.alignToByte();
    result.handleStartBit = object.bitCount();
}

SortEntsObject makeSortEnts(std::uint32_t entryCount) {
    dwgBufferW object;
    dwgBufferW body;
    dwgBufferW handles;

    body.putBitLong(static_cast<std::int32_t>(entryCount));
    for (std::uint32_t index = 0u; index < entryCount; ++index) {
        // ODA §20.4.93 places each CODE 0 sort handle in the main bitstream.
        body.putHandle(reference(DRW::DwgNullReference,
                                kFirstSortHandle + index));
    }

    object.putObjType(kVersion, 0u); // direct parser control; dispatch excluded
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // EED terminator
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();

    SortEntsObject result;
    result.entryCount = entryCount;
    result.bodyEndBit = object.bitCount();
    appendEmptyStringStream(object, result);

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    handles.putHandle(reference(DRW::DwgSoftPointer, kBlockOwnerHandle));
    for (std::uint32_t index = 0u; index < entryCount; ++index) {
        handles.putHandle(reference(DRW::DwgSoftPointer,
                                    kFirstEntityHandle + index));
    }
    handles.alignToByte();
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    result.bytes = object.data();
    return result;
}

bool inspectSortHandlesAndRefs(const SortEntsObject& source,
                               std::uint64_t& remainingBytes) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_SortEntsTable common;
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
        || stringEnd != source.stringEndBit)
        return false;

    const std::int32_t count = body.getBitLong();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    if (!body.isGood()
        || count != static_cast<std::int32_t>(kEntryCountGuard + 1u)
        || source.entryCount != kEntryCountGuard + 1u
        || countEndBit >= source.bodyEndBit
        || source.bodyEndBit - countEndBit < source.entryCount * 16u
        || remainingBytes < source.entryCount
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits != totalBits)
        return false;

    for (std::uint32_t index = 0u; index < source.entryCount; ++index) {
        const dwgHandle sort = body.getOffsetHandle(kObjectHandle);
        if (!body.isGood() || sort.rawCode != DRW::DwgNullReference
            || sort.ref64 != static_cast<std::uint64_t>(
                kFirstSortHandle + index))
            return false;
    }
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit)
        return false;

    if (strings.getPosition() * 8u + strings.getBitPos() != stringStart)
        return false;
    while (strings.getPosition() * 8u + strings.getBitPos() < stringEnd) {
        if (strings.getBit() != 0u)
            return false;
    }
    if (!strings.isGood()
        || strings.getPosition() * 8u + strings.getBitPos() != stringEnd)
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    const dwgHandle owner = handles.getHandle();
    if (!handles.isGood() || parent.rawCode != DRW::DwgSoftPointer
        || parent.ref64 != kParentHandle
        || owner.rawCode != DRW::DwgSoftPointer
        || owner.ref64 != kBlockOwnerHandle)
        return false;
    for (std::uint32_t index = 0u; index < source.entryCount; ++index) {
        const dwgHandle entity = handles.getHandle();
        if (!handles.isGood() || entity.rawCode != DRW::DwgSoftPointer
            || entity.ref64 != static_cast<std::uint64_t>(
                kFirstEntityHandle + index))
            return false;
    }
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood()
        && handles.getPosition() * 8u + handles.getBitPos() == totalBits;
}

bool parse(DRW_SortEntsTable& table, const SortEntsObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        table, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "SORTENTSTABLE parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const SortEntsObject valid = makeSortEnts(1u);
    DRW_SortEntsTable table;
    if (!parse(table, valid)
        || !DwgBlockOwnershipTestAccess::complete(table)
        || table.m_sortHandles.size() != 1u
        || table.m_sortHandles[0] != kFirstSortHandle
        || table.m_entityHandles.size() != 1u
        || table.m_entityHandles[0] != kFirstEntityHandle
        || table.m_blockOwnerHandle != kBlockOwnerHandle) {
        std::cerr << "valid AC1024 SORTENTSTABLE count control failed\n";
        return 1;
    }

    const SortEntsObject oversized = makeSortEnts(kEntryCountGuard + 1u);
    std::uint64_t remainingBytes = 0u;
    if (!inspectSortHandlesAndRefs(oversized, remainingBytes)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit SORTENTSTABLE count and complete streams; "
                  << "remaining-bytes=" << remainingBytes << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(table, malformed,
                                          oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(table)) {
        std::cerr << "over-limit SORTENTSTABLE count did not refuse/reset\n";
        return 3;
    }
    if (!parse(table, valid)
        || !DwgBlockOwnershipTestAccess::complete(table)
        || table.m_sortHandles.size() != 1u
        || table.m_sortHandles[0] != kFirstSortHandle
        || table.m_entityHandles.size() != 1u
        || table.m_entityHandles[0] != kFirstEntityHandle
        || table.m_blockOwnerHandle != kBlockOwnerHandle) {
        std::cerr << "corrected SORTENTSTABLE same-object retry failed\n";
        return 4;
    }

    std::cout << "AC1024 generated SORTENTSTABLE count " << oversized.entryCount
              << " exceeds the reader guard " << kEntryCountGuard << " with "
              << remainingBytes << " source bytes remaining at the count and "
              << "all sort handles, owner reference and soft-pointer entity "
              << "handles present; reset/retry PASS\n";
    return 0;
}
