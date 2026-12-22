#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "drw_acis.h"
#include "drw_datastorage.h"
#include "drw_entities.h"
#include "libdwgr.h"
#include "intern/dwgreader27.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

namespace {

static_assert(DRW_AcisProjectionFailure::None
                  == DRW_AcisProjectionFailure::NoFailure,
              "the legacy ACIS failure spelling keeps its zero value");
static_assert(DRW_ProxyGraphicsOrigin::None
                  == DRW_ProxyGraphicsOrigin::Unspecified,
              "the legacy proxy-origin spelling keeps its zero value");

struct TestContext {
    int failures {0};

    void expect(bool condition, const std::string& label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

class DataStorageLinkTestReader final : public dwgReader27 {
public:
    DataStorageLinkTestReader(std::unique_ptr<dwgBuffer> buffer, dwgRW* parent)
        : dwgReader27(std::move(buffer), parent) {}

    using dwgReader::finalizeDataStorageLinks;
    using dwgReader::linkDataStorage;
    using dwgReader18::captureRawDwgDataSections;

    void setFormatVersion(DRW::Version value) noexcept { version = value; }

    void addSourceFrame(std::uint32_t handle) {
        DRW_DwgFrameCoverageEntry entry;
        entry.m_handle = handle;
        const std::size_t index = m_dwgSourceFrameLedger.size();
        m_dwgSourceFrameIndexes.emplace(handle, index);
        m_dwgSourceFrameLedger.push_back(entry);
    }

    void setPrototypeSectionData(std::vector<std::uint8_t> data) {
        m_prototypeSectionData = std::move(data);
        dwgSectionInfo section;
        section.Id = 1;
        section.size = m_prototypeSectionData.size();
        section.compressed = 1;
        sections[secEnum::PROTOTYPE] = std::move(section);
    }

protected:
    bool parseDataPage(const dwgSectionInfo& section,
                       std::unique_ptr<std::uint8_t[]>& sectionData,
                       std::uint64_t& sectionSize) override {
        if (section.size != m_prototypeSectionData.size())
            return false;
        sectionSize = section.size;
        sectionData.reset(new std::uint8_t[
            static_cast<std::size_t>(sectionSize)]);
        std::copy(m_prototypeSectionData.begin(),
                  m_prototypeSectionData.end(), sectionData.get());
        return true;
    }

private:
    std::vector<std::uint8_t> m_prototypeSectionData;
};

void appendU32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16) & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 24) & 0xffu));
}

void appendDouble(std::vector<std::uint8_t>& bytes, double value) {
    std::array<std::uint8_t, sizeof(double)> raw {};
    std::memcpy(raw.data(), &value, raw.size());
    bytes.insert(bytes.end(), raw.begin(), raw.end());
}

class ProxyGraphicCapture : public DRW_ProxyGraphicSink {
public:
    bool addArc(const DRW_Arc&) override { return true; }
    bool addCircle(const DRW_Circle& value) override {
        circles.push_back(value);
        circleMarkers.push_back(currentMarker);
        return true;
    }
    bool addEllipse(const DRW_Ellipse&) override { return true; }
    bool addLWPolyline(const DRW_LWPolyline&) override { return true; }
    bool addMesh(const DRW_Mesh& value) override {
        meshes.push_back(value);
        return true;
    }
    bool addPolyline(const DRW_Polyline&) override { return true; }
    bool addText(const DRW_Text&) override { return true; }
    bool setSubentityMarker(std::uint32_t marker) override {
        currentMarker = marker;
        markers.push_back(marker);
        return true;
    }

    std::vector<DRW_Circle> circles;
    std::vector<DRW_Mesh> meshes;
    std::vector<std::uint32_t> markers;
    std::vector<std::uint32_t> circleMarkers;
    std::uint32_t currentMarker {0};
};

void appendSabString(std::vector<std::uint8_t>& bytes, const std::string& value) {
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Str));
    bytes.push_back(static_cast<std::uint8_t>(value.size()));
    bytes.insert(bytes.end(), value.begin(), value.end());
}

void appendSabEntityType(std::vector<std::uint8_t>& bytes,
                         const std::string& value) {
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::EntityType));
    bytes.push_back(static_cast<std::uint8_t>(value.size()));
    bytes.insert(bytes.end(), value.begin(), value.end());
}

void appendSabRecordType(std::vector<std::uint8_t>& bytes,
                         const std::string& value,
                         std::int32_t attributePointer = -1,
                         std::int32_t entityId = 0,
                         bool with21800Header = true) {
    appendSabEntityType(bytes, value);
    if (!with21800Header)
        return;
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
    appendU32(bytes, static_cast<std::uint32_t>(attributePointer));
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Int));
    appendU32(bytes, static_cast<std::uint32_t>(entityId));
}

