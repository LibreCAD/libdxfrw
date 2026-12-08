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
    finalizationPhase = "DXF/DWG scales and dictionary variables";
    const auto insertTargetBlockOutputBound=[this](
            std::uint32_t blockRecordHandle,const DRW_Entity* target) {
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
        return emittedChecks;
    };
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
                if (!insertTargetBlockOutputBound(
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


bool dx_iface::prepareTableFallbackGraph(dx_data& data,
                                         DRW::Version targetVersion) {
    m_tableFallbacks.clear();
    m_emittedTableHandles.clear();
    m_tableStylesToEmit.clear();
    m_tableStyleDictionaryHandles.clear();
    m_dwgTableStyleOutputSources.clear();
    m_dwgTableStyleDictionarySources.clear();
    m_dwgTableStyleCellMapDictionarySources.clear();
    m_dwgTableStyleCellMapSources.clear();
    m_dwgTableStyleNamedObjectDictionarySource = DRW_Dictionary{};
    m_dwgTableStyleRootSourceCaptured = false;
    m_dwgTableStyleOutputSourceOwner = nullptr;
    m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgTableStyleOutputSourceGeneration = 0u;
    m_dwgTableStylesInspected = false;
    std::unordered_set<std::uint32_t> requestedStyleHandles;
    const auto sameInsertProjection = [](const DRW_Table& table,
                                         const DRW_Insert& insert) {
        return table.handle == insert.handle
            && table.parentHandle == insert.parentHandle
            && table.space == insert.space && table.name == insert.name
            && table.basePoint.x == insert.basePoint.x
            && table.basePoint.y == insert.basePoint.y
            && table.basePoint.z == insert.basePoint.z
            && table.xscale == insert.xscale && table.yscale == insert.yscale
            && table.zscale == insert.zscale && table.angle == insert.angle
            && table.extPoint.x == insert.extPoint.x
            && table.extPoint.y == insert.extPoint.y
            && table.extPoint.z == insert.extPoint.z;
    };
    const auto countFallbacks = [&data](const DRW_Table& table,
                                        DRW_Insert*& found,
                                        std::size_t& count) {
        const auto scan = [&table, &found, &count](
                const std::list<DRW_Entity*>& entities) {
            for (DRW_Entity* entity : entities) {
                if (entity == nullptr || entity->eType != DRW::INSERT
                    || entity->handle != table.handle)
                    continue;
                ++count;
                found = exactEntityForDxfWrite<DRW_Insert>(
                    entity, DRW::INSERT);
            }
        };
        if (data.mBlock != nullptr)
            scan(data.mBlock->ent);
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr)
                scan(block->ent);
        }
    };
    const auto blockCellAttributesClose = [&data](
            const DRW_TableCell& cell) {
        constexpr std::size_t maxAttributes = 10000u;
        constexpr std::size_t maxTextBytes = 16u * 1024u * 1024u;
        if (cell.m_attributes.empty())
            return true;
        if (cell.m_type != 2 || cell.m_blockHandle == 0u
            || cell.m_blockHandle == DRW::NoHandle
            || cell.m_attributes.size() > maxAttributes)
            return false;

        const DRW_Block_Record* targetRecord = nullptr;
        std::size_t targetRecordMatches = 0;
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (record.handle != cell.m_blockHandle)
                continue;
            targetRecord = &record;
            ++targetRecordMatches;
        }
        if (targetRecordMatches != 1u || targetRecord == nullptr)
            return false;

        const dx_ifaceBlock* targetBlock = nullptr;
        std::size_t targetBlockMatches = 0;
        const std::string targetName = layoutSymbolKey(targetRecord->name);
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block == nullptr || block->parentHandle != targetRecord->handle
                || layoutSymbolKey(block->name) != targetName)
                continue;
            targetBlock = block;
            ++targetBlockMatches;
        }
        if (targetBlockMatches != 1u || targetBlock == nullptr)
            return false;

        std::unordered_set<std::uint32_t> seenDefinitions;
        for (std::size_t index = 0; index < cell.m_attributes.size(); ++index) {
            const DRW_TableCellAttribute& attribute = cell.m_attributes[index];
            if (attribute.m_contentIndex != 0u
                || attribute.m_index != static_cast<int>(index)
                || attribute.m_attdefHandle == 0u
                || attribute.m_attdefHandle == DRW::NoHandle
                || attribute.m_text.size() > maxTextBytes
                || !seenDefinitions.insert(attribute.m_attdefHandle).second)
                return false;
            std::size_t definitionMatches = 0;
            for (const DRW_Entity* entity : targetBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::ATTDEF
                    && entity->handle == attribute.m_attdefHandle)
                    ++definitionMatches;
            }
            if (definitionMatches != 1u)
                return false;
        }
        return true;
    };

    for (DRW_Table& table : data.tables) {
        // Incomplete snapshots retain the historical INSERT projection only;
        // they are not eligible for semantic TABLE output.
        if (!table.m_hasSemanticContent || !table.m_semanticContentComplete)
            continue;
        if (table.handle == 0u || m_tableFallbacks.count(table.handle) != 0u)
            return false;
        DRW_Insert* fallback = nullptr;
        std::size_t count = 0;
        countFallbacks(table, fallback, count);
        if (count != 1u || fallback == nullptr
            || !sameInsertProjection(table, *fallback))
            return false;
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            if (!tableContentStyleIdValid(data.sourceVersion,
                                          row.m_styleId)
                || !tableContentStyleIdValid(targetVersion,
                                             row.m_styleId))
                return false;
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!tableContentStyleIdValid(data.sourceVersion,
                                              cell.m_styleId)
                    || !tableContentStyleIdValid(targetVersion,
                                                 cell.m_styleId)
                    || !blockCellAttributesClose(cell))
                    return false;
            }
        }
        bool hasBaseStyleReference = false;
        for (const DRW_TableColumn& column : table.m_content.m_columns) {
            if (!tableContentStyleIdValid(data.sourceVersion,
                                          column.m_styleId)
                || !tableContentStyleIdValid(targetVersion,
                                             column.m_styleId))
                return false;
            hasBaseStyleReference = hasBaseStyleReference
                || column.m_styleId != 0;
        }
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            hasBaseStyleReference = hasBaseStyleReference
                || row.m_styleId != 0;
            for (const DRW_TableCell& cell : row.m_cells)
                hasBaseStyleReference = hasBaseStyleReference
                    || cell.m_styleId != 0;
        }
        m_tableFallbacks.emplace(table.handle, &table);
        if (table.m_tableStyleHandle != table.m_content.m_tableStyleHandle
            || (hasBaseStyleReference
                && table.m_tableStyleHandle == 0u))
            return false;
        if (table.m_tableStyleHandle != 0u) {
            if (table.m_tableStyleHandle == DRW::NoHandle)
                return false;
            requestedStyleHandles.insert(table.m_tableStyleHandle);
        }
    }
    // Standalone TABLECONTENT carries its own group-340 TABLESTYLE edge.
    // Include that consumer in the same rooted dictionary plan as legacy TABLE
    // records so the writer can remap only a style that this export emits.
    for (const DRW_TableContentObject& content : data.tableContents) {
        const std::uint32_t styleHandle =
            content.m_content.m_tableStyleHandle;
        bool hasBaseStyleReference = false;
        const auto supportedStyleId = [&](std::int32_t styleId) {
            return tableContentStyleIdValid(data.sourceVersion, styleId)
                && tableContentStyleIdValid(targetVersion, styleId);
        };
        for (const DRW_TableColumn& column : content.m_content.m_columns) {
            if (!supportedStyleId(column.m_styleId))
                return false;
            hasBaseStyleReference = hasBaseStyleReference
                || column.m_styleId != 0;
        }
        for (const DRW_TableRow& row : content.m_content.m_rows) {
            if (!supportedStyleId(row.m_styleId))
                return false;
            hasBaseStyleReference = hasBaseStyleReference
                || row.m_styleId != 0;
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!supportedStyleId(cell.m_styleId))
                    return false;
                hasBaseStyleReference = hasBaseStyleReference
                    || cell.m_styleId != 0;
            }
        }
        if (hasBaseStyleReference
            && (styleHandle == 0u || styleHandle == DRW::NoHandle))
            return false;
        if (styleHandle != 0u)
            requestedStyleHandles.insert(styleHandle);
    }
    // Join captured selected sources once to live complete TABLE identities.
    // A missing source with no unmatched live table is an ordinary deletion;
    // an unmatched live table makes a deleted-versus-rekeyed identity ambiguous.
    const auto& tableSource = data.m_tableDxfSource;
    if (targetVersion == DRW::AC1018 && tableSource.generation != 0u
        && tableSource.version == DRW::AC1018) {
        const auto& source = tableSource;
        // A failed source capture cannot establish whether a live TABLE had
        // an explicit zero. Do not silently emit a presence-dropping record.
        if (!data.tables.empty() && (source.failed || source.contextFailed))
            return false;
        std::size_t scanWork = 0u;
        if (data.tables.size() > source.maxWork) return false;
        scanWork += data.tables.size();
        for (const auto& item : source.tables) {
            if (scanWork > source.maxWork
                || item.second.raw.groups.size() > (source.maxWork - scanWork) / 4u)
                return false;
            // Each profile scans its groups twice at planning and at dispatch.
            scanWork += 4u * item.second.raw.groups.size();
        }
        bool unmatchedLive = false, duplicateLive = false;
        std::unordered_set<std::uint32_t> liveHandles;
        for (const auto& table : data.tables) {
            if (!liveHandles.insert(table.handle).second) duplicateLive = true;
            if (source.tables.count(table.handle) == 0u) unmatchedLive = true;
        }
        for (const auto& item : source.tables) {
            if (!item.second.typed.m_hasSemanticContent || !item.second.typed.m_semanticContentComplete)
                continue;
            std::vector<std::uint8_t> presence;
            const auto profile = legacyTableZeroPresence(item.second.raw,item.second.typed,presence);
            if (profile == LegacyZeroPresence::None) continue;
            std::size_t modelBytes = 0u;
            if (!estimateTypedEntityRetainedBytes(item.second.typed,sizeof(DRW_Table),modelBytes)
                || scanWork > source.maxWork || modelBytes > (source.maxWork - scanWork) / 3u)
                return false;
            // Planning and dispatch live-model comparisons plus cell validation.
            scanWork += 3u * modelBytes;
            if (profile == LegacyZeroPresence::Invalid || duplicateLive || !source.closed || !source.successful
                || source.failed || source.contextFailed || source.generation != 1u
                || source.generation != data.importGeneration || source.version != DRW::AC1018
                || data.sourceFormat != dx_source_format::DXF || data.sourceVersion != source.version)
                return false;
            const auto live = m_tableFallbacks.find(item.first);
            if (live == m_tableFallbacks.end()) {
                if (liveHandles.count(item.first) != 0u || unmatchedLive) return false;
                continue;
            }
            if (!live->second || live->second->handle != item.second.typed.handle
                || live->second->parentHandle != item.second.typed.parentHandle
                || !sameTableBodyModel(*live->second,item.second.typed,DRW::AC1018))
                return false;
        }
    }
    if (requestedStyleHandles.empty())
        return true;
    if (targetVersion < DRW::AC1018 || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle)
        return false;
    if (!validateNamedObjectRootForExport(data, "ACAD_TABLESTYLE", true))
        return false;

    const DRW_Dictionary* styleDictionary = nullptr;
    std::size_t rootEntryMatches = 0;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (layoutSymbolKey(entry.m_name) != "ACAD_TABLESTYLE")
            continue;
        ++rootEntryMatches;
        if (entry.m_handle == 0 || entry.m_handle == DRW::NoHandle)
            return false;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != entry.m_handle)
                continue;
            if (styleDictionary != nullptr)
                return false;
            styleDictionary = &dictionary;
        }
    }
    if (rootEntryMatches != 1u || styleDictionary == nullptr
        || styleDictionary->parentHandle
            != data.namedObjectDictionary.handle
        || !styleDictionary->hasCompleteDxfEntries()
        || styleDictionary->m_entries.empty())
        return false;

    std::unordered_map<std::uint32_t, const DRW_TableStyle*> typedStyles;
    std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawStyles;
    for (const DRW_TableStyle& style : data.tableStyles) {
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !typedStyles.emplace(style.handle, &style).second)
            return false;
    }
    for (const DRW_RawDxfObject& raw : data.rawTableStyles) {
        if (raw.name != "TABLESTYLE" || raw.handle == 0
            || raw.handle == DRW::NoHandle
            || !visualStyleRawIdentityMatches(raw)
            || raw.parentHandle != styleDictionary->handle
            || (raw.m_version != DRW::UNKNOWNV
                && raw.m_version != targetVersion)
            || !rawStyles.emplace(raw.handle, &raw).second)
            return false;
    }
    const bool typedDwgTableStyleRoute =
        data.sourceFormat == dx_source_format::DWG;
    if (typedStyles.size() != styleDictionary->m_entries.size()
        || (typedDwgTableStyleRoute
            ? !rawStyles.empty()
            : rawStyles.size() != styleDictionary->m_entries.size()))
        return false;

    std::unordered_set<std::uint32_t> visitedStyleHandles;
    std::unordered_set<std::string> visitedStyleNames;
    const auto rawTableStylePayloadMatches = [&data](
            const DRW_RawDxfObject& raw, const DRW_TableStyle& typed) {
        const bool canOverlay = tableStyleCoreFieldsCanOverlay(raw, typed);
        const bool rawOnly = tableStyleCoreFieldsAreRawOnly(raw, typed);
        if (!canOverlay && !rawOnly)
            return false;
        struct RawCmcProjection {
            int rgb{-1};
            std::string name;
            std::string bookName;
            bool sawName{false};
            bool sawBookName{false};
        };
        struct RawBorderProjection {
            int lineWeight{0};
            int visible{0};
            int color{0};
            RawCmcProjection colorCmc;
        };
        struct RawRowProjection {
            std::string textStyleName;
            double textHeight{0.0};
            int textAlignment{0};
            int textColor{0};
            int fillColor{0};
            bool hasBackgroundColor{false};
            int valueDataType{0};
            int valueUnitType{0};
            RawCmcProjection textColorCmc;
            RawCmcProjection fillColorCmc;
            std::array<RawBorderProjection, 6> borders{};
            bool sawTextStyleName{false};
            bool sawTextHeight{false};
            bool sawTextAlignment{false};
            bool sawTextColor{false};
            bool sawFillColor{false};
            bool sawBackground{false};
            bool sawDataType{false};
            bool sawUnitType{false};
            std::array<bool, 6> sawLineWeight{};
            std::array<bool, 6> sawVisibility{};
            std::array<bool, 6> sawBorderColor{};
        };
        enum class ColorTarget : std::uint8_t {
            None,
            Text,
            Fill,
            Border
        };
        const auto readInteger = [](const DRW_Variant& group, int& value) {
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            value = group.i_val();
            return true;
        };
        const auto readDouble = [](const DRW_Variant& group, double& value) {
            if (group.type() != DRW_Variant::DOUBLE
                || !std::isfinite(group.d_val()))
                return false;
            value = group.d_val();
            return true;
        };
        std::vector<RawRowProjection> rows;
        std::size_t descriptionCount = 0;
        bool sawBody = false;
        bool sawHeader = false;
        bool nestedProjectionValid = true;
        int currentRow = -1;
        ColorTarget colorTarget = ColorTarget::None;
        RawCmcProjection* currentCmc = nullptr;

        for (const DRW_Variant& group : raw.groups) {
            const int code = group.code();
            if (isDxfHandleCode(code) && code != 5 && code != 330)
                return false;
            if (code != 420 && code != 430 && code != 431) {
                colorTarget = ColorTarget::None;
                currentCmc = nullptr;
            }
            if (code == 3) {
                if (!tableStyleDescriptionMatchesRaw(
                        group, typed,
                        /*allowEditedDescription=*/true)
                    || ++descriptionCount != 1u)
                    return false;
                sawBody = true;
            } else if (code == 70 || code == 71 || code == 40
                       || code == 41) {
                sawBody = true;
            } else if (code == 281) {
                sawHeader = true;
                sawBody = true;
            } else if (code == 7 && sawBody && sawHeader) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr || rows.size() >= 3u) {
                    nestedProjectionValid = false;
                    currentRow = -1;
                    continue;
                }
                const std::string key = layoutSymbolKey(group.c_str());
                if (key.empty()
                    || std::count_if(data.textStyles.begin(),
                                     data.textStyles.end(),
                        [&key](const DRW_Textstyle& style) {
                            return layoutSymbolKey(style.name) == key;
                        }) != 1)
                    return false;
                RawRowProjection row;
                row.textStyleName = group.c_str();
                row.sawTextStyleName = true;
                if (currentRow >= 0
                    && (!rows[static_cast<std::size_t>(currentRow)].sawTextHeight
                        || !rows[static_cast<std::size_t>(currentRow)].sawTextAlignment
                        || !rows[static_cast<std::size_t>(currentRow)].sawTextColor
                        || !rows[static_cast<std::size_t>(currentRow)].sawFillColor
                        || !rows[static_cast<std::size_t>(currentRow)].sawBackground
                        || (rows[static_cast<std::size_t>(currentRow)].sawDataType
                            != rows[static_cast<std::size_t>(currentRow)].sawUnitType)))
                    nestedProjectionValid = false;
                rows.push_back(std::move(row));
                currentRow = static_cast<int>(rows.size() - 1u);
                colorTarget = ColorTarget::None;
            } else if (currentRow >= 0) {
                RawRowProjection& row = rows[static_cast<std::size_t>(currentRow)];
                if (code == 140) {
                    if (row.sawTextHeight)
                        nestedProjectionValid = false;
                    if (!readDouble(group, row.textHeight))
                        return false;
                    row.sawTextHeight = true;
                } else if (code == 170 || code == 62 || code == 63
                           || code == 283 || code == 90 || code == 91) {
                    int value = 0;
                    if (!readInteger(group, value))
                        return false;
                    if (code == 170) {
                        if (row.sawTextAlignment)
                            nestedProjectionValid = false;
                        row.textAlignment = value;
                        row.sawTextAlignment = true;
                    } else if (code == 62) {
                        if (row.sawTextColor)
                            nestedProjectionValid = false;
                        row.textColor = value;
                        row.sawTextColor = true;
                        colorTarget = ColorTarget::Text;
                        currentCmc = &row.textColorCmc;
                    } else if (code == 63) {
                        if (row.sawFillColor)
                            nestedProjectionValid = false;
                        row.fillColor = value;
                        row.sawFillColor = true;
                        colorTarget = ColorTarget::Fill;
                        currentCmc = &row.fillColorCmc;
                    } else if (code == 283) {
                        if (value != 0 && value != 1)
                            nestedProjectionValid = false;
                        if (row.sawBackground)
                            nestedProjectionValid = false;
                        row.hasBackgroundColor = value != 0;
                        row.sawBackground = true;
                    } else if (code == 90) {
                        if (row.sawDataType)
                            nestedProjectionValid = false;
                        row.valueDataType = value;
                        if (!tableStyleValueDataTypeValid(
                                value, raw.m_version))
                            nestedProjectionValid = false;
                        row.sawDataType = true;
                    } else {
                        if (row.sawUnitType)
                            nestedProjectionValid = false;
                        row.valueUnitType = value;
                        if (!tableStyleValueUnitTypeValid(
                                value, raw.m_version))
                            nestedProjectionValid = false;
                        row.sawUnitType = true;
                    }
                } else if (code == 420 || code == 430 || code == 431) {
                    if (currentCmc == nullptr
                        || colorTarget == ColorTarget::None)
                        return false;
                    if (code == 420) {
                        if (currentCmc->rgb >= 0)
                            nestedProjectionValid = false;
                        if (!readInteger(group, currentCmc->rgb)
                            || currentCmc->rgb < 0
                            || currentCmc->rgb > 0xFFFFFF)
                            return false;
                    } else {
                        if (group.type() != DRW_Variant::STRING
                            || group.c_str() == nullptr)
                            return false;
                        if (code == 430) {
                            if (currentCmc->sawName)
                                nestedProjectionValid = false;
                            currentCmc->name = group.c_str();
                            currentCmc->sawName = true;
                        } else {
                            if (currentCmc->sawBookName)
                                nestedProjectionValid = false;
                            currentCmc->bookName = group.c_str();
                            currentCmc->sawBookName = true;
                        }
                    }
                } else if (code >= 274 && code <= 279) {
                    const std::size_t index =
                        static_cast<std::size_t>(code - 274);
                    if (row.sawLineWeight[index])
                        nestedProjectionValid = false;
                    if (!readInteger(group, row.borders[index].lineWeight))
                        return false;
                    row.sawLineWeight[index] = true;
                } else if (code >= 284 && code <= 289) {
                    const std::size_t index =
                        static_cast<std::size_t>(code - 284);
                    int value = 0;
                    if (row.sawVisibility[index])
                        nestedProjectionValid = false;
                    if (!readInteger(group, value)
                        || (value != 0 && value != 1))
                        nestedProjectionValid = false;
                    row.borders[index].visible = value;
                    row.sawVisibility[index] = true;
                } else if (code >= 64 && code <= 69) {
                    const std::size_t index =
                        static_cast<std::size_t>(code - 64);
                    if (row.sawBorderColor[index])
                        nestedProjectionValid = false;
                    if (!readInteger(group, row.borders[index].color))
                        return false;
                    row.sawBorderColor[index] = true;
                    colorTarget = ColorTarget::Border;
                    currentCmc = &row.borders[index].colorCmc;
                }
            }
        }
        if (descriptionCount != 1u)
            return false;
        for (const RawRowProjection& row : rows) {
            if (!row.sawTextStyleName || !row.sawTextHeight
                || !row.sawTextAlignment || !row.sawTextColor
                || !row.sawFillColor || !row.sawBackground
                || row.sawDataType != row.sawUnitType)
                nestedProjectionValid = false;
        }
        if (!nestedProjectionValid)
            return typed.m_rowStyles.empty();
        if (rows.size() != typed.m_rowStyles.size())
            return false;
        const auto cmcMatches = [](const RawCmcProjection& rawCmc,
                                   const DRW_TableStyleCmcColor& typedCmc) {
            return rawCmc.rgb == typedCmc.m_rgb
                && rawCmc.name == typedCmc.m_name
                && rawCmc.bookName == typedCmc.m_bookName
                && typedCmc.m_method == 0 && typedCmc.m_flags == 0
                && typedCmc.m_reservedIndex == 0;
        };
        for (std::size_t index = 0; index < rows.size(); ++index) {
            const RawRowProjection& rawRow = rows[index];
            const DRW_TableStyleRowStyle& row = typed.m_rowStyles[index];
            const std::string rawTextStyleKey =
                layoutSymbolKey(rawRow.textStyleName);
            const bool textStyleHandleMatches = row.m_textStyleHandle == 0u
                || (row.m_textStyleHandle != DRW::NoHandle
                    && std::count_if(data.textStyles.begin(),
                                     data.textStyles.end(),
                        [&row, &rawTextStyleKey](
                                const DRW_Textstyle& textStyle) {
                            return textStyle.handle == row.m_textStyleHandle
                                && layoutSymbolKey(textStyle.name)
                                    == rawTextStyleKey;
                        }) == 1);
            if (!rawRow.sawTextStyleName || !rawRow.sawTextHeight
                || !rawRow.sawTextAlignment || !rawRow.sawTextColor
                || !rawRow.sawFillColor || !rawRow.sawBackground
                || rawRow.sawDataType != rawRow.sawUnitType
                || row.m_textStyleName != rawRow.textStyleName
                || !textStyleHandleMatches
                || (row.m_textHeight != rawRow.textHeight
                    && (!std::isfinite(row.m_textHeight)
                        || row.m_textHeight < 0.0))
                || (row.m_textAlignment != rawRow.textAlignment
                    && (row.m_textAlignment < 0
                        || row.m_textAlignment
                            > std::numeric_limits<std::uint16_t>::max()))
                || (row.m_textColor != rawRow.textColor
                    && (row.m_textColor < 0 || row.m_textColor > 255))
                || (row.m_fillColor != rawRow.fillColor
                    && (row.m_fillColor < 0 || row.m_fillColor > 255))
                || (row.m_valueDataType != rawRow.valueDataType
                    && (!rawRow.sawDataType
                        || !tableStyleValueDataTypeValid(
                            row.m_valueDataType, raw.m_version)))
                || (row.m_valueUnitType != rawRow.valueUnitType
                    && (!rawRow.sawUnitType
                        || !tableStyleValueUnitTypeValid(
                            row.m_valueUnitType, raw.m_version)))
                || !row.m_valueFormatString.empty()
                || !cmcMatches(rawRow.textColorCmc, row.m_textColorCmc)
                || !cmcMatches(rawRow.fillColorCmc, row.m_fillColorCmc)
                || row.m_borders.size() != rawRow.borders.size())
                return false;
            for (std::size_t borderIndex = 0;
                 borderIndex < rawRow.borders.size(); ++borderIndex) {
                const RawBorderProjection& rawBorder =
                    rawRow.borders[borderIndex];
                const DRW_TableStyleBorder& border =
                    row.m_borders[borderIndex];
                if (border.m_edgeFlags != (1 << borderIndex)
                    || border.m_propertyOverrideFlags != 0
                    || border.m_borderType != 0
                    || border.m_lineTypeHandle != 0u
                    || border.m_doubleLineSpacing != 0.0
                    || (border.m_lineWeight != rawBorder.lineWeight
                        && (border.m_lineWeight
                                < std::numeric_limits<std::int16_t>::min()
                            || border.m_lineWeight
                                > std::numeric_limits<std::int16_t>::max()))
                    || (border.m_visible != rawBorder.visible
                        && (border.m_visible != 0 && border.m_visible != 1))
                    || (border.m_color != rawBorder.color
                        && (border.m_color < 0 || border.m_color > 255))
                    || !cmcMatches(rawBorder.colorCmc, border.m_colorCmc))
                    return false;
            }
        }
        return true;
    };
    for (const DRW_Dictionary::Entry& entry : styleDictionary->m_entries) {
        const std::string key = layoutSymbolKey(entry.m_name);
        const auto typed = typedStyles.find(entry.m_handle);
        const auto raw = rawStyles.find(entry.m_handle);
        const bool rawPayloadMatches = typedDwgTableStyleRoute
            || (raw != rawStyles.end()
                && typed != typedStyles.end()
                && rawTableStylePayloadMatches(*raw->second,
                                               *typed->second));
        if (key.empty() || entry.m_handle == 0
            || entry.m_handle == DRW::NoHandle
            || typed == typedStyles.end()
            || (typedDwgTableStyleRoute
                ? raw != rawStyles.end() : raw == rawStyles.end())
            || !visitedStyleHandles.insert(entry.m_handle).second
            || !visitedStyleNames.insert(key).second
            || typed->second->parentHandle != styleDictionary->handle
            || !rawPayloadMatches)
            return false;
        m_tableStylesToEmit.push_back(entry.m_handle);
    }
    if (visitedStyleHandles.size() != typedStyles.size()
        || (!typedDwgTableStyleRoute
            && visitedStyleHandles.size() != rawStyles.size()))
        return false;
    for (const std::uint32_t handle : requestedStyleHandles) {
        if (visitedStyleHandles.count(handle) != 1u)
            return false;
    }
    m_tableStyleDictionaryHandles.push_back(styleDictionary->handle);

    return true;
}

