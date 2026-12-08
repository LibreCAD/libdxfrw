/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
bool dx_iface::finalizeDxfWrite() {
    const bool mlineGeometryTransaction=needsDxfMLineNoRawSectionsGuard();
    const char* finalizationPhase = "DWG SUNSTUDY output";
    bool finalizationSucceeded = false;
    bool finalizationFailureReported = false;
    struct FinalizationDiagnostic {
        bool enabled;
        bool& succeeded;
        bool& reported;
        const char*& phase;
        ~FinalizationDiagnostic() {
            if (enabled && !succeeded && !reported)
                std::cerr << "DXF finalization rejected during: " << phase
                          << '\n';
        }
    } finalizationDiagnostic{m_debugDwgOutputQualification,
                             finalizationSucceeded,
                             finalizationFailureReported,
                             finalizationPhase};
    const auto failFinalization = [this, &finalizationFailureReported](
            const char* phase) {
        if (m_debugDwgOutputQualification) {
            std::cerr << "DXF finalization rejected during: " << phase << '\n';
            finalizationFailureReported = true;
        }
        return false;
    };
    if (cData != nullptr
        && !hasUnchangedVerifiedSourceObservations(*cData))
        return failFinalization(
            "verified source observation snapshots at finalization");
    if (cData != nullptr
        && cData->m_verifiedStyleResourceSource != nullptr) {
        finalizationPhase = "DWG STYLE source and emitted-row binding";
        if (!dxfW
            || !hasUnchangedVerifiedStyleResourceSource(
                *cData, m_verifiedStyleControlSelected,
                m_verifiedStyleRecordSelected))
            return failFinalization(
                "DWG STYLE source snapshot at finalization");
        const std::uint32_t emitted =
            dxfW->dxfWriteEmittedSourceTableHandle(
                m_verifiedStyleRecordSelected);
        if (!dxfW->dxfWriteSourceTableHasIdentity(
                m_verifiedStyleRecordSelected, emitted, "STYLE", 0x3u)) {
            if (m_debugDwgOutputQualification) {
                std::cerr << "DWG STYLE final row mismatch: source=0x"
                          << std::hex << m_verifiedStyleRecordSelected
                          << " emitted=0x" << emitted << std::dec
                          << " count=" << dxfW->dxfWriteRecordHandleCount(emitted)
                          << " identity="
                          << dxfW->dxfWriteRecordHasIdentity(
                              emitted, "STYLE", "TABLES")
                          << " owner="
                          << dxfW->dxfWriteRecordHasOwner(emitted, 0x3u)
                          << '\n';
            }
            return failFinalization(
                "DWG STYLE emitted TABLES record identity");
        }
    }
    if (m_selectedDwgAssociativeSource != nullptr
        && !hasUnchangedSelectedDwgAssociativeNetworks())
        return failFinalization(
            "selected DWG associative source/projection snapshot");
    if (cData != nullptr && (!cData->sunStudies.empty() || !m_extensionSunStudyHandles.empty())) {
        if (!dxfW || !m_sunStudyOutputInspected || m_extensionSunStudyHandles.size() != 1u
            || !hasUnchangedSunStudyOutputGraph()) return false;
        const auto& study = cData->sunStudies.front();
        const auto emitted = dxfW->remapHandle(study.handle);
        const auto owner = dxfW->remapHandle(study.parentHandle);
        if (!dxfW->dxfWriteSourceObjectHasIdentity(study.handle, emitted, "SUNSTUDY", "OBJECTS", owner)
            || dxfW->dxfWriteRecordHandleCount(owner) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(owner, "DICTIONARY", "OBJECTS")) return false;
    }
    if (!finalizeLegacyPlot()) return failFinalization("legacy default plot source and output");
    if (!validateDxfBlockRecordInsertReferences(true))
        return failFinalization("BLOCK_RECORD INSERT references");
    if (!finalizeDwgLineTypeControlOutput())
        return failFinalization("LTYPE_CONTROL output");
    if (mlineGeometryTransaction
        && (!dxfW || !dxfW->dxfWriteNoRawSectionsObserved()))
        return failFinalization("MLINE raw-section transaction");
    if (mlineGeometryTransaction
        && m_dxfMLineDependencySourceLivePreflightPassed
        && (!mlineLayerSourceLiveProof(*cData,
                kMaxAdapterMLineDependencyProofWork, nullptr)
            || !mlineStyleDictionarySourceLiveProof(*cData,
                kMaxAdapterMLineDependencyProofWork, nullptr)
            || !mlineLtypeSourceLiveProof(*cData,
                kMaxAdapterMLineDependencyProofWork, nullptr)
            || !mlineStyleBodiesSourceLiveProof(*cData,
                kMaxAdapterMLineDependencyProofWork, nullptr)))
        return failFinalization("MLINE source dependency proof");
    if (!hasUnchangedDxfMLineStyles())
        return failFinalization("DXF MLINESTYLE source snapshot");
    if (!hasUnchangedDxfMLineConsumers())
        return failFinalization("DXF MLINE consumer source snapshot");
    if (!hasUnchangedDxfMLineLinetypes())
        return failFinalization("DXF MLINE LTYPE source snapshot");
    if (!hasUnchangedDwgMLeaderStyleOutputSources())
        return failFinalization("DWG MLEADERSTYLE source snapshot");
    if (!finalizeAerialDwgMLeaderStyleOutput())
        return failFinalization("DWG MLEADERSTYLE table and class bindings");
    if (!hasUnchangedDwgMLineStyleOutputSources())
        return failFinalization("DWG MLINESTYLE source snapshot");
    if (!hasUnchangedDwgLayoutOutputSources())
        return failFinalization("DWG LAYOUT source snapshot");
    if (!hasUnchangedDwgLayerStateOutputSource())
        return failFinalization("DWG LAYERSTATE source snapshot");
    if (!hasUnchangedDxfDynamicBlockReplaySources())
        return failFinalization("DXF dynamic-block replay source snapshot");
    if (!hasUnchangedDxfAssociativeReplaySources())
        return failFinalization("DXF associative replay source snapshot");
    if (m_dxfDynamicReplayPrepared && !m_dxfDynamicReplayInspected)
        return failFinalization("DXF dynamic-block staged output inspection");
    if (m_dxfAssociativeReplayPrepared && !m_dxfAssociativeReplayInspected)
        return failFinalization("DXF associative staged output inspection");
    if (!finalizeDwgProxyEntityObjectIds())
        return failFinalization("DWG proxy entity object IDs");
    if (!hasUnchangedDwgDynamicBlockOutputSources())
        return failFinalization("DWG dynamic-block source snapshot");
    if (!finalizeDwgDynamicBlockOutput())
        return failFinalization("DWG dynamic-block output");
    if (!finalizeDwgBlockRepresentationDataOutput())
        return failFinalization("DWG BLOCKREPRESENTATION output");
    if (!m_dwgMLineStyleOutputSources.empty() && !m_dwgMLineStylesInspected)
        return failFinalization("DWG MLINESTYLE staged inspection");
    if (!m_dwgLayoutOutputSources.empty()
        && (!m_dwgLayoutsObjectsInspected || !m_dwgLayoutBlocksInspected))
        return failFinalization("DWG LAYOUT staged inspection");
    if (!finalizeDwgLayerStateOutputDependencies())
        return failFinalization("DWG LAYERSTATE staged dependency identity");
    if (!m_dxfMLineLinetypes.empty() && !m_dxfMLineLinetypesInspected)
        return failFinalization("DXF MLINE LTYPE staged inspection");
    if (!m_dxfMLineStyles.empty() && !m_dxfMLineStylesInspected)
        return failFinalization("DXF MLINESTYLE staged inspection");
    if (needsDxfMLineConsumerInspection()
        && m_dxfMLineConsumerInspected != 3u)
        return failFinalization("DXF MLINE consumer staged inspection");
    if (!finalizeDxfWriteScaleDictionaryOutput(finalizationPhase)) return false;
    if (!finalizeDxfWriteRendererAndTableSnapshots(finalizationPhase)) return false;
    if (!finalizeDxfWriteMaterialAndExtensionBindings(finalizationPhase)) return false;
    if (!finalizeDxfWriteAcdsHistoryBindings(finalizationPhase)) return false;
    finalizationPhase = "HATCH planning and immutable object snapshots";
    if (m_hatchPlanningFailed || !hasUnchangedXrecordWriteSources()
        || !hasUnchangedExtensionDictionaryOwnerSources()
        || !hasUnchangedDwgGeoDataGraphs()
        || (cData != nullptr && !hasUnchangedStandardDwgObjectSources())
        || (cData != nullptr && !hasUnchangedRasterDwgSources()))
        return failFinalization("HATCH planning and immutable object snapshots");
    if (cData != nullptr && cData->sourceFormat == dx_source_format::DWG
        && !m_extensionDbColorHandles.empty()
        && !hasUnchangedDwgDbColorEedDependencies(*cData))
        return failFinalization("DWG DBCOLOR EED dependencies");
    if (!m_dwgGeoDataGraphs.empty()
        && (!m_dwgGeoDataTablesInspected || !m_dwgGeoDataObjectsInspected))
        return failFinalization("GEODATA staged output inspection");
    if (!finalizeStandardDwgOutputProofs())
        return failFinalization("standard DWG object output proofs");
    if (!finalizeDwgPlotSettingsOutputProofs())
        return failFinalization("DWG plot settings output proofs");
    if (!finalizeRasterOutputProofs())
        return failFinalization("raster output proofs");
    if (!finalizeDxfAssociativeGeometryOutput())
        return failFinalization("DXF associative geometry output");
    if (!finalizeDxfAssociativeValueOutput())
        return failFinalization("DXF associative value output");
    if (!finalizeDwgAssociativeVariables())
        return failFinalization("DWG associative variables");
    if (!finalizeDwgAssociativeDimensionDependencies())
        return failFinalization("DWG associative dimension dependencies");
    if (!finalizeGeneratedRootOutput())
        return failFinalization("generated root output binding");
    if (!finalizeDwgRenderSettingsOutput())
        return failFinalization("DWG render settings source and output binding");
    if (!finalizeDxfWriteGeoDataAndHatchBindings(finalizationPhase)) return false;
    if (!finalizeDwgIdBufferOutput()) return false;
    finalizationPhase = "strict complete opaque-output qualification";
    if (m_requireCompleteDwgOutputQualification && cData != nullptr
        && cData->sourceFormat == dx_source_format::DWG
        && cData->dwgReadOutcome.attempted
        && !hasCompletePendingOpaqueDwgOutputQualification()) {
        try {
            std::cerr
                << "DXF export finalization failed: "
                   "strict-complete conversion requires output qualification "
                   "for every opaque DWG callback (qualified="
                << m_pendingOpaqueDwgOutputQualificationFrameIdentities.size()
                << "/" << cData->dwgReadOutcome.opaqueViewCallbacks << ")\n";
        } catch (...) {
            // Diagnostics cannot authorize publication of incomplete output.
        }
        if (m_debugDwgOutputQualification) {
            std::cerr << "Opaque output proof profiles: TABLESTYLE sources="
                      << m_dwgTableStyleOutputSources.size()
                      << " inspected=" << m_dwgTableStylesInspected
                      << "; ModelDocViewStyle sources=detail/section "
                      << m_dwgDetailViewStyleOutputSources.size() << "/"
                      << m_dwgSectionViewStyleOutputSources.size()
                      << " inspected="
                      << m_dwgModelDocViewStylesInspected
                      << "; MLEADERSTYLE sources="
                      << m_dwgMLeaderStyleOutputSources.size()
                      << " inspected=" << m_dwgMLeaderStylesInspected
                      << "; CELLSTYLEMAP roots="
                      << m_extensionCellStyleMapHandles.size()
                      << "; SECTIONVIEWSTYLE roots="
                      << m_extensionSectionViewStyleHandles.size()
                      << "; DETAILVIEWSTYLE roots="
                      << m_extensionDetailViewStyleHandles.size()
                      << "; ModelDocViewStyle import="
                      << (cData->hasSingleSuccessfulModelDocViewStyleImport())
                      << '\n';
            const dx_data::StandardDwgFrameKey first{
                cData->importGeneration, 0u};
            const auto begin =
                cData->m_opaqueDwgSourceFrameIdentities.lower_bound(first);
            std::size_t reportedGaps = 0u;
            for (auto current = begin;
                 current != cData->m_opaqueDwgSourceFrameIdentities.end()
                     && current->first == cData->importGeneration;
                 ++current) {
                if (m_pendingOpaqueDwgOutputQualificationFrameIdentities
                        .count(*current) != 0u)
                    continue;
                if (reportedGaps == 32u) {
                    std::cerr << "Additional unqualified opaque DWG callbacks omitted from diagnostic output.\n";
                    break;
                }
                ++reportedGaps;
                const auto raw = cData->m_opaqueDwgSourceFrames.find(
                    *current);
                if (raw == cData->m_opaqueDwgSourceFrames.end()) {
                    const auto standard =
                        cData->m_standardDwgObjectFrames.find(*current);
                    if (standard != cData->m_standardDwgObjectFrames.end()) {
                        std::cerr << "Unqualified opaque DWG callback: handle="
                                  << standard->second.raw.m_handle << " type="
                                  << standard->second.raw.m_objectType << " record="
                                  << standard->second.raw.m_recordName << " class="
                                  << standard->second.raw.m_className
                                  << " standard-payload="
                                  << standard->second.payloadMatched << '/'
                                  << standard->second.opaquePayload << '\n';
                    } else {
                        std::cerr << "Unqualified opaque DWG callback: handle="
                                  << current->second
                                  << " source-frame=missing standard-frame=missing\n";
                    }
                    continue;
                }
                std::cerr << "Unqualified opaque DWG callback: handle="
                          << raw->second.m_handle << " type="
                          << raw->second.m_objectType << " record="
                          << raw->second.m_recordName << " class="
                          << raw->second.m_className << '\n';
            }
        }
        return false;
    }
    finalizationSucceeded = true;
    return true;
}

