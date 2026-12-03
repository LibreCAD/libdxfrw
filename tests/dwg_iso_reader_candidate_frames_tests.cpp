#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

#include "intern/dwgreader24.h"
#include "intern/dwgbufferw.h"

namespace {

using FrameHandles = DwgIsoReaderCandidateRequest::FrameHandles;
constexpr std::size_t kFrameCount = DwgIsoReaderCandidateRequest::FrameCount;

std::array<std::uint16_t, kFrameCount> expectedTypes() {
    return {{static_cast<std::uint16_t>(dwgType::LINE),
             DRW::DwgBlockRecordObjectType,
             DRW::DwgBlockControlObjectType,
             DRW::DwgAppIdObjectType,
             DRW::DwgAppIdControlObjectType,
             DRW::DwgLayerObjectType,
             DRW::DwgLayerControlObjectType}};
}

struct GeneratedFrames {
    std::vector<std::uint8_t> bytes;
    FrameHandles handles{};
    std::array<std::uint32_t, kFrameCount> offsets{};
    std::array<std::uint32_t, kFrameCount> bodyOffsets{};
    std::array<std::vector<std::uint8_t>, kFrameCount> bodies{};
    std::array<std::uint16_t, kFrameCount> types{};
};

bool buildFrames(GeneratedFrames &frames,
                 const std::array<std::size_t, kFrameCount> &bodySizes,
                 int wrongTypeSlot = -1, int corruptCrcSlot = -1) {
    frames = {};
    frames.types = expectedTypes();
    if (wrongTypeSlot >= 0 &&
        static_cast<std::size_t>(wrongTypeSlot) < kFrameCount) {
        frames.types[static_cast<std::size_t>(wrongTypeSlot)] =
            frames.types[(static_cast<std::size_t>(wrongTypeSlot) + 1u) % kFrameCount];
    }

    dwgBufferW stream;
    for (std::size_t i = 0; i < kFrameCount; ++i) {
        const std::size_t bodySize = bodySizes[i];
        if (bodySize < 2u || bodySize > 70000u)
            return false;

        dwgBufferW body;
        body.putObjType(DRW::AC1024, frames.types[i]);
        while (body.size() < bodySize)
            body.putRawChar8(static_cast<std::uint8_t>(0x30u + i));
        if (!body.isGood() || body.size() != bodySize || body.bitPos() != 2u)
            return false;

        frames.handles[i] = static_cast<std::uint32_t>(0x100u + i);
        frames.offsets[i] = static_cast<std::uint32_t>(stream.size());
        frames.bodyOffsets[i] = frames.offsets[i] +
            static_cast<std::uint32_t>(body.size() < 32768u ? 3u : 5u);
        frames.bodies[i] = body.data();

        const std::size_t frameStart = stream.size();
        stream.putModularShort(static_cast<std::int32_t>(body.size()));
        if (!stream.putUModularChar(0u))
            return false;
        for (const std::uint8_t byte : body.data())
            stream.putRawChar8(byte);
        const std::uint16_t crc = stream.crc16(0xC0C1u, frameStart, stream.size());
        stream.putRawShort16(crc);
        if (!stream.isGood())
            return false;
        if (corruptCrcSlot == static_cast<int>(i))
            stream.data().back() ^= 0x01u;
    }
    frames.bytes = stream.data();
    return true;
}

std::array<std::size_t, kFrameCount> filledSizes(std::size_t value) {
    std::array<std::size_t, kFrameCount> result{};
    result.fill(value);
    return result;
}

} // namespace

class DwgReadObservationTestAccess {
public:
    static void seedSource(dwgReader24 &reader, const GeneratedFrames &frames,
                           DRW::Version version = DRW::AC1024) {
        reader.clearDwgIsoReaderCandidateFrames();
        reader.version = version;
        reader.ObjectMap.clear();
        reader.m_dwgSourceFrameLedger.clear();
        reader.m_dwgSourceFrameIndexes.clear();
        reader.m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        for (std::size_t i = 0; i < kFrameCount; ++i) {
            const std::uint64_t ordinal = 4000u + i;
            reader.ObjectMap.emplace(
                frames.handles[i],
                objHandle{frames.types[i], frames.handles[i], frames.offsets[i],
                          ordinal, DRW_DwgFrameOffsetSpace::DecodedBuffer});
            DRW_DwgFrameCoverageEntry source;
            source.m_handle = frames.handles[i];
            source.m_sourceOffset = frames.offsets[i];
            source.m_sourceMapOrdinal = ordinal;
            source.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            reader.m_dwgSourceFrameIndexes.emplace(frames.handles[i], i);
            reader.m_dwgSourceFrameLedger.push_back(source);
        }
    }