void appendSabLocation(std::vector<std::uint8_t>& bytes,
                       double x, double y, double z) {
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::LocationVec));
    appendDouble(bytes, x);
    appendDouble(bytes, y);
    appendDouble(bytes, z);
}

std::vector<std::uint8_t> minimalSab(
    const std::string& signature = "ACIS BinaryFile") {
    const std::string marker = "End-of-ACIS-data";
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 1); // SAB version
    appendU32(bytes, 1); // one terminal record
    appendU32(bytes, 0); // entity count
    appendU32(bytes, 0); // flags
    appendSabString(bytes, "");
    appendSabString(bytes, "");
    appendSabString(bytes, "");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 0.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 0.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::EntityType));
    bytes.push_back(static_cast<std::uint8_t>(marker.size()));
    bytes.insert(bytes.end(), marker.begin(), marker.end());
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> zeroCountAcisSab21500() {
    std::vector<std::uint8_t> bytes = minimalSab();
    const std::uint32_t version = 21500u;
    for (std::size_t i = 0u; i < 4u; ++i) {
        bytes[15u + i] = static_cast<std::uint8_t>(version >> (8u * i));
        bytes[19u + i] = 0u;
    }
    return bytes;
}

std::vector<std::uint8_t> unprojectedRecordsSab(std::uint32_t recordCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount + 1u);
    appendU32(bytes, recordCount);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    for (std::uint32_t i = 0; i < recordCount; ++i) {
        appendSabRecordType(bytes, "unprojected-local-record");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }
    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> vertexSab(std::uint32_t version = 1u,
                                    std::uint32_t recordCount = 3u,
                                    std::uint32_t pointIndex = 0u,
                                    double unitsInMm = 1.0,
                                    std::int32_t pointAttribute = -1,
                                    std::int32_t vertexAttribute = -1) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = version >= 21800u
        ? "End-of-ASM-data" : "End-of-ACIS-data";
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, version); // SAB version
    appendU32(bytes, recordCount); // point, vertex, and terminal records
    appendU32(bytes, 2); // entity count
    appendU32(bytes, 0); // flags
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, unitsInMm);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    appendSabRecordType(bytes, "point", pointAttribute, 101,
                        version == 21800u);
    appendSabLocation(bytes, 1.0, 2.0, 3.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabRecordType(bytes, "vertex", vertexAttribute, 202,
                        version == 21800u);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
    appendU32(bytes, pointIndex);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> rootedVertexBodySab(
    std::uint32_t bodyCount = 1u, bool shareFirstPointWithPriorBodies = false,
    std::uint32_t sabVersion = 21800u) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = sabVersion >= 21800u
        ? "End-of-ASM-data" : "End-of-ACIS-data";
    const std::uint32_t recordCount = bodyCount * 14u + 1u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, sabVersion);
    appendU32(bytes, recordCount);
    appendU32(bytes, recordCount - 1u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    std::int32_t entityId = 1;
    for (std::uint32_t bodyIndex = 0; bodyIndex < bodyCount; ++bodyIndex) {
        const std::int32_t recordBase =
            static_cast<std::int32_t>(bodyIndex * 14u);
        const double xOffset = static_cast<double>(bodyIndex) * 100.0;
        const auto startRecord = [&](const std::string& type,
                                     std::int32_t attributePointer = -1) {
            appendSabRecordType(bytes, type, attributePointer, entityId++,
                                sabVersion >= 21500u);
        };
        const auto pointer = [&](std::int32_t value) {
            bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
            appendU32(bytes, static_cast<std::uint32_t>(
                value < 0 ? value : value + recordBase));
        };
        const auto endRecord = [&]() {
            bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
        };

        // Each graph is a disjoint 14-record body/lump/shell/face/loop/
        // coedge/edge/vertex/point chain; pointer ordinals mirror the pinned
        // 21800 profile while record targets are local to that body.
        startRecord("body", 77);
        pointer(-1); pointer(1); pointer(-1); pointer(13); endRecord();
        startRecord("lump");
        pointer(-1); pointer(-1); pointer(2); pointer(0); endRecord();
        startRecord("shell");
        pointer(-1); pointer(-1); pointer(-1); pointer(3); pointer(-1);
        pointer(1); endRecord();
        startRecord("face");
        pointer(-1); pointer(-1); pointer(4); pointer(2); pointer(-1);
        pointer(5);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::BoolFalse));
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::BoolTrue));
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::BoolTrue));
        endRecord();
        startRecord("loop");
        pointer(-1); pointer(-1); pointer(6); pointer(3); endRecord();
        startRecord("plane-surface");
        pointer(-1);
        appendSabLocation(bytes, xOffset, 0.0, 0.0);
        appendSabLocation(bytes, 0.0, 0.0, 1.0);
        appendSabLocation(bytes, 1.0, 0.0, 0.0);
        endRecord();
        startRecord("coedge");
        pointer(-1); pointer(6); pointer(6); pointer(-1); pointer(7);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::BoolFalse));
        pointer(4); pointer(-1); endRecord();
        startRecord("edge");
        pointer(-1); pointer(8); pointer(9); pointer(6); pointer(10);
        endRecord();
        startRecord("vertex");
        pointer(-1); pointer(7);
        if (shareFirstPointWithPriorBodies && bodyIndex != 0u) {
            bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
            appendU32(bytes, 11u); // first body's first point record
        } else {
            pointer(11);
        }
        endRecord();
        startRecord("vertex");
        pointer(-1); pointer(7); pointer(12); endRecord();
        startRecord("straight-curve");
        pointer(-1);
        appendSabLocation(bytes, 10.0 + xOffset, 20.0, 30.0);
        appendSabLocation(bytes, 2.0, 0.0, 0.0);
        endRecord();
        startRecord("point");
        pointer(-1);
        appendSabLocation(bytes, 1.0 + xOffset, 2.0, 3.0); endRecord();
        startRecord("point");
        pointer(-1);
        appendSabLocation(bytes, 4.0 + xOffset, 5.0, 6.0); endRecord();
        startRecord("transform");
        const std::string transform = bodyIndex == 0u
            ? "1 0 0 0 1 0 0 0 1 0 0 0"
            : "1 0 0 0 1 0 0 0 1 100 0 0";
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::LiteralStr));
        appendU32(bytes, static_cast<std::uint32_t>(transform.size()));
        bytes.insert(bytes.end(), transform.begin(), transform.end());
        endRecord();
    }
    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sabFromGraphVersion(
    const DRW_SabData& graph, std::uint32_t version) {
    if (graph.header.signature != "ACIS BinaryFile"
        || graph.header.version != static_cast<int>(version)
        || graph.records.size()
            >= static_cast<std::size_t>(
                std::numeric_limits<std::int32_t>::max())) {
        return {};
    }

    const std::uint32_t recordCount = static_cast<std::uint32_t>(
        graph.records.size() + 1u);
    std::vector<std::uint8_t> bytes(graph.header.signature.begin(),
                                    graph.header.signature.end());
    appendU32(bytes, version);
    appendU32(bytes, recordCount);
    appendU32(bytes, static_cast<std::uint32_t>(graph.records.size()));
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, graph.header.unitsInMm);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, graph.header.resTol);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, graph.header.norTol);

    const auto appendInt32 = [&bytes](long long value) {
        if (value < std::numeric_limits<std::int32_t>::min()
            || value > std::numeric_limits<std::int32_t>::max()) {
            return false;
        }
        appendU32(bytes, static_cast<std::uint32_t>(
            static_cast<std::int32_t>(value)));
        return true;
    };
    for (std::size_t recordIndex = 0;
         recordIndex < graph.records.size(); ++recordIndex) {
        const DRW_SabRecord& record = graph.records[recordIndex];
        if (record.tokens.empty()
            || record.tokens.front().tag != DRW_SabTag::EntityType
            || record.tokens.front().sval != record.type
            || record.type.size() > 255u) {
            return {};
        }
        appendSabRecordType(bytes, record.type, -1,
                            static_cast<std::int32_t>(recordIndex + 1u));
        for (std::size_t tokenIndex = 1u;
             tokenIndex < record.tokens.size(); ++tokenIndex) {
            const DRW_SabToken& token = record.tokens[tokenIndex];
            switch (token.tag) {
            case DRW_SabTag::Pointer:
            case DRW_SabTag::Int:
            case DRW_SabTag::Enum:
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                if (!appendInt32(token.ival))
                    return {};
                break;
            case DRW_SabTag::Double:
            case DRW_SabTag::Unknown0x17:
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                appendDouble(bytes, token.dval);
                break;
            case DRW_SabTag::Str:
                if (token.sval.size() > 255u)
                    return {};
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                bytes.push_back(static_cast<std::uint8_t>(token.sval.size()));
                bytes.insert(bytes.end(), token.sval.begin(), token.sval.end());
                break;
            case DRW_SabTag::EntityType:
                if (token.sval.size() > 255u)
                    return {};
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                bytes.push_back(static_cast<std::uint8_t>(token.sval.size()));
                bytes.insert(bytes.end(), token.sval.begin(), token.sval.end());
                break;
            case DRW_SabTag::LiteralStr:
                if (token.sval.size()
                    > static_cast<std::size_t>(
                        std::numeric_limits<std::uint32_t>::max())) {
                    return {};
                }
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                appendU32(bytes, static_cast<std::uint32_t>(token.sval.size()));
                bytes.insert(bytes.end(), token.sval.begin(), token.sval.end());
                break;
            case DRW_SabTag::LocationVec:
            case DRW_SabTag::DirectionVec:
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                appendDouble(bytes, token.vec.x);
                appendDouble(bytes, token.vec.y);
                appendDouble(bytes, token.vec.z);
                break;
            case DRW_SabTag::BoolTrue:
            case DRW_SabTag::BoolFalse:
            case DRW_SabTag::SubtypeStart:
            case DRW_SabTag::SubtypeEnd:
                bytes.push_back(static_cast<std::uint8_t>(token.tag));
                break;
            default:
                return {};
            }
        }
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, version >= 21800u
        ? "End-of-ASM-data" : "End-of-ACIS-data");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sab21800FromGraph(const DRW_SabData& graph) {
    return sabFromGraphVersion(graph, 21800u);
}

