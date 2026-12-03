// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DXF_SOURCE_CONTINUOUS_TRANSACTION_H
#define DXF_SOURCE_CONTINUOUS_TRANSACTION_H

#include "dwg_ac1024_ltype_member_wire.h"
#include "dxf_raster_output.h"
#include "dwgutil.h"
#include "libdxfrw.h"
#include <cmath>
#include <cstdint>
#include <string_view>
#include <typeinfo>
#include <vector>

// Private, caller-installed transaction check. Inputs are borrowed until
// finish(); the caller owns generation/callback accounting and the writer
// inspectors. Advance the caller-owned generation before invalidating any
// borrowed input. prepare() stages metadata; the writer reports metadata setup
// failure during write. Only the selected typed LINE projection is checked;
// source owner/LINE bytes, HEADER, other graph edges and native display are not.
namespace dxf_source_continuous_transaction {
struct Source {
    dwg_ac1024_ltype_member_wire::CensusInput census;
    const std::uint64_t* currentGeneration{nullptr};
    const DRW_Line* line{nullptr};
    const DRW_DwgFramePublication* linePublication{nullptr};
    std::uint64_t lineGeneration{0u}, linePublicationGeneration{0u};
    std::uint32_t lineCount{0u}, linePublicationCount{0u};
};
class Selected {
public:
    explicit Selected(dxfRW& writer) : writer_(writer) {}
    Selected(const Selected&) = delete;
    Selected& operator=(const Selected&) = delete;

    bool prepare(const Source& source) noexcept {
        ready_ = tables_ = blocks_ = entities_ = false;
        lineEmitted_ = 0u;
        source_ = source;
        if (!validSource()) return false;
        try {
            line_ = *source.line;
            type_ = *source.census.model;
            writer_.setCanonicalLineTypeMetadata(std::vector<DRW_LType>{type_});
            ready_ = true;
            return true;
        } catch (...) { return false; }
    }
    const DRW_Line& lineSnapshot() const noexcept { return line_; }

