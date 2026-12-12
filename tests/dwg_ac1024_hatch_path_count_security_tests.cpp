// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <algorithm>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgwriter24.h"

class DwgBlockRecordXrefWireTestAccess {
public:
    static bool frame(dwgWriter15& writer, std::uint32_t handle,
                      std::vector<std::uint8_t>& bytes) {
        const auto found = std::find_if(
            writer.m_objectMap.begin(), writer.m_objectMap.end(),
            [handle](const auto& entry) { return entry.first == handle; });
        if (found == writer.m_objectMap.end())
            return false;
        const auto& data = writer.buffer();
        dwgBuffer frame(data.data() + found->second,
                        data.size() - found->second);
        const std::int32_t byteCount = frame.getModularShort();
        const std::size_t start = frame.getPosition();
        if (!frame.isGood() || byteCount <= 0
            || start + static_cast<std::size_t>(byteCount) + 2u
                > data.size() - found->second)
            return false;
        bytes.assign(data.begin() + found->second + start,
                     data.begin() + found->second + start + byteCount);
        return true;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr DRW::Version kDashVersion = DRW::AC1021;
constexpr std::uint32_t kPathLimit =
    static_cast<std::uint32_t>(DRW_Hatch::kMaxDxfItems);
constexpr std::uint32_t kDashLimit = kPathLimit;
constexpr std::uint32_t kGradientTextByteBudget = 16u * 1024u * 1024u;
constexpr std::uint32_t kGradientTextStopCount = 512u;
constexpr std::uint32_t kGradientTextCharsPerName =
    kGradientTextByteBudget / kGradientTextStopCount;
constexpr std::uint32_t kGradientTextUnitsPerName =
    kGradientTextCharsPerName + 1u; // Include the UTF-16 terminator.
constexpr std::uint32_t kGradientAllFieldTextEach = 16325u;
constexpr std::uint32_t kGradientAllFieldTextUnits =
    kGradientAllFieldTextEach + 1u;
constexpr std::uint32_t kGradientFinalNameBytes = 60416u;
constexpr std::uint32_t kGradientFinalNameUnits =
    kGradientFinalNameBytes + 1u;
static_assert(2u * kGradientTextStopCount * kGradientAllFieldTextEach
                  + kGradientFinalNameBytes == kGradientTextByteBudget,
              "gradient text lengths must exactly fill the aggregate budget");

struct BoundaryPaths {
    std::vector<std::uint8_t> bytes;
    std::uint64_t bitCount {0u};
    std::uint32_t pathCount {0u};
    std::uint32_t vertexCount {0u};
    std::uint32_t boundaryHandleCount {0u};
    std::vector<std::uint8_t> handleBytes;
    std::uint64_t handleBitCount {0u};
};

class TestableHatch final : public DRW_Hatch {
public:
    using DRW_Hatch::parseDwgBoundaryData;
    using DRW_Hatch::parseDwg;
    using DRW_Hatch::resetDwgState;

    bool parseCommon(DRW::Version version, dwgBuffer& input) {
        return DRW_Entity::parseDwgCommon(version, &input, 0u);
    }

    bool parseCommonStreams(DRW::Version version, dwgBuffer& body,
                            dwgBuffer& strings) {
        return DRW_Entity::parseDwg(version, &body, &strings, 0u);
    }

    bool parseBoundary(const BoundaryPaths& source,
                       DRW::Version version = kVersion) {
        if (source.bitCount
            > static_cast<std::uint64_t>(
                std::numeric_limits<std::uint32_t>::max()))
            return false;
        objSize = static_cast<std::uint32_t>(source.bitCount);
        dwgDataEndBit = source.bitCount;

        dwgBuffer input(source.bytes.data(), source.bytes.size());
        std::uint32_t totalBoundItems = 0u;
        std::vector<std::uint32_t> boundaryHandleCounts;
        bool havePixelSize = false;
        return parseDwgBoundaryData(version, &input, totalBoundItems,
                                    boundaryHandleCounts, havePixelSize);
    }
};

void expectedVertex(std::uint32_t index, double& x, double& y) {
    if (index == 0u) {
        x = 0.0;
        y = 0.0;
    } else if (index == 1u) {
        x = 1.0;
        y = 0.0;
    } else if (index == 2u) {
        x = 0.0;
        y = 1.0;
    } else {
        x = static_cast<double>(index);
        y = (index & 1u) == 0u ? 0.25 : 0.5;
    }
}

BoundaryPaths makeBoundaryPaths(std::uint32_t pathCount,
                                std::uint32_t vertexCount,
                                std::uint32_t boundaryHandleCount = 0u) {
    dwgBufferW output;
    output.putBitLong(static_cast<std::int32_t>(pathCount));
    for (std::uint32_t path = 0u; path < pathCount; ++path) {
        output.putBitLong(2); // Polyline path.
        output.putBit(0u); // No bulges.
        output.putBit(1u); // Closed.
        output.putBitLong(static_cast<std::int32_t>(vertexCount));
        for (std::uint32_t vertex = 0u; vertex < vertexCount; ++vertex) {
            double x = 0.0;
            double y = 0.0;
            expectedVertex(vertex, x, y);
            output.putRawDouble(x);
            output.putRawDouble(y);
        }
        output.putBitLong(static_cast<std::int32_t>(boundaryHandleCount));
    }

    BoundaryPaths result;
    result.bytes = output.data();
    result.bitCount = output.bitCount();
    result.pathCount = pathCount;
    result.vertexCount = vertexCount;
    result.boundaryHandleCount = boundaryHandleCount;
    dwgBufferW handles;
    for (std::uint32_t index = 0u; index < boundaryHandleCount; ++index) {
        dwgHandle reference;
        reference.code = DRW::DwgSoftPointer;
        reference.ref = 0xA00000u + index;
        reference.ref64 = reference.ref;
        for (std::uint32_t value = reference.ref; value != 0u;
             value >>= 8u)
            ++reference.size;
        handles.putHandle(reference);
    }
    handles.alignToByte();
    result.handleBytes = handles.data();
    result.handleBitCount = handles.bitCount();
    return result;
}

bool scanCompleteBoundaryBody(const BoundaryPaths& source,
                              std::uint32_t expectedPathCount,
                              std::uint32_t expectedVertexCount) {
    if (source.pathCount != expectedPathCount
        || source.vertexCount != expectedVertexCount || source.bytes.empty())
        return false;

    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong()
            != static_cast<std::int32_t>(source.pathCount))
        return false;

    for (std::uint32_t path = 0u; path < source.pathCount; ++path) {
        if (input.getBitLong() != 2 || input.getBit() || !input.getBit()
            || input.getBitLong()
                != static_cast<std::int32_t>(source.vertexCount))
            return false;
        for (std::uint32_t vertex = 0u; vertex < source.vertexCount;
             ++vertex) {
            double expectedX = 0.0;
            double expectedY = 0.0;
            expectedVertex(vertex, expectedX, expectedY);
            if (input.getRawDouble() != expectedX
                || input.getRawDouble() != expectedY)
                return false;
        }
        if (input.getBitLong()
            != static_cast<std::int32_t>(source.boundaryHandleCount))
            return false;
    }

    return input.isGood()
        && input.getPosition() * 8u + input.getBitPos() == source.bitCount;
}

bool scanCompleteBoundaryHandleRun(const BoundaryPaths& source) {
    if (source.boundaryHandleCount != kPathLimit + 1u
        || source.handleBytes.empty())
        return false;
    dwgBuffer handles(source.handleBytes.data(), source.handleBytes.size());
    for (std::uint32_t index = 0u;
         index < source.boundaryHandleCount; ++index) {
        const dwgHandle reference = handles.getHandle();
        if (!handles.isGood() || reference.code != DRW::DwgSoftPointer
            || reference.ref64 != 0xA00000u + index)
            return false;
    }
    return handles.isGood()
        && handles.getPosition() * 8u + handles.getBitPos()
               == source.handleBitCount;
}

bool containsTriangle(const TestableHatch& hatch) {
    if (hatch.loopsnum != 1 || hatch.looplist.size() != 1u
        || !hatch.looplist.front()
        || hatch.looplist.front()->objlist.size() != 1u)
        return false;
    const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(
        hatch.looplist.front()->objlist.front().get());
    return polyline != nullptr && polyline->flags == 1
        && polyline->vertlist.size() == 3u
        && polyline->vertlist[0] && polyline->vertlist[1]
        && polyline->vertlist[2]
        && polyline->vertlist[0]->x == 0.0
        && polyline->vertlist[0]->y == 0.0
        && polyline->vertlist[1]->x == 1.0
        && polyline->vertlist[1]->y == 0.0
        && polyline->vertlist[2]->x == 0.0
        && polyline->vertlist[2]->y == 1.0;
}

bool encodeDashControl(std::uint32_t dashCount,
                       std::vector<std::uint8_t>& bytes) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Hatch source;
    source.name = "ANSI31";
    source.solid = 0;
    source.scale = 1.0;
    DRW_Hatch::PatternLine line;
    line.dashList.reserve(dashCount);
    for (std::uint32_t index = 0; index < dashCount; ++index)
        line.dashList.push_back(static_cast<double>(index + 1u));
    source.patternLines.push_back(std::move(line));
    return writer.encodeEntity(&source)
        && DwgBlockRecordXrefWireTestAccess::frame(
            writer, source.handle, bytes);
}