dx_dxfSourceTextAdmission dx_iface::admitDxfSourceText(const dx_data& data) noexcept {
    using Status = dx_dxfSourceTextStatus;
    if (data.sourceFormat == dx_source_format::DWG)
        return {Status::NotApplicable, 0}; // no DXF evidence; not DWG qualification
    if (data.sourceFormat != dx_source_format::DXF)
        return {Status::EvidenceUnavailable, 0};
    const auto& read = data.dxfReadOutcome;
    const auto mask = read.observations.issueMask;
    if (!read.attempted || !read.readReturned || read.readThrew
        || !read.operationSucceeded || read.error != DRW::BAD_NONE)
        return {Status::ImportNotSuccessful, mask};
    if (!read.diagnosticAvailable || read.diagnosticCaptureFailed
        || read.diagnostic.operation != DRW::OperationKind::Read
        || read.diagnostic.secondary.size() > DRW_OperationDiagnostic::MaxSecondaryEntries
        || read.observations.counterSaturated
        || (read.headerDelivered
            && read.hasCodePageDeclaration != data.headerC.hasDxfCodePageDeclaration()))
        return {Status::EvidenceUnavailable, mask};
    if (read.diagnostic.failed())
        return {Status::ImportNotSuccessful, mask};
    if ((read.requestedCodePagePolicy != DRW::DxfCodePagePolicy::Compatible
         && read.requestedCodePagePolicy != DRW::DxfCodePagePolicy::ExactNamed)
        || read.requestedCodePagePolicy != read.observations.codePagePolicy)
        return {Status::EvidenceUnavailable, mask};
    if (mask != 0u)
        return {Status::ObservedIssues, mask};

    if (read.observations.codePagePolicy == DRW::DxfCodePagePolicy::ExactNamed) {
        // Exact input needs complete per-consumption facts, not intersections
        // of overlapping counters or the final HEADER. Explicitly enumerate
        // existing compatibility transports; new families are not auto-admitted.
        using Profile = DRW::DxfTextSourceProfile;
        constexpr auto bit = DRW::dxfTextSourceProfileMask;
        constexpr std::uint64_t allowed = bit(Profile::AsciiOrEscapes)
            | bit(Profile::ModernUtf8) | bit(Profile::RecoveredLegacyUtf8)
            | bit(Profile::Windows874) | bit(Profile::Windows932) | bit(Profile::Windows936)
            | bit(Profile::Windows949) | bit(Profile::Windows950) | bit(Profile::Windows1250)
            | bit(Profile::Windows1251) | bit(Profile::Windows1252) | bit(Profile::Windows1253)
            | bit(Profile::Windows1254) | bit(Profile::Windows1255) | bit(Profile::Windows1256)
            | bit(Profile::Windows1257) | bit(Profile::Windows1258);
        std::uint64_t calls = 0;
        std::uint64_t profiles = 0;
        for (std::size_t i = 0; i < read.observations.sourceProfileCalls.size(); ++i) {
            const auto count = read.observations.sourceProfileCalls[i];
            if (count > (std::numeric_limits<std::uint64_t>::max)() - calls)
                return {Status::EvidenceUnavailable, mask};
            calls += count;
            if (count != 0u) profiles |= bit(static_cast<Profile>(i));
        }
        if (calls != read.observations.semanticDecodeCalls
            || profiles != read.observations.sourceProfileMask
            || (profiles & bit(Profile::NoProfile)) != 0u)
            return {Status::EvidenceUnavailable, mask};
        // ISO tables are correct locally, but their raw producer profiles
        // remain separate. Unsupported Unicode/unavailable/unidentified/no-
        // profile observations cannot be laundered by a later declaration.
        if ((profiles & ~allowed) != 0u)
            return {Status::UnsupportedProfile, mask};
    }

    // Naming categories alone do not admit a DXF wire profile. Match the full
    // owned source declaration, never its possibly colliding 64-byte prefix.
    if (read.headerDelivered && data.headerC.hasDxfCodePageDeclaration()
        && read.sourceVersion < DRW::AC1021) {
        const auto declaration = DRW_TextCodec::classifyCodePage(data.headerC.dxfCodePageDeclaration());
        if (declaration.selectedName != nullptr
            && (std::string_view(declaration.selectedName) == "UTF-8"
                || std::string_view(declaration.selectedName) == "UTF-16"))
            return {Status::UnsupportedProfile, mask};
    }
    // ASCII and represented CIF/MIF transports can be decoder-independent.
    // No accepted revision is invented for them. Raw non-ASCII bytes require
    // an accepted supported revision, even if today's default UTF8 accepts them.
    if (read.observations.nonAsciiDecodeCalls != 0u
        && (read.sourceVersion < DRW::AC1006 || read.sourceVersion > DRW::AC1032))
        return {Status::UnknownRevision, mask};
    return {Status::Admitted, mask};
}