std::vector<std::uint8_t> sab21500FromGraph(const DRW_SabData& graph) {
    return sabFromGraphVersion(graph, 21500u);
}

std::vector<std::uint8_t> twoCoedgeClosedSab21500(
    bool wrongNextTarget = false, bool firstCoedgeReversed = false,
    bool secondCoedgeReversed = false) {
    DRW_SabData graph;
    graph.header.signature = "ACIS BinaryFile";
    graph.header.version = 21500;
    graph.header.numRecords = 11;
    graph.header.numEntities = 2;
    graph.header.unitsInMm = 1.0;
    graph.header.resTol = 1.0e-6;
    graph.header.norTol = 1.0e-6;

    const auto pointer = [](int target) {
        DRW_SabToken token;
        token.tag = DRW_SabTag::Pointer;
        token.ival = target;
        return token;
    };
    const auto record = [&graph, &pointer](
        const char* type, std::initializer_list<int> pointerTargets,
        int boolAfterPointerCount = -1, bool boolValue = false,
        int locationPointIndex = -1) {
        DRW_SabRecord value;
        value.type = type;
        DRW_SabToken typeToken;
        typeToken.tag = DRW_SabTag::EntityType;
        typeToken.sval = value.type;
        value.tokens.push_back(typeToken);
        int pointerCount = 0;
        for (int target : pointerTargets) {
            if (pointerCount == boolAfterPointerCount) {
                DRW_SabToken flag;
                flag.tag = boolValue ? DRW_SabTag::BoolTrue
                                     : DRW_SabTag::BoolFalse;
                flag.bval = boolValue;
                value.tokens.push_back(flag);
            }
            value.tokens.push_back(pointer(target));
            ++pointerCount;
        }
        if (boolAfterPointerCount == pointerCount) {
            DRW_SabToken flag;
            flag.tag = boolValue ? DRW_SabTag::BoolTrue
                                 : DRW_SabTag::BoolFalse;
            flag.bval = boolValue;
            value.tokens.push_back(flag);
        }
        if (locationPointIndex >= 0) {
            DRW_SabToken location;
            location.tag = DRW_SabTag::LocationVec;
            location.vec = locationPointIndex == 8
                ? DRW_Coord(0.0, 0.0, 0.0)
                : DRW_Coord(1.0, 0.0, 0.0);
            value.tokens.push_back(location);
        }
        graph.records.push_back(std::move(value));
    };

    record("face", {-1, -1, 1, -1, -1, -1});
    record("loop", {-1, -1, 2, 0});
    record("coedge", {-1, wrongNextTarget ? 4 : 3, 3, 2, 4, 1, -1},
           5u, firstCoedgeReversed);
    record("coedge", {-1, 2, 2, 3, 5, 1, -1},
           5u, secondCoedgeReversed);
    record("edge", {-1, 6, 7, 2, -1});
    const bool reverseSecondEdge = firstCoedgeReversed
        != secondCoedgeReversed;
    record("edge", {-1, reverseSecondEdge ? 6 : 7,
                     reverseSecondEdge ? 7 : 6, 3, -1});
    record("vertex", {-1, 4, 8});
    record("vertex", {-1, 5, 9});
    record("point", {}, -1, false, 8);
    record("point", {}, -1, false, 9);
    return sab21500FromGraph(graph);
}