bool encodeGradientColorControl(std::uint32_t colorCount,
                                std::vector<std::uint8_t>& bytes) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Hatch source;
    source.name = "GRADIENT-COUNT-CONTROL";
    source.solid = 1;
    source.isGradient = 1;
    source.gradColors.reserve(colorCount);
    for (std::uint32_t index = 0; index < colorCount; ++index) {
        const double value = colorCount > 1u
            ? static_cast<double>(index) / static_cast<double>(colorCount - 1u)
            : 0.0;
        source.gradColors.emplace_back(value, 0x00A6FF, 0, 0xC2u);
    }
    return writer.encodeEntity(&source)
        && DwgBlockRecordXrefWireTestAccess::frame(
            writer, source.handle, bytes);
}

bool encodeGradientTextBudgetControl(std::vector<std::uint8_t>& bytes,
                                     bool useColorBookName = false) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    const std::string gradientText(kGradientTextCharsPerName,
                                   useColorBookName ? 'B' : 'A');
    DRW_Hatch source;
    source.name = "GRADIENT-STRING-BUDGET";
    source.solid = 1;
    source.isGradient = 1;
    source.gradColors.reserve(kGradientTextStopCount);
    for (std::uint32_t index = 0; index < kGradientTextStopCount; ++index) {
        const double value = static_cast<double>(index)
            / static_cast<double>(kGradientTextStopCount - 1u);
        source.gradColors.emplace_back(
            value, 0x00A6FF, 0, 0xC2u,
            useColorBookName ? UTF8STRING() : gradientText,
            useColorBookName ? gradientText : UTF8STRING());
    }
    return writer.encodeEntity(&source)
        && DwgBlockRecordXrefWireTestAccess::frame(
            writer, source.handle, bytes);
}

bool encodeGradientAllFieldBudgetControl(std::vector<std::uint8_t>& bytes) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    const std::string colorName(kGradientAllFieldTextEach, 'C');
    const std::string colorBookName(kGradientAllFieldTextEach, 'B');
    DRW_Hatch source;
    source.name = "GRADIENT-ALL-FIELD-BUDGET";
    source.gradName = std::string(kGradientFinalNameBytes, 'G');
    source.solid = 1;
    source.isGradient = 1;
    source.gradColors.reserve(kGradientTextStopCount);
    for (std::uint32_t index = 0; index < kGradientTextStopCount; ++index) {
        const double value = static_cast<double>(index)
            / static_cast<double>(kGradientTextStopCount - 1u);
        source.gradColors.emplace_back(value, 0x00A6FF, 0, 0xC2u,
                                       colorName, colorBookName);
    }
    return writer.encodeEntity(&source)
        && DwgBlockRecordXrefWireTestAccess::frame(
            writer, source.handle, bytes);
}

bool scanDashControl(const std::vector<std::uint8_t>& bytes,
                     std::uint32_t expectedCount,
                     std::uint64_t* countStartBit = nullptr) {
    if (bytes.empty())
        return false;
    dwgBuffer input(bytes.data(), bytes.size());
    TestableHatch common;
    if (!common.parseCommon(kDashVersion, input))
        return false;
    if (input.getBitLong() != 0 || input.getBitLong() != 0
        || input.getBitDouble() != 0.0 || input.getBitDouble() != 0.0
        || input.getBitLong() != 0 || input.getBitDouble() != 0.0
        || input.getBitLong() != 0 || input.getBitDouble() != 0.0)
        return false;
    (void)input.get3BitDouble();
    if (input.getBit() != 0 || input.getBit() != 0
        || input.getBitLong() != 0)
        return false;
    (void)input.getBitShort(); // HATCH style.
    (void)input.getBitShort(); // HATCH pattern type.
    (void)input.getBitDouble(); // Overall angle.
    (void)input.getBitDouble(); // Scale or spacing.
    if (input.getBit() != 0 || input.getBitShort() != 1)
        return false;
    (void)input.getBitDouble(); // Pattern-line angle.
    for (int field = 0; field < 4; ++field)
        (void)input.getBitDouble(); // Base and offset coordinates.

    if (countStartBit != nullptr)
        *countStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitShort() != expectedCount)
        return false;
    for (std::uint32_t index = 0; index < kDashLimit; ++index)
        if (input.getBitDouble() != static_cast<double>(index + 1u))
            return false;
    return input.getBitLong() == 0 && input.isGood(); // No seed points.
}

bool scanGradientColorControl(const std::vector<std::uint8_t>& bytes,
                              std::uint32_t expectedWireCount,
                              std::uint32_t physicalColorCount,
                              std::uint64_t* countStartBit = nullptr) {
    if (bytes.empty())
        return false;
    dwgBuffer input(bytes.data(), bytes.size());
    TestableHatch common;
    if (!common.parseCommon(kDashVersion, input)) {
        std::cerr << "gradient scan: AC1021 common data failed\n";
        return false;
    }
    const std::int32_t isGradient = input.getBitLong();
    const std::int32_t reserved = input.getBitLong();
    const double angle = input.getBitDouble();
    const double shift = input.getBitDouble();
    const std::int32_t singleColor = input.getBitLong();
    const double tint = input.getBitDouble();
    if (isGradient != 1 || reserved != 0 || angle != 0.0 || shift != 0.0
        || singleColor != 0 || tint != 0.0) {
        std::cerr << "gradient scan: prologue mismatch " << isGradient << ' '
                  << reserved << ' ' << angle << ' ' << shift << ' '
                  << singleColor << ' ' << tint << '\n';
        return false;
    }
    if (countStartBit != nullptr)
        *countStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitLong()
        != static_cast<std::int32_t>(expectedWireCount)) {
        std::cerr << "gradient scan: count mismatch expected="
                  << expectedWireCount << " good=" << input.isGood() << '\n';
        return false;
    }
    const std::int32_t expectedPackedColor =
        static_cast<std::int32_t>(0xC200A6FFu);
    for (std::uint32_t index = 0; index < physicalColorCount; ++index) {
        const double expectedValue = physicalColorCount > 1u
            ? static_cast<double>(index)
                / static_cast<double>(physicalColorCount - 1u)
            : 0.0;
        if (input.getBitDouble() != expectedValue
            || input.getBitShort() != 0
            || input.getBitLong() != expectedPackedColor
            || input.getRawChar8() != 0u) {
            std::cerr << "gradient scan: color record mismatch index="
                      << index << " good=" << input.isGood() << '\n';
            return false;
        }
    }
    return input.isGood();
}

