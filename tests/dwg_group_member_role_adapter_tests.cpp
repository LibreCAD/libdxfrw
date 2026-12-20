// SPDX-License-Identifier: GPL-2.0-or-later
// Generated AC1015 GROUP/IDBUFFER role mutations through the real DXF adapter.
#include "lc3_compat_check.cpp"
#include "dx_iface.h"
#include "libdwgr.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgutil.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

class DxWholeSourceTestAccess {
public:
    static DRW_UnsupportedObject& opaqueFrame(dx_data& data, std::uint32_t handle) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, handle});
    }
};

namespace {
class Author final : public LC3CompatCheck {
public:
    explicit Author(dwgRW& writer, bool idbuffer = false)
        : writer_(writer), idbuffer_(idbuffer) {
        object_.handle = 0x700u;
        object_.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        object_.objIds = {0x701u};
    }
    void writeDwgClasses() override {
        if (idbuffer_) ok &= writer_.registerIDBufferObjectClass(&object_);
        else ok &= writer_.registerDwgGroupDictionaryEntry("ROLE_PROBE", 0x700u);
    }
    void writeEntities() override {
        DRW_Line line; line.handle = 0x701u;
        line.basePoint = {11, 12, 0}; line.secPoint = {21, 22, 0};
        ok &= writer_.writeLine(&line);
    }
    void writeObjects() override {
        if (idbuffer_) { ok &= writer_.writeIDBuffer(&object_); return; }
        struct Group : DRW_Group { using DRW_Group::encodeDwg; } group;
        group.handle = 0x700u;
        group.setDwgCommonObjectState(0, missing, false);
        group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
        group.name = "ROLE_PROBE"; group.m_description = "role test";
        group.m_entityHandles = {0x701u};
        DRW::DwgObjectFrameReceipt frame;
        dwgBufferW body, strings, handles;
        const auto& refs = frame.occurrences;
        ok &= writer_.writeGroup(&group) && writer_.getLastDwgObjectFrame(frame)
            && refs.size() == (missing ? 3u : 4u)
            && refs[1].token.code == DRW::DwgSoftPointer && refs[1].token.reference == group.parentHandle
            && (missing || (refs[2].token.code == DRW::DwgHardOwnership && refs[2].token.reference == 0u))
            && refs.back().token.code == DRW::DwgHardPointer && refs.back().token.reference == 0x701u
            && group.encodeDwg(frame.version, &body, &strings, &handles)
            && handles.handleOccurrences().size() + 1u == refs.size()
            && (missing || handles.handleOccurrences()[1].code == DRW::DwgNullReference);
    }
    bool ok = true, missing = false;
private:
    dwgRW& writer_;
    bool idbuffer_;
    DRW_IDBuffer object_;
};
std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}
bool write(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return stream.good();
}
std::uint16_t crc16(const std::uint8_t* begin, std::size_t size) {
    std::uint16_t crc = 0xc0c1u;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= begin[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = static_cast<std::uint16_t>((crc >> 1) ^ ((crc & 1u) ? 0xa001u : 0u));
    }
    return crc;
}
enum class WrongRoleField { GroupMember, GroupParent, IdBufferEntry };

bool makeWrongRole(std::vector<std::uint8_t>& bytes, WrongRoleField field) {
    const bool idbuffer = field == WrongRoleField::IdBufferEntry;
    const bool groupParent = field == WrongRoleField::GroupParent;
    // Complete locally authored AC1015 object frame (including size and CRC).
    // Refuse a changed wire profile rather than mutate an unproven span.
    const std::vector<std::uint8_t> frame = idbuffer
        ? std::vector<std::uint8_t>{0x12,0x00,0x3f,0x40,0x58,0x00,0x00,0x00,0x00,0x81,0xc0,0x28,0x01,0x01,0x41,0x17,0x30,0x42,0x07,0x01,0x0d,0x6f}
        : std::vector<std::uint8_t>{0x1d,0x00,0x52,0x2d,0x80,0x00,0x00,0x00,0x81,0xc0,0x29,0x0a,0x72,0x6f,0x6c,0x65,0x20,0x74,0x65,0x73,0x74,0x00,0x90,0x14,0x05,0x04,0x34,0xc1,0x48,0x1c,0x04,0xf5,0x4a};
    const auto at = std::search(bytes.begin(), bytes.end(), frame.begin(), frame.end());
    if (at == bytes.end() || std::search(at + 1, bytes.end(), frame.begin(), frame.end()) != bytes.end())
        return false;
    const auto offset = static_cast<std::size_t>(at - bytes.begin());
    const std::size_t crcOffset = frame.size() - 2u;
    if (crc16(bytes.data() + offset, crcOffset) != (idbuffer ? 0x6f0du : 0x4af5u)) return false;
    // GROUP parent H(4,1,0xD) at bit 182, then the null XDictionary H(3,0),
    // GROUP member H(5,2,0x701) at bit 206, IDBUFFER H(4,2,0x701) at 120.
    const std::size_t roleBit = idbuffer ? 120u : groupParent ? 182u : 206u;
    const std::size_t bit = (offset + 2u) * 8u + roleBit;
    std::uint32_t token = 0;
    for (std::size_t i = 0; i < 24; ++i)
        token = (token << 1) | ((bytes[(bit+i)/8u] >> (7u-(bit+i)%8u)) & 1u);
    const auto expected = idbuffer ? 0x420701u : groupParent ? 0x410d30u : 0x520701u;
    if (token != expected) return false;
    // Replace only the expected pointer role with 3 (hard owner).
    for (std::size_t i = 0; i < 4; ++i) {
        const std::size_t b = bit + i;
        const auto mask = static_cast<std::uint8_t>(0x80u >> (b % 8u));
        if ((3u >> (3u-i)) & 1u) bytes[b/8u] |= mask;
        else bytes[b/8u] &= static_cast<std::uint8_t>(~mask);
    }
    const auto crc = crc16(bytes.data() + offset, crcOffset);
    bytes[offset+crcOffset] = static_cast<std::uint8_t>(crc);
    bytes[offset+crcOffset+1u] = static_cast<std::uint8_t>(crc >> 8);
    return true;
}
bool exportMode(dx_iface& adapter, dx_data& data, const std::filesystem::path& path,
                bool binary, dx_dwgReadCompletenessPolicy policy) {
    return adapter.fileExport(path.string(), DRW::AC1021, binary, &data, false, false,
        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible, policy);
}
class OutputReader final : public dx_iface {
public:
    void addIDBuffer(const DRW_IDBuffer&) override { ++idbuffers; }
    void addLine(const DRW_Line& line) override { ++lines; dx_iface::addLine(line); }
    int idbuffers = 0, lines = 0;
};
int idbufferControl(const std::filesystem::path& dir) {
    const auto valid = dir / "valid.dwg", bad = dir / "bad.dwg", out = dir / "out.dxf";
    dwgRW writer(valid.string().c_str()); Author author(writer, true);
    if (!writer.write(&author, DRW::AC1015, true) || !author.ok) return 10;
    const auto original = read(valid); auto mutation = original;
    if (!makeWrongRole(mutation, WrongRoleField::IdBufferEntry) || !write(bad, mutation)) return 11;
    dx_iface reader, adapter; dx_data invalid, corrected;
    if (!reader.fileImport(bad.string(), &invalid, false)) return 12;
    const auto& observations = invalid.dwgReadOutcome.observations;
    if (observations.skippedCustomClasses.instances != 1u ||
        observations.skippedUnsupportedObjects.instances != 1u ||
        observations.skippedUnsupportedObjects.retained != 1u ||
        observations.frames.status != DRW_DwgFrameCoverageStatus::FinalizedComplete ||
        observations.entityParseFailures != 0u || observations.objectParseFailures != 0u) return 13;
    const auto& name = observations.skippedUnsupportedObjects.rows[0].name;
    if (name.length != 8u ||
        std::string(name.bytes.begin(), name.bytes.begin() + name.length) != "IDBUFFER") return 13;
    std::ostringstream report;
    dx_iface::reportDwgReadOutcome(report, invalid.dwgReadOutcome);
    if (report.str().find("skippedUnsupportedObjects") == std::string::npos) return 14;
    const std::vector<std::uint8_t> sentinel{'s','e','n','t','i','n','e','l'};
    for (const bool binary : {false, true}) {
        if (!write(out, sentinel) || exportMode(adapter, invalid, out, binary,
                dx_dwgReadCompletenessPolicy::RequireComplete) || read(out) != sentinel) return 15;
        // Explicit partial output may omit this raw-only object, but must not
        // publish a falsely typed or truncated IDBUFFER.
        if (!exportMode(adapter, invalid, out, binary, dx_dwgReadCompletenessPolicy::AllowPartial) ||
            read(out) == sentinel) return 16;
        OutputReader verifier; dx_data reopened;
        if (!verifier.fileImport(out.string(), &reopened, false) || verifier.idbuffers != 0 ||
            verifier.lines != 1) return 17;
    }
    // Reuse both facades with the original frame; the corrected source must no
    // longer report a skipped IDBUFFER. Its partial output remains an omission.
    if (!reader.fileImport(valid.string(), &corrected, false) ||
        corrected.dwgReadOutcome.observations.skippedUnsupportedObjects.instances != 0u ||
        corrected.dwgReadOutcome.observations.skippedCustomClasses.instances != 0u) return 18;
    for (const bool binary : {false, true}) {
        if (!write(out, sentinel) || !exportMode(adapter, corrected, out, binary,
                dx_dwgReadCompletenessPolicy::AllowPartial) || read(out) == sentinel) return 19;
        OutputReader verifier; dx_data reopened;
        if (!verifier.fileImport(out.string(), &reopened, false) || verifier.idbuffers != 0 ||
            verifier.lines != 1) return 20;
    }
    if (read(valid) != original || read(bad) != mutation) return 21;
    std::cout << "IDBUFFER wrong-role strict refusal, explicit partial omission and retry passed\n";
    return 0;
}

