/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
class LightListCallbackScope final {
public:
    LightListCallbackScope(LightListResolverContext& context, bool& inspecting,
                           bool& binary, int& ellipseParts,
                           std::vector<DRW_RawDxfSection>& rawSections,
                           std::vector<DRW_Group>& groups) noexcept
        : context(context), inspecting(inspecting), binary(binary), ellipseParts(ellipseParts),
          rawSections(rawSections), groups(groups), wasInspecting(inspecting), wasBinary(binary),
          previousEllipseParts(ellipseParts), rawData(reinterpret_cast<std::uintptr_t>(rawSections.data())),
          rawSize(rawSections.size()), rawCapacity(rawSections.capacity()),
          groupData(reinterpret_cast<std::uintptr_t>(groups.data())),
          groupSize(groups.size()), groupCapacity(groups.capacity()) {
        context.resolving = true;
        // Existing inline preflightDxfSetup() sees this even in old clients.
        inspecting = true;
    }
    ~LightListCallbackScope() noexcept {
        if (binary != wasBinary || ellipseParts != previousEllipseParts
            || reinterpret_cast<std::uintptr_t>(rawSections.data()) != rawData || rawSections.size() != rawSize
            || rawSections.capacity() != rawCapacity
            || reinterpret_cast<std::uintptr_t>(groups.data()) != groupData
            || groups.size() != groupSize || groups.capacity() != groupCapacity) context.failed = true;
        binary = wasBinary;
        ellipseParts = previousEllipseParts;
        inspecting = wasInspecting;
        context.resolving = false;
    }
    LightListCallbackScope(const LightListCallbackScope&) = delete;
    LightListCallbackScope& operator=(const LightListCallbackScope&) = delete;
private:
    LightListResolverContext& context;
    bool& inspecting;
    bool& binary;
    int& ellipseParts;
    std::vector<DRW_RawDxfSection>& rawSections;
    std::vector<DRW_Group>& groups;
    bool wasInspecting;
    bool wasBinary;
    int previousEllipseParts;
    std::uintptr_t rawData;
    std::size_t rawSize;
    std::size_t rawCapacity;
    std::uintptr_t groupData;
    std::size_t groupSize;
    std::size_t groupCapacity;
};
}

namespace {
class LightPreviewResolverScope final {
public:
    explicit LightPreviewResolverScope(const dxfRW* writer) noexcept {
        for (auto* scope = lightPreviewContext; scope != nullptr; scope = scope->previous) {
            if (scope->writer == writer && scope->approved) {
                selected = scope;
                previous = scope->resolving;
                scope->resolving = true;
                break;
            }
        }
    }
    ~LightPreviewResolverScope() noexcept { if (selected) selected->resolving = previous; }
    LightPreviewResolverScope(const LightPreviewResolverScope&) = delete;
    LightPreviewResolverScope& operator=(const LightPreviewResolverScope&) = delete;
private:
    LightPreviewContext* selected = nullptr;
    bool previous = false;
};
}

namespace {
void writeDxfSplineBody(dxfWriter *writer, DRW_Spline *ent);
}

namespace {
void writeDxfSplineBody(dxfWriter *writer, DRW_Spline *ent){
    // DXF omits the normal for nonplanar splines; the conventional planar
    // default is (0,0,1), which is also omitted.
    if ((ent->normalVec.x != 0.0 || ent->normalVec.y != 0.0
         || ent->normalVec.z != 0.0)
        && (ent->normalVec.x != 0.0 || ent->normalVec.y != 0.0
            || ent->normalVec.z != 1.0)) {
        writer->writeDouble(210, ent->normalVec.x);
        writer->writeDouble(220, ent->normalVec.y);
        writer->writeDouble(230, ent->normalVec.z);
    }
    int flags = ent->flags;
    if (std::any_of(ent->weightlist.begin(), ent->weightlist.end(),
                    [](double weight) { return weight != 1.0; })) {
        flags |= 0x04;
    }
    writer->writeInt16(70, flags);
    writer->writeInt16(71, ent->degree);
    writer->writeInt16(72, static_cast<int>(ent->knotslist.size()));
    writer->writeInt16(73, static_cast<int>(ent->controllist.size()));
    writer->writeInt16(74, static_cast<int>(ent->fitlist.size()));
    writer->writeDouble(42, ent->tolknot);
    writer->writeDouble(43, ent->tolcontrol);
    writer->writeDouble(44, ent->tolfit);
    for (double k : ent->knotslist)
        writer->writeDouble(40, k);
    // Control points with interleaved weights (when present)
    for (std::size_t i = 0; i < ent->controllist.size(); ++i) {
        const auto& crd = ent->controllist[i];
        writer->writeDouble(10, crd->x);
        writer->writeDouble(20, crd->y);
        writer->writeDouble(30, crd->z);
        if (i < ent->weightlist.size())
            writer->writeDouble(41, ent->weightlist[i]);
    }
    for (const auto& crd : ent->fitlist) {
        writer->writeDouble(11, crd->x);
        writer->writeDouble(21, crd->y);
        writer->writeDouble(31, crd->z);
    }
    // Start/end tangent vectors (fit-point splines, codes 12/22/32 and 13/23/33)
    if (ent->tgStart.x != 0.0 || ent->tgStart.y != 0.0 || ent->tgStart.z != 0.0) {
        writer->writeDouble(12, ent->tgStart.x);
        writer->writeDouble(22, ent->tgStart.y);
        writer->writeDouble(32, ent->tgStart.z);
    }
    if (ent->tgEnd.x != 0.0 || ent->tgEnd.y != 0.0 || ent->tgEnd.z != 0.0) {
        writer->writeDouble(13, ent->tgEnd.x);
        writer->writeDouble(23, ent->tgEnd.y);
        writer->writeDouble(33, ent->tgEnd.z);
    }
}
}

bool dxfRW::bindSourceBlockEndHandle(const DRW_Block *footer,
                                     std::uint32_t emittedHandle) {
    if (footer == nullptr || footer->handle == 0
        || footer->handle == DRW::NoHandle)
        return true;

    const std::uint32_t sourceHandle = footer->handle;
    const auto reject = [this, sourceHandle](const char *message) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Blocks,
            DRW::OperationCause::ValidationFailure,
            "dxf-block-end-source-identity", message, 0, false,
            sourceHandle, true);
        m_writeError = true;
        return false;
    };
    if (emittedHandle == 0 || emittedHandle == DRW::NoHandle)
        return reject("source ENDBLK has no valid emitted handle");
    if (m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0)
        return reject("source ENDBLK identity is ambiguous or already emitted");
    if (!bindSourceEntityHandle(sourceHandle, emittedHandle))
        return reject("source ENDBLK identity conflicts with an existing binding");
    if (remapObjectHandle(sourceHandle) != emittedHandle)
        return reject("source ENDBLK identity is shadowed by another handle remap");

    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0) {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::WrittenSourceEntityHandleInsert,
            {}, sourceHandle, 0, false});
    }
    try {
        const auto inserted =
            m_writingContext.writtenSourceEntityHandles.insert(sourceHandle);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            return reject("source ENDBLK identity was already emitted");
        }
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        throw;
    }
    return true;
}

bool dxfRW::bindSourceBlockBeginHandle(const DRW_Block *block,
                                       std::uint32_t emittedHandle) {
    if (block == nullptr || block->handle == 0
        || block->handle == DRW::NoHandle)
        return true;

    const std::uint32_t sourceHandle = block->handle;
    const auto reject = [this, sourceHandle](const char *message) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Blocks,
            DRW::OperationCause::ValidationFailure,
            "dxf-block-begin-source-identity", message, 0, false,
            sourceHandle, true);
        m_writeError = true;
        return false;
    };
    if (emittedHandle == 0 || emittedHandle == DRW::NoHandle)
        return reject("source BLOCK has no valid emitted handle");
    if (m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0)
        return reject("source BLOCK identity is ambiguous or already emitted");
    if (!bindSourceEntityHandle(sourceHandle, emittedHandle))
        return reject("source BLOCK identity conflicts with an existing binding");
    if (remapObjectHandle(sourceHandle) != emittedHandle)
        return reject("source BLOCK identity is shadowed by another handle remap");

    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0) {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::WrittenSourceEntityHandleInsert,
            {}, sourceHandle, 0, false});
    }
    try {
        const auto inserted =
            m_writingContext.writtenSourceEntityHandles.insert(sourceHandle);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            return reject("source BLOCK identity was already emitted");
        }
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        throw;
    }
    return true;
}

bool dxfRW::validateSourceBlockEndOwner(
        const DRW_Block *footer, std::uint32_t emittedOwnerHandle) {
    if (footer == nullptr || version <= DRW::AC1014
        || footer->parentHandle == DRW::NoHandle)
        return true;

    const std::uint32_t sourceOwnerHandle = footer->parentHandle;
    const std::uint32_t remappedOwnerHandle =
        remapObjectHandle(sourceOwnerHandle);
    if (emittedOwnerHandle != 0
        && emittedOwnerHandle != DRW::NoHandle
        && remappedOwnerHandle == emittedOwnerHandle)
        return true;

    recordOperationDiagnostic(
        DRW::OperationPhase::Blocks,
        DRW::OperationCause::ValidationFailure,
        "dxf-block-end-source-owner",
        "source ENDBLK owner does not resolve to its emitted BLOCK_RECORD",
        0, false, sourceOwnerHandle, true);
    m_writeError = true;
    return false;
}

std::uint32_t dxfRW::remapObjectHandle(std::uint32_t handle) const noexcept {
    const auto structural = m_handleRemap.find(handle);
    if (structural != m_handleRemap.end())
        return structural->second;
    const auto sourceBlockRecord = m_sourceBlockRecordHandles.find(handle);
    if (sourceBlockRecord != m_sourceBlockRecordHandles.end())
        return sourceBlockRecord->second;
    const auto blockRecord = m_dxfWriteHandleRemap.find(handle);
    if (blockRecord != m_dxfWriteHandleRemap.end())
        return blockRecord->second;
    const auto table =
        m_writingContext.sourceHandleToWrittenTableMap.find(handle);
    if (table != m_writingContext.sourceHandleToWrittenTableMap.end())
        return table->second;
    const auto object =
        m_writingContext.sourceHandleToWrittenObjectMap.find(handle);
    if (object != m_writingContext.sourceHandleToWrittenObjectMap.end())
        return object->second;
    const auto group = m_plannedDxfGroupSourceHandles.find(handle);
    if (group != m_plannedDxfGroupSourceHandles.end())
        return group->second;
    const auto image = m_plannedImageSourceHandles.find(handle);
    if (image != m_plannedImageSourceHandles.end())
        return image->second;
    const auto source = m_writingContext.sourceHandleToMintedMap.find(handle);
    return source == m_writingContext.sourceHandleToMintedMap.end()
        ? handle : source->second;
}

std::uint32_t dxfRW::resolveReference(std::uint32_t handle) const {
    if (handle == 0 || !m_referenceResolver)
        return handle;
    LightPreviewResolverScope lightScope(this);
    auto* lightListScope = findLightListResolver(this);
    if (!lightListScope)
        return m_referenceResolver(handle);
    if (lightListScope->resolving || lightListScope->failed) {
        lightListScope->failed = true;
        return 0u;
    }
    std::uint32_t result = 0u;
    {
        auto* self = const_cast<dxfRW*>(this);
        LightListCallbackScope callback(*lightListScope, self->m_dxfWriteInspecting,
                                        self->binFile, self->elParts,
                                        self->m_rawDxfSections, self->m_groups);
        result = m_referenceResolver(handle);
    }
    if (lightListScope->failed) return 0u;
    const auto inserted = lightListScope->resolved.emplace(handle, result);
    if (!inserted.second && inserted.first->second != result) {
        lightListScope->failed = true;
        return 0u;
    }
    return result;
}