bool dx_iface::isDxfWriteInsertTargetBlockOutputBound(std::uint32_t blockRecordHandle, const DRW_Entity* target) const {

    if (cData==nullptr||dxfW==nullptr||blockRecordHandle==0u
        ||blockRecordHandle==DRW::NoHandle) return false;
    const auto* insert=dynamic_cast<const DRW_Insert*>(target);
    const auto resource=cData->m_tableDxfSource.resources.find(
        blockRecordHandle);
    const auto structural=cData->m_tableDxfSource.structuralAudits.find(
        blockRecordHandle);
    if (insert==nullptr
        ||resource==cData->m_tableDxfSource.resources.end()
        ||structural==cData->m_tableDxfSource.structuralAudits.end()
        ||!resource->second.raw||!resource->second.model
        ||resource->second.family!=dx_tableResourceFamily::BlockRecord
        ||!resource->second.rawTypedMatched
        ||resource->second.rawTypedMismatch
        ||!structural->second||!structural->second->originBound
        ||!structural->second->input
        ||structural->second->input->kind
            !=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
        ||structural->second->input->model.get()
            !=resource->second.model.get()
        ||structural->second->input->raw.get()
            !=resource->second.raw.get()) return false;
    const auto* sourceRecord=dynamic_cast<const DRW_Block_Record*>(
        resource->second.model.get());
    if (sourceRecord==nullptr||sourceRecord->handle!=blockRecordHandle
        ||!dx_block_membership::equal(insert->name,sourceRecord->name))
        return false;
    std::string key;
    if (!dx_symbol_output::nameKey(sourceRecord->name,key)) return false;
    const auto named=cData->m_tableDxfSource.resourceNames.find(
        {dx_tableResourceFamily::BlockRecord,key});
    if (named==cData->m_tableDxfSource.resourceNames.end()
        ||named->second!=blockRecordHandle) return false;
    std::size_t liveRecords=0u;
    const DRW_Block_Record* liveRecord=nullptr;
    for (const DRW_Block_Record& value:cData->blockRecords) {
        if (value.handle!=blockRecordHandle) continue;
        ++liveRecords;liveRecord=&value;
    }
    if (liveRecords!=1u||liveRecord==nullptr
        ||!blockRecordSourceEqual(*liveRecord,*sourceRecord,
                                   cData->sourceVersion)) return false;
    const dx_data::TableDxfSourceCapture::BlockSource* definition=nullptr;
    std::size_t definitions=0u;
    for (const auto& item:cData->m_tableDxfSource.blockSources) {
        if (!item.second.recordModel
            ||item.second.recordModel.get()!=resource->second.model.get())
            continue;
        ++definitions;definition=&item.second;
    }
    if (definitions!=1u||definition==nullptr||!definition->original
        ||!definition->footer||!definition->membership
        ||definition->reconciliation
            !=dx_data::TableDxfSourceCapture::BlockSource::Reconciliation::Matched
        ||!hasMatchedBlockMembership(*cData,
                                     definition->original->handle))
        return false;
    const auto emittedRecord=dxfW->getBlockRecordHandleToWrite(
        sourceRecord->name);
    const auto emittedBegin=dxfW->remapEntityHandle(
        definition->original->handle);
    const auto emittedEnd=dxfW->remapEntityHandle(
        definition->footer->handle);
    const bool emittedChecks=emittedRecord!=0u&&emittedRecord!=DRW::NoHandle
        &&emittedBegin!=0u&&emittedBegin!=DRW::NoHandle
        &&emittedEnd!=0u&&emittedEnd!=DRW::NoHandle
        &&dxfW->dxfWriteRecordHandleCount(emittedRecord)==1u
        &&dxfW->dxfWriteRecordHasIdentity(
            emittedRecord,"BLOCK_RECORD","TABLES")
        &&dxfW->dxfWriteRecordHasOwner(emittedRecord,1u)
        &&dxfW->dxfWriteSourceEntityHasIdentity(
            definition->original->handle,emittedBegin,"BLOCK","BLOCKS",
            emittedRecord)
        &&dxfW->dxfWriteSourceEntityHasIdentity(
            definition->footer->handle,emittedEnd,"ENDBLK","BLOCKS",
            emittedRecord);
    return emittedChecks;}