constexpr std::uint32_t widthProbeId = 0x700u;
constexpr std::uint32_t firstWidthLineId = 0x701u;
constexpr std::uint32_t secondWidthLineId = 0x702u;
// Keep the implicit R2000 successor of the second LINE vacant.
constexpr std::uint32_t followingBufferId = 0x705u;
constexpr std::uint32_t fallbackBufferId = 0x704u;
constexpr std::uint8_t fallbackClassVersion = 7u;

bool widthLineMatches(const DRW_Line& line, double x, double y) {
    return line.basePoint.x == x && line.basePoint.y == y && line.basePoint.z == 0.
        && line.secPoint.x == x + 10. && line.secPoint.y == y + 10. && line.secPoint.z == 0.;
}

class WidthAuthor final : public LC3CompatCheck {
public:
    WidthAuthor(dwgRW& writer, DRW_UnsupportedObject* referenceFrame,
                std::uint32_t secondMember, DRW_UnsupportedObject* followingFrame,
                bool mixed = false, std::uint32_t followingId = followingBufferId)
        : writer_(writer), referenceFrame_(referenceFrame), followingFrame_(followingFrame),
          mixed_(mixed) {
        probe_.handle = widthProbeId;
        probe_.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        probe_.objIds = {firstWidthLineId, secondMember};
        following_.handle = followingId;
        following_.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        following_.objIds = {secondWidthLineId};
        if (mixed_) {
            fallback_ = probe_;
            fallback_.handle = fallbackBufferId;
            fallback_.classVersion = fallbackClassVersion;
            following_.setDwgCommonObjectState(0, 1u, false);
            following_.setDwgCommonLinkTailValidated(true);
        }
    }

    void writeDwgClasses() override {
        ok &= referenceFrame_ ? writer_.registerRawDwgObjectClass(referenceFrame_)
                              : writer_.registerIDBufferObjectClass(&probe_);
        ok &= followingFrame_ ? writer_.registerRawDwgObjectClass(followingFrame_)
                              : writer_.registerIDBufferObjectClass(&following_);
        if (mixed_) ok &= writer_.registerIDBufferObjectClass(&fallback_);
    }

    void writeEntities() override {
        DRW_Line line;
        line.handle = firstWidthLineId;
        line.basePoint = {11., 12., 0.};
        line.secPoint = {21., 22., 0.};
        ok &= writer_.writeLine(&line);
        line.handle = secondWidthLineId;
        line.basePoint = {31., 32., 0.};
        line.secPoint = {41., 42., 0.};
        ok &= writer_.writeLine(&line);
    }

    void writeObjects() override {
        ok &= referenceFrame_ ? writer_.writeRawDwgObject(referenceFrame_)
                              : writer_.writeIDBuffer(&probe_);
        if (mixed_) {
            ok &= !writer_.writeIDBuffer(&probe_);
            ok &= writer_.writeIDBuffer(&fallback_);
        }
        ok &= followingFrame_ ? writer_.writeRawDwgObject(followingFrame_)
                              : writer_.writeIDBuffer(&following_);
    }

