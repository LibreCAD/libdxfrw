#include <array>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "dx_iface.h"
#include "libdwgr.h"
#include "intern/dwgreader24.h"
#include "intern/dwgbufferw.h"

namespace allocationProbe {
struct Stats {
    std::size_t calls{0u};
    std::size_t bytes{0u};
};
bool active = false;
Stats stats;

void begin() noexcept {
    stats = {};
    active = true;
}

Stats finish() noexcept {
    active = false;
    return stats;
}
} // namespace allocationProbe

void *operator new(std::size_t size) {
    if (allocationProbe::active) {
        ++allocationProbe::stats.calls;
        allocationProbe::stats.bytes += size;
    }
    if (void *memory = std::malloc(size == 0u ? 1u : size))
        return memory;
    throw std::bad_alloc();
}

void *operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void *memory, std::size_t) noexcept { std::free(memory); }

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

struct CallbackCounts {
    std::size_t blocks{0u};
    std::size_t blockBegins{0u};
    std::size_t blockEnds{0u};
    std::size_t lines{0u};
    std::size_t lwpolylines{0u};
    std::size_t texts{0u};
    std::size_t inserts{0u};
    std::size_t layers{0u};
    std::size_t appIds{0u};

    bool operator==(const CallbackCounts &other) const {
        return blocks == other.blocks && blockBegins == other.blockBegins &&
               blockEnds == other.blockEnds && lines == other.lines &&
               lwpolylines == other.lwpolylines && texts == other.texts &&
               inserts == other.inserts && layers == other.layers &&
               appIds == other.appIds;
    }
};

class CallbackAuditIface : public dx_iface {
public:
    CallbackCounts counts;

    void addBlock(const DRW_Block &data) override {
        ++counts.blocks;
        dx_iface::addBlock(data);
    }
    void setBlock(int data) override {
        ++counts.blockBegins;
        dx_iface::setBlock(data);
    }
    void endBlock() override {
        ++counts.blockEnds;
        dx_iface::endBlock();
    }
    void addLine(const DRW_Line &data) override {
        ++counts.lines;
        dx_iface::addLine(data);
    }
    void addLWPolyline(const DRW_LWPolyline &data) override {
        ++counts.lwpolylines;
        dx_iface::addLWPolyline(data);
    }
    void addText(const DRW_Text &data) override {
        ++counts.texts;
        dx_iface::addText(data);
    }
    void addInsert(const DRW_Insert &data) override {
        ++counts.inserts;
        dx_iface::addInsert(data);
    }
    void addLayer(const DRW_Layer &data) override {
        ++counts.layers;
        dx_iface::addLayer(data);
    }
    void addAppId(const DRW_AppId &data) override {
        ++counts.appIds;
        dx_iface::addAppId(data);
    }
};

class DeclinedCandidateIface final : public CallbackAuditIface,
                                     public DwgIsoReaderCandidateRequest {
public:
    bool dwgIsoReaderCandidateFrameHandles(
        FrameHandles &) const noexcept override {
        return false;
    }
};

class CandidateCaptureIface final : public CallbackAuditIface,
                                    public DwgIsoReaderCandidateRequest {
public:
    static constexpr FrameHandles selectedHandles{{
        0x2159u, 0x127u, 0x01u, 0x1FBu, 0x1Bu, 0x04u, 0x10u}};

    bool dwgIsoReaderCandidateFrameHandles(
        FrameHandles &handles) const noexcept override {
        handles = selectedHandles;
        return true;
    }

    void dwgIsoReaderCandidateCaptureFinished(
        const Frames &frames, std::size_t retainedBodyBytes,
        bool captureComplete, bool captureFailed) noexcept override {
        ++resultCallbackCount;
        callbackCountsAtResult = counts;
        captureCompleteResult = captureComplete;
        captureFailedResult = captureFailed;
        try {
            capturedFrames = frames;
            capturedBodyBytes = retainedBodyBytes;
        } catch (...) {
            copyFailed = true;
        }
    }

    Frames capturedFrames{};
    CallbackCounts callbackCountsAtResult{};
    std::size_t capturedBodyBytes{0u};
    std::size_t resultCallbackCount{0u};
    bool captureCompleteResult{false};
    bool captureFailedResult{false};
    bool copyFailed{false};
};