bool dx_iface::finalizeDxfWriteScaleDictionaryOutput(const char*& finalizationPhase) {
    finalizationPhase = "DXF/DWG scales and dictionary variables";

    for (const auto& row:m_dxfMLineLinetypes) {
        if (!dxfW || !row.second.emitted || row.second.table!=0x5u
            || dxfW->dxfWriteSourceLinetypeTargetHandle(row.first)!=row.second.emitted
            || dxfW->dxfWriteRecordHandleCount(row.second.emitted)!=1u
            || !dxfW->dxfWriteRecordHasIdentity(row.second.emitted,"LTYPE","TABLES")
            || !dxfW->dxfWriteRecordHasOwner(row.second.emitted,row.second.table)
            || !dxfW->dxfWriteRecordHasIdentity(row.second.table,"TABLE","TABLES")) return false;
        if (row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityModels.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityOwners.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityTypes.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntitySourceSections.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityBlockRecords.size()) return false;
        for (std::size_t i=0u;i<row.second.xdataEntityHandles.size();++i) {
            const auto source=row.second.xdataEntityHandles[i];
            const auto emitted=dxfW->remapEntityHandle(source);
            const auto owner=row.second.xdataEntityOwners[i];
            const DRW_Block_Record* sourceOwner=nullptr;
            std::size_t ownerRecordCount=0u;
            for (const DRW_Block_Record& record:cData->blockRecords) {
                if (record.handle!=owner) continue;
                ++ownerRecordCount;
                sourceOwner=&record;
            }
            if (ownerRecordCount!=1u) sourceOwner=nullptr;
            const auto ownerName=sourceOwner==nullptr?std::string{}
                :layoutSymbolKey(sourceOwner->name);
            const auto emittedOwner=ownerName=="*MODEL_SPACE"
                ?DRW::DxfModelSpaceBlockRecordHandle
                :ownerName=="*PAPER_SPACE"
                    ?DRW::DxfPaperSpaceBlockRecordHandle
                    :sourceOwner==nullptr?static_cast<std::uint32_t>(DRW::NoHandle)
                        :dxfW->getBlockRecordHandleToWrite(sourceOwner->name);
            // The source section is retained and revalidated independently.
            // The writer canonicalizes fixed-space BLOCKS children into the
            // ENTITIES output route; named block children remain in BLOCKS.
            const char* emittedSection=
                ownerName=="*MODEL_SPACE"||ownerName=="*PAPER_SPACE"
                    ?"ENTITIES":"BLOCKS";
            const char* emittedType=dxfMLineXdataEntityRecordName(
                row.second.xdataEntityTypes[i]);
            const bool emittedIdentity=emitted
                &&emittedType!=nullptr
                &&dxfW->dxfWriteRecordHasIdentity(
                    emitted,emittedType,emittedSection);
            const bool emittedOwnerMatches=emitted
                &&dxfW->dxfWriteRecordHasOwner(emitted,emittedOwner);
            const bool sourceIdentityMatches=emitted
                &&emittedType!=nullptr
                &&dxfW->dxfWriteSourceEntityHasIdentity(
                    source,emitted,emittedType,emittedSection,emittedOwner);
            if (row.second.xdataEntityModels[i]==nullptr || !emitted
                || emitted==DRW::NoHandle || !emittedOwner
                || emittedOwner==DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted)!=1u
                || !emittedIdentity || !emittedOwnerMatches
                || !sourceIdentityMatches) return false;
            if (row.second.xdataEntityTypes[i]==DRW::INSERT) {
                if (!isDxfWriteInsertTargetBlockOutputBound(
                        row.second.xdataEntityBlockRecords[i],
                        row.second.xdataEntityModels[i])) return false;
            } else if (row.second.xdataEntityBlockRecords[i]!=0u) {
                return false;
            }
        }
    }
    for (const auto& entry:m_dxfMLineConsumers) {
        if (!dxfW) return false;
        const auto& source=entry.second;const auto emitted=dxfW->remapEntityHandle(entry.first);
        const auto owner=dxfMLineConsumerOwnerToWrite(source);
        const auto section=source.block!=cData->mBlock&&!isFixedSpaceBlock(source.block)?"BLOCKS":"ENTITIES";
        if (!owner || !dxfW->dxfWriteRecordHasIdentity(emitted,"MLINE",section)
            || !dxfW->dxfWriteRecordHasOwner(emitted,owner)
            || !dxfW->dxfWriteSourceEntityHasIdentity(entry.first,emitted,"MLINE",section,owner)
            || !dxfW->dxfWriteRecordHasIdentity(owner,"BLOCK_RECORD","TABLES")
            || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(source.model.styleHandle),"MLINESTYLE","OBJECTS")) return false;
    }
    if (!hasUnchangedDxfScales() || (!m_dxfScales.empty() && !m_dxfScalesInspected)
        || !hasUnchangedDwgDictionaryVars()
        || (!m_dwgDictionaryVarOutputSources.empty()
            && !m_dwgDictionaryVarsInspected)
        || (m_requireCompleteDwgOutputQualification
            && !hasClosedDwgCurrentTableStyle())
        || !hasUnchangedDwgScales()
        || (!m_dwgScaleOutputSources.empty() && !m_dwgScalesInspected)) return false;
    if(!hasUnchangedDxfDictionaryVars()||(!m_dxfDictionaryVars.empty()&&!m_dxfDictionaryVarsInspected))return false;
    if(!finalizeDxfHeaderMaterial()||!finalizeDxfLayerMaterials()||!finalizeAc1027DefaultLayerOutput()||!finalizeAc1024DefaultLayersOutput()||!finalizeAc1024BoundLine()||!finalizeDxfFullStyles()||!finalizeDxfCommonReferences(347,m_dxfMaterialReferenceState))return false;
    return true;
}