    bool mixedCallerStatePreserved() const {
        const std::vector<std::uint32_t> members{firstWidthLineId, secondWidthLineId};
        return probe_.handle == widthProbeId && fallback_.handle == fallbackBufferId
            && following_.handle == followingBufferId
            && probe_.parentHandle == DRW::DwgModelSpaceBlockRecordHandle
            && fallback_.parentHandle == probe_.parentHandle
            && following_.parentHandle == probe_.parentHandle
            && probe_.classVersion == 0 && fallback_.classVersion == fallbackClassVersion
            && following_.classVersion == 0
            && probe_.extensionDictionaryFlag() == 0u
            && fallback_.extensionDictionaryFlag() == 0u
            && following_.extensionDictionaryFlag() == 1u
            && probe_.xDictHandle == 0u && fallback_.xDictHandle == 0u
            && following_.xDictHandle == 0u
            && !probe_.hasDwgCommonLinkTail() && !fallback_.hasDwgCommonLinkTail()
            && following_.hasDwgCommonLinkTail() && probe_.objIds == members
            && fallback_.objIds == members
            && following_.objIds == std::vector<std::uint32_t>{secondWidthLineId};
    }

    bool ok = true;
private:
    dwgRW& writer_;
    DRW_UnsupportedObject* referenceFrame_;
    DRW_UnsupportedObject* followingFrame_;
    bool mixed_;
    DRW_IDBuffer probe_, fallback_, following_;
};

class WidthReadback final : public LC3CompatCheck {
public:
    void addIDBuffer(const DRW_IDBuffer& value) override {
        if (value.handle == widthProbeId) {
            ++probeCount;
            probeIds = value.objIds;
        } else if (value.handle == followingBufferId) {
            ++followingCount;
            followingIds = value.objIds;
        } else if (value.handle == fallbackBufferId) {
            ++fallbackCount;
            fallbackVersion = value.classVersion;
            fallbackIds = value.objIds;
        }
    }

    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_handle == widthProbeId) {
            ++rawCount;
            raw = value;
        } else if (value.m_handle == followingBufferId) {
            followingRaw = value;
        } else if (value.m_handle == fallbackBufferId) {
            ++fallbackRawCount;
            fallbackRaw = value;
        }
    }

    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle == widthProbeId) {
            publications.push_back(value);
        } else if (value.m_handle == followingBufferId) {
            followingOrdinal = value.m_sourceMapOrdinal;
        }
    }

    void addLine(const DRW_Line& value) override {
        firstLines += value.handle == firstWidthLineId && widthLineMatches(value, 11., 12.);
        secondLines += value.handle == secondWidthLineId && widthLineMatches(value, 31., 32.);
    }

    DRW_UnsupportedObject raw, fallbackRaw, followingRaw;
    std::vector<DRW_DwgFramePublication> publications;
    std::vector<std::uint32_t> probeIds, fallbackIds, followingIds;
    unsigned fallbackCount = 0u, fallbackRawCount = 0u;
    int fallbackVersion = 0;
    std::uint64_t followingOrdinal = 0u;
    unsigned probeCount = 0u, rawCount = 0u, followingCount = 0u;
    unsigned firstLines = 0u, secondLines = 0u;
};

bool writeWidthDrawing(const std::filesystem::path& path, DRW::Version version,
                       DRW_UnsupportedObject* frame = nullptr,
                       std::uint32_t secondMember = secondWidthLineId,
                       DRW_UnsupportedObject* followingFrame = nullptr) {
    dwgRW codec(path.string().c_str());
    WidthAuthor writer(codec, frame, secondMember, followingFrame);
    return codec.write(&writer, version, true) && writer.ok;
}

bool readWidthDrawing(dwgR& codec, const std::filesystem::path& path, WidthReadback& sink) {
    const auto data = read(path);
    return !data.empty() && codec.readBuffer(data.data(), data.size(), &sink, false);
}

bool widthVariant(const DRW_UnsupportedObject& original,
                  const std::array<std::uint8_t, 6>& handle,
                  DRW_UnsupportedObject& result) {
    // The fixture ends with the two authored soft pointers and byte padding.
    // Locate that exact suffix inside the handle region before replacing its
    // second token, then let the DWG writer rebuild the complete container.
    constexpr std::array<std::uint8_t, 6> authored{{0x42u, 0x07u, 0x01u, 0x42u, 0x07u, 0x02u}};
    constexpr std::size_t suffixBits = authored.size() * 8u;
    const auto sizeBits = original.m_rawBytes.size() * 8u;
    if (sizeBits < suffixBits + 7u || original.m_bodyBitSize > sizeBits)
        return false;
    std::size_t handleStart = sizeBits - original.m_bodyBitSize;
    if (original.m_version < DRW::AC1024) {
        dwgBuffer body(original.m_rawBytes.data(), original.m_rawBytes.size());
        (void)body.getObjType(original.m_version);
        handleStart = body.getRawLong32();
        if (!body.isGood())
            return false;
    }
    const auto bit = [&](std::size_t at) {
        return static_cast<std::uint8_t>(
            (original.m_rawBytes[at / 8u] >> (7u - at % 8u)) & 1u);
    };
    std::size_t suffixStart = 0u;
    unsigned matches = 0u;
    for (std::size_t at = sizeBits - suffixBits - 7u; at <= sizeBits - suffixBits; ++at) {
        const auto matchesBit = [&](std::size_t i) {
            const auto expect = (authored[i / 8u] >> (7u - i % 8u)) & 1u;
            return bit(at + i) == expect;
        };
        bool matchesSuffix = at >= handleStart;
        for (std::size_t i = 0u; matchesSuffix && i < suffixBits; ++i)
            matchesSuffix = matchesBit(i);
        if (matchesSuffix) {
            ++matches;
            suffixStart = at;
        }
    }
    if (matches != 1u)
        return false;

    dwgBufferW body;
    for (std::size_t i = 0u; i < suffixStart + 24u; ++i)
        body.putBit(bit(i));
    for (const auto byte : handle)
        body.putRawChar8(byte);
    for (auto i = suffixStart + suffixBits; i < sizeBits; ++i)
        body.putBit(bit(i));
    if (!body.isGood() || body.bitCount() != sizeBits + 24u)
        return false;
    result = original;
    result.m_rawBytes = body.data();
    result.m_objectSize = static_cast<std::uint32_t>(body.size());
    if (result.m_version >= DRW::AC1024)
        result.m_bodyBitSize += 24u;
    return true;
}

