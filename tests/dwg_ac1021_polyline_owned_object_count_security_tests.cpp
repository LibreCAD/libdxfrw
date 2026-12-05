// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1021;
constexpr std::uint32_t kMaxOwnedObjectCount = 1000000u;
constexpr std::int32_t kOverLimitOwnedObjectCount = 1000001;
constexpr std::uint32_t kMaxValidPolyfaceChildCount = 131070u;

enum class PolylineKind { TwoD, ThreeD, Mesh, Polyface };

std::uint32_t positiveOwnedCount(PolylineKind kind) {
    return kind == PolylineKind::Polyface
        ? kMaxValidPolyfaceChildCount : kMaxOwnedObjectCount;
}

class PolylineProbe final : public DRW_Polyline {
public:
    using DRW_Polyline::parseDwg;

    struct MeshDimensionFields {
        std::uint64_t objectSizeStartBit{0u};
        std::uint32_t objectSizeBits{0u};
        std::uint64_t mStartBit{0u};
        std::uint64_t nStartBit{0u};
        std::uint16_t mCount{0u};
        std::uint16_t nCount{0u};
    };

    bool findOwnedObjectCount(std::vector<std::uint8_t>& data,
                              PolylineKind kind,
                              std::uint64_t& countStartBit,
                              std::uint64_t& countEndBit,
                              std::int32_t& count) {
        dwgBuffer body(data.data(), data.size());
        const std::uint16_t expectedType = kind == PolylineKind::ThreeD
            ? 0x10u : (kind == PolylineKind::Mesh ? 0x1eu
                : (kind == PolylineKind::Polyface ? 0x1du : 0x0fu));
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, 0u)
            || !body.isGood() || oType != expectedType)
            return false;

        // ODA v5.4.1 §§20.4.16-17, 20.4.34: each type has a distinct
        // prefix before the R2004+ owned-object BL and repeated handles.
        if (kind == PolylineKind::ThreeD) {
            (void)body.getRawChar8(); // Curve/spline flags.
            (void)body.getRawChar8(); // Closed flag.
        } else if (kind == PolylineKind::Mesh) {
            (void)body.getBitShort(); // Flags.
            (void)body.getBitShort(); // Curve type.
            (void)body.getBitShort(); // M vertex count.
            (void)body.getBitShort(); // N vertex count.
            (void)body.getBitShort(); // M density.
            (void)body.getBitShort(); // N density.
        } else if (kind == PolylineKind::Polyface) {
            (void)body.getBitShort(); // Number of coordinate VERTEX records.
            (void)body.getBitShort(); // Number of face VERTEX records.
        } else {
            (void)body.getBitShort(); // Flags.
            (void)body.getBitShort(); // Curve type.
            (void)body.getBitDouble(); // Default start width.
            (void)body.getBitDouble(); // Default end width.
            (void)body.getThickness(true);
            (void)body.getBitDouble(); // Elevation.
            (void)body.getExtrusion(true);
        }
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }

    bool findMeshDimensions(const std::vector<std::uint8_t>& data,
                            MeshDimensionFields& fields) {
        dwgBuffer header(data.data(), data.size());
        const std::uint16_t headerType = header.getObjType(kVersion);
        if (headerType != 0x1eu || !header.isGood()) {
            std::cerr << "mesh scanner header type=" << headerType
                      << " good=" << header.isGood() << '\n';
            return false;
        }
        fields.objectSizeStartBit = header.getPosition() * 8u
            + header.getBitPos();
        fields.objectSizeBits = header.getRawLong32();
        if (!header.isGood() || fields.objectSizeBits > data.size() * 8u) {
            std::cerr << "mesh scanner object size=" << fields.objectSizeBits
                      << " bytes=" << data.size()
                      << " sizeStartBit=" << fields.objectSizeStartBit
                      << " good=" << header.isGood() << '\n';
            return false;
        }

        dwgBuffer body(data.data(), data.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, 0u)
            || !body.isGood() || oType != 0x1eu) {
            std::cerr << "mesh scanner common parse good=" << body.isGood()
                      << " type=" << oType << '\n';
            return false;
        }
        (void)body.getBitShort(); // Flags.
        (void)body.getBitShort(); // Curve type.
        fields.mStartBit = body.getPosition() * 8u + body.getBitPos();
        fields.mCount = body.getBitShort();
        fields.nStartBit = body.getPosition() * 8u + body.getBitPos();
        fields.nCount = body.getBitShort();
        if (!body.isGood() || fields.mStartBit >= fields.nStartBit
            || fields.nStartBit >= fields.objectSizeBits) {
            std::cerr << "mesh scanner fields good=" << body.isGood()
                      << " m=" << fields.mCount << " n=" << fields.nCount
                      << " mStart=" << fields.mStartBit
                      << " nStart=" << fields.nStartBit
                      << " objectSize=" << fields.objectSizeBits
                      << " cursor=" << body.getPosition() * 8u
                          + body.getBitPos() << '\n';
            return false;
        }
        return true;
    }
};