std::vector<std::uint8_t> shiftSabBits(const std::vector<std::uint8_t>& bytes,
                                       std::uint8_t shift) {
    std::vector<std::uint8_t> shifted(bytes.size() + 1u, 0u);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        shifted[i] |= static_cast<std::uint8_t>(bytes[i] >> shift);
        shifted[i + 1u] |= static_cast<std::uint8_t>(
            bytes[i] << (8u - shift));
    }
    return shifted;
}

std::vector<std::uint8_t> extendedEntityTypeSab() {
    std::vector<std::uint8_t> bytes = vertexSab(21800u, 3u);
    const std::array<std::uint8_t, 7> original {{
        static_cast<std::uint8_t>(DRW_SabTag::EntityType), 5u,
        'p', 'o', 'i', 'n', 't'
    }};
    const auto found = std::search(bytes.begin(), bytes.end(),
                                   original.begin(), original.end());
    if (found == bytes.end())
        return {};
    const std::vector<std::uint8_t> replacement {
        static_cast<std::uint8_t>(DRW_SabTag::EntityTypeEx), 3u,
        'p', 'o', 'i', static_cast<std::uint8_t>(DRW_SabTag::EntityType),
        2u, 'n', 't'
    };
    const auto after = bytes.erase(found, found + original.size());
    bytes.insert(after, replacement.begin(), replacement.end());
    return bytes;
}

