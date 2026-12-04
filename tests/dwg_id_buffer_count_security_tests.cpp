// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class TestableIdBuffer final : public DRW_IDBuffer {
public:
    using DRW_IDBuffer::parseDwg;
};

class DwgIdBufferCountTestAccess {
public:
    static bool parse(TestableIdBuffer& idBuffer, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return idBuffer.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static bool cleared(const DRW_IDBuffer& idBuffer) {
        return idBuffer.handle == 0u && idBuffer.classVersion == 0
            && idBuffer.objIds.empty() && idBuffer.parentHandle == 0u
            && idBuffer.reactorHandles.empty() && idBuffer.xDictHandle == 0u;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kObjectIdLimit = 100000u;
constexpr std::uint32_t kObjectHandle = 0xA100u;
constexpr std::uint32_t kParentHandle = 0xA200u;
constexpr std::uint32_t kFirstObjectId = 0x10000u;

struct IdBufferObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t idCount {0u};
    std::uint64_t countStartBit {0u};
    std::uint64_t countEndBit {0u};
    std::uint64_t handleStartBit {0u};
};

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? DRW::DwgNullReference : role;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendEmptyStringStream(dwgBufferW& object) {
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    object.putRawShort16(7u);
    object.putBit(1u); // R2007+ bounded string stream.
    object.alignToByte();
}

IdBufferObject makeIdBuffer(std::uint32_t idCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW object(&codec), handles(&codec);

    object.putObjType(kVersion, DRW_IDBuffer::kDwgClassNum);
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // no extension dictionary handle follows.
    object.putRawChar8(0u); // IDBUFFER class version.

    IdBufferObject result;
    result.idCount = idCount;
    result.countStartBit = object.bitCount();
    object.putBitLong(static_cast<std::int32_t>(idCount));
    result.countEndBit = object.bitCount();
    object.alignToByte();
    appendEmptyStringStream(object);
    result.handleStartBit = object.bitCount();

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    for (std::uint32_t index = 0u; index < idCount; ++index) {
        handles.putHandle(reference(DRW::DwgSoftPointer,
                                    kFirstObjectId + index));
    }
    handles.alignToByte();
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());

    if (!object.isGood() || !handles.isGood())
        return {};
    result.bytes = object.data();
    return result;
}

bool verifyCompleteHandleRun(const IdBufferObject& source) {
    if (source.idCount != kObjectIdLimit + 1u
        || source.countStartBit >= source.countEndBit
        || source.countEndBit >= source.handleStartBit
        || source.handleBits % 8u != 0u || source.bytes.empty())
        return false;

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer countReader(source.bytes.data(), source.bytes.size(), &codec);
    if (!countReader.setPosition(source.countStartBit / 8u))
        return false;
    countReader.setBitPos(static_cast<std::uint8_t>(source.countStartBit % 8u));
    if (countReader.getBitLong() != static_cast<std::int32_t>(source.idCount)
        || countReader.getPosition() * 8u + countReader.getBitPos()
               != source.countEndBit)
        return false;

    dwgBuffer handleReader(source.bytes.data(), source.bytes.size(), &codec);
    if (!handleReader.setPosition(source.handleStartBit / 8u))
        return false;
    handleReader.setBitPos(
        static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handleReader.getHandle();
    if (!handleReader.isGood() || parent.rawCode != DRW::DwgSoftPointer
        || parent.ref64 != kParentHandle)
        return false;
    for (std::uint32_t index = 0u; index < source.idCount; ++index) {
        const dwgHandle id = handleReader.getHandle();
        if (!handleReader.isGood() || id.rawCode != DRW::DwgSoftPointer
            || id.ref64 != kFirstObjectId + index)
            return false;
    }
    const std::uint64_t expectedEnd = source.handleStartBit + source.handleBits;
    return handleReader.isGood()
        && handleReader.getPosition() * 8u + handleReader.getBitPos()
               == expectedEnd;
}

bool parse(TestableIdBuffer& idBuffer, const IdBufferObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    return DwgIdBufferCountTestAccess::parse(
        idBuffer, input, source.handleBits);
}

} // namespace

int main() {
    const IdBufferObject valid = makeIdBuffer(1u);
    const IdBufferObject oversized = makeIdBuffer(kObjectIdLimit + 1u);
    if (valid.bytes.empty() || oversized.bytes.empty()
        || !verifyCompleteHandleRun(oversized)) {
        std::cerr << "generated AC1024 IDBUFFER count controls are invalid\n";
        return 1;
    }

    TestableIdBuffer idBuffer;
    if (!parse(idBuffer, valid) || idBuffer.handle != kObjectHandle
        || idBuffer.classVersion != 0 || idBuffer.objIds.size() != 1u
        || idBuffer.objIds.front() != kFirstObjectId
        || idBuffer.parentHandle != kParentHandle) {
        std::cerr << "valid AC1024 IDBUFFER one-id control failed\n";
        return 2;
    }

    if (parse(idBuffer, oversized)
        || !DwgIdBufferCountTestAccess::cleared(idBuffer)) {
        std::cerr << "IDBUFFER parser did not refuse over-limit ID count and reset\n";
        return 3;
    }
    if (!parse(idBuffer, valid) || idBuffer.handle != kObjectHandle
        || idBuffer.objIds.size() != 1u
        || idBuffer.objIds.front() != kFirstObjectId) {
        std::cerr << "IDBUFFER corrected same-object retry failed\n";
        return 4;
    }

    std::cout << "AC1024 IDBUFFER complete object-ID count guard and retry: PASS "
              << "ids=" << oversized.idCount
              << " frameBytes=" << oversized.bytes.size() << "\n";
    return 0;
}