bool dx_iface::finalizeDxfWriteRendererAndTableSnapshots(const char*& finalizationPhase) {
    finalizationPhase = "render presets, visual styles, and shade consumers";
    if (!hasUnchangedDxfRenderPresetSources()
        || (!m_dxfRenderPresetSources.empty() && !m_dxfRenderPresetInspected)) return false;
    if (!hasUnchangedDxfVisualStyles()
        || (!m_dxfVisualStyles.empty() && !m_dxfVisualStylesInspected))
        return false;
    if (!finalizeDxfShadeConsumers()) return false;
    if (!hasUnchangedDxfMaterialSources()
        || !hasUnchangedExtensionMaterialSources()
        || !finalizeAc1024AerialDwgByBlockMaterial()
        || !finalizeAc1024AerialGlobalMaterialEedOutput()
        || ((!m_dxfMaterialWriteSources.empty()
             || !m_extensionMaterialSources.empty())
            && !m_dxfMaterialWriteInspected)) return false;
    finalizationPhase = "typed DWG table and dictionary output snapshots";
    if (!hasUnchangedDwgTableStyleOutputSources()
        || (!m_dwgTableStyleOutputSources.empty()
            && !m_dwgTableStylesInspected)
        || !finalizeAerialDwgTableStyleOutput())
        return false;
    if (!hasUnchangedDwgModelDocViewStyleOutputSources()
        || (m_dwgModelDocViewStyleRootCaptured
            && !m_dwgModelDocViewStylesInspected))
        return false;
    if (!hasUnchangedDwgDictionaryDefaultOutputSources()
        || (!m_dwgDictionaryDefaultOutputSources.empty()
            && !m_dwgDictionaryDefaultOutputInspected))
        return false;
    if (!hasUnchangedDwgSortEntsOutputSources()
        || (!m_dwgSortEntsOutputSources.empty()
            && !m_dwgSortEntsOutputInspected))
        return false;
    return true;
}

