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

class TestableTableStyle : public DRW_TableStyle {
public:
    using DRW_TableStyle::parseDwg;
};

class DwgTableStyleCountSecurityTestAccess {
public:
    static bool parse(TestableTableStyle& style, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return style.parseDwg(DRW::AC1032, &input, handleBits);
    }

    static bool cleared(const DRW_TableStyle& style) {
        return style.handle == 0u && style.name.empty()
            && style.m_name.empty() && style.m_cellStyles.empty()
            && style.parentHandle == 0u && style.reactorHandles.empty()
            && style.xDictHandle == 0u && style.m_unknownHandle == 0u
            && style.m_tableCellStyle.m_borders.empty()
            && style.m_tableCellStyle.m_id == 0
            && style.m_tableCellStyle.m_name.empty()
            && !style.m_r24PrefixPresent;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1032;
constexpr std::uint32_t kCountLimit = 100000u;
constexpr std::uint32_t kObjectHandle = 0xA100u;
constexpr std::uint32_t kParentHandle = 0xA200u;
constexpr std::uint32_t kCellOwnerHandle = 0xA300u;

struct TableStyleObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits{0u};
    std::uint32_t count{0u};
    std::uint64_t countStartBit{0u};
    std::uint64_t countEndBit{0u};
    std::uint64_t borderCountStartBit{0u};
    std::uint64_t borderCountEndBit{0u};
    std::uint64_t bodyStartBit{0u};
    std::uint64_t bodyEndBit{0u};
    std::uint64_t stringStartBit{0u};
    std::uint64_t stringEndBit{0u};
    std::uint64_t handleStartBit{0u};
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
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

std::string styleName(std::uint32_t index) {
    return "Custom_" + std::to_string(index);
}

TableStyleObject makeTableStyle(std::uint32_t count) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);

    body.putRawChar8(1u); // R24 class version.
    strings.putVariableText(kVersion, "Generated table style");
    body.putBitLong(0); // reserved field 1.
    body.putBitLong(0); // reserved field 2.
    body.putBitLong(5); // table cell-style type.
    body.putBitShort(0u); // no optional cell-style data.
    body.putBitLong(4); // table cell-style id.
    body.putBitLong(2); // table cell-style class.
    strings.putVariableText(kVersion, "Table");
    const std::uint64_t countStartInBody = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(count));
    const std::uint64_t countEndInBody = body.bitCount();
    for (std::uint32_t index = 0u; index < count; ++index) {
        const std::int32_t styleId =
            static_cast<std::int32_t>(101u + index);
        body.putBitLong(styleId); // repeated style index.
        body.putBitLong(1); // no optional style data, title type.
        body.putBitShort(0u); // no optional cell-style data.
        body.putBitLong(styleId);
        body.putBitLong(1); // data style class.
        strings.putVariableText(kVersion, styleName(index));
    }

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    handles.putHandle(reference(DRW::DwgHardOwnership, kCellOwnerHandle));
    handles.alignToByte();

    dwgBufferW object(&codec);
    object.putObjType(kVersion, DRW_TableStyle::kDwgClassNum);
    object.putHandle(reference(0u, kObjectHandle));
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // extension dictionary absent.
    object.putBit(0u); // AcDs data absent.
    TableStyleObject result;
    result.count = count;
    result.bodyStartBit = object.bitCount();
    result.countStartBit = result.bodyStartBit + countStartInBody;
    result.countEndBit = result.bodyStartBit + countEndInBody;
    appendBits(object, body);
    object.alignToByte();
    result.bodyEndBit = object.bitCount();

    strings.alignToByte();
    result.stringStartBit = object.bitCount();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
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
    object.putBit(1u); // bounded R2007+ string stream.
    object.alignToByte();
    result.handleStartBit = object.bitCount();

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