// Assemble the frame independently. Both padded forms have a dictionary
// slot. Historical frames stored 0x00 there instead of hard ownership.
enum class IdBufferFrame { Exact, Padded, Historical };
bool authoredIdBufferFrame(DRW_UnsupportedObject& frame,
                           const std::vector<std::uint32_t>& members,
                           IdBufferFrame format = IdBufferFrame::Exact,
                           std::uint8_t classVersion = 0u) {
    const bool exact = format == IdBufferFrame::Exact;
    if (!frame.m_hasClassDefinition || frame.m_version < DRW::AC1021) return false;
    dwgBufferW body;
    body.putObjType(frame.m_version, static_cast<std::uint16_t>(frame.m_objectType));
    const auto rl = body.bitCount();
    if (frame.m_version == DRW::AC1021) body.putRawLong32(0u);
    const auto handle = [&](unsigned role, unsigned size, std::uint32_t value) {
        body.putRawChar8(static_cast<std::uint8_t>((role << 4u) | size));
        if (size == 2u) body.putRawChar8(static_cast<std::uint8_t>(value >> 8u));
        body.putRawChar8(static_cast<std::uint8_t>(value));
    };
    handle(0u, 2u, frame.m_handle);
    body.putBitShort(0); // EED
    body.putBitLong(0); // reactors
    body.putBit(exact ? 1u : 0u); // xdictionary missing flag
    if (frame.m_version >= DRW::AC1027) body.putBit(0u); // no data storage
    body.putRawChar8(classVersion); // IDBUFFER unknown RC
    body.putBitLong(static_cast<std::int32_t>(members.size()));
    if (exact) {
        body.putBit(0u); // absent string stream at the exact data boundary
    } else {
        if (frame.m_version >= DRW::AC1024) {
            body.putRawChar8(0u);
            body.putRawShort16(0u);
        }
        body.alignToByte();
    }
    const auto handleStart = body.bitCount();
    if (frame.m_version == DRW::AC1021)
        body.patchRawLong32AtBit(rl, static_cast<std::uint32_t>(handleStart));
    handle(4u, 1u, DRW::DwgModelSpaceBlockRecordHandle);
    if (!exact) body.putRawChar8(format == IdBufferFrame::Padded ? 0x30u : 0u);
    for (const auto member : members) handle(4u, 2u, member);
    body.alignToByte();
    if (!body.isGood()) return false;
    frame.m_rawBytes = body.data();
    frame.m_objectSize = static_cast<std::uint32_t>(body.size());
    frame.m_xDictFlag = exact ? 1u : 0u;
    if (frame.m_version >= DRW::AC1024)
        frame.m_bodyBitSize = static_cast<std::uint32_t>(body.bitCount() - handleStart);
    return true;
}

bool verifyWidthDrawing(dwgR& reader, const std::filesystem::path& path,
                        const DRW_UnsupportedObject& source, bool wide, bool truncated) {
    WidthReadback sink;
    if (!readWidthDrawing(reader, path, sink))
        return false;
    const auto& stats = reader.getReadObservations();
    const auto expectedFailure = truncated ? 1u : 0u;
    const auto expectedSkip = wide ? 1u : 0u;
    const auto& ledger = stats.frames;
    const auto published = ledger.dispositions.at(static_cast<std::size_t>(DRW_DwgFrameDisposition::Published));
    const auto failed = ledger.dispositions.at(static_cast<std::size_t>(DRW_DwgFrameDisposition::Failed));
    if (stats.objectParseFailures != expectedFailure || stats.entityParseFailures != 0u
        || stats.skippedCustomClasses.instances != expectedSkip
        || stats.skippedUnsupportedObjects.instances != expectedSkip
        || stats.skippedUnsupportedObjects.retained != expectedSkip
        || failed != expectedFailure || ledger.sourceFrames != published + failed
        || sink.followingCount != 1u || sink.followingOrdinal == 0u
        || sink.followingIds != std::vector<std::uint32_t>{secondWidthLineId}
        || sink.firstLines != 1u || sink.secondLines != 1u)
        return false;
    if (truncated)
        return sink.probeCount == 0u && sink.rawCount == 0u && sink.publications.empty();

    using Carrier = DRW_DwgFramePublication::Carrier;
    if (sink.rawCount != 1u || sink.raw.m_rawBytes != source.m_rawBytes
        || sink.raw.m_recordName != "IDBUFFER" || sink.raw.m_className != "AcDbIdBuffer"
        || sink.publications.size() != 1u
        || sink.publications.front().m_sourceMapOrdinal >= sink.followingOrdinal)
        return false;
    if (!wide)
        return sink.probeCount == 1u && sink.publications.front().m_carrier == Carrier::TypedAndRaw
            && sink.probeIds == std::vector<std::uint32_t>{firstWidthLineId, secondWidthLineId};
    const auto& name = stats.skippedUnsupportedObjects.rows[0].name;
    return name.length == 8u && !name.truncated()
        && std::string(name.bytes.begin(), name.bytes.begin() + name.length) == "IDBUFFER"
        && sink.probeCount == 0u && !sink.raw.m_typedPayloadValidated
        && sink.publications.front().m_carrier == Carrier::Raw;
}

class WidthOutputReader final : public dx_iface {
public:
    void addIDBuffer(const DRW_IDBuffer& value) override { idbuffers.push_back(value); }
    void addLine(const DRW_Line& value) override {
        ++lines;
        if (widthLineMatches(value, 11., 12.)) { ++firstLines; firstHandle = value.handle; }
        if (widthLineMatches(value, 31., 32.)) { ++secondLines; secondHandle = value.handle; }
    }
    void addDxfClass(const DRW_Class& value) override {
        if (value.recName == "IDBUFFER") classes.push_back(value);
    }
    std::vector<DRW_IDBuffer> idbuffers;
    std::vector<DRW_Class> classes;
    std::uint32_t firstHandle = 0u, secondHandle = 0u;
    unsigned lines = 0u, firstLines = 0u, secondLines = 0u;
};

class WidthMutationAdapter final : public dx_iface {
public:
    std::function<void(dx_data&)> mutation;
    bool duringEntities = false;
    unsigned applied = 0u;

    void writeEntities() override {
        if (!mutation || !duringEntities) { dx_iface::writeEntities(); return; }
        applyMutation();
        dx_iface::writeEntities();
        applyMutation(); // Restore the model before finalization.
    }
    void writeObjects() override {
        dx_iface::writeObjects();
        if (mutation && !duringEntities) applyMutation();
    }
private:
    void applyMutation() {
        mutation(*cData);
        ++applied;
    }
};

