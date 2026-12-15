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
#include "support/dwg_count_reference_fixture.h"

class FieldCodecProbe final : public DRW_Field {
public:
    using DRW_Field::encodeDwg;
    using DRW_Field::parseDwg;
};

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(FieldCodecProbe& field, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return field.DRW_TableEntry::parseDwg(
            DRW::AC1021, &body, &strings, handleBits);
    }

    static bool parse(FieldCodecProbe& field, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return field.parseDwg(DRW::AC1021, &input, handleBits);
    }

    static std::uint32_t objectSize(const FieldCodecProbe& field) {
        return field.objSize;
    }

    static bool cleared(const FieldCodecProbe& field) {
        return field.handle == 0u && field.parentHandle == 0u
            && field.xDictHandle == 0u && field.reactorHandles.empty()
            && field.m_evaluatorId.empty() && field.m_fieldCode.empty()
            && field.m_childHandles.empty() && field.m_objectHandles.empty()
            && !field.hasCompleteDwgPayload();
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1021;
constexpr std::uint32_t kHandleCountGuard = 100000u;
constexpr std::uint32_t kObjectHandle = 0x1000u;
constexpr std::uint32_t kParentHandle = 0xA200u;
constexpr std::uint32_t kFirstChildHandle = 0x20000u;
constexpr std::uint32_t kFirstObjectReference = 0x80000u;

struct FieldObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t childCount {0u};
    std::uint32_t objectCount {0u};
    std::uint64_t bodyEndBit {0u};
    std::uint64_t stringStartBit {0u};
    std::uint64_t stringEndBit {0u};
    std::uint64_t handleStartBit {0u};
    std::uint64_t bodyTailBitCount {0u};
    std::vector<std::uint8_t> bodyTail;
};

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    return dwgCountReferenceFixture::makeReference(role, value, role);
}