void dx_iface::writeEntityOrTableFallback(DRW_Entity* entity) {
    if (entity == nullptr || entity->eType != DRW::INSERT) {
        writeEntity(entity);
        return;
    }
    const auto table = m_tableFallbacks.find(entity->handle);
    if (table == m_tableFallbacks.end()) {
        writeEntity(entity);
        return;
    }
    if (table->second == nullptr || table->second->handle != entity->handle) {
        (void)dxfW->writeTable(nullptr);
        return;
    }
    if (!m_emittedTableHandles.insert(entity->handle).second) {
        // Use the codec's normal transactional failure path: a typed TABLE
        // and its synthetic INSERT fallback must never both be published.
        (void)dxfW->writeTable(nullptr);
        return;
    }
    // The codec mints output identities on borrowed models. TABLE must use
    // the same source/linked-identity restoration as ordinary entities, or
    // the next export cannot join it to its unchanged 2D INSERT projection.
    writeEntity(table->second);
}

bool dx_iface::preallocateBlockRecordXdataEntityHandles() {
    if (cData == nullptr || dxfW == nullptr)
        return false;
    try {
        std::unordered_map<std::uint32_t, std::size_t> typedEntityHandleCounts;
        const auto countTypedEntityHandles = [&typedEntityHandleCounts](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity != nullptr && entity->handle != 0
                    && entity->handle != DRW::NoHandle)
                    ++typedEntityHandleCounts[entity->handle];
            }
        };
        countTypedEntityHandles(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks)
            countTypedEntityHandles(block);

        for (const DRW_Block_Record& record : cData->blockRecords) {
            for (const DRW_Variant* value : record.extData) {
                if (value == nullptr || value->code() != 1005
                    || value->type() != DRW_Variant::STRING
                    || value->content.s == nullptr)
                    continue; // writeExtData reports malformed values later.
                std::uint64_t sourceHandle = 0;
                const std::string& text = *value->content.s;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), sourceHandle, 16);
                if (parsed.ec != std::errc{}
                    || parsed.ptr != text.data() + text.size()
                    || sourceHandle == 0
                    || sourceHandle
                           > std::numeric_limits<std::uint32_t>::max())
                    continue; // Preserve writeExtData's validation boundary.
                const auto target = typedEntityHandleCounts.find(
                    static_cast<std::uint32_t>(sourceHandle));
                if (target == typedEntityHandleCounts.end())
                    continue; // Tables/objects use their own remap paths.
                if (target->second != 1u
                    || dxfW->preallocateEntityHandle(
                           static_cast<std::uint32_t>(sourceHandle)) == 0)
                    return false;
            }
        }
    } catch (...) {
        return false;
    }
    return true;
}