std::vector<std::uint8_t> repeatedLoopCycleSab(
    std::uint32_t faceCount, std::uint32_t loopCount = 1u,
    std::uint32_t coedgeCount = 1u) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t loopStart = faceCount;
    const std::uint32_t coedgeStart = loopStart + loopCount;
    const std::uint32_t recordCount =
        faceCount + loopCount + coedgeCount + 1u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, faceCount + loopCount + coedgeCount);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    for (std::uint32_t i = 0; i < faceCount; ++i) {
        appendSabRecordType(bytes, "face");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, loopStart);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }
    for (std::uint32_t i = 0; i < loopCount; ++i) {
        appendSabRecordType(bytes, "loop");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, coedgeStart);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, loopStart + ((i + 1u) % loopCount));
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }
    for (std::uint32_t i = 0; i < coedgeCount; ++i) {
        appendSabRecordType(bytes, "coedge");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, coedgeStart + ((i + 1u) % coedgeCount));
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sharedVertexEdgesSab(std::uint32_t edgeCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t recordCount = edgeCount + 3u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, edgeCount + 2u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    appendSabRecordType(bytes, "point");
    appendSabLocation(bytes, 1.0, 2.0, 3.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    appendSabRecordType(bytes, "vertex");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
    appendU32(bytes, 0u);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    for (std::uint32_t i = 0; i < edgeCount; ++i) {
        appendSabRecordType(bytes, "edge");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, 1u);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, 1u);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sharedSurfaceFacesSab(std::uint32_t faceCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t recordCount = faceCount + 2u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, faceCount + 1u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    appendSabRecordType(bytes, "plane-surface");
    appendSabLocation(bytes, 1.0, 2.0, 3.0);
    appendSabLocation(bytes, 0.0, 0.0, 1.0);
    appendSabLocation(bytes, 1.0, 0.0, 0.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    for (std::uint32_t i = 0; i < faceCount; ++i) {
        appendSabRecordType(bytes, "face");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, 0u);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> orderedFaceLinksSab(std::uint32_t faceCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t firstLoop = 2u;
    const std::uint32_t secondLoop = 3u;
    const std::uint32_t firstFiller = 4u;
    const std::uint32_t secondFiller = 5u;
    const std::uint32_t recordCount = faceCount + 7u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, faceCount + 6u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    appendSabRecordType(bytes, "plane-surface");
    appendSabLocation(bytes, 1.0, 2.0, 3.0);
    appendSabLocation(bytes, 0.0, 0.0, 1.0);
    appendSabLocation(bytes, 1.0, 0.0, 0.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    appendSabRecordType(bytes, "plane-surface");
    appendSabLocation(bytes, 9.0, 8.0, 7.0);
    appendSabLocation(bytes, 0.0, 1.0, 0.0);
    appendSabLocation(bytes, 1.0, 0.0, 0.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    appendSabRecordType(bytes, "loop");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabRecordType(bytes, "loop");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabRecordType(bytes, "unprojected-reference");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabRecordType(bytes, "unprojected-reference");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    for (std::uint32_t i = 0; i < faceCount; ++i) {
        appendSabRecordType(bytes, "face");
        for (std::uint32_t ref : {firstFiller, firstLoop, secondLoop,
                                  secondFiller, 0u, 1u}) {
            bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
            appendU32(bytes, ref);
        }
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sharedCurveEdgesSab(std::uint32_t edgeCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t recordCount = edgeCount + 2u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, edgeCount + 1u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    appendSabRecordType(bytes, "straight-curve");
    appendSabLocation(bytes, 10.0, 20.0, 30.0);
    appendSabLocation(bytes, 1.0, 0.0, 0.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    for (std::uint32_t i = 0; i < edgeCount; ++i) {
        appendSabRecordType(bytes, "edge");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, 0u);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sharedEndpointCurveEdgesSab(
    std::uint32_t edgeCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t recordCount = edgeCount + 6u;
    const std::uint32_t startVertex = 2u;
    const std::uint32_t endVertex = 3u;
    const std::uint32_t curveIndex = 4u;
    const auto appendPointer = [](std::vector<std::uint8_t>& target,
                                  std::uint32_t index) {
        target.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(target, index);
    };
    const auto appendNullPointer = [&](std::vector<std::uint8_t>& target) {
        appendPointer(target, std::numeric_limits<std::uint32_t>::max());
    };

    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, edgeCount + 5u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    appendSabRecordType(bytes, "point");
    appendSabLocation(bytes, 1.0, 2.0, 3.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabRecordType(bytes, "point");
    appendSabLocation(bytes, 4.0, 5.0, 6.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    appendSabRecordType(bytes, "vertex");
    appendPointer(bytes, 0u);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    appendSabRecordType(bytes, "vertex");
    appendPointer(bytes, 1u);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    appendSabRecordType(bytes, "straight-curve");
    appendSabLocation(bytes, 10.0, 20.0, 30.0);
    appendSabLocation(bytes, 1.0, 0.0, 0.0);
    appendNullPointer(bytes);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    for (std::uint32_t i = 0; i < edgeCount; ++i) {
        appendSabRecordType(bytes, "edge");
        appendNullPointer(bytes);
        appendPointer(bytes, startVertex);
        appendPointer(bytes, endVertex);
        appendNullPointer(bytes);
        appendPointer(bytes, curveIndex);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

std::vector<std::uint8_t> sharedIntcurveEdgesSab(std::uint32_t edgeCount) {
    const std::string signature = "ACIS BinaryFile";
    const std::string terminal = "End-of-ASM-data";
    const std::uint32_t recordCount = edgeCount + 2u;
    std::vector<std::uint8_t> bytes(signature.begin(), signature.end());
    appendU32(bytes, 21800u);
    appendU32(bytes, recordCount);
    appendU32(bytes, edgeCount + 1u);
    appendU32(bytes, 0u);
    appendSabString(bytes, "LOCAL_PRODUCT");
    appendSabString(bytes, "LOCAL_ACIS");
    appendSabString(bytes, "LOCAL_DATE");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
    appendDouble(bytes, 1.0e-6);

    appendSabRecordType(bytes, "intcurve-curve");
    appendSabEntityType(bytes, "nubs");
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Int));
    appendU32(bytes, 16u);
    for (std::uint32_t i = 0; i < 16u; ++i) {
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
        appendDouble(bytes, static_cast<double>(i) / 15.0);
    }
    for (double coordinate : {7.0, 8.0, 9.0, 10.0, 11.0, 12.0}) {
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Double));
        appendDouble(bytes, coordinate);
    }
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));

    for (std::uint32_t i = 0; i < edgeCount; ++i) {
        appendSabRecordType(bytes, "edge");
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::Pointer));
        appendU32(bytes, 0u);
        bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    }

    appendSabEntityType(bytes, terminal);
    bytes.push_back(static_cast<std::uint8_t>(DRW_SabTag::RecordEnd));
    return bytes;
}

DRW_SabToken acisEntityType(const std::string& value) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::EntityType;
    token.sval = value;
    return token;
}

DRW_SabToken acisPointer(int value) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::Pointer;
    token.ival = value;
    return token;
}

DRW_SabToken acisLocation(double x, double y, double z) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::LocationVec;
    token.vec = DRW_Coord(x, y, z);
    return token;
}

DRW_SabToken acisDirection(double x, double y, double z) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::DirectionVec;
    token.vec = DRW_Coord(x, y, z);
    return token;
}

DRW_SabToken acisDouble(double value) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::Double;
    token.dval = value;
    return token;
}