bool scanGradientTextBudgetControl(const std::vector<std::uint8_t>& bytes,
                                   std::uint64_t* lastNameLengthStartBit =
                                       nullptr,
                                   bool useColorBookName = false) {
    if (bytes.empty())
        return false;
    DRW_TextCodec decoder;
    decoder.setVersion(kDashVersion, false);
    dwgBuffer body(bytes.data(), bytes.size(), &decoder);
    dwgBuffer strings(bytes.data(), bytes.size(), &decoder);
    TestableHatch common;
    if (!common.parseCommonStreams(kDashVersion, body, strings))
        return false;

    if (body.getBitLong() != 1 || body.getBitLong() != 0
        || body.getBitDouble() != 0.0 || body.getBitDouble() != 0.0
        || body.getBitLong() != 0 || body.getBitDouble() != 0.0
        || body.getBitLong()
            != static_cast<std::int32_t>(kGradientTextStopCount))
        return false;
    const std::int32_t expectedPackedColor =
        static_cast<std::int32_t>(0xC200A6FFu);
    for (std::uint32_t index = 0; index < kGradientTextStopCount; ++index) {
        const double expectedValue = static_cast<double>(index)
            / static_cast<double>(kGradientTextStopCount - 1u);
        if (body.getBitDouble() != expectedValue
            || body.getBitShort() != 0
            || body.getBitLong() != expectedPackedColor
            || body.getRawChar8() != (useColorBookName ? 2u : 1u))
            return false;

        if (index + 1u == kGradientTextStopCount
            && lastNameLengthStartBit != nullptr)
            *lastNameLengthStartBit = strings.getPosition() * 8u
                + strings.getBitPos();
        if (strings.getBitShort() != kGradientTextUnitsPerName)
            return false;
        for (std::uint32_t unit = 0; unit < kGradientTextUnitsPerName; ++unit) {
            const std::uint8_t low = strings.getRawChar8();
            const std::uint8_t high = strings.getRawChar8();
            const bool isTerminator = unit + 1u == kGradientTextUnitsPerName;
            const std::uint8_t expectedChar = useColorBookName ? 'B' : 'A';
            if (low != (isTerminator ? 0u : expectedChar)
                || high != 0u)
                return false;
        }
    }
    const UTF8STRING gradientName = strings.getVariableText(kDashVersion, false);
    const UTF8STRING hatchName = strings.getVariableText(kDashVersion, false);
    return body.isGood() && strings.isGood() && gradientName.empty()
        && hatchName == "GRADIENT-STRING-BUDGET";
}

bool scanGradientAllFieldBudgetControl(const std::vector<std::uint8_t>& bytes,
                                       std::uint64_t* finalNameLengthStartBit) {
    if (bytes.empty() || finalNameLengthStartBit == nullptr)
        return false;
    DRW_TextCodec decoder;
    decoder.setVersion(kDashVersion, false);
    dwgBuffer body(bytes.data(), bytes.size(), &decoder);
    dwgBuffer strings(bytes.data(), bytes.size(), &decoder);
    TestableHatch common;
    if (!common.parseCommonStreams(kDashVersion, body, strings))
        return false;

    if (body.getBitLong() != 1 || body.getBitLong() != 0
        || body.getBitDouble() != 0.0 || body.getBitDouble() != 0.0
        || body.getBitLong() != 0 || body.getBitDouble() != 0.0
        || body.getBitLong()
            != static_cast<std::int32_t>(kGradientTextStopCount))
        return false;
    const std::int32_t expectedPackedColor =
        static_cast<std::int32_t>(0xC200A6FFu);
    for (std::uint32_t index = 0; index < kGradientTextStopCount; ++index) {
        const double expectedValue = static_cast<double>(index)
            / static_cast<double>(kGradientTextStopCount - 1u);
        if (body.getBitDouble() != expectedValue
            || body.getBitShort() != 0
            || body.getBitLong() != expectedPackedColor
            || body.getRawChar8() != 3u)
            return false;

        for (const std::uint8_t expectedChar : {std::uint8_t('C'),
                                                std::uint8_t('B')}) {
            if (strings.getBitShort() != kGradientAllFieldTextUnits)
                return false;
            for (std::uint32_t unit = 0;
                 unit < kGradientAllFieldTextUnits; ++unit) {
                const std::uint8_t low = strings.getRawChar8();
                const std::uint8_t high = strings.getRawChar8();
                const bool isTerminator =
                    unit + 1u == kGradientAllFieldTextUnits;
                if (low != (isTerminator ? 0u : expectedChar) || high != 0u)
                    return false;
            }
        }
    }

    *finalNameLengthStartBit = strings.getPosition() * 8u
        + strings.getBitPos();
    if (strings.getBitShort() != kGradientFinalNameUnits)
        return false;
    for (std::uint32_t unit = 0; unit < kGradientFinalNameUnits; ++unit) {
        const std::uint8_t low = strings.getRawChar8();
        const std::uint8_t high = strings.getRawChar8();
        const bool isTerminator = unit + 1u == kGradientFinalNameUnits;
        if (low != (isTerminator ? 0u : static_cast<std::uint8_t>('G'))
            || high != 0u)
            return false;
    }
    const UTF8STRING hatchName = strings.getVariableText(kDashVersion, false);
    return body.isGood() && strings.isGood()
        && hatchName == "GRADIENT-ALL-FIELD-BUDGET";
}

bool replaceEncodedBits(std::vector<std::uint8_t>& target,
                        std::uint64_t targetStartBit,
                        const dwgBufferW& replacement) {
    if (targetStartBit > static_cast<std::uint64_t>(target.size()) * 8u
        || replacement.bitCount()
            > static_cast<std::uint64_t>(target.size()) * 8u
                - targetStartBit)
        return false;
    for (std::uint64_t index = 0; index < replacement.bitCount(); ++index) {
        const bool set = ((replacement.data()[index / 8u]
                           >> (7u - index % 8u)) & 1u) != 0;
        const std::uint64_t targetBit = targetStartBit + index;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            0x80u >> (targetBit % 8u));
        if (set)
            target[targetBit / 8u] |= mask;
        else
            target[targetBit / 8u] &= static_cast<std::uint8_t>(~mask);
    }
    return true;
}

bool containsDashRun(const TestableHatch& hatch) {
    if (hatch.deflines != 1 || hatch.patternLines.size() != 1u
        || hatch.patternLines.front().dashList.size() != kDashLimit)
        return false;
    for (std::uint32_t index = 0; index < kDashLimit; ++index)
        if (hatch.patternLines.front().dashList[index]
            != static_cast<double>(index + 1u))
            return false;
    return true;
}

bool containsGradientColorRun(const TestableHatch& hatch) {
    return hatch.isGradient == 1 && hatch.gradColors.size() == kDashLimit
        && hatch.gradColors.front().value == 0.0
        && hatch.gradColors.front().rgb == 0x00A6FF
        && hatch.gradColors.front().colorMethod == 0xC2u
        && hatch.gradColors.back().value == 1.0
        && hatch.gradColors.back().rgb == 0x00A6FF
        && hatch.gradColors.back().colorMethod == 0xC2u;
}