struct ExpectedSourceFrame {
    std::uint32_t handle;
    std::uint64_t ordinal;
    std::uint32_t offset;
    std::uint32_t bodyBytes;
    std::uint32_t handleBits;
    std::uint16_t resolvedType;
};

bool sourceBoundCapture(const std::string &path) {
    const auto fail = [](const char *message) {
        std::cerr << "FAIL: pinned source capture: " << message << '\n';
        return false;
    };
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return fail("input could not be opened");
    const std::vector<char> sourceBytes{
        std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    if (sourceBytes.size() != 128233u || sourceBytes.size() < 6u ||
        std::string(sourceBytes.data(), 6u) != "AC1024")
        return fail("input size or version differs from the pinned source");
    std::uint64_t fingerprint = 14695981039346656037ull;
    for (const char byte : sourceBytes) {
        fingerprint ^= static_cast<std::uint8_t>(byte);
        fingerprint *= 1099511628211ull;
    }
    if (fingerprint != 0x54de3ffd1828f13cull)
        return fail("input fingerprint differs from the pinned source");

    dx_data baselineData;
    CallbackAuditIface baseline;
    if (!baseline.fileImport(path, &baselineData, false))
        return fail("ordinary baseline import failed");

    dx_data candidateData;
    CandidateCaptureIface candidate;
    if (!candidate.fileImport(path, &candidateData, false))
        return fail("opt-in candidate import failed");
    if (candidate.resultCallbackCount != 1u)
        return fail("successful full read did not deliver one complete candidate");
    if (!candidate.captureCompleteResult) {
        std::cerr << "FAIL: candidate frame capture did not complete; failed="
                  << (candidate.captureFailedResult ? "true" : "false")
                  << " retained=" << candidate.capturedBodyBytes << '\n';
        return false;
    }
    if (candidate.copyFailed)
        return fail("test sink could not copy the callback view");
    if (!(candidate.callbackCountsAtResult == candidate.counts))
        return fail("result arrived before ordinary callbacks finished");
    if (!(candidate.counts == baseline.counts))
        return fail("selected ordinary callback counts changed with opt-in capture");
    if (baselineData.sourceFormat != dx_source_format::DWG ||
        candidateData.sourceFormat != dx_source_format::DWG ||
        baselineData.sourceVersion != DRW::AC1024 ||
        candidateData.sourceVersion != DRW::AC1024 ||
        baselineData.dwgReadOutcome.error != candidateData.dwgReadOutcome.error ||
        baselineData.dwgReadOutcome.observations.entityParseFailures !=
            candidateData.dwgReadOutcome.observations.entityParseFailures ||
        baselineData.dwgReadOutcome.observations.objectParseFailures !=
            candidateData.dwgReadOutcome.observations.objectParseFailures)
        return fail("read version, error or parse-failure counters changed");

    const std::array<ExpectedSourceFrame, kFrameCount> expected{{
        {0x2159u, 253u, 48130u, 61u, 45u,
         static_cast<std::uint16_t>(dwgType::LINE)},
        {0x127u, 110u, 5304u, 2634u, 2912u,
         DRW::DwgBlockRecordObjectType},
        {0x01u, 0u, 4u, 22u, 134u, DRW::DwgBlockControlObjectType},
        {0x1FBu, 116u, 267u, 45u, 28u, DRW::DwgAppIdObjectType},
        {0x1Bu, 24u, 232u, 29u, 190u, DRW::DwgAppIdControlObjectType},
        {0x04u, 3u, 45041u, 30u, 102u, DRW::DwgLayerObjectType},
        {0x10u, 15u, 142u, 12u, 54u, DRW::DwgLayerControlObjectType},
    }};
    std::size_t expectedRetainedBytes = 0u;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto &actual = candidate.capturedFrames[i];
        const auto &want = expected[i];
        if (actual.handle != want.handle ||
            actual.sourceOrdinal != want.ordinal ||
            actual.sourceOffset != want.offset ||
            actual.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer ||
            actual.resolvedType != want.resolvedType ||
            actual.objectDataBitSize != want.bodyBytes * 8u - want.handleBits ||
            actual.handleStreamBitSize != want.handleBits ||
            actual.body.size() != want.bodyBytes)
        {
            std::cerr << "FAIL: source slot " << i << " expected handle 0x"
                      << std::hex << want.handle << " at offset " << std::dec
                      << want.offset << " but got handle 0x" << std::hex
                      << actual.handle << " at offset " << std::dec
                      << actual.sourceOffset << " ordinal "
                      << actual.sourceOrdinal << " body " << actual.body.size()
                      << " bytes and resolved type " << actual.resolvedType
                      << '\n';
            return false;
        }
        expectedRetainedBytes += want.bodyBytes;
    }
    if (candidate.capturedBodyBytes != expectedRetainedBytes)
        return fail("aggregate retained byte count differs from the receipt");

    dx_data noSinkData;
    CallbackAuditIface noSink;
    allocationProbe::begin();
    const bool noSinkRead = noSink.fileImport(path, &noSinkData, false);
    const allocationProbe::Stats noSinkAllocations = allocationProbe::finish();

    dx_data declinedData;
    DeclinedCandidateIface declined;
    allocationProbe::begin();
    const bool declinedRead = declined.fileImport(path, &declinedData, false);
    const allocationProbe::Stats declinedAllocations = allocationProbe::finish();
    if (!noSinkRead || !declinedRead ||
        !(noSink.counts == declined.counts) ||
        noSinkData.sourceFormat != dx_source_format::DWG ||
        declinedData.sourceFormat != dx_source_format::DWG ||
        noSinkData.sourceVersion != declinedData.sourceVersion ||
        noSinkData.dwgReadOutcome.operationSucceeded !=
            declinedData.dwgReadOutcome.operationSucceeded ||
        noSinkData.dwgReadOutcome.error != declinedData.dwgReadOutcome.error ||
        noSinkData.dwgReadOutcome.observations.entityParseFailures !=
            declinedData.dwgReadOutcome.observations.entityParseFailures ||
        noSinkData.dwgReadOutcome.observations.objectParseFailures !=
            declinedData.dwgReadOutcome.observations.objectParseFailures)
        return fail("no-sink and declined-request imports differ");
    if (noSinkAllocations.calls != declinedAllocations.calls ||
        noSinkAllocations.bytes != declinedAllocations.bytes) {
        std::cerr << "FAIL: no-sink allocation baseline differs: calls "
                  << noSinkAllocations.calls << " vs "
                  << declinedAllocations.calls << ", bytes "
                  << noSinkAllocations.bytes << " vs "
                  << declinedAllocations.bytes << '\n';
        return false;
    }

    std::cout << "PASS: pinned AC1024 source delivered seven CRC-checked "
                 "candidate frames; selected callback counts match; no-sink "
                 "and declined-request allocations match ("
              << noSinkAllocations.calls << " intercepted C++ new/new[] calls, "
              << noSinkAllocations.bytes << " bytes)\n";
    return true;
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

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "--source-bound")
        return sourceBoundCapture(argv[2]) ? 0 : 1;
    if (argc != 1) {
        std::cerr << "usage: libdxfrw_dwg_iso_reader_candidate_frames_tests "
                     "[--source-bound <AC1024 DWG>]\n";
        return 2;
    }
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