DRW_SabToken acisInteger(long long value) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::Int;
    token.ival = value;
    return token;
}

DRW_SabToken acisLiteral(const std::string& value) {
    DRW_SabToken token;
    token.tag = DRW_SabTag::LiteralStr;
    token.sval = value;
    return token;
}

DRW_SabToken acisBoolean(bool value) {
    DRW_SabToken token;
    token.tag = value ? DRW_SabTag::BoolTrue : DRW_SabTag::BoolFalse;
    token.bval = value;
    return token;
}

DRW_SabRecord acisRecord(const std::string& type,
                         std::vector<DRW_SabToken> tokens) {
    DRW_SabRecord record;
    record.type = type;
    record.tokens.push_back(acisEntityType(type));
    record.tokens.insert(record.tokens.end(), tokens.begin(), tokens.end());
    return record;
}

struct AcisGraphFixture {
    DRW_SabData data;

    explicit AcisGraphFixture(int version = 21800) {
        data.header.signature = "ACIS BinaryFile";
        data.header.version = version;
        data.header.unitsInMm = 25.4;
    }

    int addNode(const std::string& type, std::size_t pointerCount,
                std::vector<DRW_SabToken> payload = {}) {
        std::vector<DRW_SabToken> tokens;
        tokens.reserve(pointerCount + payload.size());
        for (std::size_t ordinal = 0; ordinal < pointerCount; ++ordinal)
            tokens.push_back(acisPointer(-1));
        tokens.insert(tokens.end(), payload.begin(), payload.end());
        data.records.push_back(acisRecord(type, std::move(tokens)));
        return static_cast<int>(data.records.size() - 1u);
    }