bool dx_iface::preallocateDxfMLineLinetypeXdataEntityHandles() {
    if (cData==nullptr || dxfW==nullptr
        || !hasUnchangedDxfMLineLinetypes())
        return false;
    for (const auto& row:m_dxfMLineLinetypes) {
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
            if (row.second.xdataEntityHandles[i]==0u
                || row.second.xdataEntityModels[i]==nullptr
                || row.second.xdataEntityOwners[i]==0u
                || dxfW->preallocateEntityHandle(
                    row.second.xdataEntityHandles[i])==0u)
                return false;
        }
    }
    return true;
}

bool dx_iface::isClosedDwgGeoDataGraph(const DRW_GeoData& geo) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1027 || cData->importGeneration == 0u
        || cData->dictionaryCaptureFailed || geo.m_version != 3
        || geo.handle == 0u || geo.handle == DRW::NoHandle
        || geo.parentHandle == 0u || geo.parentHandle == DRW::NoHandle
        || geo.m_hostBlockHandle == 0u || geo.m_hostBlockHandle == DRW::NoHandle
        || geo.parentHandle == geo.m_hostBlockHandle
        || geo.reactorCount() != 1 || geo.reactorHandles.size() != 1u
        || geo.reactorHandles.front() != geo.parentHandle
        || geo.xDictHandle != 0u || geo.extensionDictionaryFlag() != 1u
        || geo.hasDataStorageBinaryData() || !geo.appData.empty()
        || !geo.extData.empty())
        return false;
    try {
        const DRW_Block_Record* host = nullptr;
        std::size_t hostCount = 0u, hostNames = 0u, hostDictionaryOwners = 0u;
        for (const DRW_Block_Record& block : cData->blockRecords) {
            if (sameAsciiName(block.name, "*Model_Space"))
                ++hostNames;
            if (block.xDictHandle == geo.parentHandle)
                ++hostDictionaryOwners;
            if (block.handle == geo.m_hostBlockHandle) {
                host = &block;
                ++hostCount;
            }
        }
        if (!cData->hasCompleteDwgBlockRecordControlMembership()
            || hostCount != 1u || hostNames != 1u || hostDictionaryOwners != 1u
            || host == nullptr || !sameAsciiName(host->name, "*Model_Space")
            || host->xDictHandle != geo.parentHandle
            || host->flags != 64 || host->xrefUnloaded
            || host->insUnits != 0 || !host->canExplode || host->blockScaling != 0
            || host->basePoint.x != 0.0 || host->basePoint.y != 0.0
            || host->basePoint.z != 0.0 || host->xrefIndex != -1
            || host->xrefBlockHandle.ref != 0u || !host->xrefPath.empty()
            || !host->description.empty() || !host->previewData.empty()
            || host->insertCount != 0u || !host->insertHandles.empty()
            || host->reactorCount() != 0 || !host->reactorHandles.empty()
            || host->extensionDictionaryFlag() != 0u
            || host->hasDataStorageBinaryData() || !host->appData.empty()
            || !host->extData.empty()
            || !cData->m_dwgGeoHostSeen || cData->m_dwgGeoHostCaptureFailed
            || !cData->m_dwgGeoHostProfile
            || cData->m_dwgGeoHostGeneration != cData->importGeneration
            || cData->m_dwgGeoHostHandle != host->handle
            || cData->m_dwgGeoHostParent != host->parentHandle
            || cData->m_dwgGeoHostDictionary != host->xDictHandle)
            return false;
        const DRW_Dictionary* owner = nullptr;
        std::size_t owners = 0u, targetEntries = 0u, dictionaryAliases = 0u;
        const auto countEntries = [&targetEntries, &dictionaryAliases, &geo](const auto& dictionary) {
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                if (entry.m_handle == geo.handle)
                    ++targetEntries;
                else if (entry.m_handle == geo.parentHandle)
                    ++dictionaryAliases;
            }
        };
        if (cData->hasNamedObjectDictionary)
            countEntries(cData->namedObjectDictionary);
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            countEntries(dictionary);
            if (dictionary.handle == geo.parentHandle) {
                owner = &dictionary;
                ++owners;
            }
        }
        for (const DRW_DictionaryWithDefault& dictionary : cData->dictionaryWithDefaults)
            countEntries(dictionary);
        if (owners != 1u || owner == nullptr || targetEntries != 1u
            || dictionaryAliases != 0u
            || owner->parentHandle != host->handle || owner->flags != 0
            || owner->hardOwner != 1 || owner->cloning != 1
            || !owner->hasCompleteDwgEntries() || owner->countCap
            || owner->m_entries.size() != 1u
            || owner->m_entries.front().m_name != "ACAD_GEOGRAPHICDATA"
            || owner->m_entries.front().m_handle != geo.handle
            || owner->m_entries.front().m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
            || owner->xDictHandle != 0u || owner->extensionDictionaryFlag() != 1u
            || owner->reactorCount() != 0 || !owner->reactorHandles.empty()
            || owner->hasDataStorageBinaryData() || !owner->appData.empty()
            || !owner->extData.empty())
            return false;
        const dx_data::StandardDwgFrameKey dictionaryKey{
            cData->importGeneration, owner->handle};
        const auto dictionaryFrame = cData->m_standardDwgObjectFrames.find(dictionaryKey);
        std::uint32_t sourceOwner = DRW::NoHandle;
        if (cData->m_opaqueDwgSourceFrameIdentities.count(dictionaryKey) != 1u
            || !cData->getCompleteDwgDictionaryOwner(owner->handle, sourceOwner)
            || sourceOwner != host->handle
            || dictionaryFrame == cData->m_standardDwgObjectFrames.end()
            || dictionaryFrame->second.raw.m_objectType != dwgObjType::DICTIONARY
            || dictionaryFrame->second.raw.m_handle != owner->handle
            || dictionaryFrame->second.raw.m_version != cData->sourceVersion
            || dictionaryFrame->second.raw.m_isEntity
            || dictionaryFrame->second.raw.m_hasDataStorage
            || !dictionaryFrame->second.publicationSeen
            || !dictionaryFrame->second.membershipSeen
            || !dictionaryFrame->second.payloadMatched
            || !dictionaryFrame->second.typedBaseline
            || dictionaryFrame->second.opaquePayload
            || !standardDwgModelsEqual(*owner, *dictionaryFrame->second.typedBaseline,
                                       cData->sourceVersion, dwgObjType::DICTIONARY))
            return false;
        const auto source = cData->m_opaqueDwgSourceFrames.find(
            {cData->importGeneration, geo.handle});
        return source != cData->m_opaqueDwgSourceFrames.end()
            && source->second.m_version == cData->sourceVersion
            && source->second.m_handle == geo.handle
            && source->second.m_commonHandleDataValidated
            && drwDwgCommonLinkEvidenceValidated(source->second.m_commonLinkEvidence)
            && source->second.m_parentHandle == owner->handle
            && source->second.m_numReactors == 1
            && source->second.m_reactorHandles == geo.reactorHandles
            && source->second.m_xDictHandle == 0u
            && source->second.m_xDictFlag == 1u;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDwgGeoDataGraphs() const noexcept {
    if (m_extensionGeoDataHandles.empty())
        return m_dwgGeoDataGraphs.empty();
    if (cData == nullptr || cData != m_dwgGeoDataSourceOwner
        || cData->importGeneration == 0u
        || cData->importGeneration != m_dwgGeoDataSourceGeneration)
        return false;
    for (const std::uint32_t handle : m_extensionGeoDataHandles) {
        const dx_data::GeoDataKey key{cData->importGeneration, handle};
        const auto geo = cData->geoDataObjects.find(key);
        const auto role = cData->m_dwgGeoDataSourceRoles.find(key);
        const auto source = cData->m_opaqueDwgSourceFrames.find(key);
        if (geo == cData->geoDataObjects.end()
            || role == cData->m_dwgGeoDataSourceRoles.end()
            || source == cData->m_opaqueDwgSourceFrames.end()
            || geo->second.handle != handle
            || role->second.first != geo->second.m_version
            || role->second.second != geo->second.m_hostBlockHandle
            || source->second.m_parentHandle != geo->second.parentHandle
            || source->second.m_numReactors != geo->second.reactorCount()
            || source->second.m_reactorHandles != geo->second.reactorHandles
            || source->second.m_xDictHandle != geo->second.xDictHandle
            || source->second.m_xDictFlag != geo->second.extensionDictionaryFlag()
            || source->second.m_hasDataStorage != geo->second.hasDataStorageBinaryData())
            return false;
    }
    for (const DwgGeoDataGraphBinding& binding : m_dwgGeoDataGraphs) {
        const auto geo = cData->geoDataObjects.find(
            {cData->importGeneration, binding.object});
        if (geo == cData->geoDataObjects.end()
            || geo->second.parentHandle != binding.dictionary
            || geo->second.m_hostBlockHandle != binding.host
            || !isClosedDwgGeoDataGraph(geo->second))
            return false;
    }
    return true;
}

