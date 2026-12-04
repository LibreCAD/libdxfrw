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
    static bool parseCommon(DRW_Group& group, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return group.DRW_TableEntry::parseDwg(DRW::AC1024, &body, &strings,
                                              handleBits);
    }

    static bool parse(DRW_Group& group, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return group.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static bool cleared(const DRW_Group& group) {
        return group.handle == 0u && group.name.empty()
            && group.m_description.empty() && group.m_entityHandles.empty()
            && group.reactorHandles.empty() && group.parentHandle == 0u
            && group.xDictHandle == 0u
            && !group.hasCompleteDwgEntityHandles();
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kHandleCountGuard = 100000u;
constexpr std::uint32_t kGroupHandle = 0x400u;
constexpr std::uint32_t kParentHandle = 0x100u;
constexpr std::uint32_t kFirstMemberHandle = 0x1000u;
constexpr char kDescription[] = "GENERATED_SECURITY_GROUP";

struct GroupObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t handleCount {0u};
    std::uint64_t countEndBit {0u};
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

GroupObject makeGroup(std::uint32_t handleCount) {
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;

    body.putObjType(kVersion, DRW_Group::kDwgFixedType);
    body.putFixedHandle(0u, 2u, kGroupHandle);
    body.putBitShort(0u); // EED terminator
    body.putBitLong(0); // no reactors
    body.putBit(0u); // XDictionary handle is present in the handle stream

    strings.putVariableText(kVersion, kDescription);
    body.putBitShort(0u); // named group
    body.putBitShort(1u); // selectable
    body.putBitLong(static_cast<std::int32_t>(handleCount));
    const std::uint64_t countEndBit = body.bitCount();
    body.alignToByte();
    appendStringStream(body, strings);

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    handles.putHandle(reference(DRW::DwgNullReference, 0u)); // XDictionary
    for (std::uint32_t index = 0u; index < handleCount; ++index) {
        handles.putHandle(reference(DRW::DwgHardPointer,
                                    kFirstMemberHandle + index));
    }
    handles.alignToByte();

    GroupObject result;
    result.bytes = body.data();
    result.bytes.insert(result.bytes.end(), handles.data().begin(),
                        handles.data().end());
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    result.handleCount = handleCount;
    result.countEndBit = countEndBit;
    return result;
}

bool inspectCountAndMembers(const GroupObject& source,
                            std::uint64_t& remainingBytes,
                            std::uint64_t& objectBytesAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_Group common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits)
        || strings.getVariableText(kVersion, false) != kDescription)
        return false;

    if (body.getBitShort() != 0u || body.getBitShort() != 1u)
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
        || count != static_cast<std::int32_t>(kHandleCountGuard + 1u)
        || source.handleCount != kHandleCountGuard + 1u
        || countEndBit != source.countEndBit
        || countEndBit >= objectEndBit
        || remainingBytes < source.handleCount
        || source.handleBits % 8u != 0u)
        return false;
    objectBytesAfterCount = (objectEndBit - countEndBit) / 8u;

    dwgBuffer handles = body;
    if (!handles.setPosition(objectEndBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(objectEndBit % 8u));
    const dwgHandle parent = handles.getHandle();
    const dwgHandle xDictionary = handles.getHandle();
    if (!handles.isGood() || parent.rawCode != DRW::DwgSoftPointer
        || parent.ref64 != kParentHandle || xDictionary.ref64 != 0u)
        return false;

    for (std::uint32_t index = 0u; index < source.handleCount; ++index) {
        const dwgHandle member = handles.getHandle();
        if (!handles.isGood() || member.rawCode != DRW::DwgHardPointer
            || member.ref64 != kFirstMemberHandle + index)
            return false;
    }
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood();
}

bool parse(DRW_Group& group, const GroupObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        group, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "GROUP parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const GroupObject valid = makeGroup(0u);
    DRW_Group group;
    if (!parse(group, valid) || group.handle != kGroupHandle
        || group.m_description != kDescription
        || !group.m_entityHandles.empty()
        || !group.hasCompleteDwgEntityHandles()) {
        std::cerr << "valid AC1024 GROUP count control failed\n";
        return 1;
    }

    const GroupObject oversized = makeGroup(kHandleCountGuard + 1u);
    std::uint64_t remainingBytes = 0u;
    std::uint64_t objectBytesAfterCount = 0u;
    if (!inspectCountAndMembers(oversized, remainingBytes,
                                objectBytesAfterCount)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit GROUP count and member run; bytes="
                  << remainingBytes << " object-bytes="
                  << objectBytesAfterCount << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(group, malformed,
                                      oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(group)) {
        std::cerr << "over-limit AC1024 GROUP member count was not refused/reset\n";
        return 3;
    }

    if (!parse(group, valid) || group.handle != kGroupHandle
        || group.m_description != kDescription
        || !group.m_entityHandles.empty()
        || !group.hasCompleteDwgEntityHandles()) {
        std::cerr << "corrected AC1024 GROUP same-instance retry failed\n";
        return 4;
    }

    std::cout << "AC1024 generated GROUP member count "
              << (kHandleCountGuard + 1u) << " exceeds the reader guard "
              << kHandleCountGuard << " with " << remainingBytes
              << " bytes and " << objectBytesAfterCount
              << " object bytes available; complete handle run; reset/retry PASS\n";
    return 0;
}