bool differsOnlyWithinBits(const std::vector<std::uint8_t>& original,
                           const std::vector<std::uint8_t>& mutated,
                           std::uint64_t startBit,
                           std::uint64_t bitCount) {
    if (original.size() != mutated.size()
        || startBit > static_cast<std::uint64_t>(original.size()) * 8u
        || bitCount > static_cast<std::uint64_t>(original.size()) * 8u
            - startBit)
        return false;
    const std::uint64_t endBit = startBit + bitCount;
    const std::size_t firstFieldByte = static_cast<std::size_t>(startBit / 8u);
    const std::size_t pastFieldByte = static_cast<std::size_t>(
        (endBit + 7u) / 8u);
    if (!std::equal(original.begin(), original.begin() + firstFieldByte,
                    mutated.begin())
        || !std::equal(original.begin() + pastFieldByte, original.end(),
                       mutated.begin() + pastFieldByte))
        return false;
    const std::uint32_t startRemainder =
        static_cast<std::uint32_t>(startBit % 8u);
    if (startRemainder != 0u) {
        const auto prefixMask = static_cast<std::uint8_t>(
            0xFFu << (8u - startRemainder));
        if ((original[firstFieldByte] & prefixMask)
            != (mutated[firstFieldByte] & prefixMask))
            return false;
    }
    const std::uint32_t endRemainder =
        static_cast<std::uint32_t>(endBit % 8u);
    if (endRemainder != 0u) {
        const std::size_t endFieldByte = static_cast<std::size_t>(endBit / 8u);
        const auto suffixMask = static_cast<std::uint8_t>(
            (1u << (8u - endRemainder)) - 1u);
        if ((original[endFieldByte] & suffixMask)
            != (mutated[endFieldByte] & suffixMask))
            return false;
    }
    return true;
}

int runGradientColorCountCase() {
    std::vector<std::uint8_t> validBytes;
    if (!encodeGradientColorControl(kDashLimit, validBytes)) {
        std::cerr << "could not encode AC1024 HATCH gradient-color control\n";
        return 1;
    }
    std::uint64_t countStartBit = 0;
    if (!scanGradientColorControl(validBytes, kDashLimit, kDashLimit,
                                  &countStartBit)) {
        std::cerr << "complete HATCH gradient-color run scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitLong(static_cast<std::int32_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitLong(static_cast<std::int32_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH gradient-color count mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = validBytes;
    if (!replaceEncodedBits(overLimitBytes, countStartBit, overLimitField)
        || !differsOnlyWithinBits(validBytes, overLimitBytes, countStartBit,
                                  validField.bitCount())
        || !scanGradientColorControl(overLimitBytes, kDashLimit + 1u,
                                     kDashLimit)) {
        std::cerr << "complete over-limit HATCH gradient-color scan failed\n";
        return 4;
    }

    TestableHatch hatch;
    dwgBuffer validInput(validBytes.data(), validBytes.size());
    const bool validParsed = hatch.parseDwg(kDashVersion, &validInput, 0u);
    if (!validParsed || !containsGradientColorRun(hatch)) {
        std::cerr << "valid AC1021 maximum HATCH gradient-color control failed\n";
        std::cerr << "  parsed=" << validParsed
                  << " inputGood=" << validInput.isGood()
                  << " gradient=" << hatch.isGradient
                  << " colors=" << hatch.gradColors.size() << '\n';
        return 5;
    }
    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size());
    if (hatch.parseDwg(kDashVersion, &overLimitInput, 0u)
        || hatch.isGradient != 0 || !hatch.gradColors.empty()) {
        std::cerr << "over-limit HATCH gradient-color refusal or state reset failed\n";
        return 6;
    }
    dwgBuffer retryInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &retryInput, 0u)
        || !containsGradientColorRun(hatch)) {
        std::cerr << "corrected same-instance HATCH gradient-color retry failed\n";
        return 7;
    }

    std::cout << "AC1021 HATCH complete gradient-color count guard and retry: "
              << "PASS colors=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " frameBytes=" << validBytes.size() << '\n';
    return 0;
}

bool containsGradientTextBudgetHatch(const TestableHatch& hatch,
                                     bool useColorBookName = false) {
    if (hatch.isGradient != 1
        || hatch.gradColors.size() != kGradientTextStopCount)
        return false;
    const std::size_t expectedBytes =
        static_cast<std::size_t>(kGradientTextCharsPerName);
    const auto& first = hatch.gradColors.front();
    const auto& last = hatch.gradColors.back();
    const UTF8STRING& firstText = useColorBookName
        ? first.colorBookName : first.colorName;
    const UTF8STRING& lastText = useColorBookName
        ? last.colorBookName : last.colorName;
    const UTF8STRING& firstOtherText = useColorBookName
        ? first.colorName : first.colorBookName;
    const UTF8STRING& lastOtherText = useColorBookName
        ? last.colorName : last.colorBookName;
    return first.value == 0.0 && first.rgb == 0x00A6FF
        && first.colorMethod == 0xC2u
        && firstText.size() == expectedBytes && firstOtherText.empty()
        && last.value == 1.0 && last.rgb == 0x00A6FF
        && last.colorMethod == 0xC2u
        && lastText.size() == expectedBytes && lastOtherText.empty();
}

int runGradientTextBudgetLengthCase(bool useColorBookName = false) {
    std::vector<std::uint8_t> validBytes;
    if (!encodeGradientTextBudgetControl(validBytes, useColorBookName)) {
        std::cerr << "could not encode AC1021 HATCH gradient-text budget control\n";
        return 1;
    }
    std::uint64_t lengthStartBit = 0;
    if (!scanGradientTextBudgetControl(validBytes, &lengthStartBit,
                                       useColorBookName)) {
        std::cerr << "complete HATCH gradient-text budget scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitShort(
        static_cast<std::uint16_t>(kGradientTextUnitsPerName + 1u));
    dwgBufferW validField;
    validField.putBitShort(
        static_cast<std::uint16_t>(kGradientTextUnitsPerName));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH gradient-text length mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = validBytes;
    if (!replaceEncodedBits(overLimitBytes, lengthStartBit, overLimitField)
        || !differsOnlyWithinBits(validBytes, overLimitBytes, lengthStartBit,
                                  validField.bitCount())) {
        std::cerr << "HATCH gradient-text length mutation changed other frame bits\n";
        return 4;
    }

    DRW_TextCodec decoder;
    decoder.setVersion(kDashVersion, false);
    TestableHatch hatch;
    dwgBuffer validInput(validBytes.data(), validBytes.size(), &decoder);
    if (!hatch.parseDwg(kDashVersion, &validInput, 0u)
        || !containsGradientTextBudgetHatch(hatch, useColorBookName)) {
        std::cerr << "valid AC1021 HATCH gradient-text budget control failed\n";
        return 5;
    }
    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size(),
                             &decoder);
    if (hatch.parseDwg(kDashVersion, &overLimitInput, 0u)
        || hatch.isGradient != 0 || !hatch.gradColors.empty()) {
        std::cerr << "over-budget HATCH gradient text refusal or reset failed\n";
        return 6;
    }
    dwgBuffer retryInput(validBytes.data(), validBytes.size(), &decoder);
    if (!hatch.parseDwg(kDashVersion, &retryInput, 0u)
        || !containsGradientTextBudgetHatch(hatch, useColorBookName)) {
        std::cerr << "corrected same-instance gradient-text retry failed\n";
        return 7;
    }

    if (useColorBookName) {
        std::cout << "AC1021 HATCH aggregate gradient color-book text guard: "
                  << "PASS records=" << kGradientTextStopCount
                  << " textBytes=" << kGradientTextByteBudget
                  << " mutatedUnits=" << kGradientTextUnitsPerName + 1u
                  << " frameBytes=" << validBytes.size() << '\n';
    } else {
        std::cout << "AC1021 HATCH aggregate gradient-text length guard and retry: "
                  << "PASS colorNames=" << kGradientTextStopCount
                  << " textBytes=" << kGradientTextByteBudget
                  << " mutatedUnits=" << kGradientTextUnitsPerName + 1u
                  << " frameBytes=" << validBytes.size() << '\n';
    }
    return 0;
}

bool containsGradientAllFieldBudgetHatch(const TestableHatch& hatch) {
    if (hatch.isGradient != 1
        || hatch.gradColors.size() != kGradientTextStopCount
        || hatch.gradName.size() != kGradientFinalNameBytes)
        return false;
    const auto& first = hatch.gradColors.front();
    const auto& last = hatch.gradColors.back();
    return first.value == 0.0 && last.value == 1.0
        && first.rgb == 0x00A6FF && last.rgb == 0x00A6FF
        && first.colorMethod == 0xC2u && last.colorMethod == 0xC2u
        && first.colorName.size() == kGradientAllFieldTextEach
        && first.colorBookName.size() == kGradientAllFieldTextEach
        && last.colorName.size() == kGradientAllFieldTextEach
        && last.colorBookName.size() == kGradientAllFieldTextEach;
}