TableStyleObject makeTableStyleBorderCount(std::uint32_t borderCount,
                                           std::uint32_t emittedBorders) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);

    body.putRawChar8(1u); // R24 class version.
    strings.putVariableText(kVersion, "Generated border-count style");
    body.putBitLong(0); // reserved field 1.
    body.putBitLong(0); // reserved field 2.
    body.putBitLong(5); // table cell-style type.
    body.putBitShort(1u); // populated table cell style.
    body.putBitLong(0); // cell-style property override flags.
    body.putBitLong(0); // merge flags.

    const auto putByLayerColor = [&body]() {
        body.putBitShort(0u);
        body.putBitLong(static_cast<std::int32_t>(0xC0000000u));
        body.putRawChar8(0u);
    };
    putByLayerColor(); // background color.
    body.putBitLong(0); // content layout.
    body.putBitLong(0); // content-format property override flags.
    body.putBitLong(0); // content-format property flags.
    body.putBitLong(0); // value data type.
    body.putBitLong(0); // value unit type.
    strings.putVariableText(kVersion, "0.00");
    body.putBitDouble(0.0); // rotation.
    body.putBitDouble(1.0); // block scale.
    body.putBitLong(1); // top-left cell alignment.
    putByLayerColor(); // content color.
    body.putBitDouble(2.5); // text height.
    body.putBitShort(0u); // no margin overrides.

    const std::uint64_t borderCountStartInBody = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(borderCount));
    const std::uint64_t borderCountEndInBody = body.bitCount();
    for (std::uint32_t index = 0u; index < emittedBorders; ++index)
        body.putBitLong(0); // empty edge-flag record, no following fields.
    body.putBitLong(4); // table cell-style ID.
    body.putBitLong(2); // table cell-style class.
    strings.putVariableText(kVersion, "Table");
    body.putBitLong(0); // no custom cell styles.

    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    handles.putHandle(reference(DRW::DwgHardOwnership, kCellOwnerHandle));
    handles.putHandle(reference(DRW::DwgHardPointer, 0xA400u));
    handles.alignToByte();

    dwgBufferW object(&codec);
    object.putObjType(kVersion, DRW_TableStyle::kDwgClassNum);
    object.putHandle(reference(0u, kObjectHandle));
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // extension dictionary absent.
    object.putBit(0u); // AcDs data absent.

    TableStyleObject result;
    result.count = borderCount;
    result.bodyStartBit = object.bitCount();
    result.borderCountStartBit = result.bodyStartBit + borderCountStartInBody;
    result.borderCountEndBit = result.bodyStartBit + borderCountEndInBody;
    appendBits(object, body);
    object.alignToByte();
    result.bodyEndBit = object.bitCount();

    strings.alignToByte();
    result.stringStartBit = object.bitCount();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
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
    object.putBit(1u); // bounded R2007+ string stream.
    object.alignToByte();
    result.handleStartBit = object.bitCount();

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

bool verifyGeneratedOverflow(const TableStyleObject& source) {
    if (source.count != kCountLimit + 1u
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
    if (!body.getR2007StringStreamBounds(
            static_cast<std::uint32_t>(source.handleStartBit),
            stringStartBit, stringEndBit)
        || stringStartBit != source.stringStartBit
        || stringEndBit != source.stringEndBit)
        return false;
    if (!body.setPosition(source.countStartBit / 8u))
        return false;
    body.setBitPos(static_cast<std::uint8_t>(source.countStartBit % 8u));
    if (body.getBitLong() != static_cast<std::int32_t>(source.count)
        || body.getPosition() * 8u + body.getBitPos() != source.countEndBit)
        return false;

    for (std::uint32_t index = 0u; index < source.count; ++index) {
        const std::int32_t expectedId =
            static_cast<std::int32_t>(101u + index);
        if (body.getBitLong() != expectedId || body.getBitLong() != 1
            || body.getBitShort() != 0u || body.getBitLong() != expectedId
            || body.getBitLong() != 1 || !body.isGood())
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
    if (strings.getVariableText(kVersion, false) != "Generated table style"
        || strings.getVariableText(kVersion, false) != "Table")
        return false;
    for (std::uint32_t index = 0u; index < source.count; ++index) {
        if (strings.getVariableText(kVersion, false) != styleName(index))
            return false;
    }
    if (!strings.isGood())
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    const dwgHandle cellOwner = handles.getHandle();
    return handles.isGood() && parent.code == DRW::DwgSoftPointer
        && parent.ref == kParentHandle
        && cellOwner.code == DRW::DwgHardOwnership
        && cellOwner.ref == kCellOwnerHandle
        && handles.getPosition() * 8u + handles.getBitPos()
            == source.handleStartBit + source.handleBits;
}

bool parse(TestableTableStyle& style, const TableStyleObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    return DwgTableStyleCountSecurityTestAccess::parse(
        style, input, source.handleBits);
}

bool readBorderCount(const TableStyleObject& source,
                     std::uint32_t expected) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    if (!input.setPosition(source.borderCountStartBit / 8u))
        return false;
    input.setBitPos(static_cast<std::uint8_t>(
        source.borderCountStartBit % 8u));
    const std::int32_t actual = input.getBitLong();
    return input.isGood() && actual == static_cast<std::int32_t>(expected)
        && input.getPosition() * 8u + input.getBitPos()
            == source.borderCountEndBit;
}

bool onlyBorderCountDiffers(const TableStyleObject& valid,
                            const TableStyleObject& malformed) {
    if (valid.bytes.size() != malformed.bytes.size()
        || valid.borderCountStartBit != malformed.borderCountStartBit
        || valid.borderCountEndBit - valid.borderCountStartBit
            != malformed.borderCountEndBit - malformed.borderCountStartBit)
        return false;
    bool changedInsideCount = false;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(valid.bytes.size()) * 8u;
    for (std::uint64_t bit = 0u; bit < totalBits; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - bit % 8u));
        const bool left = (valid.bytes[static_cast<std::size_t>(bit / 8u)]
                           & mask) != 0u;
        const bool right = (malformed.bytes[static_cast<std::size_t>(bit / 8u)]
                            & mask) != 0u;
        if (left == right)
            continue;
        if (bit < valid.borderCountStartBit
            || bit >= valid.borderCountEndBit)
            return false;
        changedInsideCount = true;
    }
    return changedInsideCount;
}