std::vector<std::uint8_t> makePolylineObject(std::uint32_t vertexCount,
                                             PolylineKind kind) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    DRW_Polyline polyline;
    polyline.handle = 0x120u;
    if (kind == PolylineKind::ThreeD) {
        polyline.flags = 8;
    } else if (kind == PolylineKind::Mesh) {
        polyline.flags = 16;
        polyline.vertexcount = vertexCount == kMaxOwnedObjectCount ? 1000 : 1;
        polyline.facecount = vertexCount == kMaxOwnedObjectCount ? 1000
                                                                 : static_cast<int>(vertexCount);
    } else if (kind == PolylineKind::Polyface) {
        polyline.flags = 64;
        polyline.vertexcount = vertexCount == kMaxValidPolyfaceChildCount
            ? 65535 : 1;
        polyline.facecount = vertexCount == kMaxValidPolyfaceChildCount
            ? 65535 : 1;
    }
    polyline.setDwgSeqEndHandle(0xa50u);

    // Repeated references keep the generated full-count handle run compact.
    // This low-level entity parser test qualifies the count guard, not target
    // graph uniqueness or complete drawing closure.
    auto vertex = std::make_shared<DRW_Vertex>();
    vertex->handle = 0x130u;
    if (kind == PolylineKind::Polyface) {
        vertex->setDwgSubtype(DRW_Vertex::DwgSubtype::Polyface);
        auto face = std::make_shared<DRW_Vertex>();
        face->handle = 0x131u;
        face->setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
        for (int i = 0; i < polyline.vertexcount; ++i)
            polyline.appendVertex(vertex);
        for (int i = 0; i < polyline.facecount; ++i)
            polyline.appendVertex(face);
    } else {
        for (std::uint32_t i = 0u; i < vertexCount; ++i)
            polyline.appendVertex(vertex);
    }

    if (!writer.encodeEntity(&polyline))
        return {};
    const std::vector<std::uint8_t>& framed = writer.buffer();
    dwgBuffer reader(framed.data(), framed.size());
    const int objectBytes = reader.getModularShort();
    const std::size_t objectStart = reader.getPosition();
    if (!reader.isGood() || objectBytes <= 0
        || objectStart > framed.size()
        || static_cast<std::size_t>(objectBytes) > framed.size() - objectStart)
        return {};
    return {framed.begin() + static_cast<std::ptrdiff_t>(objectStart),
            framed.begin() + static_cast<std::ptrdiff_t>(objectStart
                + static_cast<std::size_t>(objectBytes))};
}

std::vector<std::uint8_t> makeMeshDimensionsObject() {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    DRW_Polyline polyline;
    polyline.handle = 0x120u;
    polyline.flags = 16;
    polyline.vertexcount = 2;
    polyline.facecount = 3;
    polyline.smoothM = 4;
    polyline.smoothN = 5;
    polyline.curvetype = 1;
    polyline.setDwgSeqEndHandle(0xa50u);
    for (std::uint32_t i = 0u; i < 6u; ++i) {
        auto vertex = std::make_shared<DRW_Vertex>();
        vertex->handle = 0x130u + i;
        vertex->setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
        polyline.appendVertex(vertex);
    }
    if (!writer.encodeEntity(&polyline))
        return {};
    const std::vector<std::uint8_t>& framed = writer.buffer();
    dwgBuffer reader(framed.data(), framed.size());
    const int objectBytes = reader.getModularShort();
    const std::size_t objectStart = reader.getPosition();
    if (!reader.isGood() || objectBytes <= 0
        || objectStart > framed.size()
        || static_cast<std::size_t>(objectBytes) > framed.size() - objectStart)
        return {};
    return {framed.begin() + static_cast<std::ptrdiff_t>(objectStart),
            framed.begin() + static_cast<std::ptrdiff_t>(objectStart
                + static_cast<std::size_t>(objectBytes))};
}

bool truncateObjectAtBit(std::vector<std::uint8_t>& data,
                         std::uint64_t objectSizeStartBit,
                         std::uint64_t endBit) {
    if (objectSizeStartBit > data.size() * 8u
        || 32u > data.size() * 8u - objectSizeStartBit
        || endBit > std::numeric_limits<std::uint32_t>::max())
        return false;
    dwgBufferW encoded;
    encoded.putRawLong32(static_cast<std::uint32_t>(endBit));
    if (!encoded.isGood() || encoded.bitCount() != 32u)
        return false;
    dwgBuffer source(encoded.data().data(), encoded.data().size());
    for (std::uint64_t i = 0u; i < 32u; ++i) {
        const std::uint64_t targetBit = objectSizeStartBit + i;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (source.getBit() != 0u)
            data[byteIndex] = static_cast<std::uint8_t>(data[byteIndex] | mask);
        else
            data[byteIndex] = static_cast<std::uint8_t>(data[byteIndex] & ~mask);
    }
    return source.isGood();
}