bool verifyWidthExport(const std::filesystem::path& wide, const std::filesystem::path& valid,
                       const std::filesystem::path& strictSource, const std::filesystem::path& wrongKind,
                       const std::filesystem::path& destination, DRW::Version version) {
    const std::vector<std::uint8_t> sentinel{'s','e','n','t','i','n','e','l'};
    // Match the CLI's same-session route for source-bound TABLES evidence.
    dx_iface adapter;
    const auto emit = [&](dx_iface& writer, dx_data& source, bool binary,
                          dx_dwgReadCompletenessPolicy policy) {
        return writer.fileExport(destination.string(), version, binary, &source, false, true,
            dx_dxfSourceTextPolicy::RequireValidSource, DRW::DxfTextWritePolicy::RequireLossless,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved, policy);
    };
    const auto partial = [&](dx_data& source, bool binary) {
        const bool admitted = emit(adapter, source, binary, dx_dwgReadCompletenessPolicy::AllowPartial);
        if (version == DRW::AC1027)
            return !admitted && read(destination) == sentinel;
        if (!admitted || read(destination) == sentinel)
            return false;
        WidthOutputReader verifier;
        dx_data reopened;
        return verifier.fileImport(destination.string(), &reopened, false)
            && verifier.idbuffers.empty() && verifier.lines == 2u
            && verifier.firstLines == 1u && verifier.secondLines == 1u;
    };

    dx_data source;
    if (!adapter.fileImport(wide.string(), &source, false)
        || source.dwgReadOutcome.observations.skippedUnsupportedObjects.instances != 1u)
        return false;
    for (const bool binary : {false, true}) {
        if (!write(destination, sentinel)
            || emit(adapter, source, binary, dx_dwgReadCompletenessPolicy::RequireComplete)
            || read(destination) != sentinel || !partial(source, binary))
            return false;
    }

    dx_data corrected;
    if (!adapter.fileImport(valid.string(), &corrected, false)
        || corrected.dwgReadOutcome.observations.skippedUnsupportedObjects.instances != 0u)
        return false;
    for (const bool binary : {false, true}) {
        if (!write(destination, sentinel) || !partial(corrected, binary)) return false;
        if (version >= DRW::AC1021
            && (!write(destination, sentinel)
                || emit(adapter, corrected, binary, dx_dwgReadCompletenessPolicy::RequireComplete)
                || read(destination) != sentinel)) return false;
    }
    if (version == DRW::AC1027) {
        dx_data canonical;
        if (!adapter.fileImport(strictSource.string(), &canonical, false)) return false;
        for (const bool binary : {false, true}) {
            if (!write(destination, sentinel)
                || emit(adapter, canonical, binary, dx_dwgReadCompletenessPolicy::RequireComplete)
                || read(destination) != sentinel) return false;
        }
        return true;
    }
    dx_data wrong;
    if (!adapter.fileImport(wrongKind.string(), &wrong, false)
        || wrong.dwgReadOutcome.observations.skippedUnsupportedObjects.instances != 0u)
        return false;
    for (const bool binary : {false, true}) {
        if (!write(destination, sentinel)
            || emit(adapter, wrong, binary, dx_dwgReadCompletenessPolicy::RequireComplete)
            || read(destination) != sentinel) return false;
    }
    dx_data retry;
    if (!adapter.fileImport(strictSource.string(), &retry, false)) return false;
    const auto verifyStrict = [&]() {
        WidthOutputReader verifier;
        dx_data reopened;
        if (!verifier.fileImport(destination.string(), &reopened, false)
            || verifier.idbuffers.size() != 2u || verifier.lines != 2u
            || verifier.firstLines != 1u || verifier.secondLines != 1u
            || !verifier.firstHandle || !verifier.secondHandle
            || verifier.firstHandle == verifier.secondHandle) return false;
        const auto matches = [&](std::uint32_t handle, const std::vector<std::uint32_t>& members) {
            return std::count_if(verifier.idbuffers.begin(), verifier.idbuffers.end(),
                [&](const DRW_IDBuffer& item) {
                    return item.handle == handle &&
                        item.parentHandle == DRW::DxfModelSpaceBlockRecordHandle &&
                        item.objIds == members;
                }) == 1;
        };
        if (!matches(widthProbeId, {verifier.firstHandle, verifier.secondHandle})
            || !matches(followingBufferId, {verifier.secondHandle})
            || verifier.classes.size() != 1u) return false;
        const auto& cls = verifier.classes.front();
        return cls.className == "AcDbIdBuffer" && cls.appName == "ObjectDBX Classes"
            && cls.proxyFlag == 0 && cls.wasaProxyFlag == 0 && cls.entityFlag == 0
            && cls.instanceCount == (version == DRW::AC1015 ? 0 : 2);
    };
    const auto firstLine = std::find_if(retry.mBlock->ent.begin(), retry.mBlock->ent.end(),
        [](const DRW_Entity* entity) { return entity && entity->handle == firstWidthLineId; });
    const auto modelOwner = std::find_if(retry.blockRecords.begin(), retry.blockRecords.end(),
        [](const DRW_Block_Record& record) { return record.handle == DRW::DwgModelSpaceBlockRecordHandle; });
    if (firstLine == retry.mBlock->ent.end() || modelOwner == retry.blockRecords.end()) return false;
    auto* line = dynamic_cast<DRW_Line*>(*firstLine);
    if (!line) return false;
    const auto changeGeometry = [line](dx_data&) { line->basePoint.x = 112. - line->basePoint.x; };
    const std::vector<std::function<void(dx_data&)>> lateMutations{
        changeGeometry,
        [line](dx_data&) { line->handle ^= 0x100u; },
        [modelOwner](dx_data&) { modelOwner->handle ^= 0x100u; },
        [](dx_data& src) { DxWholeSourceTestAccess::opaqueFrame(src, widthProbeId).m_rawBytes.at(0) ^= 0x80u; },
        [](dx_data& src) { DxWholeSourceTestAccess::opaqueFrame(src, widthProbeId).m_parentHandle ^= 0x100u; },
    };
    WidthMutationAdapter lateWriter;
    const auto strict = dx_dwgReadCompletenessPolicy::RequireComplete;
    for (const bool binary : {false, true}) {
        if (!emit(adapter, retry, binary, strict) || !verifyStrict()) return false;
        for (const auto& mutate : lateMutations) {
            lateWriter.mutation = mutate;
            lateWriter.applied = 0u;
            if (!write(destination, sentinel) || emit(lateWriter, retry, binary, strict)
                || lateWriter.applied != 1u || read(destination) != sentinel) return false;
            mutate(retry);
            lateWriter.mutation = {};
            if (!emit(lateWriter, retry, binary, strict) || !verifyStrict()) return false;
        }
        lateWriter.mutation = changeGeometry;
        lateWriter.applied = 0u;
        lateWriter.duringEntities = true;
        if (!write(destination, sentinel) || emit(lateWriter, retry, binary, strict)
            || lateWriter.applied != 2u || read(destination) != sentinel) return false;
        lateWriter.mutation = {};
        lateWriter.duringEntities = false;
        if (!emit(lateWriter, retry, binary, strict) || !verifyStrict()) return false;
    }
    return true;
}