bool runBorderCountGuard() {
    const TableStyleObject valid = makeTableStyleBorderCount(6u, 6u);
    const TableStyleObject malformed = makeTableStyleBorderCount(7u, 6u);
    if (valid.bytes.empty() || malformed.bytes.empty()
        || !readBorderCount(valid, 6u) || !readBorderCount(malformed, 7u)
        || !onlyBorderCountDiffers(valid, malformed)) {
        std::cerr << "generated AC1032 TABLESTYLE border-count controls are invalid\n";
        return false;
    }

    TestableTableStyle style;
    if (!parse(style, valid) || !style.m_tableCellStyle.m_hasData
        || style.m_tableCellStyle.m_borders.size() != 6u) {
        std::cerr << "AC1032 TABLESTYLE six-border control did not parse\n";
        return false;
    }
    for (std::size_t index = 0u;
         index < style.m_tableCellStyle.m_borders.size(); ++index) {
        const DRW_TableStyleBorder& border =
            style.m_tableCellStyle.m_borders[index];
        if (border.m_edgeFlags != 0) {
            std::cerr << "AC1032 TABLESTYLE border record control mismatched\n";
            return false;
        }
    }
    if (parse(style, malformed)
        || !DwgTableStyleCountSecurityTestAccess::cleared(style)) {
        std::cerr << "AC1032 TABLESTYLE border count 7 was not refused and reset\n";
        return false;
    }
    if (!parse(style, valid) || !style.m_tableCellStyle.m_hasData
        || style.m_tableCellStyle.m_borders.size() != 6u) {
        std::cerr << "AC1032 TABLESTYLE corrected border-count retry failed\n";
        return false;
    }
    std::cout << "AC1032 TABLESTYLE border count 7 over ODA range 0-6 refused; "
                 "count-only mutation, reset and corrected same-object retry PASS\n";
    return true;
}

} // namespace

int main() {
    const TableStyleObject overLimit = makeTableStyle(kCountLimit + 1u);
    const TableStyleObject valid = makeTableStyle(3u);
    if (overLimit.bytes.empty() || valid.bytes.empty()
        || !verifyGeneratedOverflow(overLimit)) {
        std::cerr << "generated AC1032 TABLESTYLE count controls are invalid\n";
        return 1;
    }

    TestableTableStyle style;
    if (!parse(style, valid) || style.m_cellStyles.size() != 3u) {
        std::cerr << "AC1032 TABLESTYLE three-style control did not parse\n";
        return 1;
    }
    if (parse(style, overLimit)
        || !DwgTableStyleCountSecurityTestAccess::cleared(style)) {
        std::cerr << "AC1032 TABLESTYLE over-limit count was not refused and reset\n";
        return 1;
    }
    if (!parse(style, valid) || style.m_cellStyles.size() != 3u) {
        std::cerr << "AC1032 TABLESTYLE corrected same-object retry failed\n";
        return 1;
    }
    if (!runBorderCountGuard())
        return 1;

    const std::uint64_t objectBytesAfterCount =
        (overLimit.bodyEndBit - overLimit.countEndBit) / 8u;
    const std::uint64_t stringBytes =
        (overLimit.stringEndBit - overLimit.stringStartBit) / 8u;
    std::cout << "AC1032 generated TABLESTYLE count 100001 is refused at the "
                 "100000 reader ceiling; " << overLimit.bytes.size()
              << " source bytes contain " << objectBytesAfterCount
              << " object bytes after the count, " << stringBytes
              << " bounded string-data bytes and " << overLimit.handleBits
              << " handle bits; all repeated style bodies and names are "
                 "present; state reset and corrected same-object retry PASS\n";
    return 0;
}