int runGradientAllFieldBudgetLengthCase() {
    std::vector<std::uint8_t> validBytes;
    if (!encodeGradientAllFieldBudgetControl(validBytes)) {
        std::cerr << "could not encode AC1021 HATCH all-field text budget control\n";
        return 1;
    }
    std::uint64_t lengthStartBit = 0;
    if (!scanGradientAllFieldBudgetControl(validBytes, &lengthStartBit)) {
        std::cerr << "complete HATCH all-field gradient text scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitShort(
        static_cast<std::uint16_t>(kGradientFinalNameUnits + 1u));
    dwgBufferW validField;
    validField.putBitShort(static_cast<std::uint16_t>(kGradientFinalNameUnits));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH final gradient-name mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = validBytes;
    if (!replaceEncodedBits(overLimitBytes, lengthStartBit, overLimitField)
        || !differsOnlyWithinBits(validBytes, overLimitBytes, lengthStartBit,
                                  validField.bitCount())) {
        std::cerr << "HATCH final gradient-name mutation changed other frame bits\n";
        return 4;
    }

    DRW_TextCodec decoder;
    decoder.setVersion(kDashVersion, false);
    TestableHatch hatch;
    dwgBuffer validInput(validBytes.data(), validBytes.size(), &decoder);
    if (!hatch.parseDwg(kDashVersion, &validInput, 0u)
        || !containsGradientAllFieldBudgetHatch(hatch)) {
        std::cerr << "valid AC1021 HATCH all-field text budget failed\n";
        return 5;
    }
    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size(),
                             &decoder);
    if (hatch.parseDwg(kDashVersion, &overLimitInput, 0u)
        || hatch.isGradient != 0 || !hatch.gradName.empty()
        || !hatch.gradColors.empty()) {
        std::cerr << "over-budget HATCH final gradient-name refusal/reset failed\n";
        return 6;
    }
    dwgBuffer retryInput(validBytes.data(), validBytes.size(), &decoder);
    if (!hatch.parseDwg(kDashVersion, &retryInput, 0u)
        || !containsGradientAllFieldBudgetHatch(hatch)) {
        std::cerr << "corrected same-instance all-field text retry failed\n";
        return 7;
    }

    std::cout << "AC1021 HATCH all-field aggregate gradient text guard: PASS "
              << "stopTextBytes="
              << 2u * kGradientTextStopCount * kGradientAllFieldTextEach
              << " gradientNameBytes=" << kGradientFinalNameBytes
              << " totalTextBytes=" << kGradientTextByteBudget
              << " mutatedUnits=" << kGradientFinalNameUnits + 1u
              << " frameBytes=" << validBytes.size() << '\n';
    return 0;
}

void expectedSeedPoint(std::uint32_t index, double& x, double& y) {
    x = static_cast<double>(index) + 0.25;
    y = -static_cast<double>(index) - 0.5;
}

bool encodeSeedControl(std::uint32_t seedPointCount,
                       std::vector<std::uint8_t>& bytes) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Hatch source;
    source.name = "SOLID-SEED-COUNT";
    source.solid = 1;
    source.seedPoints.reserve(seedPointCount);
    for (std::uint32_t index = 0; index < seedPointCount; ++index) {
        double x = 0.0;
        double y = 0.0;
        expectedSeedPoint(index, x, y);
        source.seedPoints.emplace_back(x, y, 0.0);
    }
    return writer.encodeEntity(&source)
        && DwgBlockRecordXrefWireTestAccess::frame(
            writer, source.handle, bytes);
}

bool scanSeedControl(const std::vector<std::uint8_t>& bytes,
                     std::uint32_t expectedCount,
                     std::uint64_t* countStartBit = nullptr) {
    if (bytes.empty())
        return false;
    dwgBuffer input(bytes.data(), bytes.size());
    TestableHatch common;
    if (!common.parseCommon(kDashVersion, input))
        return false;
    if (input.getBitLong() != 0 || input.getBitLong() != 0
        || input.getBitDouble() != 0.0 || input.getBitDouble() != 0.0
        || input.getBitLong() != 0 || input.getBitDouble() != 0.0
        || input.getBitLong() != 0 || input.getBitDouble() != 0.0)
        return false;
    const DRW_Coord extrusion = input.get3BitDouble();
    if (!input.isGood() || extrusion.x != 0.0 || extrusion.y != 0.0
        || extrusion.z != 1.0 || input.getBit() != 1
        || input.getBit() != 0 || input.getBitLong() != 0)
        return false;
    (void)input.getBitShort(); // HATCH style.
    (void)input.getBitShort(); // HATCH pattern type.
    if (countStartBit != nullptr)
        *countStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitLong() != static_cast<std::int32_t>(expectedCount))
        return false;
    for (std::uint32_t index = 0; index < kDashLimit; ++index) {
        double expectedX = 0.0;
        double expectedY = 0.0;
        expectedSeedPoint(index, expectedX, expectedY);
        if (input.getRawDouble() != expectedX
            || input.getRawDouble() != expectedY)
            return false;
    }
    return input.isGood();
}

bool containsSeedRun(const TestableHatch& hatch) {
    if (hatch.seedPoints.size() != kDashLimit)
        return false;
    for (std::uint32_t index = 0; index < kDashLimit; ++index) {
        double expectedX = 0.0;
        double expectedY = 0.0;
        expectedSeedPoint(index, expectedX, expectedY);
        if (hatch.seedPoints[index].x != expectedX
            || hatch.seedPoints[index].y != expectedY)
            return false;
    }
    return true;
}

bool encodePatternLineControl(std::uint32_t patternLineCount,
                              std::vector<std::uint8_t>& bytes) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Hatch source;
    source.name = "ANSI31";
    source.solid = 0;
    source.scale = 1.0;
    source.patternLines.reserve(patternLineCount);
    for (std::uint32_t index = 0; index < patternLineCount; ++index)
        source.patternLines.emplace_back();
    return writer.encodeEntity(&source)
        && DwgBlockRecordXrefWireTestAccess::frame(
            writer, source.handle, bytes);
}

bool scanPatternLineControl(const std::vector<std::uint8_t>& bytes,
                            std::uint32_t expectedCount,
                            std::uint64_t* countStartBit = nullptr) {
    if (bytes.empty())
        return false;
    dwgBuffer input(bytes.data(), bytes.size());
    TestableHatch common;
    if (!common.parseCommon(kDashVersion, input))
        return false;
    if (input.getBitLong() != 0 || input.getBitLong() != 0
        || input.getBitDouble() != 0.0 || input.getBitDouble() != 0.0
        || input.getBitLong() != 0 || input.getBitDouble() != 0.0
        || input.getBitLong() != 0 || input.getBitDouble() != 0.0)
        return false;
    (void)input.get3BitDouble(); // Extrusion after base point Z.
    if (!input.isGood() || input.getBit() != 0 || input.getBit() != 0
        || input.getBitLong() != 0)
        return false;
    (void)input.getBitShort(); // HATCH style.
    (void)input.getBitShort(); // HATCH pattern type.
    (void)input.getBitDouble(); // Overall angle.
    (void)input.getBitDouble(); // Scale or spacing.
    if (input.getBit() != 0)
        return false;
    if (countStartBit != nullptr)
        *countStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitShort() != expectedCount)
        return false;
    for (std::uint32_t line = 0; line < kDashLimit; ++line) {
        for (int field = 0; field < 5; ++field)
            if (input.getBitDouble() != 0.0)
                return false;
        if (input.getBitShort() != 0)
            return false;
    }
    return input.isGood();
}

