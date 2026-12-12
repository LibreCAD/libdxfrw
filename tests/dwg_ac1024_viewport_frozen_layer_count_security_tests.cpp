#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kFrozenLayerLimit = 512u;

class ViewportProbe final : public DRW_Viewport {
public:
    using DRW_Viewport::encodeDwg;
    using DRW_Viewport::parseDwg;
    bool parseCommonPrefix(dwgBuffer& buffer) {
        return DRW_Entity::parseDwgCommon(kVersion, &buffer, 0u);
    }
};

struct ViewportFrame {
    std::vector<std::uint8_t> bodyBytes;
    std::vector<std::uint8_t> stringBytes;
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::size_t stringStreamStartByte {0u};
    std::size_t handleStreamStartByte {0u};
};

bool makeViewportFrame(ViewportProbe& source, ViewportFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);

    dwgBufferW body(&codec);
    dwgBufferW strings(&codec);
    dwgBufferW handles(&codec);
    if (!source.encodeDwg(kVersion, &body, 0u, &strings, &handles))
        return false;

    body.alignToByte();
    frame.bodyBytes = body.data();
    frame.stringBytes = strings.data();
    frame.stringStreamStartByte = body.size();
    if (!strings.data().empty())
        body.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        body.putBit(0u);
    const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1u);

    if (!body.isGood() || !handles.isGood() || body.bitPos() != 0u
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    frame.bytes = body.data();
    frame.handleStreamStartByte = frame.bytes.size();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                       handles.data().end());
    return true;
}

bool scanFrozenLayerCount(const ViewportFrame& frame,
                          std::uint32_t expectedCount,
                          std::uint64_t* countStartBit) {
    if (frame.bodyBytes.empty() || countStartBit == nullptr)
        return false;
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
    ViewportProbe prefix;
    if (!prefix.parseCommonPrefix(body) || !body.isGood())
        return false;

    for (int field = 0; field < 5; ++field)
        (void)body.getBitDouble(); // Base point and paper-space dimensions.
    for (int field = 0; field < 12; ++field)
        (void)body.getBitDouble(); // Target, direction, view and snap fields.
    for (int field = 0; field < 8; ++field)
        (void)body.getRawDouble(); // Centers and grid/snap spacing.
    (void)body.getBitShort(); // Circle zoom.
    (void)body.getBitShort(); // Major grid lines.
    *countStartBit = body.getPosition() * 8u + body.getBitPos();
    const std::int32_t count = body.getBitLong();
    return body.isGood() && count >= 0
        && static_cast<std::uint32_t>(count) == expectedCount;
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
                           >> (7u - index % 8u)) & 1u) != 0u;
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

bool differsOnlyWithinBits(const std::vector<std::uint8_t>& original,
                           const std::vector<std::uint8_t>& mutated,
                           std::uint64_t startBit,
                           std::uint64_t bitCount) {
    if (original.size() != mutated.size()
        || startBit > static_cast<std::uint64_t>(original.size()) * 8u
        || bitCount > static_cast<std::uint64_t>(original.size()) * 8u
            - startBit)
        return false;
    for (std::uint64_t bit = 0;
         bit < static_cast<std::uint64_t>(original.size()) * 8u; ++bit) {
        if (bit >= startBit && bit - startBit < bitCount)
            continue;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            0x80u >> (bit % 8u));
        if ((original[bit / 8u] & mask) != (mutated[bit / 8u] & mask))
            return false;
    }
    return true;
}

bool containsFrozenLayerRun(const ViewportProbe& viewport,
                            const std::vector<std::uint32_t>& expected) {
    return viewport.frozenLayerHandles == expected
        && viewport.handle == 0x700u;
}

