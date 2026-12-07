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
std::string_view dxfLayerNameForWrite(std::string_view name) noexcept;
}

namespace {
std::string_view dxfLayerNameForWrite(std::string_view name) noexcept{
    return dxfAsciiNameEquals(name, legacyDynamicConstraintLayerName)
        ? dynamicConstraintLayerName : name;
}
}

bool dxfRW::rejectDxfWriteWithReason(const char* recordName,
                                     const char* reason) noexcept {
    m_writeError = true;
    if (recordName != nullptr && reason != nullptr
        && m_dxfWriteAttemptActive) {
        try {
            const std::string label = std::string(recordName)
                + " (" + reason + ")";
            std::size_t& count = m_leftOut[label];
            if (count != std::numeric_limits<std::size_t>::max())
                ++count;
        } catch (...) {
            // Reporting is best-effort under allocation failure; the strict
            // write failure remains set and no output can be published.
        }
    }
    return false;
}

bool dxfRW::failDxfWrite() noexcept {
    m_writeError = true;
    return false;
}

bool dxfRW::planSourceBlockRecordHandles() {
    std::map<std::string, std::uint32_t> sourceNames;
    std::map<std::uint32_t, std::string> sourceHandles;
    m_sourceBlockRecordNamesByHandle.clear();
    for (const DRW_Block_Record& record : m_sourceBlockRecords) {
        const std::string key = dxfSymbolNameKey(record.name);
        if (record.handle == DRW::NoHandle || key.empty()) {
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure, "block-source-identity",
                "source BLOCK_RECORD identity is null or unnamed");
            return failDxfWrite();
        }
        if (m_writingContext.sourceHandleToWrittenTableMap.count(
                record.handle) != 0) {
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure, "block-source-identity",
                "source handle is shared by a BLOCK_RECORD and another table record",
                0, false, record.handle, true);
            return failDxfWrite();
        }
        const auto name = sourceNames.emplace(key, record.handle);
        const auto handle = sourceHandles.emplace(record.handle, key);
        if ((!name.second && name.first->second != record.handle)
            || (!handle.second && handle.first->second != key)) {
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure, "block-source-identity",
                "source BLOCK_RECORD identity is ambiguous", 0, false,
                record.handle, true);
            return failDxfWrite();
        }
        std::uint32_t emitted = DRW::NoHandle;
        if (key == "*MODEL_SPACE")
            emitted = DRW::DxfModelSpaceBlockRecordHandle;
        else if (key == "*PAPER_SPACE")
            emitted = DRW::DxfPaperSpaceBlockRecordHandle;
        else {
            const auto planned = blockMap.find(key);
            if (planned != blockMap.end())
                emitted = planned->second;
        }
        if (emitted == DRW::NoHandle) {
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure, "block-source-target",
                "source BLOCK_RECORD has no emitted block definition", 0,
                false, record.handle, true);
            return failDxfWrite();
        }
        m_sourceBlockRecordHandles.emplace(record.handle, emitted);
        const auto named = m_sourceBlockRecordNamesByHandle.emplace(
            record.handle, key);
        if (!named.second && named.first->second != key) {
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "block-source-identity",
                "source BLOCK_RECORD handle has multiple names", 0, false,
                record.handle, true);
            return failDxfWrite();
        }
    }
    return true;
}

bool dxfRW::sourceBlockRecordLayoutHandle(
    std::uint32_t emittedBlockRecord,
    std::uint32_t& sourceLayoutHandle) const noexcept {
    sourceLayoutHandle = 0;
    for (const DRW_Block_Record& record : m_sourceBlockRecords) {
        const auto emitted = m_sourceBlockRecordHandles.find(record.handle);
        if (emitted == m_sourceBlockRecordHandles.end()
            || emitted->second != emittedBlockRecord
            || record.layoutHandle == 0)
            continue;
        if (sourceLayoutHandle != 0
            && sourceLayoutHandle != record.layoutHandle)
            return false;
        sourceLayoutHandle = record.layoutHandle;
    }
    return true;
}

bool dxfRW::writeSourceBlockRecordLayoutLink(
    std::uint32_t emittedBlockRecord) {
    if (version < DRW::AC1015)
        return true;
    std::uint32_t sourceLayoutHandle = 0;
    if (!sourceBlockRecordLayoutHandle(emittedBlockRecord,
                                       sourceLayoutHandle))
        return failDxfWrite();
    if (sourceLayoutHandle != 0)
        writer->writeString(
            340, toHexStr(remapObjectHandle(sourceLayoutHandle)));
    return !writer->hasWriteError();
}

bool dxfRW::writeSourceBlockRecordExtensionDictionary(
    std::uint32_t emittedBlockRecord) {
    std::uint32_t sourceDictionaryHandle = 0;
    for (const DRW_Block_Record& record : m_sourceBlockRecords) {
        const auto emitted = m_sourceBlockRecordHandles.find(record.handle);
        if (emitted == m_sourceBlockRecordHandles.end()
            || emitted->second != emittedBlockRecord
            || record.xDictHandle == 0)
            continue;
        if (sourceDictionaryHandle != 0
            && sourceDictionaryHandle != record.xDictHandle)
            return failDxfWrite();
        sourceDictionaryHandle = record.xDictHandle;
    }
    if (sourceDictionaryHandle == 0)
        return true;
    const std::uint32_t emittedDictionaryHandle =
        remapObjectHandle(sourceDictionaryHandle);
    if (emittedDictionaryHandle == 0 || writer == nullptr)
        return failDxfWrite();
    writer->writeString(102, "{ACAD_XDICTIONARY");
    writer->writeString(360, toHexStr(emittedDictionaryHandle));
    writer->writeString(102, "}");
    return !writer->hasWriteError();
}