int runMeshDimensionTruncationCase() {
    const std::vector<std::uint8_t> complete = makeMeshDimensionsObject();
    if (complete.empty()) {
        std::cerr << "could not encode generated AC1021 POLYLINE MESH control\n";
        return 1;
    }
    PolylineProbe scanner;
    PolylineProbe::MeshDimensionFields fields;
    if (!scanner.findMeshDimensions(complete, fields)
        || fields.mCount != 2u || fields.nCount != 3u) {
        std::cerr << "ODA POLYLINE MESH M/N dimension fields were not located\n";
        return 2;
    }

    PolylineProbe parser;
    dwgBuffer positiveInput(complete.data(), complete.size());
    if (!parser.parseDwg(kVersion, &positiveInput, 0u)
        || !positiveInput.isGood() || parser.handle != 0x120u
        || parser.vertexcount != 2 || parser.facecount != 3
        || parser.smoothM != 4 || parser.smoothN != 5
        || parser.curvetype != 1 || parser.dwgHandleListSize() != 6u
        || parser.dwgSeqEndHandle() != 0xa50u) {
        std::cerr << "generated AC1021 POLYLINE MESH positive control failed\n";
        return 3;
    }

    const auto truncateAndRetry = [&](std::uint64_t fieldStartBit,
                                      const char* fieldName) {
        std::vector<std::uint8_t> truncated = complete;
        const std::uint64_t endBit = fieldStartBit + 1u;
        if (!truncateObjectAtBit(truncated, fields.objectSizeStartBit, endBit)) {
            std::cerr << "could not set AC1021 object boundary inside MESH "
                      << fieldName << " count\n";
            return false;
        }
        dwgBuffer malformedInput(truncated.data(), truncated.size());
        if (parser.parseDwg(kVersion, &malformedInput, 0u)
            || malformedInput.isGood() || parser.handle != 0u
            || parser.flags != 0 || parser.vertexcount != 0
            || parser.facecount != 0 || parser.smoothM != 0
            || parser.smoothN != 0 || parser.dwgHandleListSize() != 0u
            || parser.dwgSeqEndHandle() != 0u) {
            std::cerr << "truncated POLYLINE MESH " << fieldName
                      << " count did not refuse and clear parser state\n";
            return false;
        }
        dwgBuffer retryInput(complete.data(), complete.size());
        if (!parser.parseDwg(kVersion, &retryInput, 0u)
            || !retryInput.isGood() || parser.handle != 0x120u
            || parser.vertexcount != 2 || parser.facecount != 3
            || parser.smoothM != 4 || parser.smoothN != 5
            || parser.dwgHandleListSize() != 6u
            || parser.dwgSeqEndHandle() != 0xa50u) {
            std::cerr << "corrected same-instance POLYLINE MESH " << fieldName
                      << " count retry failed\n";
            return false;
        }
        return true;
    };

    if (!truncateAndRetry(fields.mStartBit, "M")
        || !truncateAndRetry(fields.nStartBit, "N"))
        return 4;

    std::cout << "AC1021 POLYLINE MESH M/N count-field truncation and retry: PASS "
              << "M=" << fields.mCount << " N=" << fields.nCount
              << " objectBytes=" << complete.size()
              << " truncatedAtBits=" << fields.mStartBit + 1u << ","
              << fields.nStartBit + 1u << '\n';
    return 0;
}

bool patchBitLong(std::vector<std::uint8_t>& data,
                  std::uint64_t startBit, std::int32_t value,
                  std::uint64_t expectedEndBit) {
    dwgBufferW encoded;
    encoded.putBitLong(value);
    if (!encoded.isGood() || encoded.bitCount() != expectedEndBit - startBit)
        return false;

    dwgBuffer bits(encoded.data().data(), encoded.data().size());
    for (std::uint64_t index = 0u; index < encoded.bitCount(); ++index) {
        const std::uint64_t targetBit = startBit + index;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        if (byteIndex >= data.size())
            return false;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (bits.getBit() != 0u)
            data[byteIndex] = static_cast<std::uint8_t>(data[byteIndex] | mask);
        else
            data[byteIndex] = static_cast<std::uint8_t>(data[byteIndex] & ~mask);
    }
    return bits.isGood();
}