bool dx_iface::inspectDwgGeoDataTables(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    m_dwgGeoDataTablesInspected = false;
    if (m_dwgGeoDataGraphs.empty()) return true;
    if (m_dwgGeoDataGraphs.size() != 1u || dxfW == nullptr
        || view.version != DRW::AC1027 || !hasUnchangedDwgGeoDataGraphs()) return false;
    try {
        const std::uint32_t dictionary = dxfW->remapHandle(
            m_dwgGeoDataGraphs.front().dictionary);
        std::size_t seen = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view name, std::uint32_t handle) {
                return name == "BLOCK_RECORD"
                    && handle == DRW::DxfModelSpaceBlockRecordHandle;
            }, [&](const auto& shape, std::string_view body) {
                if (++seen != 1u) return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token token;
                bool inExtension = false, sawSubclass = false;
                unsigned groups = 0u, targets = 0u;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 100) sawSubclass = true;
                    if (token.code == 102 && token.text == "{ACAD_XDICTIONARY") {
                        if (sawSubclass || inExtension || ++groups != 1u) return false;
                        inExtension = true;
                    } else if (token.code == 102 && token.text == "}" && inExtension) {
                        inExtension = false;
                    } else if (inExtension && token.code == 360) {
                        std::uint32_t value = 0u;
                        const auto parsed = std::from_chars(token.text.data(),
                            token.text.data() + token.text.size(), value, 16);
                        if (parsed.ec != std::errc{}
                            || parsed.ptr != token.text.data() + token.text.size()
                            || value != dictionary || ++targets != 1u) return false;
                    }
                }
                if (inExtension || groups != 1u || targets != 1u) return false;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeBlockRecord(body, [&](const DRW_Block_Record& actual) {
                    return actual.handle == shape.handle
                        && sameAsciiName(actual.name, "*Model_Space")
                        && actual.xDictHandle == dictionary;
                });
            });
        m_dwgGeoDataTablesInspected = inspected && seen == 1u;
        return m_dwgGeoDataTablesInspected;
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgGeoDataObjects(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgGeoDataObjectsInspected = false;
    if (m_dwgGeoDataGraphs.empty()) return true;
    if (m_dwgGeoDataGraphs.size() != 1u || dxfW == nullptr
        || !m_dwgGeoDataTablesInspected || view.version != DRW::AC1027
        || !hasUnchangedDwgGeoDataGraphs()) return false;
    try {
        const auto& graph = m_dwgGeoDataGraphs.front();
        const DRW_GeoData& source = cData->geoDataObjects.at(
            {cData->importGeneration, graph.object});
        const std::uint32_t object = dxfW->remapHandle(graph.object);
        const std::uint32_t dictionary = dxfW->remapHandle(graph.dictionary);
        std::size_t seen = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [object](std::string_view name, std::uint32_t handle) {
                return name == "GEODATA" && handle == object;
            }, [&](const auto&, std::string_view body) {
                if (++seen != 1u) return false;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_GeoData>(body, [&](const DRW_GeoData& actual) {
                    const auto point = [](const DRW_Coord& a, const DRW_Coord& b) {
                        return a.x == b.x && a.y == b.y && a.z == b.z;
                    };
                    if (actual.handle != object || actual.parentHandle != dictionary
                        || actual.m_hostBlockHandle != DRW::DxfModelSpaceBlockRecordHandle
                        || actual.reactorHandles != std::vector<std::uint32_t>{dictionary}
                        || actual.m_version != source.m_version
                        || actual.m_coordinatesType != source.m_coordinatesType
                        || !point(actual.m_designPoint, source.m_designPoint)
                        || !point(actual.m_referencePoint, source.m_referencePoint)
                        || !point(actual.m_upDirection, source.m_upDirection)
                        || !point(actual.m_northDirection, source.m_northDirection)
                        || actual.m_horizontalUnitScale != source.m_horizontalUnitScale
                        || actual.m_verticalUnitScale != source.m_verticalUnitScale
                        || actual.m_horizontalUnits != source.m_horizontalUnits
                        || actual.m_verticalUnits != source.m_verticalUnits
                        || actual.m_scaleEstimationMethod != source.m_scaleEstimationMethod
                        || actual.m_userSpecifiedScaleFactor != source.m_userSpecifiedScaleFactor
                        || actual.m_enableSeaLevelCorrection != source.m_enableSeaLevelCorrection
                        || actual.m_seaLevelElevation != source.m_seaLevelElevation
                        || actual.m_coordinateProjectionRadius != source.m_coordinateProjectionRadius
                        || actual.m_coordinateSystemDefinition != source.m_coordinateSystemDefinition
                        || actual.m_geoRssTag != source.m_geoRssTag
                        || actual.m_observationFromTag != source.m_observationFromTag
                        || actual.m_observationToTag != source.m_observationToTag
                        || actual.m_observationCoverageTag != source.m_observationCoverageTag
                        || actual.m_points.size() != source.m_points.size()
                        || actual.m_faces.size() != source.m_faces.size()) return false;
                    for (std::size_t i = 0u; i < source.m_points.size(); ++i)
                        if (!point(actual.m_points[i].m_source, source.m_points[i].m_source)
                            || !point(actual.m_points[i].m_destination, source.m_points[i].m_destination)) return false;
                    for (std::size_t i = 0u; i < source.m_faces.size(); ++i)
                        if (actual.m_faces[i].m_index1 != source.m_faces[i].m_index1
                            || actual.m_faces[i].m_index2 != source.m_faces[i].m_index2
                            || actual.m_faces[i].m_index3 != source.m_faces[i].m_index3) return false;
                    return true;
                });
            });
        m_dwgGeoDataObjectsInspected = inspected && seen == 1u;
        return m_dwgGeoDataObjectsInspected;
    } catch (...) { return false; }
}