    bool tables(const dxfRW::DxfTablesWriteView& view) noexcept {
        if (!ready_ || tables_ || !validSource() || !sameLine(*source_.line, line_)
            || !viewMatches(view) || !mapped(type_.handle, 0x16u)) return false;
        const dx_ltype_output::ContinuousSourceProjection expected{type_.flags, type_.desc};
        if (!dx_ltype_output::inspectContinuous(view.bytes, view.binary, profile(view),
                                               5u, 0x16u, &expected)) return false;
        tables_ = true;
        return true;
    }
    bool section(const dxfRW::DxfObjectsWriteView& view, std::string_view name) noexcept {
        if (!ready_ || !tables_ || !validSource() || !sameLine(*source_.line, line_)
            || !viewMatches(view) || !mapped(type_.handle, 0x16u)) return false;
        if (name == "BLOCKS") {
            if (blocks_ || entities_) return false;
            blocks_ = true;
            return true;
        }
        if (name != "ENTITIES" || !blocks_ || entities_) return false;
        const auto* context = writer_.getWritingContext();
        if (!context) return false;
        const auto it = context->sourceHandleToMintedMap.find(line_.handle);
        if (it == context->sourceHandleToMintedMap.end() || !it->second
            || it->second == 5u || it->second == 0x16u
            || it->second == DRW::DxfModelSpaceBlockRecordHandle
            || !writer_.inspectDxfPlainLineOutput(view, it->second,
                    DRW::DxfModelSpaceBlockRecordHandle, line_)) return false;
        lineEmitted_ = it->second;
        entities_ = true;
        return true;
    }
    bool finish() noexcept {
        return ready_ && tables_ && blocks_ && entities_ && validSource()
            && sameLine(*source_.line, line_) && mapped(type_.handle, 0x16u)
            && lineEmitted_ != 0u && mapped(line_.handle, lineEmitted_);
    }
private:
    static bool sameDouble(double a, double b) noexcept {
        return a == b && (a != 0.0 || std::signbit(a) == std::signbit(b));
    }
    static bool sameLine(const DRW_Line& a, const DRW_Line& b) noexcept {
        return a.eType == b.eType && a.handle == b.handle && a.parentHandle == b.parentHandle
            && a.space == b.space && a.layer == b.layer && a.lineType == b.lineType
            && a.dwgLinetypeHandle() == b.dwgLinetypeHandle()
            && a.dwgLayerHandle() == b.dwgLayerHandle() && a.dwgLayerHandle64() == b.dwgLayerHandle64()
            && a.dwgLayerHandleRole() == b.dwgLayerHandleRole()
            && a.dwgReactorCount() == b.dwgReactorCount()
            && a.dwgXDictionaryFlag() == b.dwgXDictionaryFlag()
            && a.hasDwgCommonLinkTail() == b.hasDwgCommonLinkTail()
            && a.haveExtrusion == b.haveExtrusion && a.color == b.color && a.lWeight == b.lWeight && a.visible == b.visible
            && sameDouble(a.ltypeScale,b.ltypeScale) && sameDouble(a.thickness,b.thickness)
            && sameDouble(a.basePoint.x,b.basePoint.x) && sameDouble(a.basePoint.y,b.basePoint.y)
            && sameDouble(a.basePoint.z,b.basePoint.z) && sameDouble(a.secPoint.x,b.secPoint.x)
            && sameDouble(a.secPoint.y,b.secPoint.y) && sameDouble(a.secPoint.z,b.secPoint.z)
            && sameDouble(a.extPoint.x,b.extPoint.x) && sameDouble(a.extPoint.y,b.extPoint.y)
            && sameDouble(a.extPoint.z,b.extPoint.z) && a.material == b.material
            && a.plotStyle == b.plotStyle && a.color24 == b.color24 && a.colorName == b.colorName
            && a.transparency == b.transparency && a.shadow == b.shadow
            && a.shadowHandle == b.shadowHandle && a.fullVisualStyleHandle == b.fullVisualStyleHandle
            && a.faceVisualStyleHandle == b.faceVisualStyleHandle && a.edgeVisualStyleHandle == b.edgeVisualStyleHandle
            && a.extData.empty() && a.appData.empty() && a.reactorHandles.empty()
            && a.pendingAppIdResolutions.empty() && a.pendingLayerRefResolutions.empty()
            && a.xDictHandle == b.xDictHandle && a.numProxyGraph == b.numProxyGraph
            && a.proxyGraphics.empty() && a.hasDataStorageRecord == b.hasDataStorageRecord
            && a.hasDataStorageBinaryData() == b.hasDataStorageBinaryData()
            && a.dataStorageHandle == b.dataStorageHandle && a.dataStorageHandleKey.empty()
            && a.dataStorageData.empty() && a.dataStorageSegmentIndex == b.dataStorageSegmentIndex
            && a.dataStorageSchemaIndex == b.dataStorageSchemaIndex
            && a.hasDataStoragePayloadMarker == b.hasDataStoragePayloadMarker
            && a.dataStoragePayloadMarkerOffset == b.dataStoragePayloadMarkerOffset
            && a.dataStoragePayloadMarkerLength == b.dataStoragePayloadMarkerLength
            && a.dataStoragePayloadMarkerSection.empty()
            && a.hasDwgAcDbColorHandle() == b.hasDwgAcDbColorHandle()
            && a.dwgAcDbColorHandle() == b.dwgAcDbColorHandle();
    }
    bool validSource() const noexcept {
        using namespace dwg_ac1024_ltype_member_wire;
        CensusProof proof;
        if (!source_.currentGeneration || !source_.line || !source_.linePublication
            || source_.census.generation == 0u || *source_.currentGeneration != source_.census.generation
            || source_.lineGeneration != source_.census.generation
            || source_.linePublicationGeneration != source_.census.generation
            || source_.lineCount != 1u || source_.linePublicationCount != 1u
            || !inspectCensus(source_.census, proof)) return false;
        const auto& line = *source_.line;
        const auto& p = *source_.linePublication;
        if (typeid(line) != typeid(DRW_Line) || line.lineType != "CONTINUOUS"
            || line.dwgLinetypeHandle() != 0u || line.eType != DRW::LINE || line.space != DRW::ModelSpace
            || !line.handle || line.handle == DRW::NoHandle || line.handle == proof.control
            || line.handle == proof.member || p.m_version != DRW::AC1024
            || p.m_handle != line.handle || !p.m_hasSourceLocation
            || p.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || p.m_encodedType != dwgType::LINE || p.m_resolvedType != dwgType::LINE
            || !p.m_isEntity || p.m_isCustomClass || p.m_parentHandle != line.parentHandle
            || p.m_carrier != DRW_DwgFramePublication::Carrier::Typed
            || p.m_classStreamOrdinal || !p.m_className.empty()) return false;
        unsigned matched = 0u;
        for (const auto& row : source_.census.coverage->m_entries) {
            if (row.m_handle != line.handle) {
                if (row.m_sourceMapOrdinal == p.m_sourceMapOrdinal
                    || (row.m_sourceOffsetSpace == p.m_sourceOffsetSpace
                        && row.m_sourceOffset == p.m_sourceOffset)) return false;
                continue;
            }
            if (++matched != 1u || row.m_sourceOffset != p.m_sourceOffset
                || row.m_sourceMapOrdinal != p.m_sourceMapOrdinal
                || row.m_sourceOffsetSpace != p.m_sourceOffsetSpace) return false;
        }
        return matched == 1u;
    }
    bool mapped(std::uint32_t source, std::uint32_t output) noexcept {
        const auto* context = writer_.getWritingContext();
        if (!context) return false;
        const auto it = context->sourceHandleToMintedMap.find(source);
        return it != context->sourceHandleToMintedMap.end() && it->second == output;
    }
    static dx_raster_output::Profile profile(const dxfRW::DxfObjectsWriteView& view) noexcept {
        return view.compatibilityProfile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
    }
    bool viewMatches(const dxfRW::DxfObjectsWriteView& view) const noexcept {
        return (profile_ == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                || profile_ == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy)
            && view.version == DRW::AC1024 && view.binary == binary_
            && view.compatibilityProfile == profile_;
    }
public:
    // The caller fixes encoding/profile before the write and supplies the
    // corresponding values here; mutation between stages is refused.
    void outputProfile(bool binary, dxfRW::DxfCompatibilityProfile value) noexcept {
        binary_ = binary; profile_ = value;
    }
private:
    dxfRW& writer_; Source source_{}; DRW_Line line_{}; DRW_LType type_{};
    std::uint32_t lineEmitted_{0u};
    bool ready_{false}, tables_{false}, blocks_{false}, entities_{false}, binary_{false};
    dxfRW::DxfCompatibilityProfile profile_{dxfRW::DxfCompatibilityProfile::StandaloneSafe};
};
} // namespace dxf_source_continuous_transaction
#endif
