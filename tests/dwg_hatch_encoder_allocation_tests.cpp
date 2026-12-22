// SPDX-License-Identifier: GPL-2.0-or-later
// DWG encoder allocation rollback and retry controls.
#include "drw_entities.h"
#include "drw_objects.h"
#include "intern/dwgbufferw.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <string>
#include <type_traits>
#include <vector>

namespace {
std::atomic<long> allocationsBeforeFailure{-1};
std::atomic<unsigned long> failedAllocations{0};

bool failAllocation() noexcept {
    const long remaining = allocationsBeforeFailure.load(
        std::memory_order_relaxed);
    if (remaining < 0)
        return false;
    if (remaining == 0) {
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        failedAllocations.fetch_add(1u, std::memory_order_relaxed);
        return true;
    }
    allocationsBeforeFailure.fetch_sub(1, std::memory_order_relaxed);
    return false;
}

class HatchProbe final : public DRW_Hatch {
public:
    using DRW_Hatch::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class MPolygonProbe final : public DRW_MPolygon {
public:
    using DRW_MPolygon::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class MLeaderProbe final : public DRW_MLeader {
public:
    using DRW_MLeader::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class ArcAlignedTextProbe final : public DRW_ArcAlignedText {
public:
    using DRW_ArcAlignedText::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class LightProbe final : public DRW_Light {
public:
    using DRW_Light::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class SectionObjectProbe final : public DRW_SectionObject {
public:
    using DRW_SectionObject::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class GeoPositionMarkerProbe final : public DRW_GeoPositionMarker {
public:
    using DRW_GeoPositionMarker::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class CameraProbe final : public DRW_Camera {
public:
    using DRW_Camera::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class PlaneSurfaceProbe final : public DRW_PlaneSurface {
public:
    using DRW_Surface::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

class RawPlaneSurfaceProbe final : public DRW_PlaneSurface {
public:
    using DRW_Surface::encodeDwg;
    std::int16_t rawType() const { return oType; }
};

template <class SurfaceType>
class SurfaceSubtypeProbe final : public SurfaceType {
public:
    using DRW_Surface::encodeDwg;
    std::int16_t rawType() const { return this->oType; }
};

using ExtrudedSurfaceProbe = SurfaceSubtypeProbe<DRW_ExtrudedSurface>;
using RevolvedSurfaceProbe = SurfaceSubtypeProbe<DRW_RevolvedSurface>;
using SweptSurfaceProbe = SurfaceSubtypeProbe<DRW_SweptSurface>;
using LoftedSurfaceProbe = SurfaceSubtypeProbe<DRW_LoftedSurface>;
using NurbsSurfaceProbe = SurfaceSubtypeProbe<DRW_NurbsSurface>;

template <class Base>
class EntityProbe final : public Base {
public:
    using BaseType = Base;
    using Base::encodeDwg;
    std::int16_t rawType() const { return this->oType; }
};

template <class T> struct IsEntityProbe : std::false_type {};
template <class T> struct IsEntityProbe<EntityProbe<T>> : std::true_type {};

struct Buffers {
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
};

enum class AliasLayout {
    Separate,
    SharedStringAndHandle,
    BodyAndString,
    BodyAndHandles,
    AllBody
};

void seed(Buffers& buffers) {
    buffers.body.putRawChar8(0xa5u);
    buffers.body.putBit(1u);
    buffers.strings.putRawChar8(0x5au);
    buffers.strings.putBit(0u);
    buffers.handles.putRawChar8(0x3cu);
    buffers.handles.putBit(1u);
}

void route(AliasLayout layout, Buffers& buffers,
           dwgBufferW*& strings, dwgBufferW*& handles) {
    strings = &buffers.strings;
    handles = &buffers.handles;
    switch (layout) {
    case AliasLayout::Separate:
        break;
    case AliasLayout::SharedStringAndHandle:
        handles = strings;
        break;
    case AliasLayout::BodyAndString:
        strings = &buffers.body;
        break;
    case AliasLayout::BodyAndHandles:
        handles = &buffers.body;
        break;
    case AliasLayout::AllBody:
        strings = &buffers.body;
        handles = &buffers.body;
        break;
    }
}

template <class Shape>
Shape makeShape(DRW::Version version) {
    Shape shape;
    shape.handle = 0x40u;
    if constexpr (IsEntityProbe<Shape>::value) {
        using Base = typename Shape::BaseType;
        if constexpr (std::is_same_v<Base, DRW_LWPolyline>) {
            DRW_Vertex2D vertex;
            vertex.x = 1;
            vertex.y = 2;
            shape.addVertex(vertex);
            vertex.x = 3;
            shape.addVertex(vertex);
        } else if constexpr (std::is_same_v<Base, DRW_Block>) {
            shape.name = "BlockName";
        } else if constexpr (std::is_same_v<Base, DRW_Text> ||
                             std::is_same_v<Base, DRW_Attrib> ||
                             std::is_same_v<Base, DRW_Attdef> ||
                             std::is_same_v<Base, DRW_MText>) {
            shape.text = "Allocation retry text with separate string stream";
            shape.height = 1;
            shape.widthscale = 1;
            if constexpr (std::is_same_v<Base, DRW_Attrib> ||
                          std::is_same_v<Base, DRW_Attdef>)
                shape.tag = "TAG";
        } else if constexpr (std::is_same_v<Base, DRW_Ellipse>) {
            shape.basePoint = {1, 2, 3};
            shape.secPoint = {2, 0, 0};
            shape.extPoint = {0, 0, 1};
            shape.ratio = 0.5;
            shape.endparam = 6.283185307179586;
        } else if constexpr (std::is_same_v<Base, DRW_Spline> ||
                             std::is_same_v<Base, DRW_Helix>) {
            shape.degree = 1;
            shape.knotslist = {0, 0, 1, 1};
            shape.controllist.push_back(std::make_shared<DRW_Coord>(0, 0, 0));
            shape.controllist.push_back(std::make_shared<DRW_Coord>(1, 2, 3));
            if constexpr (std::is_same_v<Base, DRW_Helix>) {
                shape.axisVector = {0, 0, 1};
                shape.radius = 2;
                shape.turns = 1;
                shape.turnHeight = 3;
            }
        } else if constexpr (std::is_same_v<Base, DRW_Insert>) {
            shape.name = "BlockName";
        }
    } else if constexpr (std::is_same_v<Shape, MLeaderProbe>) {
        shape.styleHandle.ref = 0x50u;
        shape.leaderLineTypeHandle.ref = 0x51u;
        shape.arrowHeadHandle.ref = 0x52u;
        shape.styleTextStyleHandle.ref = 0x53u;
        DRW_MLeaderRoot root;
        root.connectionPoint = {1.0, 2.0, 3.0};
        root.direction = {0.0, 1.0, 0.0};
        root.leaderIndex = 1;
        DRW_MLeaderLeaderLine line;
        line.points.emplace_back(4.0, 5.0, 6.0);
        line.leaderLineIndex = 2;
        line.lineTypeHandle.ref = 0x55u;
        line.arrowHandle.ref = 0x56u;
        root.leaderLines.push_back(line);
        shape.context.roots.push_back(root);
    } else if constexpr (std::is_same_v<Shape, CameraProbe>) {
        shape.m_viewHandle = 0x50u;
    } else if constexpr (std::is_same_v<Shape, PlaneSurfaceProbe>) {
        shape.setDwgClassNum(DRW_PlaneSurface::kDwgClassNum);
        shape.uIsolines = 4;
        shape.vIsolines = 6;
    } else if constexpr (std::is_same_v<Shape, RawPlaneSurfaceProbe>) {
        shape.setDwgClassNum(DRW_PlaneSurface::kDwgClassNum);
        shape.hasRawDwgBody = true;
        shape.rawDwgBodyVersion = version;
        shape.rawDwgBodyBitSize = 13u;
        shape.rawAcisData = {0xA5u, 0x1Fu};
    } else if constexpr (std::is_same_v<Shape, ExtrudedSurfaceProbe>) {
        shape.setDwgClassNum(DRW_ExtrudedSurface::kDwgClassNum);
        shape.uIsolines = 4;
        shape.vIsolines = 5;
        shape.sweepVector = {0.0, 0.0, 1.0};
        shape.referenceVector = {1.0, 0.0, 0.0};
        shape.scaleFactor = 1.25;
    } else if constexpr (std::is_same_v<Shape, RevolvedSurfaceProbe>) {
        shape.setDwgClassNum(DRW_RevolvedSurface::kDwgClassNum);
        shape.classId = 10;
        shape.modelerFormatVersion = 1;
        shape.axisPoint = {1.0, 2.0, 3.0};
        shape.axisVector = {0.0, 0.0, 1.0};
        shape.revolveAngle = 1.5;
    } else if constexpr (std::is_same_v<Shape, SweptSurfaceProbe>) {
        shape.setDwgClassNum(DRW_SweptSurface::kDwgClassNum);
        shape.modelerFormatVersion = 1;
        shape.sweepEntityId = 4u;
        shape.sweepData = {0x01u, 0xA5u};
        shape.pathEntityId = 5u;
        shape.pathData = {0xFEu, 0x7Fu};
        shape.referenceVector = {1.0, 2.0, 3.0};
        shape.scaleFactor = 1.1;
    } else if constexpr (std::is_same_v<Shape, LoftedSurfaceProbe>) {
        shape.setDwgClassNum(DRW_LoftedSurface::kDwgClassNum);
        shape.modelerFormatVersion = 1;
        shape.numCrossSections = 1;
        shape.numGuideCurves = 1;
        shape.crossSectionHandles = {0x61u};
        shape.guideCurveHandles = {0x62u};
        shape.pathCurveHandle = 0x63u;
    } else if constexpr (std::is_same_v<Shape, NurbsSurfaceProbe>) {
        shape.setDwgClassNum(DRW_NurbsSurface::kDwgClassNum);
        shape.uIsolines = 12;
        shape.vIsolines = 13;
        if (version >= DRW::AC1027) {
            shape.short170 = 14;
            shape.cvHullDisplay = true;
            shape.uvec1 = {1.0, 0.0, 0.0};
            shape.vvec1 = {0.0, 1.0, 0.0};
            shape.uvec2 = {2.0, 0.0, 0.0};
            shape.vvec2 = {0.0, 2.0, 0.0};
        }
    } else if constexpr (std::is_same_v<Shape, GeoPositionMarkerProbe>) {
        shape.m_classVersion = 2u;
        shape.m_position = {1.0, 2.0, 3.0};
        shape.m_radius = 2.5;
        shape.m_notes = "AllocationRetryGeoPositionMarker";
        shape.m_landingGap = 0.5;
        shape.m_mtextVisible = true;
        shape.m_textAlignment = 3u;
        shape.m_enableFrameText = version >= DRW::AC1032;
        shape.mtext = std::make_unique<DRW_MText>();
        shape.mtext->text = "embedded allocation retry marker";
        shape.mtext->height = 0.75;
    } else if constexpr (std::is_same_v<Shape, ArcAlignedTextProbe>) {
        shape.m_center = {1.0, 2.0, 0.0};
        shape.m_radius = 12.5;
        shape.m_startAngle = 0.25;
        shape.m_endAngle = 2.5;
        shape.m_textSize = "2.5";
        shape.m_xScale = "0.9";
        shape.m_charSpacing = "1.1";
        shape.m_fontName = "txt";
        shape.m_bigFontName = "bigfont";
        shape.text = "ARC ALIGNED TRANSACTION";
        shape.m_arcHandle = 0x57u;
    } else if constexpr (std::is_same_v<Shape, LightProbe>) {
        shape.m_classVersion = 2u;
        shape.m_name = "AllocationRetryLight";
        shape.m_type = 1u;
        shape.m_status = true;
        shape.m_color = 256u;
        shape.m_colorMethod = 0xC0u;
        shape.m_colorDwgMetadataPresent = true;
        shape.m_plotGlyph = true;
        shape.m_intensity = 1.75;
        shape.m_position = {1.0, 2.0, 3.0};
        shape.m_target = {4.0, 5.0, 6.0};
    } else if constexpr (std::is_same_v<Shape, SectionObjectProbe>) {
        shape.m_state = 3u;
        shape.m_flags = 5u;
        shape.m_name = "AllocationRetrySection";
        shape.m_vertDir = {0.0, 0.0, 1.0};
        shape.m_topHeight = 8.0;
        shape.m_bottomHeight = -2.0;
        shape.m_indicatorColor = 7u;
        shape.m_verts = {{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}};
        shape.m_blVerts = {{-1.0, -2.0, -3.0}};
        shape.m_sectionSettingsHandle = 0x61u;
    } else {
        shape.name = "ANSI31";
        shape.solid = false;
        shape.associative = true;
        shape.angle = 17.0 / ARAD;
        shape.scale = 0.75;

        if constexpr (std::is_same_v<Shape, HatchProbe>) {
            shape.pixelSize = 2.5;
            shape.seedPoints = {{1.0, 2.0, 0.0}, {3.0, 4.0, 0.0}};
        } else {
            shape.fillColorAci = 42;
            shape.xDirX = 1.0;
            shape.xDirY = 0.0;
            shape.degenerateLoops = 1;
        }

        DRW_Hatch::PatternLine pattern;
        pattern.angle = 30.0 / ARAD;
        pattern.baseX = 0.25;
        pattern.baseY = 0.5;
        pattern.offsetX = 0.75;
        pattern.offsetY = 1.0;
        pattern.dashList = {1.0, -0.25, 0.5};
        shape.patternLines.push_back(pattern);

        auto loop = std::make_shared<DRW_HatchLoop>(4);
        auto line = std::make_shared<DRW_Line>();
        line->basePoint = {0.0, 0.0, 0.0};
        line->secPoint = {10.0, 0.0, 0.0};
        loop->objlist.push_back(line);
        loop->m_boundaryHandles = {0x60u};
        loop->update();
        shape.appendLoop(loop);
    }
    return shape;
}

bool sameBuffers(const Buffers& left, const Buffers& right) {
    return left.body.data() == right.body.data()
        && left.body.bitPos() == right.body.bitPos()
        && left.strings.data() == right.strings.data()
        && left.strings.bitPos() == right.strings.bitPos()
        && left.handles.data() == right.handles.data()
        && left.handles.bitPos() == right.handles.bitPos();
}

template <class Shape>
bool encode(DRW::Version version, Shape& shape, AliasLayout layout,
            Buffers& buffers) {
    dwgBufferW* strings = nullptr;
    dwgBufferW* handles = nullptr;
    route(layout, buffers, strings, handles);
    return shape.encodeDwg(version, &buffers.body, 0u, strings, handles);
}

template<class Shape>
bool checkSurfaceRefusal(DRW::Version version, AliasLayout layout, Shape invalid,
                         const char* field) {
    auto valid = makeShape<Shape>(version);
    Buffers expected;
    seed(expected);
    if (!encode(version, valid, layout, expected))
        return false;
    Buffers output;
    seed(output);
    const Buffers before = output;
    const auto handle = invalid.handle;
    const auto type = invalid.rawType();
    if (encode(version, invalid, layout, output) || !sameBuffers(output, before)
        || invalid.handle != handle || invalid.rawType() != type) {
        std::cerr << "lossy DWG surface write for " << field << '\n';
        return false;
    }
    invalid = makeShape<Shape>(version);
    return encode(version, invalid, layout, output) && sameBuffers(output, expected);
}

bool checkSurfaceFields(DRW::Version version, AliasLayout layout) {
    const auto reject = [=](const auto& shape, const char* field) {
        return checkSurfaceRefusal(version, layout, shape, field);
    };
    auto extruded = makeShape<ExtrudedSurfaceProbe>(version);
    auto revolved = makeShape<RevolvedSurfaceProbe>(version);
    auto swept = makeShape<SweptSurfaceProbe>(version);
    auto lofted = makeShape<LoftedSurfaceProbe>(version);
    auto nurbs = makeShape<NurbsSurfaceProbe>(version);
    extruded.classId = 12;
    if (!reject(extruded, "extruded entity ID")) return false;
    extruded.classId = 0;
    extruded.dxfBinaryData = {0xBE, 0xEF};
    if (!reject(extruded, "extruded binary data")) return false;
    extruded.dxfBinaryData.clear();
    extruded.modelerFormatVersion = 1;
    if (!reject(extruded, "extruded modeler version")) return false;
    revolved.classId = 11;
    if (!reject(revolved, "revolved class version")) return false;
    revolved.classId = 0;
    revolved.dxfBinaryData = {0xCA, 0xFE};
    if (!reject(revolved, "revolved binary data")) return false;
    swept.sweepEntityTransformed[3] = 6.25;
    if (!reject(swept, "additional sweep transform")) return false;
    swept.sweepEntityTransformed[3] = 0;
    swept.pathEntityTransformed[3] = 7.25;
    if (!reject(swept, "additional path transform")) return false;
    lofted.dxfReferenceData.emplace_back(90, std::int32_t{2});
    lofted.dxfReferenceData.emplace_back(310, std::vector<std::uint8_t>{0xBE, 0xEF});
    if (!reject(lofted, "loft reference tokens")) return false;
    nurbs.modelerFormatVersion = 1;
    if (!reject(nurbs, "NURBS modeler version")) return false;
    if (version >= DRW::AC1027)
        return true;
    for (int field = 0; field < 6; ++field) {
        auto shape = makeShape<NurbsSurfaceProbe>(version);
        if (field == 0) shape.short170 = 14;
        if (field == 1) shape.cvHullDisplay = true;
        if (field == 2) shape.uvec1.x = 1.0;
        if (field == 3) shape.vvec1.y = 1.0;
        if (field == 4) shape.uvec2.z = 2.0;
        if (field == 5) shape.vvec2.x = 2.0;
        if (!reject(shape, "legacy NURBS tail"))
            return false;
    }
    return true;
}

template <class Shape>
bool sweep(DRW::Version version, AliasLayout layout,
           std::int16_t expectedType, unsigned long& reachedFailures) {
    Shape clean = makeShape<Shape>(version);
    Buffers cleanBuffers;
    seed(cleanBuffers);
    if (!encode(version, clean, layout, cleanBuffers)
        || clean.rawType() != expectedType) {
        std::cerr << "clean entity encoding failed for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }

    bool reachedSuccess = false;
    for (long failIndex = 0; failIndex < 128; ++failIndex) {
        Shape shape = makeShape<Shape>(version);
        Buffers buffers;
        seed(buffers);
        const Buffers before = buffers;
        const auto oldType = shape.rawType();
        const auto oldHandle = shape.handle;
        const auto failuresBefore = failedAllocations.load(
            std::memory_order_relaxed);

        allocationsBeforeFailure.store(failIndex,
                                       std::memory_order_relaxed);
        const bool encoded = encode(version, shape, layout, buffers);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);

        if (encoded) {
            if (!sameBuffers(buffers, cleanBuffers)
                || shape.rawType() != clean.rawType()
                || shape.handle != clean.handle) {
                std::cerr << "entity output differs after allocation sweep\n";
                return false;
            }
            reachedFailures = static_cast<unsigned long>(failIndex);
            reachedSuccess = true;
            break;
        }

        if (failedAllocations.load(std::memory_order_relaxed)
                == failuresBefore
            || !sameBuffers(buffers, before)
            || shape.rawType() != oldType || shape.handle != oldHandle) {
            std::cerr << "entity allocation failure did not roll back\n";
            return false;
        }

        // Same object, same buffers, corrected retry must reproduce clean bytes.
        if (!encode(version, shape, layout, buffers)
            || !sameBuffers(buffers, cleanBuffers)
            || shape.rawType() != clean.rawType()
            || shape.handle != clean.handle) {
            std::cerr << "entity same-object retry failed\n";
            return false;
        }
    }
    if (!reachedSuccess) {
        std::cerr << "HATCH allocation sweep did not reach clean success\n";
        return false;
    }
    return true;
}
} // namespace

void* operator new(std::size_t size) {
    if (failAllocation())
        throw std::bad_alloc();
    if (void* memory = std::malloc(size == 0u ? 1u : size))
        return memory;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    if (failAllocation())
        throw std::bad_alloc();
    if (void* memory = std::malloc(size == 0u ? 1u : size))
        return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

template <class Base>
bool sweepEntity(std::int16_t expected, unsigned long& total, std::uint64_t& digest) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : {AliasLayout::Separate, AliasLayout::SharedStringAndHandle,
                                  AliasLayout::BodyAndString, AliasLayout::BodyAndHandles,
                                  AliasLayout::AllBody}) {
            auto shape = makeShape<EntityProbe<Base>>(version);
            Buffers clean;
            seed(clean);
            if (!encode(version, shape, layout, clean))
                return false;
            const auto mix = [&digest](std::uint64_t value) {
                digest ^= value;
                digest *= 1099511628211ULL;
            };
            mix(static_cast<std::uint16_t>(shape.rawType()));
            for (const auto* stream : {&clean.body, &clean.strings, &clean.handles}) {
                mix(stream->bitPos());
                for (const auto byte : stream->data())
                    mix(byte);
            }
            unsigned long failures = 0;
            if (!sweep<EntityProbe<Base>>(version, layout, expected, failures)) {
                std::cerr << "failed entity type " << expected << '\n';
                return false;
            }
            total += failures;
        }
    }
    return true;
}

template <class Base>
class ObjectProbe final : public Base {
public:
    ObjectProbe() { this->numReactors = 1; this->xDictFlag = 0; }
    std::int16_t rawType() const { return static_cast<std::int16_t>(this->tType); }
    bool encodeDwg(DRW::Version version, dwgBufferW* body, std::uint32_t,
                   dwgBufferW* strings, dwgBufferW* handles) const {
        if constexpr (std::is_same_v<Base, DRW_AcDbPlaceholder>)
            return Base::encodeDwg(version, body, handles);
        else
            return Base::encodeDwg(version, body, strings, handles);
    }
};

template <class Base>
void configureObject(ObjectProbe<Base>& object) {
    object.handle = 0x40;
    object.parentHandle = 0x41;
    object.reactorHandles = {0x42};
    if constexpr (std::is_same_v<Base, DRW_VbaProject>) {
        object.m_data = {1, 2, 3, 4}; object.m_dataSize = 4;
    } else if constexpr (std::is_same_v<Base, DRW_IDBuffer>) {
        object.objIds = {0x60, 0x61};
    } else if constexpr (std::is_same_v<Base, DRW_LayerIndex>) {
        DRW_LayerIndexEntry entry;
        entry.indexLong = 1; entry.name = "layer index"; entry.entryHandle = 0x60;
        object.entries.push_back(entry);
    } else if constexpr (std::is_same_v<Base, DRW_GeoData>) {
        object.m_version = 2; object.m_hostBlockHandle = 0x61;
        object.m_coordinateSystemDefinition = "sample CRS";
    } else if constexpr (std::is_same_v<Base, DRW_UnderlayDefinition>) {
        object.filename = "sample.pdf"; object.sheetName = "Sheet 1";
    } else if constexpr (std::is_same_v<Base, DRW_PointCloudDef>) {
        object.m_sourceFilename = "scan.rcp"; object.m_pointCount = 17;
        object.m_isLoaded = true;
        object.m_extentsMin = {1, 2, 3}; object.m_extentsMax = {4, 5, 6};
    } else if constexpr (std::is_same_v<Base, DRW_NavisworksModelDef>) {
        object.m_path = "model.nwd"; object.m_flags = 1; object.m_status = true;
        object.m_minExtent = {1, 2, 3}; object.m_maxExtent = {4, 5, 6};
    }
}

template <class Base>
bool sweepObject(unsigned long& failures, std::uint64_t& digest) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : {AliasLayout::Separate, AliasLayout::SharedStringAndHandle,
                                  AliasLayout::BodyAndString, AliasLayout::BodyAndHandles,
                                  AliasLayout::AllBody}) {
            ObjectProbe<Base> clean;
            configureObject(clean);
            Buffers expected;
            seed(expected);
            if (!encode(version, clean, layout, expected))
                return false;
            const auto mix = [&digest](std::uint64_t value) {
                digest ^= value; digest *= 1099511628211ULL;
            };
            mix(static_cast<std::uint16_t>(clean.rawType()));
            for (const auto* stream : {&expected.body, &expected.strings, &expected.handles}) {
                mix(stream->bitPos());
                for (const auto byte : stream->data())
                    mix(byte);
            }
            bool success = false;
            for (long index = 0; index < 128; ++index) {
                ObjectProbe<Base> object;
                configureObject(object);
                Buffers buffers;
                seed(buffers);
                const Buffers before = buffers;
                const auto oldType = object.rawType();
                const auto oldHandle = object.handle;
                const auto oldFailures = failedAllocations.load();
                allocationsBeforeFailure.store(index);
                const bool encoded = encode(version, object, layout, buffers);
                allocationsBeforeFailure.store(-1);
                if (encoded) {
                    if (!sameBuffers(buffers, expected))
                        return false;
                    success = true;
                    break;
                }
                if (failedAllocations.load() == oldFailures || !sameBuffers(buffers, before)
                    || object.rawType() != oldType || object.handle != oldHandle
                    || !encode(version, object, layout, buffers) || !sameBuffers(buffers, expected))
                    return false;
                ++failures;
            }
            if (!success)
                return false;
        }
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--staged-objects") {
        unsigned long failures = 0;
        std::uint64_t digest = 1469598103934665603ULL;
        if (!sweepObject<DRW_VbaProject>(failures, digest)
            || !sweepObject<DRW_IDBuffer>(failures, digest)
            || !sweepObject<DRW_LayerIndex>(failures, digest)
            || !sweepObject<DRW_SpatialIndex>(failures, digest)
            || !sweepObject<DRW_AcDbPlaceholder>(failures, digest)
            || !sweepObject<DRW_UnderlayDefinition>(failures, digest)
            || !sweepObject<DRW_LightList>(failures, digest)
            || !sweepObject<DRW_MLeaderStyle>(failures, digest)
            || !sweepObject<DRW_MLineStyle>(failures, digest)
            || !sweepObject<DRW_PointCloudDef>(failures, digest)
            || !sweepObject<DRW_NavisworksModelDef>(failures, digest)
            || !sweepObject<DRW_PointCloudColorMap>(failures, digest)
            || !sweepObject<DRW_SunStudy>(failures, digest)
            || !sweepObject<DRW_GeoData>(failures, digest) || failures == 0)
            return 1;
        // Bytes and cursor positions recorded before the shared staging refactor.
        if (digest != 14612342393975416908ULL) {
            std::cerr << "Staged object output changed: " << digest << '\n';
            return 1;
        }
        std::cout << "Staged object allocation rollback/retry passed: " << failures
                  << " digest=" << digest << '\n';
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--staged-entities") {
        unsigned long total = 0;
        std::uint64_t digest = 1469598103934665603ULL;
        if (!sweepEntity<DRW_LWPolyline>(77, total, digest)
            || !sweepEntity<DRW_Block>(4, total, digest)
            || !sweepEntity<DRW_Text>(1, total, digest)
            || !sweepEntity<DRW_Ellipse>(35, total, digest)
            || !sweepEntity<DRW_Attrib>(2, total, digest)
            || !sweepEntity<DRW_Attdef>(3, total, digest)
            || !sweepEntity<DRW_3DLine>(562, total, digest)
            || !sweepEntity<DRW_Spline>(36, total, digest)
            || !sweepEntity<DRW_Helix>(503, total, digest)
            || !sweepEntity<DRW_MText>(44, total, digest)
            || !sweepEntity<DRW_Insert>(7, total, digest) || total == 0)
            return 1;
        std::cout << "Staged entity allocation rollback/retry passed: " << total
                  << " digest=" << digest << '\n';
        return 0;
    }

    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018,
        DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const AliasLayout layouts[] = {AliasLayout::Separate,
        AliasLayout::SharedStringAndHandle, AliasLayout::BodyAndString,
        AliasLayout::BodyAndHandles, AliasLayout::AllBody};
    unsigned long totalReachedFailures = 0u;
    for (const auto version : versions) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<HatchProbe>(version, layout, 78, reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
            if (!sweep<MPolygonProbe>(version, layout,
                                     DRW_MPolygon::kDwgClassNum,
                                     reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version :
         {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<PlaneSurfaceProbe>(version, layout, 535,
                                          reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version :
         {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<RawPlaneSurfaceProbe>(version, layout, 535,
                                             reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version :
         {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<ExtrudedSurfaceProbe>(version, layout, 521,
                                             reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
            if (!sweep<RevolvedSurfaceProbe>(version, layout, 531,
                                             reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
            if (!sweep<SweptSurfaceProbe>(version, layout, 533,
                                          reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
            if (!sweep<LoftedSurfaceProbe>(version, layout, 529,
                                           reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
            if (!checkSurfaceFields(version, layout))
                return 1;
            if (!sweep<NurbsSurfaceProbe>(version, layout, 537,
                                          reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version :
         {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<LightProbe>(version, layout, 502, reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version :
         {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<SectionObjectProbe>(version, layout, 564,
                                           reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version : {DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<GeoPositionMarkerProbe>(version, layout, 1164,
                                               reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const auto version : versions) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<CameraProbe>(version, layout, 542,
                                   reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const auto version : versions) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<ArcAlignedTextProbe>(version, layout, 522,
                                           reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    for (const DRW::Version version :
         {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto layout : layouts) {
            unsigned long reachedFailures = 0u;
            if (!sweep<MLeaderProbe>(version, layout, 501, reachedFailures))
                return 1;
            totalReachedFailures += reachedFailures;
        }
    }
    if (failedAllocations.load(std::memory_order_relaxed) == 0u
        || totalReachedFailures == 0u) {
        std::cerr << "HATCH allocation injector did not fire\n";
        return 1;
    }
    std::cout << "HATCH/MPOLYGON/MLEADER/ARCALIGNEDTEXT/LIGHT/SECTIONOBJECT/"
              << "GEOPOSITIONMARKER/CAMERA/ALL-SURFACE-SUBTYPES/RAW-BODY "
              << "DWG encode allocation "
              << "rollback/retry "
              << "passed across " << sizeof(versions) / sizeof(versions[0])
              << " HATCH-family/ARCALIGNEDTEXT versions, 3 MLEADER versions "
              << "and 4 LIGHT/SECTIONOBJECT versions, "
              << sizeof(layouts) / sizeof(layouts[0])
                     * (sizeof(versions) / sizeof(versions[0]) * 4u + 3u
                        + 8u + 2u + 4u + 20u + 4u)
              << " entity/version/layout profiles; " << totalReachedFailures
              << " allocation offsets exercised\n";
    return 0;
}