int runFrozenLayerCountCase() {
    ViewportProbe source;
    source.handle = 0x700u;
    source.parentHandle = 0x710u;
    source.frozenLayerHandles.reserve(kFrozenLayerLimit);
    std::vector<std::uint32_t> expectedHandles;
    expectedHandles.reserve(kFrozenLayerLimit);
    for (std::uint32_t index = 0; index < kFrozenLayerLimit; ++index) {
        const std::uint32_t handle = 0x1000u + index;
        source.frozenLayerHandles.push_back(handle);
        expectedHandles.push_back(handle);
    }
    source.clipBoundaryHandle = 0x9000u;
    source.namedUcsHandle = 0x9001u;
    source.baseUcsHandle = 0x9002u;

    ViewportFrame frame;
    if (!makeViewportFrame(source, frame)) {
        std::cerr << "could not encode AC1024 VIEWPORT frozen-layer control\n";
        return 1;
    }
    std::uint64_t countStartBit = 0u;
    if (!scanFrozenLayerCount(frame, kFrozenLayerLimit, &countStartBit)) {
        std::cerr << "complete AC1024 VIEWPORT frozen-layer count scan failed\n";
        return 2;
    }

    dwgBufferW overLimitField;
    overLimitField.putBitLong(static_cast<std::int32_t>(kFrozenLayerLimit + 1u));
    dwgBufferW validField;
    validField.putBitLong(static_cast<std::int32_t>(kFrozenLayerLimit));
    if (overLimitField.bitCount() != validField.bitCount()) {
        std::cerr << "VIEWPORT frozen-layer count mutation changes field width\n";
        return 3;
    }
    std::vector<std::uint8_t> overLimitBytes = frame.bytes;
    if (!replaceEncodedBits(overLimitBytes, countStartBit, overLimitField)
        || !differsOnlyWithinBits(frame.bytes, overLimitBytes, countStartBit,
                                  validField.bitCount())) {
        std::cerr << "VIEWPORT count mutation changed other frame bits\n";
        return 4;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    ViewportProbe parsed;
    dwgBuffer validInput(frame.bytes.data(), frame.bytes.size(), &codec);
    if (!parsed.parseDwg(kVersion, &validInput, frame.handleBits)
        || !validInput.isGood()
        || !containsFrozenLayerRun(parsed, expectedHandles)) {
        std::cerr << "valid AC1024 VIEWPORT frozen-layer control failed\n";
        return 5;
    }

    dwgBuffer overLimitInput(overLimitBytes.data(), overLimitBytes.size(),
                             &codec);
    if (parsed.parseDwg(kVersion, &overLimitInput, frame.handleBits)
        || overLimitInput.isGood() || parsed.handle != 0u
        || !parsed.frozenLayerHandles.empty()) {
        std::cerr << "over-limit VIEWPORT count refusal or reset failed\n";
        return 6;
    }

    dwgBuffer retryInput(frame.bytes.data(), frame.bytes.size(), &codec);
    if (!parsed.parseDwg(kVersion, &retryInput, frame.handleBits)
        || !retryInput.isGood()
        || !containsFrozenLayerRun(parsed, expectedHandles)) {
        std::cerr << "corrected same-instance VIEWPORT retry failed\n";
        return 7;
    }

    std::cout << "AC1024 VIEWPORT frozen-layer count guard and retry: PASS "
              << "layers=" << kFrozenLayerLimit
              << " mutatedCount=" << kFrozenLayerLimit + 1u
              << " handleBits=" << frame.handleBits
              << " frameBytes=" << frame.bytes.size() << '\n';
    return 0;
}

int runHandleTailTruncationCase() {
    ViewportProbe source;
    source.handle = 0x700u;
    source.parentHandle = 0x710u;
    source.pswidth = 123.75;
    source.frozenLayerHandles = {0x1000u};
    source.clipBoundaryHandle = 0x9000u;
    source.namedUcsHandle = 0x9001u;
    source.baseUcsHandle = 0x9002u;
    source.backgroundHandle = 0x9003u;
    source.visualStyleHandle = 0x9004u;
    source.shadePlotHandle = 0x9005u;

    ViewportFrame frame;
    if (!makeViewportFrame(source, frame)
        || frame.handleStreamStartByte >= frame.bytes.size()
        || frame.handleBits == 0u
        || frame.bytes.size() - frame.handleStreamStartByte
            != (frame.handleBits + 7u) / 8u) {
        std::cerr << "could not encode AC1024 VIEWPORT handle-tail control\n";
        return 1;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    ViewportProbe parsed;
    dwgBuffer validInput(frame.bytes.data(), frame.bytes.size(), &codec);
    if (!parsed.parseDwg(kVersion, &validInput, frame.handleBits)
        || !validInput.isGood() || parsed.handle != source.handle
        || parsed.pswidth != source.pswidth
        || parsed.frozenLayerHandles != source.frozenLayerHandles
        || parsed.clipBoundaryHandle != source.clipBoundaryHandle
        || parsed.namedUcsHandle != source.namedUcsHandle
        || parsed.baseUcsHandle != source.baseUcsHandle
        || parsed.backgroundHandle != source.backgroundHandle
        || parsed.visualStyleHandle != source.visualStyleHandle
        || parsed.shadePlotHandle != source.shadePlotHandle) {
        std::cerr << "valid AC1024 VIEWPORT handle-tail control failed\n";
        return 2;
    }

    std::vector<std::uint8_t> truncatedBytes = frame.bytes;
    truncatedBytes.pop_back();
    if (truncatedBytes.size() <= frame.handleStreamStartByte) {
        std::cerr << "VIEWPORT truncation did not remove a handle-stream byte\n";
        return 3;
    }
    dwgBuffer truncatedInput(truncatedBytes.data(), truncatedBytes.size(),
                             &codec);
    if (parsed.parseDwg(kVersion, &truncatedInput, frame.handleBits)
        || truncatedInput.isGood() || parsed.handle != 0u
        || parsed.pswidth != 205.0 || !parsed.frozenLayerHandles.empty()
        || parsed.clipBoundaryHandle != 0u || parsed.namedUcsHandle != 0u
        || parsed.baseUcsHandle != 0u || parsed.backgroundHandle != 0u
        || parsed.visualStyleHandle != 0u || parsed.shadePlotHandle != 0u) {
        std::cerr << "truncated VIEWPORT handle tail did not refuse and reset\n";
        return 4;
    }

    dwgBuffer retryInput(frame.bytes.data(), frame.bytes.size(), &codec);
    if (!parsed.parseDwg(kVersion, &retryInput, frame.handleBits)
        || !retryInput.isGood() || parsed.handle != source.handle
        || parsed.pswidth != source.pswidth
        || parsed.frozenLayerHandles != source.frozenLayerHandles
        || parsed.clipBoundaryHandle != source.clipBoundaryHandle
        || parsed.namedUcsHandle != source.namedUcsHandle
        || parsed.baseUcsHandle != source.baseUcsHandle
        || parsed.backgroundHandle != source.backgroundHandle
        || parsed.visualStyleHandle != source.visualStyleHandle
        || parsed.shadePlotHandle != source.shadePlotHandle) {
        std::cerr << "corrected same-object VIEWPORT retry failed\n";
        return 5;
    }

    std::cout << "AC1024 VIEWPORT handle-tail truncation and retry: PASS "
              << "truncatedBytes=1 handleBits=" << frame.handleBits
              << " frameBytes=" << frame.bytes.size() << '\n';
    return 0;
}

int runStringStreamTruncationCase() {
    ViewportProbe source;
    source.handle = 0x700u;
    source.parentHandle = 0x710u;
    source.pswidth = 123.75;
    source.styleSheet = "support.ctb";
    source.frozenLayerHandles = {0x1000u};
    source.clipBoundaryHandle = 0x9000u;
    source.namedUcsHandle = 0x9001u;
    source.baseUcsHandle = 0x9002u;
    source.backgroundHandle = 0x9003u;
    source.visualStyleHandle = 0x9004u;
    source.shadePlotHandle = 0x9005u;

    ViewportFrame frame;
    if (!makeViewportFrame(source, frame)
        || frame.stringBytes.empty()
        || frame.stringStreamStartByte + frame.stringBytes.size()
            > frame.handleStreamStartByte) {
        std::cerr << "could not encode AC1024 VIEWPORT string-stream control\n";
        return 1;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    ViewportProbe parsed;
    dwgBuffer validInput(frame.bytes.data(), frame.bytes.size(), &codec);
    if (!parsed.parseDwg(kVersion, &validInput, frame.handleBits)
        || !validInput.isGood() || parsed.handle != source.handle
        || parsed.pswidth != source.pswidth
        || parsed.styleSheet != source.styleSheet
        || parsed.frozenLayerHandles != source.frozenLayerHandles
        || parsed.clipBoundaryHandle != source.clipBoundaryHandle
        || parsed.namedUcsHandle != source.namedUcsHandle
        || parsed.baseUcsHandle != source.baseUcsHandle
        || parsed.backgroundHandle != source.backgroundHandle
        || parsed.visualStyleHandle != source.visualStyleHandle
        || parsed.shadePlotHandle != source.shadePlotHandle) {
        std::cerr << "valid AC1024 VIEWPORT string-stream control failed\n";
        return 2;
    }

    std::vector<std::uint8_t> truncatedBytes = frame.bytes;
    const std::size_t removedByte = frame.stringStreamStartByte
        + frame.stringBytes.size() - 1u;
    if (removedByte >= frame.handleStreamStartByte
        || removedByte >= truncatedBytes.size()) {
        std::cerr << "VIEWPORT truncation does not point inside string stream\n";
        return 3;
    }
    truncatedBytes.erase(truncatedBytes.begin()
                             + static_cast<std::ptrdiff_t>(removedByte));
    dwgBuffer truncatedInput(truncatedBytes.data(), truncatedBytes.size(),
                             &codec);
    if (parsed.parseDwg(kVersion, &truncatedInput, frame.handleBits)
        || truncatedInput.isGood() || parsed.handle != 0u
        || parsed.pswidth != 205.0 || !parsed.styleSheet.empty()
        || !parsed.frozenLayerHandles.empty()
        || parsed.clipBoundaryHandle != 0u || parsed.namedUcsHandle != 0u
        || parsed.baseUcsHandle != 0u || parsed.backgroundHandle != 0u
        || parsed.visualStyleHandle != 0u || parsed.shadePlotHandle != 0u) {
        std::cerr << "truncated VIEWPORT string stream did not refuse and reset\n";
        return 4;
    }

    dwgBuffer retryInput(frame.bytes.data(), frame.bytes.size(), &codec);
    if (!parsed.parseDwg(kVersion, &retryInput, frame.handleBits)
        || !retryInput.isGood() || parsed.handle != source.handle
        || parsed.pswidth != source.pswidth
        || parsed.styleSheet != source.styleSheet
        || parsed.frozenLayerHandles != source.frozenLayerHandles
        || parsed.clipBoundaryHandle != source.clipBoundaryHandle
        || parsed.namedUcsHandle != source.namedUcsHandle
        || parsed.baseUcsHandle != source.baseUcsHandle
        || parsed.backgroundHandle != source.backgroundHandle
        || parsed.visualStyleHandle != source.visualStyleHandle
        || parsed.shadePlotHandle != source.shadePlotHandle) {
        std::cerr << "corrected same-object VIEWPORT string-stream retry failed\n";
        return 5;
    }

    std::cout << "AC1024 VIEWPORT string-stream truncation and retry: PASS "
              << "truncatedBytes=1 stringBytes=" << frame.stringBytes.size()
              << " frameBytes=" << frame.bytes.size() << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--truncation-corpus")
        return runHandleTailTruncationCase();
    if (argc == 2 && std::string(argv[1]) == "--string-stream-truncation")
        return runStringStreamTruncationCase();
    if (argc != 1) {
        std::cerr << "unknown security test mode\n";
        return 64;
    }
    return runFrozenLayerCountCase();
}