    void link(int source, std::size_t ordinal, int target) {
        std::vector<DRW_SabToken>& tokens =
            data.records[static_cast<std::size_t>(source)].tokens;
        std::size_t pointerOrdinal = 0u;
        for (DRW_SabToken& token : tokens) {
            if (token.tag != DRW_SabTag::Pointer)
                continue;
            if (pointerOrdinal++ == ordinal) {
                token.ival = target;
                return;
            }
        }
        throw std::out_of_range("ACIS fixture pointer ordinal out of range");
    }

    void setBooleanFieldsAfterPointerCount(
        int source, std::size_t pointerCount,
        const std::vector<bool>& values) {
        std::vector<DRW_SabToken>& tokens =
            data.records[static_cast<std::size_t>(source)].tokens;
        tokens.erase(std::remove_if(tokens.begin(), tokens.end(),
                                    [](const DRW_SabToken& token) {
                                        return token.tag == DRW_SabTag::BoolTrue
                                            || token.tag == DRW_SabTag::BoolFalse;
                                    }),
                     tokens.end());
        std::size_t pointerOrdinal = 0u;
        std::size_t insertionIndex = tokens.size();
        bool foundPointerPrefix = false;
        for (std::size_t index = 0u; index < tokens.size(); ++index) {
            if (tokens[index].tag != DRW_SabTag::Pointer)
                continue;
            if (++pointerOrdinal == pointerCount) {
                insertionIndex = index + 1u;
                foundPointerPrefix = true;
                break;
            }
        }
        if (!foundPointerPrefix)
            throw std::out_of_range("ACIS fixture boolean pointer prefix missing");
        std::vector<DRW_SabToken> flags;
        flags.reserve(values.size());
        for (bool value : values)
            flags.push_back(acisBoolean(value));
        tokens.insert(tokens.begin() + static_cast<std::ptrdiff_t>(insertionIndex),
                      flags.begin(), flags.end());
    }
};

struct SyntheticAcisBody {
    int body = -1;
    int lump = -1;
    int shell = -1;
    int face = -1;
    int loop = -1;
    int coedge = -1;
    int edge = -1;
    int vertex0 = -1;
    int vertex1 = -1;
    int point0 = -1;
    int point1 = -1;
    int surface = -1;
    int transform = -1;
};

SyntheticAcisBody addSyntheticAcisBody(AcisGraphFixture& fixture,
                                       double xOffset) {
    SyntheticAcisBody body;
    body.body = fixture.addNode("body", 4u);
    body.lump = fixture.addNode("lump", 4u);
    body.shell = fixture.addNode("shell", 6u);
    body.face = fixture.addNode("face", 6u);
    body.loop = fixture.addNode("loop", 4u);
    body.coedge = fixture.addNode("coedge", 7u);
    body.edge = fixture.addNode("edge", 5u);
    body.vertex0 = fixture.addNode("vertex", 3u);
    body.vertex1 = fixture.addNode("vertex", 3u);
    body.point0 = fixture.addNode(
        "point", 1u, {acisLocation(xOffset, 2.0, 3.0)});
    body.point1 = fixture.addNode(
        "point", 1u, {acisLocation(xOffset + 4.0, 5.0, 6.0)});
    body.surface = fixture.addNode(
        "plane-surface", 1u,
        {acisLocation(xOffset, 0.0, 0.0), acisDirection(0.0, 0.0, 1.0),
         acisDirection(1.0, 0.0, 0.0)});
    body.transform = fixture.addNode(
        "transform", 0u,
        {acisLiteral("11 22 33 44 55 66 77 88 99 111 122 133"),
         acisInteger(7), acisDouble(0.25), acisLiteral("vendor-hint")});

    fixture.link(body.body, 1u, body.lump);
    fixture.link(body.body, 3u, body.transform);
    fixture.link(body.lump, 2u, body.shell);
    fixture.link(body.lump, 3u, body.body);
    fixture.link(body.shell, 3u, body.face);
    fixture.link(body.shell, 5u, body.lump);
    fixture.link(body.face, 2u, body.loop);
    fixture.link(body.face, 3u, body.shell);
    fixture.link(body.face, 5u, body.surface);
    fixture.link(body.loop, 2u, body.coedge);
    fixture.link(body.loop, 3u, body.face);
    fixture.link(body.coedge, 1u, body.coedge);
    fixture.link(body.coedge, 2u, body.coedge);
    fixture.link(body.coedge, 3u, body.coedge);
    fixture.link(body.coedge, 4u, body.edge);
    fixture.link(body.coedge, 5u, body.loop);
    fixture.link(body.edge, 1u, body.vertex0);
    fixture.link(body.edge, 2u, body.vertex1);
    fixture.link(body.edge, 3u, body.coedge);
    fixture.link(body.vertex0, 1u, body.edge);
    fixture.link(body.vertex0, 2u, body.point0);
    fixture.link(body.vertex1, 1u, body.edge);
    fixture.link(body.vertex1, 2u, body.point1);
    fixture.setBooleanFieldsAfterPointerCount(body.face, 6u,
                                              {false, false});
    fixture.setBooleanFieldsAfterPointerCount(body.coedge, 5u, {false});
    return body;
}