bool legacyIdBufferSlots(const std::filesystem::path& path, const std::filesystem::path& out,
                         DRW_UnsupportedObject raw) {
    // Immediately after the H(4,1,model space) owner comes the XDic.
    dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size());
    (void)body.getObjType(raw.m_version);
    const auto start = body.getRawLong32();
    if (!body.isGood() || start + 24u > raw.m_rawBytes.size() * 8u) return false;
    auto& bytes = raw.m_rawBytes;
    const auto slot = start + 16u;
    const auto bit = [](unsigned at) { return 0x80u >> (at % 8u); };
    for (unsigned i = 0; i < 8; ++i)
        if (!!(bytes[(slot+i)/8] & bit(slot+i)) != !!(0x30u & bit(i))) return false;
    const std::vector<std::uint8_t> sentinel{'k','e','e','p'};
    for (const unsigned tag : {0x50u, 0x00u}) {
        for (unsigned i = 0; i < 8; ++i) {
            auto& b = bytes[(slot+i)/8];
            const auto mask = bit(slot+i);
            b = (b & ~mask) | ((tag & bit(i)) ? mask : 0u);
        }
        dx_iface adapter;
        dx_data source;
        if (!writeWidthDrawing(path, raw.m_version, &raw)
            || !adapter.fileImport(path.string(), &source, false)) return false;
        for (bool binary : {false, true}) {
            if (!write(out, sentinel)) return false;
            const bool accepted = adapter.fileExport(out.string(), raw.m_version, binary,
                &source, false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless, dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
            if (accepted != (tag == 0u) || (read(out) == sentinel) == accepted) return false;
        }
    }
    return true;
}

bool verifyMixedIdBufferWrites(const std::filesystem::path& path, DRW::Version version) {
    dwgRW writer(path.string().c_str());
    WidthAuthor author(writer, nullptr, secondWidthLineId, nullptr, true);
    if (!writer.write(&author, version, true) || !author.ok || !author.mixedCallerStatePreserved())
        return false;

    dwgR reader(path.string().c_str());
    WidthReadback readback;
    const std::vector<std::uint32_t> members{firstWidthLineId, secondWidthLineId};
    const std::vector<std::uint32_t> followingMembers{secondWidthLineId};
    if (!readWidthDrawing(reader, path, readback)
        || readback.probeCount != 1u || readback.rawCount != 1u
        || readback.fallbackCount != 1u || readback.fallbackRawCount != 1u
        || readback.followingCount != 1u || readback.firstLines != 1u || readback.secondLines != 1u
        || readback.fallbackVersion != fallbackClassVersion || readback.probeIds != members
        || readback.fallbackIds != members || readback.followingIds != followingMembers
        || reader.getReadObservations().objectParseFailures != 0u)
        return false;

    const auto matches = [](const DRW_UnsupportedObject& actual,
                            const std::vector<std::uint32_t>& ids,
                            bool exact, std::uint8_t classVersion) {
        auto expected = actual;
        return authoredIdBufferFrame(expected, ids, exact ? IdBufferFrame::Exact : IdBufferFrame::Padded, classVersion)
            && actual.m_rawBytes == expected.m_rawBytes
            && actual.m_bodyBitSize == expected.m_bodyBitSize;
    };
    return matches(readback.raw, members, true, 0u)
        && matches(readback.fallbackRaw, members, false, fallbackClassVersion)
        && matches(readback.followingRaw, followingMembers, true, 0u);
}

int idbufferWidthControl(const std::filesystem::path& dir) {
    // The original handle arrangement aliases a LINE successor with an
    // IDBUFFER. Reject it at block closure even when both callbacks succeed.
    const auto collision = dir / "adjacent.dwg";
    dwgRW codec(collision.string().c_str());
    WidthAuthor adjacent(codec, nullptr, secondWidthLineId, nullptr, false, 0x703u);
    if (codec.write(&adjacent, DRW::AC1015, true) || !adjacent.ok
        || codec.getLastDiagnostic().code != "dwg-block-control"
        || std::filesystem::exists(collision))
        return 21;
    const auto destination = dir / "width.dxf";
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto stem = std::to_string(static_cast<int>(version));
        const auto valid = dir / (stem + "-valid.dwg");
        const auto padded = dir / (stem + "-padded.dwg");
        const auto wide = dir / (stem + "-wide.dwg");
        const auto truncated = dir / (stem + "-truncated.dwg");
        const auto wrongKind = dir / (stem + "-wrong-kind.dwg");
        const auto strictSource = version == DRW::AC1027 ? dir / (stem + "-canonical.dwg") : valid;
        const auto historical = version >= DRW::AC1021 ? dir / (stem + "-historical.dwg") : valid;
        dwgR reader(valid.string().c_str());
        WidthReadback seed;
        if (!writeWidthDrawing(valid, version) || !readWidthDrawing(reader, valid, seed)
            || seed.probeCount != 1u || seed.rawCount != 1u)
            return 22;
        if (version < DRW::AC1021
            && !legacyIdBufferSlots(dir / (stem + "-slots.dwg"), destination, seed.raw)) {
            std::cerr << "IDBUFFER legacy XDic check failed at version enum " << stem << '\n';
            return 26;
        }
        DRW_UnsupportedObject paddedFrame, wideFrame, truncatedFrame;
        if (!widthVariant(seed.raw, {{0x45u, 0u, 0u, 0u, 0x07u, 0x02u}}, paddedFrame)
            || !widthVariant(seed.raw, {{0x45u, 1u, 0u, 0u, 0x07u, 0x02u}}, wideFrame)
            || !widthVariant(seed.raw, {{0x48u, 1u, 0u, 0u, 0x07u, 0x02u}}, truncatedFrame)
            || !writeWidthDrawing(padded, version, &paddedFrame)
            || !writeWidthDrawing(wide, version, &wideFrame)
            || !writeWidthDrawing(truncated, version, &truncatedFrame))
            return 23;
        if (version >= DRW::AC1021) {
            auto canonical = seed.raw;
            auto following = seed.followingRaw;
            auto wrong = seed.raw;
            auto historicalProbe = seed.raw;
            auto historicalFollowing = seed.followingRaw;
            if (!authoredIdBufferFrame(canonical, {firstWidthLineId, secondWidthLineId})
                || !authoredIdBufferFrame(following, {secondWidthLineId})
                || !authoredIdBufferFrame(wrong, {firstWidthLineId, DRW::DwgModelSpaceBlockRecordHandle})
                || !authoredIdBufferFrame(historicalProbe, {firstWidthLineId, secondWidthLineId}, IdBufferFrame::Historical)
                || !authoredIdBufferFrame(historicalFollowing, {secondWidthLineId}, IdBufferFrame::Historical)
                || !writeWidthDrawing(historical, version, &historicalProbe, secondWidthLineId, &historicalFollowing)
                || !verifyWidthDrawing(reader, historical, historicalProbe, false, false)
                || !writeWidthDrawing(wrongKind, version, &wrong, secondWidthLineId, &following)) return 25;
            if (version == DRW::AC1027) {
                auto current = seed.raw;
                if (!authoredIdBufferFrame(current, {firstWidthLineId, secondWidthLineId}, IdBufferFrame::Padded)
                    || seed.raw.m_rawBytes != current.m_rawBytes
                    || seed.raw.m_bodyBitSize != current.m_bodyBitSize
                    || !writeWidthDrawing(strictSource, version, &canonical, secondWidthLineId, &following)
                    || !verifyWidthDrawing(reader, strictSource, canonical, false, false)) return 25;
            } else if (seed.raw.m_rawBytes != canonical.m_rawBytes
                       || seed.raw.m_bodyBitSize != canonical.m_bodyBitSize
                       || seed.followingRaw.m_rawBytes != following.m_rawBytes
                       || seed.followingRaw.m_bodyBitSize != following.m_bodyBitSize) {
                std::cerr << "IDBUFFER typed writer changed the exact frame boundary at " << stem << '\n';
                return 25;
            }
        } else if (!writeWidthDrawing(wrongKind, version, nullptr, DRW::DwgModelSpaceBlockRecordHandle)) {
            return 25;
        }
        if ((version == DRW::AC1021 || version == DRW::AC1024 || version == DRW::AC1032)
            && !verifyMixedIdBufferWrites(dir / (stem + "-mixed.dwg"), version)) {
            std::cerr << "IDBUFFER mixed writer state control failed at version enum " << stem << '\n';
            return 26;
        }
        if (!verifyWidthDrawing(reader, padded, paddedFrame, false, false)
            || !verifyWidthDrawing(reader, wide, wideFrame, true, false)
            || !verifyWidthDrawing(reader, truncated, truncatedFrame, false, true)
            || !verifyWidthDrawing(reader, valid, seed.raw, false, false)
            || !verifyWidthExport(wide, historical, strictSource, wrongKind, destination, version)) {
            std::cerr << "IDBUFFER whole-drawing width control failed at version enum " << stem << '\n';
            return 24;
        }
    }
    std::cout << "IDBUFFER complete drawing width, truncation and retry passed in six versions\n";
    return 0;
}
bool verifyNamedGroupOutput(const std::filesystem::path& path) {
    dx_iface verifier;
    dx_data reopened;
    if (!verifier.fileImport(path.string(), &reopened, false)
        || reopened.groups.size() != 1u || reopened.mBlock == nullptr
        || !reopened.hasNamedObjectDictionary)
        return false;
    const auto& group = reopened.groups.front();
    const auto& root = reopened.namedObjectDictionary;
    const auto owner = std::find_if(reopened.dictionaries.begin(), reopened.dictionaries.end(),
        [&group](const DRW_Dictionary& dictionary) { return dictionary.handle == group.parentHandle; });
    if (group.name != "ROLE_PROBE" || group.m_description != "role test"
        || group.m_isUnnamed || !group.m_selectable
        || group.m_entityHandles.size() != 1u || owner == reopened.dictionaries.end()
        || owner->parentHandle != root.handle
        || std::count_if(root.m_entries.begin(), root.m_entries.end(), [&owner](const auto& entry) {
            return entry.m_name == "ACAD_GROUP" && entry.m_handle == owner->handle;
        }) != 1
        || std::count_if(owner->m_entries.begin(), owner->m_entries.end(), [&group](const auto& entry) {
            return entry.m_name == group.name && entry.m_handle == group.handle;
        }) != 1)
        return false;
    std::size_t matchingLines = 0;
    for (const auto* entity : reopened.mBlock->ent) {
        const auto* line = dynamic_cast<const DRW_Line*>(entity);
        if (line && line->handle == group.m_entityHandles.front() && widthLineMatches(*line, 11., 12.))
            ++matchingLines;
    }
    return matchingLines == 1u;
}