bool containsPatternLineRun(const TestableHatch& hatch) {
    if (hatch.deflines != static_cast<int>(kDashLimit)
        || hatch.patternLines.size() != kDashLimit)
        return false;
    for (const auto& line : hatch.patternLines)
        if (line.angle != 0.0 || line.baseX != 0.0 || line.baseY != 0.0
            || line.offsetX != 0.0 || line.offsetY != 0.0
            || !line.dashList.empty())
            return false;
    return true;
}

int runPatternLineCountCase() {
    std::vector<std::uint8_t> validBytes;
    if (!encodePatternLineControl(kDashLimit, validBytes)) {
        std::cerr << "could not encode AC1021 HATCH pattern-line control\n";
        return 1;
    }
    std::uint64_t countStartBit = 0;
    if (!scanPatternLineControl(validBytes, kDashLimit, &countStartBit)) {
        std::cerr << "complete HATCH pattern-line run scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitShort(static_cast<std::uint16_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitShort(static_cast<std::uint16_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH pattern-line count mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = validBytes;
    if (!replaceEncodedBits(overLimitBytes, countStartBit, overLimitField)
        || !scanPatternLineControl(overLimitBytes, kDashLimit + 1u)) {
        std::cerr << "complete over-limit HATCH pattern-line scan failed\n";
        return 4;
    }

    TestableHatch hatch;
    dwgBuffer validInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &validInput, 0u)
        || !containsPatternLineRun(hatch)) {
        std::cerr << "valid AC1021 maximum HATCH pattern-line control failed\n";
        return 5;
    }
    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size());
    if (hatch.parseDwg(kDashVersion, &overLimitInput, 0u)
        || !hatch.patternLines.empty() || hatch.deflines != 0) {
        std::cerr << "over-limit HATCH pattern-line refusal or state reset failed\n";
        return 6;
    }
    dwgBuffer retryInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &retryInput, 0u)
        || !containsPatternLineRun(hatch)) {
        std::cerr << "corrected same-instance HATCH pattern-line retry failed\n";
        return 7;
    }

    std::cout << "AC1021 HATCH complete pattern-line count guard and retry: "
              << "PASS lines=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " frameBytes=" << validBytes.size() << '\n';
    return 0;
}

BoundaryPaths makeBoundarySplineBody(std::uint32_t knotCount,
                                     std::uint32_t controlCount,
                                     std::uint32_t fitCount = 0u,
                                     bool includeFitTail = false) {
    dwgBufferW output;
    output.putBitLong(1); // One boundary path.
    output.putBitLong(0); // Edge path.
    output.putBitLong(1); // One spline edge.
    output.putRawChar8(4); // Spline edge.
    output.putBitLong(1); // Degree.
    output.putBit(0); // Not rational.
    output.putBit(0); // Not periodic.
    output.putBitLong(static_cast<std::int32_t>(knotCount));
    output.putBitLong(static_cast<std::int32_t>(controlCount));
    for (std::uint32_t index = 0; index < knotCount; ++index)
        output.putBitDouble(static_cast<double>(index));
    for (std::uint32_t index = 0; index < controlCount; ++index)
        output.put2RawDouble(
            DRW_Coord(static_cast<double>(index), 0.0, 0.0));
    if (includeFitTail) {
        output.putBitLong(static_cast<std::int32_t>(fitCount));
        for (std::uint32_t index = 0; index < fitCount; ++index)
            output.put2RawDouble(
                DRW_Coord(static_cast<double>(index), 1.0, 0.0));
        output.put2RawDouble(DRW_Coord(2.0, 3.0, 0.0));
        output.put2RawDouble(DRW_Coord(4.0, 5.0, 0.0));
    }
    output.putBitLong(0); // No boundary object handles.

    BoundaryPaths result;
    result.bytes = output.data();
    result.bitCount = output.bitCount();
    return result;
}

bool scanBoundarySplineBody(const BoundaryPaths& source,
                            std::uint32_t expectedWireKnotCount,
                            std::uint32_t physicalKnotCount,
                            std::uint32_t expectedWireControlCount,
                            std::uint32_t physicalControlCount,
                            std::uint64_t* knotCountStartBit = nullptr,
                            std::uint64_t* controlCountStartBit = nullptr) {
    if (source.bytes.empty())
        return false;
    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong() != 1 || input.getBitLong() != 0
        || input.getBitLong() != 1 || input.getRawChar8() != 4
        || input.getBitLong() != 1 || input.getBit() != 0
        || input.getBit() != 0)
        return false;
    if (knotCountStartBit != nullptr)
        *knotCountStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitLong()
        != static_cast<std::int32_t>(expectedWireKnotCount))
        return false;
    if (controlCountStartBit != nullptr)
        *controlCountStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitLong()
        != static_cast<std::int32_t>(expectedWireControlCount))
        return false;
    for (std::uint32_t index = 0; index < physicalKnotCount; ++index)
        if (input.getBitDouble() != static_cast<double>(index))
            return false;
    for (std::uint32_t index = 0; index < physicalControlCount; ++index)
        if (input.getRawDouble() != static_cast<double>(index)
            || input.getRawDouble() != 0.0)
            return false;
    if (input.getBitLong() != 0 || !input.isGood())
        return false;
    return input.getPosition() * 8u + input.getBitPos() == source.bitCount;
}

bool scanBoundarySplineFitBody(const BoundaryPaths& source,
                               std::uint32_t expectedWireKnotCount,
                               std::uint32_t physicalKnotCount,
                               std::uint32_t expectedWireControlCount,
                               std::uint32_t physicalControlCount,
                               std::uint32_t expectedWireFitCount,
                               std::uint32_t physicalFitCount,
                               std::uint64_t* fitCountStartBit = nullptr) {
    if (source.bytes.empty())
        return false;
    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong() != 1 || input.getBitLong() != 0
        || input.getBitLong() != 1 || input.getRawChar8() != 4
        || input.getBitLong() != 1 || input.getBit() != 0
        || input.getBit() != 0
        || input.getBitLong()
            != static_cast<std::int32_t>(expectedWireKnotCount)
        || input.getBitLong()
            != static_cast<std::int32_t>(expectedWireControlCount))
        return false;
    for (std::uint32_t index = 0; index < physicalKnotCount; ++index)
        if (input.getBitDouble() != static_cast<double>(index))
            return false;
    for (std::uint32_t index = 0; index < physicalControlCount; ++index)
        if (input.getRawDouble() != static_cast<double>(index)
            || input.getRawDouble() != 0.0)
            return false;
    if (fitCountStartBit != nullptr)
        *fitCountStartBit = input.getPosition() * 8u + input.getBitPos();
    if (input.getBitLong()
        != static_cast<std::int32_t>(expectedWireFitCount))
        return false;
    for (std::uint32_t index = 0; index < physicalFitCount; ++index)
        if (input.getRawDouble() != static_cast<double>(index)
            || input.getRawDouble() != 1.0)
            return false;
    if (input.getRawDouble() != 2.0 || input.getRawDouble() != 3.0
        || input.getRawDouble() != 4.0 || input.getRawDouble() != 5.0
        || input.getBitLong() != 0 || !input.isGood())
        return false;
    return input.getPosition() * 8u + input.getBitPos() == source.bitCount;
}

bool containsBoundarySpline(const TestableHatch& hatch) {
    if (hatch.loopsnum != 1 || hatch.looplist.size() != 1u
        || !hatch.looplist.front()
        || hatch.looplist.front()->objlist.size() != 1u)
        return false;
    const auto* spline = dynamic_cast<const DRW_Spline*>(
        hatch.looplist.front()->objlist.front().get());
    return spline != nullptr && spline->degree == 1
        && spline->knotslist.size() == kDashLimit
        && spline->controllist.size() == 2u
        && spline->controllist[0] && spline->controllist[1]
        && spline->controllist[0]->x == 0.0
        && spline->controllist[0]->y == 0.0
        && spline->controllist[1]->x == 1.0
        && spline->controllist[1]->y == 0.0;
}

