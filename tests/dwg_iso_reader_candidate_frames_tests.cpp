#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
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
bool failNextAllocation = false;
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
    if (allocationProbe::failNextAllocation) {
        allocationProbe::failNextAllocation = false;
        throw std::bad_alloc();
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
using Frames = DwgIsoReaderCandidateRequest::Frames;
using FrameSlot = DwgIsoReaderCandidateRequest::FrameSlot;
using ReadOnlyView = DwgIsoReaderCandidateRequest::ReadOnlyView;
constexpr std::size_t kFrameCount = DwgIsoReaderCandidateRequest::FrameCount;

std::uint32_t rotateRight(std::uint32_t value, unsigned int count) {
    return (value >> count) | (value << (32u - count));
}

std::string sha256Hex(const void *data, std::size_t size) {
    static constexpr std::array<std::uint32_t, 64> roundConstants{{
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
        0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
        0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
        0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
    }};
    if (size > std::numeric_limits<std::size_t>::max() - 72u)
        return {};

    std::array<std::uint32_t, 8> hash{{
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
    }};
    const auto *const bytes = static_cast<const std::uint8_t *>(data);
    const std::uint64_t bitSize = static_cast<std::uint64_t>(size) * 8u;
    const std::size_t paddedSize = ((size + 72u) / 64u) * 64u;
    for (std::size_t blockOffset = 0u; blockOffset < paddedSize;
         blockOffset += 64u) {
        std::array<std::uint8_t, 64> block{};
        for (std::size_t i = 0u; i < block.size(); ++i) {
            const std::size_t position = blockOffset + i;
            if (position < size) {
                block[i] = bytes[position];
            } else if (position == size) {
                block[i] = 0x80u;
            } else if (position >= paddedSize - 8u) {
                const unsigned int shift = static_cast<unsigned int>(
                    (paddedSize - 1u - position) * 8u);
                block[i] = static_cast<std::uint8_t>(bitSize >> shift);
            }
        }

        std::array<std::uint32_t, 64> words{};
        for (std::size_t i = 0u; i < 16u; ++i) {
            const std::size_t at = i * 4u;
            words[i] = (static_cast<std::uint32_t>(block[at]) << 24u) |
                       (static_cast<std::uint32_t>(block[at + 1u]) << 16u) |
                       (static_cast<std::uint32_t>(block[at + 2u]) << 8u) |
                       static_cast<std::uint32_t>(block[at + 3u]);
        }
        for (std::size_t i = 16u; i < words.size(); ++i) {
            const std::uint32_t s0 = rotateRight(words[i - 15u], 7u) ^
                                     rotateRight(words[i - 15u], 18u) ^
                                     (words[i - 15u] >> 3u);
            const std::uint32_t s1 = rotateRight(words[i - 2u], 17u) ^
                                     rotateRight(words[i - 2u], 19u) ^
                                     (words[i - 2u] >> 10u);
            words[i] = words[i - 16u] + s0 + words[i - 7u] + s1;
        }

        std::uint32_t a = hash[0];
        std::uint32_t b = hash[1];
        std::uint32_t c = hash[2];
        std::uint32_t d = hash[3];
        std::uint32_t e = hash[4];
        std::uint32_t f = hash[5];
        std::uint32_t g = hash[6];
        std::uint32_t h = hash[7];
        for (std::size_t i = 0u; i < words.size(); ++i) {
            const std::uint32_t sum1 = rotateRight(e, 6u) ^
                                       rotateRight(e, 11u) ^
                                       rotateRight(e, 25u);
            const std::uint32_t choice = (e & f) ^ (~e & g);
            const std::uint32_t first =
                h + sum1 + choice + roundConstants[i] + words[i];
            const std::uint32_t sum0 = rotateRight(a, 2u) ^
                                       rotateRight(a, 13u) ^
                                       rotateRight(a, 22u);
            const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t second = sum0 + majority;
            h = g;
            g = f;
            f = e;
            e = d + first;
            d = c;
            c = b;
            b = a;
            a = first + second;
        }
        hash[0] += a;
        hash[1] += b;
        hash[2] += c;
        hash[3] += d;
        hash[4] += e;
        hash[5] += f;
        hash[6] += g;
        hash[7] += h;
    }

    static constexpr char hexDigits[] = "0123456789abcdef";
    std::string result;
    result.reserve(64u);
    for (const std::uint32_t word : hash) {
        for (int shift = 28; shift >= 0; shift -= 4)
            result.push_back(hexDigits[(word >> shift) & 0x0fu]);
    }
    return result;
}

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

class AllocationFailCandidateIface final : public CallbackAuditIface,
                                           public DwgIsoReaderCandidateRequest {
public:
    bool dwgIsoReaderCandidateFrameHandles(
        FrameHandles &handles) const noexcept override {
        requestCalled = true;
        handles = {{0x2159u, 0x127u, 0x01u, 0x1FBu, 0x1Bu, 0x04u, 0x10u}};
        allocationProbe::failNextAllocation = true;
        return true;
    }

    void dwgIsoReaderCandidateCaptureFinished(
        const ReadOnlyView &, std::size_t, bool, bool) noexcept override {
        ++captureCallbacks;
    }

    mutable bool requestCalled{false};
    std::size_t captureCallbacks{0u};
};

class MissingFrameCandidateIface final : public CallbackAuditIface,
                                         public DwgIsoReaderCandidateRequest {
public:
    bool dwgIsoReaderCandidateFrameHandles(
        FrameHandles &handles) const noexcept override {
        handles = {{0x2159u, 0xFFFFFFFEu, 0x01u, 0x1FBu, 0x1Bu, 0x04u, 0x10u}};
        return true;
    }

    void dwgIsoReaderCandidateCaptureFinished(
        const ReadOnlyView &view, std::size_t retainedBodyBytes,
        bool captureComplete, bool captureFailed) noexcept override {
        ++captureCallbacks;
        complete = captureComplete;
        failed = captureFailed;
        retainedBytes = retainedBodyBytes;
        framesEmpty = true;
        for (std::size_t i = 0u; i < kFrameCount; ++i) {
            const auto *const frame = view.frameAt(i);
            if (frame == nullptr || !frame->body.empty() ||
                frame->handle != DRW::NoHandle || frame->sourceOffset != 0u ||
                frame->sourceOrdinal != 0u)
                framesEmpty = false;
        }
        framesEmpty = framesEmpty && view.frameAt(kFrameCount) == nullptr
                   && view.frameAt(static_cast<FrameSlot>(0xFFu)) == nullptr;
    }

    std::size_t captureCallbacks{0u};
    std::size_t retainedBytes{0u};
    bool complete{false};
    bool failed{false};
    bool framesEmpty{false};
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
        const ReadOnlyView &view, std::size_t retainedBodyBytes,
        bool captureComplete, bool captureFailed) noexcept override {
        ++resultCallbackCount;
        callbackCountsAtResult = counts;
        captureCompleteResult = captureComplete;
        captureFailedResult = captureFailed;
        try {
            for (std::size_t i = 0u; i < kFrameCount; ++i) {
                const auto *const frame = view.frameAt(i);
                if (frame == nullptr) {
                    copyFailed = true;
                    return;
                }
                capturedFrames[i] = *frame;
            }
            std::uint8_t byte = 0xA5u;
            if (view.frameAt(kFrameCount) != nullptr
                || view.frameAt(static_cast<FrameSlot>(0xFFu)) != nullptr
                || !view.bodyByteAt(FrameSlot::Line, 0u, byte)
                || byte != capturedFrames[0].body[0]
                || view.bodyByteAt(kFrameCount, 0u, byte)
                || byte != capturedFrames[0].body[0]
                || view.bodyByteAt(0u, capturedFrames[0].body.size(), byte)
                || byte != capturedFrames[0].body[0]) {
                copyFailed = true;
                return;
            }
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
    const char *bodySha256;
};

void printCandidateFrameDump(const CandidateCaptureIface &capture) {
    const auto flags = std::cout.flags();
    const char fill = std::cout.fill();
    for (std::size_t i = 0u; i < capture.capturedFrames.size(); ++i) {
        const auto &frame = capture.capturedFrames[i];
        std::cout << "ISO-CANDIDATE-FRAME slot=" << i
                  << " handle=" << std::hex << frame.handle << std::dec
                  << " ordinal=" << frame.sourceOrdinal
                  << " offset=" << frame.sourceOffset
                  << " space=" << static_cast<unsigned int>(frame.offsetSpace)
                  << " encoded=" << frame.encodedType
                  << " resolved=" << frame.resolvedType
                  << " dataBits=" << frame.objectDataBitSize
                  << " handleBits=" << frame.handleStreamBitSize
                  << " size=" << frame.body.size() << " data=";
        for (const std::uint8_t byte : frame.body)
            std::cout << std::hex << std::setw(2) << std::setfill('0')
                      << static_cast<unsigned int>(byte);
        std::cout << std::dec << '\n';
    }
    std::cout.flags(flags);
    std::cout.fill(fill);
}

bool selectedIsoMembershipMatches(const dx_data &data, const Frames &frames) {
    static constexpr std::array<std::uint32_t, kFrameCount> handles{{
        0x2159u, 0x127u, 0x01u, 0x1FBu, 0x1Bu, 0x04u, 0x10u}};
    static constexpr std::array<std::size_t, kFrameCount> bodyBytes{{
        61u, 2634u, 22u, 45u, 29u, 30u, 12u}};
    static constexpr std::array<const char *, kFrameCount> bodyDigests{{
        "84c4927d25a7321291bb0d7529f3041a5b538f45d75d2df5db41453de9a9341a",
        "5f916e2ff2d589418a785c6a9b96aa47adac3f0e8188b05aec8eb2a930fdbb5d",
        "d4fcbaa0aa75fbe432cb51f076e0091eddc9dd48d8a63e114a4b31e11687742a",
        "10b7629f27abb733770d77962a4bdbced8f0480d81ce3ac75806c48a776a8b5a",
        "213261dcfdda62b5f49dae2ec6fb96cc7961faba55c5fe9827b093f3331efb0a",
        "1e3f61f441a30d7de3860d6c43b39eb91976eb34fa5406d3a8624fab7b61cae3",
        "c16217c443cd107578ce141793069aae6d41dc8b43fe0f55507f11fa453f656e",
    }};
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || !data.dwgReadOutcome.operationSucceeded)
        return false;
    for (std::size_t i = 0u; i < kFrameCount; ++i) {
        const auto &frame = frames[i];
        if (frame.handle != handles[i]
            || frame.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || frame.body.size() != bodyBytes[i]
            || sha256Hex(frame.body.data(), frame.body.size()) != bodyDigests[i])
            return false;
    }

    const DRW_Block_Record *blockRecord = nullptr;
    std::size_t blockRecordMatches = 0u;
    for (const DRW_Block_Record &record : data.blockRecords) {
        if (record.handle == handles[static_cast<std::size_t>(FrameSlot::BlockHeader)]) {
            blockRecord = &record;
            ++blockRecordMatches;
        }
    }
    if (blockRecordMatches != 1u || blockRecord == nullptr
        || blockRecord->name != "Title_Block-ISO"
        || blockRecord->parentHandle != 0x01u
        || blockRecord->xDictHandle != 0x21CDu
        || blockRecord->previewData.size() != 2088u
        || sha256Hex(blockRecord->previewData.data(),
                     blockRecord->previewData.size())
            != "29ae0eca6a21524edf193a0be8bfcf03deb498e0035537f78f8d4262bf8d5243")
        return false;

    std::vector<std::uint32_t> expectedMembers;
    expectedMembers.reserve(117u);
    for (std::uint32_t handle = 0x2158u; handle < 0x21CDu; ++handle)
        expectedMembers.push_back(handle);
    if (expectedMembers.size() != 117u
        || std::count(expectedMembers.begin(), expectedMembers.end(), 0x2159u) != 1
        || !blockRecord->matchesEntityMap(expectedMembers))
        return false;

    const DRW_Line *selectedLine = nullptr;
    std::size_t selectedBlockMatches = 0u;
    std::size_t selectedLineMatches = 0u;
    std::size_t lineHandleOccurrences = 0u;
    for (const dx_ifaceBlock *block : data.blocks) {
        if (block == nullptr)
            return false;
        const bool selectedBlock = block->parentHandle == blockRecord->handle
                                && block->name == blockRecord->name;
        if (selectedBlock)
            ++selectedBlockMatches;
        for (const DRW_Entity *entity : block->ent) {
            if (entity == nullptr)
                return false;
            if (entity->handle != 0x2159u)
                continue;
            ++lineHandleOccurrences;
            if (!selectedBlock)
                return false;
            ++selectedLineMatches;
            selectedLine = dynamic_cast<const DRW_Line *>(entity);
            if (selectedLine == nullptr || selectedLine->eType != DRW::LINE
                || selectedLine->parentHandle != blockRecord->handle)
                return false;
        }
    }
    if (selectedBlockMatches != 1u || selectedLineMatches != 1u
        || lineHandleOccurrences != 1u
        || selectedLine == nullptr || selectedLine->layer != "0"
        || selectedLine->handle != 0x2159u
        || selectedLine->space != DRW::ModelSpace
        || selectedLine->color != DRW::ColorByLayer
        || selectedLine->color24 != -1
        || selectedLine->lineType != "BYLAYER"
        || selectedLine->lWeight != DRW_LW_Conv::widthByLayer
        || selectedLine->ltypeScale != 1.0 || !selectedLine->visible
        || selectedLine->xDictHandle != 0u
        || std::fabs(selectedLine->basePoint.x) > 1e-12
        || std::fabs(selectedLine->basePoint.y) > 1e-12
        || std::fabs(selectedLine->basePoint.z) > 1e-12
        || std::fabs(selectedLine->secPoint.x - 841.0) > 1e-9
        || std::fabs(selectedLine->secPoint.y) > 1e-12
        || std::fabs(selectedLine->secPoint.z) > 1e-12
        || std::fabs(selectedLine->thickness) > 1e-12
        || std::fabs(selectedLine->extPoint.x) > 1e-12
        || std::fabs(selectedLine->extPoint.y) > 1e-12
        || std::fabs(selectedLine->extPoint.z - 1.0) > 1e-12
        || selectedLine->dwgLayerHandle64() != 0x04u
        || selectedLine->dwgLayerHandleRole() != 5u
        || selectedLine->extData.size() != 4u
        || !selectedLine->pendingAppIdResolutions.empty())
        return false;

    const auto &eed = selectedLine->extData;
    if (!eed[0] || !eed[1] || !eed[2] || !eed[3]
        || eed[0]->code() != 1001 || eed[0]->type() != DRW_Variant::STRING
        || eed[0]->content.s == nullptr
        || *eed[0]->content.s != "AcDbBlockRepETag"
        || eed[1]->code() != 1070 || eed[1]->type() != DRW_Variant::INTEGER
        || eed[1]->i_val() != 1
        || eed[2]->code() != 1071 || eed[2]->type() != DRW_Variant::INTEGER
        || eed[2]->i_val() != 1
        || eed[3]->code() != 1005 || eed[3]->type() != DRW_Variant::STRING
        || eed[3]->content.s == nullptr
        || *eed[3]->content.s != "2159")
        return false;

    const auto appMatches = static_cast<std::size_t>(std::count_if(
        data.appIds.begin(), data.appIds.end(), [](const DRW_AppId &app) {
            return app.handle == 0x1FBu && app.parentHandle == 0x1Bu
                && app.name == "AcDbBlockRepETag";
        }));
    const auto layerMatches = static_cast<std::size_t>(std::count_if(
        data.layers.begin(), data.layers.end(), [](const DRW_Layer &layer) {
            return layer.handle == 0x04u && layer.parentHandle == 0x10u
                && layer.name == "0" && layer.xDictHandle == 0x102u;
        }));
    return appMatches == 1u && layerMatches == 1u;
}

bool selectedIsoMembershipMutationControls(dx_data &data,
                                           const Frames &sourceFrames) {
    if (!selectedIsoMembershipMatches(data, sourceFrames))
        return false;
    const auto checkRestore = [&](bool rejected) {
        return rejected && selectedIsoMembershipMatches(data, sourceFrames);
    };
    auto record = std::find_if(data.blockRecords.begin(), data.blockRecords.end(),
        [](const DRW_Block_Record &item) { return item.handle == 0x127u; });
    auto app = std::find_if(data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId &item) { return item.handle == 0x1FBu; });
    auto layer = std::find_if(data.layers.begin(), data.layers.end(),
        [](const DRW_Layer &item) { return item.handle == 0x04u; });
    DRW_Entity *selectedLine = nullptr;
    for (dx_ifaceBlock *block : data.blocks) {
        if (block == nullptr)
            return false;
        for (DRW_Entity *entity : block->ent) {
            if (entity != nullptr && entity->handle == 0x2159u)
                selectedLine = entity;
        }
    }
    if (record == data.blockRecords.end() || app == data.appIds.end()
        || layer == data.layers.end() || selectedLine == nullptr
        || selectedLine->extData.size() != 4u)
        return false;

    auto members = std::vector<std::uint32_t>{};
    for (std::uint32_t handle = 0x2158u; handle < 0x21CDu; ++handle)
        members.push_back(handle);
    auto badMembers = members;
    badMembers[1] = badMembers[0];
    if (record->matchesEntityMap(badMembers))
        return false;
    badMembers = members;
    badMembers.erase(badMembers.begin() + 1);
    if (record->matchesEntityMap(badMembers))
        return false;
    badMembers = members;
    std::swap(badMembers[0], badMembers[1]);
    if (record->matchesEntityMap(badMembers))
        return false;

    Frames alteredFrames = sourceFrames;
    alteredFrames[static_cast<std::size_t>(FrameSlot::BlockHeader)].body[0] ^= 1u;
    if (selectedIsoMembershipMatches(data, alteredFrames))
        return false;

    std::string savedName = record->name;
    record->name = "wrong-block";
    bool rejected = !selectedIsoMembershipMatches(data, sourceFrames);
    record->name = std::move(savedName);
    if (!checkRestore(rejected))
        return false;

    const std::uint32_t savedOwner = selectedLine->parentHandle;
    selectedLine->parentHandle ^= 1u;
    rejected = !selectedIsoMembershipMatches(data, sourceFrames);
    selectedLine->parentHandle = savedOwner;
    if (!checkRestore(rejected))
        return false;

    DRW_Variant savedEed = *selectedLine->extData[2];
    *selectedLine->extData[2] = DRW_Variant(1071, 2);
    rejected = !selectedIsoMembershipMatches(data, sourceFrames);
    *selectedLine->extData[2] = savedEed;
    if (!checkRestore(rejected))
        return false;

    std::string savedAppName = app->name;
    app->name = "wrong-app";
    rejected = !selectedIsoMembershipMatches(data, sourceFrames);
    app->name = std::move(savedAppName);
    if (!checkRestore(rejected))
        return false;

    const std::uint32_t savedLayerOwner = layer->parentHandle;
    layer->parentHandle ^= 1u;
    rejected = !selectedIsoMembershipMatches(data, sourceFrames);
    layer->parentHandle = savedLayerOwner;
    return checkRestore(rejected);
}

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
    if (sha256Hex(sourceBytes.data(), sourceBytes.size()) !=
        "b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2")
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

    dx_data allocationFailureData;
    AllocationFailCandidateIface allocationFailure;
    const bool allocationFailureRead =
        allocationFailure.fileImport(path, &allocationFailureData, false);
    const bool allocationFailureConsumed = !allocationProbe::failNextAllocation;
    allocationProbe::failNextAllocation = false;
    if (!allocationFailureRead || !allocationFailure.requestCalled ||
        !allocationFailureConsumed || allocationFailure.captureCallbacks != 0u ||
        !(allocationFailure.counts == baseline.counts) ||
        allocationFailureData.sourceFormat != dx_source_format::DWG ||
        allocationFailureData.sourceVersion != baselineData.sourceVersion ||
        allocationFailureData.dwgReadOutcome.operationSucceeded !=
            baselineData.dwgReadOutcome.operationSucceeded ||
        allocationFailureData.dwgReadOutcome.error !=
            baselineData.dwgReadOutcome.error ||
        allocationFailureData.dwgReadOutcome.observations.entityParseFailures !=
            baselineData.dwgReadOutcome.observations.entityParseFailures ||
        allocationFailureData.dwgReadOutcome.observations.objectParseFailures !=
            baselineData.dwgReadOutcome.observations.objectParseFailures)
        return fail("candidate-store allocation failure changed the ordinary import");

    dx_data missingFrameData;
    MissingFrameCandidateIface missingFrame;
    if (!missingFrame.fileImport(path, &missingFrameData, false) ||
        missingFrame.captureCallbacks != 1u || missingFrame.complete ||
        !missingFrame.failed || missingFrame.retainedBytes != 0u ||
        !missingFrame.framesEmpty || !(missingFrame.counts == baseline.counts) ||
        missingFrameData.sourceFormat != dx_source_format::DWG ||
        missingFrameData.sourceVersion != baselineData.sourceVersion ||
        missingFrameData.dwgReadOutcome.operationSucceeded !=
            baselineData.dwgReadOutcome.operationSucceeded ||
        missingFrameData.dwgReadOutcome.error != baselineData.dwgReadOutcome.error ||
        missingFrameData.dwgReadOutcome.observations.entityParseFailures !=
            baselineData.dwgReadOutcome.observations.entityParseFailures ||
        missingFrameData.dwgReadOutcome.observations.objectParseFailures !=
            baselineData.dwgReadOutcome.observations.objectParseFailures)
        return fail("failed optional capture changed the ordinary import");

    const std::array<ExpectedSourceFrame, kFrameCount> expected{{
        {0x2159u, 253u, 48130u, 61u, 45u,
         static_cast<std::uint16_t>(dwgType::LINE),
         "84c4927d25a7321291bb0d7529f3041a5b538f45d75d2df5db41453de9a9341a"},
        {0x127u, 110u, 5304u, 2634u, 2912u,
         DRW::DwgBlockRecordObjectType,
         "5f916e2ff2d589418a785c6a9b96aa47adac3f0e8188b05aec8eb2a930fdbb5d"},
        {0x01u, 0u, 4u, 22u, 134u, DRW::DwgBlockControlObjectType,
         "d4fcbaa0aa75fbe432cb51f076e0091eddc9dd48d8a63e114a4b31e11687742a"},
        {0x1FBu, 116u, 267u, 45u, 28u, DRW::DwgAppIdObjectType,
         "10b7629f27abb733770d77962a4bdbced8f0480d81ce3ac75806c48a776a8b5a"},
        {0x1Bu, 24u, 232u, 29u, 190u, DRW::DwgAppIdControlObjectType,
         "213261dcfdda62b5f49dae2ec6fb96cc7961faba55c5fe9827b093f3331efb0a"},
        {0x04u, 3u, 45041u, 30u, 102u, DRW::DwgLayerObjectType,
         "1e3f61f441a30d7de3860d6c43b39eb91976eb34fa5406d3a8624fab7b61cae3"},
        {0x10u, 15u, 142u, 12u, 54u, DRW::DwgLayerControlObjectType,
         "c16217c443cd107578ce141793069aae6d41dc8b43fe0f55507f11fa453f656e"},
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
            actual.body.size() != want.bodyBytes ||
            sha256Hex(actual.body.data(), actual.body.size()) != want.bodySha256)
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
    if (!selectedIsoMembershipMatches(candidateData, candidate.capturedFrames))
        return fail("same-read membership, provider or LINE EED projection differs");
    if (!selectedIsoMembershipMutationControls(candidateData,
                                                candidate.capturedFrames))
        return fail("membership/EED source mutations were accepted or not restored");

    printCandidateFrameDump(candidate);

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
                 "candidate frames with matching body SHA-256 values; the "
                 "same-read 117-member block, preview, LINE EED and providers "
                 "matched with mutation/retry controls; injected "
                 "candidate-store allocation and missing-frame capture failures "
                 "preserved the ordinary import; no-sink and declined-request "
                 "allocations match ("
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

    static void deliver(dwgReader24 &reader, DRW_Interface &iface) {
        reader.deliverDwgIsoReaderCandidateFrames(iface);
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
    if (sha256Hex("abc", 3u) !=
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") {
        std::cerr << "FAIL: SHA-256 helper known-answer control\n";
        return 1;
    }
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
    CandidateCaptureIface viewAudit;
    DwgReadObservationTestAccess::deliver(reader, viewAudit);
    expect(viewAudit.resultCallbackCount == 1u
               && viewAudit.captureCompleteResult && !viewAudit.copyFailed
               && viewAudit.capturedBodyBytes == 7u * 32u,
           "read-only callback view copies valid slots and refuses invalid indices and byte positions");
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