    static bool request(dwgReader24 &reader, const FrameHandles &handles) {
        return reader.requestDwgIsoReaderCandidateFrames(handles);
    }

    static void capture(dwgReader24 &reader, const GeneratedFrames &frames) {
        dwgBuffer source(frames.bytes.data(), frames.bytes.size());
        reader.captureDwgIsoReaderCandidateFrames(&source);
    }

    static bool hasCandidate(const dwgReader24 &reader) {
        return reader.m_dwgIsoReaderCandidate != nullptr;
    }

    static bool failed(const dwgReader24 &reader) {
        return reader.m_dwgIsoReaderCandidate != nullptr &&
               reader.m_dwgIsoReaderCandidate->captureFailed;
    }

    static bool complete(const dwgReader24 &reader) {
        return reader.m_dwgIsoReaderCandidate != nullptr &&
               reader.m_dwgIsoReaderCandidate->complete;
    }

    static std::size_t retainedBytes(const dwgReader24 &reader) {
        return reader.m_dwgIsoReaderCandidate == nullptr
                   ? 0u
                   : reader.m_dwgIsoReaderCandidate->retainedBodyBytes;
    }

    static bool matches(const dwgReader24 &reader, const GeneratedFrames &frames) {
        if (!complete(reader) || retainedBytes(reader) !=
                                     [&frames]() {
                                         std::size_t size = 0u;
                                         for (const auto &body : frames.bodies)
                                             size += body.size();
                                         return size;
                                     }())
            return false;
        const auto &candidate = *reader.m_dwgIsoReaderCandidate;
        for (std::size_t i = 0; i < kFrameCount; ++i) {
            const auto &frame = candidate.frames[i];
            if (frame.handle != frames.handles[i] ||
                frame.sourceOffset != frames.offsets[i] ||
                frame.sourceOrdinal != 4000u + i ||
                frame.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer ||
                frame.encodedType != frames.types[i] ||
                frame.resolvedType != expectedTypes()[i] ||
                frame.objectDataBitSize != frames.bodies[i].size() * 8u ||
                frame.handleStreamBitSize != 0u ||
                frame.body != frames.bodies[i])
                return false;
        }
        return true;
    }

    static bool framesAreEmpty(const dwgReader24 &reader) {
        if (reader.m_dwgIsoReaderCandidate == nullptr)
            return false;
        for (const auto &frame : reader.m_dwgIsoReaderCandidate->frames) {
            if (!frame.body.empty() || frame.handle != DRW::NoHandle ||
                frame.sourceOffset != 0u || frame.sourceOrdinal != 0u)
                return false;
        }
        return reader.m_dwgIsoReaderCandidate->retainedBodyBytes == 0u &&
               !reader.m_dwgIsoReaderCandidate->complete;
    }
};