bool containsBoundarySplineShape(const TestableHatch& hatch,
                                 std::uint32_t knotCount,
                                 std::uint32_t controlCount) {
    if (hatch.loopsnum != 1 || hatch.looplist.size() != 1u
        || !hatch.looplist.front()
        || hatch.looplist.front()->objlist.size() != 1u)
        return false;
    const auto* spline = dynamic_cast<const DRW_Spline*>(
        hatch.looplist.front()->objlist.front().get());
    return spline != nullptr && spline->degree == 1
        && spline->knotslist.size() == knotCount
        && spline->controllist.size() == controlCount
        && (controlCount == 0u
            || (spline->controllist.front()
                && spline->controllist.front()->x == 0.0
                && spline->controllist.front()->y == 0.0))
        && (controlCount < 2u
            || (spline->controllist[1]
                && spline->controllist[1]->x == 1.0
                && spline->controllist[1]->y == 0.0))
        && (controlCount < 3u
            || (spline->controllist.back()
                && spline->controllist.back()->x
                    == static_cast<double>(controlCount - 1u)
                && spline->controllist.back()->y == 0.0));
}

bool containsBoundarySplineFitShape(const TestableHatch& hatch,
                                    std::uint32_t knotCount,
                                    std::uint32_t controlCount,
                                    std::uint32_t fitCount) {
    if (!containsBoundarySplineShape(hatch, knotCount, controlCount)
        || hatch.looplist.front()->objlist.size() != 1u)
        return false;
    const auto* spline = dynamic_cast<const DRW_Spline*>(
        hatch.looplist.front()->objlist.front().get());
    return spline != nullptr && spline->nfit
            == static_cast<std::int32_t>(fitCount)
        && spline->fitlist.size() == fitCount
        && (fitCount == 0u
            || (spline->fitlist.front()
                && spline->fitlist.front()->x == 0.0
                && spline->fitlist.front()->y == 1.0))
        && (fitCount < 2u
            || (spline->fitlist[1]
                && spline->fitlist[1]->x == 1.0
                && spline->fitlist[1]->y == 1.0))
        && (fitCount < 3u
            || (spline->fitlist.back()
                && spline->fitlist.back()->x
                    == static_cast<double>(fitCount - 1u)
                && spline->fitlist.back()->y == 1.0))
        && spline->tgStart.x == 2.0 && spline->tgStart.y == 3.0
        && spline->tgEnd.x == 4.0 && spline->tgEnd.y == 5.0;
}

int runBoundarySplineKnotCountCase() {
    const BoundaryPaths valid = makeBoundarySplineBody(kDashLimit, 2u);
    std::uint64_t countStartBit = 0;
    if (!scanBoundarySplineBody(valid, kDashLimit, kDashLimit, 2u, 2u,
                                &countStartBit)) {
        std::cerr << "complete HATCH boundary-spline knot scan failed\n";
        return 1;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitLong(static_cast<std::int32_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitLong(static_cast<std::int32_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH spline knot count mutation changes field width\n";
        return 2;
    }
    BoundaryPaths overLimit = valid;
    if (!replaceEncodedBits(overLimit.bytes, countStartBit, overLimitField)
        || !scanBoundarySplineBody(overLimit, kDashLimit + 1u, kDashLimit,
                                   2u, 2u)) {
        std::cerr << "complete over-limit HATCH spline knot scan failed\n";
        return 3;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(valid, kDashVersion)
        || !containsBoundarySpline(hatch)) {
        std::cerr << "valid AC1021 HATCH boundary-spline control failed\n";
        return 4;
    }
    if (hatch.parseBoundary(overLimit, kDashVersion)
        || !containsBoundarySpline(hatch)) {
        std::cerr << "over-limit HATCH spline knot refusal or state "
                     "preservation failed\n";
        return 5;
    }
    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid, kDashVersion)
        || !containsBoundarySpline(hatch)) {
        std::cerr << "corrected same-instance HATCH spline knot retry failed\n";
        return 6;
    }

    std::cout << "AC1021 HATCH complete boundary-spline knot count guard "
              << "and retry: PASS knots=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " bodyBytes=" << valid.bytes.size() << '\n';
    return 0;
}

int runBoundarySplineControlCountCase() {
    const BoundaryPaths seed = makeBoundarySplineBody(3u, 2u);
    const BoundaryPaths valid = makeBoundarySplineBody(3u, kDashLimit);
    std::uint64_t countStartBit = 0;
    if (!scanBoundarySplineBody(valid, 3u, 3u, kDashLimit, kDashLimit,
                                nullptr, &countStartBit)) {
        std::cerr << "complete HATCH boundary-spline control scan failed\n";
        return 1;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitLong(static_cast<std::int32_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitLong(static_cast<std::int32_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH spline control count mutation changes field width\n";
        return 2;
    }
    BoundaryPaths overLimit = valid;
    if (!replaceEncodedBits(overLimit.bytes, countStartBit, overLimitField)
        || !scanBoundarySplineBody(overLimit, 3u, 3u, kDashLimit + 1u,
                                   kDashLimit)) {
        std::cerr << "complete over-limit HATCH spline control scan failed\n";
        return 3;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(seed, kDashVersion)
        || !containsBoundarySplineShape(hatch, 3u, 2u)) {
        std::cerr << "valid AC1021 HATCH spline control seed failed\n";
        return 4;
    }
    if (hatch.parseBoundary(overLimit, kDashVersion)
        || !containsBoundarySplineShape(hatch, 3u, 2u)) {
        std::cerr << "over-limit HATCH spline control refusal or state "
                     "preservation failed\n";
        return 5;
    }
    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid, kDashVersion)
        || !containsBoundarySplineShape(hatch, 3u, kDashLimit)) {
        std::cerr << "corrected same-instance HATCH spline control retry failed\n";
        return 6;
    }

    std::cout << "AC1021 HATCH complete boundary-spline control count guard "
              << "and retry: PASS controls=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " bodyBytes=" << valid.bytes.size() << '\n';
    return 0;
}

int runBoundarySplineFitPointCountCase() {
    const BoundaryPaths seed = makeBoundarySplineBody(3u, 2u, 2u, true);
    const BoundaryPaths valid =
        makeBoundarySplineBody(3u, 2u, kDashLimit, true);
    std::uint64_t countStartBit = 0;
    if (!scanBoundarySplineFitBody(valid, 3u, 3u, 2u, 2u,
                                   kDashLimit, kDashLimit, &countStartBit)) {
        std::cerr << "complete HATCH boundary-spline fit-point scan failed\n";
        return 1;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitLong(static_cast<std::int32_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitLong(static_cast<std::int32_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH spline fit-point count mutation changes field width\n";
        return 2;
    }
    BoundaryPaths overLimit = valid;
    if (!replaceEncodedBits(overLimit.bytes, countStartBit, overLimitField)
        || !scanBoundarySplineFitBody(overLimit, 3u, 3u, 2u, 2u,
                                      kDashLimit + 1u, kDashLimit)) {
        std::cerr << "complete over-limit HATCH fit-point scan failed\n";
        return 3;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(seed, kVersion)
        || !containsBoundarySplineFitShape(hatch, 3u, 2u, 2u)) {
        std::cerr << "valid AC1024 HATCH spline fit-point seed failed\n";
        return 4;
    }
    if (hatch.parseBoundary(overLimit, kVersion)
        || !containsBoundarySplineFitShape(hatch, 3u, 2u, 2u)) {
        std::cerr << "over-limit HATCH fit-point refusal or state "
                     "preservation failed\n";
        return 5;
    }
    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid, kVersion)
        || !containsBoundarySplineFitShape(hatch, 3u, 2u, kDashLimit)) {
        std::cerr << "corrected same-instance HATCH fit-point retry failed\n";
        return 6;
    }

    std::cout << "AC1024 HATCH complete boundary-spline fit-point count guard "
              << "and retry: PASS fitPoints=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " bodyBytes=" << valid.bytes.size() << '\n';
    return 0;
}