bool dx_iface::finalizeDxfWriteMaterialAndExtensionBindings(const char*& finalizationPhase) {
    finalizationPhase = "DXF MATERIAL and extension dictionary output bindings";
    finalizationPhase = "DXF MATERIAL raw records";
    for (const auto& source : m_dxfMaterialWriteSources) {
        const auto& raw = source.raw;
        const auto emitted = dxfW->remapHandle(raw.handle);
        if (!dxfW->dxfWriteRecordHasIdentity(emitted, raw.name, "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emitted, dxfW->remapHandle(raw.parentHandle))) return false;
        for (const auto& value : raw.groups) if (isDxfHandleCode(value.code())) {
            std::uint64_t key = 0u;
            if (!dx_standard_output::handleValue(value, key) || key > 0xFFFFFFFFu) return false;
            if (key != 0u && dxfW->dxfWriteRecordHandleCount(dxfW->remapHandle(static_cast<std::uint32_t>(key))) != 1u) return false;
        }
    }
    finalizationPhase = "DXF MATERIAL dictionaries";
    for (const auto& dictionary : m_dxfMaterialWriteDictionaries) {
        const auto emitted = dxfW->remapHandle(dictionary.handle);
        if (!dxfW->dxfWriteSourceObjectHasIdentity(dictionary.handle, emitted,
                "DICTIONARY", "OBJECTS", dxfW->remapHandle(dictionary.parentHandle))) return false;
        for (const auto& entry : dictionary.m_entries)
            if (!dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(entry.m_handle), "MATERIAL", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(dxfW->remapHandle(entry.m_handle), emitted)) return false;
    }
    finalizationPhase = "extension MATERIAL records";
    for (const DRW_Material& source : m_extensionMaterialSources) {
        const std::uint32_t emitted = dxfW->remapHandle(source.handle);
        if (source.parentHandle > (std::numeric_limits<std::uint32_t>::max)())
            return false;
        const std::uint32_t owner = dxfW->remapHandle(
            static_cast<std::uint32_t>(source.parentHandle));
        if (!dxfW->dxfWriteSourceObjectHasIdentity(
                source.handle, emitted, "MATERIAL", "OBJECTS", owner)
            || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
            return false;
        if (source.xDictHandle != 0u) {
            const std::uint32_t extension =
                dxfW->remapHandle(source.xDictHandle);
            if (!dxfW->dxfWriteRecordHasIdentity(
                    extension, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(extension, emitted))
                return false;
        }
        for (const std::uint32_t reactor : source.reactorHandles) {
            const std::uint32_t emittedReactor =
                dxfW->remapHandle(reactor);
            if (reactor == 0u || emittedReactor == 0u
                || emittedReactor == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emittedReactor) == 0u)
                return false;
        }
    }
    finalizationPhase = "extension MATERIAL dictionaries";
    for (const DRW_Dictionary& source :
         m_extensionMaterialDictionaries) {
        if (source.parentHandle
            > (std::numeric_limits<std::uint32_t>::max)())
            return false;
        const std::uint32_t emitted = dxfW->remapHandle(source.handle);
        const std::uint32_t owner = dxfW->remapHandle(
            static_cast<std::uint32_t>(source.parentHandle));
        if (!dxfW->dxfWriteSourceObjectHasIdentity(
                source.handle, emitted, "DICTIONARY", "OBJECTS", owner)
            || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
            return false;
        for (const DRW_Dictionary::Entry& entry : source.m_entries) {
            const std::uint32_t target =
                dxfW->remapHandle(entry.m_handle);
            if (entry.m_handle == 0u || target == 0u
                || target == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(target) == 0u)
                return false;
        }
    }
    finalizationPhase = "DWG-origin DBCOLOR records";
    if (cData != nullptr
        && cData->sourceFormat == dx_source_format::DWG) {
    for (const std::uint32_t sourceHandle : m_extensionDbColorHandles) {
        if (cData == nullptr || dxfW == nullptr)
            return false;
        const dx_data::DwgDbColorKey key{
            cData->importGeneration, sourceHandle};
        const auto source = cData->dwgDbColorObjects.find(key);
        if (source == cData->dwgDbColorObjects.end()
            || source->second.parentHandle
                > (std::numeric_limits<std::uint32_t>::max)())
            return false;
        const std::uint32_t emitted = dxfW->remapHandle(sourceHandle);
        const std::uint32_t owner = dxfW->remapHandle(
            static_cast<std::uint32_t>(source->second.parentHandle));
        if (emitted == 0u || emitted == DRW::NoHandle
            || owner == 0u || owner == DRW::NoHandle
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                sourceHandle, emitted, "DBCOLOR", "OBJECTS", owner)
            || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
            || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
            return false;
    }
    }
    if (cData != nullptr
        && cData->sourceFormat == dx_source_format::DXF) {
        finalizationPhase = "DXF-origin DBCOLOR records";
        if (!cData->hasUnchangedDxfDbColorRawObjects())
            return false;
        const auto first = cData->dxfDbColorObjects.lower_bound(
            {cData->importGeneration, 0u});
        for (auto source = first;
             source != cData->dxfDbColorObjects.end()
                 && source->first.first == cData->importGeneration;
             ++source) {
            if (source->second.parentHandle
                > (std::numeric_limits<std::uint32_t>::max)())
                return false;
            const std::uint32_t sourceHandle = source->first.second;
            const auto raw = cData->dxfDbColorRawObjects.find(source->first);
            const std::uint32_t emitted = dxfW->remapHandle(sourceHandle);
            const std::uint32_t owner = dxfW->remapHandle(
                static_cast<std::uint32_t>(source->second.parentHandle));
            const auto emittedCount = emitted == 0u || emitted == DRW::NoHandle
                ? 0u : dxfW->dxfWriteRecordHandleCount(emitted);
            const bool hasIdentity = emittedCount != 0u
                && dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DBCOLOR", "OBJECTS");
            const bool hasOwner = emittedCount != 0u
                && dxfW->dxfWriteRecordHasOwner(emitted, owner);
            if (raw == cData->dxfDbColorRawObjects.end()
                || raw->second.handle != sourceHandle
                || raw->second.parentHandle != source->second.parentHandle
                || emitted == 0u || emitted == DRW::NoHandle
                || owner == 0u || owner == DRW::NoHandle
                || emittedCount != 1u || !hasIdentity || !hasOwner) {
                if (m_debugDwgOutputQualification) {
                    std::cerr << "DXF DBCOLOR binding mismatch: source="
                              << sourceHandle << " emitted=" << emitted
                              << " parent=" << source->second.parentHandle
                              << " owner=" << owner << " count="
                              << emittedCount << " identity=" << hasIdentity
                              << " owner-match=" << hasOwner << '\n';
                }
                return false;
            }
        }
        finalizationPhase = "DXF-origin RASTERVARIABLES records";
        const auto rasterFirst = cData->dxfRasterVariables.lower_bound(
            {cData->importGeneration, 0u});
        for (auto source = rasterFirst;
             source != cData->dxfRasterVariables.end()
                 && source->first.first == cData->importGeneration;
             ++source) {
            if (source->second.parentHandle
                > (std::numeric_limits<std::uint32_t>::max)())
                return false;
            const std::uint32_t sourceHandle = source->first.second;
            const std::uint32_t emitted = dxfW->remapHandle(sourceHandle);
            const std::uint32_t owner = dxfW->remapHandle(
                static_cast<std::uint32_t>(source->second.parentHandle));
            if (emitted == 0u || emitted == DRW::NoHandle
                || owner == 0u || owner == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "RASTERVARIABLES", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
                return false;
        }
    }
    return true;
}

bool dx_iface::finalizeDxfWriteAcdsHistoryBindings(const char*& finalizationPhase) {
    finalizationPhase = "ACDS history source snapshot and inspection";
    if (!hasUnchangedAcdsDxfHistorySources()
        || (!m_acdsDxfHistoryObjects.empty() && !m_acdsDxfHistoryInspected))
        return false;
    finalizationPhase = "ACDS history record identity and owner bindings";
    for (const auto& row : m_acdsDxfHistoryObjects) {
        // Generic raw writers preserve a reserved self key; unlike typed
        // writers they do not publish a source-object binding. Prove that
        // explicit raw contract, not a binding the codec never produced.
        if (!dxfW || dxfW->remapHandle(row.handle) != row.handle
            || !dxfW->dxfWriteRecordHasIdentity(row.handle, row.name, "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(row.handle, dxfW->remapHandle(row.parentHandle))) {
            if (m_debugDwgOutputQualification)
                std::cerr << "ACDS history binding mismatch: handle="
                          << row.handle << " name=" << row.name
                          << " parent=" << row.parentHandle << " emitted="
                          << (dxfW ? dxfW->remapHandle(row.handle) : 0u)
                          << " identity="
                          << (dxfW && dxfW->dxfWriteRecordHasIdentity(
                                 row.handle, row.name, "OBJECTS"))
                          << " owner="
                          << (dxfW && dxfW->dxfWriteRecordHasOwner(
                                 row.handle,
                                 dxfW->remapHandle(row.parentHandle)))
                          << '\n';
            return false;
        }
        finalizationPhase = "ACDS history referenced handle bindings";
        for (const auto& field : row.groups) if (isDxfHandleCode(field.code())) {
            std::uint64_t source = 0u;
            if (!dx_standard_output::handleValue(field, source)
                || dxfW->dxfWriteRecordHandleCount(dxfW->remapHandle(static_cast<std::uint32_t>(source))) != 1u) {
                if (m_debugDwgOutputQualification)
                    std::cerr << "ACDS history reference mismatch: object="
                              << row.handle << " group=" << field.code()
                              << " source=" << source << " emitted="
                              << dxfW->remapHandle(
                                     static_cast<std::uint32_t>(source))
                              << '\n';
                return false;
            }
        }
    }
    return true;
}

bool dx_iface::finalizeDxfWriteGeoDataAndHatchBindings(const char*& finalizationPhase) {
    finalizationPhase = "GEODATA graph output bindings";
    for (const DwgGeoDataGraphBinding& graph : m_dwgGeoDataGraphs) {
        if (dxfW == nullptr)
            return false;
        const std::uint32_t geo = dxfW->remapHandle(graph.object);
        const std::uint32_t dictionary = dxfW->remapHandle(graph.dictionary);
        const std::uint32_t host = DRW::DxfModelSpaceBlockRecordHandle;
        if (geo == 0u || dictionary == 0u || host == 0u
            || geo == DRW::NoHandle || dictionary == DRW::NoHandle
            || host == DRW::NoHandle
            || dxfW->dxfWriteRecordHandleCount(geo) != 1u
            || dxfW->dxfWriteRecordHandleCount(dictionary) != 1u
            || dxfW->dxfWriteRecordHandleCount(host) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(geo, "GEODATA", "OBJECTS")
            || !dxfW->dxfWriteRecordHasIdentity(dictionary, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasIdentity(host, "BLOCK_RECORD", "TABLES")
            || !dxfW->dxfWriteRecordHasOwner(geo, dictionary)
            || !dxfW->dxfWriteRecordHasOwner(dictionary, host))
            return false;
    }
    for (const auto& table : m_tableFallbacks) {
        if (m_emittedTableHandles.count(table.first) != 1u)
            return false;
    }
    finalizationPhase = "HATCH publication bindings";
    const auto* context = dxfW != nullptr ? dxfW->getWritingContext() : nullptr;
    if (!m_hatchTargets.empty() && context == nullptr) {
        failHatchPublication();
        return false;
    }
    const auto emittedRecordName = [this](const HatchPublication& target,
                                          std::uint32_t sourceHandle)
            -> const char* {
        if (target.type == DRW::INSERT
            && m_tableFallbacks.count(sourceHandle) != 0)
            return "ACAD_TABLE";
        switch (target.type) {
        case DRW::ARC: return "ARC";
        case DRW::CIRCLE: return "CIRCLE";
        case DRW::ELLIPSE: return "ELLIPSE";
        case DRW::HATCH: return "HATCH";
        case DRW::INSERT: return "INSERT";
        case DRW::LINE: return "LINE";
        case DRW::LWPOLYLINE: return "LWPOLYLINE";
        case DRW::MPOLYGON: return "MPOLYGON";
        case DRW::POLYLINE: return "POLYLINE";
        case DRW::SPLINE: return "SPLINE";
        case DRW::TABLE: return "ACAD_TABLE";
        default: return nullptr;
        }
    };
    const auto emittedOwnerHandle = [this](const HatchPublication& target) {
        if (target.owner == "*MODEL_SPACE")
            return DRW::DxfModelSpaceBlockRecordHandle;
        if (target.owner == "*PAPER_SPACE")
            return DRW::DxfPaperSpaceBlockRecordHandle;
        return dxfW->getBlockRecordHandleToWrite(target.owner);
    };
    for (const auto& target : m_hatchTargets) {
        const char* recordName = emittedRecordName(target.second, target.first);
        const char* sectionName = target.second.owner == "*MODEL_SPACE"
                || target.second.owner == "*PAPER_SPACE"
            ? "ENTITIES" : "BLOCKS";
        const std::uint32_t ownerHandle = emittedOwnerHandle(target.second);
        if (target.second.emitted == 0 || !target.second.published
            || recordName == nullptr || ownerHandle == 0
            || ownerHandle == DRW::NoHandle
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                target.first, target.second.emitted, recordName,
                sectionName, ownerHandle)) {
            if (m_debugDwgOutputQualification)
                std::cerr << "HATCH source binding mismatch: source="
                          << target.first << " emitted="
                          << target.second.emitted << " type="
                          << static_cast<int>(target.second.type)
                          << " owner=" << target.second.owner
                          << " owner-handle=" << ownerHandle
                          << " record="
                          << (recordName != nullptr ? recordName : "<none>")
                          << " section=" << sectionName
                          << " published=" << target.second.published
                          << '\n';
            failHatchPublication();
            return false;
        }
    }
    for (const auto& block : m_hatchOwnerBlocks) {
        if (!block.second) {
            if (m_debugDwgOutputQualification)
                std::cerr << "HATCH owner block was not published: "
                          << block.first << '\n';
            failHatchPublication();
            return false;
        }
    }
    if (cData != nullptr && cData->dwgReadOutcome.attempted
        && cData->sourceFormat == dx_source_format::DWG) {
        const auto qualifyCapturedIdentity = [this](std::uint32_t handle) {
            const OpaqueDwgOutputKey key{cData->importGeneration, handle};
            if (cData->m_opaqueDwgSourceFrameIdentities.count(key) == 0u)
                return true; // This proof row is not an opaque callback identity.
            return recordOpaqueDwgOutputQualification(handle);
        };
        for (const auto& proof : m_standardDwgOutputProofs) {
            if (proof.second.generation != cData->importGeneration
                || !qualifyCapturedIdentity(proof.first))
                return false;
        }
        for (const auto& proof : m_dwgPlotSettingsOutputProofs)
            if (proof.second.generation != cData->importGeneration
                || !qualifyCapturedIdentity(proof.first))
                return false;
        for (const auto& proof : m_dwgAssociativeVariableOutputProofs)
            if (!qualifyCapturedIdentity(proof.sourceHandle))
                return false;
        for (const auto& proof : m_dwgAssociativeVariableGraphOutputProofs)
            if (!qualifyCapturedIdentity(proof.sourceHandle))
                return false;
        for (const auto& proof : m_dwgAssociativeDimensionDependencyOutputProofs) {
            if (!qualifyCapturedIdentity(proof.sourceDependency)
                || !qualifyCapturedIdentity(proof.sourceBody)
                || !qualifyCapturedIdentity(proof.sourceGroup))
                return false;
        }
        for (const auto& proof : m_rasterOutputProofs) {
            if (proof.definition.first != cData->importGeneration
                || !qualifyCapturedIdentity(
                    proof.reactor ? proof.sourceReactor
                                  : proof.definition.second))
                return false;
        }
        for (const DxfAssociativeGeometryOutputProof& proof :
             m_dxfAssociativeGeometryOutputProofs) {
            if (!qualifyCapturedIdentity(proof.sourceHandle))
                return false;
        }
        for (const DxfAssociativeValueOutputProof& proof :
             m_dxfAssociativeValueOutputProofs) {
            if (!qualifyCapturedIdentity(proof.sourceHandle))
                return false;
        }
        for (const auto& proof : m_dxfVisualStyles) {
            if (!qualifyCapturedIdentity(proof.first))
                return false;
        }
        for (const auto& proof : m_dwgScaleOutputSources) {
            if (!qualifyCapturedIdentity(proof.first))
                return false;
        }
        for (const auto& proof : m_dwgDictionaryVarOutputSources) {
            if (!qualifyCapturedIdentity(proof.first))
                return false;
        }
        if (m_dwgMLeaderStylesInspected) {
            for (const auto& proof : m_dwgMLeaderStyleOutputSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
        }
        if (m_dwgMLineStylesInspected) {
            for (const auto& proof : m_dwgMLineStyleOutputSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
                if (!qualifyCapturedIdentity(
                        proof.second.rootOwner.handle))
                    return false;
            }
        }
        if (m_dwgLayoutsObjectsInspected
            && m_dwgLayoutBlocksInspected) {
            if (!qualifyCapturedIdentity(
                    m_dwgLayoutOutputDictionary.handle))
                return false;
            if (m_dwgLayoutOutputNodComplete
                && !qualifyCapturedIdentity(
                    m_dwgLayoutOutputNodHandle))
                return false;
            for (const auto& proof : m_dwgNodDictionaryOutputSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
            for (const auto& proof : m_dwgLayoutOutputSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
        }
        if (m_dwgTableStylesInspected) {
            for (const auto& proof : m_dwgTableStyleOutputSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
            for (const auto& proof : m_dwgTableStyleDictionarySources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
            for (const auto& proof :
                 m_dwgTableStyleCellMapDictionarySources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
            for (const auto& proof : m_dwgTableStyleCellMapSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
        }
        if (m_dwgModelDocViewStylesInspected) {
            for (const auto& proof : m_dwgDetailViewStyleOutputSources)
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            for (const auto& proof : m_dwgSectionViewStyleOutputSources)
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            for (const auto& proof :
                 m_dwgModelDocViewStyleDictionarySources)
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            for (const auto& proof : m_dwgModelDocViewStyleXRecordSources)
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
        }
        if (m_dwgDictionaryDefaultOutputInspected) {
            for (const auto& proof :
                 m_dwgDictionaryDefaultOutputSources) {
                if (!qualifyCapturedIdentity(proof.first)
                    || !qualifyCapturedIdentity(
                        proof.second.placeholder.handle))
                    return false;
            }
        }
        if (m_dwgSortEntsOutputInspected) {
            for (const auto& proof : m_dwgSortEntsOutputSources) {
                if (!qualifyCapturedIdentity(proof.first)
                    || !qualifyCapturedIdentity(
                        proof.second.ownerDictionary.handle))
                    return false;
            }
            for (const auto& proof :
                 m_dwgOmittedSortEntsOutputSources) {
                const DwgOmittedSortEntsOutputSource& source =
                    proof.second;
                const auto dictionaryProof =
                    m_standardDwgOutputProofs.find(
                        source.ownerDictionary.handle);
                const std::uint32_t emittedTable = source.emittedTable;
                const std::uint32_t emittedDictionary =
                    source.emittedDictionary;
                const std::uint32_t emittedBlock = source.emittedBlock;
                const bool unchanged =
                    hasUnchangedDwgSortEntsOutputSources();
                const bool dictionaryQualified =
                    dictionaryProof != m_standardDwgOutputProofs.end()
                    && dictionaryProof->second.generation
                        == cData->importGeneration
                    && dictionaryProof->second.objectType
                        == dwgObjType::DICTIONARY
                    && dictionaryProof->second.emitted
                        == emittedDictionary
                    && dictionaryProof->second.owner == emittedBlock
                    && std::find(
                        dictionaryProof->second.references.begin(),
                        dictionaryProof->second.references.end(), emittedTable)
                        == dictionaryProof->second.references.end();
                const bool handlesValid = emittedTable != 0u
                    && emittedTable != DRW::NoHandle
                    && emittedDictionary != 0u
                    && emittedDictionary != DRW::NoHandle
                    && emittedBlock != 0u
                    && emittedBlock != DRW::NoHandle;
                const bool omitted = handlesValid
                    && dxfW->dxfWriteRecordHandleCount(emittedTable) == 0u;
                if (proof.first != source.table.handle || !unchanged
                    || !dictionaryQualified || !omitted) {
                    if (m_debugDwgOutputQualification)
                        std::cerr
                            << "SORTENTSTABLE no-op qualification deferred: "
                            << "table=" << source.table.handle
                            << " dictionary="
                            << source.ownerDictionary.handle
                            << " unchanged=" << unchanged
                            << " dictionary-proof=" << dictionaryQualified
                            << " omitted=" << omitted
                            << " handles=" << handlesValid
                            << " proof-present="
                            << (dictionaryProof
                                != m_standardDwgOutputProofs.end())
                            << '\n';
                    continue;
                }
                if (!qualifyCapturedIdentity(source.table.handle))
                    return false;
            }
        }
        if (m_dwgDynamicBlockOutputInspected) {
            for (const auto& proof : m_dwgDynamicBlockOutputSources) {
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            }
            for (const auto& proof :
                 m_dwgDynamicAssociativeDependencies)
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
            for (const auto& proof : m_dwgDynamicAssociativeGroups)
                if (!qualifyCapturedIdentity(proof.first))
                    return false;
        }
        // The shared MATERIAL inspector validated these frozen DWG graph
        // sources and their emitted records earlier in this transaction.
        if (m_dxfMaterialWriteInspected) {
            for (const DRW_Material& proof : m_extensionMaterialSources) {
                if (!qualifyCapturedIdentity(proof.handle))
                    return false;
            }
        }
        if (!finalizeDwgViewportOutputQualifications())
            return false;
    }
    return true;
}