bool dx_iface::prepareDwgGeoDataOutput(bool debug) {
    m_extensionGeoDataHandles.clear();
    m_dwgGeoDataSourceOwner = nullptr;
    m_dwgGeoDataSourceGeneration = 0u;
    m_dwgGeoDataGraphs.clear();
    m_dwgGeoDataTablesInspected = false;
    m_dwgGeoDataObjectsInspected = false;
    const auto fail = [debug](const char* reason) {
        if (debug)
            std::cerr << "GEODATA output profile failed: " << reason << '\n';
        return false;
    };
    if (cData == nullptr)
        return fail("missing adapter data");
    if (cData->sourceFormat != dx_source_format::DWG)
        return true;
    if (cData->geoDataCaptureFailed)
        return fail("typed callback capture failed");

    const std::uint64_t generation = cData->importGeneration;
    const auto firstGeoData = cData->geoDataObjects.lower_bound({generation, 0u});
    std::size_t typedCount = 0u;
    for (auto current = firstGeoData;
         current != cData->geoDataObjects.end()
             && current->first.first == generation;
         ++current)
        ++typedCount;

    const auto matchesFamily = [](const std::string& className,
                                  const std::string& recordName) noexcept {
        return asciiIdentifierEquals(className, "ACDBGEODATA")
            || asciiIdentifierEquals(recordName, "GEODATA")
            || asciiIdentifierEquals(recordName, "ACDBGEODATA");
    };
    const bool completeClassReport = cData->dwgClassCoverage.m_complete
        && cData->dwgClassCoverage.m_status
            == DRW_DwgClassCoverageStatus::FinalizedComplete
        && cData->hasUnchangedDwgClassEvidence();
    if (!completeClassReport) {
        if (typedCount != 0u || countDwgClassFamilyFrames(
                cData->m_opaqueDwgSourceFrames, generation, nullptr, matchesFamily) != 0u)
            return fail("complete unchanged DWG CLASS evidence unavailable");
        return true;
    }

    const auto isGeoDataClass = [&matchesFamily](const DRW_DwgClassCoverageEntry& entry) {
        return matchesFamily(entry.m_className, entry.m_recordName);
    };
    const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
    for (const DRW_DwgClassCoverageEntry& entry :
         cData->dwgClassCoverage.m_entries) {
        if (!isGeoDataClass(entry))
            continue;
        if (sourceClass != nullptr)
            return fail("ambiguous source GEODATA CLASS rows");
        sourceClass = &entry;
    }

    const std::size_t sourceFrameCount = countDwgClassFamilyFrames(
        cData->m_opaqueDwgSourceFrames, generation, sourceClass, matchesFamily);

    if (sourceClass == nullptr) {
        return typedCount == 0u && sourceFrameCount == 0u
            ? true : fail("typed or source frames lack a matching CLASS row");
    }
    if (hasBoundLegacyEmptyClass(*sourceClass)) return true;
    if (sourceClass->m_state != DRW_DwgClassCoverageState::Published
        || sourceClass->m_reason != DRW_DwgClassCoverageReason::None
        || sourceClass->m_instanceCount < 0
        || sourceClass->m_wasAProxyFlag != 0
        || sourceClass->m_entityFlag != 0
        || !sameAsciiName(sourceClass->m_className, "AcDbGeoData")
        || (!sameAsciiName(sourceClass->m_recordName, "GEODATA")
            && !sameAsciiName(sourceClass->m_recordName, "ACDBGEODATA")))
        return fail("source CLASS is unpublished, proxy, entity, or unsupported name");

    DRW_Class canonicalClass;
    if (!dxfRW::dxfClassForRecordName("GEODATA", canonicalClass)
        || !sameAsciiName(canonicalClass.className,
                          sourceClass->m_className)
        || !sameAsciiName(canonicalClass.appName, sourceClass->m_appName)
        || canonicalClass.proxyFlag != sourceClass->m_proxyFlag)
        return fail("source CLASS metadata differs from canonical DXF GEODATA");

    if (static_cast<std::size_t>(sourceClass->m_instanceCount)
            != sourceFrameCount
        || sourceFrameCount != typedCount)
        return fail("CLASS instance count, opaque frames, and typed callbacks differ");
    if (typedCount == 0u)
        return true;
    if (generation == 0u || cData->blockRecords.empty())
        return fail("missing import generation or BLOCK_RECORD table");
    m_dwgGeoDataSourceOwner = cData;
    m_dwgGeoDataSourceGeneration = generation;

    std::unordered_set<std::uint32_t> outputHandles;
    try {
        outputHandles.reserve(typedCount);
        m_extensionGeoDataHandles.reserve(typedCount);
        for (auto current = firstGeoData;
             current != cData->geoDataObjects.end()
                 && current->first.first == generation;
             ++current) {
            const DRW_GeoData& geoData = current->second;
            const bool dictionaryGraph = isClosedDwgGeoDataGraph(geoData);
            const auto sourceRole = cData->m_dwgGeoDataSourceRoles.find(current->first);
            if (current->first.second == 0u
                || current->first.second == DRW::NoHandle
                || geoData.handle != current->first.second
                || sourceRole == cData->m_dwgGeoDataSourceRoles.end()
                || sourceRole->second.first != geoData.m_version
                || sourceRole->second.second != geoData.m_hostBlockHandle
                || geoData.m_version < 1 || geoData.m_version > 3
                || geoData.parentHandle == 0u
                || geoData.parentHandle == DRW::NoHandle
                || (!dictionaryGraph
                    && (geoData.m_version > 2
                        || geoData.m_hostBlockHandle != geoData.parentHandle
                        || !geoData.reactorHandles.empty()
                        || geoData.reactorCount() != 0
                        || geoData.extensionDictionaryFlag() != 0u))
                || geoData.xDictHandle != 0u
                || geoData.hasDataStorageBinaryData()
                || !geoData.appData.empty() || !geoData.extData.empty()
                || !outputHandles.insert(geoData.handle).second)
                return fail("body, common metadata, owner, host pointer, or identity is outside the closed profile");

            const DRW_UnsupportedObject* sourceFrame = nullptr;
            const dx_data::StandardDwgFrameKey sourceKey{
                generation, geoData.handle};
            const auto raw = cData->m_opaqueDwgSourceFrames.find(sourceKey);
            if (raw == cData->m_opaqueDwgSourceFrames.end())
                return fail("typed record lacks a retained source frame");
            sourceFrame = &raw->second;
            if (!sourceFrame->m_isCustomClass || sourceFrame->m_isEntity
                || !sourceFrame->m_hasClassDefinition
                || sourceFrame->m_objectType != sourceClass->m_classNumber
                || !sameAsciiName(sourceFrame->m_className,
                                  sourceClass->m_className)
                || !sameAsciiName(sourceFrame->m_recordName,
                                  sourceClass->m_recordName))
                return fail("source frame/class binding mismatch");
            if (!sourceFrame->m_commonHandleDataValidated
                || !drwDwgCommonLinkEvidenceValidated(
                    sourceFrame->m_commonLinkEvidence))
                return fail("source frame common-link evidence is unvalidated");
            if (sourceFrame->m_parentHandle != geoData.parentHandle)
                return fail("source frame owner differs from typed GEODATA owner");
            if (sourceFrame->m_numReactors != geoData.reactorCount()
                || sourceFrame->m_reactorHandles != geoData.reactorHandles
                || sourceFrame->m_xDictHandle != geoData.xDictHandle
                || sourceFrame->m_xDictFlag != geoData.extensionDictionaryFlag()
                || sourceFrame->m_hasDataStorage != geoData.hasDataStorageBinaryData())
                return fail("source frame common links differ from typed GEODATA");

            std::size_t hostMatches = 0u;
            for (const DRW_Block_Record& block : cData->blockRecords) {
                if (block.handle == geoData.m_hostBlockHandle) {
                    if (!sameAsciiName(block.name, "*Model_Space"))
                        return fail("host pointer resolves to a non-model-space BLOCK_RECORD");
                    ++hostMatches;
                }
            }
            if (hostMatches != 1u)
                return fail("host pointer does not resolve to one model-space BLOCK_RECORD");
            m_extensionGeoDataHandles.push_back(geoData.handle);
            if (dictionaryGraph)
                m_dwgGeoDataGraphs.push_back({geoData.handle,
                    static_cast<std::uint32_t>(geoData.parentHandle),
                    geoData.m_hostBlockHandle});
        }
    } catch (...) {
        m_extensionGeoDataHandles.clear();
        m_dwgGeoDataGraphs.clear();
        return fail("allocation failure while preparing output bindings");
    }
    return m_extensionGeoDataHandles.size() == typedCount;
}