int runOwnedCountCase(PolylineKind kind) {
    const char* const entityName = kind == PolylineKind::ThreeD ? "3D POLYLINE"
        : (kind == PolylineKind::Mesh ? "POLYLINE MESH"
            : (kind == PolylineKind::Polyface ? "POLYLINE PFACE" : "2D POLYLINE"));
    const std::uint32_t positiveCount = positiveOwnedCount(kind);
    std::vector<std::uint8_t> maximum =
        makePolylineObject(positiveCount, kind);
    if (maximum.empty()) {
        std::cerr << "could not encode AC1021 " << entityName
                  << " maximum-count control\n";
        return 1;
    }

    PolylineProbe probe;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    if (!probe.findOwnedObjectCount(maximum, kind,
                                    countStartBit, countEndBit,
                                    encodedCount)
        || encodedCount != static_cast<std::int32_t>(positiveCount)) {
        std::cerr << "AC1021 " << entityName
                  << " count scanner found an unexpected field\n";
        return 2;
    }

    dwgBuffer validInput(maximum.data(), maximum.size());
    const int expectedFlags = kind == PolylineKind::ThreeD ? 8
        : (kind == PolylineKind::Mesh ? 16
            : (kind == PolylineKind::Polyface ? 64 : 0));
    if (!probe.parseDwg(kVersion, &validInput, 0u) || !validInput.isGood()
        || probe.handle != 0x120u
        || probe.flags != expectedFlags
        || probe.dwgHandleListSize() != positiveCount
        || probe.dwgSeqEndHandle() != 0xa50u
        || (kind == PolylineKind::Mesh
            && (probe.vertexcount != 1000 || probe.facecount != 1000))
        || (kind == PolylineKind::Polyface
            && (probe.vertexcount != 65535 || probe.facecount != 65535))) {
        std::cerr << "AC1021 " << entityName
                  << " maximum-count control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitOwnedObjectCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width POLYLINE owned count\n";
        return 4;
    }
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    if (!probe.findOwnedObjectCount(overLimit, kind,
                                    verifyStartBit, verifyEndBit,
                                    mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitOwnedObjectCount) {
        std::cerr << "mutated " << entityName
                  << " owned count did not stay in its field\n";
        return 5;
    }
    std::size_t changedBits = 0u;
    for (std::uint64_t bit = 0u; bit < overLimit.size() * 8u; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool before = (maximum[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        const bool after = (overLimit[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        if (before != after) {
            if (bit < countStartBit || bit >= countEndBit) {
                std::cerr << entityName
                          << " mutation changed bits outside the count\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits == 0u
        || (kind != PolylineKind::Polyface && changedBits != 1u)) {
        std::cerr << "same-width " << entityName
                  << " count mutation was not isolated\n";
        return 7;
    }

    dwgBuffer overLimitInput(overLimit.data(), overLimit.size());
    if (probe.parseDwg(kVersion, &overLimitInput, 0u)
        || overLimitInput.isGood() || probe.handle != 0u
        || probe.flags != 0 || probe.dwgHandleListSize() != 0u
        || probe.dwgSeqEndHandle() != 0u
        || probe.vertexcount != 0 || probe.facecount != 0) {
        std::cerr << "over-limit " << entityName
                  << " count did not refuse and reset\n";
        return 8;
    }

    const std::vector<std::uint8_t> corrected = makePolylineObject(2u, kind);
    dwgBuffer retryInput(corrected.data(), corrected.size());
    if (corrected.empty() || !probe.parseDwg(kVersion, &retryInput, 0u)
        || !retryInput.isGood() || probe.handle != 0x120u
        || probe.flags != expectedFlags
        || probe.dwgHandleListSize() != 2u
        || probe.dwgSeqEndHandle() != 0xa50u
        || (kind == PolylineKind::Mesh
            && (probe.vertexcount != 1 || probe.facecount != 2))
        || (kind == PolylineKind::Polyface
            && (probe.vertexcount != 1 || probe.facecount != 1))) {
        std::cerr << "corrected same-object " << entityName
                  << " retry failed\n";
        return 9;
    }

    std::cout << "AC1021 " << entityName
              << " owned-object count and retry: PASS "
              << "positiveCount=" << positiveCount
              << " mutatedCount=" << kOverLimitOwnedObjectCount
              << " objectBytes=" << maximum.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "expected one security test selector\n";
        return 64;
    }
    const std::string selector(argv[1]);
    if (selector == "--security-owned-count")
        return runOwnedCountCase(PolylineKind::TwoD);
    if (selector == "--security-owned-count-3d")
        return runOwnedCountCase(PolylineKind::ThreeD);
    if (selector == "--security-owned-count-mesh")
        return runOwnedCountCase(PolylineKind::Mesh);
    if (selector == "--security-owned-count-pface")
        return runOwnedCountCase(PolylineKind::Polyface);
    if (selector == "--security-mesh-dimension-truncation")
        return runMeshDimensionTruncationCase();
    std::cerr << "unknown security test selector\n";
    return 64;
}