bool dxfRW::validateHatchPayload(const DRW_Hatch *ent) const {
    const auto validInt16 = [](std::size_t value) {
        return value <= static_cast<std::size_t>(
            std::numeric_limits<std::uint16_t>::max());
    };
    if (ent == nullptr)
        return false;
    const auto *mpolygon = dynamic_cast<const DRW_MPolygon*>(ent);
    const bool hasGradientPayload = hasHatchGradientDxfPayload(*ent);
    // Gradient group codes are documented in Autodesk's R2004-era DXF
    // reference. Keep older target profiles lossless by refusing to emit them.
    if (!ent->validateDxf()
        // DRW_Hatch::validateDxf is non-virtual to preserve the public ABI;
        // explicitly validate the additional MPOLYGON fill CMC profile too.
        || (mpolygon != nullptr && !mpolygon->validateDxf())
        || !isSafeDxfRecordText(ent->name)
        || ent->isGradient < 0 || ent->isGradient > 1
        || (hasGradientPayload && version < DRW::AC1018)
        || (hasGradientPayload && !isSafeDxfRecordText(ent->gradName))
        || (hasGradientPayload && (!std::isfinite(ent->gradAngle)
            || !std::isfinite(ent->gradShift)
            || !std::isfinite(ent->gradTint)))
        || !isFiniteDxfCoord(ent->basePoint)
        || !isFiniteDxfCoord(ent->extPoint)
        || ent->solid < 0 || ent->solid > 1
        || ent->associative < 0 || ent->associative > 1
        || ent->hstyle < 0 || ent->hstyle > 2
        || ent->hpattern < 0 || ent->hpattern > 2
        || ent->doubleflag < 0 || ent->doubleflag > 1
        || !std::isfinite(ent->angle) || !std::isfinite(ent->scale)
        || !std::isfinite(ent->pixelSize)
        || ent->looplist.size() > static_cast<std::size_t>(DRW_Hatch::kMaxDxfItems)
        || ent->patternLines.size() > static_cast<std::size_t>(DRW_Hatch::kMaxDxfItems)
        || ent->seedPoints.size() > static_cast<std::size_t>(DRW_Hatch::kMaxDxfItems)
        || ent->gradColors.size() > static_cast<std::size_t>(DRW_Hatch::kMaxDxfItems)
        || ent->seedPoints.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())
        || ent->gradColors.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        return false;

    const auto validBoundaryEntity = [](const std::shared_ptr<DRW_Entity>& value) {
        if (!value || !isValidDxfEntityFields(*value))
            return false;
        switch (value->eType) {
        case DRW::LINE: {
            const auto* line = dynamic_cast<const DRW_Line*>(value.get());
            return line != nullptr && line->basePoint.z == 0.0
                && line->secPoint.z == 0.0;
        }
        case DRW::ARC: {
            const auto* arc = dynamic_cast<const DRW_Arc*>(value.get());
            return arc != nullptr && arc->basePoint.z == 0.0;
        }
        case DRW::ELLIPSE: {
            const auto* ellipse = dynamic_cast<const DRW_Ellipse*>(value.get());
            // HATCH/MPOLYGON ellipse edges encode a 2D OCS center and
            // major-axis vector; their elevation belongs to the parent.
            // Refuse Z components that have no edge-group representation,
            // including any introduced by normalization.
            if (ellipse == nullptr || ellipse->basePoint.z != 0.0
                || ellipse->secPoint.z != 0.0)
                return false;
            DRW_Ellipse normalized = *ellipse;
            normalized.correctAxis();
            return normalized.ratio <= 1.0
                && normalized.secPoint.z == 0.0
                && isValidDxfEllipseGeometry(normalized)
                && std::isfinite(normalized.staparam * ARAD)
                && std::isfinite(normalized.endparam * ARAD);
        }
        case DRW::SPLINE: {
            const auto *spline = dynamic_cast<const DRW_Spline*>(value.get());
            if (spline == nullptr || !spline->validateHatchBoundaryDxf()
                || spline->tgStart.z != 0.0 || spline->tgEnd.z != 0.0
                || std::any_of(spline->fitlist.cbegin(), spline->fitlist.cend(),
                    [](const auto& p) { return !p || p->z != 0.0; }))
                return false;
            // DWG HATCH stores a 2D control and, for rational curves, a
            // separate weight; the reader mirrors that weight into legacy Z.
            // Accept that exact mirror (or an implicit unit weight) while
            // refusing geometric Z that the DXF edge cannot carry.
            for (std::size_t i = 0; i < spline->controllist.size(); ++i) {
                const auto& p = spline->controllist[i];
                if (!p) return false;
                if (p->z == 0.0) continue;
                if (!spline->weightlist.empty()
                    && p->z == spline->weightlist[i]) continue;
                if ((spline->flags & 4) != 0 && spline->weightlist.empty()
                    && p->z == 1.0) continue;
                return false;
            }
            return true;
        }
        default:
            return false;
        }
    };

    for (const auto& loop : ent->looplist) {
        if (!loop || loop->type < 0
            || loop->type > std::numeric_limits<std::uint16_t>::max()
            || !validInt16(loop->m_boundaryHandles.size())
            || std::any_of(loop->m_boundaryHandles.cbegin(),
                           loop->m_boundaryHandles.cend(),
                           [](std::uint32_t handle) {
                               return handle == 0u
                                   || handle == DRW::NoHandle;
                           }))
            return false;

        if ((loop->type & 2) != 0) {
            if (loop->objlist.size() != 1)
                return false;
            const auto *polyline =
                dynamic_cast<const DRW_LWPolyline*>(loop->objlist.front().get());
            if (polyline == nullptr || !polyline->validatePayloadFields()
                || (polyline->flags & ~1) != 0 || polyline->width != 0.0
                || std::any_of(polyline->vertlist.cbegin(), polyline->vertlist.cend(),
                    [](const auto& v) { return !v || v->stawidth != 0.0
                        || v->endwidth != 0.0 || v->identifier != 0; }))
                return false;
            continue;
        }

        if (loop->objlist.size() > static_cast<std::size_t>(DRW_Hatch::kMaxDxfItems))
            return false;
        for (const auto& edge : loop->objlist) {
            if (!validBoundaryEntity(edge))
                return false;
        }
    }

    for (const auto& line : ent->patternLines) {
        if (!std::isfinite(line.angle) || !std::isfinite(line.baseX)
            || !std::isfinite(line.baseY) || !std::isfinite(line.offsetX)
            || !std::isfinite(line.offsetY) || !validInt16(line.dashList.size())
            || !std::all_of(line.dashList.cbegin(), line.dashList.cend(),
                            [](double value) { return std::isfinite(value); }))
            return false;
    }
    for (const auto& point : ent->seedPoints) {
        if (!isFiniteDxfCoord(point))
            return false;
    }
    if (ent->isGradient != 0) {
        if (ent->gradReserved != 0
            || (ent->singleColor != 0 && ent->singleColor != 1)
            || ent->gradColors.size() != 2u
            || ent->gradColors[0].value != 0.0
            || ent->gradColors[1].value != 1.0
            || !std::isfinite(ent->gradAngle)
            || !std::isfinite(ent->gradShift)
            || !std::isfinite(ent->gradTint)
            || (ent->singleColor == 1
                && (ent->gradTint < 0.0 || ent->gradTint > 1.0)))
            return false;
        for (const auto& stop : ent->gradColors) {
            const bool hasRgb = stop.rgb >= 0;
            const bool hasAci = stop.aciColor != 0;
            const bool mappedColorMethod = stop.colorMethod == 0
                ? !(hasRgb && hasAci)
                : stop.colorMethod == 0xC0u
                    ? !hasRgb && stop.aciColor == 256
                    : stop.colorMethod == 0xC1u
                        ? !hasRgb && stop.aciColor == 0
                : stop.colorMethod == 0xC2u
                    ? hasRgb && !hasAci
                    : stop.colorMethod == 0xC3u
                        ? !hasRgb && hasAci && stop.aciColor <= 255
                        : false;
            if (!std::isfinite(stop.value) || stop.rgb < -1
                || stop.rgb > 0xFFFFFF || stop.aciColor < 0
                || stop.aciColor > 256
                || !mappedColorMethod
                || !isSafeDxfRecordText(stop.colorName)
                || !isSafeDxfRecordText(stop.colorBookName))
                return false;
        }
    }

    if (mpolygon != nullptr) {
        if (!std::isfinite(mpolygon->xDirX) || !std::isfinite(mpolygon->xDirY)
            || mpolygon->fillColorAci < 0
            || mpolygon->fillColorAci > 256
            || mpolygon->fillColorRgb < -1
            || mpolygon->fillColorRgb > 0xFFFFFF
            || (mpolygon->annotatedBoundary != 0
                && mpolygon->annotatedBoundary != 1)
            || mpolygon->degenerateLoops < 0
            // Autodesk documents group 63 as the MPOLYGON fill ACI. The
            // accepted color-index domain is 0..256 (BYBLOCK/BYLAYER are the
            // special endpoints); this field has no MPOLYGON color-book
            // extension, so preserve that DWG-only CMC field separately.
            || !mpolygon->fillColorBookName.empty()
            || !isSafeDxfRecordText(mpolygon->fillColorName))
            return false;
    }
    return true;
}