void setModelPointer(DRW_AcisModel& model, int sourceIndex,
                     std::size_t pointerOrdinal, int targetIndex) {
    DRW_AcisNode& node = model.nodes[static_cast<std::size_t>(sourceIndex)];
    node.refs[pointerOrdinal] = targetIndex;
    std::size_t seen = 0;
    for (DRW_SabToken& token : node.record.tokens) {
        if (token.tag != DRW_SabTag::Pointer)
            continue;
        if (seen++ == pointerOrdinal) {
            token.ival = targetIndex;
            return;
        }
    }
}

DRW_SabData syntheticAcisGeometry() {
    DRW_SabData data;
    data.header.signature = "ACIS BinaryFile";
    data.header.version = 21200;
    data.header.unitsInMm = 1.0;
    data.records = {
        acisRecord("asmheader", {}),
        acisRecord("point", {acisLocation(1, 2, 3)}),
        acisRecord("point", {acisLocation(4, 5, 6)}),
        acisRecord("vertex", {acisPointer(6), acisPointer(1)}),
        acisRecord("vertex", {acisPointer(6), acisPointer(2)}),
        // A leading pointer must not displace the straight-curve vectors.
        acisRecord("straight-curve", {acisPointer(0), acisLocation(10, 20, 30),
                                       acisDirection(2, 0, 0)}),
        acisRecord("edge", {acisPointer(3), acisPointer(4), acisPointer(5)}),
        acisRecord("plane-surface", {acisLocation(0, 0, 0),
                                      acisDirection(0, 0, 1),
                                      acisDirection(1, 0, 0)}),
        acisRecord("coedge", {acisPointer(8), acisPointer(8), acisPointer(8),
                               acisPointer(6), acisPointer(9)}),
        acisRecord("loop", {acisPointer(-1), acisPointer(8), acisPointer(10)}),
        acisRecord("face", {acisPointer(-1), acisPointer(9), acisPointer(-1),
                             acisPointer(-1), acisPointer(7)}),
        acisRecord("point", {acisLocation(0, 0, 5)}),
        acisRecord("vertex", {acisPointer(15), acisPointer(11)}),
        acisRecord("ellipse-curve", {acisLocation(0, 0, 5),
                                      acisDirection(0, 0, 1),
                                      acisDirection(3, 0, 0), acisDouble(0.5)}),
        acisRecord("point", {acisLocation(3, 0, 5)}),
        acisRecord("edge", {acisPointer(12), acisPointer(16), acisPointer(13)}),
        acisRecord("vertex", {acisPointer(15), acisPointer(14)}),
        acisRecord("cone-surface", {acisLocation(0, 0, 0),
                                     acisDirection(0, 0, 1),
                                     acisDirection(1, 0, 0), acisDouble(0.5),
                                     acisDouble(0.3), acisDouble(0.95)}),
        acisRecord("face", {acisPointer(-1), acisPointer(-1), acisPointer(-1),
                             acisPointer(-1), acisPointer(17)}),
        acisRecord("torus-surface", {acisLocation(0, 0, 0),
                                      acisDirection(0, 0, 1),
                                      acisDirection(1, 0, 0), acisDouble(10),
                                      acisDouble(2)}),
        acisRecord("face", {acisPointer(-1), acisPointer(-1), acisPointer(-1),
                             acisPointer(-1), acisPointer(19)}),
        // This face intentionally has no surface pointer.
        acisRecord("face", {acisPointer(-1), acisPointer(-1), acisPointer(-1),
                             acisPointer(-1), acisPointer(-1)}),
        acisRecord("point", {acisLocation(0, 0, 0)}),
        acisRecord("point", {acisLocation(4, 0, 0)}),
        acisRecord("vertex", {acisPointer(27), acisPointer(22)}),
        acisRecord("vertex", {acisPointer(27), acisPointer(23)}),
        acisRecord("intcurve-curve", {acisEntityType("nubs"), acisInteger(2),
                                       acisDouble(0), acisDouble(1),
                                       acisDouble(7), acisDouble(8), acisDouble(9),
                                       acisDouble(10), acisDouble(11),
                                       acisDouble(12)}),
        acisRecord("edge", {acisPointer(24), acisPointer(25), acisPointer(26)}),
        acisRecord("End-of-ACIS-data", {})
    };
    return data;
}

bool acisCoordNear(const DRW_Coord& value, double x, double y, double z) {
    return std::fabs(value.x - x) < 1e-9
        && std::fabs(value.y - y) < 1e-9
        && std::fabs(value.z - z) < 1e-9;
}
}