enum class GroupEdit { Padding, LegacyNull, WrongOwner };
bool editAc1018Group(std::vector<std::uint8_t>& bytes, GroupEdit edit) {
    // Locally authored AC1018 GROUP. Its 183 data bits precede handles
    // 41 0D, 30, 52 07 01 and one zero alignment bit. Check size, body and CRC.
    constexpr std::array<std::uint8_t, 33> frame{{
        0x1d, 0x00, 0x52, 0x2d, 0xc0, 0x00, 0x00, 0x00, 0x81, 0xc0, 0x28,
        0x85, 0x39, 0x37, 0xb6, 0x32, 0x90, 0x3a, 0x32, 0xb9, 0xba, 0x00,
        0x48, 0x0a, 0x02, 0x82, 0x1a, 0x60, 0xa4, 0x0e, 0x02, 0x06, 0x99
    }};
    const auto at = std::search(bytes.begin(), bytes.end(), frame.begin(), frame.end());
    if (at == bytes.end() || std::search(at + 1, bytes.end(), frame.begin(), frame.end()) != bytes.end())
        return false;
    const auto offset = static_cast<std::size_t>(at - bytes.begin());
    const std::size_t crcOffset = offset + frame.size() - 2u;
    if (crc16(bytes.data() + offset, frame.size() - 2u) != 0x9906u)
        return false;

    // This exact generated fixture stores the frame in an uncompressed
    // OBJECTS page. Check and rebuild its data and header checksums too.
    constexpr std::size_t pageOffset = 0x1A0u;
    std::array<std::uint8_t, 32> header{};
    constexpr std::size_t payload = pageOffset + header.size();
    if (bytes.size() < payload || offset < payload) return false;
    std::copy_n(bytes.data() + pageOffset, header.size(), header.data());
    dwgCompressor::decrypt18Hdr(header.data(), header.size(), pageOffset);
    const auto getLong = [&header](std::size_t at) {
        std::uint32_t number = 0u;
        for (unsigned i = 0u; i < 4u; ++i)
            number |= static_cast<std::uint32_t>(header[at + i]) << (8u * i);
        return number;
    };
    const auto putLong = [&header](std::size_t at, std::uint32_t number) {
        for (unsigned i = 0u; i < 4u; ++i)
            header[at + i] = static_cast<std::uint8_t>(number >> (8u * i));
    };
    const auto size = getLong(8u);
    const auto priorHeader = getLong(24u), priorData = getLong(28u);
    putLong(24u, 0u);
    if (getLong(0u) != 0x4163043bu || getLong(12u) != size
        || size > bytes.size() - payload || crcOffset + 2u > payload + size
        || dwgUtil::checksum18(0u, bytes.data() + payload, size) != priorData
        || dwgUtil::checksum18(priorData, header.data(), header.size()) != priorHeader)
        return false;

    if (edit == GroupEdit::Padding)
        bytes[crcOffset - 1u] |= 1u;
    else // The xdict starts at body bit 199. Its final seven bits occupy byte 27.
        bytes[offset + 27u] = edit == GroupEdit::LegacyNull ? 0u : 0xa0u;
    const auto crc = crc16(bytes.data() + offset, frame.size() - 2u);
    bytes[crcOffset] = static_cast<std::uint8_t>(crc);
    bytes[crcOffset + 1u] = static_cast<std::uint8_t>(crc >> 8u);
    const auto dataChecksum = dwgUtil::checksum18(0u, bytes.data() + payload, size);
    putLong(28u, dataChecksum);
    putLong(24u, dwgUtil::checksum18(dataChecksum, header.data(), header.size()));
    dwgCompressor::decrypt18Hdr(header.data(), header.size(), pageOffset);
    std::copy(header.begin(), header.end(), bytes.data() + pageOffset);
    return true;
}