void appendBits(dwgBufferW& destination, const dwgBufferW& source,
                std::uint64_t first = 0u,
                std::uint64_t last = std::numeric_limits<std::uint64_t>::max()) {
    if (last == std::numeric_limits<std::uint64_t>::max())
        last = source.bitCount();
    for (std::uint64_t bit = first; bit < last; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

FieldCodecProbe makeFieldSource() {
    FieldCodecProbe field;
    field.handle = kObjectHandle;
    field.parentHandle = kParentHandle;
    field.setDwgCommonObjectState(0, 1u, false);
    field.m_evaluatorId = "AcObjProp";
    field.m_fieldCode = "%<\\AcVar CustomField>%";
    field.m_evaluationStatusFlags = 2;
    field.m_value.m_dataType = 2;
    field.m_value.m_value.addDouble(140, 23.5);
    field.m_valueString = "23.5";
    field.m_valueStringLength = 4;
    field.m_childHandles = {kFirstChildHandle};
    field.m_objectHandles = {kFirstObjectReference};
    return field;
}

bool makeFieldObject(std::uint32_t childCount, std::uint32_t objectCount,
                     FieldObject& result) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    FieldCodecProbe source = makeFieldSource();
    dwgBufferW sourceBody(&codec), strings(&codec), unusedHandles(&codec);
    if (!source.encodeDwg(kVersion, &sourceBody, &strings, &unusedHandles))
        return false;

    dwgBuffer sourceBodyReader(sourceBody.data().data(), sourceBody.size(),
                               &codec);
    if (sourceBodyReader.getBitLong() != 1
        || sourceBodyReader.getBitLong() != 1
        || !sourceBodyReader.isGood())
        return false;
    const std::uint64_t tailStartBit =
        sourceBodyReader.getPosition() * 8u + sourceBodyReader.getBitPos();

    dwgBufferW body(&codec);
    body.putBitLong(static_cast<std::int32_t>(childCount));
    body.putBitLong(static_cast<std::int32_t>(objectCount));
    appendBits(body, sourceBody, tailStartBit);
    if (!body.isGood())
        return false;

    dwgBufferW handles(&codec);
    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    for (std::uint32_t index = 0u; index < childCount; ++index)
        handles.putHandle(reference(
            DRW::DwgHardOwnership, kFirstChildHandle + index));
    for (std::uint32_t index = 0u; index < objectCount; ++index)
        handles.putHandle(reference(
            DRW::DwgSoftPointer, kFirstObjectReference + index));

    dwgBufferW object(&codec);
    object.putObjType(kVersion, 1u); // direct-parser control; dispatch excluded
    const std::size_t objectSizeBit = object.bitCount();
    object.putRawLong32(0u);
    object.putHandle(reference(0u, kObjectHandle));
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();

    result.childCount = childCount;
    result.objectCount = objectCount;
    result.bodyEndBit = object.bitCount();
    result.bodyTailBitCount = sourceBody.bitCount() - tailStartBit;
    dwgBufferW bodyTail(&codec);
    appendBits(bodyTail, sourceBody, tailStartBit);
    if (!bodyTail.isGood())
        return false;
    result.bodyTail = bodyTail.data();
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
        return false;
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
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    result.bytes = object.data();
    return true;
}

std::uint32_t expectedHandle(std::uint32_t index, bool child) {
    return (child ? kFirstChildHandle : kFirstObjectReference) + index;
}

bool inspectCountsAndHandleRuns(const FieldObject& source,
                                std::uint64_t& remainingBytes,
                                std::uint64_t& objectBytesAfterCounts) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    FieldCodecProbe common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits))
        return false;

    const std::uint32_t objectSize =
        DwgBlockOwnershipTestAccess::objectSize(common);
    std::uint64_t stringStart = 0u;
    std::uint64_t stringEnd = 0u;
    if (!body.isGood() || objectSize != source.handleStartBit
        || source.stringStartBit != source.bodyEndBit
        || !strings.getR2007StringStreamBounds(objectSize, stringStart,
                                               stringEnd)
        || stringStart != source.stringStartBit
        || stringEnd != source.stringEndBit)
        return false;

    if (strings.getVariableText(kVersion, false) != "AcObjProp"
        || strings.getVariableText(kVersion, false)
            != "%<\\AcVar CustomField>%")
        return false;

    const std::int32_t children = body.getBitLong();
    const std::int32_t objects = body.getBitLong();
    const std::uint64_t countsEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    if (!body.isGood()
        || children != static_cast<std::int32_t>(source.childCount)
        || objects != static_cast<std::int32_t>(source.objectCount)
        || countsEndBit >= source.bodyEndBit
        || source.bodyEndBit - countsEndBit < source.bodyTailBitCount
        || remainingBytes < source.childCount + source.objectCount
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits
            != static_cast<std::uint64_t>(source.bytes.size()) * 8u)
        return false;
    objectBytesAfterCounts = (source.bodyEndBit - countsEndBit) / 8u;

    for (std::uint64_t bit = 0u; bit < source.bodyTailBitCount; ++bit) {
        const std::uint8_t expected = static_cast<std::uint8_t>(
            (source.bodyTail[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        if (body.getBit() != expected || !body.isGood())
            return false;
    }

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    if (!handles.isGood() || parent.rawCode != DRW::DwgSoftPointer
        || parent.ref64 != kParentHandle)
        return false;
    const auto checkRun = [&handles](std::uint32_t count, bool child) {
        const std::uint8_t expectedRole = child ? DRW::DwgHardOwnership
                                                : DRW::DwgSoftPointer;
        for (std::uint32_t index = 0u; index < count; ++index) {
            const dwgHandle value = handles.getOffsetHandle(kObjectHandle);
            if (!handles.isGood() || value.rawCode != expectedRole
                || value.ref64 != expectedHandle(index, child))
                return false;
        }
        return true;
    };
    if (!checkRun(source.childCount, true)
        || !checkRun(source.objectCount, false))
        return false;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood()
        && handles.getPosition() * 8u + handles.getBitPos() == totalBits;
}

bool parse(FieldCodecProbe& field, const FieldObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        field, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "FIELD parser rejected generated control\n";
    return parsed && input.isGood();
}

bool validFieldMatches(const FieldCodecProbe& field) {
    return field.handle == kObjectHandle
        && field.parentHandle == kParentHandle
        && field.m_evaluatorId == "AcObjProp"
        && field.m_fieldCode == "%<\\AcVar CustomField>%"
        && field.m_childHandles
            == std::vector<std::uint32_t>{kFirstChildHandle}
        && field.m_objectHandles
            == std::vector<std::uint32_t>{kFirstObjectReference}
        && field.hasCompleteDwgPayload();
}

} // namespace

int main() {
    const dwgHandle zeroReference = reference(DRW::DwgHardPointer, 0u);
    if (zeroReference.code != DRW::DwgHardPointer || zeroReference.size != 0u
        || zeroReference.ref != 0u || zeroReference.ref64 != 0u) {
        std::cerr << "FIELD retained zero-reference fixture control failed\n";
        return 99;
    }

    FieldObject valid;
    if (!makeFieldObject(1u, 1u, valid)) {
        std::cerr << "valid AC1021 FIELD handle-count control did not build\n";
        return 1;
    }
    FieldCodecProbe field;
    if (!parse(field, valid) || !validFieldMatches(field)) {
        std::cerr << "valid AC1021 FIELD child/object references did not parse\n";
        return 2;
    }

    const FieldObject childOverflow =
        [&]() { FieldObject result; (void)makeFieldObject(
            kHandleCountGuard + 1u, 1u, result); return result; }();
    std::uint64_t childRemainingBytes = 0u;
    std::uint64_t childObjectBytes = 0u;
    if (childOverflow.bytes.empty()
        || !inspectCountsAndHandleRuns(childOverflow, childRemainingBytes,
                                       childObjectBytes)) {
        std::cerr << "independent FIELD child-count probe rejected complete input\n";
        return 3;
    }
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformedChild(childOverflow.bytes.data(),
                             childOverflow.bytes.size(), &codec);
    if (DwgBlockOwnershipTestAccess::parse(field, malformedChild,
                                          childOverflow.handleBits)
        || malformedChild.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(field)) {
        std::cerr << "over-limit AC1021 FIELD child count was not refused/reset\n";
        return 4;
    }
    if (!parse(field, valid) || !validFieldMatches(field)) {
        std::cerr << "corrected FIELD retry after child-count refusal failed\n";
        return 5;
    }

    const FieldObject objectOverflow =
        [&]() { FieldObject result; (void)makeFieldObject(
            1u, kHandleCountGuard + 1u, result); return result; }();
    std::uint64_t objectRemainingBytes = 0u;
    std::uint64_t objectObjectBytes = 0u;
    if (objectOverflow.bytes.empty()
        || !inspectCountsAndHandleRuns(objectOverflow, objectRemainingBytes,
                                       objectObjectBytes)) {
        std::cerr << "independent FIELD object-count probe rejected complete input\n";
        return 6;
    }
    dwgBuffer malformedObject(objectOverflow.bytes.data(),
                              objectOverflow.bytes.size(), &codec);
    if (DwgBlockOwnershipTestAccess::parse(field, malformedObject,
                                          objectOverflow.handleBits)
        || malformedObject.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(field)) {
        std::cerr << "over-limit AC1021 FIELD object count was not refused/reset\n";
        return 7;
    }
    if (!parse(field, valid) || !validFieldMatches(field)) {
        std::cerr << "corrected FIELD retry after object-count refusal failed\n";
        return 8;
    }

    std::cout << "AC1021 generated FIELD child and object counts each reject "
              << (kHandleCountGuard + 1u) << " over the "
              << kHandleCountGuard << " reader ceiling; child/object controls "
              << "retain complete role-checked handle runs and "
              << childRemainingBytes << "/" << objectRemainingBytes
              << " source bytes and " << childObjectBytes << "/"
              << objectObjectBytes
              << " object bytes remain after their count pairs; reset/retry PASS\n";
    return 0;
}