int runSeedPointCountCase() {
    std::vector<std::uint8_t> validBytes;
    if (!encodeSeedControl(kDashLimit, validBytes)) {
        std::cerr << "could not encode AC1021 HATCH seed-point control\n";
        return 1;
    }
    std::uint64_t countStartBit = 0;
    if (!scanSeedControl(validBytes, kDashLimit, &countStartBit)) {
        std::cerr << "complete HATCH seed-point run scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitLong(static_cast<std::int32_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitLong(static_cast<std::int32_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH seed-point count mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = validBytes;
    if (!replaceEncodedBits(overLimitBytes, countStartBit, overLimitField)
        || !scanSeedControl(overLimitBytes, kDashLimit + 1u)) {
        std::cerr << "complete over-limit HATCH seed-point scan failed\n";
        return 4;
    }

    TestableHatch hatch;
    dwgBuffer validInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &validInput, 0u)
        || !containsSeedRun(hatch)) {
        std::cerr << "valid AC1021 maximum HATCH seed-point control failed\n";
        return 5;
    }
    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size());
    if (hatch.parseDwg(kDashVersion, &overLimitInput, 0u)
        || !hatch.seedPoints.empty()) {
        std::cerr << "over-limit HATCH seed-point refusal or state reset failed\n";
        return 6;
    }
    dwgBuffer retryInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &retryInput, 0u)
        || !containsSeedRun(hatch)) {
        std::cerr << "corrected same-instance HATCH seed-point retry failed\n";
        return 7;
    }

    std::cout << "AC1021 HATCH complete seed-point count guard and retry: "
              << "PASS points=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " frameBytes=" << validBytes.size() << '\n';
    return 0;
}

int runPatternDashCountCase() {
    std::vector<std::uint8_t> validBytes;
    if (!encodeDashControl(kDashLimit, validBytes)) {
        std::cerr << "could not encode AC1021 HATCH dash control\n";
        return 1;
    }
    std::uint64_t countStartBit = 0;
    if (!scanDashControl(validBytes, kDashLimit, &countStartBit)) {
        std::cerr << "complete HATCH dash-run scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitShort(static_cast<std::uint16_t>(kDashLimit + 1u));
    dwgBufferW validField;
    validField.putBitShort(static_cast<std::uint16_t>(kDashLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "HATCH dash count mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = validBytes;
    if (!replaceEncodedBits(overLimitBytes, countStartBit, overLimitField)
        || !scanDashControl(overLimitBytes, kDashLimit + 1u)) {
        std::cerr << "complete over-limit HATCH dash control scan failed\n";
        return 4;
    }

    TestableHatch hatch;
    dwgBuffer validInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &validInput, 0u)
        || !containsDashRun(hatch)) {
        std::cerr << "valid AC1021 maximum HATCH dash control failed\n";
        return 5;
    }
    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size());
    if (hatch.parseDwg(kDashVersion, &overLimitInput, 0u)
        || !hatch.patternLines.empty() || hatch.deflines != 0) {
        std::cerr << "over-limit HATCH dash refusal or state reset failed\n";
        return 6;
    }
    dwgBuffer retryInput(validBytes.data(), validBytes.size());
    if (!hatch.parseDwg(kDashVersion, &retryInput, 0u)
        || !containsDashRun(hatch)) {
        std::cerr << "corrected same-instance HATCH dash retry failed\n";
        return 7;
    }

    std::cout << "AC1021 HATCH complete pattern dash count guard and retry: "
              << "PASS dashes=" << kDashLimit
              << " mutatedCount=" << kDashLimit + 1u
              << " frameBytes=" << validBytes.size() << '\n';
    return 0;
}

} // namespace

int runCountCase(bool vertexCountCase) {
    const BoundaryPaths valid = makeBoundaryPaths(1u, 3u);
    const std::uint32_t overLimitPathCount = vertexCountCase
        ? 1u : kPathLimit + 1u;
    const std::uint32_t overLimitVertexCount = vertexCountCase
        ? kPathLimit + 1u : 3u;
    const BoundaryPaths overLimit = makeBoundaryPaths(
        overLimitPathCount, overLimitVertexCount);
    if (!scanCompleteBoundaryBody(overLimit, overLimitPathCount,
                                  overLimitVertexCount)) {
        std::cerr << "complete HATCH boundary-body scan failed\n";
        return 1;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "valid AC1024 HATCH boundary control failed\n";
        return 2;
    }

    if (hatch.parseBoundary(overLimit) || !containsTriangle(hatch)) {
        std::cerr << "over-limit HATCH path refusal or state preservation failed\n";
        return 3;
    }

    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "corrected same-instance HATCH retry failed\n";
        return 4;
    }

    std::cout << "AC1024 HATCH complete "
              << (vertexCountCase ? "polyline vertex" : "boundary-path")
              << " count guard and retry: PASS "
              << (vertexCountCase ? "vertices=" : "paths=")
              << (vertexCountCase ? overLimit.vertexCount
                                  : overLimit.pathCount)
              << " bodyBytes=" << overLimit.bytes.size() << '\n';
    return 0;
}

int runBoundaryHandleCountCase() {
    const BoundaryPaths valid = makeBoundaryPaths(1u, 3u);
    const BoundaryPaths overLimit = makeBoundaryPaths(
        1u, 3u, kPathLimit + 1u);
    if (!scanCompleteBoundaryBody(overLimit, 1u, 3u)
        || !scanCompleteBoundaryHandleRun(overLimit)) {
        std::cerr << "complete HATCH boundary-handle control scan failed\n";
        return 1;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "valid AC1024 HATCH boundary control failed\n";
        return 2;
    }
    if (hatch.parseBoundary(overLimit) || !containsTriangle(hatch)) {
        std::cerr << "over-limit HATCH boundary-handle refusal or state "
                     "preservation failed\n";
        return 3;
    }

    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "corrected same-instance HATCH retry failed\n";
        return 4;
    }
    std::cout << "AC1024 HATCH complete boundary-handle count guard and retry: "
              << "PASS refs=" << overLimit.boundaryHandleCount
              << " bodyBytes=" << overLimit.bytes.size()
              << " handleBytes=" << overLimit.handleBytes.size() << '\n';
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 1)
        return runCountCase(false);
    if (argc == 2 && std::string_view(argv[1]) == "--polyline-vertex-count")
        return runCountCase(true);
    if (argc == 2 && std::string_view(argv[1]) == "--boundary-handle-count")
        return runBoundaryHandleCountCase();
    if (argc == 2 && std::string_view(argv[1]) == "--pattern-dash-count")
        return runPatternDashCountCase();
    if (argc == 2 && std::string_view(argv[1]) == "--seed-point-count")
        return runSeedPointCountCase();
    if (argc == 2 && std::string_view(argv[1]) == "--pattern-line-count")
        return runPatternLineCountCase();
    if (argc == 2
        && std::string_view(argv[1]) == "--boundary-spline-knot-count")
        return runBoundarySplineKnotCountCase();
    if (argc == 2
        && std::string_view(argv[1]) == "--boundary-spline-control-count")
        return runBoundarySplineControlCountCase();
    if (argc == 2
        && std::string_view(argv[1]) == "--boundary-spline-fit-point-count")
        return runBoundarySplineFitPointCountCase();
    if (argc == 2
        && std::string_view(argv[1]) == "--gradient-color-count")
        return runGradientColorCountCase();
    if (argc == 2
        && std::string_view(argv[1]) == "--gradient-string-budget-length")
        return runGradientTextBudgetLengthCase();
    if (argc == 2
        && std::string_view(argv[1]) == "--gradient-book-string-budget-length")
        return runGradientTextBudgetLengthCase(true);
    if (argc == 2
        && std::string_view(argv[1]) == "--gradient-all-field-budget-length")
        return runGradientAllFieldBudgetLengthCase();
    return 2;
}