int ac1018GroupControl(const std::filesystem::path& dir) {
    const auto source = dir / "group-ac1018.dwg", bad = dir / "group-ac1018-edit.dwg";
    const auto out = dir / "group-ac1018.dxf";
    dwgRW writer(source.string().c_str());
    Author author(writer);
    if (!writer.write(&author, DRW::AC1018, true) || !author.ok) return 25;
    const auto original = read(source);
    for (auto edit : {GroupEdit::Padding, GroupEdit::LegacyNull, GroupEdit::WrongOwner}) {
        auto altered = original;
        if (!editAc1018Group(altered, edit) || !write(bad, altered)) return 26;
        for (const bool binary : {false, true}) {
            dx_iface adapter;
            dx_data sample, corrected;
            const auto strict = [&](dx_data& drawing) {
                return adapter.fileExport(out.string(), DRW::AC1021, binary, &drawing, false, true,
                    dx_dxfSourceTextPolicy::RequireValidSource, DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved, dx_dwgReadCompletenessPolicy::RequireComplete);
            };
            const std::vector<std::uint8_t> sentinel{'s','e','n','t','i','n','e','l'};
            const bool wrongRole = edit == GroupEdit::WrongOwner;
            if (!adapter.fileImport(bad.string(), &sample, false)
                || sample.dwgReadOutcome.observations.objectParseFailures != (wrongRole ? 1u : 0u)
                || sample.dwgReadOutcome.standardObjectCaptureFailed
                || sample.groups.size() != (wrongRole ? 0u : 1u)
                || (!wrongRole && sample.groups.front().m_entityHandles != std::vector<std::uint32_t>{0x701u})
                || !write(out, sentinel)) return 27;
            if (edit == GroupEdit::LegacyNull) {
                if (!strict(sample) || sample.dwgReadOutcome.opaqueFramesOutputQualified != 3u
                    || !verifyNamedGroupOutput(out)) return 30;
            } else if (strict(sample) || read(out) != sentinel) return 27;
            if (!adapter.fileImport(source.string(), &corrected, false) || !strict(corrected)
                || corrected.dwgReadOutcome.opaqueFramesOutputQualified != 3u
                || !verifyNamedGroupOutput(out)) return 28;
        }
        if (read(source) != original || read(bad) != altered) return 29;
    }
    std::cout << "AC1018 populated GROUP source proof, padding refusal and corrected strict retry passed\n";
    return 0;
}
}
int main(int argc, char** argv) {
    const auto dir = std::filesystem::temp_directory_path() / ("group-role-adapter-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {std::filesystem::path path; ~Cleanup() {std::error_code e; std::filesystem::remove_all(path,e);}} cleanup{dir};
    if (argc == 2 && std::string(argv[1]) == "idbuffer") {
        const auto role = idbufferControl(dir);
        return role == 0 ? idbufferWidthControl(dir) : role;
    }
    if (argc != 1) return 1;
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032})
        for (bool missing : {false, true}) {
            const auto path = dir / (std::to_string(version) + (missing ? "-missing.dwg" : "-null.dwg"));
            dwgRW output(path.string().c_str());
            Author sample(output);
            sample.missing = missing;
            if (!output.write(&sample, version, true) || !sample.ok) return 31;
        }
    const auto valid = dir / "valid.dwg", bad = dir / "bad.dwg", out = dir / "out.dxf";
    const auto badParent = dir / "bad-parent.dwg";
    dwgRW writer(valid.string().c_str()); Author author(writer);
    if (!writer.write(&author, DRW::AC1015, true) || !author.ok) return 2;
    const auto original = read(valid);
    auto mutation = original, parentMutation = original;
    if (!makeWrongRole(mutation, WrongRoleField::GroupMember) || !write(bad, mutation)
        || !makeWrongRole(parentMutation, WrongRoleField::GroupParent)
        || !write(badParent, parentMutation))
        return 3;
    dx_iface reader, adapter; dx_data invalid, corrected;
    if (!reader.fileImport(bad.string(), &invalid, false) ||
        !invalid.dwgReadOutcome.standardObjectCaptureFailed || !invalid.groups.empty()) return 4;
    const std::vector<std::uint8_t> sentinel{'s','e','n','t','i','n','e','l'};
    for (const bool binary : {false, true}) {
        for (const auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,
                                  dx_dwgReadCompletenessPolicy::AllowPartial}) {
            if (!write(out, sentinel) || exportMode(adapter, invalid, out, binary, policy) || read(out) != sentinel)
                return 5;
        }
    }
    dx_data tolerant;
    if (!reader.fileImport(badParent.string(), &tolerant, false)
        || tolerant.dwgReadOutcome.standardObjectCaptureFailed || tolerant.groups.size() != 1u
        || tolerant.groups.front().hasDwgCommonLinkTail()
        || tolerant.groups.front().parentHandle != DRW::DwgAcadGroupDictionaryHandle
        || tolerant.groups.front().m_entityHandles != std::vector<std::uint32_t>{0x701u})
        return 6;
    for (const bool binary : {false, true}) {
        if (!write(out, sentinel) || exportMode(reader, tolerant, out, binary,
                dx_dwgReadCompletenessPolicy::RequireComplete) || read(out) != sentinel)
            return 7;
    }
    if (!reader.fileImport(valid.string(), &corrected, false)
        || corrected.dwgReadOutcome.standardObjectCaptureFailed || corrected.groups.size() != 1u
        || !corrected.groups.front().hasDwgCommonLinkTail()
        || corrected.groups.front().m_entityHandles != std::vector<std::uint32_t>{0x701u})
        return 8;
    for (const bool binary : {false, true}) {
        for (const auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,
                                  dx_dwgReadCompletenessPolicy::AllowPartial}) {
            if (!write(out, sentinel) || !exportMode(reader, corrected, out, binary, policy)
                || read(out) == sentinel)
                return 9;
            if (!verifyNamedGroupOutput(out)) return 10;
        }
    }
    if (read(valid) != original || read(bad) != mutation || read(badParent) != parentMutation)
        return 13;
    std::cout << "GROUP legacy common roles, atomic refusal and corrected strict/partial retry passed\n";
    return ac1018GroupControl(dir);
}