bool dx_iface::validateImportedDxfPointCloudExSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure) noexcept {
    using Physical = DRW_DxfPhysicalEntitySource;
    using Callback = DRW_DxfEntitiesCallback;
    using BlockCallback = DRW_DxfBlockCallback;
    boundCount = 0u;
    failure = "incomplete DXF point-cloud source capture";
    auto& source = data.m_tableDxfSource;
    data.pointCloudExSourceBindingAttempted = true;
    data.pointCloudExSourceBindingComplete = false;
    data.pointCloudExSourceFieldProfileComplete = false;
    data.pointCloudExSourceBoundEntities = 0u;
    if (data.sourceFormat != dx_source_format::DXF
        || data.importGeneration == 0u
        || !data.dxfReadOutcome.readReturned
        || data.dxfReadOutcome.readThrew
        || !data.dxfReadOutcome.operationSucceeded
        || data.dxfReadOutcome.error != DRW::BAD_NONE
        || source.generation != data.importGeneration
        || !source.closed || !source.successful || source.failed
        || source.contextFailed || source.reader != nullptr
        || source.entitiesCaptureFailed
        || source.entitiesDeliveryCaptureFailed
        || source.blockSourceCaptureFailed
        || source.blockChildrenCaptureFailed
        || source.blockDeliveryCaptureFailed
        || !data.m_entitiesContainerIdentity.value)
        return false;

    std::unordered_map<std::uint32_t, const DRW_PointCloudEx*> output;
    std::unordered_set<const dx_ifaceBlock*> scanned;
    std::unordered_set<std::uint32_t> boundHandles;
    std::size_t outputCount = 0u;
    const auto scanOutput = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        if (!scanned.insert(block).second)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr)
                return false;
            if (entity->eType != DRW::POINTCLOUDEX)
                continue;
            const auto* cloud = dynamic_cast<const DRW_PointCloudEx*>(entity);
            if (cloud == nullptr || typeid(*entity) != typeid(DRW_PointCloudEx)
                || cloud->handle == 0u || cloud->handle == DRW::NoHandle
                || !output.emplace(cloud->handle, cloud).second)
                return false;
            ++outputCount;
        }
        return true;
    };
    try {
        if (!scanOutput(data.mBlock)) {
            failure = "retained DXF POINTCLOUDEX output inventory is ambiguous";
            return false;
        }
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!scanOutput(block)) {
                failure = "retained DXF POINTCLOUDEX output inventory is ambiguous";
                return false;
            }
        }
        const auto bind = [&](const DRW_PointCloudEx& original,
                              DRW::Version version) {
            const auto emitted = output.find(original.handle);
            return emitted != output.end()
                && original.parentHandle == emitted->second->parentHandle
                && pointCloudExModelEqual(original, *emitted->second, version)
                && boundHandles.insert(original.handle).second;
        };
        const auto findRecord = [](const std::vector<Physical>& records,
                                   const DRW_DxfPhysicalRecordSpan& begin)
                -> const Physical* {
            const auto found = std::lower_bound(records.begin(), records.end(),
                begin.ordinal, [](const Physical& record, std::size_t ordinal) {
                    return record.marker.ordinal < ordinal;
                });
            return found != records.end()
                    && found->marker.ordinal == begin.ordinal
                ? &*found : nullptr;
        };

        std::size_t physicalEntityCount = 0u;
        for (const auto& scope : source.entitiesDeliveries) {
            const auto& certificate = scope.certificate;
            if (scope.container != &data
                || scope.generation != data.importGeneration
                || scope.containerId != data.m_entitiesContainerIdentity.value
                || !scope.physical || !scope.delivery || !scope.observed
                || !scope.context || !certificate
                || certificate->container != &data
                || certificate->generation != scope.generation
                || certificate->containerId != scope.containerId
                || certificate->section != scope.section
                || certificate->physical.get() != scope.physical.get()
                || certificate->delivery.get() != scope.delivery.get()
                || certificate->observed.get() != scope.observed.get()
                || scope.physical->status
                    != DRW_DxfEntitiesSource::Status::Complete
                || scope.delivery->status
                    != DRW_DxfEntitiesDeliverySource::Status::Complete
                || scope.delivery->completedEvents
                    != scope.delivery->events.size()
                || scope.observed->size() != scope.delivery->events.size()
                || scope.physical->version != data.sourceVersion
                || scope.delivery->version != scope.physical->version
                || scope.delivery->binary != scope.physical->binary
                || !scope.context->captured
                || scope.context->sourceVersion != scope.physical->version
                || scope.context->binary != scope.physical->binary) {
                failure = "DXF ENTITIES source/delivery ownership is incomplete";
                return false;
            }
            std::unordered_set<std::size_t> matchedPhysical;
            for (std::size_t i = 0u; i < scope.delivery->events.size(); ++i) {
                const auto& event = scope.delivery->events[i];
                if (event.callback != Callback::addPointCloudEx)
                    continue;
                const auto& observed = (*scope.observed)[i];
                if (event.origin
                        != DRW_DxfEntitiesDeliveryEvent::Origin::Parser
                    || event.dispatch >= scope.delivery->dispatches.size()
                    || !event.hasValue
                    || event.entityType
                        != static_cast<std::int32_t>(DRW::POINTCLOUDEX)
                    || !observed.valueObserved || observed.modelUnavailable
                    || !observed.model) {
                    failure = "DXF ENTITIES POINTCLOUDEX event lacks an exact typed callback";
                    return false;
                }
                const auto& dispatch =
                    scope.delivery->dispatches[event.dispatch];
                if (dispatch.events != 1u || dispatch.firstEvent != i) {
                    failure = "DXF ENTITIES POINTCLOUDEX dispatch is not one-to-one";
                    return false;
                }
                const Physical* record = findRecord(
                    scope.physical->records, dispatch.begin);
                if (record == nullptr
                    || !pointCloudExDispatchMatchesRecord(
                        *record, dispatch.begin, dispatch.end)
                    || !pointCloudExPhysicalRecordValid(
                        *record, scope.physical->version,
                        scope.physical->binary)
                    || !matchedPhysical.insert(record->marker.ordinal).second) {
                    failure = "DXF ENTITIES POINTCLOUDEX event does not bind to one complete physical record";
                    return false;
                }
                const DRW_Entity& observedModel = *observed.model;
                const auto* cloud =
                    dynamic_cast<const DRW_PointCloudEx*>(&observedModel);
                if (cloud == nullptr
                    || typeid(observedModel) != typeid(DRW_PointCloudEx)
                    || cloud->handle != event.handle
                    || cloud->parentHandle != event.owner
                    || !pointCloudExSourceFieldProfileComplete(
                        *record, *cloud, scope.physical->version,
                        scope.physical->binary)
                    || !bind(*cloud, scope.physical->version)) {
                    failure = "DXF ENTITIES POINTCLOUDEX fields are outside the bounded profile or differ from its emitted model";
                    return false;
                }
                ++physicalEntityCount;
            }
            for (const Physical& record : scope.physical->records) {
                if (dx_block_membership::equal(record.name, "POINTCLOUDEX")
                    && matchedPhysical.count(record.marker.ordinal) != 1u) {
                    failure = "DXF ENTITIES POINTCLOUDEX physical record has no unique typed callback";
                    return false;
                }
            }
        }

        for (const auto& blockEntry : source.blockSources) {
            const auto& row = blockEntry.second;
            if (!row.children || !row.delivery) {
                if (row.deliveryExpected) {
                    failure = "DXF BLOCK POINTCLOUDEX source scope was not fully captured";
                    return false;
                }
                continue;
            }
            if (!row.closed || !row.beginPaired || !row.footerPaired
                || !row.deliveryFinished || row.deliveryPending
                || row.deliveryNext != row.delivery->events.size()
                || row.children->status
                    != DRW_DxfBlockChildrenSource::Status::Complete
                || row.delivery->status
                    != DRW_DxfBlockDeliverySource::Status::Complete
                || row.children->version != data.sourceVersion
                || row.delivery->version != row.children->version
                || row.delivery->binary != row.children->binary
                || row.children->blockHandle != blockEntry.first
                || row.delivery->blockHandle != blockEntry.first
                || row.pointCloudExModels.size()
                    != row.pointCloudExModelOwners.size()) {
                failure = "DXF BLOCK point-cloud source/delivery closure is incomplete";
                return false;
            }
            std::unordered_set<std::size_t> matchedPhysical;
            std::size_t blockCloudEvents = 0u;
            for (std::size_t i = 0u; i < row.delivery->events.size(); ++i) {
                const auto& event = row.delivery->events[i];
                if (event.callback != BlockCallback::addPointCloudEx)
                    continue;
                ++blockCloudEvents;
                if (!event.hasValue
                    || event.entityType
                        != static_cast<std::int32_t>(DRW::POINTCLOUDEX)
                    || event.dispatch >= row.delivery->dispatches.size()) {
                    failure = "DXF BLOCK POINTCLOUDEX event is malformed";
                    return false;
                }
                const auto& dispatch = row.delivery->dispatches[event.dispatch];
                const Physical* record = findRecord(
                    row.children->records, dispatch.begin);
                const auto model = row.pointCloudExModels.find(event.dispatch);
                const auto owner = row.pointCloudExModelOwners.find(event.dispatch);
                if (dispatch.events != 1u || dispatch.firstEvent != i
                    || record == nullptr
                    || !pointCloudExDispatchMatchesRecord(
                        *record, dispatch.begin, dispatch.end)
                    || !pointCloudExPhysicalRecordValid(
                        *record, row.children->version, row.children->binary)
                    || !matchedPhysical.insert(record->marker.ordinal).second
                    || model == row.pointCloudExModels.end()
                    || owner == row.pointCloudExModelOwners.end()
                    || !model->second || !owner->second
                    || model->second.get() != owner->second.get()
                    || model->second->handle != event.handle
                    || model->second->parentHandle != event.owner
                    || !pointCloudExSourceFieldProfileComplete(
                        *record, *model->second, row.children->version,
                        row.children->binary)
                    || !bind(*model->second, row.children->version)) {
                    failure = "DXF BLOCK POINTCLOUDEX fields are outside the bounded profile or differ from their output model";
                    return false;
                }
                ++physicalEntityCount;
            }
            if (blockCloudEvents != row.pointCloudExModels.size()) {
                failure = "DXF BLOCK POINTCLOUDEX model snapshots do not match callbacks";
                return false;
            }
            for (const Physical& record : row.children->records) {
                if (dx_block_membership::equal(record.name, "POINTCLOUDEX")
                    && matchedPhysical.count(record.marker.ordinal) != 1u) {
                    failure = "DXF BLOCK POINTCLOUDEX physical record has no unique typed callback";
                    return false;
                }
            }
        }
        if (physicalEntityCount != outputCount
            || boundHandles.size() != outputCount) {
            failure = "DXF POINTCLOUDEX callbacks and emitted entity inventory differ";
            return false;
        }
    } catch (...) {
        failure = "allocation failure while binding DXF POINTCLOUDEX source rows";
        return false;
    }
    boundCount = outputCount;
    data.pointCloudExSourceBoundEntities = outputCount;
    data.pointCloudExSourceFieldProfileComplete = true;
    data.pointCloudExSourceBindingComplete = true;
    failure = nullptr;
    return true;
}