bool dxfRW::preflightTableEntry(const DRW_TableEntry *ent) {
    if (!preflightDxfWrite() || ent == nullptr) {
        m_writeError = true;
        return false;
    }
    if (ent->reactorHandles.size() > dwgSafety::MaxReactorCount) {
        m_writeError = true;
        return false;
    }
    // The native presence bit is not the opaque DataStorage payload. Typed
    // table/object emission has no ACDS carrier contract; never erase it by
    // writing only modeled fields. Modeler entities use their separate route.
    if (ent->hasDataStorageBinaryData()) {
        recordOperationDiagnostic(DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure, "table-entry-datastorage-unsupported",
            "typed table/object DataStorage requires a qualified payload preservation route or explicit reconstruction");
        m_writeError = true;
        return false;
    }
    if (version < DRW::AC1014) {
        if (!ent->appData.empty() || !ent->reactorHandles.empty()
            || ent->xDictHandle != 0) {
            m_writeError = true;
            return false;
        }
    } else if (!isValidDxfAppData(ent->appData)) {
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::writeEntity(DRW_Entity *ent, bool captureSourceHandle,
                        std::uint32_t ownerOverride) {
    if (!preflightEntity(ent))
        return false;
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    // On entry, ent->handle is a SOURCE-handle key seeded by the filter from
    // RS_Entity::sourceHandle() (getEntityAttributes). A unique source may
    // already have a planned handle so BLOCK_RECORD {BLKREFS} can refer to it.
    const std::uint32_t sourceHandle = ent->handle;
    if (captureSourceHandle && sourceHandle != 0
        && (m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0
            || m_plannedDxfGroupSourceHandles.count(sourceHandle) != 0))
        return failDxfWrite();
    const bool isModelerEntity =
        dynamic_cast<DRW_ModelerGeometry *>(ent) != nullptr;
    if (captureSourceHandle && sourceHandle != 0) {
        const bool alreadyWritten =
            m_writingContext.writtenSourceEntityHandles.count(sourceHandle)
            != 0;
        const bool sourceIdentityAmbiguous =
            m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0;
        if (alreadyWritten
            && (!sourceIdentityAmbiguous || isModelerEntity
                || m_writingContext.modelerSourceHandleToMintedMap.count(
                       sourceHandle) != 0)) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "dxf-duplicate-source-entity-handle",
                "a source entity handle identifies more than one emitted entity");
            // A source identity must not name two emitted records. In
            // particular, a code-320 key cannot disambiguate modeler siblings
            // even if source-handle planning reused the same output handle.
            // Ordinary duplicates are admissible only when an earlier graph
            // scan marked the source identity ambiguous; each then receives
            // a fresh output handle and the ambiguous source key is omitted
            // from remapping.
            return failDxfWrite();
        }
        if (!alreadyWritten) {
            const std::size_t mutationCheckpoint =
                m_dxfWriteMutations.size();
            if (m_recordStateScopeDepth != 0) {
                m_dxfWriteMutations.push_back({
                    DxfWriteMutationKind::WrittenSourceEntityHandleInsert,
                    {}, sourceHandle, 0, false});
            }
            try {
                const auto inserted =
                    m_writingContext.writtenSourceEntityHandles.insert(
                        sourceHandle);
                if (!inserted.second)
                    m_dxfWriteMutations.resize(mutationCheckpoint);
            } catch (...) {
                m_dxfWriteMutations.resize(mutationCheckpoint);
                throw;
            }
        }
    }
    std::uint32_t emittedHandle = 0;
    if (captureSourceHandle && sourceHandle != 0
        && m_writingContext.ambiguousSourceHandles.count(sourceHandle) == 0) {
        const auto planned = m_writingContext.sourceHandleToMintedMap.find(
            sourceHandle);
        if (planned != m_writingContext.sourceHandleToMintedMap.end())
            emittedHandle = planned->second;
    }
    if (emittedHandle == 0) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    }
    ent->handle = emittedHandle;
    if (captureSourceHandle && sourceHandle != 0
        && m_writingContext.ambiguousSourceHandles.count(sourceHandle) == 0) {
        // emplace (NOT operator[]): keeps the FIRST-seen source->minted mapping.
        // captureSourceHandle is false on the VERTEX/SEQEND parent re-entries from
        // writePolyline/writeInsert, which call writeEntity(ent) AGAIN on the SAME
        // parent whose handle was already minted -- so sourceHandle there is a
        // stale MINTED handle (>= FIRSTHANDLE), not a real source. Recording those
        // would POLLUTE the map: a real source handle (also commonly >= FIRSTHANDLE)
        // can numerically equal a stale minted key, and emplace keeping the
        // first-seen would then SHADOW the genuine mapping -> GROUP 340 (resolved
        // via sourceHandleToMintedMap) would mis-point or drop a member. Gating on
        // the call SITE (not the handle value) is correct because a real source
        // handle is indistinguishable from a minted one by value alone.
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::SourceHandleInsert, {}, sourceHandle,
                ent->handle, false});
        }
        try {
            const auto inserted =
                m_writingContext.sourceHandleToMintedMap.emplace(
                    sourceHandle, ent->handle);
            if (!inserted.second)
                m_dxfWriteMutations.resize(mutationCheckpoint);
        } catch (...) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            throw;
        }

        if (isModelerEntity) {
            const auto source =
                m_writingContext.sourceHandleToMintedMap.find(sourceHandle);
            if (source == m_writingContext.sourceHandleToMintedMap.end()
                || source->second != ent->handle) {
                return failDxfWrite();
            }
            const auto modeler =
                m_writingContext.modelerSourceHandleToMintedMap.find(
                    sourceHandle);
            if (modeler !=
                m_writingContext.modelerSourceHandleToMintedMap.end()) {
                return failDxfWrite();
            }
            const std::size_t modelerMutationCheckpoint =
                m_dxfWriteMutations.size();
            if (m_recordStateScopeDepth != 0) {
                m_dxfWriteMutations.push_back({
                    DxfWriteMutationKind::ModelerSourceHandleInsert, {},
                    sourceHandle, ent->handle, false});
            }
            try {
                const auto inserted =
                    m_writingContext.modelerSourceHandleToMintedMap.emplace(
                        sourceHandle, ent->handle);
                if (!inserted.second)
                    m_dxfWriteMutations.resize(modelerMutationCheckpoint);
            } catch (...) {
                m_dxfWriteMutations.resize(modelerMutationCheckpoint);
                throw;
            }
        }
    }
    writer->writeString(5, toHexStr(ent->handle));
    // R2000+ DXF requires a code-330 owner handle (soft-pointer to the owning
    // BLOCK_RECORD) on every entity. Without it ezdxf/AutoCAD treat the entity
    // as an orphan and emit a recover/audit warning. Resolution priority:
    //   1) an already-minted ownerOverride, or a translated source parent;
    //   2) the active BLOCK_RECORD (currHandle) while writingBlock is true --
    //      writeBlock() latches it for every user block in the BLOCKS section;
    //   3) the fixed Model_Space (0x1F) / Paper_Space (0x1E) BLOCK_RECORD
    //      handles by ent->space, for entities in the ENTITIES section.
    bool paperSpaceEntity = ent->space == DRW::PaperSpace;
    if (version > DRW::AC1014) {
        // ownerOverride and currHandle are already output identities. Only a
        // source parentHandle is translated: a source may numerically equal
        // a fixed/minted handle, so applying the map twice changes ownership.
        std::uint32_t ownerHandle = ownerOverride;
        if (ownerOverride == DRW::NoHandle && ent->parentHandle != DRW::NoHandle) {
            const auto sourceOwner = m_sourceBlockRecordHandles.find(ent->parentHandle);
            if (sourceOwner != m_sourceBlockRecordHandles.end()) {
                ownerHandle = sourceOwner->second;
            } else if (m_requireResolvedBlockOwners) {
                recordOperationDiagnostic(DRW::OperationPhase::Entities,
                    DRW::OperationCause::ValidationFailure, "unresolved-block-owner",
                    "explicit source entity owner has no emitted BLOCK_RECORD", 0,
                    false, ent->parentHandle, true);
                return failDxfWrite();
            } else {
                ownerHandle = ent->parentHandle;
            }
        }
        if (ownerHandle == 0) {
            if (writingBlock)
                ownerHandle = static_cast<std::uint32_t>(currHandle);
            else
                ownerHandle = (ent->space == DRW::PaperSpace)
                    ? DRW::DxfPaperSpaceBlockRecordHandle
                    : DRW::DxfModelSpaceBlockRecordHandle;
        }
        if (ownerHandle == DRW::DxfPaperSpaceBlockRecordHandle)
            paperSpaceEntity = true;
        else if (ownerHandle == DRW::DxfModelSpaceBlockRecordHandle)
            paperSpaceEntity = false;
        writer->writeString(330, toHexStr(ownerHandle));
    }
    if (!writeEntityReferenceGroups(ent))
        return false;
    if (version >= DRW::AC1014 && !writeAppData(ent->appData)) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbEntity");
    }
    if (paperSpaceEntity)
        writer->writeInt16(67, 1);
    if (version > DRW::AC1009) {
        writer->writeUtf8String(8, dxfLayerNameForWrite(ent->layer));
        writer->writeUtf8String(6, ent->lineType);
    } else {
        writer->writeUtf8Caps(
            8, std::string(dxfLayerNameForWrite(ent->layer)));
        writer->writeUtf8Caps(6, ent->lineType);
    }
    writer->writeInt16(62, ent->color);
    if (version > DRW::AC1015 && ent->color24 >= 0) {
        writer->writeInt32(420, ent->color24);
    }
    if (version > DRW::AC1015 && !ent->colorName.empty()) {
        writer->writeUtf8String(430, ent->colorName);
    }
    // linetype scale(48) + visibility(60) — both read by DRW_Entity::parseCode
    // and symmetric on the DWG path; previously dropped on DXF save, so a
    // per-entity linetype scale or an invisible entity was lost on DWG→DXF.
    // 60: 0=visible (default, omitted), 1=invisible. (write-review pass-2 #11)
    if (version > DRW::AC1009 && ent->ltypeScale != 1.0) {
        writer->writeDouble(48, ent->ltypeScale);
    }
    if (version > DRW::AC1009 && !ent->visible) {
        writer->writeInt16(60, 1);
    }
    if (version > DRW::AC1018 && ent->shadow != DRW::CastAndReceieveShadows) {
        writer->writeInt16(284, static_cast<int>(ent->shadow));
    }
    // Material (347) is an R2007+ AcDbEntity field (ezdxf acdb_entity:347 ->
    // DXF2007); emitting it at R2004 is non-conformant.
    if (version > DRW::AC1018 && ent->material != DRW::MaterialByLayer) {
        writer->writeUtf8String(347,
                                toHexStr(emittedReference(ent->material)));
    }
    const auto* styleViewport = ent->eType == DRW::VIEWPORT
        ? dynamic_cast<const DRW_Viewport*>(ent) : nullptr;
    // A viewport's explicit null common carrier must survive beside a nonnull
    // subclass style; otherwise the markerless/derived-only read fallback would
    // replace that null with the unrelated subclass handle on readback.
    if (version > DRW::AC1018 && (ent->fullVisualStyleHandle != 0
            || (styleViewport != nullptr && styleViewport->visualStyleHandle != 0))) {
        writer->writeUtf8String(348,
                                toHexStr(emittedReference(
                                    ent->fullVisualStyleHandle)));
    }
    if (version > DRW::AC1014) {
        writer->writeInt16(370, DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight));
    }
    // Plot-style handle (390) is likewise R2007+ (ezdxf acdb_entity:390 ->
    // DXF2007).
    if (version > DRW::AC1018 && ent->plotStyle != DRW::DefaultPlotStyle) {
        writer->writeUtf8String(390, toHexStr(emittedReference(
            static_cast<std::uint32_t>(ent->plotStyle))));
    }
    if (version > DRW::AC1015 && ent->transparency != DRW::Opaque) {
        std::uint32_t dxfTransparency = 0;
        if (!DRW_Transparency::toDxfGroup440(ent->transparency,
                                              dxfTransparency))
            return failDxfWrite();
        if (dxfTransparency != 0u)
            writer->writeInt32(440, static_cast<std::int32_t>(dxfTransparency));
    }
    if (const auto* light = dynamic_cast<const DRW_Light*>(ent)) {
        if (((lightPreviewContext && lightPreviewContext->approved) || (hasTypedProxyGraphics(*ent)
                && ent->proxyGraphicsProvenance().replayAuthorized))
            && (!lightPreviewContext || !lightPreviewContext->approved || lightPreviewContext->writer != this
                || lightPreviewContext->entity != light
                || !matchesLightPreview(*ent, version, writer->getCodePage())))
            return failDxfWrite();
    }
    if (hasTypedProxyGraphics(*ent)
        && ent->proxyGraphicsProvenance().replayAuthorized) {
        const int countCode = version >= DRW::AC1024 ? 160 : 92;
        const bool countWritten = countCode == 160
            ? writer->writeInt64(
                  countCode,
                  static_cast<std::int64_t>(ent->proxyGraphics.size()))
            : writer->writeInt32(
                  countCode, static_cast<int>(ent->proxyGraphics.size()));
        if (!countWritten
            || !writeDxfBinaryChunks(writer.get(), ent->proxyGraphics))
            return failDxfWrite();
    }
    if (writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::writeSequenceEnd(const DRW_SeqEnd *footer,
                             std::uint32_t ownerHandle) {
    if (!preflightDxfWrite() || ownerHandle == DRW::NoHandle) {
        m_writeError = true;
        return false;
    }

    if (footer != nullptr) {
        if (!preflightEntity(footer))
            return false;
        DRW_SeqEnd emitted(*footer);
        emitted.eType = DRW::SEQEND;
        if (!writer->writeString(0, "SEQEND")
            || !writeEntity(&emitted, /*captureSourceHandle=*/true,
                            ownerHandle)
            || (!emitted.extData.empty()
                && !writeExtData(emitted.extData)))
            return false;
        return !writer->hasWriteError();
    }

    std::uint32_t sequenceHandle = 0;
    if (!allocateDxfHandle(sequenceHandle))
        return false;
    if (!writer->writeString(0, "SEQEND")
        || !writer->writeString(5, toHexStr(sequenceHandle))) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1014
        && !writer->writeString(330, toHexStr(ownerHandle))) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1009
        && (!writer->writeString(100, "AcDbEntity")
            || !writer->writeString(8, "0"))) {
        m_writeError = true;
        return false;
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeAppData(const std::list<std::list<DRW_Variant>>& appData) {
    if (!preflightDxfWrite())
        return false;
    // Validate every application-data group before writing its opener.  This
    // keeps malformed nesting or union storage from producing a partial 102
    // group in the containing record.
    const DxfClassifierProfile profile = writer->classifierProfile();
    const auto validGroup = [this, profile](const std::list<DRW_Variant>& group) {
        bool opened = false;
        int depth = 0;
        for (const DRW_Variant& data : group) {
            if (data.code() == 102) {
                if (data.type() != DRW_Variant::STRING
                    || data.content.s == nullptr)
                    return false;
                const std::string& marker = *data.content.s;
                if (!opened) {
                    if (marker.empty() || marker == "}")
                        return false;
                    opened = true;
                    depth = 1;
                } else if (marker == "}") {
                    if (--depth < 0)
                        return false;
                } else if (!marker.empty() && marker.front() == '{') {
                    if (++depth > DRW::kMaxDxfApplicationGroupNesting)
                        return false;
                } else {
                    return false;
                }
                continue;
            }
            if (!opened || depth == 0 || data.code() <= 0 || data.code() > 1071)
                return false;
            const DxfValueKind kind = dxfValueKindForCode(data.code(), profile);
            switch (data.type()) {
            case DRW_Variant::STRING:
                if (data.content.s == nullptr
                    || (kind != DxfValueKind::Str && kind != DxfValueKind::Bin
                        && !(kind == DxfValueKind::Unknown && !binFile)))
                    return false;
                break;
            case DRW_Variant::INTEGER: {
                const int value = data.i_val();
                if (kind == DxfValueKind::I16) {
                    // Preserve existing signed values and unsigned flag bits.
                    if (value < std::numeric_limits<std::int16_t>::min()
                        || value > std::numeric_limits<std::uint16_t>::max())
                        return false;
                } else if (kind == DxfValueKind::Bln) {
                    if (value != 0 && value != 1)
                        return false;
                } else if (kind != DxfValueKind::I32) {
                    return false;
                }
                break;
            }
            case DRW_Variant::INTEGER64:
                if (kind != DxfValueKind::I64)
                    return false;
                break;
            case DRW_Variant::DOUBLE:
                if (kind != DxfValueKind::Dbl || !std::isfinite(data.content.d))
                    return false;
                break;
            default:
                return false;
            }
        }
        return group.empty() || (opened && depth == 0);
    };

    for (const auto& group : appData) {
        if (!validGroup(group)) {
            m_writeError = true;
            return false;
        }
    }

    // Validate caller structure before invoking user code. Resolution may
    // remove optional references/groups, but cannot repair malformed nesting.
    // Keep only changed reference decisions: cloning every nested list and
    // DRW_Variant here duplicates opaque application data just to rewrite a
    // handful of owner handles.
    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& handle) {
        if (value.type() == DRW_Variant::INTEGER) {
            handle = static_cast<std::uint32_t>(value.i_val());
            return true;
        }
        if (value.type() != DRW_Variant::STRING || value.content.s == nullptr)
            return false;
        const std::string& text = *value.content.s;
        return DxfHex::parse(text.data(), text.data() + text.size(), handle);
    };

    if (!m_referenceResolver) {
        for (const auto& group : appData) {
            const DRW_Variant* opener = group.empty() ? nullptr : &group.front();
            const std::string_view marker = opener != nullptr
                    && opener->code() == 102
                    && opener->type() == DRW_Variant::STRING
                    && opener->content.s != nullptr
                ? std::string_view(*opener->content.s) : std::string_view{};
            const std::string_view name = !marker.empty()
                    && marker.front() == '{'
                ? marker.substr(1) : marker;
            const int referenceCode = name == "ACAD_REACTORS" ? 330
                                    : name == "ACAD_XDICTIONARY" ? 360 : 0;
            if (referenceCode == 0)
                continue;
            int depth = 0;
            for (const DRW_Variant& value : group) {
                if (value.code() == 102
                    && value.type() == DRW_Variant::STRING
                    && value.content.s != nullptr) {
                    const std::string& nested = *value.content.s;
                    if (depth == 0)
                        depth = 1;
                    else if (nested == "}")
                        --depth;
                    else if (!nested.empty() && nested.front() == '{')
                        ++depth;
                    continue;
                }
                if (depth != 1 || value.code() != referenceCode)
                    continue;
                std::uint32_t sourceHandle = 0u;
                if (!parseHandle(value, sourceHandle))
                    continue; // Preserve the existing opaque malformed route.
                if (sourceHandle == 0u) {
                    m_writeError = true;
                    return false;
                }
                const std::uint32_t emittedHandle =
                    remapObjectHandle(sourceHandle);
                if (emittedHandle == 0u) {
                    m_writeError = true;
                    return false;
                }
            }
        }
    }

    struct AppDataReferenceEmission {
        enum class Kind { OmitGroup, OmitValue, ReplaceHandle };
        std::size_t groupIndex;
        std::size_t valueIndex;
        Kind kind;
        std::uint32_t emittedHandle;
    };
    std::vector<AppDataReferenceEmission> referenceEmissions;
    if (m_referenceResolver) {
        std::size_t groupIndex = 0;
        for (const auto& group : appData) {
            const DRW_Variant* opener = group.empty() ? nullptr : &group.front();
            const std::string_view marker = opener != nullptr && opener->code() == 102
                    && opener->type() == DRW_Variant::STRING
                    && opener->content.s != nullptr
                ? std::string_view(*opener->content.s) : std::string_view{};
            const std::string_view name = !marker.empty() && marker.front() == '{'
                ? marker.substr(1) : marker;
            const int referenceCode = name == "ACAD_REACTORS" ? 330
                                    : name == "ACAD_XDICTIONARY" ? 360 : 0;
            if (referenceCode == 0) {
                ++groupIndex;
                continue;
            }

            const std::size_t firstGroupEmission = referenceEmissions.size();
            bool namesSomething = false;
            int depth = 0;
            std::size_t valueIndex = 0;
            for (const DRW_Variant& value : group) {
                const std::size_t currentValueIndex = valueIndex++;
                if (value.code() == 102
                    && value.type() == DRW_Variant::STRING
                    && value.content.s != nullptr) {
                    const std::string& nested = *value.content.s;
                    if (depth == 0)
                        depth = 1;
                    else if (nested == "}")
                        --depth;
                    else if (!nested.empty() && nested.front() == '{')
                        ++depth;
                    continue;
                }
                if (depth != 1 || value.code() != referenceCode)
                    continue;

                std::uint32_t sourceHandle = 0;
                if (!parseHandle(value, sourceHandle)) {
                    namesSomething = true;
                    continue;
                }
                if (sourceHandle == 0u) {
                    m_writeError = true;
                    return false;
                }
                const std::uint32_t emittedHandle =
                    resolveReference(sourceHandle);
                if (emittedHandle == 0) {
                    referenceEmissions.push_back({
                        groupIndex, currentValueIndex,
                        AppDataReferenceEmission::Kind::OmitValue, 0u});
                    continue;
                }
                referenceEmissions.push_back({
                    groupIndex, currentValueIndex,
                    AppDataReferenceEmission::Kind::ReplaceHandle,
                    emittedHandle});
                namesSomething = true;
            }
            // Preserve the existing rule: a known optional-reference group
            // with no parseable or surviving target emits no empty wrapper.
            if (!namesSomething) {
                referenceEmissions.resize(firstGroupEmission);
                referenceEmissions.push_back({
                    groupIndex, 0u,
                    AppDataReferenceEmission::Kind::OmitGroup, 0u});
            }
            ++groupIndex;
        }
    }

    std::size_t referenceEmissionIndex = 0;
    std::size_t groupIndex = 0;
    for (const auto &group : appData) {
        if (referenceEmissionIndex < referenceEmissions.size()
            && referenceEmissions[referenceEmissionIndex].groupIndex
                == groupIndex
            && referenceEmissions[referenceEmissionIndex].kind
                == AppDataReferenceEmission::Kind::OmitGroup) {
            ++referenceEmissionIndex;
            ++groupIndex;
            continue;
        }
        bool opened = false;
        int depth = 0;
        std::size_t valueIndex = 0;

        for (const auto &data : group) {
            const AppDataReferenceEmission* emission = nullptr;
            if (referenceEmissionIndex < referenceEmissions.size()
                && referenceEmissions[referenceEmissionIndex].groupIndex
                    == groupIndex
                && referenceEmissions[referenceEmissionIndex].valueIndex
                    == valueIndex) {
                emission = &referenceEmissions[referenceEmissionIndex++];
            }
            ++valueIndex;
            if (emission != nullptr
                && emission->kind
                    == AppDataReferenceEmission::Kind::OmitValue)
                continue;

            if (data.code() == 102) {
                if (data.type() != DRW_Variant::STRING
                    || data.content.s == nullptr) {
                    m_writeError = true;
                    return false;
                }
                const std::string_view originalMarker(*data.content.s);
                std::string prefixedMarker;
                std::string_view marker = originalMarker;
                if (!opened) {
                    if (marker.empty() || marker == "}") {
                        m_writeError = true;
                        return false;
                    }
                    if (marker.front() != '{') {
                        prefixedMarker.reserve(marker.size() + 1u);
                        prefixedMarker.push_back('{');
                        prefixedMarker.append(marker.data(), marker.size());
                        marker = prefixedMarker;
                    }
                    if (marker.size() == 1) {
                        m_writeError = true;
                        return false;
                    }
                    opened = true;
                    depth = 1;
                } else if (marker == "}") {
                    if (--depth < 0) {
                        m_writeError = true;
                        return false;
                    }
                } else if (!marker.empty() && marker.front() == '{') {
                    if (++depth > DRW::kMaxDxfApplicationGroupNesting) {
                        m_writeError = true;
                        return false;
                    }
                } else {
                    m_writeError = true;
                    return false;
                }
                if (!writer->preflightOpaqueText(marker)
                    || !writer->writeString(102, marker)) {
                    m_writeError = true;
                    return false;
                }
                continue;
            }
            if (!opened)
                continue;

            if (depth == 0) {
                m_writeError = true;
                return false;
            }

            bool written = false;
            if (emission != nullptr
                && emission->kind
                    == AppDataReferenceEmission::Kind::ReplaceHandle) {
                written = writer->writeString(
                    data.code(), toHexStr(emission->emittedHandle));
            } else {
                switch (data.type()) {
                case DRW_Variant::STRING: {
                    if (data.content.s == nullptr) {
                        m_writeError = true;
                        return false;
                    }
                    const std::string& originalValue = *data.content.s;
                    std::string remappedValue;
                    const std::string* value = &originalValue;
                    // With a consumer resolver installed, recognized app-data
                    // references are handled by the emission plan above, while
                    // foreign groups remain opaque. Without a resolver, apply
                    // the generic map only when it changes this value.
                    const bool preserveApplicationReference =
                        m_referenceResolver && depth > 0;
                    if (!preserveApplicationReference
                        && isDxfTranslatedHandleCode(data.code())) {
                        std::uint32_t parsed = 0;
                        const char* begin = originalValue.data();
                        const char* end = begin + originalValue.size();
                        if (DxfHex::parse(begin, end, parsed)) {
                            const std::uint32_t remapped = remapObjectHandle(parsed);
                            if (remapped != parsed) {
                                remappedValue = toHexStr(remapped);
                                value = &remappedValue;
                            }
                        }
                    }
                    if (writer->requiresLosslessText()
                        && (data.code() == 1000 || data.code() == 1001
                            || data.code() == 1003)) {
                        // These roles are already decoded by getString(), even
                        // inside102. Encode once; never decode a second time.
                        written = writer->writeUtf8String(data.code(), *value);
                    } else {
                        const auto kind = dxfValueKindForCode(data.code(), profile);
                        const bool rawUnknownAscii =
                            kind == DxfValueKind::Unknown && !binFile;
                        written = (kind == DxfValueKind::Bin
                            || isDxfHandleCode(data.code())
                            || writer->preflightOpaqueText(*value))
                            && (rawUnknownAscii
                                ? writer->writeRawString(data.code(), *value)
                                : writer->writeString(data.code(), *value));
                    }
                    break;
                }
                case DRW_Variant::INTEGER:
                    switch (dxfValueKindForCode(data.code(), profile)) {
                    case DxfValueKind::I16:
                        written = writer->writeInt16(data.code(), data.i_val());
                        break;
                    case DxfValueKind::I32:
                        written = writer->writeInt32(data.code(), data.i_val());
                        break;
                    case DxfValueKind::Bln:
                        written = writer->writeBool(data.code(), data.i_val() != 0);
                        break;
                    default:
                        break; // Every group was validated before any output.
                    }
                    break;
                case DRW_Variant::INTEGER64:
                    written = writer->writeInt64(data.code(), data.content.i64);
                    break;
                case DRW_Variant::DOUBLE:
                    written = std::isfinite(data.content.d)
                        && writer->writeDouble(data.code(), data.content.d);
                    break;
                default:
                    m_writeError = true;
                    return false;
                }
            }
            if (!written) {
                m_writeError = true;
                return false;
            }
        }

        if (opened && depth != 0) {
            m_writeError = true;
            return false;
        }
        if (!group.empty() && !opened) {
            m_writeError = true;
            return false;
        }
        ++groupIndex;
    }
    return true;
}