bool dxfRW::writePoint(DRW_Point *ent) {
    // POINT is a common public base class. Preserve modeled derived entities
    // instead of silently serializing only their base point.
    if (ent != nullptr) {
        if (auto* line = dynamic_cast<DRW_Line*>(ent))
            return writeLine(line);
        if (auto* circle = dynamic_cast<DRW_Circle*>(ent))
            return writeCircle(circle);
        const auto& type = typeid(*ent);
        if (type == typeid(DRW_Table))
            return ent->eType == DRW::TABLE
                ? writeTable(static_cast<DRW_Table*>(ent))
                : rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_Insert))
            return ent->eType == DRW::INSERT
                ? writeInsert(static_cast<DRW_Insert*>(ent))
                : rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_Polyline))
            return ent->eType == DRW::POLYLINE
                ? writePolyline(static_cast<DRW_Polyline*>(ent))
                : rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_MPolygon))
            return ent->eType == DRW::MPOLYGON
                ? writeMPolygon(static_cast<DRW_MPolygon*>(ent))
                : rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_Hatch))
            return ent->eType == DRW::HATCH
                ? writeHatch(static_cast<DRW_Hatch*>(ent))
                : rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_Viewport))
            return ent->eType == DRW::VIEWPORT
                ? writeViewport(static_cast<DRW_Viewport*>(ent))
                : rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree");
        if (dynamic_cast<DRW_Block*>(ent) || dynamic_cast<DRW_Vertex*>(ent))
            return rejectDxfWriteWithReason("POINT", "block or vertex context required");
        if (dynamic_cast<DRW_Insert*>(ent) || dynamic_cast<DRW_Polyline*>(ent)
            || dynamic_cast<DRW_Hatch*>(ent) || dynamic_cast<DRW_Viewport*>(ent))
            return rejectDxfWriteWithReason("POINT", "derived subtype is not supported");
        if (ent->eType != DRW::POINT)
            return rejectDxfWriteWithReason("POINT", "runtime type and entity tag disagree or subtype is not supported");
    }
    if (!preflightEntity(ent))
        return false;
    // This writer omits explicit POINT truecolor before R2004. Refuse the
    // selected carrier before emitting the record, including derived points.
    if (version < DRW::AC1018 && ent->color24 >= 0)
        return rejectDxfWriteWithReason("POINT", "truecolor is not preserved by this DXF writer");
    if (version < DRW::AC1018 && !ent->colorName.empty())
        return rejectDxfWriteWithReason("POINT", "color name is not preserved by this DXF writer");
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "POINT");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbPoint");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0) {
        writer->writeDouble(30, ent->basePoint.z);
    }
    if (ent->thickness != 0.0) {
        writer->writeDouble(39, ent->thickness);
    }
    if (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0
        || ent->extPoint.z != 1.0) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    if (ent->xAxisAngle != 0.0)
        writer->writeDouble(50, ent->xAxisAngle * ARAD);  // radians -> DXF degrees (rad * 180/pi)
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (!preflightDxfWrite() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeProxyEntity(DRW_ProxyEntity *ent,
                             std::uint32_t outputClassId) {
    return writeProxyEntity(ent, outputClassId, m_referenceResolver);
}

bool dxfRW::writeProxyEntity(
    DRW_ProxyEntity *ent, std::uint32_t outputClassId,
    const std::function<std::uint32_t(std::uint32_t)>& resolver) {
    if (!preflightEntity(ent))
        return false;
    if (typeid(*ent) != typeid(DRW_ProxyEntity))
        return failDxfWrite();
    struct ResolvedObjectId {
        int dxfCode;
        std::uint32_t handle;
    };
    std::vector<ResolvedObjectId> resolvedObjectIds;
    const std::uint64_t entityBytes =
        (static_cast<std::uint64_t>(ent->m_entityDataBitSize) + 7u) / 8u;
    const bool hasGraphics = hasTypedProxyGraphics(*ent);
    if (version < DRW::AC1018 || outputClassId < 500u
        || outputClassId > static_cast<std::uint32_t>(
                               std::numeric_limits<std::int32_t>::max())
        || !ent->m_hasProxyClassId || ent->m_proxyClassId < 500
        || !ent->m_hasProxyCarrierId
        || ent->m_proxyCarrierId != DRW_ProxyEntity::kDwgType
        || (!ent->m_proxySubclass.empty()
            && ent->m_proxySubclass != "AcDbProxyEntity")
        || !ent->m_hasProxyDrawingFormat
        || ent->m_proxyDrawingFormat > static_cast<std::uint32_t>(
                                          std::numeric_limits<std::int32_t>::max())
        || !ent->m_hasFromDxf || !ent->m_hasEntityDataBitSize
        || entityBytes != ent->m_entityData.size()
        || ent->m_entityData.size() > DRW::kMaxDxfBinaryPayloadBytes
        || ent->m_entityDataBitSize > static_cast<std::uint32_t>(
                                          std::numeric_limits<std::int32_t>::max())
        || ent->m_hasUnknownDataByteSize || !ent->m_unknownData.empty()
        || !ent->reactorHandles.empty()
        || ent->xDictHandle != 0u || !ent->appData.empty()
        || !ent->extData.empty()
        || ent->material != DRW::MaterialByLayer
        || ent->fullVisualStyleHandle != 0u
        || ent->plotStyle != DRW::DefaultPlotStyle
        || (hasGraphics
            && (!ent->m_hasProxyGraphicsByteSize
                || ent->m_proxyGraphicsByteSize
                       != ent->proxyGraphics.size()
                || !ent->proxyGraphicsProvenance().replayAuthorized
                || ent->proxyGraphicsProvenance().sourceVersion != version))
        || (!hasGraphics
            && (ent->numProxyGraph != 0 || !ent->proxyGraphics.empty()))) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "proxy-entity-profile-unqualified",
            "proxy entity has an unresolved class, reference, payload, or version profile",
            0, false, ent->handle, ent->handle != 0u);
        m_writeError = true;
        return false;
    }

    if (!ent->m_objectIdRefs.empty()) {
        const auto failObjectIds = [this, ent]() {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "proxy-entity-object-id-reference",
                "proxy entity object-ID references lack a resolvable "
                "supported role or target",
                0, false, ent->handle, ent->handle != 0u);
            m_writeError = true;
            return false;
        };
        if (!resolver
            || ent->m_objectIdRefs.size() > DRW::kMaxDxfRawRecordGroups
            || ent->m_objectIdRefs.size()
                > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || !DRW::reserve(resolvedObjectIds,
                             static_cast<int>(ent->m_objectIdRefs.size())))
            return failObjectIds();

        try {
            for (const DRW_ProxyObjectIdRef& source :
                 ent->m_objectIdRefs) {
                const int expectedDxfCode =
                    DRW_ProxyObjectIdRef::dxfGroupCodeForDwgHandleCode(
                        source.m_handleCode);
                if (expectedDxfCode < 0
                    || source.m_dxfCode != expectedDxfCode
                    || source.m_handle == 0u
                    || source.m_handle == DRW::NoHandle
                    || source.m_handle
                        > std::numeric_limits<std::uint32_t>::max())
                    return failObjectIds();

                const std::uint32_t emitted = resolver(
                    static_cast<std::uint32_t>(source.m_handle));
                if (m_writeError || emitted == 0u
                    || emitted == DRW::NoHandle)
                    return failObjectIds();
                resolvedObjectIds.push_back({expectedDxfCode, emitted});
            }
        } catch (...) {
            return failObjectIds();
        }
    }

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "ACAD_PROXY_ENTITY")
        || !writeEntity(ent)
        || !writer->writeString(100, "AcDbProxyEntity")
        || !writer->writeInt32(90, DRW_ProxyEntity::kDwgType)
        || !writer->writeInt32(91, static_cast<std::int32_t>(outputClassId))
        || !writer->writeInt32(93,
                               static_cast<std::int32_t>(
                                   ent->m_entityDataBitSize))
        || (!ent->m_entityData.empty()
            && (writeDxfBinaryChunks(writer.get(), ent->m_entityData),
                writer->hasWriteError())))
        return failDxfWrite();

    for (const ResolvedObjectId& reference : resolvedObjectIds) {
        if (!writer->writeString(reference.dxfCode,
                                 toHexStr(reference.handle)))
            return failDxfWrite();
    }
    if (!writer->writeInt32(94, 0)
        || !writer->writeInt32(95,
                               static_cast<std::int32_t>(
                                   ent->m_proxyDrawingFormat))
        || !writer->writeInt16(70, ent->m_fromDxf ? 1 : 0)
        || writer->hasWriteError())
        return failDxfWrite();

    if (!preflightDxfWrite() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeLine(DRW_Line *ent) {
    if (ent != nullptr) {
        const auto& type = typeid(*ent);
        if (type == typeid(DRW_3DLine))
            return ent->eType == DRW::THREEDLINE
                ? write3DLine(static_cast<DRW_3DLine*>(ent))
                : rejectDxfWriteWithReason("LINE", "runtime type and entity tag disagree");
        if (type == typeid(DRW_Ray) || type == typeid(DRW_Xline))
            return writeRay(static_cast<DRW_Ray*>(ent));
        if (type == typeid(DRW_Ellipse))
            return ent->eType == DRW::ELLIPSE
                ? writeEllipse(static_cast<DRW_Ellipse*>(ent))
                : rejectDxfWriteWithReason("LINE", "runtime type and entity tag disagree");
        if (type == typeid(DRW_Trace) || type == typeid(DRW_Solid)
            || type == typeid(DRW_3Dface))
            return writeTrace(static_cast<DRW_Trace*>(ent));
        if (type == typeid(DRW_Text) || type == typeid(DRW_Attrib)
            || type == typeid(DRW_Attdef) || type == typeid(DRW_MText)
            || type == typeid(DRW_RText) || type == typeid(DRW_ArcAlignedText))
            return writeText(static_cast<DRW_Text*>(ent));
        if (type == typeid(DRW_Wipeout)) {
            if (ent->eType != DRW::WIPEOUT)
                return rejectDxfWriteWithReason("LINE", "runtime type and entity tag disagree");
            if (ent->proxyGraphicsProvenance().replayAuthorized)
                return rejectDxfWriteWithReason("LINE", "authorized WIPEOUT preview requires the WIPEOUT entry point");
            return writeWipeout(static_cast<DRW_Wipeout*>(ent));
        }
        // IMAGE requires a separately supplied definition/name; the LINE
        // entry point cannot infer it without losing its image association.
        if (type == typeid(DRW_Image)) {
            if (ent->eType != DRW::IMAGE)
                return rejectDxfWriteWithReason("IMAGE", "runtime type and entity tag disagree");
            return rejectDxfWriteWithReason("IMAGE", "definition and name require the IMAGE entry point");
        }
        if (ent->eType != DRW::LINE)
            return rejectDxfWriteWithReason("LINE", "runtime type and entity tag disagree or subtype is not supported");
    }
    if (!preflightEntity(ent))
        return false;
    // This writer omits explicit LINE truecolor before R2004. Refuse the
    // selected carrier before emitting the record, including derived lines.
    if (version < DRW::AC1018 && ent->color24 >= 0)
        return rejectDxfWriteWithReason("LINE", "truecolor is not preserved by this DXF writer");
    // Group 430 is omitted before AC1018. Do not silently lose a retained
    // LINE color name, including one without an explicit truecolor value.
    if (version < DRW::AC1018 && !ent->colorName.empty())
        return rejectDxfWriteWithReason("LINE", "color name is not preserved by this DXF writer");
    std::uint32_t lineTransparency = 0;
    if (version < DRW::AC1018
        && DRW_Transparency::toDxfGroup440(ent->transparency, lineTransparency)
        && (lineTransparency & DRW_Transparency::kTypeMask) == DRW_Transparency::kDxfAlphaType)
        return rejectDxfWriteWithReason("LINE", "explicit transparency is not retained for this DXF target");
    if ((version == DRW::AC1009 || version == DRW::AC1014)
        && DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight) >= 0)
        return rejectDxfWriteWithReason("LINE", "lineweight is not preserved by this DXF writer");
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "LINE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbLine");
    }
    // thickness(39) — reader + DWG encoder both preserve it; omitting it
    // flattened thick 2.5D profiles on DXF save.
    if (ent->thickness != 0) {
        writer->writeDouble(39, ent->thickness);
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0 || ent->secPoint.z != 0.0) {
        writer->writeDouble(30, ent->basePoint.z);
        writer->writeDouble(11, ent->secPoint.x);
        writer->writeDouble(21, ent->secPoint.y);
        writer->writeDouble(31, ent->secPoint.z);
    } else {
        writer->writeDouble(11, ent->secPoint.x);
        writer->writeDouble(21, ent->secPoint.y);
    }
    // extrusion(210/220/230) — default 0,0,1; reader consumes it. Omitting it
    // re-imported out-of-plane lines in the WCS XY plane.
    DRW_Coord crd = ent->extPoint;
    if (crd.x != 0 || crd.y != 0 || crd.z != 1) {
        writer->writeDouble(210, crd.x);
        writer->writeDouble(220, crd.y);
        writer->writeDouble(230, crd.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::write3DLine(DRW_3DLine *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version < DRW::AC1015)
        return rejectUnsupportedDxfWrite("3DLINE");

    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "3DLINE");
    if (!writeEntity(ent))
        return false;
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    writer->writeDouble(39, ent->thickness);
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeRay(DRW_Ray *ent) {
    if (ent != nullptr && typeid(*ent) == typeid(DRW_Xline))
        return ent->eType == DRW::XLINE
            ? writeXline(static_cast<DRW_Xline*>(ent))
            : rejectDxfWriteWithReason("RAY", "runtime type and entity tag disagree");
    if (ent != nullptr && ent->eType != DRW::RAY)
        return rejectDxfWriteWithReason("RAY", "runtime type and entity tag disagree or subtype is not supported");
    if (!preflightEntity(ent))
        return false;
    if (version == DRW::AC1009)
        return rejectUnsupportedDxfWrite("RAY");
    DRW_Coord crd;
    if (!normalizedDxfInfiniteLineDirection(ent->secPoint, crd))
        return failDxfWrite();
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "RAY");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbRay");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0 || ent->secPoint.z != 0.0) {
        writer->writeDouble(30, ent->basePoint.z);
        writer->writeDouble(11, crd.x);
        writer->writeDouble(21, crd.y);
        writer->writeDouble(31, crd.z);
    } else {
        writer->writeDouble(11, crd.x);
        writer->writeDouble(21, crd.y);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeXline(DRW_Xline *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version == DRW::AC1009)
        return rejectUnsupportedDxfWrite("XLINE");
    DRW_Coord crd;
    if (!normalizedDxfInfiniteLineDirection(ent->secPoint, crd))
        return failDxfWrite();
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "XLINE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbXline");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0 || ent->secPoint.z != 0.0) {
        writer->writeDouble(30, ent->basePoint.z);
        writer->writeDouble(11, crd.x);
        writer->writeDouble(21, crd.y);
        writer->writeDouble(31, crd.z);
    } else {
        writer->writeDouble(11, crd.x);
        writer->writeDouble(21, crd.y);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeCircle(DRW_Circle *ent) {
    if (ent != nullptr && typeid(*ent) == typeid(DRW_Arc))
        return ent->eType == DRW::ARC
            ? writeArc(static_cast<DRW_Arc*>(ent))
            : rejectDxfWriteWithReason("CIRCLE", "runtime type and entity tag disagree");
    if (ent != nullptr && ent->eType != DRW::CIRCLE)
        return rejectDxfWriteWithReason("CIRCLE", "runtime type and entity tag disagree or subtype is not supported");
    if (!preflightEntity(ent))
        return false;
    // This writer omits per-entity linetype scale and visibility in R12.
    if (version == DRW::AC1009 && (ent->ltypeScale != 1.0 || !ent->visible))
        return rejectDxfWriteWithReason("CIRCLE", "linetype scale or visibility is not preserved by this DXF writer");
    if (version < DRW::AC1018 && !ent->colorName.empty())
        return rejectDxfWriteWithReason("CIRCLE", "color name is not preserved by this DXF writer");
    std::uint32_t circleTransparency = 0;
    if (version < DRW::AC1018
        && DRW_Transparency::toDxfGroup440(ent->transparency, circleTransparency)
        && (circleTransparency & DRW_Transparency::kTypeMask) == DRW_Transparency::kDxfAlphaType)
        return rejectDxfWriteWithReason("CIRCLE", "explicit transparency is not retained for this DXF target");
    if ((version == DRW::AC1009 || version == DRW::AC1014)
        && DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight) >= 0)
        return rejectDxfWriteWithReason("CIRCLE", "lineweight is not preserved by this DXF writer");
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "CIRCLE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbCircle");
    }
    if (ent->thickness != 0) {
        writer->writeDouble(39, ent->thickness);
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0) {
        writer->writeDouble(30, ent->basePoint.z);
    }
    writer->writeDouble(40, ent->radious);
    // Extrusion (AcDbCircle subclass) — default 0,0,1. Omitting it flattened
    // non-Z-up circles on DXF export; the reader (DRW_Point::parseCode) already
    // consumes 210/220/230, so this completes the round trip.
    DRW_Coord crd = ent->extPoint;
    if (crd.x != 0 || crd.y != 0 || crd.z != 1) {
        writer->writeDouble(210, crd.x);
        writer->writeDouble(220, crd.y);
        writer->writeDouble(230, crd.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeArc(DRW_Arc *ent) {
    if (!preflightEntity(ent))
        return false;
    // This writer omits explicit ARC truecolor before R2004. Refuse the
    // selected carrier before emitting the record, including derived arcs.
    if (version < DRW::AC1018 && ent->color24 >= 0)
        return rejectDxfWriteWithReason("ARC", "truecolor is not preserved by this DXF writer");
    if (version < DRW::AC1018 && !ent->colorName.empty())
        return rejectDxfWriteWithReason("ARC", "color name is not preserved by this DXF writer");
    std::uint32_t arcTransparency = 0;
    if (version < DRW::AC1018
        && DRW_Transparency::toDxfGroup440(ent->transparency, arcTransparency)
        && (arcTransparency & DRW_Transparency::kTypeMask) == DRW_Transparency::kDxfAlphaType)
        return rejectDxfWriteWithReason("ARC", "explicit transparency is not retained for this DXF target");
    if ((version == DRW::AC1009 || version == DRW::AC1014)
        && DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight) >= 0)
        return rejectDxfWriteWithReason("ARC", "lineweight is not preserved by this DXF writer");
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "ARC");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbCircle");
    }
    // thickness(39) belongs to the AcDbCircle subclass (precedes the AcDbArc
    // marker); reader + DWG encoder preserve it.
    if (ent->thickness != 0) {
        writer->writeDouble(39, ent->thickness);
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0) {
        writer->writeDouble(30, ent->basePoint.z);
    }
    writer->writeDouble(40, ent->radious);
    // Extrusion belongs to the AcDbCircle subclass, so it must precede the
    // AcDbArc marker. Default 0,0,1; reader consumes 210/220/230.
    DRW_Coord crd = ent->extPoint;
    if (crd.x != 0 || crd.y != 0 || crd.z != 1) {
        writer->writeDouble(210, crd.x);
        writer->writeDouble(220, crd.y);
        writer->writeDouble(230, crd.z);
    }
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbArc");
    }
    writer->writeDouble(50, ent->staangle*ARAD);
    writer->writeDouble(51, ent->endangle*ARAD);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeEllipse(DRW_Ellipse *ent){
    if (!preflightEntity(ent))
        return false;
    //verify axis/ratio and params for full ellipse
    DRW_Ellipse normalized = *ent;
    // An explicit adapter opt-in resolves the ambiguity between ordinary
    // DXF CCW wrap and a legacy authored clockwise negative sweep. Do this
    // before axis normalization so the resulting sweep remains positive.
    if (version == DRW::AC1009 && typeid(*ent) == typeid(DRW_Ellipse)
        && ent->isccw == 1
        && dynamic_cast<const DRW_DxfR12CcwEllipseOptIn*>(iface) != nullptr
        && normalized.staparam >= 0.0 && normalized.staparam <= M_PIx2
        && normalized.endparam >= 0.0 && normalized.endparam <= M_PIx2
        && normalized.endparam < normalized.staparam
        // Preserve the canonical reverse full-turn spelling; every other
        // distinct wrapped endpoint describes a partial CCW arc.
        && !(normalized.staparam == M_PIx2 && normalized.endparam == 0.0))
        normalized.endparam += M_PIx2;
    normalized.correctAxis();
    // A failed or nonrepresentable normalization must not be emitted as a
    // superficially valid but geometrically different ellipse.
    if (normalized.ratio > 1.0 || !isValidDxfEllipseGeometry(normalized))
        return failDxfWrite();
    if (version > DRW::AC1009) {
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "ELLIPSE");
        if (!writeEntity(ent))
            return false;
        if (version > DRW::AC1009) {
            writer->writeString(100, "AcDbEllipse");
        }
        writer->writeDouble(10, normalized.basePoint.x);
        writer->writeDouble(20, normalized.basePoint.y);
        writer->writeDouble(30, normalized.basePoint.z);
        writer->writeDouble(11, normalized.secPoint.x);
        writer->writeDouble(21, normalized.secPoint.y);
        writer->writeDouble(31, normalized.secPoint.z);
        writer->writeDouble(40, normalized.ratio);
        writer->writeDouble(41, normalized.staparam);
        writer->writeDouble(42, normalized.endparam);
        // extrusion(210/220/230) — a tilted-plane ellipse loses its orientation
        // (and partial arcs can flip sweep) without it; reader + applyExtrusion
        // depend on it. Default 0,0,1.
        DRW_Coord crd = normalized.extPoint;
        if (crd.x != 0 || crd.y != 0 || crd.z != 1) {
            writer->writeDouble(210, crd.x);
            writer->writeDouble(220, crd.y);
            writer->writeDouble(230, crd.z);
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    } else {
        // Derivation cannot replay an ellipse's opaque caches or modern
        // object/application carriers on a different R12 entity. Keep that
        // loss observable instead of copying stale data or silently dropping it.
        if (!ent->appData.empty() || !ent->reactorHandles.empty()
            || ent->xDictHandle != 0 || ent->numProxyGraph != 0
            || !ent->proxyGraphics.empty()
            || ent->material != DRW::MaterialByLayer
            || ent->plotStyle != DRW::DefaultPlotStyle
            || ent->shadowHandle != 0 || ent->fullVisualStyleHandle != 0
            || ent->faceVisualStyleHandle != 0 || ent->edgeVisualStyleHandle != 0
            || ent->hasDwgAcDbColorHandle()
            || ent->hasDataStorageBinaryData() || ent->hasDataStorageRecord
            || ent->dataStorageHandle != 0 || !ent->dataStorageHandleKey.empty()
            || !ent->dataStorageData.empty() || ent->dataStorageSegmentIndex != 0
            || ent->dataStorageSchemaIndex != 0 || ent->hasDataStoragePayloadMarker
            || ent->dataStoragePayloadMarkerOffset != 0
            || ent->dataStoragePayloadMarkerLength != 0
            || !ent->dataStoragePayloadMarkerSection.empty()) {
            recordOperationDiagnostic(DRW::OperationPhase::Entities,
                DRW::OperationCause::ValidationFailure, "ellipse-r12-carrier",
                "R12 ellipse derivation cannot preserve object/application or opaque carriers",
                0, false, ent->handle, ent->handle != DRW::NoHandle);
            return rejectUnsupportedDxfWrite("ELLIPSE");
        }
        DRW_Polyline pol;
        normalized.toPolyline(&pol, elParts);
        if (pol.vertlist.empty())
            return rejectUnsupportedDxfWrite();
        // Explicit common-state whitelist, separate from derived geometry and
        // parser cursors. toPolyline already retains layer/linetype/ACI/weight.
        // R12 visibility/linetype-scale and wider appearance policy are shared
        // writer concerns, not a reason to copy the whole polymorphic base.
        pol.handle = ent->handle;
        pol.parentHandle = ent->parentHandle;
        pol.space = ent->space;
        pol.extData = ent->extData;
        // writePolyline journals the source->derived identity and rolls it
        // back on failure. Legacy success leaves the caller ellipse unchanged.
        return writePolyline(&pol);
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeTrace(DRW_Trace *ent){
    if (ent != nullptr && typeid(*ent) == typeid(DRW_Solid))
        return ent->eType == DRW::SOLID
            ? writeSolid(static_cast<DRW_Solid*>(ent))
            : rejectDxfWriteWithReason("TRACE", "runtime type and entity tag disagree");
    if (ent != nullptr && typeid(*ent) == typeid(DRW_3Dface))
        return ent->eType == DRW::E3DFACE
            ? write3dface(static_cast<DRW_3Dface*>(ent))
            : rejectDxfWriteWithReason("TRACE", "runtime type and entity tag disagree");
    if (ent != nullptr && ent->eType != DRW::DXF_TRACE)
        return rejectDxfWriteWithReason("TRACE", "runtime type and entity tag disagree or subtype is not supported");
    if (!preflightEntity(ent))
        return false;
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "TRACE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbTrace");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    writer->writeDouble(12, ent->thirdPoint.x);
    writer->writeDouble(22, ent->thirdPoint.y);
    writer->writeDouble(32, ent->thirdPoint.z);
    writer->writeDouble(13, ent->fourPoint.x);
    writer->writeDouble(23, ent->fourPoint.y);
    writer->writeDouble(33, ent->fourPoint.z);
    if (ent->thickness != 0.0)
        writer->writeDouble(39, ent->thickness);
    if (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0 || ent->extPoint.z != 1.0) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeSolid(DRW_Solid *ent){
    if (!preflightEntity(ent))
        return false;
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "SOLID");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbTrace");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    writer->writeDouble(12, ent->thirdPoint.x);
    writer->writeDouble(22, ent->thirdPoint.y);
    writer->writeDouble(32, ent->thirdPoint.z);
    writer->writeDouble(13, ent->fourPoint.x);
    writer->writeDouble(23, ent->fourPoint.y);
    writer->writeDouble(33, ent->fourPoint.z);
    if (ent->thickness != 0.0)
        writer->writeDouble(39, ent->thickness);
    if (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0 || ent->extPoint.z != 1.0) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::write3dface(DRW_3Dface *ent){
    if (!preflightEntity(ent))
        return false;
    // This entry point emits a 3DFACE even if the public tag was changed.
    // Do not discard its selected shadow-mode carrier on downsave.
    if (version < DRW::AC1021
        && (ent->shadow == DRW::CastShadows
            || ent->shadow == DRW::ReceiveShadows
            || ent->shadow == DRW::IgnoreShadows))
        return rejectDxfWriteWithReason("3DFACE", "shadow mode is not retained for this DXF target");
    if (ent->invisibleflag < DRW_3Dface::NoEdge
        || ent->invisibleflag > DRW_3Dface::AllEdges) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "3DFACE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbFace");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    writer->writeDouble(12, ent->thirdPoint.x);
    writer->writeDouble(22, ent->thirdPoint.y);
    writer->writeDouble(32, ent->thirdPoint.z);
    writer->writeDouble(13, ent->fourPoint.x);
    writer->writeDouble(23, ent->fourPoint.y);
    writer->writeDouble(33, ent->fourPoint.z);
    writer->writeInt16(70, ent->invisibleflag);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeLWPolyline(DRW_LWPolyline *ent){
    if (!preflightDxfWrite())
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("LWPOLYLINE");
    if (writer == nullptr || ent == nullptr || !ent->validatePayloadFields()) {
        m_writeError = true;
        return false;
    }
    // This writer omits per-entity lineweight for R14. Refuse explicit
    // weights before emitting this LWPOLYLINE; keep existing sentinel behavior.
    if (version == DRW::AC1014
        && DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight) >= 0)
        return rejectDxfWriteWithReason("LWPOLYLINE lineweight",
                                        "not preserved by this DXF writer");
    // As with classic VERTEX records, older LWPOLYLINE group-91 support is
    // not qualified. Refuse before writing instead of silently dropping IDs.
    if (version < DRW::AC1024
        && std::any_of(ent->vertlist.cbegin(), ent->vertlist.cend(),
                       [](const auto& vertex) { return vertex->identifier != 0; }))
        return rejectDxfWriteWithReason("LWPOLYLINE vertex identifiers",
                                        "not qualified for this DXF version");

    {
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "LWPOLYLINE");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbPolyline");
        const int vertexCount = static_cast<int>(ent->vertlist.size());
        writer->writeInt32(90, vertexCount);
        writer->writeInt16(70, ent->flags);
        writer->writeDouble(43, ent->width);
        if (ent->elevation != 0)
            writer->writeDouble(38, ent->elevation);
        if (ent->thickness != 0)
            writer->writeDouble(39, ent->thickness);
        for (const auto& v : ent->vertlist) {
            writer->writeDouble(10, v->x);
            writer->writeDouble(20, v->y);
            if (v->stawidth != 0)
                writer->writeDouble(40, v->stawidth);
            if (v->endwidth != 0)
                writer->writeDouble(41, v->endwidth);
            if (v->bulge != 0)
                writer->writeDouble(42, v->bulge);
            if (version > DRW::AC1021 && v->identifier != 0)
                writer->writeInt32(91, v->identifier);
        }
        // extrusion(210/220/230) — UCS/extruded plines flatten to WCS without it
        // (reader reads it, DWG encoder preserves it). Default 0,0,1.
        DRW_Coord crd = ent->extPoint;
        if (crd.x != 0 || crd.y != 0 || crd.z != 1) {
            writer->writeDouble(210, crd.x);
            writer->writeDouble(220, crd.y);
            writer->writeDouble(230, crd.z);
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    }
    return !writer->hasWriteError();
}

bool dxfRW::writePolyline(DRW_Polyline *ent) {
    if (!preflightDxfWrite())
        return false;
    if (writer == nullptr || ent == nullptr || !ent->validatePayloadFields()
        || !ent->validateVertexTypesDxf()
        || std::any_of(ent->vertlist.cbegin(), ent->vertlist.cend(),
                       [](const auto& vertex) {
                           return vertex == nullptr
                               || !vertex->validatePayloadFields();
                       })) {
        m_writeError = true;
        return false;
    }
    // This writer omits these common fields on an R12 classic 2D POLYLINE.
    // Scope the refusal to the selected flags-zero form and actual serializer;
    // callers can mutate eType and this entry point still emits POLYLINE.
    if (version == DRW::AC1009 && ent->flags == 0
        && (ent->ltypeScale != 1.0 || !ent->visible))
        return rejectDxfWriteWithReason("POLYLINE", "linetype scale or visibility is not preserved by this DXF writer");
    // Nonzero classic VERTEX identifiers are implemented for AC1024+ output.
    // Older primary tables omit this field; do not silently lose it or infer
    // an earlier legal version from peers that emit it without a version gate.
    // This is an output-support policy, not a claim of older-format invalidity.
    if (version < DRW::AC1024
        && std::any_of(ent->vertlist.cbegin(), ent->vertlist.cend(),
                       [](const auto& vertex) { return vertex->identifier != 0; }))
        return rejectUnsupportedDxfWrite("POLYLINE");
    // The extrusion vector is meaningful for planar 2D POLYLINE vertices in
    // OCS. Classic 3D polylines, polygon meshes and polyface meshes carry WCS
    // vertices; silently dropping a caller/source-supplied non-default vector
    // would lose a retained field without a qualified projection.
    constexpr int wcsPolylineFlags = 8 | 16 | 64;
    const bool usesWcsVertices = (ent->flags & wcsPolylineFlags) != 0;
    if (usesWcsVertices
        && (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0
            || ent->extPoint.z != 1.0))
        return rejectUnsupportedDxfWrite(
            "POLYLINE WCS extrusion vector");
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    // Child records share this parent transaction. Keep source identities in
    // the caller-owned graph on both success and failure; writeEntity records
    // the source-to-emitted mapping used by BLOCK_HEADER and owner references.
    struct VertexHandleRestore {
        std::vector<std::pair<DRW_Vertex*, std::uint32_t>> handles;
        ~VertexHandleRestore() {
            for (auto saved = handles.rbegin(); saved != handles.rend(); ++saved)
                saved->first->handle = saved->second;
        }
    } vertexState;
    if (!DRW::reserve(vertexState.handles,
                      static_cast<int>(ent->vertlist.size())))
        return failDxfWrite();
    writer->writeString(0, "POLYLINE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        if (ent->flags & 64)
            writer->writeString(100, "AcDbPolyFaceMesh");
        else if (ent->flags & 8)
            writer->writeString(100, "AcDb3dPolyline");
        else if (ent->flags & 16)
            writer->writeString(100, "AcDbPolygonMesh");
        else
            writer->writeString(100, "AcDb2dPolyline");
    } else
        writer->writeInt16(66, 1);
    writer->writeDouble(10, 0.0);
    writer->writeDouble(20, 0.0);
    writer->writeDouble(30, ent->basePoint.z);
    if (ent->thickness != 0) {
        writer->writeDouble(39, ent->thickness);
        }
    writer->writeInt16(70, ent->flags);
    if (ent->defstawidth != 0) {
        writer->writeDouble(40, ent->defstawidth);
        }
    if (ent->defendwidth != 0) {
        writer->writeDouble(41, ent->defendwidth);
    }
    if (ent->flags & 16 || ent->flags & 32 || ent->flags & 64) {
        writer->writeInt16(71, ent->vertexcount);
        writer->writeInt16(72, ent->facecount);
    }
    if (ent->smoothM != 0) {
        writer->writeInt16(73, ent->smoothM);
    }
    if (ent->smoothN != 0) {
        writer->writeInt16(74, ent->smoothN);
    }
    if (ent->curvetype != 0) {
        writer->writeInt16(75, ent->curvetype);
    }
    DRW_Coord crd  = ent->extPoint;
    // Classic 3D polylines, polygon meshes, and polyface meshes use WCS
    // vertices; Autodesk's OCS rules do not define them as extrudable. DWG
    // readers leave this unused field zero-initialized, which must not become
    // an explicit zero-length DXF extrusion vector. Preserve extrusion only
    // for the planar OCS polyline form.
    if (!usesWcsVertices && (crd.x != 0 || crd.y != 0 || crd.z != 1)) {
        writer->writeDouble(210, crd.x);
        writer->writeDouble(220, crd.y);
        writer->writeDouble(230, crd.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;

    const std::uint32_t parentHandle = ent->handle;
    const bool isPolyface = (ent->flags & 64) != 0;
    const auto emitVertex = [&](const std::shared_ptr<DRW_Vertex>& vertex) {
        DRW_Vertex *v = vertex.get();
        vertexState.handles.emplace_back(v, v->handle);
        const bool polyfaceFace = isPolyface
            && DRW_Polyline::polyfaceVertexRole(*v)
                == DRW_Polyline::PolyfaceVertexRole::Face;
        // DWG VERTEX_PFACE_FACE has four indices but no flags field. The
        // public typed subtype must supply DXF's required face-record bit.
        const int dxfVertexFlags = polyfaceFace ? 128
            : isPolyface ? v->flags | 192
            : (ent->flags & 8) != 0 ? v->flags | 32
            : (ent->flags & 16) != 0 ? v->flags | 64 : v->flags;
        writer->writeString(0, "VERTEX");
        if (!writeEntity(v, /*captureSourceHandle=*/true, parentHandle))
            return false;
        if (version > DRW::AC1009) {
            // R2000+ requires a type-specific second subclass marker after
            // AcDbVertex (a face record uses ONLY AcDbFaceRecord). Mirrors
            // ezdxf polyline.py vertex classification; without it AutoCAD/ezdxf
            // mis-type 3D/mesh/polyface vertices.
            if (polyfaceFace) {
                writer->writeString(100, "AcDbFaceRecord");
            } else {
                writer->writeString(100, "AcDbVertex");
                if (dxfVertexFlags & 128)
                    writer->writeString(100, "AcDbPolyFaceMeshVertex");
                else if (ent->flags & 16)
                    writer->writeString(100, "AcDbPolygonMeshVertex");
                else if (ent->flags & 32)
                    writer->writeString(100, "AcDbPolygonMeshVertex");
                else if (ent->flags & 8)
                    writer->writeString(100, "AcDb3dPolylineVertex");
                else
                    writer->writeString(100, "AcDb2dVertex");
            }
        }
        if (polyfaceFace) {
            writer->writeDouble(10, 0);
            writer->writeDouble(20, 0);
            writer->writeDouble(30, 0);
        } else {
            writer->writeDouble(10, v->basePoint.x);
            writer->writeDouble(20, v->basePoint.y);
            // The DWG reader folds a 2D POLYLINE's parent elevation into each
            // typed Vertex2D for the public model. In DXF the parent POLYLINE
            // owns that elevation; 2D VERTEX coordinates remain at OCS z=0.
            // See ODA DWG spec §20.4.11/§20.4.16 and avoid duplicating it.
            const double vertexZ =
                v->dwgSubtype() == DRW_Vertex::DwgSubtype::Vertex2D
                    ? 0.0
                    : v->basePoint.z;
            writer->writeDouble(30, vertexZ);
        }
        if (v->stawidth != 0)
            writer->writeDouble(40, v->stawidth);
        if (v->endwidth != 0)
            writer->writeDouble(41, v->endwidth);
        if (v->bulge != 0)
            writer->writeDouble(42, v->bulge);
        if (dxfVertexFlags != 0) {
            writer->writeInt16(70, dxfVertexFlags);
        }
        if (dxfVertexFlags & 2) {
            writer->writeDouble(50, v->tgdir);
        }
        if (dxfVertexFlags & 128) {
            const std::array<int, 4> indices {{v->vindex1, v->vindex2,
                                              v->vindex3, v->vindex4}};
            for (std::size_t i = 0; i != indices.size(); ++i) {
                if (polyfaceFace && indices[i] == 0)
                    break;
                if (indices[i] != 0)
                    writer->writeInt16(static_cast<int>(71 + i), indices[i]);
            }
        }
        // Identifier is an independent I32 field, not a face index or a
        // POLYFACE coordinate-pool position. Zero/absence share the API default.
        if (version >= DRW::AC1024 && v->identifier != 0)
            writer->writeInt32(91, v->identifier);
        if (!v->extData.empty() && !writeExtData(v->extData))
            return false;
        return true;
    };
    // Keep each coordinate/face pool stable, preserving IDs, winding and
    // per-face metadata without reordering the caller-owned vertex vector.
    for (int pass = 0; pass != (isPolyface ? 2 : 1); ++pass) {
        for (const auto& vertex : ent->vertlist) {
            const bool face = isPolyface
                && DRW_Polyline::polyfaceVertexRole(*vertex)
                    == DRW_Polyline::PolyfaceVertexRole::Face;
            if ((!isPolyface || face == (pass == 1)) && !emitVertex(vertex))
                return false;
        }
    }
    if (!writeSequenceEnd(ent->seqEndEntity.get(), parentHandle))
        return false;
    if (!preflightDxfWrite() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeSpline(DRW_Spline *ent){
    if (!preflightDxfWrite())
        return false;
    // HELIX extends SPLINE in the public API.  Writing only the base class
    // silently discards the axis and helix parameters; retain its entity type.
    if (auto* helix = dynamic_cast<DRW_Helix*>(ent))
        return writeHelix(helix);
    if (version > DRW::AC1009) {
        if (writer == nullptr || ent == nullptr
            || !ent->validateDxf()
            || ent->knotslist.size()
                   > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
            || ent->controllist.size()
                   > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
            || ent->fitlist.size()
                   > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
            m_writeError = true;
            return false;
        }
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "SPLINE");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbSpline");
        writeDxfSplineBody(writer.get(), ent);
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    } else {
        // R12 has no SPLINE record and this writer does not approximate it.
        return rejectUnsupportedDxfWrite("SPLINE");
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeHelix(DRW_Helix *ent){
    if (!preflightDxfWrite())
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("HELIX");
    if (version > DRW::AC1009) {
        if (writer == nullptr || ent == nullptr
            || typeid(*ent) != typeid(DRW_Helix)
            || ent->eType != DRW::HELIX
            || !ent->validateDxf()
            || ent->knotslist.size()
                   > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
            || ent->controllist.size()
                   > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
            || ent->fitlist.size()
                   > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
            || !std::isfinite(ent->axisBasePt.x)
            || !std::isfinite(ent->axisBasePt.y)
            || !std::isfinite(ent->axisBasePt.z)
            || !std::isfinite(ent->startPt.x)
            || !std::isfinite(ent->startPt.y)
            || !std::isfinite(ent->startPt.z)
            || !std::isfinite(ent->axisVector.x)
            || !std::isfinite(ent->axisVector.y)
            || !std::isfinite(ent->axisVector.z)
            || !std::isfinite(ent->radius)
            || !std::isfinite(ent->turns)
            || !std::isfinite(ent->turnHeight)
            || ent->constraintType > 2) {
            m_writeError = true;
            return false;
        }
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "HELIX");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbSpline");
        writeDxfSplineBody(writer.get(), ent);
        writer->writeString(100, "AcDbHelix");
        writer->writeInt32(90, ent->m_majorVersion);
        writer->writeInt32(91, ent->m_maintVersion);
        writer->writeDouble(10, ent->axisBasePt.x);
        writer->writeDouble(20, ent->axisBasePt.y);
        writer->writeDouble(30, ent->axisBasePt.z);
        writer->writeDouble(11, ent->startPt.x);
        writer->writeDouble(21, ent->startPt.y);
        writer->writeDouble(31, ent->startPt.z);
        writer->writeDouble(12, ent->axisVector.x);
        writer->writeDouble(22, ent->axisVector.y);
        writer->writeDouble(32, ent->axisVector.z);
        writer->writeDouble(40, ent->radius);
        writer->writeDouble(41, ent->turns);
        writer->writeDouble(42, ent->turnHeight);
        writer->writeBool(290, ent->handedness);
        writer->writeInt16(280, static_cast<int>(ent->constraintType));
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeHatch(DRW_Hatch *ent){
    if (ent != nullptr && typeid(*ent) == typeid(DRW_MPolygon))
        return ent->eType == DRW::MPOLYGON
            ? writeMPolygon(static_cast<DRW_MPolygon*>(ent))
            : rejectDxfWriteWithReason("HATCH", "runtime type and entity tag disagree");
    if (ent != nullptr && (dynamic_cast<DRW_MPolygon*>(ent)
                           || ent->eType != DRW::HATCH))
        return rejectDxfWriteWithReason("HATCH", "runtime type and entity tag disagree or subtype is not supported");
    if (version > DRW::AC1009) {
        if (!preflightDxfWrite())
            return false;
        if (ent == nullptr || writer == nullptr) {
            m_writeError = true;
            return false;
        }
        // Keep payload representability refusals retryable. The common entity
        // preflight latches failures for the whole output operation.
        if (!validateHatchPayload(ent)) {
            // Direct record callers can correct and retry on the same stream.
            // In a whole-file callback, however, false is otherwise easy for
            // the void callback contract to ignore; latch the transaction so
            // an incomplete HATCH cannot be published as a successful file.
            return m_dxfWriteAttemptActive ? failDxfWrite() : false;
        }
        if (!preflightEntity(ent))
            return false;
        const auto writeBoundaryHandles = [this](const DRW_HatchLoop& loop) {
            if (!writer->writeInt32(97, static_cast<int>(loop.m_boundaryHandles.size())))
                return failDxfWrite();
            for (const std::uint32_t source : loop.m_boundaryHandles) {
                // A consumer resolver returns final output identity. Applying
                // the source map again can redirect a numeric handle alias.
                const std::uint32_t emitted = m_referenceResolver
                    ? resolveReference(source) : remapObjectHandle(source);
                if (emitted == 0 || emitted == DRW::NoHandle
                    || !writer->writeString(330, toHexStr(emitted)))
                    return failDxfWrite();
            }
            return true;
        };
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "HATCH");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbHatch");
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, ent->basePoint.z);
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
        writer->writeUtf8String(2, ent->name);
        writer->writeInt16(70, ent->solid);
        writer->writeInt16(71, ent->associative);
        const int loopCount = static_cast<int>(ent->looplist.size());
        writer->writeInt32(91, loopCount);
        //write paths data
        for (int i = 0; i < loopCount; i++){
            DRW_HatchLoop *loop = ent->looplist.at(i).get();
            writer->writeInt32(92, loop->type);
            if ((loop->type & 2) == 2) {
                // Polyline boundary path
                DRW_LWPolyline *pl = nullptr;
                if (!loop->objlist.empty())
                    pl = dynamic_cast<DRW_LWPolyline*>(loop->objlist.at(0).get());
                const bool hasBulge = pl && std::any_of(
                    pl->vertlist.begin(), pl->vertlist.end(),
                    [](const std::shared_ptr<DRW_Vertex2D>& v){ return v && v->bulge != 0.0; });
                writer->writeInt16(72, hasBulge ? 1 : 0);
                writer->writeInt16(73, pl ? (pl->flags & 1) : 0); // is-closed
                const int nv = pl ? static_cast<int>(pl->vertlist.size()) : 0;
                writer->writeInt32(93, nv);
                for (int v = 0; v < nv; ++v) {
                    const auto &vtx = pl->vertlist.at(v);
                    writer->writeDouble(10, vtx->x);
                    writer->writeDouble(20, vtx->y);
                    if (hasBulge)
                        writer->writeDouble(42, vtx->bulge);
                }
                if (!writeBoundaryHandles(*loop))
                    return false;
            } else {
                //boundary path
                const int edgeCount = static_cast<int>(loop->objlist.size());
                writer->writeInt32(93, edgeCount);
                for (int j = 0; j < edgeCount; ++j) {
                    switch ((loop->objlist.at(j))->eType) {
                        case DRW::LINE: {
                        writer->writeInt16(72, 1);
                        DRW_Line* l = (DRW_Line*)loop->objlist.at(j).get();
                        writer->writeDouble(10, l->basePoint.x);
                        writer->writeDouble(20, l->basePoint.y);
                        writer->writeDouble(11, l->secPoint.x);
                        writer->writeDouble(21, l->secPoint.y);
                            break;
                        }
                        case DRW::ARC: {
                        writer->writeInt16(72, 2);
                        DRW_Arc* a = (DRW_Arc*)loop->objlist.at(j).get();
                        writer->writeDouble(10, a->basePoint.x);
                        writer->writeDouble(20, a->basePoint.y);
                        writer->writeDouble(40, a->radious);
                        writer->writeDouble(50, a->staangle*ARAD);
                        writer->writeDouble(51, a->endangle*ARAD);
                        writer->writeInt16(73, a->isccw);
                            break;
                        }
                        case DRW::ELLIPSE: {
                        writer->writeInt16(72, 3);
                        DRW_Ellipse* a = (DRW_Ellipse*)loop->objlist.at(j).get();
                        DRW_Ellipse normalized = *a;
                        normalized.correctAxis();
                        writer->writeDouble(10, normalized.basePoint.x);
                        writer->writeDouble(20, normalized.basePoint.y);
                        writer->writeDouble(11, normalized.secPoint.x);
                        writer->writeDouble(21, normalized.secPoint.y);
                        writer->writeDouble(40, normalized.ratio);
                        writer->writeDouble(50, normalized.staparam*ARAD);
                        writer->writeDouble(51, normalized.endparam*ARAD);
                        writer->writeInt16(73, normalized.isccw);
                            break;
                        }
                        case DRW::SPLINE:{
                        writer->writeInt16(72, 4);
                            DRW_Spline* sp = (DRW_Spline*)loop->objlist.at(j).get();
                        writer->writeInt32(94, sp->degree);
                            // Unlike standalone SPLINE, HATCH emits weights
                            // only when its rational flag is set. Infer that
                            // wire flag for every supplied complete array so
                            // even a nearly-unit weight is never discarded.
                            const bool rational = (sp->flags & 0x4) != 0
                                || !sp->weightlist.empty();
                            const bool periodic = (sp->flags & 0x2) != 0;
                        writer->writeInt16(73, rational ? 1 : 0);
                        writer->writeInt16(74, periodic ? 1 : 0);
                        writer->writeInt32(95, static_cast<int>(sp->knotslist.size()));
                        writer->writeInt32(96, static_cast<int>(sp->controllist.size()));
                            for (double k : sp->knotslist) {
                            writer->writeDouble(40, k);
                            }
                        for (size_t k = 0; k < sp->controllist.size(); ++k) {
                                const auto& cp = sp->controllist[k];
                                if (!cp) continue;
                            writer->writeDouble(10, cp->x);
                            writer->writeDouble(20, cp->y);
                                if (!sp->weightlist.empty()) {
                                writer->writeDouble(42, sp->weightlist[k]);
                                }
                            }
                        writer->writeInt32(97, static_cast<int>(sp->fitlist.size()));
                            for (const auto& fp : sp->fitlist) {
                                if (!fp) continue;
                            writer->writeDouble(11, fp->x);
                            writer->writeDouble(21, fp->y);
                            }
                        // start/end tangents (codes 12/22, 13/23)
                        if (sp->tgStart.x != 0.0 || sp->tgStart.y != 0.0) {
                            writer->writeDouble(12, sp->tgStart.x);
                            writer->writeDouble(22, sp->tgStart.y);
                        }
                        if (sp->tgEnd.x != 0.0 || sp->tgEnd.y != 0.0) {
                            writer->writeDouble(13, sp->tgEnd.x);
                            writer->writeDouble(23, sp->tgEnd.y);
                        }
                            break;
                        }
                        default:
                            break;
                    }
                }
                if (!writeBoundaryHandles(*loop))
                    return false;
            }
        }
        writer->writeInt16(75, ent->hstyle);
        writer->writeInt16(76, ent->hpattern);
        if (!ent->solid){
            writer->writeDouble(52, ent->angle * ARAD);
            writer->writeDouble(41, ent->scale);
            writer->writeInt16(77, ent->doubleflag);
        }
        // code 78 (def-line count) is written for both solid and pattern fills
        const int nDefLines = static_cast<int>(ent->patternLines.size());
        writer->writeInt16(78, nDefLines);
        for (const DRW_Hatch::PatternLine &pl : ent->patternLines) {
            writer->writeDouble(53, pl.angle * ARAD);
            writer->writeDouble(43, pl.baseX);
            writer->writeDouble(44, pl.baseY);
            writer->writeDouble(45, pl.offsetX);
            writer->writeDouble(46, pl.offsetY);
            writer->writeInt16(79, static_cast<int>(pl.dashList.size()));
            for (double d : pl.dashList)
                writer->writeDouble(49, d);
        }
        const bool hasDerivedBoundary = std::any_of(
            ent->looplist.begin(), ent->looplist.end(),
            [](const std::shared_ptr<DRW_HatchLoop>& loop) {
                return loop && (loop->type & 4) != 0;
            });
        if (ent->pixelSize != 0.0 || hasDerivedBoundary)
            writer->writeDouble(47, ent->pixelSize);
        // Seed points (group 98 = count, then 10/20 pairs).
        const int seedCount = static_cast<int>(ent->seedPoints.size());
        writer->writeInt32(98, seedCount);
        for (const DRW_Coord &pt : ent->seedPoints) {
            writer->writeDouble(10, pt.x);
            writer->writeDouble(20, pt.y);
        }
        // Gradient block (R2004+ DXF; codes 450-470 + 463/421/63 per stop).
        if (hasHatchGradientDxfPayload(*ent)) {
            writer->writeInt32(450, ent->isGradient);
            writer->writeInt32(451, ent->gradReserved);
            writer->writeDouble(460, ent->gradAngle);
            writer->writeDouble(461, ent->gradShift);
            writer->writeInt32(452, ent->singleColor);
            writer->writeDouble(462, ent->gradTint);
            writer->writeInt32(453, static_cast<int>(ent->gradColors.size()));
            for (const DRW_Hatch::GradientStop &stop : ent->gradColors) {
                writer->writeDouble(463, stop.value);
                if (stop.aciColor != 0 || stop.colorMethod == 0xC1u)
                    writer->writeInt16(63, stop.aciColor);
                if (stop.rgb >= 0)
                    writer->writeInt32(421, stop.rgb);
                if (!stop.colorName.empty())
                    writer->writeUtf8String(432, stop.colorName);
                if (!stop.colorBookName.empty())
                    writer->writeUtf8String(433, stop.colorBookName);
            }
            writer->writeUtf8String(470, ent->gradName);
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    } else {
        return rejectUnsupportedDxfWrite("HATCH");
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeMPolygon(DRW_MPolygon *ent){
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("MPOLYGON");
    if (ent != nullptr && ent->dxfVersion != 1)
        return rejectUnsupportedDxfWrite();
    if (version > DRW::AC1009) {
        if (!preflightDxfWrite())
            return false;
        if (ent == nullptr || writer == nullptr) {
            m_writeError = true;
            return false;
        }
        // Match HATCH: reject unrepresentable gradient companions before the
        // common preflight makes the refusal sticky.
        if (!validateHatchPayload(ent)) {
            // Keep direct-record retries available while making a failed
            // callback abort the enclosing atomic file write.
            return m_dxfWriteAttemptActive ? failDxfWrite() : false;
        }
        if (!preflightEntity(ent))
            return false;
        EntityRecordScope scope(*this, ent);
        const auto writeBoundaryHandles = [this](const DRW_HatchLoop& loop) {
            if (loop.m_boundaryHandles.empty())
                return true;
            if (!writer->writeInt32(97,
                                    static_cast<int>(loop.m_boundaryHandles.size())))
                return failDxfWrite();
            for (const std::uint32_t source : loop.m_boundaryHandles) {
                const std::uint32_t emitted = m_referenceResolver
                    ? resolveReference(source) : remapObjectHandle(source);
                if (emitted == 0 || emitted == DRW::NoHandle
                    || !writer->writeString(330, toHexStr(emitted)))
                    return failDxfWrite();
            }
            return true;
        };
        // A closed LINE/ARC edge loop can be represented by polyline bulges,
        // the MPOLYGON path form used by LibreCAD and ezdxf. Keep every other
        // edge profile on the existing writer path rather than approximate it.
        struct PolygonSegment {
            double startX, startY, endX, endY, bulge;
        };
        const auto segmentFor = [](const DRW_Entity* edge, PolygonSegment& segment) {
            if (edge == nullptr)
                return false;
            if (edge->eType == DRW::LINE) {
                const auto* line = dynamic_cast<const DRW_Line*>(edge);
                if (line == nullptr)
                    return false;
                segment = {line->basePoint.x, line->basePoint.y,
                           line->secPoint.x, line->secPoint.y, 0.0};
            } else if (edge->eType == DRW::ARC) {
                const auto* arc = dynamic_cast<const DRW_Arc*>(edge);
                if (arc == nullptr || (arc->isccw != 0 && arc->isccw != 1)
                    || !std::isfinite(arc->radious) || arc->radious <= 0.0
                    || !std::isfinite(arc->staangle)
                    || !std::isfinite(arc->endangle))
                    return false;
                constexpr double fullTurn = 2.0 * M_PI;
                const double start = arc->isccw ? arc->staangle : -arc->staangle;
                const double end = arc->isccw ? arc->endangle : -arc->endangle;
                const double delta = arc->isccw ? end - start : start - end;
                if (!std::isfinite(delta) || std::abs(delta) >= fullTurn)
                    return false;
                double sweep = std::fmod(delta, fullTurn);
                if (sweep < 0.0)
                    sweep += fullTurn;
                if (sweep == 0.0)
                    return false;
                const double startX = arc->radious * std::cos(start);
                const double startY = arc->radious * std::sin(start);
                const double endX = arc->radious * std::cos(end);
                const double endY = arc->radious * std::sin(end);
                segment = {arc->basePoint.x + startX,
                           arc->basePoint.y + startY,
                           arc->basePoint.x + endX,
                           arc->basePoint.y + endY,
                           (arc->isccw ? 1.0 : -1.0) * std::tan(sweep / 4.0)};
                // A bulge carries radius through its endpoints. When a small
                // arc is far from the origin, adding the center can round
                // those endpoints enough to change or collapse the circle.
                // Retain the original edge unless its offsets and chord
                // survive to a small fraction of the arc's own scale.
                const double tolerance = 1e-10 * arc->radious;
                const double chord = std::hypot(segment.endX - segment.startX,
                                                segment.endY - segment.startY);
                const double expectedChord = arc->radious * (2.0 * std::sin(sweep / 2.0));
                if (!std::isfinite(chord) || !std::isfinite(expectedChord)
                    || chord <= 0.0 || expectedChord <= 0.0
                    || std::abs((segment.startX - arc->basePoint.x) - startX) > tolerance
                    || std::abs((segment.startY - arc->basePoint.y) - startY) > tolerance
                    || std::abs((segment.endX - arc->basePoint.x) - endX) > tolerance
                    || std::abs((segment.endY - arc->basePoint.y) - endY) > tolerance
                    || std::abs(chord - expectedChord) > 1e-10 * expectedChord)
                    return false;
            } else {
                return false;
            }
            return std::isfinite(segment.startX) && std::isfinite(segment.startY)
                && std::isfinite(segment.endX) && std::isfinite(segment.endY)
                && std::isfinite(segment.bulge);
        };
        const auto canProjectPolyline = [&segmentFor](const DRW_HatchLoop& loop) {
            if ((loop.type & 2) != 0 || loop.objlist.size() < 2)
                return false;
            const auto connected = [](const PolygonSegment& left,
                                      const PolygonSegment& right) {
                const double scale = std::max({1.0, std::abs(left.endX),
                    std::abs(left.endY), std::abs(right.startX),
                    std::abs(right.startY)});
                const double leftLength = std::hypot(left.endX - left.startX,
                                                     left.endY - left.startY);
                const double rightLength = std::hypot(right.endX - right.startX,
                                                      right.endY - right.startY);
                if (!std::isfinite(leftLength) || !std::isfinite(rightLength)
                    || leftLength <= 0.0 || rightLength <= 0.0)
                    return false;
                const double tolerance = std::min(
                    64.0 * std::numeric_limits<double>::epsilon() * scale,
                    1e-10 * std::min(leftLength, rightLength));
                return std::hypot(left.endX - right.startX,
                                  left.endY - right.startY) <= tolerance;
            };
            PolygonSegment first{}, previous{};
            for (std::size_t i = 0; i < loop.objlist.size(); ++i) {
                PolygonSegment current{};
                if (!segmentFor(loop.objlist[i].get(), current))
                    return false;
                if (i == 0) {
                    first = current;
                } else if (!connected(previous, current))
                    return false;
                previous = current;
            }
            return connected(previous, first);
        };
        const auto fullCircleFor = [](const DRW_HatchLoop& loop, PolygonSegment& circle) {
            if ((loop.type & 2) != 0 || loop.objlist.size() != 1
                || !loop.objlist[0] || loop.objlist[0]->eType != DRW::ARC)
                return false;
            const auto* arc = dynamic_cast<const DRW_Arc*>(loop.objlist[0].get());
            if (arc == nullptr || (arc->isccw != 0 && arc->isccw != 1)
                || !std::isfinite(arc->radious) || arc->radious <= 0.0
                || !std::isfinite(arc->staangle) || !std::isfinite(arc->endangle))
                return false;
            constexpr double fullTurn = 2.0 * M_PI;
            const double span = std::abs(arc->endangle - arc->staangle);
            if (!std::isfinite(span)
                || std::abs(span - fullTurn)
                    > 8.0 * std::numeric_limits<double>::epsilon() * fullTurn)
                return false;
            const double angle = arc->isccw ? arc->staangle : -arc->staangle;
            const double dx = arc->radious * std::cos(angle);
            const double dy = arc->radious * std::sin(angle);
            circle = {arc->basePoint.x + dx, arc->basePoint.y + dy,
                      arc->basePoint.x - dx, arc->basePoint.y - dy,
                      arc->isccw ? 1.0 : -1.0};
            const double tolerance = 1e-10 * arc->radious;
            const double chord = std::hypot(circle.endX - circle.startX,
                                            circle.endY - circle.startY);
            const double diameter = 2.0 * arc->radious;
            return std::isfinite(circle.startX) && std::isfinite(circle.startY)
                && std::isfinite(circle.endX) && std::isfinite(circle.endY)
                && std::isfinite(chord) && std::isfinite(diameter)
                && chord > 0.0 && diameter > 0.0
                && std::abs((circle.startX - arc->basePoint.x) - dx) <= tolerance
                && std::abs((circle.startY - arc->basePoint.y) - dy) <= tolerance
                && std::abs((circle.endX - arc->basePoint.x) + dx) <= tolerance
                && std::abs((circle.endY - arc->basePoint.y) + dy) <= tolerance
                && std::abs(chord - diameter) <= 1e-10 * diameter;
        };
        const bool polylineOnly = m_dxfWriteAttemptActive
            ? m_mPolygonPolylinePathsOnlySelected : m_mPolygonPolylinePathsOnly;
        if (polylineOnly) {
            for (const auto& loop : ent->looplist) {
                if ((loop->type & 2) != 0) {
                    const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(
                        loop->objlist.front().get());
                    if (polyline == nullptr || polyline->vertlist.empty())
                        return m_dxfWriteAttemptActive ? failDxfWrite() : false;
                } else {
                    PolygonSegment circle{};
                    if (!fullCircleFor(*loop, circle) && !canProjectPolyline(*loop))
                        return m_dxfWriteAttemptActive ? failDxfWrite() : false;
                }
            }
        }
        writer->writeString(0, "MPOLYGON");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbMPolygon");
        writer->writeInt16(70, ent->dxfVersion);
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, ent->basePoint.z);
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
        writer->writeUtf8String(2, ent->name);
        writer->writeInt16(71, ent->solid);
        const int loopCount = static_cast<int>(ent->looplist.size());
        writer->writeInt32(91, loopCount);
        for (int i = 0; i < loopCount; ++i) {
            DRW_HatchLoop *loop = ent->looplist.at(i).get();
            PolygonSegment circle{};
            if (fullCircleFor(*loop, circle)) {
                writer->writeInt32(92, loop->type | 2);
                writer->writeInt16(73, 1);
                writer->writeInt16(72, 1);
                writer->writeInt32(93, 2);
                writer->writeDouble(10, circle.startX);
                writer->writeDouble(20, circle.startY);
                writer->writeDouble(42, circle.bulge);
                writer->writeDouble(10, circle.endX);
                writer->writeDouble(20, circle.endY);
                writer->writeDouble(42, circle.bulge);
                if (!writeBoundaryHandles(*loop))
                    return false;
                continue;
            }
            if (canProjectPolyline(*loop)) {
                bool hasBulge = false;
                for (const auto& edge : loop->objlist) {
                    PolygonSegment segment{};
                    (void)segmentFor(edge.get(), segment);
                    hasBulge = hasBulge || segment.bulge != 0.0;
                }
                writer->writeInt32(92, loop->type | 2);
                writer->writeInt16(73, 1);
                writer->writeInt16(72, hasBulge ? 1 : 0);
                writer->writeInt32(93, static_cast<int>(loop->objlist.size()));
                for (const auto& edge : loop->objlist) {
                    PolygonSegment segment{};
                    (void)segmentFor(edge.get(), segment);
                    writer->writeDouble(10, segment.startX);
                    writer->writeDouble(20, segment.startY);
                    if (hasBulge)
                        writer->writeDouble(42, segment.bulge);
                }
                if (!writeBoundaryHandles(*loop))
                    return false;
                continue;
            }
            writer->writeInt32(92, loop->type);
            if ((loop->type & 2) == 2) {
                DRW_LWPolyline *pl = nullptr;
                if (!loop->objlist.empty())
                    pl = dynamic_cast<DRW_LWPolyline*>(loop->objlist.at(0).get());
                const bool hasBulge = pl && std::any_of(
                    pl->vertlist.begin(), pl->vertlist.end(),
                    [](const std::shared_ptr<DRW_Vertex2D>& v){ return v && v->bulge != 0.0; });
                writer->writeInt16(73, pl ? (pl->flags & 1) : 0);
                writer->writeInt16(72, hasBulge ? 1 : 0);
                const int nv = pl ? static_cast<int>(pl->vertlist.size()) : 0;
                writer->writeInt32(93, nv);
                for (int v = 0; v < nv; ++v) {
                    const auto &vtx = pl->vertlist.at(v);
                    writer->writeDouble(10, vtx->x);
                    writer->writeDouble(20, vtx->y);
                    if (hasBulge)
                        writer->writeDouble(42, vtx->bulge);
                }
                if (!writeBoundaryHandles(*loop))
                    return false;
            } else {
                const int edgeCount = static_cast<int>(loop->objlist.size());
                writer->writeInt32(93, edgeCount);
                for (int j = 0; j < edgeCount; ++j) {
                    switch ((loop->objlist.at(j))->eType) {
                    case DRW::LINE: {
                        writer->writeInt16(72, 1);
                        DRW_Line* l = (DRW_Line*)loop->objlist.at(j).get();
                        writer->writeDouble(10, l->basePoint.x);
                        writer->writeDouble(20, l->basePoint.y);
                        writer->writeDouble(11, l->secPoint.x);
                        writer->writeDouble(21, l->secPoint.y);
                        break; }
                    case DRW::ARC: {
                        writer->writeInt16(72, 2);
                        DRW_Arc* a = (DRW_Arc*)loop->objlist.at(j).get();
                        writer->writeDouble(10, a->basePoint.x);
                        writer->writeDouble(20, a->basePoint.y);
                        writer->writeDouble(40, a->radious);
                        writer->writeDouble(50, a->staangle*ARAD);
                        writer->writeDouble(51, a->endangle*ARAD);
                        writer->writeInt16(73, a->isccw);
                        break; }
                    case DRW::ELLIPSE: {
                        writer->writeInt16(72, 3);
                        DRW_Ellipse* a = (DRW_Ellipse*)loop->objlist.at(j).get();
                        DRW_Ellipse normalized = *a;
                        normalized.correctAxis();
                        writer->writeDouble(10, normalized.basePoint.x);
                        writer->writeDouble(20, normalized.basePoint.y);
                        writer->writeDouble(11, normalized.secPoint.x);
                        writer->writeDouble(21, normalized.secPoint.y);
                        writer->writeDouble(40, normalized.ratio);
                        writer->writeDouble(50, normalized.staparam*ARAD);
                        writer->writeDouble(51, normalized.endparam*ARAD);
                        writer->writeInt16(73, normalized.isccw);
                        break; }
                    case DRW::SPLINE: {
                        writer->writeInt16(72, 4);
                        DRW_Spline* sp = (DRW_Spline*)loop->objlist.at(j).get();
                        writer->writeInt32(94, sp->degree);
                        // MPOLYGON uses the same boundary spline grammar and
                        // must not drop supplied weights when flag 4 is clear.
                        const bool rational = (sp->flags & 0x4) != 0
                            || !sp->weightlist.empty();
                        const bool periodic = (sp->flags & 0x2) != 0;
                        writer->writeInt16(73, rational ? 1 : 0);
                        writer->writeInt16(74, periodic ? 1 : 0);
                        writer->writeInt32(95, static_cast<int>(sp->knotslist.size()));
                        writer->writeInt32(96, static_cast<int>(sp->controllist.size()));
                        for (double k : sp->knotslist)
                            writer->writeDouble(40, k);
                        for (size_t k = 0; k < sp->controllist.size(); ++k) {
                            const auto& cp = sp->controllist[k];
                            if (!cp) continue;
                            writer->writeDouble(10, cp->x);
                            writer->writeDouble(20, cp->y);
                            if (!sp->weightlist.empty()) {
                                writer->writeDouble(42, sp->weightlist[k]);
                            }
                        }
                        writer->writeInt32(97, static_cast<int>(sp->fitlist.size()));
                        for (const auto& fp : sp->fitlist) {
                            if (!fp) continue;
                            writer->writeDouble(11, fp->x);
                            writer->writeDouble(21, fp->y);
                        }
                        if (sp->tgStart.x != 0.0 || sp->tgStart.y != 0.0) {
                            writer->writeDouble(12, sp->tgStart.x);
                            writer->writeDouble(22, sp->tgStart.y);
                        }
                        if (sp->tgEnd.x != 0.0 || sp->tgEnd.y != 0.0) {
                            writer->writeDouble(13, sp->tgEnd.x);
                            writer->writeDouble(23, sp->tgEnd.y);
                        }
                        break; }
                    default:
                        break;
                    }
                }
                if (!writeBoundaryHandles(*loop))
                    return false;
            }
        }
        if (ent->hstyle != 0)
            writer->writeInt16(75, ent->hstyle);
        writer->writeInt16(76, ent->hpattern);
        if (!ent->solid) {
            writer->writeDouble(52, ent->angle * ARAD);
            writer->writeDouble(41, ent->scale);
            writer->writeInt16(77, ent->doubleflag);
        }
        if (ent->annotatedBoundary != 0)
            writer->writeInt16(73, ent->annotatedBoundary);
        const int nDefLines = static_cast<int>(ent->patternLines.size());
        writer->writeInt16(78, nDefLines);
        for (const DRW_Hatch::PatternLine &pl : ent->patternLines) {
            writer->writeDouble(53, pl.angle * ARAD);
            writer->writeDouble(43, pl.baseX);
            writer->writeDouble(44, pl.baseY);
            writer->writeDouble(45, pl.offsetX);
            writer->writeDouble(46, pl.offsetY);
            writer->writeInt16(79, static_cast<int>(pl.dashList.size()));
            for (double d : pl.dashList)
                writer->writeDouble(49, d);
        }
        if (ent->pixelSize != 0.0)
            writer->writeDouble(47, ent->pixelSize);
        if (ent->fillColorAci != 0)
            writer->writeInt16(63, ent->fillColorAci);
        if (ent->fillColorRgb >= 0)
            writer->writeInt32(421, ent->fillColorRgb);
        if (!ent->fillColorName.empty())
            writer->writeUtf8String(430, ent->fillColorName);
        writer->writeInt32(98, static_cast<int>(ent->seedPoints.size()));
        for (const DRW_Coord& point : ent->seedPoints) {
            writer->writeDouble(10, point.x);
            writer->writeDouble(20, point.y);
        }
        writer->writeDouble(11, ent->xDirX);
        writer->writeDouble(21, ent->xDirY);
        writer->writeInt32(99, ent->degenerateLoops);
        if (hasHatchGradientDxfPayload(*ent)) {
            writer->writeInt32(450, ent->isGradient);
            writer->writeInt32(451, ent->gradReserved);
            writer->writeDouble(460, ent->gradAngle);
            writer->writeDouble(461, ent->gradShift);
            writer->writeInt32(452, ent->singleColor);
            writer->writeDouble(462, ent->gradTint);
            writer->writeInt32(453, static_cast<int>(ent->gradColors.size()));
            for (const DRW_Hatch::GradientStop &stop : ent->gradColors) {
                writer->writeDouble(463, stop.value);
                if (stop.aciColor != 0 || stop.colorMethod == 0xC1u)
                    writer->writeInt16(63, stop.aciColor);
                if (stop.rgb >= 0)
                    writer->writeInt32(421, stop.rgb);
                if (!stop.colorName.empty())
                    writer->writeUtf8String(432, stop.colorName);
                if (!stop.colorBookName.empty())
                    writer->writeUtf8String(433, stop.colorBookName);
            }
            writer->writeUtf8String(470, ent->gradName);
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeLeader(DRW_Leader *ent){
    if (!preflightDxfWrite())
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("LEADER");
    if (writer == nullptr || ent == nullptr || !ent->validatePayloadFields()
        || ent->vertexlist.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
        m_writeError = true;
        return false;
    }
    if (!preflightDimensionStyleName(ent->style, ent->handle))
        return false;

    {
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "LEADER");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbLeader");
        writer->writeUtf8String(3, ent->style);
        writer->writeInt16(71, ent->arrow);
        writer->writeInt16(72, ent->leadertype);
        writer->writeInt16(73, ent->flag);
        writer->writeInt16(74, ent->hookline);
        writer->writeInt16(75, ent->hookflag);
        writer->writeDouble(40, ent->textheight);
        writer->writeDouble(41, ent->textwidth);
        writer->writeInt16(76, static_cast<int>(ent->vertexlist.size()));
        for (const auto& vert : ent->vertexlist) {
            writer->writeDouble(10, vert->x);
            writer->writeDouble(20, vert->y);
            writer->writeDouble(30, vert->z);
        }
        // block_color (77): color used when the leader annotation color is
        // BYBLOCK; ezdxf acdb_leader emits it unconditionally (default 7).
        writer->writeInt16(77, ent->coloruse);
        // annotation_handle (340): hard ref to the associated annotation.
        // Whole-file adapter output uses its preplanned typed target; direct
        // record output may use the caller's resolver or explicit remap. Refuse
        // an unresolved/ambiguous edge rather than silently dropping it.
        if (ent->annotHandle != 0) {
            if (m_writingContext.ambiguousSourceHandles.count(
                    ent->annotHandle) != 0)
                return rejectUnsupportedDxfWrite(
                    "LEADER annotation reference");
            std::uint32_t emittedAnnotationHandle = 0u;
            const auto planned =
                m_writingContext.sourceHandleToMintedMap.find(
                    ent->annotHandle);
            if (planned != m_writingContext.sourceHandleToMintedMap.end()) {
                // A whole-operation plan names the actual emitted entity and
                // takes precedence over the low-level fallback mechanisms.
                emittedAnnotationHandle = planned->second;
            } else if (m_referenceResolver) {
                emittedAnnotationHandle =
                    resolveReference(ent->annotHandle);
            } else {
                const auto remapped = m_handleRemap.find(ent->annotHandle);
                if (remapped != m_handleRemap.end())
                    emittedAnnotationHandle = remapped->second;
            }
            if (emittedAnnotationHandle == 0u
                || emittedAnnotationHandle == DRW::NoHandle)
                return rejectUnsupportedDxfWrite(
                    "LEADER annotation reference");
            writer->writeString(340, toHexStr(emittedAnnotationHandle));
        }
        if (ent->extrusionPoint.x != 0.0 || ent->extrusionPoint.y != 0.0 ||
            ent->extrusionPoint.z != 1.0) {
            writer->writeDouble(210, ent->extrusionPoint.x);
            writer->writeDouble(220, ent->extrusionPoint.y);
            writer->writeDouble(230, ent->extrusionPoint.z);
        }
        // horizontal_direction (211), offset-from-block (212), offset-from-
        // annotation (213) — emitted after 210 per ezdxf order, when non-default.
        if (ent->horizdir.x != 1.0 || ent->horizdir.y != 0.0 || ent->horizdir.z != 0.0) {
            writer->writeDouble(211, ent->horizdir.x);
            writer->writeDouble(221, ent->horizdir.y);
            writer->writeDouble(231, ent->horizdir.z);
        }
        if (ent->offsetblock.x != 0.0 || ent->offsetblock.y != 0.0 || ent->offsetblock.z != 0.0) {
            writer->writeDouble(212, ent->offsetblock.x);
            writer->writeDouble(222, ent->offsetblock.y);
            writer->writeDouble(232, ent->offsetblock.z);
        }
        if (ent->offsettext.x != 0.0 || ent->offsettext.y != 0.0 || ent->offsettext.z != 0.0) {
            writer->writeDouble(213, ent->offsettext.x);
            writer->writeDouble(223, ent->offsettext.y);
            writer->writeDouble(233, ent->offsettext.z);
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeArcDimension(DRW_DimArc *d) {
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("ARC_DIMENSION");
    if (!preflightEntity(d) || !preflightDimensionStyle(d)
        || !preflightDimensionPictureBlock(d))
        return false;
    std::vector<std::shared_ptr<DRW_Variant>> dimensionXdata;
    if (!buildDimensionDstyleXdata(*d, dimensionXdata))
        return false;
    EntityRecordScope scope(*this, d);
    writer->writeString(0, "ARC_DIMENSION");
    if (!writeEntity(d))
        return false;
    writer->writeString(100, "AcDbDimension");
    if (version >= DRW::AC1024)
        writer->writeInt16(280, 0);   // AcDbDimension version, 0 = R2010+
    if (!d->getName().empty())
        writer->writeUtf8String(2, d->getName());
    writer->writeDouble(10, d->getArcDefPoint().x);
    writer->writeDouble(20, d->getArcDefPoint().y);
    writer->writeDouble(30, d->getArcDefPoint().z);
    const DRW_Coord textPoint = d->getDxfTextPoint();
    writer->writeDouble(11, textPoint.x);
    writer->writeDouble(21, textPoint.y);
    writer->writeDouble(31, textPoint.z);
    // ARC_DIMENSION: subtype 5 in low 3 bits (same as angular3p); preserve high bits.
    const int dimType = (d->type & ~0x07) | 5 | 32;
    writer->writeInt16(70, dimType);
    if (!d->getText().empty())
        writer->writeUtf8String(1, d->getText());
    writer->writeInt16(71, d->getAlign());
    if (d->getTextLineStyle() != 1)
        writer->writeInt16(72, d->getTextLineStyle());
    if (d->getTextLineFactor() != 1)
        writer->writeDouble(41, d->getTextLineFactor());
    writer->writeUtf8String(3, d->getStyle());
    if (d->getDir() != 0)
        writer->writeDouble(53, d->getDir());
    writer->writeDouble(210, d->getExtrusion().x);
    writer->writeDouble(220, d->getExtrusion().y);
    writer->writeDouble(230, d->getExtrusion().z);
    writer->writeString(100, "AcDbArcDimension");
    writer->writeDouble(13, d->getExtLine1().x);
    writer->writeDouble(23, d->getExtLine1().y);
    writer->writeDouble(33, d->getExtLine1().z);
    writer->writeDouble(14, d->getExtLine2().x);
    writer->writeDouble(24, d->getExtLine2().y);
    writer->writeDouble(34, d->getExtLine2().z);
    writer->writeDouble(15, d->getArcCenter().x);
    writer->writeDouble(25, d->getArcCenter().y);
    writer->writeDouble(35, d->getArcCenter().z);
    writer->writeInt16(70, d->isPartial ? 1 : 0);
    writer->writeDouble(40, d->arcStartAngle);
    writer->writeDouble(41, d->arcEndAngle);
    writer->writeInt16(71, d->hasLeader ? 1 : 0);
    // The presence flag controls display, not the stored point values. Keep
    // inactive leader points as well; do not replace them with extension points.
    const DRW_Coord lp1 = d->getDxfArcPoint();
    const DRW_Coord lp2 = d->leaderPt2;
    writer->writeDouble(16, lp1.x); writer->writeDouble(26, lp1.y); writer->writeDouble(36, lp1.z);
    writer->writeDouble(17, lp2.x); writer->writeDouble(27, lp2.y); writer->writeDouble(37, lp2.z);
    if (!dimensionXdata.empty() && !writeExtData(dimensionXdata))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeLargeRadialDimension(DRW_DimLargeRadial *d) {
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("LARGE_RADIAL_DIMENSION");
    if (!preflightEntity(d) || !preflightDimensionStyle(d)
        || !preflightDimensionPictureBlock(d))
        return false;
    std::vector<std::shared_ptr<DRW_Variant>> dimensionXdata;
    if (!buildDimensionDstyleXdata(*d, dimensionXdata))
        return false;
    EntityRecordScope scope(*this, d);
    writer->writeString(0, "LARGE_RADIAL_DIMENSION");
    if (!writeEntity(d))
        return false;
    writer->writeString(100, "AcDbDimension");
    if (version >= DRW::AC1024)
        writer->writeInt16(280, 0);
    if (!d->getName().empty())
        writer->writeUtf8String(2, d->getName());
    writer->writeDouble(10, d->getCenterPoint().x);
    writer->writeDouble(20, d->getCenterPoint().y);
    writer->writeDouble(30, d->getCenterPoint().z);
    const DRW_Coord textPoint = d->getDxfTextPoint();
    writer->writeDouble(11, textPoint.x);
    writer->writeDouble(21, textPoint.y);
    writer->writeDouble(31, textPoint.z);
    int dimType = (d->type & ~0x07) | 4;
    if (!(dimType & 32))
        dimType += 32;
    writer->writeInt16(70, dimType);
    if (!d->getText().empty())
        writer->writeUtf8String(1, d->getText());
    writer->writeInt16(71, d->getAlign());
    if (d->getTextLineStyle() != 1)
        writer->writeInt16(72, d->getTextLineStyle());
    if (d->getTextLineFactor() != 1)
        writer->writeDouble(41, d->getTextLineFactor());
    writer->writeUtf8String(3, d->getStyle());
    if (d->measureValue != 0)
        writer->writeDouble(42, d->measureValue);
    if (d->getDir() != 0)
        writer->writeDouble(53, d->getDir());
    if (d->hdir != 0)
        writer->writeDouble(51, d->hdir);
    if (d->getFlipArrow1())
        writer->writeInt16(74, 1);
    if (d->getFlipArrow2())
        writer->writeInt16(75, 1);
    writer->writeDouble(210, d->getExtrusion().x);
    writer->writeDouble(220, d->getExtrusion().y);
    writer->writeDouble(230, d->getExtrusion().z);
    writer->writeString(100, "AcDbRadialDimensionLarge");
    writer->writeDouble(13, d->getChordPoint().x);
    writer->writeDouble(23, d->getChordPoint().y);
    writer->writeDouble(33, d->getChordPoint().z);
    writer->writeDouble(14, d->overrideCenterPoint.x);
    writer->writeDouble(24, d->overrideCenterPoint.y);
    writer->writeDouble(34, d->overrideCenterPoint.z);
    writer->writeDouble(15, d->jogPoint.x);
    writer->writeDouble(25, d->jogPoint.y);
    writer->writeDouble(35, d->jogPoint.z);
    writer->writeDouble(40, d->jogAngle);
    if (!dimensionXdata.empty() && !writeExtData(dimensionXdata))
        return false;
    return !writer->hasWriteError();
}