int main() {
    int failures = 0;
    const auto expect = [&failures](bool condition, const char *message) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << message << '\n';
        }
    };

    const std::vector<std::uint8_t> empty;
    dwgReader24 reader(std::make_unique<dwgBuffer>(empty.data(), empty.size()), nullptr);

    GeneratedFrames valid;
    expect(buildFrames(valid, filledSizes(32u)), "valid seven-frame source generated");
    DwgReadObservationTestAccess::seedSource(reader, valid);
    expect(!DwgReadObservationTestAccess::hasCandidate(reader),
           "unrequested sink retains no candidate state");
    DwgReadObservationTestAccess::capture(reader, valid);
    expect(!DwgReadObservationTestAccess::hasCandidate(reader),
           "capture without an opt-in request is a no-op");

    expect(DwgReadObservationTestAccess::request(reader, valid.handles),
           "valid AC1024 named-slot request accepted");
    DwgReadObservationTestAccess::capture(reader, valid);
    expect(DwgReadObservationTestAccess::matches(reader, valid),
           "all seven CRC-accepted frame copies preserve slot and source metadata");
    for (std::size_t i = 0; i < kFrameCount; ++i)
        valid.bytes[valid.bodyOffsets[i]] ^= 0xFFu;
    expect(DwgReadObservationTestAccess::matches(reader, valid),
           "source mutation leaves the retained owned body copies unchanged");

    GeneratedFrames validAgain;
    expect(buildFrames(validAgain, filledSizes(32u)), "retry source generated");
    DwgReadObservationTestAccess::seedSource(reader, validAgain);
    expect(DwgReadObservationTestAccess::request(reader, validAgain.handles),
           "reader accepts a new request after reset");
    DwgReadObservationTestAccess::capture(reader, validAgain);
    expect(DwgReadObservationTestAccess::matches(reader, validAgain),
           "retained copies remain intact and match the immutable source snapshot");

    FrameHandles duplicate = validAgain.handles;
    duplicate[1] = duplicate[0];
    DwgReadObservationTestAccess::seedSource(reader, validAgain);
    expect(!DwgReadObservationTestAccess::request(reader, duplicate) &&
               !DwgReadObservationTestAccess::hasCandidate(reader),
           "duplicate requested handles decline capture before allocation");
    FrameHandles nullHandle = validAgain.handles;
    nullHandle[2] = DRW::NoHandle;
    expect(!DwgReadObservationTestAccess::request(reader, nullHandle) &&
               !DwgReadObservationTestAccess::hasCandidate(reader),
           "null requested handle declines capture before allocation");
    DwgReadObservationTestAccess::seedSource(reader, validAgain, DRW::AC1021);
    expect(!DwgReadObservationTestAccess::request(reader, validAgain.handles) &&
               !DwgReadObservationTestAccess::hasCandidate(reader),
           "non-AC1024 reader declines capture before allocation");

    GeneratedFrames wrongType;
    expect(buildFrames(wrongType, filledSizes(32u), 0), "wrong-type source generated");
    DwgReadObservationTestAccess::seedSource(reader, wrongType);
    expect(DwgReadObservationTestAccess::request(reader, wrongType.handles),
           "wrong-type request itself is well formed");
    DwgReadObservationTestAccess::capture(reader, wrongType);
    expect(DwgReadObservationTestAccess::failed(reader) &&
               DwgReadObservationTestAccess::framesAreEmpty(reader),
           "wrong resolved slot type fails atomically without retained bodies");

    GeneratedFrames badCrc;
    expect(buildFrames(badCrc, filledSizes(32u), -1, 3), "bad-CRC source generated");
    DwgReadObservationTestAccess::seedSource(reader, badCrc);
    expect(DwgReadObservationTestAccess::request(reader, badCrc.handles),
           "bad-CRC request itself is well formed");
    DwgReadObservationTestAccess::capture(reader, badCrc);
    expect(DwgReadObservationTestAccess::failed(reader) &&
               DwgReadObservationTestAccess::framesAreEmpty(reader),
           "CRC failure discards every previously inspected frame atomically");

    auto oversizedSizes = filledSizes(32u);
    oversizedSizes[0] = 65537u;
    GeneratedFrames oversized;
    expect(buildFrames(oversized, oversizedSizes), "over-cap frame source generated");
    DwgReadObservationTestAccess::seedSource(reader, oversized);
    expect(DwgReadObservationTestAccess::request(reader, oversized.handles),
           "over-cap request itself is well formed");
    DwgReadObservationTestAccess::capture(reader, oversized);
    expect(DwgReadObservationTestAccess::failed(reader) &&
               DwgReadObservationTestAccess::framesAreEmpty(reader),
           "per-frame byte cap refuses the source atomically");

    GeneratedFrames aggregate;
    expect(buildFrames(aggregate, filledSizes(40000u)),
           "aggregate-over-cap source generated");
    DwgReadObservationTestAccess::seedSource(reader, aggregate);
    expect(DwgReadObservationTestAccess::request(reader, aggregate.handles),
           "aggregate-over-cap request itself is well formed");
    DwgReadObservationTestAccess::capture(reader, aggregate);
    expect(DwgReadObservationTestAccess::failed(reader) &&
               DwgReadObservationTestAccess::framesAreEmpty(reader),
           "aggregate byte cap refuses the source atomically");

    GeneratedFrames malformed;
    expect(buildFrames(malformed, filledSizes(32u), -1, 0),
           "malformed first attempt generated");
    DwgReadObservationTestAccess::seedSource(reader, malformed);
    expect(DwgReadObservationTestAccess::request(reader, malformed.handles),
           "malformed attempt request accepted");
    DwgReadObservationTestAccess::capture(reader, malformed);
    expect(DwgReadObservationTestAccess::failed(reader) &&
               DwgReadObservationTestAccess::framesAreEmpty(reader),
           "malformed attempt leaves candidate empty");
    DwgReadObservationTestAccess::seedSource(reader, validAgain);
    expect(DwgReadObservationTestAccess::request(reader, validAgain.handles),
           "same reader accepts corrected request after reset");
    DwgReadObservationTestAccess::capture(reader, validAgain);
    expect(DwgReadObservationTestAccess::matches(reader, validAgain),
           "same reader captures corrected frames after reset");

    if (failures == 0)
        std::cout << "PASS: ISO reader candidate frame controls\n";
    return failures == 0 ? 0 : 1;
}