bool dxfRW::writeTableEntryAppData(const DRW_TableEntry& entry, bool emitReactors) {
    // Planned GROUP/IMAGE and other generated records can reach this shared
    // emission path without the direct typed-record preflight above.
    if (!preflightDxfWrite()
        || (entry.hasDataStorageBinaryData() && !preflightTableEntry(&entry)))
        return false;
    if (version < DRW::AC1014) {
        if (!entry.appData.empty() || (emitReactors && !entry.reactorHandles.empty())
            || entry.xDictHandle != 0) {
            m_writeError = true;
            return false;
        }
        return true;
    }

    const auto hasAppGroup = [&entry](const char *name) {
        for (const auto &group : entry.appData) {
            if (group.empty())
                continue;
            const DRW_Variant &opener = group.front();
            if (opener.code() != 102
                || opener.type() != DRW_Variant::STRING)
                continue;
            const std::string_view marker = opener.content.s
                ? std::string_view(*opener.content.s)
                : std::string_view{};
            const std::string_view normalized =
                (!marker.empty() && marker.front() == '{')
                    ? marker.substr(1)
                    : marker;
            if (normalized == name)
                return true;
        }
        return false;
    };

    std::vector<std::uint32_t> reactors;
    if (emitReactors && !entry.reactorHandles.empty()
        && !hasAppGroup("ACAD_REACTORS")) {
        if (!DRW::reserve(reactors,
                          static_cast<int>(entry.reactorHandles.size()))) {
            m_writeError = true;
            return false;
        }
        for (const std::uint32_t reactor : entry.reactorHandles) {
            if (reactor == 0u) {
                m_writeError = true;
                return false;
            }
            const std::uint32_t emitted = m_referenceResolver
                ? resolveReference(reactor) : remapObjectHandle(reactor);
            if (!m_referenceResolver && emitted == 0u) {
                m_writeError = true;
                return false;
            }
            if (emitted != 0u)
                reactors.push_back(emitted);
        }
    }
    const bool writeXDictionary = entry.xDictHandle != 0u
        && !hasAppGroup("ACAD_XDICTIONARY");
    std::uint32_t emittedXDictionary = 0u;
    if (writeXDictionary) {
        emittedXDictionary = m_referenceResolver
            ? resolveReference(entry.xDictHandle)
            : remapObjectHandle(entry.xDictHandle);
        if (!m_referenceResolver && emittedXDictionary == 0u) {
            m_writeError = true;
            return false;
        }
    }

    if (!reactors.empty()) {
        if (!writer->writeString(102, "{ACAD_REACTORS")) {
            m_writeError = true;
            return false;
        }
        for (const std::uint32_t reactor : reactors) {
            if (!writer->writeString(330, toHexStr(reactor))) {
                m_writeError = true;
                return false;
            }
        }
        if (!writer->writeString(102, "}")) {
            m_writeError = true;
            return false;
        }
    }
    if (writeXDictionary && emittedXDictionary != 0u) {
        if (!writer->writeString(102, "{ACAD_XDICTIONARY")
            || !writer->writeString(360, toHexStr(emittedXDictionary))
            || !writer->writeString(102, "}")) {
            m_writeError = true;
            return false;
        }
    }
    if (!writeAppData(entry.appData)) {
        m_writeError = true;
        return false;
    }
    return true;
}
