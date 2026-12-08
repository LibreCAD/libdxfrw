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
namespace {
bool dxfProxyGraphicsPolicyPreserved(
        const dx_data* cData, DRW::Version v,
        dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy) {
    if (proxyGraphicsPolicy
        == dx_dxfProxyGraphicsPolicy::FailIfNotPreserved) {
        std::size_t typedEntitiesWithProxyGraphics = 0;
        std::uint32_t firstProxyEntityHandle = DRW::NoHandle;
        const auto authorizedForTarget = [cData, v](const DRW_Entity& entity) {
            const DRW_ProxyGraphicsProvenance& provenance =
                entity.proxyGraphicsProvenance();
            const bool remappableMLeader = entity.eType == DRW::MLEADER
                && provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDwg
                && provenance.encoding
                       == DRW_ProxyGraphicsEncoding::DwgBitStream
                && provenance.sourceVersion == DRW::AC1021
                && provenance.sourceCodePage.empty()
                && provenance.countCode == 0
                && !provenance.resourceIndicesRemappedForDxf;
            if ((!provenance.replayAuthorized && !remappableMLeader)
                || entity.numProxyGraph <= 0
                || entity.proxyGraphics.empty()
                || entity.proxyGraphics.size()
                       != static_cast<std::size_t>(entity.numProxyGraph)
                || provenance.declaredByteCount != entity.proxyGraphics.size()
                || provenance.sourceVersion != v
                || provenance.sourceVersion < DRW::AC1014
                || provenance.sourceVersion > DRW::AC1032)
                return false;
            if (entity.eType == DRW::TABLE)
                return provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDwg
                    && provenance.encoding
                           == DRW_ProxyGraphicsEncoding::DwgBitStream
                    && provenance.sourceCodePage.empty()
                    && provenance.countCode == 0;
            if (entity.eType == DRW::INSERT
                && typeid(entity) == typeid(DRW_Insert)) {
                if (provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
                    || provenance.encoding
                           != DRW_ProxyGraphicsEncoding::DwgBitStream
                    || !provenance.sourceCodePage.empty()
                    || provenance.countCode != 0)
                    return false;
                const DRW_ProxyGraphicDecodeResult inspection =
                    DRW_ProxyGraphicDecoder::inspect(entity.proxyGraphics);
                return inspection.completed()
                    && inspection.consumedByteCount
                        == entity.proxyGraphics.size();
            }
            if (entity.eType == DRW::MLEADER)
            {
                if (cData == nullptr || v != DRW::AC1021
                    || cData->sourceFormat != dx_source_format::DWG
                    || cData->sourceVersion != DRW::AC1021
                    || !cData->dwgProxyResourceOrderCaptured
                    || cData->dwgProxyResourceOrderCaptureFailed
                    || provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
                    || provenance.encoding
                           != DRW_ProxyGraphicsEncoding::DwgBitStream
                    || !provenance.sourceCodePage.empty()
                    || provenance.countCode != 0
                    || provenance.resourceIndicesRemappedForDxf)
                    return false;
                try {
                    std::vector<std::string> targetLayerNames;
                    targetLayerNames.reserve(cData->layers.size() + 1u);
                    bool hasLayerZero = false;
                    for (const DRW_Layer& layer : cData->layers) {
                        targetLayerNames.push_back(layer.name);
                        hasLayerZero = hasLayerZero || layer.name == "0";
                    }
                    if (!hasLayerZero)
                        targetLayerNames.emplace_back("0");
                    std::string remapped;
                    std::size_t layerReferences = 0u;
                    std::size_t linetypeReferences = 0u;
                    return DRW_ProxyGraphicDecoder::remapResourceIndices(
                               entity.proxyGraphics,
                               cData->dwgProxyLayerNameOrder,
                               targetLayerNames,
                               cData->dwgProxyLinetypeNameOrder, {}, remapped,
                               layerReferences, linetypeReferences)
                        && layerReferences != 0u
                        && remapped.size()
                            <= static_cast<std::size_t>(
                                   std::numeric_limits<int>::max());
                } catch (...) {
                    return false;
                }
            }
            if (provenance.countCode
                != (v >= DRW::AC1024 ? 160 : 92))
                return false;
            switch (entity.eType) {
            case DRW::LINE:
            case DRW::POINT:
            case DRW::CIRCLE:
            case DRW::ARC:
            case DRW::ELLIPSE:
                return true;
            default:
                return false;
            }
        };
        const auto inspectBlock = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr
                    || (entity->numProxyGraph == 0
                        && entity->proxyGraphics.empty()))
                    continue;
                if (authorizedForTarget(*entity))
                    continue;
                if (typedEntitiesWithProxyGraphics == 0)
                    firstProxyEntityHandle = entity->handle;
                ++typedEntitiesWithProxyGraphics;
            }
        };
        inspectBlock(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks)
            inspectBlock(block);
        if (typedEntitiesWithProxyGraphics != 0) {
            try {
                std::cerr << "DXF export preflight failed: "
                             "typed-proxy-graphics-not-preserved"
                          << " count=" << typedEntitiesWithProxyGraphics
                          << " firstHandle=" << firstProxyEntityHandle << '\n';
            } catch (...) {
                // Reporting is advisory; it cannot authorize lossy output.
            }
            return false;
        }
    }
    return true;
}
bool dxfDataLinkOutputGraphClosed(
        const dx_data* cData, bool debug, bool requireResolvedOwners) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    std::unordered_map<std::uint32_t, std::size_t> dataLinkHandleCounts;
    bool dataLinkReactorGraphClosed = true;
    try {
        dataLinkHandleCounts.reserve(cData->dataLinks.size());
        for (const DRW_DataLink& link : cData->dataLinks)
            ++dataLinkHandleCounts[link.handle];
        for (const DRW_DataLink& link : cData->dataLinks) {
            for (const std::uint32_t reactor : link.reactorHandles) {
                const auto target = dataLinkHandleCounts.find(reactor);
                if (reactor == 0u || reactor == DRW::NoHandle
                    || target == dataLinkHandleCounts.end()
                    || target->second != 1u) {
                    dataLinkReactorGraphClosed = false;
                    break;
                }
            }
            if (!dataLinkReactorGraphClosed)
                break;
        }
    } catch (...) {
        dataLinkReactorGraphClosed = false;
    }
    if (!dataLinkReactorGraphClosed) {
        reportPreflightFailure(
            "DATALINK reactor target is not a unique emitted DATALINK");
        return false;
    }
    bool tableContentDataLinkGraphClosed = true;
    for (const DRW_TableContentObject& content : cData->tableContents) {
        if ((cData->sourceFormat == dx_source_format::DWG
             && !content.m_semanticContentComplete)
            || content.m_content.m_columns.size() > 1000u
            || content.m_content.m_rows.size() > 10000u) {
            tableContentDataLinkGraphClosed = false;
            break;
        }
        for (const DRW_TableRow& row : content.m_content.m_rows) {
            if (row.m_cells.size()
                != content.m_content.m_columns.size()) {
                tableContentDataLinkGraphClosed = false;
                break;
            }
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!cell.m_hasLinkedData)
                    continue;
                const auto target = dataLinkHandleCounts.find(
                    cell.m_dataLinkHandle);
                if (cell.m_dataLinkHandle == 0u
                    || cell.m_dataLinkHandle == DRW::NoHandle
                    || target == dataLinkHandleCounts.end()
                    || target->second != 1u) {
                    tableContentDataLinkGraphClosed = false;
                    break;
                }
            }
            if (!tableContentDataLinkGraphClosed)
                break;
        }
        if (!tableContentDataLinkGraphClosed)
            break;
    }
    if (!tableContentDataLinkGraphClosed) {
        reportPreflightFailure(
            "TABLECONTENT linked cell lacks one emitted DATALINK target or complete DWG semantics");
        return false;
    }
    if (std::any_of(cData->dataLinks.begin(), cData->dataLinks.end(),
            [](const DRW_DataLink& link) {
                // This first adapter route admits only connection metadata
                // and reactor edges closed over the emitted DATALINK set.
                // Custom targets, hard-owner, extension dictionaries and
                // XDATA remain refused until their output closure is planned.
                return link.handle == 0 || link.handle == DRW::NoHandle
                    || link.m_dataAdapter.empty()
                    || link.m_customDataCount != 0
                    || !link.m_customData.empty()
                    || link.m_hardOwnerHandle != 0
                    || (link.parentHandle != 0
                        && link.parentHandle
                            != DRW::DwgNamedObjectsDictionaryHandle)
                    || link.xDictHandle != 0
                    || !link.appData.empty() || !link.extData.empty();
            })) {
        reportPreflightFailure(
            "DATALINK profile has unresolved owner/custom-data/hard-owner/extension-dictionary/XDATA edges");
        return false;
    }
    return true;
}
}  // namespace

bool dx_iface::validateDxfOutputCaptureProfiles(
        dx_data* cData, DRW::Version v, bool debug,
        bool requireResolvedOwners) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    if (cData->rawDxfEntityCaptureFailed) {
        reportPreflightFailure(
            "opaque DXF entity capture incomplete (owner, record, group, byte, or allocation limit)");
        return false;
    }
    if (cData->rawDxfSectionCaptureFailed) {
        reportPreflightFailure(
            "opaque DXF section capture incomplete (record, group, byte, or allocation limit)");
        return false;
    }
    if (!cData->hasUnchangedAcdsRawDxfSections()) {
        reportPreflightFailure("opaque ACDSDATA source carrier changed; explicit reconstruction requires fresh data");
        return false;
    }
    if (cData->dataStorageCaptureFailed) {
        reportPreflightFailure(
            "DataStorage section callback capture incomplete or over byte/section limit");
        return false;
    }
    if (cData->plotSettingsCaptureFailed) {
        reportPreflightFailure(
            "PLOTSETTINGS callback capture incomplete or over budget");
        return false;
    }
    if (cData->sectionRecordsCaptureFailed
        || cData->rawSectionRecordsCaptureFailed) {
        reportPreflightFailure(
            "SECTIONMANAGER/SECTIONSETTINGS callback capture incomplete or over budget");
        return false;
    }
    if (cData->typedEntityCaptureFailed) {
        reportPreflightFailure(
            "typed entity/block/table callback capture incomplete or over record/byte limit");
        return false;
    }
    if (cData->actionPathObjectCaptureFailed) {
        reportPreflightFailure(
            "MotionPath/CurvePath/PointPath/ObjectPtr callback capture incomplete or over record/byte limit");
        return false;
    }
    if (!cData->motionPaths.empty() || !cData->curvePaths.empty()
        || !cData->pointPaths.empty() || !cData->objectPtrs.empty()) {
        reportPreflightFailure(
            "MotionPath/CurvePath/PointPath/ObjectPtr records are retained, but no source- and graph-qualified adapter output path is available");
        return false;
    }
    if (cData->sunStudyCaptureFailed
        || cData->sunStudyRetainedRecords != cData->sunStudies.size()
        || (cData->sourceFormat == dx_source_format::DXF
            && cData->rawSunStudies.size() != cData->sunStudies.size())) {
        reportPreflightFailure(
            "SUNSTUDY callback capture incomplete, malformed, or over record/byte limit");
        return false;
    }
    if (!cData->sunStudies.empty() && (v != cData->sourceVersion
        || !cData->hasBoundDxfSunStudyGraph())) {
        reportPreflightFailure(
            "SUNSTUDY records are retained, but no source- and graph-qualified adapter output path is available");
        return false;
    }
    if (cData->lightListCaptureFailed) {
        reportPreflightFailure(
            "LIGHTLIST callback capture incomplete, malformed, or over record/item/byte limit");
        return false;
    }
    if (!cData->lightLists.empty()) {
        reportPreflightFailure(
            "LIGHTLIST records are retained, but no source- and graph-qualified adapter output path is available");
        return false;
    }
    if (cData->geoMapImageCaptureFailed) {
        reportPreflightFailure(
            "GEOMAPIMAGE callback capture incomplete or over record/byte limit");
        return false;
    }
    if (!cData->geoMapImages.empty()) {
        reportPreflightFailure(
            "GEOMAPIMAGE records are retained, but no source- and graph-qualified adapter output path is available");
        return false;
    }
    if (cData->sourceFormat == dx_source_format::DWG
        && !cData->hasCompleteDwgDbColorAppearanceBindings()) {
        reportPreflightFailure(
            "DWG entity AcDbColor reference has no unique retained DBCOLOR appearance");
        return false;
    }
    if (cData->imageDefinitionReactorCaptureFailed) {
        reportPreflightFailure("IMAGEDEF_REACTOR capture incomplete, duplicated, or over budget");
        return false;
    }
    if (cData->rawRenderCompanionCaptureFailed
        || cData->renderSettingsCaptureFailed) {
        reportPreflightFailure(
            "RenderSettings/Background/SUN capture incomplete or over budget");
        return false;
    }
    if (cData->rawFieldCarrierCaptureFailed
        || cData->fieldCarrierTypedCaptureFailed
        || cData->fieldCarrierImport.captureFailed
        || cData->fieldCarrierImport.resourceLimitExceeded
        || cData->fieldCarrierImport.typedCaptureFailed
        || cData->fieldCarrierImport.typedResourceLimitExceeded) {
        reportPreflightFailure(
            "FIELD/FIELDLIST typed/raw carrier capture incomplete or over budget");
        return false;
    }
    if (cData->rawSortTableStyleCaptureFailed) {
        reportPreflightFailure(
            "SORTENTSTABLE/TABLESTYLE/CELLSTYLEMAP raw carrier capture incomplete or over budget");
        return false;
    }
    if (cData->sortEntsCaptureFailed) {
        reportPreflightFailure(
            "typed SORTENTSTABLE capture incomplete or over budget");
        return false;
    }
    if (cData->tableStylesCaptureFailed) {
        reportPreflightFailure(
            "typed TABLESTYLE capture incomplete or over budget");
        return false;
    }
    if (cData->cellStyleMapsCaptureFailed) {
        reportPreflightFailure(
            "typed CELLSTYLEMAP capture incomplete or over budget");
        return false;
    }
    if (cData->m_cellStyleMapDxfBaselineCaptureFailed) {
        reportPreflightFailure(
            "CELLSTYLEMAP DXF replay baseline capture incomplete or over budget");
        return false;
    }
    return true;
}

bool dx_iface::prepareDxfExportPreflight(
        dx_data* cData, DRW::Version v, bool binary, bool debug,
        bool requireResolvedOwners,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy,
        bool requireCompleteDwgRead, bool ac1027GuardStrict,
        dx_iface::DxfExportPreflightState& state) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    if (cData == nullptr) {
        m_hatchGraphStats = {};
        m_hatchGraphFailure = ExtensionGraphFailure::InvalidGraph;
        reportPreflightFailure("HATCH graph source drawing is null");
        return false;
    }
    if (cData->m_dxfWideProjectionRequired
        && (!cData->m_dxfWideProjection || !requireResolvedOwners || v!=DRW::AC1027
            || (binary!=cData->m_dxfWideProjection->normalized.source.binary
                && !cData->m_dxfWideProjection->normalized.source.crossEncodingSafe))) {
        reportPreflightFailure("wide DXF graph requires strict, same-version output and safe text for encoding changes");
        return false;
    }
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1021
        && (cData->m_dwgBlockControlCaptureFailed
            || (cData->m_dwgBlockControlPublicationSeen
                && cData->m_dwgBlockControlGeneration == cData->importGeneration
                && cData->m_dwgBlockControlPublication.m_numReactors != 0))) {
        reportPreflightFailure(
            "AC1021 BLOCK_CONTROL reactor references lack a closed DXF output route");
        return false;
    }
    if (readCompletenessPolicy != dx_dwgReadCompletenessPolicy::Legacy
        && readCompletenessPolicy
               != dx_dwgReadCompletenessPolicy::RequireComplete
        && readCompletenessPolicy
               != dx_dwgReadCompletenessPolicy::AllowPartial) {
        reportPreflightFailure("unknown DWG read completeness policy");
        return false;
    }
    // Source owner/member roles and entity references are not yet all bound.
    if (ac1027GuardStrict && cData->m_unqualifiedAc1027DwgImport) {
        reportPreflightFailure("AC1027 DWG source references are not fully qualified");
        return false;
    }
    if (requireResolvedOwners
        || readCompletenessPolicy
               == dx_dwgReadCompletenessPolicy::RequireComplete) {
        std::string ucsBaseFailure;
        if (!validateUcsBaseHeaderTargets(*cData, ucsBaseFailure)) {
            reportPreflightFailure(ucsBaseFailure);
            return false;
        }
    }
    if (requireResolvedOwners && cData->unmodeledDxfObjectSeen) {
        reportPreflightFailure(
            "unmodeled OBJECTS record has no qualified owner/remap/output route");
        return false;
    }
    if (cData->tableGeometryCaptureFailed
        || (cData->standaloneTableGeometryPresent
            && cData->tableGeometries.empty())) {
        std::cerr << "DXF export refused: standalone TABLEGEOMETRY "
                     "capture is incomplete; output would be incomplete\n";
        return false;
    }
    if (cData->tableContentCaptureFailed
        || (cData->standaloneTableContentPresent
            && cData->tableContents.empty())) {
        reportPreflightFailure(
            "TABLECONTENT callback capture incomplete or over budget");
        return false;
    }
    if (cData->standaloneObjectContextDataPresent) {
        try {
            std::cerr << "DXF export refused: standalone DWG "
                         "OBJECTCONTEXTDATA has no qualified replay path; "
                         "output would be incomplete\n";
        } catch (...) {
            // Diagnostics cannot authorize publication of incomplete output.
        }
        return false;
    }
    if (cData->dataLinkCaptureFailed) {
        reportPreflightFailure(
            "DATALINK callback capture incomplete or over budget");
        return false;
    }
    if (cData->pointCloudObjectCaptureFailed) {
        reportPreflightFailure(
            "point-cloud definition/object capture incomplete or over budget");
        return false;
    }
    if (cData->groupCaptureFailed || cData->groupNameResolutionFailed) {
        reportPreflightFailure(
            "GROUP callback capture or ACAD_GROUP name resolution incomplete");
        return false;
    }
    if (!validateNamedObjectRootForExport(*cData, "ACAD_GROUP")) {
        reportPreflightFailure(
            "ACAD_GROUP root is duplicated, aliased, or not a unique NOD-owned DICTIONARY");
        return false;
    }
    if (!validateNamedObjectRootForExport(*cData, "ACAD_MLEADERSTYLE")) {
        reportPreflightFailure(
            "ACAD_MLEADERSTYLE root is duplicated, aliased, or not a unique NOD-owned DICTIONARY");
        return false;
    }
    if (!validateNamedObjectRootForExport(*cData, "ACAD_SCALELIST")) {
        reportPreflightFailure(
            "ACAD_SCALELIST root is duplicated, aliased, or not a unique NOD-owned DICTIONARY");
        return false;
    }
    if (!validateNamedObjectRootForExport(*cData, "ACAD_MLINESTYLE")) {
        reportPreflightFailure(
            "ACAD_MLINESTYLE root is duplicated, aliased, or not a unique NOD-owned DICTIONARY");
        return false;
    }
    // AC1012 has no serialized dictionary cloning field. Keep this selected
    // semantic profile guarded even if opaque callback output is later
    // qualified; that cannot establish AutoCAD's duplicate-merge default.
    if (requireCompleteDwgRead
        && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1012
        && cData->hasNamedObjectDictionary) {
        const DRW_Dictionary::Entry* mlineStyleRoot = nullptr;
        for (const auto& entry : cData->namedObjectDictionary.m_entries) {
            if (entry.m_name != "ACAD_MLINESTYLE")
                continue;
            if (mlineStyleRoot != nullptr) {
                mlineStyleRoot = nullptr;
                break;
            }
            mlineStyleRoot = &entry;
        }
        if (mlineStyleRoot != nullptr && mlineStyleRoot->m_handle != 0u) {
            const auto dictionary = std::find_if(
                cData->dictionaries.begin(), cData->dictionaries.end(),
                [mlineStyleRoot](const DRW_Dictionary& candidate) {
                    return candidate.handle == mlineStyleRoot->m_handle;
                });
            const bool uniqueDictionary = dictionary != cData->dictionaries.end()
                && std::count_if(cData->dictionaries.begin(),
                    cData->dictionaries.end(), [mlineStyleRoot](
                        const DRW_Dictionary& candidate) {
                            return candidate.handle == mlineStyleRoot->m_handle;
                        }) == 1;
            const bool containsMlineStyle = uniqueDictionary
                && std::any_of(cData->mLineStyles.begin(),
                    cData->mLineStyles.end(), [&dictionary, &mlineStyleRoot](
                        const DRW_MLineStyle& style) {
                            return style.handle != 0u
                                && style.parentHandle == mlineStyleRoot->m_handle
                                && std::any_of(dictionary->m_entries.begin(),
                                    dictionary->m_entries.end(), [&style](
                                        const DRW_Dictionary::Entry& entry) {
                                            // A producer may spell the dictionary key and
                                            // style name differently. Their handle/owner
                                            // relationship is enough to retain this guard;
                                            // it does not establish name equivalence.
                                            return entry.m_handle == style.handle;
                                        });
                        });
            if (containsMlineStyle) {
                reportPreflightFailure(
                    "AC1012 ACAD_MLINESTYLE dictionary duplicate-merge semantics lack native qualification");
                return false;
            }
        }
    }
    if (!hasUnchangedRasterDwgSources()) {
        const bool ownerBackReference = std::any_of(
            cData->m_rasterDwgSources.begin(), cData->m_rasterDwgSources.end(),
            [](const auto& item) {
                return item.second.wireObserved
                    && item.second.wire.status
                        == dx_raster_wire::Status::KnownSoftPointerOwnerBackReference;
            });
        reportPreflightFailure(ownerBackReference
            ? "DWG IMAGEDEF owner back-reference output behavior is not qualified"
            : "DWG IMAGEDEF/reactor source capture or immutable payload correlation failed");
        return false;
    }
    if (cData->hasStandardDwgObjectCaptureFailure()) {
        reportPreflightFailure(
            "standard DWG object source capture incomplete, ambiguous, or over budget");
        return false;
    }
    if (cData->hasStandardDwgObjectPayloadFailure()) {
        reportPreflightFailure(
            "standard DWG object raw/typed payload correlation failed");
        return false;
    }
    if (!r13DictionaryOwnershipMarkersSafe(*cData)) {
        reportPreflightFailure(
            "AC1012 dictionary ownership marker output behavior is not qualified");
        return false;
    }
    if (!hasUnchangedStandardDwgObjectSources()) {
        reportPreflightFailure(
            "standard DWG object source model changed, disappeared, or became ambiguous");
        return false;
    }
    if (cData->xRecordCaptureFailed) {
        reportPreflightFailure(
            "XRECORD callback capture incomplete or over budget");
        return false;
    }
    if (cData->materialCaptureFailed) {
        reportPreflightFailure(
            "MATERIAL typed callback capture incomplete or over budget");
        return false;
    }
    if (cData->backgroundSunTypedCaptureFailed) {
        reportPreflightFailure(
            "BACKGROUND/SUN typed callback capture incomplete or over budget");
        return false;
    }
    if (cData->dictionaryCaptureFailed) {
        reportPreflightFailure(
            "DICTIONARY typed callback capture incomplete or over budget");
        return false;
    }
    if (cData->dxfClassCaptureFailed) {
        reportPreflightFailure(
            "CLASSES typed callback capture incomplete or over budget");
        return false;
    }
    if (cData->basicTableCaptureFailed) {
        reportPreflightFailure(
            "APPID/BLOCK_RECORD/DIMSTYLE/LAYER/LTYPE/LAYOUT/VIEW/UCS/VPORT/STYLE typed callback capture incomplete or over budget");
        return false;
    }
    if (cData->dictionaryDefaultTypedCaptureFailed) {
        reportPreflightFailure(
            "DICTIONARYWDFLT/PLACEHOLDER typed capture incomplete or over budget");
        return false;
    }
    if (cData->mLineStyleCaptureFailed
        || cData->namedResourceTypedCaptureFailed
        || cData->namedResourceTypedResourceLimitExceeded
        || cData->rawNamedResourceCaptureFailed) {
        reportPreflightFailure(
            "named-resource typed/raw capture incomplete or over budget");
        return false;
    }
    if (cData->modelDocViewStyleTypedCaptureFailed
        || cData->modelDocViewStyleTypedResourceLimitExceeded) {
        reportPreflightFailure(
            "ModelDocViewStyle typed capture incomplete or over budget");
        return false;
    }
    dx_spatialFilterImportReceipt& spatialFilterReceipt =
        cData->spatialFilterImport;
    state.hasAdmittedSpatialFilters = false;
    if (!cData->spatialFilters.empty()
        || !cData->rawSpatialFilterObjects.empty()
        || spatialFilterReceipt.typedCallbacks != 0u
        || spatialFilterReceipt.rawCallbacks != 0u
        || spatialFilterReceipt.resourceLimitExceeded
        || spatialFilterReceipt.captureFailed) {
        std::string graphFailure;
        spatialFilterReceipt.ownerGraphComplete =
            validateSpatialFilterOwnerGraph(
                *cData, v, graphFailure, state.spatialFilterDictionaryHandles,
                state.spatialFilterXRecordHandles, state.spatialFilterHandles);
        if (!spatialFilterReceipt.ownerGraphComplete) {
            spatialFilterReceipt.ownerGraphFailure = graphFailure;
            try {
                std::cerr << "DXF export refused: "
                          << spatialFilterReceipt.ownerGraphFailure
                          << " generation=" << spatialFilterReceipt.generation
                          << " typed=" << spatialFilterReceipt.typedCallbacks
                          << " raw=" << spatialFilterReceipt.rawCallbacks << '\n';
            } catch (...) {
                // Diagnostic allocation cannot change the fail-closed result.
            }
            return false;
        }
        spatialFilterReceipt.ownerGraphFailure.clear();
        state.hasAdmittedSpatialFilters = true;
    }
    m_requireCompleteDwgOutputQualification = requireCompleteDwgRead
        && cData->sourceFormat == dx_source_format::DWG;
    if (requireResolvedOwners
        && cData->sourceFormat == dx_source_format::DXF) {
        if (!prepareDxfDynamicBlockReplaySources(
                v, debug || requireResolvedOwners)
            || !prepareDxfAssociativeReplaySources(
                v, debug || requireResolvedOwners)) {
            reportPreflightFailure(
                "same-version DXF dynamic/associative raw replay profile");
            return false;
        }
        const dx_associativeDxfImportReceipt& receipt =
            cData->associativeDxfImport;
        const std::size_t observed = std::max(
            receipt.typedCallbacks, receipt.rawCallbacks);
        const std::size_t storedTyped = cData->associativeObjects.size();
        const std::size_t storedRaw = cData->rawAssociativeObjects.size();
        if (observed != 0u || receipt.resourceLimitExceeded
            || receipt.captureFailed || storedTyped != 0u || storedRaw != 0u) {
            const bool receiptMatchesImport =
                receipt.generation == cData->importGeneration
                && receipt.sourceFormat == dx_source_format::DXF
                && receipt.sourceVersion == cData->sourceVersion
                && receipt.successful && receipt.captureComplete
                && receipt.typedRange.begin == 0u
                && receipt.typedRange.end == storedTyped
                && receipt.rawRange.begin == 0u
                && receipt.rawRange.end == storedRaw
                && storedTyped == observed && storedRaw == observed;
            if (!receiptMatchesImport
                || receipt.retainedRecords < observed
                || m_dxfAssociativeReplayPreparedRecords < observed
                || receipt.resourceLimitExceeded || receipt.captureFailed) {
                try {
                    std::cerr
                        << "DXF export preflight failed: "
                           "associative-dxf-records-not-admitted"
                        << " generation=" << receipt.generation
                        << " typed=" << receipt.typedCallbacks
                        << " raw=" << receipt.rawCallbacks
                        << " typedStored=" << storedTyped
                        << " rawStored=" << storedRaw
                        << " groups=" << receipt.rawGroupCount
                        << " handleCodeGroups="
                        << receipt.unclassifiedHandleCodeGroups
                        << " handleCodeScanComplete="
                        << (receipt.handleCodeScanComplete ? 1 : 0)
                        << " rootedOwnerChains=" << receipt.rootedOwnerChains
                        << " ownerChainScanComplete="
                        << (receipt.ownerChainScanComplete ? 1 : 0)
                        << " bytes=" << receipt.retainedBytes
                        << " retained=" << receipt.retainedRecords
                        << " qualified=" << receipt.qualifiedRecords
                        << " captureComplete="
                        << (receipt.captureComplete ? 1 : 0)
                        << " limitExceeded="
                        << (receipt.resourceLimitExceeded ? 1 : 0)
                        << '\n';
                } catch (...) {
                    // Reporting cannot authorize lossy publication.
                }
                return false;
            }
        }
    }
    if (requireCompleteDwgRead
        && cData->sourceFormat == dx_source_format::DWG) {
        const dx_associativeDwgImportReceipt& receipt =
            cData->associativeDwgImport;
        const std::size_t stored = cData->dwgAssociativeObjects.size();
        if (receipt.typedCallbacks != 0u || stored != 0u
            || receipt.resourceLimitExceeded || receipt.captureFailed
            || cData->dwgAssociativeCaptureFailed) {
            const bool receiptMatchesImport =
                receipt.generation == cData->importGeneration
                && receipt.sourceVersion == cData->sourceVersion
                && receipt.successful && receipt.captureComplete
                && receipt.typedRange.begin == 0u
                && receipt.typedRange.begin <= receipt.typedRange.end
                && receipt.typedRange.end == stored
                && stored - receipt.typedRange.begin
                    == receipt.typedCallbacks;
            if (!receiptMatchesImport || receipt.resourceLimitExceeded
                || receipt.captureFailed
                || cData->dwgAssociativeCaptureFailed) {
            try {
                std::cerr
                    << "DXF export preflight failed: "
                       "dwg-associative-capture-not-admitted"
                    << " generation=" << receipt.generation
                    << " callbacks=" << receipt.typedCallbacks
                    << " stored=" << stored
                    << " receiptMatches=" << (receiptMatchesImport ? 1 : 0)
                    << " captureComplete="
                    << (receipt.captureComplete ? 1 : 0)
                    << " graphAuditAttempted="
                    << (receipt.graphAuditAttempted ? 1 : 0)
                    << " bodies=" << receipt.dimensionDependencyBodies
                    << " bodyDependencyEdges="
                    << receipt.bodyDependencyEdges
                    << " dependencyGroupEdges="
                    << receipt.dependencyGroupEdges
                    << " groupNetworkEdges="
                    << receipt.groupNetworkEdges
                    << " constraintGroupRecords="
                    << receipt.constraintGroupRecords
                    << " constraintGroupActionListsParsed="
                    << receipt.constraintGroupActionListsParsed
                    << " constraintGroupActionReferences="
                    << receipt.constraintGroupActionReferences
                    << " constraintGroupActionTargetsVerified="
                    << receipt.constraintGroupActionTargetsVerified
                    << " constraintGroupActionLimitExceeded="
                    << (receipt.constraintGroupActionLimitExceeded ? 1 : 0)
                    << " constraintGroupActionClosureComplete="
                    << (receipt.constraintGroupActionClosureComplete ? 1 : 0)
                    << " constraintGroupNodeRecords="
                    << receipt.constraintGroupNodeRecords
                    << " constraintGroupNodeConnectionReferences="
                    << receipt.constraintGroupNodeConnectionReferences
                    << " constraintGroupNodeConnectionTargetsVerified="
                    << receipt
                           .constraintGroupNodeConnectionTargetsVerified
                    << " constraintGroupNodeUndirectedEdgesVerified="
                    << receipt
                           .constraintGroupNodeUndirectedEdgesVerified
                    << " constraintGroupRigidSetMemberReferences="
                    << receipt.constraintGroupRigidSetMemberReferences
                    << " constraintGroupRigidSetMembersVerified="
                    << receipt.constraintGroupRigidSetMembersVerified
                    << " constraintGroupRigidSetOwnershipEdgesVerified="
                    << receipt
                           .constraintGroupRigidSetOwnershipEdgesVerified
                    << " constraintGroupNodeLimitExceeded="
                    << (receipt.constraintGroupNodeLimitExceeded ? 1 : 0)
                    << " constraintGroupNodeGraphClosureComplete="
                    << (receipt.constraintGroupNodeGraphClosureComplete ? 1 : 0)
                    << " constraintGroupGeometryDependencyReferences="
                    << receipt.constraintGroupGeometryDependencyReferences
                    << " constraintGroupGeometryDependencyTargetsVerified="
                    << receipt.constraintGroupGeometryDependencyTargetsVerified
                    << " constraintGroupGeometryDependencyActionEdgesVerified="
                    << receipt
                           .constraintGroupGeometryDependencyActionEdgesVerified
                    << " constraintGroupDependentOnObjectReferences="
                    << receipt.constraintGroupDependentOnObjectReferences
                    << " constraintGroupDependentOnObjectTargetsVerified="
                    << receipt.constraintGroupDependentOnObjectTargetsVerified
                    << " constraintGroupDependentOnObjectOwnerRoutesVerified="
                    << receipt
                           .constraintGroupDependentOnObjectOwnerRoutesVerified
                    << " constraintGroupDependentOnObjectReactorBacklinksVerified="
                    << receipt
                           .constraintGroupDependentOnObjectReactorBacklinksVerified
                    << " constraintGroupReadDependencyReferences="
                    << receipt.constraintGroupReadDependencyReferences
                    << " constraintGroupNodeHandleReferences="
                    << receipt.constraintGroupNodeHandleReferences
                    << " constraintGroupDependencyLinkReferences="
                    << receipt.constraintGroupDependencyLinkReferences
                    << " constraintGroupDependencyLinkTargetsVerified="
                    << receipt.constraintGroupDependencyLinkTargetsVerified
                    << " constraintGroupDependencyLinkActionEdgesVerified="
                    << receipt
                           .constraintGroupDependencyLinkActionEdgesVerified
                    << " constraintGroupDependencyLinkReciprocalEdgesVerified="
                    << receipt
                           .constraintGroupDependencyLinkReciprocalEdgesVerified
                    << " constraintGroupDependencyLinkEntityTargetsVerified="
                    << receipt
                           .constraintGroupDependencyLinkEntityTargetsVerified
                    << " constraintGroupDependencyLinkEntityOwnerRoutesVerified="
                    << receipt
                           .constraintGroupDependencyLinkEntityOwnerRoutesVerified
                    << " constraintGroupDependencyLinkEntityReactorBacklinksVerified="
                    << receipt
                           .constraintGroupDependencyLinkEntityReactorBacklinksVerified
                    << " constraintGroupNestedReadOwnerEdgesVerified="
                    << receipt.constraintGroupNestedReadOwnerEdgesVerified
                    << " constraintGroupGeometryDependencyLimitExceeded="
                    << (receipt.constraintGroupGeometryDependencyLimitExceeded
                            ? 1 : 0)
                    << " constraintGroupGeometryDependencyClosureComplete="
                    << (receipt.constraintGroupGeometryDependencyClosureComplete
                            ? 1 : 0)
                    << " associativeNetworkRecords="
                    << receipt.associativeNetworkRecords
                    << " associativeNetworkActionListsParsed="
                    << receipt.associativeNetworkActionListsParsed
                    << " associativeNetworkActionReferences="
                    << receipt.associativeNetworkActionReferences
                    << " associativeNetworkActionTargetsVerified="
                    << receipt.associativeNetworkActionTargetsVerified
                    << " associativeNetworkParentEdgesVerified="
                    << receipt.associativeNetworkParentEdgesVerified
                    << " associativeNetworkRootRecords="
                    << receipt.associativeNetworkRootRecords
                    << " associativeNetworkDictionaryEntryReferences="
                    << receipt.associativeNetworkDictionaryEntryReferences
                    << " associativeNetworkDictionaryEntriesVerified="
                    << receipt.associativeNetworkDictionaryEntriesVerified
                    << " associativeNetworkDictionaryOwnerChainReferences="
                    << receipt
                           .associativeNetworkDictionaryOwnerChainReferences
                    << " associativeNetworkDictionaryOwnerEdgesVerified="
                    << receipt
                           .associativeNetworkDictionaryOwnerEdgesVerified
                    << " associativeNetworkDictionaryNodAnchorsVerified="
                    << receipt
                           .associativeNetworkDictionaryNodAnchorsVerified
                    << " associativeNetworkDictionaryBlockRecordAnchorsVerified="
                    << receipt
                           .associativeNetworkDictionaryBlockRecordAnchorsVerified
                    << " associativeNetworkActionLimitExceeded="
                    << (receipt.associativeNetworkActionLimitExceeded ? 1 : 0)
                    << " associativeNetworkDictionaryOwnerChainLimitExceeded="
                    << (receipt
                            .associativeNetworkDictionaryOwnerChainLimitExceeded
                            ? 1 : 0)
                    << " associativeNetworkActionClosureComplete="
                    << (receipt.associativeNetworkActionClosureComplete ? 1 : 0)
                    << " associativeNetworkDictionaryEntryClosureComplete="
                    << (receipt.associativeNetworkDictionaryEntryClosureComplete
                            ? 1 : 0)
                    << " associativeNetworkDictionaryOwnerChainsComplete="
                    << (receipt
                            .associativeNetworkDictionaryOwnerChainsComplete
                            ? 1 : 0)
                    << " associativeNetworkParentChainsComplete="
                    << (receipt.associativeNetworkParentChainsComplete ? 1 : 0)
                    << " associativeActionRecords="
                    << receipt.associativeActionRecords
                    << " associativeActionBodyReferences="
                    << receipt.associativeActionBodyReferences
                    << " associativeActionDependencyReferences="
                    << receipt.associativeActionDependencyReferences
                    << " associativeActionOwnedParamReferences="
                    << receipt.associativeActionOwnedParamReferences
                    << " associativeActionReferenceLimitExceeded="
                    << (receipt.associativeActionReferenceLimitExceeded
                            ? 1 : 0)
                    << " associativeActionEmptyReferenceProfileComplete="
                    << (receipt.associativeActionEmptyReferenceProfileComplete
                            ? 1 : 0)
                    << " associativeValueDependencyRecords="
                    << receipt.associativeValueDependencyRecords
                    << " associativeValueDependencyReferences="
                    << receipt.associativeValueDependencyReferences
                    << " associativeValueDependencyTargetsVerified="
                    << receipt.associativeValueDependencyTargetsVerified
                    << " associativeValueDependencyOwnerRoutesVerified="
                    << receipt.associativeValueDependencyOwnerRoutesVerified
                    << " associativeValueDependencyGroupActionEdgesVerified="
                    << receipt.associativeValueDependencyGroupActionEdgesVerified
                    << " associativeValueDependencyVariableOwnerEdgesVerified="
                    << receipt.associativeValueDependencyVariableOwnerEdgesVerified
                    << " associativeValueDependencyNetworkEdgesVerified="
                    << receipt.associativeValueDependencyNetworkEdgesVerified
                    << " associativeValueDependencyReactorBacklinksVerified="
                    << receipt.associativeValueDependencyReactorBacklinksVerified
                    << " associativeValueDependencyLinkReferences="
                    << receipt.associativeValueDependencyLinkReferences
                    << " associativeValueDependencyLinkTargetsVerified="
                    << receipt.associativeValueDependencyLinkTargetsVerified
                    << " associativeValueDependencyLinkReciprocalEdgesVerified="
                    << receipt.associativeValueDependencyLinkReciprocalEdgesVerified
                    << " associativeValueDependencyLinkSourceEdgesVerified="
                    << receipt.associativeValueDependencyLinkSourceEdgesVerified
                    << " associativeValueDependencyLinkNetworkEdgesVerified="
                    << receipt.associativeValueDependencyLinkNetworkEdgesVerified
                    << " associativeValueDependencyLimitExceeded="
                    << (receipt.associativeValueDependencyLimitExceeded
                            ? 1 : 0)
                    << " associativeValueDependencyClosureComplete="
                    << (receipt.associativeValueDependencyClosureComplete
                            ? 1 : 0)
                    << " associativeDependencyRecords="
                    << receipt.associativeDependencyRecords
                    << " associativeDependencyTargetReferences="
                    << receipt.associativeDependencyTargetReferences
                    << " associativeDependencyDimensionTargetsVerified="
                    << receipt.associativeDependencyDimensionTargetsVerified
                    << " associativeDependencyBlockParameterTargetsVerified="
                    << receipt.associativeDependencyBlockParameterTargetsVerified
                    << " associativeDependencyTargetOwnerRoutesVerified="
                    << receipt.associativeDependencyTargetOwnerRoutesVerified
                    << " associativeDependencyOwnerGroupRoutesVerified="
                    << receipt.associativeDependencyOwnerGroupRoutesVerified
                    << " associativeDependencyNetworkEdgesVerified="
                    << receipt.associativeDependencyNetworkEdgesVerified
                    << " associativeDependencyBodyReferences="
                    << receipt.associativeDependencyBodyReferences
                    << " associativeDependencyDimensionBodiesVerified="
                    << receipt.associativeDependencyDimensionBodiesVerified
                    << " associativeDependencyBlockParameterBodiesVerified="
                    << receipt.associativeDependencyBlockParameterBodiesVerified
                    << " associativeDependencyBodyOwnerEdgesVerified="
                    << receipt.associativeDependencyBodyOwnerEdgesVerified
                    << " associativeDependencyReactorBacklinksVerified="
                    << receipt.associativeDependencyReactorBacklinksVerified
                    << " associativeDependencyLinkReferences="
                    << receipt.associativeDependencyLinkReferences
                    << " associativeDependencyLinkTargetsVerified="
                    << receipt.associativeDependencyLinkTargetsVerified
                    << " associativeDependencyLinkReciprocalEdgesVerified="
                    << receipt.associativeDependencyLinkReciprocalEdgesVerified
                    << " associativeDependencyLinkTargetEdgesVerified="
                    << receipt.associativeDependencyLinkTargetEdgesVerified
                    << " associativeDependencyLinkOwnerRoutesVerified="
                    << receipt.associativeDependencyLinkOwnerRoutesVerified
                    << " associativeDependencyLimitExceeded="
                    << (receipt.associativeDependencyLimitExceeded ? 1 : 0)
                    << " associativeDependencyClosureComplete="
                    << (receipt.associativeDependencyClosureComplete ? 1 : 0)
                    << " selectedGraphEdgesComplete="
                    << (receipt.selectedGraphEdgesComplete ? 1 : 0)
                    << " limitExceeded="
                    << (receipt.resourceLimitExceeded ? 1 : 0) << '\n';
            } catch (...) {
                // Reporting cannot authorize lossy publication.
            }
            return false;
            }
        }
    }
    const bool hasNamedResourceRecords =
        !cData->scales.empty() || !cData->dictionaryVars.empty()
        || !cData->mLineStyles.empty() || !cData->mLeaderStyles.empty()
        || !cData->rawNamedResourceObjects.empty();
    if (hasNamedResourceRecords
        && !cData->hasSingleSuccessfulNamedResourceImport()) {
        m_extensionGraphStats = {};
        m_extensionGraphFailure = ExtensionGraphFailure::InvalidGraph;
        m_extensionGraphFailureDetail =
            "named-resource output requires one successful, source-matched import generation";
        reportPreflightFailure("named-resource source generation");
        return false;
    }
    state.hasModelDocViewStyleRecords =
        !cData->detailViewStyles.empty()
        || !cData->sectionViewStyles.empty()
        || !cData->rawDetailViewStyles.empty()
        || !cData->rawSectionViewStyles.empty();
    if (state.hasModelDocViewStyleRecords) {
        if (!cData->hasSingleSuccessfulModelDocViewStyleImport()) {
            reportPreflightFailure("ModelDocViewStyle source generation");
            return false;
        }
        if (!cData->hasClosedModelDocViewStyleResourceReferences()) {
            reportPreflightFailure(
                "ModelDocViewStyle resource-reference closure");
            return false;
        }
        if (cData->sourceFormat == dx_source_format::DXF
            && cData->sourceVersion != v) {
            reportPreflightFailure(
                "ModelDocViewStyle raw replay requires the exact DXF source version");
            return false;
        }
        if (cData->sourceFormat == dx_source_format::DWG
            && cData->sourceVersion != v) {
            reportPreflightFailure(
                "typed DWG ModelDocViewStyle serialization requires the exact DWG source version");
            return false;
        }
        if (cData->sourceFormat != dx_source_format::DXF
            && cData->sourceFormat != dx_source_format::DWG) {
            reportPreflightFailure(
                "ModelDocViewStyle output requires a qualified DXF or DWG source");
            return false;
        }
        if (!cData->hasNamedObjectDictionary
            || cData->namedObjectDictionary.handle == 0
            || cData->namedObjectDictionary.handle == DRW::NoHandle) {
            reportPreflightFailure(
                "ModelDocViewStyle replay requires the position-identified NOD");
            return false;
        }

        const auto hasClosedArrowBlock = [cData](std::uint32_t handle) {
            if (handle == 0)
                return true;
            const DRW_Block_Record* target = nullptr;
            std::size_t targetCount = 0;
            for (const DRW_Block_Record& record : cData->blockRecords) {
                if (record.handle != handle)
                    continue;
                target = &record;
                ++targetCount;
            }
            if (targetCount != 1u || target == nullptr
                || target->name.empty())
                return false;
            const dx_ifaceBlock* body = nullptr;
            std::size_t bodyCount = 0;
            for (const dx_ifaceBlock* candidate : cData->blocks) {
                if (candidate == nullptr
                    || candidate->parentHandle != handle
                    || layoutSymbolKey(candidate->name)
                        != layoutSymbolKey(target->name))
                    continue;
                body = candidate;
                ++bodyCount;
            }
            return bodyCount == 1u && body != nullptr
                && body->hasEndBlockData
                && body->endBlockData.parentHandle == handle;
        };
        for (const DRW_DetailViewStyle& style : cData->detailViewStyles) {
            if (!hasClosedArrowBlock(style.m_arrowSymbolHandle)) {
                reportPreflightFailure(
                    "DETAILVIEWSTYLE arrow BLOCK_RECORD/body closure");
                return false;
            }
        }
        for (const DRW_SectionViewStyle& style : cData->sectionViewStyles) {
            if (!hasClosedArrowBlock(style.m_arrowStartSymbolHandle)
                || !hasClosedArrowBlock(style.m_arrowEndSymbolHandle)) {
                reportPreflightFailure(
                    "SECTIONVIEWSTYLE arrow BLOCK_RECORD/body closure");
                return false;
            }
        }
    }
    if (cData->sourceFormat == dx_source_format::DWG
        && readCompletenessPolicy
               == dx_dwgReadCompletenessPolicy::AllowPartial
        && !dwgReadOutcomeAllowsBoundedPartialExport(*cData)) {
        reportPreflightFailure(
            "partial DWG output requires a successful read and finalized, bounded frame dispositions");
        return false;
    }
    if (requireCompleteDwgRead
        && cData->sourceFormat == dx_source_format::DWG
        && !strictDwgReadOutcomeIsComplete(*cData, v)) {
        reportPreflightFailure(
            "strict-complete conversion requires successful, complete DWG read disposition");
        return false;
    }
    return true;
}

bool dx_iface::validateDxfExportCoreGraphPreflight(
        dx_data* cData, DRW::Version v, bool debug,
        bool requireResolvedOwners,
        dx_iface::DxfExportPreflightState& state) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    state.hasFieldCarriers = !cData->fields.empty()
        || !cData->fieldLists.empty() || !cData->rawFields.empty()
        || !cData->rawFieldLists.empty();
    const bool hasTableFieldReferences = std::any_of(
        cData->tables.begin(), cData->tables.end(),
        [](const DRW_Table& table) {
            return !table.m_content.m_fieldHandles.empty();
        });
    const bool hasTableContentFieldReferences = std::any_of(
        cData->tableContents.begin(), cData->tableContents.end(),
        [](const DRW_TableContentObject& table) {
            for (const DRW_TableRow& row : table.m_content.m_rows)
                for (const DRW_TableCell& cell : row.m_cells)
                    for (const DRW_TableCellContent& content : cell.m_contents)
                        if (content.m_type == 2)
                            return true;
            return false;
        });
    if (state.hasFieldCarriers || hasTableFieldReferences
        || hasTableContentFieldReferences) {
        if (!hasTableContentFieldOutputProfile(*cData, v)) {
            if (cData->sourceFormat == dx_source_format::DXF) {
                if (!cData->hasSingleSuccessfulFieldCarrierImport()) {
                    reportPreflightFailure(
                        "FIELD/FIELDLIST typed/raw identity-owner pairing");
                    return false;
                }
                if (state.hasFieldCarriers
                    && !cData->hasCompleteAutoCadFieldGraph()) {
                    reportPreflightFailure(
                        "AutoCAD FIELDLIST/entity/TABLE/child graph closure");
                    return false;
                }
            }
            if (cData->sourceFormat == dx_source_format::DXF
                && !state.hasFieldCarriers) {
                reportPreflightFailure(
                    "TABLE group-344 references have no FIELD/FIELDLIST carriers");
                return false;
            }
            reportPreflightFailure(
                "FIELD/FIELDLIST carriers have no qualified DXF serializer");
            return false;
        }
    }
    if (!prepareTableFallbackGraph(*cData, v)) {
        reportPreflightFailure(
            "ACAD_TABLE typed snapshot/fallback ownership graph");
        return false;
    }
    if (!validateHatchBoundaryGraph(*cData)) {
        reportPreflightFailure("HATCH boundary identity/owner graph validation");
        return false;
    }
    if (cData->sourceFormat == dx_source_format::DWG
        && dx_legacy_dwg_wire::supported(cData->sourceVersion)
        && !cData->layouts.empty() && !hasBoundLegacyLayoutSources()) {
        reportPreflightFailure("R13/R14 DWG LAYOUT source graph is unbound or changed");
        return false;
    }
    std::string layoutGraphFailure;
    if (!validateOutputLayoutGraph(v, layoutGraphFailure)) {
        reportPreflightFailure(layoutGraphFailure);
        return false;
    }
    std::string viewportProjectionFailure;
    if (!prepareDwgViewportProjection(viewportProjectionFailure)) {
        reportPreflightFailure(viewportProjectionFailure);
        return false;
    }
    if (!validateSortEntsGraph(*cData, debug || requireResolvedOwners)) {
        reportPreflightFailure("SORTENTSTABLE ownership/target graph validation");
        return false;
    }
    if (!cData->sortEntsTables.empty() && v < DRW::AC1014) {
        reportPreflightFailure("SORTENTSTABLE requires an R14+ DXF target");
        return false;
    }
    if (v < DRW::AC1015
        && (!cData->layouts.empty()
            || std::any_of(cData->blockRecords.begin(),
                           cData->blockRecords.end(),
                           [](const DRW_Block_Record& record) {
                               return record.layoutHandle != 0;
                           }))) {
        reportPreflightFailure(
            "LAYOUT graph cannot be represented by a pre-R2000 DXF target");
        return false;
    }
    if (cData->proxyObjectCaptureFailed
        || cData->acshHistoryCaptureFailed
        || cData->acdsHistoryDwgFrameCaptureFailed
        || cData->evaluationGraphCaptureFailed
        || cData->dynamicBlockCaptureFailed
        || cData->blockRepresentationDataCaptureFailed) {
        reportPreflightFailure(
            "typed named-object callback capture exceeded its bounded retention budget");
        return false;
    }
    if (cData->sourceFormat == dx_source_format::DXF
        && (!prepareDxfDynamicBlockReplaySources(
                v, debug || requireResolvedOwners)
            || !prepareDxfAssociativeReplaySources(
                v, debug || requireResolvedOwners))) {
        reportPreflightFailure(
            "same-version DXF dynamic/associative raw replay profile");
        return false;
    }
    if (!hasClosedDynamicBlockOutputProfile(
            *cData, debug || requireResolvedOwners)) {
        reportPreflightFailure(
            "dynamic-block objects are outside the closed output profiles");
        return false;
    }
    return true;
}

bool dx_iface::prepareDxfExportOutputRootProfile(
        dx_data* cData, DRW::Version v, bool debug,
        bool requireResolvedOwners,
        dx_iface::DxfExportPreflightState& state) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    const auto hasVisualStyleEdges = [this, cData]() {
        bool full=false;if(!visitDxfFullStyles(*cData,[&](DxfCommonReferenceSource&&){full=true;return true;})||full)return true;
        if (hasDxfHeaderVisualStyleReference(cData->headerC))
            return true;
        for (const DRW_Vport& vport : cData->VPorts) {
            if (vport.visualStyleHandle != 0)
                return true;
        }
        for (const DRW_View& view : cData->views) {
            if (view.m_visualStyleHandle != 0)
                return true;
        }
        for (const DRW_Layout& layout : cData->layouts) {
            if (layout.shadePlotMode == 4
                && layout.shadePlotHandle.ref != 0)
                return true;
        }
        const auto hasViewportEdge = [](const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport != nullptr
                    && (viewport->visualStyleHandle != 0
                        || (viewport->shadePlotMode == 4
                            && viewport->shadePlotHandle != 0)))
                    return true;
            }
            return false;
        };
        if (cData->mBlock != nullptr
            && hasViewportEdge(cData->mBlock->ent))
            return true;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr && hasViewportEdge(block->ent))
                return true;
        }
        return false;
    };
    const bool hasVisualStyleData = !cData->visualStyles.empty()
        || !cData->rawVisualStyleObjects.empty();
    if (cData->rawVisualStyleCaptureFailed
        || cData->visualStyleTypedCaptureFailed
        || cData->visualStyleImport.captureFailed
        || cData->visualStyleImport.resourceLimitExceeded
        || cData->visualStyleImport.typedCaptureFailed
        || cData->visualStyleImport.typedResourceLimitExceeded) {
        reportPreflightFailure(
            "VISUALSTYLE raw carrier capture incomplete or over budget");
        return false;
    }
    state.validateVisualStyles = hasVisualStyleData
        || hasVisualStyleEdges();
    const auto hasMLineEntities = [](const std::list<DRW_Entity*>& entities) {
        return std::any_of(entities.begin(), entities.end(),
            [](const DRW_Entity* entity) {
                return entity != nullptr && entity->eType == DRW::MLINE;
            });
    };
    bool hasMLineEntity = cData->mBlock != nullptr
        && hasMLineEntities(cData->mBlock->ent);
    for (const dx_ifaceBlock* block : cData->blocks)
        hasMLineEntity = hasMLineEntity
            || (block != nullptr && hasMLineEntities(block->ent));
    state.hasMLineEntity = hasMLineEntity;
    state.validateMLineStyles = !cData->mLineStyles.empty()
        || state.hasMLineEntity;
    const auto hasMLeaderEntities = [](const std::list<DRW_Entity*>& entities) {
        return std::any_of(entities.begin(), entities.end(),
            [](const DRW_Entity* entity) {
                return entity != nullptr
                    && entity->eType == DRW::MLEADER;
            });
    };
    bool hasMLeaderEntity = cData->mBlock != nullptr
        && hasMLeaderEntities(cData->mBlock->ent);
    for (const dx_ifaceBlock* block : cData->blocks)
        hasMLeaderEntity = hasMLeaderEntity
            || (block != nullptr && hasMLeaderEntities(block->ent));
    state.validateMLeaderStyles = !cData->mLeaderStyles.empty()
        || hasMLeaderEntity;
    state.validateModelDocViewStyles = state.hasModelDocViewStyleRecords;
    std::uint64_t headerPlotStyleHandle = 0;
    bool hasHeaderPlotStyleHandle = false;
    if (!cData->headerC.getDxfPlotStyleIdHandle(
            headerPlotStyleHandle, hasHeaderPlotStyleHandle)) {
        reportPreflightFailure("HEADER $CEPSNID is malformed or ambiguous");
        return false;
    }
    const bool hasNonNullHeaderPlotStyle = hasHeaderPlotStyleHandle
        && headerPlotStyleHandle != 0;
    // A VisualStyle carrier is only safe to emit with its rooted dictionary
    // graph. Tolerant callers still get fail-closed behavior for this feature
    // until there is an explicit, observable omission policy.
    state.hasDwgAssociativeObjects =
        cData->sourceFormat == dx_source_format::DWG
        && !cData->dwgAssociativeObjects.empty();
    state.hasDxfAssociativeObjects =
        cData->sourceFormat == dx_source_format::DXF
        && (!cData->associativeObjects.empty()
            || !cData->rawAssociativeObjects.empty());
    if (state.hasDxfAssociativeObjects
        && (!m_dxfAssociativeReplayPrepared
            || !hasUnchangedDxfAssociativeReplaySources()
            || !hasCompleteDxfAssociativeCarrierPairs(*cData))) {
        reportPreflightFailure(
            "DXF-origin associative records have no admitted output graph route");
        return false;
    }
    if (state.hasDwgAssociativeObjects
        && (v != DRW::AC1024 || !cData->hasNamedObjectDictionary)) {
        reportPreflightFailure(
            "AC1024 associative output requires an AC1024 target and rooted NOD");
        return false;
    }
    const auto rasterVariablesFirst = cData->dwgRasterVariables.lower_bound(
        {cData->importGeneration, 0u});
    state.hasCurrentDwgRasterVariables =
        cData->sourceFormat == dx_source_format::DWG
        && rasterVariablesFirst != cData->dwgRasterVariables.end()
        && rasterVariablesFirst->first.first == cData->importGeneration;
    const auto wipeoutVariablesFirst =
        cData->dwgWipeoutVariables.lower_bound(
            {cData->importGeneration, 0u});
    state.hasCurrentDwgWipeoutVariables =
        cData->sourceFormat == dx_source_format::DWG
        && wipeoutVariablesFirst != cData->dwgWipeoutVariables.end()
        && wipeoutVariablesFirst->first.first == cData->importGeneration;
    state.hasPointCloudObjectRecords =
        cData->pointCloudObjectRetainedRecords != 0u;
    // A selected DWG projection may consist of one generic NOD-owned
    // DICTIONARY graph (for example, an application dictionary with nested
    // dictionaries and XRECORDs). Route that graph through the same rooted
    // closure checks as the named built-in families instead of silently
    // omitting its NOD edge. Requiring a unique typed target and exact NOD
    // ownership keeps unrelated or partial roots out of this route.
    bool hasSingleDwgNodDictionaryGraph = false;
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->hasNamedObjectDictionary
        && cData->namedObjectDictionary.m_entries.size() == 1u) {
        const DRW_Dictionary::Entry& rootEntry =
            cData->namedObjectDictionary.m_entries.front();
        std::size_t targetMatches = 0u;
        const DRW_Dictionary* target = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != rootEntry.m_handle)
                continue;
            target = &dictionary;
            ++targetMatches;
        }
        hasSingleDwgNodDictionaryGraph = !rootEntry.m_name.empty()
            && rootEntry.m_handle != 0u
            && rootEntry.m_handle != DRW::NoHandle
            && targetMatches == 1u && target != nullptr
            && target->parentHandle == cData->namedObjectDictionary.handle
            && target->hasCompleteDwgEntries();
    }
    state.includeNamedObjectRoot = requireResolvedOwners
        || hasSingleDwgNodDictionaryGraph
        || state.hasPointCloudObjectRecords
        || state.hasDwgAssociativeObjects
        || state.validateVisualStyles || state.validateMLineStyles
        || state.validateMLeaderStyles || state.validateModelDocViewStyles
        || !m_tableStylesToEmit.empty()
        || !cData->cellStyleMaps.empty()
        || !cData->rawCellStyleMaps.empty()
        || !cData->plotSettings.empty()
        || state.hasCurrentDwgRasterVariables
        || state.hasCurrentDwgWipeoutVariables
        || (cData->sourceFormat == dx_source_format::DWG
            && !cData->dictionaryVars.empty())
        || (cData->sourceFormat == dx_source_format::DWG
            && !cData->scales.empty())
        || !cData->renderSettings.empty()
        || !cData->backgrounds.empty()
        || !cData->rawBackgroundObjects.empty()
        || !cData->dictionaryWithDefaults.empty()
        || !cData->rawDictionaryWithDefaults.empty()
        || !cData->placeholders.empty()
        || !cData->rawPlaceholders.empty()
        || (cData->sourceFormat == dx_source_format::DWG
            && !cData->materials.empty())
        || (cData->sourceFormat == dx_source_format::DWG
            && !cData->dwgDbColorObjects.empty())
        || (cData->sourceFormat == dx_source_format::DXF
            && !cData->dxfDbColorObjects.empty())
        || hasNonNullHeaderPlotStyle;
    return true;
}

bool dx_iface::prepareDxfExportNamedObjectGraph(
        dx_data* cData, DRW::Version v, bool binary, bool debug,
        bool requireResolvedOwners,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy,
        DRW::DxfTextWritePolicy targetTextPolicy,
        dx_iface::DxfExportPreflightState& preflightState,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    std::vector<std::uint32_t> backgroundDictionaryHandles;
    std::vector<std::uint32_t> backgroundHandles;
    const auto dwgRoot = cData->headerC.dwgNamedObjectDictionaryReference();
    if (preflightState.includeNamedObjectRoot && dwgRoot
        && (!DRW_Header::isUsableDwgNamedObjectDictionaryReference(*dwgRoot)
            || (dwgRoot->ref64 != 0u && (!cData->hasNamedObjectDictionary
            || dwgRoot->ref64 != cData->namedObjectDictionary.handle)))) {
        reportPreflightFailure("DWG HEADER NOD reference has no validated root handoff");
        return false;
    }
    if (!prepareAcdsDxfHistory(v)) {
        reportPreflightFailure("selected raw ACSH source/role closure");
        return false;
    }
    // Freeze the selected MATERIAL replay even for tolerant exports that keep
    // only its rooted dictionary. Do not force unrelated NOD keys into the
    // complete extension graph just to protect this already-admitted route.
    const bool hasDxfMaterials=cData->sourceFormat==dx_source_format::DXF
        &&(!cData->materials.empty()||!cData->rawMaterialObjects.empty());
    if ((preflightState.includeNamedObjectRoot||hasDxfMaterials) && !prepareDxfMaterialSources(v,binary)) {
        reportPreflightFailure("MATERIAL source/body/owner reconciliation: incomplete profile or conflicting edits");
        return false;
    }
    // The LayerStates profile is a prerequisite for its narrowly scoped
    // XRECORD-to-LAYER edge admission in prepareExtensionObjectGraph().
    if (!prepareDwgLayerStateOutput(v, debug || requireResolvedOwners)) {
        reportPreflightFailure("LayerStates DWG source/output snapshot");
        return false;
    }
    if (!preparePointCloudOutputGraph(
            *cData, v, debug || requireResolvedOwners)) {
        reportPreflightFailure(
            "POINTCLOUD/POINTCLOUDEX definition/reactor source graph");
        return false;
    }
    if (!prepareExtensionObjectGraph(cData, preflightState.includeNamedObjectRoot)) {
        reportPreflightFailure("extension-object graph validation");
        if (debug || requireResolvedOwners) {
            std::cerr << "Extension graph diagnostic: " << extensionGraphFailureName()
                      << " nodes=" << m_extensionGraphStats.visitedNodes
                      << " edges=" << m_extensionGraphStats.examinedEdges
                      << " staged-handles=" << m_extensionGraphStats.stagedHandles
                      << " source-records=" << m_extensionGraphStats.sourceRecords
                      << " xrecord-payload-slots="
                      << m_extensionGraphStats.inspectedXRecordPayloadSlots
                      << " detail=" << extensionGraphFailureDetail() << '\n';
        }
        return false;
    }
    // An empty dictionary left after removing a source-proven no-op named
    // SORTENTSTABLE is still needed to close the owning BLOCK_RECORD's
    // XDICTIONARY edge. It has no remaining child edges to walk, so stage only
    // this exact empty projection after the general graph walk.
    try {
        for (const auto& item : m_dwgOmittedSortEntsOutputSources) {
            const DwgOmittedSortEntsOutputSource& source = item.second;
            if (!source.projectedOwnerDictionary.m_entries.empty())
                continue;
            if (std::find(m_extensionDictionaryHandles.begin(),
                          m_extensionDictionaryHandles.end(),
                          source.ownerDictionary.handle)
                == m_extensionDictionaryHandles.end())
                m_extensionDictionaryHandles.push_back(
                    source.ownerDictionary.handle);
        }
    } catch (...) {
        reportPreflightFailure(
            "empty named SORTENTSTABLE dictionary staging allocation");
        return false;
    }
    if (!cData->sunStudies.empty() && (m_extensionSunStudyHandles.size() != 1u
        || !cData->hasBoundDxfSunStudyGraph())) {
        reportPreflightFailure("SUNSTUDY source graph was not staged exactly once");
        return false;
    }
    if (!cData->sunStudies.empty()) {
        try {
            m_sunStudyRootSnapshot = std::make_unique<DRW_Dictionary>(cData->namedObjectDictionary);
            const auto owner = std::find_if(cData->dictionaries.begin(), cData->dictionaries.end(),
                [cData](const DRW_Dictionary& value) { return value.handle == cData->sunStudies.front().parentHandle; });
            if (owner == cData->dictionaries.end()) return false;
            m_sunStudyOwnerSnapshot = std::make_unique<DRW_Dictionary>(*owner);
        } catch (...) { return false; }
    }
    // prepareExtensionObjectGraph resets and rebuilds the extension handle
    // queue. Reattach the dedicated classic point-cloud dictionary after that
    // pass so it is emitted only by the point-cloud graph writer, not routed
    // into the generic named-dictionary writer as well.
    if (m_pointCloudClassicDictionaryHandle != 0u) {
        try {
            if (std::find(m_extensionDictionaryHandles.begin(),
                          m_extensionDictionaryHandles.end(),
                          m_pointCloudClassicDictionaryHandle)
                == m_extensionDictionaryHandles.end())
                m_extensionDictionaryHandles.push_back(
                    m_pointCloudClassicDictionaryHandle);
        } catch (...) {
            reportPreflightFailure(
                "classic POINTCLOUD dictionary output queue allocation");
            return false;
        }
    }
    if (!prepareDwgGeoDataOutput(debug || requireResolvedOwners)) {
        reportPreflightFailure(
            "GEODATA source CLASS, owner, host-block, or body profile");
        return false;
    }
    // The witnessed model-space extension dictionary contains exactly one
    // ACAD_GEOGRAPHICDATA object; this does not admit arbitrary block graphs.
    try {
    for (const DwgGeoDataGraphBinding& graph : m_dwgGeoDataGraphs) {
        if (v != DRW::AC1027 || !hasUnchangedDwgGeoDataGraphs()) {
            reportPreflightFailure("GEODATA extension graph target version or source changed");
            return false;
        }
        const auto inserted = selectedBlockRecordXdicts.emplace(
            graph.host, graph.dictionary);
        if ((!inserted.second && inserted.first->second != graph.dictionary)
            || std::find(m_extensionDictionaryHandles.begin(),
                         m_extensionDictionaryHandles.end(), graph.dictionary)
                != m_extensionDictionaryHandles.end()) {
            reportPreflightFailure("GEODATA extension dictionary is already claimed or ambiguous");
            return false;
        }
        m_extensionDictionaryHandles.push_back(graph.dictionary);
    }
    } catch (...) {
        reportPreflightFailure("GEODATA extension graph staging allocation");
        return false;
    }
    if (!prepareDwgRasterVariablesOutput(v,
                                         debug || requireResolvedOwners)) {
        reportPreflightFailure(
            "RASTERVARIABLES source CLASS, dictionary-owner, or field profile");
        return false;
    }
    if (!prepareDwgWipeoutVariablesOutput(
            v, debug || requireResolvedOwners)) {
        reportPreflightFailure(
            "WIPEOUTVARIABLES source CLASS, dictionary-owner, or display-mode profile");
        return false;
    }
    if (preflightState.hasDwgAssociativeObjects) {
        bool associativeOutputSetComplete = false;
        if (m_selectedDwgAssociativeSource == cData) {
            std::unordered_set<std::uint32_t> staged;
            try {
                staged.insert(m_extensionAssociativeHandles.begin(),
                              m_extensionAssociativeHandles.end());
            } catch (...) {
                reportPreflightFailure(
                    "selected DWG associative output-set allocation");
                return false;
            }
            associativeOutputSetComplete =
                staged.size() == m_extensionAssociativeHandles.size()
                && staged.size()
                    + m_selectedDwgAssociativeExcludedHandles.size()
                    == cData->dwgAssociativeObjects.size();
            for (const DRW_AssociativeObject& object :
                 cData->dwgAssociativeObjects) {
                const bool emitted = staged.count(object.handle) != 0u;
                const bool excluded =
                    m_selectedDwgAssociativeExcludedHandles.count(
                        object.handle) != 0u;
                if (emitted == excluded) {
                    associativeOutputSetComplete = false;
                    break;
                }
            }
        } else {
            associativeOutputSetComplete =
                m_extensionAssociativeHandles.size()
                    == cData->dwgAssociativeObjects.size();
        }
        if (!associativeOutputSetComplete) {
            reportPreflightFailure(
                "DWG associative records are not all reachable in the admitted output graph");
            return false;
        }
    }
    if (!prepareDxfAssociativeGeometrySources()) {
        reportPreflightFailure(
            "AC1024 geometry-dependency source/reference profile");
        return false;
    }
    if (!prepareDxfAssociativeValueSources()) {
        reportPreflightFailure(
            "AC1024 value-dependency source/reference profile");
        return false;
    }
    if (!prepareDwgAssociativeVariables(v, binary, debug)) {
        reportPreflightFailure(
            "AC1024 associative-variable source/output snapshot");
        return false;
    }
    if (!prepareDwgAssociativeDimensionDependencies(v, binary, debug)) {
        reportPreflightFailure(
            "AC1024 associative dimension-dependency/body source/output snapshot");
        return false;
    }
    // A source-bound AC1018 ATTDEF scope can authenticate one empty
    // BLOCK_RECORD extension DICTIONARY. Stage only that selected child for
    // output; arbitrary BLOCK_RECORD extension graphs remain unqualified.
    if(cData->sourceFormat==dx_source_format::DXF
        &&cData->m_tableDxfSource.version==DRW::AC1018
        &&!cData->m_tableDxfSource.legacyAttdefScopeJoins.empty()) {
        try {
            for(const auto& entry:cData->m_tableDxfSource.legacyAttdefScopeJoins) {
                const auto& join=entry.second;
                if(!join||!legacyAttdefExtensionDictionaryLiveSource(*cData,entry.first)
                    ||!join->origin||!join->origin->blockRecord||!join->extensionDictionaryHandle) {
                    reportPreflightFailure("selected AC1018 ATTDEF XDICTIONARY live-source binding changed");
                    return false;
                }
                const auto inserted=selectedBlockRecordXdicts.emplace(
                    join->origin->blockRecord,join->extensionDictionaryHandle);
                if(!inserted.second&&inserted.first->second!=join->extensionDictionaryHandle) {
                    reportPreflightFailure("selected AC1018 BLOCK_RECORD has conflicting XDICTIONARY targets");
                    return false;
                }
                if(std::find(m_extensionDictionaryHandles.begin(),m_extensionDictionaryHandles.end(),
                        join->extensionDictionaryHandle)==m_extensionDictionaryHandles.end())
                    m_extensionDictionaryHandles.push_back(join->extensionDictionaryHandle);
            }
        } catch(...) {
            reportPreflightFailure("selected AC1018 XDICTIONARY staging allocation failed");
            return false;
        }
    }
    // Closed dynamic-block profiles are rooted by their BLOCK_RECORD's
    // extension DICTIONARY. Stage the owning dictionary edge for both the
    // PurgePreventer and EvaluationGraph routes so the ordinary writers emit
    // the validated graph.
    try {
        std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*>
            dynamicGraphs;
        dynamicGraphs.reserve(cData->evaluationGraphs.size());
        for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs)
            if (!dynamicGraphs.emplace(graph.handle, &graph).second) {
                reportPreflightFailure(
                    "dynamic-block EvaluationGraph handles are ambiguous during staging");
                return false;
            }
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            std::uint32_t blockHandle = 0u;
            std::uint32_t dictionaryHandle = 0u;
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::PurgePreventer) {
                blockHandle = object.m_purgeBlockHandle;
                dictionaryHandle = object.parentHandle;
                if (cData->sourceFormat == dx_source_format::DXF
                    && blockHandle == 0u) {
                    const DRW_Dictionary* owner = nullptr;
                    std::size_t ownerCount = 0u;
                    for (const DRW_Dictionary& candidate :
                         cData->dictionaries) {
                        if (candidate.handle != dictionaryHandle)
                            continue;
                        owner = &candidate;
                        ++ownerCount;
                    }
                    if (ownerCount != 1u || owner == nullptr
                        || owner->parentHandle == 0u
                        || owner->parentHandle == DRW::NoHandle) {
                        reportPreflightFailure(
                            "DXF dynamic-block purge preventer has no unique dictionary-to-block projection during staging");
                        return false;
                    }
                    blockHandle = owner->parentHandle;
                }
            } else {
                std::uint32_t graphHandle = object.parentHandle;
                if (object.m_kind
                        == DRW_DynamicBlockObject::Kind::ParameterDependencyBody) {
                    const auto& sourceAssociativeObjects =
                        cData->sourceFormat == dx_source_format::DXF
                        ? cData->associativeObjects
                        : cData->dwgAssociativeObjects;
                    const DRW_AssociativeObject* dependency = nullptr;
                    std::size_t dependencyCount = 0u;
                    for (const DRW_AssociativeObject& candidate :
                         sourceAssociativeObjects) {
                        if (candidate.handle != object.parentHandle)
                            continue;
                        dependency = &candidate;
                        ++dependencyCount;
                    }
                    if (dependencyCount != 1u || dependency == nullptr
                        || !asciiIdentifierEquals(
                            dependency->m_recordName,
                            "ACDBASSOCDEPENDENCY")
                        || dependency->m_dependencyBodyHandle
                            != object.handle) {
                        reportPreflightFailure(
                            "dynamic-block parameter dependency body has no unique associative owner during staging");
                        return false;
                    }
                    const DRW_DynamicBlockObject* parameter = nullptr;
                    std::size_t parameterCount = 0u;
                    for (const DRW_DynamicBlockObject& candidate :
                         cData->dynamicBlockObjects) {
                        if (candidate.handle
                            != dependency->m_dependencyHandle)
                            continue;
                        parameter = &candidate;
                        ++parameterCount;
                    }
                    if (parameterCount != 1u || parameter == nullptr
                        || !parameter->m_bodyFullyDecoded
                        || !parameter->m_evalExprParsed
                        || !parameter->m_elementParsed
                        || (parameter->m_kind
                                != DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                            && parameter->m_kind
                                != DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)) {
                        reportPreflightFailure(
                            "dynamic-block parameter dependency has no unique decoded graph parameter during staging");
                        return false;
                    }
                    graphHandle = parameter->parentHandle;
                }
                const auto graph = dynamicGraphs.find(graphHandle);
                if (graph == dynamicGraphs.end()) {
                    reportPreflightFailure(
                        "dynamic-block EvaluationGraph owner disappeared during staging");
                    return false;
                }
                dictionaryHandle = graph->second->parentHandle;
                const auto dictionary = std::find_if(
                    cData->dictionaries.begin(), cData->dictionaries.end(),
                    [dictionaryHandle](const DRW_Dictionary& candidate) {
                        return candidate.handle == dictionaryHandle;
                    });
                if (dictionary == cData->dictionaries.end()) {
                    reportPreflightFailure(
                        "dynamic-block owner DICTIONARY disappeared during staging");
                    return false;
                }
                blockHandle = dictionary->parentHandle;
            }
            const auto inserted = selectedBlockRecordXdicts.emplace(
                blockHandle, dictionaryHandle);
            if (!inserted.second
                && inserted.first->second != dictionaryHandle) {
                reportPreflightFailure(
                    "dynamic-block BLOCK_RECORD has conflicting XDICTIONARY targets");
                return false;
            }
            if (std::find(m_extensionDictionaryHandles.begin(),
                          m_extensionDictionaryHandles.end(),
                          dictionaryHandle)
                == m_extensionDictionaryHandles.end())
                m_extensionDictionaryHandles.push_back(dictionaryHandle);
        }
    } catch (...) {
        reportPreflightFailure(
            "dynamic-block XDICTIONARY staging allocation failed");
        return false;
    }
    if(!prepareDxfDictionaryVars(v,binary,targetTextPolicy)) {
        reportPreflightFailure("DICTIONARYVAR current source/body transaction");
        return false;
    }
    if (!prepareDwgDictionaryVars(v, binary, debug)) {
        reportPreflightFailure("DICTIONARYVAR DWG source/output snapshot");
        return false;
    }
    if (m_requireCompleteDwgOutputQualification
        && !hasClosedDwgCurrentTableStyle()) {
        reportPreflightFailure("CTABLESTYLE has no unique selected TABLESTYLE");
        return false;
    }
    if (!prepareDxfScales(v,binary,targetTextPolicy)) {
        reportPreflightFailure("SCALE current source/body transaction");
        return false;
    }
    if (!prepareDwgScales(v, binary, debug)) {
        reportPreflightFailure("SCALE DWG source/output snapshot");
        return false;
    }
    if (!prepareDxfMLineStyles(v,binary,targetTextPolicy)) {
        reportPreflightFailure("MLINESTYLE current source/body transaction");
        return false;
    }
    m_dwgLtypeControlOutputRequired =
        cData->sourceFormat == dx_source_format::DWG
        && cData->dwgReadOutcome.attempted
        && (readCompletenessPolicy != dx_dwgReadCompletenessPolicy::Legacy
            || requireResolvedOwners);
    if (!prepareDwgMLineStyles(v)) {
        reportPreflightFailure("MLINESTYLE DWG source/output snapshot");
        return false;
    }
    if (!prepareDwgLayouts(v, debug || requireResolvedOwners)) {
        reportPreflightFailure("LAYOUT DWG source/output snapshot");
        return false;
    }
    if (!prepareDxfMLeaderStyles(v, binary, targetTextPolicy)) {
        reportPreflightFailure("MLEADERSTYLE current source/body transaction");
        return false;
    }
    if (!prepareDxfVisualStyles(v, binary)) {
        reportPreflightFailure(
            "VISUALSTYLE physical source/body/output snapshot");
        return false;
    }
    if (preflightState.hasAdmittedSpatialFilters) {
        const auto appendUnique = [](std::vector<std::uint32_t>& target,
                                    const std::vector<std::uint32_t>& source) {
            for (const std::uint32_t handle : source) {
                if (std::find(target.begin(), target.end(), handle)
                    == target.end())
                    target.push_back(handle);
            }
        };
        appendUnique(m_extensionDictionaryHandles,
                     preflightState.spatialFilterDictionaryHandles);
        appendUnique(m_extensionXRecordHandles,
                     preflightState.spatialFilterXRecordHandles);
        m_spatialFilterHandlesToWrite = std::move(preflightState.spatialFilterHandles);
    }
    // The validated dictionary and XRECORD closures now live in the adapter's
    // retained handle lists; these graph-collection buffers are staging only.
    std::vector<std::uint32_t>().swap(preflightState.spatialFilterDictionaryHandles);
    std::vector<std::uint32_t>().swap(preflightState.spatialFilterXRecordHandles);
    if (!captureXrecordWriteSources()) {
        reportPreflightFailure("selected XRECORD immutable write-source capture failed or exceeded budget");
        return false;
    }
    if (preflightState.validateModelDocViewStyles) {
        if (m_extensionDetailViewStyleHandles.size()
                != cData->detailViewStyles.size()
            || m_extensionSectionViewStyleHandles.size()
                != cData->sectionViewStyles.size()) {
            reportPreflightFailure(
                "ModelDocViewStyle records are not fully reachable from the NOD");
            return false;
        }
        const auto validateStyleDictionary = [this, cData,
                                               &reportPreflightFailure](
                const char* rootName, const auto& styles,
                const auto& otherStyles, const auto& stagedHandles) {
            if (!validateNamedObjectRootForExport(*cData, rootName, true)) {
                reportPreflightFailure(
                    std::string(rootName)
                    + " root is duplicated, aliased, or not a unique NOD-owned DICTIONARY");
                return false;
            }
            const std::string rootKey = layoutSymbolKey(rootName);
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0;
            for (const DRW_Dictionary::Entry& entry :
                 cData->namedObjectDictionary.m_entries) {
                if (layoutSymbolKey(entry.m_name) != rootKey)
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            if (rootMatches != 1u || rootEntry == nullptr
                || rootEntry->m_handle == 0
                || rootEntry->m_handle == DRW::NoHandle) {
                reportPreflightFailure(
                    std::string(rootName)
                    + " NOD entry is missing, duplicated, or invalid");
                return false;
            }

            const DRW_Dictionary* styleDictionary = nullptr;
            std::size_t dictionaryMatches = 0;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != rootEntry->m_handle)
                    continue;
                styleDictionary = &dictionary;
                ++dictionaryMatches;
            }
            const bool completeDictionary = styleDictionary != nullptr
                && (cData->sourceFormat == dx_source_format::DWG
                    ? styleDictionary->hasCompleteDwgEntries()
                    : styleDictionary->hasCompleteDxfEntries());
            if (dictionaryMatches != 1u || styleDictionary == nullptr
                || !completeDictionary
                || styleDictionary->parentHandle
                    != cData->namedObjectDictionary.handle
                || std::count(m_extensionDictionaryHandles.begin(),
                              m_extensionDictionaryHandles.end(),
                              rootEntry->m_handle) != 1) {
                reportPreflightFailure(
                    std::string(rootName)
                    + " NOD entry does not identify one rooted DICTIONARY");
                return false;
            }

            std::unordered_map<std::uint32_t, std::size_t> childOccurrences;
            childOccurrences.reserve(styles.size());
            for (const auto& style : styles) {
                if (style.handle == 0 || style.handle == DRW::NoHandle
                    || style.parentHandle != styleDictionary->handle
                    || std::count(stagedHandles.begin(), stagedHandles.end(),
                                  style.handle) != 1
                    || !childOccurrences.emplace(style.handle, 0u).second) {
                    reportPreflightFailure(
                        std::string(rootName)
                        + " DICTIONARY has a missing, duplicate, or wrong-owner style");
                    return false;
                }
            }
            for (const DRW_Dictionary::Entry& child :
                 styleDictionary->m_entries) {
                const auto expected = childOccurrences.find(child.m_handle);
                if (expected != childOccurrences.end()) {
                    if (++expected->second != 1u) {
                        reportPreflightFailure(
                            std::string(rootName)
                            + " DICTIONARY contains a duplicate style target");
                        return false;
                    }
                    continue;
                }
                const bool wrongStyleFamily = std::any_of(
                    otherStyles.begin(), otherStyles.end(),
                    [&child](const auto& style) {
                        return style.handle == child.m_handle;
                    });
                if (wrongStyleFamily) {
                    reportPreflightFailure(
                        std::string(rootName)
                        + " DICTIONARY contains a style of the wrong family");
                    return false;
                }
            }
            if (std::any_of(childOccurrences.begin(), childOccurrences.end(),
                    [](const auto& child) {
                        return child.second != 1u;
                    })) {
                reportPreflightFailure(
                    std::string(rootName)
                    + " DICTIONARY does not cover every typed style exactly once");
                return false;
            }
            return true;
        };
        if (!validateStyleDictionary("ACAD_DETAILVIEWSTYLE",
                cData->detailViewStyles, cData->sectionViewStyles,
                m_extensionDetailViewStyleHandles)
            || !validateStyleDictionary("ACAD_SECTIONVIEWSTYLE",
                cData->sectionViewStyles, cData->detailViewStyles,
                m_extensionSectionViewStyleHandles))
            return false;
    }
    std::string backgroundGraphFailure;
    if (!collectBackgroundDictionaryGraph(
            *cData, v, m_extensionDictionaryHandles,
            backgroundDictionaryHandles, backgroundHandles,
            backgroundRootEntries, backgroundGraphFailure)) {
        reportPreflightFailure(
            "ACAD_BACKGROUND graph closure: " + backgroundGraphFailure);
        return false;
    }
    for (const std::uint32_t handle : backgroundDictionaryHandles) {
        if (std::find(m_extensionDictionaryHandles.begin(),
                      m_extensionDictionaryHandles.end(), handle)
            == m_extensionDictionaryHandles.end())
            m_extensionDictionaryHandles.push_back(handle);
    }
    // The validated graph is now retained by the adapter's extension-handle
    // list; release this staging vector before later writer setup and output.
    std::vector<std::uint32_t>().swap(backgroundDictionaryHandles);
    std::string backgroundConsumerFailure;
    if (!validateBackgroundConsumerReferences(
            *cData, v, backgroundHandles, backgroundConsumerFailure)) {
        reportPreflightFailure(
            "Background consumer-reference closure: "
            + backgroundConsumerFailure);
        return false;
    }
    // Keep a list for dx_iface::writeObjects() after validating its references.
    m_backgroundHandlesToWrite = std::move(backgroundHandles);
    return true;
}

bool dx_iface::registerDxfMeshClass(DRW::Version v,
        std::vector<DRW_Class>& classes) {
        std::size_t instanceCount = 0;
        std::unordered_set<const dx_ifaceBlock*> scannedBlocks;
        const auto countBlock = [&instanceCount, &scannedBlocks](
                                   const dx_ifaceBlock* block) {
            if (block == nullptr || !scannedBlocks.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (dynamic_cast<const DRW_Mesh*>(entity) != nullptr) {
                    if (instanceCount == static_cast<std::size_t>(
                            std::numeric_limits<int>::max()))
                        return false;
                    ++instanceCount;
                }
            }
            return true;
        };
        if (!countBlock(cData->mBlock))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (!countBlock(block))
                return false;
        }
        if (instanceCount == 0)
            return true;
        const char* recordName = dxfRW::dxfMeshRecordNameForVersion(v);
        if (recordName == nullptr)
            return false;

        DRW_Class meshClass;
        if (!dxfRW::dxfClassForRecordName(recordName, meshClass))
            return false;
        meshClass.instanceCount = static_cast<int>(instanceCount);
        const auto isMeshClass = [](const DRW_Class& candidate) {
            const std::string className = layoutSymbolKey(candidate.className);
            const std::string record = layoutSymbolKey(candidate.recName);
            return className == "ACDBSUBDMESH"
                || record == "MESH" || record == "SUBDIVISION";
        };
        std::vector<DRW_Class> normalized;
        normalized.reserve(classes.size() + 1u);
        for (const DRW_Class& candidate : classes) {
            if (!isMeshClass(candidate)) {
                normalized.push_back(candidate);
                continue;
            }
            if (layoutSymbolKey(candidate.className) != "ACDBSUBDMESH")
                return false;
        }
        normalized.push_back(std::move(meshClass));
        classes.swap(normalized);
        return true;
    }

bool dx_iface::registerDxfMLeaderStyleClass(std::vector<DRW_Class>& classes) {
        if (m_extensionMLeaderStyleHandles.empty())
            return true;
        if (m_extensionMLeaderStyleHandles.size()
            > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            return false;

        DRW_Class canonical;
        if (!dxfRW::dxfClassForRecordName("MLEADERSTYLE", canonical))
            return false;
        std::vector<DRW_Class> normalized;
        normalized.reserve(classes.size() + 1u);
        bool found = false;
        for (const DRW_Class& candidate : classes) {
            const bool sameRecord =
                layoutSymbolKey(candidate.recName) == "MLEADERSTYLE";
            const bool sameClass =
                layoutSymbolKey(candidate.className) == "ACDBMLEADERSTYLE";
            if (!sameRecord && !sameClass) {
                normalized.push_back(candidate);
                continue;
            }
            if (!sameRecord || !sameClass || found
                || layoutSymbolKey(candidate.appName)
                    != layoutSymbolKey(canonical.appName)
                || candidate.proxyFlag != canonical.proxyFlag
                || candidate.wasaProxyFlag != 0
                || candidate.entityFlag != canonical.entityFlag)
                return false;
            found = true;
        }
        canonical.instanceCount = static_cast<int>(
            m_extensionMLeaderStyleHandles.size());
        normalized.push_back(std::move(canonical));
        classes.swap(normalized);
        return true;
    }

bool dx_iface::registerDxfNamedResourceClasses(std::vector<DRW_Class>& classes) {
        const auto registerClass = [&classes](const char* recordName,
                                               const char* className,
                                               std::size_t count,
                                               const DRW_Class* source = nullptr) {
            if (count > static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
                return false;
            DRW_Class canonical;
            if (source != nullptr)
                canonical = *source;
            else if (!dxfRW::dxfClassForRecordName(recordName, canonical))
                return false;
            if (layoutSymbolKey(canonical.recName)
                    != layoutSymbolKey(recordName)
                || layoutSymbolKey(canonical.className)
                    != layoutSymbolKey(className))
                return false;

            std::vector<DRW_Class> normalized;
            normalized.reserve(classes.size() + (count != 0u ? 1u : 0u));
            bool found = false;
            for (const DRW_Class& candidate : classes) {
                const bool sameRecord = layoutSymbolKey(candidate.recName)
                    == layoutSymbolKey(recordName);
                const bool sameClass = layoutSymbolKey(candidate.className)
                    == layoutSymbolKey(className);
                if (!sameRecord && !sameClass) {
                    normalized.push_back(candidate);
                    continue;
                }
                if (!sameRecord || !sameClass || found
                    || layoutSymbolKey(candidate.appName)
                        != layoutSymbolKey(canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0)
                    return false;
                found = true;
            }
            if (!found && count == 0u) {
                classes.swap(normalized);
                return true;
            }
            canonical.instanceCount = static_cast<int>(count);
            canonical.wasaProxyFlag = 0;
            normalized.push_back(std::move(canonical));
            classes.swap(normalized);
            return true;
        };

        std::unordered_set<std::uint32_t> materialHandles;
        const auto addMaterialHandles = [&materialHandles](
                const std::vector<std::uint32_t>& handles) {
            for (const std::uint32_t handle : handles)
                if (handle == 0u || handle == DRW::NoHandle
                    || !materialHandles.insert(handle).second)
                    return false;
            return true;
        };
        if (!addMaterialHandles(m_acdsMaterialHandles)
            || !addMaterialHandles(m_dxfMaterialHandles)
            || !addMaterialHandles(m_extensionMaterialHandles))
            return false;
        if (cData->sourceFormat == dx_source_format::DWG
            && !m_extensionRenderSettingsHandles.empty()) {
            DRW_Class globalClass, mentalRayClass;
            if (!hasQualifiedAc1024DwgRenderSelection(*cData, &globalClass, &mentalRayClass)
                || !registerClass("RENDERGLOBAL", "AcDbRenderGlobal", 1u, &globalClass))
                return false;
            if (m_extensionRenderSettingsHandles.size() == 3u
                && !registerClass("MENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings", 2u, &mentalRayClass))
                return false;
        }
        if (m_dwgTableStyleOutputSources.count(0x87u) != 0u
            && requiresAc1024AerialDwgTableStyleProof(*cData)) {
            DRW_Class tableStyleClass;
            if (!hasQualifiedAc1024AerialDwgTableStyle(*cData, &tableStyleClass)
                || !registerClass("TABLESTYLE", "AcDbTableStyle", 1u, &tableStyleClass))
                return false;
        }
        if (!m_dxfVisualStyles.empty() && requiresAc1024AerialDwgVisualStyleProof(*cData)) {
            DRW_Class visualStyleClass;
            if (!hasQualifiedAc1024AerialDwgVisualStyles(*cData, &visualStyleClass)
                || !registerClass("VISUALSTYLE", "AcDbVisualStyle", kAerialVisualStyleCount, &visualStyleClass))
                return false;
        }

        DRW_Class byBlockClass;
        const auto selectedAerialMaterial = m_extensionMaterialHandles.size() == 1u
            && m_extensionMaterialHandles.front() == 0x96u ? 0x96u : 0x97u;
        const bool aerialMaterial = !m_extensionMaterialHandles.empty()
            && requiresAc1024AerialDwgByBlockMaterialProof(*cData, selectedAerialMaterial);
        if (aerialMaterial && !hasQualifiedAc1024AerialDwgByBlockMaterial(*cData, &byBlockClass, selectedAerialMaterial))
            return false;
        // Preserve existing class ordinals: opaque proxy records can refer to
        // their positions. Append missing DWG view-style classes only after
        // rejecting conflicting aliases or metadata.
        const auto registerViewStyleClass = [&](const char* recordName,
                                                const char* className,
                                                std::size_t count) {
            if (count == 0u) return true;
            if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                return false;
            DRW_Class canonical;
            if (!dxfRW::dxfClassForRecordName(recordName, canonical)) return false;
            bool found = false;
            for (const auto& candidate : classes) {
                const bool sameRecord = sameAsciiName(candidate.recName, recordName);
                const bool sameClass = sameAsciiName(candidate.className, className);
                if (!sameRecord && !sameClass) continue;
                if (found || !sameRecord || !sameClass
                    || !sameAsciiName(candidate.appName, canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0
                    || candidate.instanceCount != static_cast<int>(count))
                    return false;
                found = true;
            }
            return found || registerClass(recordName, className, count);
        };
        if (cData->sourceFormat == dx_source_format::DWG
            && (!registerViewStyleClass("ACDBDETAILVIEWSTYLE", "AcDbDetailViewStyle",
                                        m_extensionDetailViewStyleHandles.size())
                || !registerViewStyleClass("ACDBSECTIONVIEWSTYLE", "AcDbSectionViewStyle",
                                           m_extensionSectionViewStyleHandles.size())))
            return false;
        return registerClass("MATERIAL", "AcDbMaterial",
                             materialHandles.size(), aerialMaterial ? &byBlockClass : nullptr)
            && registerClass("SUNSTUDY", "AcDbSunStudy",
                             m_extensionSunStudyHandles.size())
            && registerClass("SCALE", "AcDbScale",
                             m_extensionScaleHandles.size())
            && registerClass("DICTIONARYVAR", "AcDbDictionaryVar",
                             m_extensionDictionaryVarHandles.size())
            && registerClass("POINTCLOUDDEFINITION",
                             "AcDbPointCloudDef",
                             m_pointCloudClassicDefinitionHandles.size())
            && registerClass("POINTCLOUDDEFREACTOR",
                             "AcDbPointCloudDefReactor",
                             m_pointCloudClassicReactorHandles.size())
            && registerClass("POINTCLOUDDEFINITIONEX",
                             "AcDbPointCloudDefEx",
                             m_pointCloudExDefinitionHandles.size())
            && registerClass("POINTCLOUDDEFREACTOREX",
                             "AcDbPointCloudDefReactorEx",
                             m_pointCloudExReactorHandles.size())
            && (cData->sourceFormat != dx_source_format::DWG
                || (registerClass("GEODATA", "AcDbGeoData",
                                  m_extensionGeoDataHandles.size())
                    && registerClass("RASTERVARIABLES",
                                     "AcDbRasterVariables",
                                     m_extensionRasterVariablesHandles.size())
                    && registerClass("WIPEOUTVARIABLES",
                                     "AcDbWipeoutVariables",
                                     m_extensionWipeoutVariablesHandles.size())));
    }

bool dx_iface::registerDxfSunClass(std::vector<DRW_Class>& classes) {
        if (cData->sourceFormat != dx_source_format::DWG
            || cData->suns.empty())
            return true;
        if (cData->suns.size() > static_cast<std::size_t>(
                std::numeric_limits<int>::max()))
            return false;
        DRW_Class canonical;
        if (!dxfRW::dxfClassForRecordName("SUN", canonical))
            return false;
        std::vector<DRW_Class> normalized;
        normalized.reserve(classes.size() + 1u);
        bool found = false;
        for (const DRW_Class& candidate : classes) {
            const bool sameRecord = sameAsciiName(candidate.recName, "SUN")
                || sameAsciiName(candidate.recName, "ACDBSUN");
            const bool sameClass = sameAsciiName(candidate.className,
                                                  "AcDbSun");
            if (!sameRecord && !sameClass) {
                normalized.push_back(candidate);
                continue;
            }
            if (!sameRecord || !sameClass || found
                || !sameAsciiName(candidate.appName, canonical.appName)
                || candidate.proxyFlag != canonical.proxyFlag
                || candidate.entityFlag != canonical.entityFlag
                || candidate.wasaProxyFlag != 0)
                return false;
            found = true;
        }
        canonical.instanceCount = static_cast<int>(cData->suns.size());
        canonical.wasaProxyFlag = 0;
        normalized.push_back(std::move(canonical));
        classes.swap(normalized);
        return true;
    }

bool dx_iface::registerDxfAssociativeClasses(std::vector<DRW_Class>& classes,
        std::string& associativeClassFailureDetail) {
        associativeClassFailureDetail.clear();
        const auto& associativeRecords =
            cData->sourceFormat == dx_source_format::DXF
            ? cData->associativeObjects
            : cData->dwgAssociativeObjects;
        std::map<std::string, std::size_t> counts;
        for (const std::uint32_t handle : m_extensionAssociativeHandles) {
            const DRW_AssociativeObject* selected = nullptr;
            std::size_t matches = 0u;
            for (const DRW_AssociativeObject& object :
                 associativeRecords) {
                if (object.handle != handle)
                    continue;
                ++matches;
                selected = &object;
            }
            if (matches != 1u || selected == nullptr) {
                associativeClassFailureDetail =
                    "selected handle " + std::to_string(handle)
                    + " is missing or ambiguous in source associative records";
                return false;
            }
            if (selected->m_recordName != "ACDBASSOCNETWORK"
                    && selected->m_recordName != "ACDBASSOCVARIABLE"
                    && selected->m_recordName != "ACDBASSOCDEPENDENCY"
                    && selected->m_recordName
                        != "ACDBASSOC2DCONSTRAINTGROUP"
                    && selected->m_recordName
                        != "ACDBASSOCGEOMDEPENDENCY"
                    && selected->m_recordName
                        != "ASSOCDIMDEPENDENCYBODY"
                    && selected->m_recordName
                        != "ACDBASSOCDIMDEPENDENCYBODY"
                    && selected->m_recordName
                        != "ACDBASSOCVALUEDEPENDENCY") {
                associativeClassFailureDetail =
                    "selected source record " + selected->m_recordName
                    + " at handle " + std::to_string(handle)
                    + " has no admitted CLASS profile";
                return false;
            }
            auto& count = counts[selected->m_recordName];
            if (count == static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                associativeClassFailureDetail =
                    "selected source instance count exceeds DXF CLASS range for "
                    + selected->m_recordName;
                return false;
            }
            ++count;
        }

        for (const auto& count : counts) {
            DRW_Class canonical;
            if (count.first == "ASSOCDIMDEPENDENCYBODY"
                && cData->sourceFormat == dx_source_format::DWG) {
                const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
                std::size_t sourceClassMatches = 0u;
                for (const DRW_DwgClassCoverageEntry& entry :
                     cData->dwgClassCoverage.m_entries) {
                    if (entry.m_recordName != count.first)
                        continue;
                    sourceClass = &entry;
                    ++sourceClassMatches;
                }
                if (!cData->dwgClassCoverage.m_complete
                    || cData->dwgClassCoverage.m_status
                        != DRW_DwgClassCoverageStatus::FinalizedComplete
                    || sourceClassMatches != 1u || sourceClass == nullptr
                    || sourceClass->m_state
                        != DRW_DwgClassCoverageState::Published
                    || sourceClass->m_classNumber < 500u
                    || sourceClass->m_className
                        != "AcDbAssocDimDependencyBody"
                    || sourceClass->m_proxyFlag < 0
                    || sourceClass->m_proxyFlag
                        > std::numeric_limits<std::uint16_t>::max()
                    || sourceClass->m_wasAProxyFlag < 0
                    || sourceClass->m_wasAProxyFlag > 1
                    || sourceClass->m_entityFlag < 0
                    || sourceClass->m_entityFlag > 1) {
                    associativeClassFailureDetail =
                        "ASSOCDIMDEPENDENCYBODY lacks one complete published source CLASS row";
                    return false;
                }
                canonical.recName = sourceClass->m_recordName;
                canonical.className = sourceClass->m_className;
                canonical.appName = sourceClass->m_appName;
                canonical.proxyFlag = sourceClass->m_proxyFlag;
                canonical.wasaProxyFlag = sourceClass->m_wasAProxyFlag;
                canonical.entityFlag = sourceClass->m_entityFlag;
                canonical.entityFlagRaw = sourceClass->m_entityFlagRaw;
            } else if (count.first == "ASSOCDIMDEPENDENCYBODY"
                && cData->sourceFormat == dx_source_format::DXF) {
                const DRW_Class* sourceClass = nullptr;
                std::size_t sourceClassMatches = 0u;
                for (const DRW_Class& candidate : cData->dxfClasses) {
                    if (candidate.recName != count.first)
                        continue;
                    sourceClass = &candidate;
                    ++sourceClassMatches;
                }
                if (sourceClassMatches != 1u || sourceClass == nullptr
                    || sourceClass->className
                        != "AcDbAssocDimDependencyBody"
                    || sourceClass->proxyFlag < 0
                    || sourceClass->proxyFlag
                        > std::numeric_limits<std::uint16_t>::max()
                    || sourceClass->wasaProxyFlag < 0
                    || sourceClass->wasaProxyFlag > 1
                    || sourceClass->entityFlag < 0
                    || sourceClass->entityFlag > 1) {
                    associativeClassFailureDetail =
                        "ASSOCDIMDEPENDENCYBODY lacks one complete source DXF CLASS row";
                    return false;
                }
                canonical = *sourceClass;
            } else if (!dxfRW::dxfClassForRecordName(
                           count.first, canonical)) {
                associativeClassFailureDetail =
                    "selected source record " + count.first
                    + " has no canonical DXF CLASS definition";
                return false;
            }
            std::vector<DRW_Class> normalized;
            normalized.reserve(classes.size() + 1u);
            bool found = false;
            for (const DRW_Class& candidate : classes) {
                const bool sameRecord = layoutSymbolKey(candidate.recName)
                    == layoutSymbolKey(canonical.recName);
                const bool sameClass = layoutSymbolKey(candidate.className)
                    == layoutSymbolKey(canonical.className);
                if (!sameRecord && !sameClass) {
                    normalized.push_back(candidate);
                    continue;
                }
                if (!sameRecord || !sameClass || found
                    || layoutSymbolKey(candidate.appName)
                        != layoutSymbolKey(canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0) {
                    associativeClassFailureDetail =
                        "source CLASS row " + candidate.recName + "/"
                        + candidate.className
                        + " conflicts with canonical metadata or is duplicated for "
                        + canonical.recName;
                    return false;
                }
                found = true;
            }
            canonical.instanceCount = static_cast<int>(count.second);
            canonical.wasaProxyFlag = 0;
            normalized.push_back(std::move(canonical));
            classes.swap(normalized);
        }
        return true;
    }

bool dx_iface::registerDxfDictionaryDefaultClasses(std::vector<DRW_Class>& classes) {
        const auto registerClass = [&classes](const char* recordName,
                                               const char* className,
                                               const char* alias,
                                               std::size_t count) {
            if (count == 0u)
                return true;
            if (count > static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
                return false;
            DRW_Class canonical;
            if (!dxfRW::dxfClassForRecordName(recordName, canonical)
                || layoutSymbolKey(canonical.className)
                    != layoutSymbolKey(className))
                return false;
            std::vector<DRW_Class> normalized;
            normalized.reserve(classes.size() + 1u);
            bool found = false;
            for (const DRW_Class& candidate : classes) {
                const std::string candidateRecord =
                    layoutSymbolKey(candidate.recName);
                const std::string candidateClass =
                    layoutSymbolKey(candidate.className);
                const bool sameRecord = candidateRecord
                        == layoutSymbolKey(recordName)
                    || (alias != nullptr
                        && candidateRecord == layoutSymbolKey(alias));
                const bool sameClass = candidateClass
                    == layoutSymbolKey(className);
                if (!sameRecord && !sameClass) {
                    normalized.push_back(candidate);
                    continue;
                }
                if (!sameClass || !sameRecord || found
                    || layoutSymbolKey(candidate.appName)
                        != layoutSymbolKey(canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0)
                    return false;
                found = true;
            }
            canonical.instanceCount = static_cast<int>(count);
            canonical.wasaProxyFlag = 0;
            normalized.push_back(std::move(canonical));
            classes.swap(normalized);
            return true;
        };
        const bool callerDefaultPlotProfile =
            m_dxfLayerMaterialState.defaultPlotSourceActive;
        const bool canonicalSource = cData && cData->sourceFormat == dx_source_format::DWG
            && (cData->sourceVersion == DRW::AC1015 || cData->sourceVersion == DRW::AC1024)
            && m_dwgDictionaryDefaultOutputSources.size() == 1u;
        return registerClass((usesAc1027DefaultLayerProfile()
                                  || canonicalSource
                                  || m_dxfLayerMaterialState.plotActive
                                  || callerDefaultPlotProfile)
                                 ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT",
                             "ACDBDICTIONARYWITHDEFAULT",
                             (usesAc1027DefaultLayerProfile()
                                  || canonicalSource
                                  || m_dxfLayerMaterialState.plotActive
                                  || callerDefaultPlotProfile)
                                 ? "DICTIONARYWDFLT" : "ACDBDICTIONARYWDFLT",
                             m_extensionDictionaryWithDefaultHandles.size())
            && registerClass("ACDBPLACEHOLDER", "ACDBPLACEHOLDER", nullptr,
                             m_extensionPlaceholderHandles.size());
    }

bool dx_iface::registerDxfProxyEntityClasses(DRW::Version v,
        std::vector<DRW_Class>& classes) {
        m_dwgProxyEntityClassIdToOutput.clear();
        if (!cData->dwgProxyEntityPresent)
            return true;
        if (cData->sourceFormat != dx_source_format::DWG
            || !cData->dataStorageSections.empty()
            || cData->sourceVersion != v || v < DRW::AC1018
            || cData->dwgClassCoverage.m_status
                != DRW_DwgClassCoverageStatus::FinalizedComplete
            || !cData->dwgClassCoverage.m_complete)
            return false;

        std::map<std::uint32_t, std::size_t> instanceCounts;
        std::unordered_set<const DRW_Entity*> seenEntities;
        std::size_t proxyCount = 0u;
        const auto collect = [&instanceCounts, &seenEntities, &proxyCount](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr || entity->eType != DRW::PROXYENTITY)
                    continue;
                if (!seenEntities.insert(entity).second
                    || typeid(*entity) != typeid(DRW_ProxyEntity))
                    return false;
                const auto* proxy =
                    static_cast<const DRW_ProxyEntity*>(entity);
                if (!proxy->m_hasProxyClassId || proxy->m_proxyClassId < 500)
                    return false;
                const std::uint32_t sourceClassId =
                    static_cast<std::uint32_t>(proxy->m_proxyClassId);
                auto& count = instanceCounts[sourceClassId];
                if (count == static_cast<std::size_t>(
                                 std::numeric_limits<int>::max()))
                    return false;
                ++count;
                ++proxyCount;
            }
            return true;
        };
        try {
            if ((cData->mBlock != nullptr
                 && !collect(cData->mBlock->ent)))
                return false;
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block != nullptr && !collect(block->ent))
                    return false;
            }
            if (proxyCount == 0u)
                return false;

            std::unordered_set<std::string> outputClassNames;
            outputClassNames.reserve(instanceCounts.size());
            for (const auto& selected : instanceCounts) {
                const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
                std::size_t matches = 0u;
                for (const DRW_DwgClassCoverageEntry& entry :
                     cData->dwgClassCoverage.m_entries) {
                    if (entry.m_classNumber != selected.first)
                        continue;
                    sourceClass = &entry;
                    ++matches;
                }
                if (matches != 1u || sourceClass == nullptr
                    || sourceClass->m_state
                        != DRW_DwgClassCoverageState::Published
                    || sourceClass->m_reason
                        != DRW_DwgClassCoverageReason::None
                    || sourceClass->m_classNumber < 500u
                    || sourceClass->m_streamOrdinal
                        > std::numeric_limits<std::uint64_t>::max() - 500u
                    || 500u + sourceClass->m_streamOrdinal
                        != sourceClass->m_classNumber
                    || sourceClass->m_entityFlag != 1
                    || sourceClass->m_proxyFlag < 0
                    || sourceClass->m_proxyFlag
                        > std::numeric_limits<std::uint16_t>::max()
                    || sourceClass->m_wasAProxyFlag < 0
                    || sourceClass->m_wasAProxyFlag > 1
                    || sourceClass->m_instanceCount
                        != static_cast<std::int32_t>(selected.second)
                    || sourceClass->m_className.empty()
                    || sourceClass->m_appName.empty())
                    return false;

                const std::string className =
                    layoutSymbolKey(sourceClass->m_className);
                if (className.empty()
                    || !outputClassNames.insert(className).second)
                    return false;
                for (const DRW_Class& existing : classes) {
                    if (layoutSymbolKey(existing.className) == className
                        || (!sourceClass->m_recordName.empty()
                            && layoutSymbolKey(existing.recName)
                                == layoutSymbolKey(
                                    sourceClass->m_recordName)))
                        return false;
                }
                if (classes.size() >= DRW::kMaxDxfClasses
                    || classes.size()
                        > static_cast<std::size_t>(
                              std::numeric_limits<std::int32_t>::max()
                                  - 500))
                    return false;

                DRW_Class outputClass;
                outputClass.recName = sourceClass->m_recordName;
                outputClass.className = sourceClass->m_className;
                outputClass.appName = sourceClass->m_appName;
                outputClass.proxyFlag = sourceClass->m_proxyFlag;
                outputClass.instanceCount =
                    static_cast<int>(selected.second);
                outputClass.wasaProxyFlag = sourceClass->m_wasAProxyFlag;
                outputClass.entityFlag = sourceClass->m_entityFlag;
                outputClass.classNum = sourceClass->m_classNumber;
                outputClass.entityFlagRaw = sourceClass->m_entityFlagRaw;
                const std::uint32_t outputClassId =
                    500u + static_cast<std::uint32_t>(classes.size());
                classes.push_back(std::move(outputClass));
                if (!m_dwgProxyEntityClassIdToOutput.emplace(
                        selected.first, outputClassId).second)
                    return false;
            }
        } catch (...) {
            m_dwgProxyEntityClassIdToOutput.clear();
            return false;
        }
        return true;
    }

bool dx_iface::registerDxfLayoutClass(DRW::Version v,
        std::vector<DRW_Class>& classes) {
        if (v < DRW::AC1015 || cData->layouts.empty()
            || !cData->hasNamedObjectDictionary)
            return true;
        const bool emitsLayouts = std::any_of(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle != 0u
                    && asciiIdentifierEquals(entry.m_name, "ACAD_LAYOUT");
            });
        if (!emitsLayouts)
            return true;
        bool found = false;
        for (const DRW_Class& candidate : classes) {
            const bool record = sameAsciiName(candidate.recName, "LAYOUT");
            const bool type = sameAsciiName(candidate.className, "AcDbLayout");
            if (!record && !type)
                continue;
            if (!record || !type || found || candidate.entityFlag != 0)
                return false;
            found = true;
        }
        if (found)
            return true;
        if (classes.size() >= DRW::kMaxDxfClasses
            || cData->layouts.size() > static_cast<std::size_t>(
                std::numeric_limits<int>::max()))
            return false;
        DRW_Class layoutClass;
        if (!dxfRW::dxfClassForRecordName("LAYOUT", layoutClass))
            return false;
        layoutClass.instanceCount = static_cast<int>(cData->layouts.size());
        classes.push_back(std::move(layoutClass));
        return true;
    }

bool dx_iface::prepareDxfExportHandleRemap(
        const DRW_Dictionary* sourceImageDictionary,
        const std::vector<DRW_AssociativeObject>* associativeSourceObjects) {
    std::map<std::uint32_t, std::uint32_t> handleRemap;
    const auto registerRemap = [&handleRemap](std::uint32_t source,
                                               std::uint32_t emitted) {
        if (source == 0 || emitted == 0)
            return false;
        const auto inserted = handleRemap.emplace(source, emitted);
        return inserted.second || inserted.first->second == emitted;
    };
    if (cData->hasNamedObjectDictionary
        && cData->namedObjectDictionary.handle != 0
        && cData->namedObjectDictionary.handle != 0xCu
        && !registerRemap(cData->namedObjectDictionary.handle, 0xCu)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    // The canonical GROUP dictionary is regenerated as D, not serialized as
    // an ordinary source dictionary. Keep every reference and its explicit
    // emitted-identity declaration in that same namespace.
    std::uint32_t sourceGroupDictionary = 0u;
    if (!validateNamedObjectRootForExport(*cData, "ACAD_GROUP")) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    if (cData->hasNamedObjectDictionary) {
        for (const auto& entry : cData->namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) == "ACAD_GROUP")
                sourceGroupDictionary = entry.m_handle;
        }
    }
    if ((sourceGroupDictionary != 0u
            && !registerRemap(sourceGroupDictionary, 0xDu))
        || !dxfW->setGeneratedDictionarySourceHandles(
            cData->hasNamedObjectDictionary ? cData->namedObjectDictionary.handle : 0u,
            sourceGroupDictionary)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    if (cData->hasNamedObjectDictionary) {
        const DRW_Dictionary* groupDictionary = nullptr;
        if (sourceGroupDictionary != 0u) {
            const auto source = std::find_if(cData->dictionaries.begin(), cData->dictionaries.end(),
                [sourceGroupDictionary](const DRW_Dictionary& value) {
                    return value.handle == sourceGroupDictionary;
                });
            if (source == cData->dictionaries.end()) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            groupDictionary = &*source;
        }
        // Keep source ownership intact for callbacks/finalization. Only these
        // two generated records need bounded writer-owned metadata copies;
        // graph-entry selection remains the existing export projection below.
        std::size_t nodBytes = 0u, groupBytes = 0u, imageBytes = 0u;
        std::size_t nodItems = 0u, groupItems = 0u, imageItems = 0u;
        if (!estimateDictionaryTypedBytes(cData->namedObjectDictionary, nodBytes, nodItems)
            || (groupDictionary && !estimateDictionaryTypedBytes(*groupDictionary, groupBytes, groupItems))
            || (sourceImageDictionary && !estimateDictionaryTypedBytes(*sourceImageDictionary, imageBytes, imageItems))
            || nodBytes > kMaxAdapterDictionaryTypedRetainedBytes
            || groupBytes > kMaxAdapterDictionaryTypedRetainedBytes - nodBytes
            || imageBytes > kMaxAdapterDictionaryTypedRetainedBytes - nodBytes - groupBytes
            || nodItems > kMaxAdapterDictionaryTypedEntries
            || groupItems > kMaxAdapterDictionaryTypedEntries - nodItems
            || imageItems > kMaxAdapterDictionaryTypedEntries - nodItems - groupItems) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        try {
            if (!dxfW->setGeneratedDictionarySourceRecords(
                    std::make_unique<DRW_Dictionary>(cData->namedObjectDictionary),
                    groupDictionary ? std::make_unique<DRW_Dictionary>(*groupDictionary) : nullptr,
                    sourceImageDictionary ? std::make_unique<DRW_Dictionary>(*sourceImageDictionary) : nullptr,
                    cData->importGeneration)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        } catch (...) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    const auto remapFixedCollision = [&](std::uint32_t handle) {
        if (!isFixedDxfHandle(handle))
            return true;
        const auto existing = handleRemap.find(handle);
        if (existing != handleRemap.end())
            return true;
        const std::uint32_t replacement = dxfW->allocHandle();
        if (replacement == 0 || !dxfW->reserveHandle(replacement)
            || !registerRemap(handle, replacement))
            return false;
        return true;
    };
    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
        if (!remapFixedCollision(dictionary.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const auto& definition : cData->underlayDefinitions) {
        if (definition.first.first != cData->importGeneration)
            continue;
        if (!remapFixedCollision(definition.first.second)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
        if (!remapFixedCollision(object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_SpatialFilter& filter : cData->spatialFilters) {
        if (!remapFixedCollision(filter.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle :
         m_extensionDictionaryWithDefaultHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionPlaceholderHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_Layout& layout : cData->layouts) {
        if (!remapFixedCollision(layout.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_PlotSettings& settings : cData->plotSettings) {
        if (!remapFixedCollision(settings.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_Section& section : cData->sectionRecords) {
        if (!remapFixedCollision(section.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_UCS& ucs : cData->ucsList) {
        if (!remapFixedCollision(ucs.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionDictionaryHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExDefinitionHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExReactorHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicDefinitionHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicReactorHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionXRecordHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionDictionaryVarHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionScaleHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_VisualStyle& style : cData->visualStyles) {
        if (!remapFixedCollision(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_SortEntsTable& table : cData->sortEntsTables) {
        if (!remapFixedCollision(table.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMLineStyleHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMLeaderStyleHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionRenderSettingsHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_backgroundHandlesToWrite) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_sunHandlesToWrite) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_liveSectionHandlesToWrite) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_dxfMaterialHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMaterialHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if (associativeSourceObjects != nullptr) {
        for (const DRW_AssociativeObject& object :
             *associativeSourceObjects) {
            const std::uint32_t sourceHandle = object.handle;
            // Store an explicit source->planned identity for every admitted
            // associative record. Fixed structural collisions receive a
            // replacement; noncolliding identities remain stable.
            if (handleRemap.count(sourceHandle) != 0u
                || !remapFixedCollision(sourceHandle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            const auto planned = handleRemap.find(sourceHandle);
            if (planned == handleRemap.end()
                && !registerRemap(sourceHandle, sourceHandle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    std::unordered_set<std::uint32_t> rawEntityHandles;
    const auto reserveRawEntities = [this, &rawEntityHandles](
            const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        std::size_t previousIndex = 0;
        bool first = true;
        for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
            const DRW_RawDxfObject& entity = event.record;
            if (event.typedEntityIndex > block->ent.size()
                || (!first && event.typedEntityIndex < previousIndex)
                || entity.handle == 0 || entity.handle == DRW::NoHandle
                || isFixedDxfHandle(entity.handle)
                || !rawEntityHandles.insert(entity.handle).second
                || dxfW->isReservedHandle(entity.handle)
                || !dxfW->reserveHandle(entity.handle))
                return false;
            first = false;
            previousIndex = event.typedEntityIndex;
        }
        return true;
    };
    if (!reserveRawEntities(cData->mBlock)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (!reserveRawEntities(block)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }

    if (!rawEntityHandles.empty()) {
        const auto inspectTypedEntityCollisions = [&rawEntityHandles](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity != nullptr && entity->handle != 0
                    && entity->handle != DRW::NoHandle
                    && rawEntityHandles.count(entity->handle) != 0u)
                    return false;
            }
            return true;
        };
        if ((cData->mBlock != nullptr
                && !inspectTypedEntityCollisions(cData->mBlock->ent))) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr
                && !inspectTypedEntityCollisions(block->ent)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    std::unordered_set<std::uint32_t>().swap(rawEntityHandles);
    dxfW->setHandleRemap(std::move(handleRemap));
    return true;
}

bool dx_iface::prepareDxfExportClassAndMaterialOutput(
        DRW::Version v, bool debug, bool requireResolvedOwners,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        bool& appendedAcdsDataSection,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    std::string associativeClassFailureDetail;



    // Append only: proxy group 91 refers to an existing CLASS ordinal.
    // Preserve a supplied LAYOUT row verbatim, including its application and
    // proxy metadata. Only synthesize the documented default when the rooted
    // layout graph will actually be written and no matching row exists.

    std::vector<DRW_Block_Record> sourceBlockRecords;
    sourceBlockRecords.reserve(cData->blockRecords.size());
    for (const DRW_Block_Record& record : cData->blockRecords) {
        const auto projection =
            m_sortDictionaryOutputs.find(record.xDictHandle);
        if (projection == m_sortDictionaryOutputs.end())
            continue;
        if (projection->second.m_entries.empty()) {
            const bool emptyNoOpDictionary = std::any_of(
                m_dwgOmittedSortEntsOutputSources.begin(),
                m_dwgOmittedSortEntsOutputSources.end(),
                [&record](const auto& item) {
                    return item.second.ownerBlock.handle == record.handle
                        && item.second.ownerDictionary.handle
                            == record.xDictHandle
                        && item.second.projectedOwnerDictionary
                               .m_entries.empty();
                });
            if (emptyNoOpDictionary)
                selectedBlockRecordXdicts[record.handle] =
                    record.xDictHandle;
            else
                selectedBlockRecordXdicts.erase(record.handle);
        } else {
            selectedBlockRecordXdicts[record.handle] = record.xDictHandle;
        }
    }
    for (const auto& selected : selectedBlockRecordXdicts) {
        const DRW_Block_Record* sourceRecord = nullptr;
        std::size_t matches = 0u;
        for (const DRW_Block_Record& candidate : cData->blockRecords) {
            if (candidate.handle != selected.first)
                continue;
            sourceRecord = &candidate;
            ++matches;
        }
        if (matches != 1u || sourceRecord == nullptr
            || (sourceRecord->xDictHandle != 0u
                && sourceRecord->xDictHandle != selected.second)) {
            reportPreflightFailure(
                "selected BLOCK_RECORD XDICTIONARY owner identity is missing or ambiguous");
            return false;
        }
    }
    for (const DRW_Block_Record& source : cData->blockRecords) {
        // The codec's source-identity planner reads only these four fields.
        // Avoid deep-copying parser-only BLOCK_RECORD payloads such as the
        // preview bitmap, DWG INSERT index, and table-entry auxiliary data.
        DRW_Block_Record identity;
        identity.handle = source.handle;
        identity.name = source.name;
        identity.layoutHandle = source.layoutHandle;
        identity.xDictHandle = source.xDictHandle;
        const auto selected = selectedBlockRecordXdicts.find(source.handle);
        if (selected != selectedBlockRecordXdicts.end())
            identity.xDictHandle = selected->second;
        sourceBlockRecords.push_back(std::move(identity));
    }
    std::string blockLayoutProjectionFailure;
    if (!projectLegacyOutputBlockLayouts(v, sourceBlockRecords,
                                         blockLayoutProjectionFailure)) {
        reportPreflightFailure(blockLayoutProjectionFailure);
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (block == nullptr || block->parentHandle == DRW::NoHandle)
            continue;
        // DWG currently delivers the record identity on BLOCK.parentHandle.
        // Keep that structural alias without inventing missing table metadata.
        DRW_Block_Record identity;
        identity.handle = block->parentHandle;
        identity.name = block->name;
        sourceBlockRecords.push_back(std::move(identity));
    }
    std::unordered_set<std::uint32_t> sortOwners(
        m_sortOwnerHandles.begin(), m_sortOwnerHandles.end());
    for (DRW_Block_Record& record : sourceBlockRecords) {
        const auto selected = selectedBlockRecordXdicts.find(record.handle);
        if (selected != selectedBlockRecordXdicts.end())
            record.xDictHandle = selected->second;
        else if (sortOwners.count(record.handle) == 0)
            record.xDictHandle = 0;
    }
    std::unordered_set<std::uint32_t>().swap(sortOwners);
    dxfW->setSourceBlockRecords(std::move(sourceBlockRecords),
                                requireResolvedOwners);
    std::vector<DRW_LType> lineTypes;
    lineTypes.reserve(3u);
    const auto isCanonicalLineTypeName = [](const std::string& name) {
        const auto matches = [&name](const char* expected) {
            std::size_t length = 0;
            while (expected[length] != '\0')
                ++length;
            if (name.size() != length)
                return false;
            for (std::size_t index = 0; index < length; ++index) {
                unsigned char actual = static_cast<unsigned char>(name[index]);
                if (actual >= 'a' && actual <= 'z')
                    actual = static_cast<unsigned char>(actual - 'a' + 'A');
                if (actual != static_cast<unsigned char>(expected[index]))
                    return false;
            }
            return true;
        };
        return matches("BYBLOCK") || matches("BYLAYER")
            || matches("CONTINUOUS");
    };
    for (const DRW_LType& source : cData->lineTypes) {
        if (!isCanonicalLineTypeName(source.name))
            continue;
        // Use the base copy contract: extData owns raw pointers and must be
        // cloned, not assigned as a plain vector. The codec only needs the
        // table-entry metadata and the description, not linetype pattern or
        // parser payloads. Descriptions can then be emitted with the
        // mandatory rows before the callback runs.
        DRW_LType metadata;
        static_cast<DRW_TableEntry&>(metadata) =
            static_cast<const DRW_TableEntry&>(source);
        metadata.desc = source.desc;
        lineTypes.push_back(std::move(metadata));
    }
    dxfW->setCanonicalLineTypeMetadata(std::move(lineTypes));
    std::vector<DRW_RawDxfSection> projectedRawDxfSections;
    if (!appendAcdsDataSection(*cData, v, cData->rawDxfSections,
                               projectedRawDxfSections,
                               appendedAcdsDataSection, debug)) {
        reportPreflightFailure("ACDS DataStorage projection");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    std::vector<std::uint32_t> referencedMaterials;
    if (cData->sourceFormat == dx_source_format::DXF) {
        std::string materialGraphFailure;
        std::map<std::uint32_t,UTF8STRING> materialNames;
        for(const auto& source:m_dxfMaterialWriteSources)materialNames.emplace(source.raw.handle,source.outputName);
        if (!configureDxfMaterialDictionary(
                *cData, v, materialDictionaries, materialRootEntries,
                m_dxfMaterialHandles, materialGraphFailure, &materialNames)) {
            reportPreflightFailure(
                "ACAD_MATERIAL graph closure: " + materialGraphFailure);
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    bool hasAc1021InlineSabSource = false;
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1021) {
        const auto inspectInlineSab = [&hasAc1021InlineSabSource](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity != nullptr && entity->eType == DRW::E3DSOLID
                    && !static_cast<const DRW_ModelerGeometry*>(entity)
                            ->m_dwgAcisPayload.empty()) {
                    hasAc1021InlineSabSource = true;
                    return;
                }
            }
        };
        inspectInlineSab(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != cData->mBlock)
                inspectInlineSab(block);
        }
    }
    if (!cData->dataStorageSections.empty() || hasAc1021InlineSabSource) {
        const auto failAcdsExport = [&]() {
            delete dxfW;
            dxfW = nullptr;
            return false;
        };
        const bool hasTypedAcdsObjects =
            !cData->acshHistoryObjects.empty()
            || !cData->evaluationGraphs.empty();
        const bool ac1024AcdsOpaqueProxyProfile =
            cData->sourceFormat == dx_source_format::DWG
            && cData->sourceVersion == DRW::AC1024
            && v == DRW::AC1027
            && !cData->acdsHistoryDwgFrames.empty();
        if (ac1024AcdsOpaqueProxyProfile) {
            if (!collectAc1024AcdsOpaqueProxyObjects(
                    *cData, m_acdsHistoryObjects, referencedMaterials,
                    debug)) {
                reportPreflightFailure(
                    "AC1024 ACSH opaque-proxy source/graph closure");
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        } else if (hasTypedAcdsObjects) {
            if (!collectAcdsTypedPrimitiveHistoryObjects(
                    *cData, m_acdsTypedHistoryObjects,
                    m_acdsTypedEvaluationGraphs, referencedMaterials,
                    debug)) {
                reportPreflightFailure("ACDS typed primitive history closure");
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        } else if (!collectAcdsHistoryProxyObjects(
                       *cData, m_acdsHistoryObjects, referencedMaterials,
                       debug)) {
            reportPreflightFailure("ACDS modeler/history proxy closure");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        if (!configureAcdsMaterialDictionary(
                *cData, referencedMaterials, materialDictionaries,
                materialRootEntries, m_acdsMaterialHandles)) {
            reportPreflightFailure("ACDS material dictionary closure");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        // History collectors use this list only to close the material graph;
        // the configured dictionaries/handles now own the writer plan.
        std::vector<std::uint32_t>().swap(referencedMaterials);
        if (!m_acdsTypedHistoryObjects.empty()) {
            // Native custom objects use their record names directly. They do
            // not carry the proxy-only group-91 class ordinal.
            std::map<std::string, int> classInstanceCounts;
            for (const DRW_RawDxfObject& object :
                 m_acdsTypedHistoryObjects) {
                if (object.name.empty() || object.handle == 0) {
                    reportPreflightFailure("ACDS typed object class metadata");
                    return failAcdsExport();
                }
                ++classInstanceCounts[object.name];
            }
            if (m_acdsTypedEvaluationGraphs.size()
                > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                return failAcdsExport();
            }
            if (!m_acdsTypedEvaluationGraphs.empty()) {
                classInstanceCounts["ACAD_EVALUATION_GRAPH"] =
                    static_cast<int>(m_acdsTypedEvaluationGraphs.size());
            }
            if (m_acdsMaterialHandles.size()
                > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                return failAcdsExport();
            }
            if (!m_acdsMaterialHandles.empty())
                classInstanceCounts["MATERIAL"] =
                    static_cast<int>(m_acdsMaterialHandles.size());

            std::vector<DRW_Class> classes;
            static const char* supportedTypedClasses[] = {
                "ACSH_HISTORY_CLASS", "ACAD_EVALUATION_GRAPH",
                "ACSH_BOX_CLASS", "ACSH_TORUS_CLASS", "MATERIAL"};
            for (const char* name : supportedTypedClasses) {
                const auto count = classInstanceCounts.find(name);
                if (count == classInstanceCounts.end())
                    continue;
                DRW_Class cls;
                if (!dxfRW::dxfClassForRecordName(name, cls))
                    return failAcdsExport();
                cls.instanceCount = count->second;
                cls.wasaProxyFlag = 0;
                classes.push_back(std::move(cls));
            }
            if (!registerDxfMeshClass(v, classes)
                || !registerDxfMLeaderStyleClass(classes)
                || !registerDxfNamedResourceClasses(classes)
                || !registerDxfDictionaryDefaultClasses(classes)
                || !registerDxfSunClass(classes)
                || !registerDxfAssociativeClasses(classes, associativeClassFailureDetail)
                || !registerDxfLayoutClass(v, classes))
                return failAcdsExport();
            dxfW->setDxfClasses(std::move(classes));
        } else {
        // DXF proxy group 91 indexes CLASSES from 500. Rebuild the class table
        // in source CLASSES order and bind every rewritten proxy ordinal to
        // the exact source class row that supplied its opaque body.
        std::map<std::uint32_t, std::size_t> classInstanceCounts;
        std::map<std::uint32_t, const DRW_DwgClassCoverageEntry*>
            sourceClassRows;
        for (DRW_RawDxfObject& object : m_acdsHistoryObjects) {
            std::size_t classIdCount = 0;
            std::uint32_t sourceClassId = 0;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() != 91)
                    continue;
                ++classIdCount;
                if (group.type() != DRW_Variant::INTEGER
                || group.i_val() < 0) {
                    return failAcdsExport();
                }
                sourceClassId = static_cast<std::uint32_t>(group.i_val());
            }
            if (classIdCount != 1u)
                return failAcdsExport();
            const DRW_DwgClassCoverageEntry* classEntry = nullptr;
            for (const DRW_DwgClassCoverageEntry& entry :
                 cData->dwgClassCoverage.m_entries) {
                if (entry.m_classNumber != sourceClassId)
                    continue;
                if (classEntry != nullptr) {
                    classEntry = nullptr;
                    break;
                }
                classEntry = &entry;
            }
            if (classEntry == nullptr
                || classEntry->m_classNumber != sourceClassId) {
                return failAcdsExport();
            }
            const auto inserted = sourceClassRows.emplace(
                sourceClassId, classEntry);
            if (!inserted.second && inserted.first->second != classEntry) {
                return failAcdsExport();
            }
            ++classInstanceCounts[sourceClassId];
        }

        std::vector<DRW_Class> classes;
        std::unordered_map<std::uint32_t, std::int32_t> outputClassIds;
        std::set<std::string> outputClassNames;
        for (const DRW_DwgClassCoverageEntry& sourceClass :
             cData->dwgClassCoverage.m_entries) {
            const auto count = classInstanceCounts.find(
                sourceClass.m_classNumber);
            if (count == classInstanceCounts.end())
                continue;
            const auto sourceRow = sourceClassRows.find(
                sourceClass.m_classNumber);
            const bool persistentSubentManager =
                sourceClass.m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
                || sourceClass.m_recordName == "ACDBPERSSUBENTMANAGER";
            const bool managerClassCountProfile =
                persistentSubentManager && sourceClass.m_instanceCount == 1
                && count->second == 1u;
            if (sourceRow == sourceClassRows.end()
                || sourceRow->second != &sourceClass
                || (!managerClassCountProfile
                    && count->second
                        != static_cast<std::size_t>(sourceClass.m_instanceCount))
                || outputClassNames.insert(sourceClass.m_recordName).second
                    == false
                || classes.size() >= DRW::kMaxDxfClasses
                || classes.size() > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max() - 500))
                return failAcdsExport();
            DRW_Class cls;
            if (count->second
                > static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
                return failAcdsExport();
            int outputInstanceCount = static_cast<int>(count->second);
            if (managerClassCountProfile) {
                // Match the measured ODA CLASS row for the two manager
                // profiles; the source-row count remains 1.
                outputInstanceCount = 2;
            }
            if (!makeAc1024OpaqueProxyDxfClass(
                    sourceClass, outputInstanceCount, cls))
                return failAcdsExport();
            outputClassIds.emplace(sourceClass.m_classNumber,
                static_cast<std::int32_t>(500u + classes.size()));
            classes.push_back(std::move(cls));
        }
        if (!m_acdsMaterialHandles.empty()) {
            DRW_Class cls;
            if (!dxfRW::dxfClassForRecordName("MATERIAL", cls)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            cls.instanceCount = static_cast<int>(m_acdsMaterialHandles.size());
            cls.wasaProxyFlag = 0;
            classes.push_back(std::move(cls));
        }
        for (DRW_RawDxfObject& object : m_acdsHistoryObjects) {
            std::size_t classIdGroupIndex = object.groups.size();
            std::uint32_t sourceClassId = 0;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() == 91) {
                    classIdGroupIndex = index;
                    break;
                }
            }
            if (classIdGroupIndex == object.groups.size())
                return failAcdsExport();
            const DRW_Variant& sourceIdGroup =
                object.groups[classIdGroupIndex];
            if (sourceIdGroup.type() != DRW_Variant::INTEGER
                || sourceIdGroup.i_val() < 500)
                return failAcdsExport();
            sourceClassId = static_cast<std::uint32_t>(
                sourceIdGroup.i_val());
            const auto outputId = outputClassIds.find(sourceClassId);
            if (outputId == outputClassIds.end())
                return failAcdsExport();
            object.groups[classIdGroupIndex].addInt(91, outputId->second);
        }
        if (!registerDxfMeshClass(v, classes)
            || !registerDxfMLeaderStyleClass(classes)
            || !registerDxfNamedResourceClasses(classes)
            || !registerDxfDictionaryDefaultClasses(classes)
            || !registerDxfAssociativeClasses(classes, associativeClassFailureDetail)
            || !registerDxfLayoutClass(v, classes))
            return failAcdsExport();
        dxfW->setDxfClasses(std::move(classes));
        }
    } else {
        std::vector<DRW_Class> classes = cData->dxfClasses;
        if (!cData->evaluationGraphs.empty()) {
            const auto isEvaluationGraphClass = [](const DRW_Class& cls) {
                return cls.recName == "EVALUATION_GRAPH"
                    || cls.recName == "EVALUATIONGRAPH"
                    || cls.recName == "ACDBEVALGRAPH"
                    || cls.recName == "ACAD_EVALUATION_GRAPH";
            };
            classes.erase(
                std::remove_if(classes.begin(), classes.end(),
                               isEvaluationGraphClass),
                classes.end());
            DRW_Class evaluationGraphClass;
            if (!dxfRW::dxfClassForRecordName(
                    "ACAD_EVALUATION_GRAPH", evaluationGraphClass)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            if (cData->evaluationGraphs.size()
                > static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            evaluationGraphClass.instanceCount = static_cast<int>(
                cData->evaluationGraphs.size());
            classes.push_back(std::move(evaluationGraphClass));
        }
        if (!cData->dynamicBlockObjects.empty()) {
            std::map<std::string,
                     std::pair<DRW_Class, std::size_t>> instanceCounts;
            for (const DRW_DynamicBlockObject& object :
                 cData->dynamicBlockObjects) {
                DRW_Class dynamicClass;
                if (!dxfRW::dxfClassForRecordName(
                        object.m_recordName, dynamicClass)
                    || !sameAsciiName(dynamicClass.recName,
                                      object.m_recordName)) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                const std::string key = layoutSymbolKey(
                    dynamicClass.recName);
                auto instance = instanceCounts.emplace(
                    key, std::make_pair(dynamicClass, 0u));
                if (!instance.second
                    && (!sameAsciiName(instance.first->second.first.recName,
                                       dynamicClass.recName)
                        || !sameAsciiName(instance.first->second.first.className,
                                          dynamicClass.className)
                        || !sameAsciiName(instance.first->second.first.appName,
                                          dynamicClass.appName))) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                if (instance.first->second.second
                    == (std::numeric_limits<std::size_t>::max)()) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                ++instance.first->second.second;
            }
            const auto isDynamicBlockClass = [&instanceCounts](
                    const DRW_Class& cls) {
                return std::any_of(instanceCounts.begin(),
                    instanceCounts.end(), [&cls](const auto& instance) {
                        return sameAsciiName(
                                   cls.recName,
                                   instance.second.first.recName)
                            || sameAsciiName(
                                   cls.className,
                                   instance.second.first.className);
                    });
            };
            classes.erase(
                std::remove_if(classes.begin(), classes.end(),
                               isDynamicBlockClass),
                classes.end());
            for (const auto& instance : instanceCounts) {
                if (instance.second.second > static_cast<std::size_t>(
                        std::numeric_limits<int>::max())) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                DRW_Class dynamicClass = instance.second.first;
                dynamicClass.instanceCount = static_cast<int>(
                    instance.second.second);
                dynamicClass.wasaProxyFlag = 0;
                classes.push_back(std::move(dynamicClass));
            }
        }
        if (!m_extensionBlockRepresentationDataHandles.empty()) {
            if (m_extensionBlockRepresentationDataHandles.size()
                > static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            classes.erase(
                std::remove_if(classes.begin(), classes.end(),
                    [](const DRW_Class& cls) {
                        return sameAsciiName(
                                   cls.recName,
                                   "ACDB_BLOCKREPRESENTATION_DATA")
                            || sameAsciiName(
                                   cls.className,
                                   "AcDbBlockRepresentationData");
                    }),
                classes.end());
            DRW_Class blockRepresentationClass;
            if (!dxfRW::dxfClassForRecordName(
                    "ACDB_BLOCKREPRESENTATION_DATA",
                    blockRepresentationClass)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            blockRepresentationClass.instanceCount = static_cast<int>(
                m_extensionBlockRepresentationDataHandles.size());
            blockRepresentationClass.wasaProxyFlag = 0;
            classes.push_back(std::move(blockRepresentationClass));
        }
        const auto rejectClassRegistration = [this, &reportPreflightFailure](
                const std::string& reason) {
            reportPreflightFailure(reason);
            delete dxfW;
            dxfW = nullptr;
            return false;
        };
        if (!registerDxfMeshClass(v, classes))
            return rejectClassRegistration("AcDbSubDMesh CLASS metadata");
        if (!registerDxfMLeaderStyleClass(classes))
            return rejectClassRegistration("AcDbMLeaderStyle CLASS metadata");
        if (!registerDxfNamedResourceClasses(classes))
            return rejectClassRegistration("named-resource CLASS metadata");
        if (!registerDxfDictionaryDefaultClasses(classes))
            return rejectClassRegistration(
                "dictionary-default CLASS metadata");
        if (!registerDxfSunClass(classes))
            return rejectClassRegistration("SUN CLASS metadata");
        if (!registerDxfAssociativeClasses(classes, associativeClassFailureDetail)) {
            std::string reason = "associative CLASS metadata";
            if (!associativeClassFailureDetail.empty()) {
                reason += ": ";
                reason += associativeClassFailureDetail;
            }
            return rejectClassRegistration(reason);
        }
        if (!registerDxfProxyEntityClasses(v, classes))
            return rejectClassRegistration(
                "ACAD_PROXY_ENTITY source class ordinals or instances");
        if (!registerDxfLayoutClass(v, classes))
            return rejectClassRegistration("LAYOUT CLASS metadata");
        if (!appendLegacyEmptyClasses(classes))
            return rejectClassRegistration("legacy empty CLASS source metadata");
        if (!m_dwgIdBufferState.outputs.empty()) classes.push_back(m_dwgIdBufferState.outputClass);
        dxfW->setDxfClasses(std::move(classes));
    }
    if (appendedAcdsDataSection)
        dxfW->setRawDxfSections(std::move(projectedRawDxfSections));
    if (debug) {
        dxfW->setDebug(DRW::DebugLevel::Debug);
    }
    return true;
}

bool dx_iface::prepareDxfExportRootDictionaryOutput(
        DRW::Version v, bool debug, bool requireResolvedOwners,
        dx_iface::DxfExportPreflightState& preflightState,
        const DRW_Dictionary* sourceImageDictionary,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries) {
    std::vector<std::pair<std::string, std::string>> rootEntries =
        std::move(materialRootEntries);
    std::set<std::uint32_t> underlayDictionaryHandles;
    if (!UnderlayOutputPlan::prepareGraph(*cData, *dxfW,
            m_underlayDefinitionKeysToWrite, underlayDictionaryHandles)) {
        if (debug || requireResolvedOwners)
            std::cerr << "DXF export rejected incomplete UNDERLAY definition graph\n";
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    for (auto& entry : rootEntries) {
        if (layoutSymbolKey(entry.first) != "ACAD_MATERIAL")
            continue;
        if (entry.second.empty() || entry.second.size() > 8u) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint64_t sourceHandle = 0;
        const auto parsed = std::from_chars(
            entry.second.data(), entry.second.data() + entry.second.size(),
            sourceHandle, 16);
        if (parsed.ec != std::errc{}
            || parsed.ptr != entry.second.data() + entry.second.size()
            || sourceHandle == 0
            || sourceHandle > std::numeric_limits<std::uint32_t>::max()) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle = static_cast<std::uint32_t>(sourceHandle);
        emittedHandle = dxfW->remapHandle(emittedHandle);
        entry.second = dxfW->toHexStrHandle(emittedHandle);
    }
    std::unordered_set<std::string> rootEntryNames;
    for (const auto& entry : rootEntries) {
        if (!rootEntryNames.insert(layoutSymbolKey(entry.first)).second) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    const bool hasBackgroundRootEntries = !backgroundRootEntries.empty();
    for (const auto& entry : backgroundRootEntries) {
        const std::string key = layoutSymbolKey(entry.first);
        if (!rootEntryNames.insert(key).second) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle = entry.second;
        emittedHandle = dxfW->remapHandle(emittedHandle);
        rootEntries.emplace_back(
            entry.first, dxfW->toHexStrHandle(emittedHandle));
    }
    std::vector<std::pair<std::string, std::uint32_t>>().swap(
        backgroundRootEntries);
    const bool fieldListEmissionReady = !cData->fieldLists.empty()
        && hasTableContentFieldOutputProfile(*cData, v);
    if (preflightState.hasFieldCarriers && !fieldListEmissionReady
        && (debug || requireResolvedOwners))
        std::cerr << "DXF export FIELDLIST profile is not closed for output\n";
    if (cData->hasNamedObjectDictionary) {
        for (const DRW_Dictionary::Entry& sourceEntry :
             cData->namedObjectDictionary.m_entries) {
            const std::string key = layoutSymbolKey(sourceEntry.m_name);
            if (hasBackgroundRootEntries
                && key == "ACAD_BACKGROUND")
                continue;
            if (cData->sourceFormat == dx_source_format::DWG
                && ((key == "ACAD_RENDER_GLOBAL" && sourceEntry.m_handle == 0x237u)
                    || (key == "ACAD_RENDER_ACTIVE_SETTINGS" && sourceEntry.m_handle == 0x1CCu))
                && std::find(m_extensionRenderSettingsHandles.begin(), m_extensionRenderSettingsHandles.end(),
                             sourceEntry.m_handle) != m_extensionRenderSettingsHandles.end()) {
                const auto emitted = dxfW->remapHandle(sourceEntry.m_handle);
                if (emitted == 0u || emitted == DRW::NoHandle || !rootEntryNames.insert(key).second) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                rootEntries.emplace_back(sourceEntry.m_name, dxfW->toHexStrHandle(emitted));
                continue;
            }
            if (key == "ACAD_LAYOUT" || key == "ACAD_GROUP"
                || (key == "ACAD_IMAGE_DICT" && sourceImageDictionary))
                continue;

            if (key == "ACAD_MATERIAL"
                && rootEntryNames.count(key) != 0) {
                const auto material = std::find_if(
                    materialDictionaries.begin(), materialDictionaries.end(),
                    [&sourceEntry](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == sourceEntry.m_handle;
                    });
                if (material == materialDictionaries.end()) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                continue;
            }

            if (key.empty() || !rootEntryNames.insert(key).second
                || cData->namedObjectDictionary.handle == 0
                || cData->namedObjectDictionary.handle == DRW::NoHandle
                || sourceEntry.m_handle == 0
                || sourceEntry.m_handle == DRW::NoHandle) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }

            const DRW_Dictionary* targetDictionary = nullptr;
            const DRW_DictionaryWithDefault* targetDictionaryWithDefault = nullptr;
            const DRW_XRecord* targetXRecord = nullptr;
            const DRW_DictionaryVar* targetDictionaryVar = nullptr;
            const DRW_Scale* targetScale = nullptr;
            const DRW_MLeaderStyle* targetMLeaderStyle = nullptr;
            const DRW_FieldList* targetFieldList = nullptr;
            const DRW_RasterVariables* targetRasterVariables = nullptr;
            const DRW_WipeoutVariables* targetWipeoutVariables = nullptr;
            std::size_t targetMatches = 0;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle == sourceEntry.m_handle) {
                    targetDictionary = &dictionary;
                    ++targetMatches;
                }
            }
            for (const DRW_DictionaryWithDefault& dictionary :
                 cData->dictionaryWithDefaults) {
                if (dictionary.handle == sourceEntry.m_handle) {
                    targetDictionaryWithDefault = &dictionary;
                    ++targetMatches;
                }
            }
            for (const DRW_XRecord& record : cData->xRecords) {
                if (record.handle == sourceEntry.m_handle) {
                    targetXRecord = &record;
                    ++targetMatches;
                }
            }
            for (const DRW_DictionaryVar& value : cData->dictionaryVars) {
                if (value.handle == sourceEntry.m_handle) {
                    targetDictionaryVar = &value;
                    ++targetMatches;
                }
            }
            for (const DRW_Scale& value : cData->scales) {
                if (value.handle == sourceEntry.m_handle) {
                    targetScale = &value;
                    ++targetMatches;
                }
            }
            for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
                if (value.handle == sourceEntry.m_handle) {
                    targetMLeaderStyle = &value;
                    ++targetMatches;
                }
            }
            for (const DRW_FieldList& value : cData->fieldLists) {
                if (value.handle == sourceEntry.m_handle) {
                    targetFieldList = &value;
                    ++targetMatches;
                }
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto firstRasterVariables =
                    cData->dwgRasterVariables.lower_bound(
                        {cData->importGeneration, 0u});
                for (auto current = firstRasterVariables;
                     current != cData->dwgRasterVariables.end()
                         && current->first.first == cData->importGeneration;
                     ++current) {
                    if (current->second.handle != sourceEntry.m_handle)
                        continue;
                    targetRasterVariables = &current->second;
                    ++targetMatches;
                }
                const auto firstWipeoutVariables =
                    cData->dwgWipeoutVariables.lower_bound({cData->importGeneration, 0u});
                for (auto current = firstWipeoutVariables;
                     current != cData->dwgWipeoutVariables.end()
                         && current->first.first == cData->importGeneration; ++current) {
                    if (current->second.handle != sourceEntry.m_handle) continue;
                    targetWipeoutVariables = &current->second;
                    ++targetMatches;
                }
            } else if (cData->sourceFormat == dx_source_format::DXF) {
                const auto firstRasterVariables =
                    cData->dxfRasterVariables.lower_bound(
                        {cData->importGeneration, 0u});
                for (auto current = firstRasterVariables;
                     current != cData->dxfRasterVariables.end()
                         && current->first.first == cData->importGeneration;
                     ++current) {
                    if (current->second.handle != sourceEntry.m_handle)
                        continue;
                    targetRasterVariables = &current->second;
                    ++targetMatches;
                }
            }
            const bool dictionaryQueued = std::find(
                m_extensionDictionaryHandles.begin(),
                m_extensionDictionaryHandles.end(), sourceEntry.m_handle)
                    != m_extensionDictionaryHandles.end();
            const bool pointCloudDictionaryQueued =
                m_pointCloudExDictionaryHandle != 0u
                && sourceEntry.m_handle
                    == m_pointCloudExDictionaryHandle
                && layoutSymbolKey(sourceEntry.m_name)
                    == "ACAD_POINTCLOUD_EX_DICT";
            const bool classicPointCloudDictionaryQueued =
                m_pointCloudClassicDictionaryHandle != 0u
                && sourceEntry.m_handle
                    == m_pointCloudClassicDictionaryHandle
                && layoutSymbolKey(sourceEntry.m_name)
                    == layoutSymbolKey(m_pointCloudClassicRootKey);
            const bool underlayDictionaryQueued =
                underlayDictionaryHandles.count(sourceEntry.m_handle) != 0u;
            const bool xRecordQueued = std::find(
                m_extensionXRecordHandles.begin(),
                m_extensionXRecordHandles.end(), sourceEntry.m_handle)
                    != m_extensionXRecordHandles.end();
            const bool dictionaryVarQueued = std::find(
                m_extensionDictionaryVarHandles.begin(),
                m_extensionDictionaryVarHandles.end(), sourceEntry.m_handle)
                    != m_extensionDictionaryVarHandles.end();
            const bool rasterVariablesQueued = std::find(
                m_extensionRasterVariablesHandles.begin(),
                m_extensionRasterVariablesHandles.end(),
                sourceEntry.m_handle)
                    != m_extensionRasterVariablesHandles.end();
            const bool wipeoutVariablesQueued = std::find(
                m_extensionWipeoutVariablesHandles.begin(),
                m_extensionWipeoutVariablesHandles.end(), sourceEntry.m_handle)
                    != m_extensionWipeoutVariablesHandles.end();
            const bool scaleQueued = std::find(
                m_extensionScaleHandles.begin(),
                m_extensionScaleHandles.end(), sourceEntry.m_handle)
                    != m_extensionScaleHandles.end();
            const bool mLeaderStyleQueued = std::find(
                m_extensionMLeaderStyleHandles.begin(),
                m_extensionMLeaderStyleHandles.end(), sourceEntry.m_handle)
                    != m_extensionMLeaderStyleHandles.end();
            const bool dictionaryWithDefaultQueued = std::find(
                m_extensionDictionaryWithDefaultHandles.begin(),
                m_extensionDictionaryWithDefaultHandles.end(),
                sourceEntry.m_handle)
                    != m_extensionDictionaryWithDefaultHandles.end();
            const bool closedDictionary = targetDictionary != nullptr
                && targetDictionary->parentHandle
                    == cData->namedObjectDictionary.handle
                && (dictionaryQueued || underlayDictionaryQueued
                    || pointCloudDictionaryQueued
                    || classicPointCloudDictionaryQueued
                    || (!requireResolvedOwners
                        && targetDictionary->m_entries.empty()));
            const bool closedDictionaryWithDefault =
                targetDictionaryWithDefault != nullptr
                && targetDictionaryWithDefault->parentHandle
                    == cData->namedObjectDictionary.handle
                && dictionaryWithDefaultQueued;
            const bool closedXRecord = targetXRecord != nullptr
                && targetXRecord->parentHandle
                    == cData->namedObjectDictionary.handle
                && xRecordQueued;
            const bool closedDictionaryVar = targetDictionaryVar != nullptr
                && targetDictionaryVar->parentHandle
                    == cData->namedObjectDictionary.handle
                && dictionaryVarQueued;
            const bool closedScale = targetScale != nullptr
                && targetScale->parentHandle
                    == cData->namedObjectDictionary.handle
                && scaleQueued;
            const bool closedMLeaderStyle = targetMLeaderStyle != nullptr
                && targetMLeaderStyle->parentHandle
                    == cData->namedObjectDictionary.handle
                && mLeaderStyleQueued;
            const bool closedFieldList = targetFieldList != nullptr
                && targetFieldList->parentHandle
                    == cData->namedObjectDictionary.handle
                && fieldListEmissionReady;
            const bool closedRasterVariables =
                targetRasterVariables != nullptr
                && key == "ACAD_IMAGE_VARS"
                && targetRasterVariables->parentHandle
                    == cData->namedObjectDictionary.handle
                && ((cData->sourceFormat == dx_source_format::DWG
                        && (cData->sourceVersion == DRW::AC1018
                            || cData->sourceVersion == DRW::AC1021
                            || cData->sourceVersion == DRW::AC1024
                            || cData->sourceVersion == DRW::AC1027
                            || cData->sourceVersion == DRW::AC1032)
                        && rasterVariablesQueued)
                    || (cData->sourceFormat == dx_source_format::DXF
                        && rasterVariablesQueued));
            const bool closedWipeoutVariables =
                targetWipeoutVariables != nullptr
                && cData->sourceFormat == dx_source_format::DWG
                && (cData->sourceVersion == DRW::AC1018
                    || cData->sourceVersion == DRW::AC1021
                    || cData->sourceVersion == DRW::AC1024
                    || cData->sourceVersion == DRW::AC1027
                    || cData->sourceVersion == DRW::AC1032)
                && key == "ACAD_WIPEOUT_VARS"
                && targetWipeoutVariables->parentHandle == cData->namedObjectDictionary.handle
                && wipeoutVariablesQueued;
            if (targetMatches != 1u
                || (!closedDictionary && !closedDictionaryWithDefault
                    && !closedXRecord
                    && !closedDictionaryVar && !closedScale
                    && !closedMLeaderStyle && !closedFieldList
                    && !closedRasterVariables && !closedWipeoutVariables)) {
                if (requireResolvedOwners) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                continue;
            }

            if (closedDictionary && !dictionaryQueued) {
                const bool alreadyQueued = std::any_of(
                    materialDictionaries.begin(), materialDictionaries.end(),
                    [sourceEntry](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == sourceEntry.m_handle;
                    });
                if (!alreadyQueued)
                    materialDictionaries.push_back(*targetDictionary);
            }

            std::uint32_t emittedHandle = sourceEntry.m_handle;
            emittedHandle = dxfW->remapHandle(emittedHandle);
            rootEntries.emplace_back(
                sourceEntry.m_name, dxfW->toHexStrHandle(emittedHandle));
        }
    }
    if (cData->sourceFormat == dx_source_format::Unknown
        && !cData->fieldLists.empty()) {
        if (!hasTableContentFieldOutputProfile(*cData, v)) {
            if (debug || requireResolvedOwners)
                std::cerr << "DXF export rejected generated FIELDLIST profile\n";
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        if (!rootEntryNames.insert(layoutSymbolKey("ACAD_FIELDLIST")).second) {
            if (debug || requireResolvedOwners)
                std::cerr << "DXF export rejected duplicate ACAD_FIELDLIST root\n";
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle =
            dxfW->remapHandle(cData->fieldLists.front().handle);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        rootEntries.emplace_back("ACAD_FIELDLIST",
                                 dxfW->toHexStrHandle(emittedHandle));
    }
    std::unordered_set<std::string>().swap(rootEntryNames);
    if (cData->hasNamedObjectDictionary && !cData->layouts.empty()) {
        const auto layoutEntry = std::find_if(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return layoutSymbolKey(entry.m_name) == "ACAD_LAYOUT";
            });
        if (layoutEntry == cData->namedObjectDictionary.m_entries.end()) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle = layoutEntry->m_handle;
        emittedHandle = dxfW->remapHandle(emittedHandle);
        rootEntries.emplace_back("ACAD_LAYOUT",
                                 dxfW->toHexStrHandle(emittedHandle));
    }
    dxfW->setNamedDictObjects(std::move(materialDictionaries));
    dxfW->setRootDictEntries(std::move(rootEntries));
    return true;
}

bool dx_iface::prepareDxfExportWriterInputPlan(
        const std::string& file, DRW::Version v, bool binary, bool debug,
        bool requireResolvedOwners, DRW::DxfTextWritePolicy targetTextPolicy,
        const char*& exportStage,
        const DRW_Dictionary*& sourceImageDictionary) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    if (!prepareDxfRenderPresetSources(v, binary)) {
        reportPreflightFailure("RenderSettings body edit is ambiguous, unsupported or over budget");
        return false;
    }
    const char* renderSettingsFailure = nullptr;
    if (!validateRenderSettingsGraph(*cData, v, &renderSettingsFailure)) {
        reportPreflightFailure(renderSettingsFailure != nullptr
                                   ? renderSettingsFailure
                                   : "RenderSettings graph closure");
        return false;
    }
    const char* plotSettingsFailure = nullptr;
    if (!validatePlotSettingsGraph(*cData, v, &plotSettingsFailure)) {
        reportPreflightFailure(plotSettingsFailure != nullptr
                                   ? plotSettingsFailure
                                   : "standalone PLOTSETTINGS graph closure");
        return false;
    }
    if (!prepareDwgIdBufferOutput(v)) {
        reportPreflightFailure("IDBUFFER physical source and member graph");
        return false;
    }
    if (!prepareDxfHeaderMaterial(v)) {
        reportPreflightFailure("HEADER material carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfLayerMaterials(v)) {
        reportPreflightFailure("LAYER material carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfLayerPlot(v, requireResolvedOwners)) {
        reportPreflightFailure("LAYER plot-style carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (cData->m_dxfWideProjection
        && (!m_dxfLayerMaterialState.auditedDefaultPlotSource
            || !hasUnchangedDxfWideProjection(false))) {
        reportPreflightFailure("wide DXF graph source/alias binding is incomplete or changed");
        return false;
    }
    if (!prepareDxfFullStyles(v)) {
        reportPreflightFailure("STYLE carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfCommonReferences(v, 347, m_dxfMaterialReferenceState)) {
        reportPreflightFailure("common material reference capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfShadeConsumers(v)) {
        reportPreflightFailure("shade consumer binding capture incomplete or over budget");
        return false;
    }
    if (!cData->dataStorageSections.empty()
        && (!cData->rawProxyObjects.empty()
            || !cData->dxfClasses.empty()
            || cData->dwgProxyEntityPresent)) {
        // The narrow DWG DataStorage projection owns its four CLASS ordinal
        // slots. Do not silently discard unrelated custom classes/proxies.
        reportPreflightFailure("mixed source DXF classes/proxies with ACDS data");
        return false;
    }
    exportStage = "writer setup and source-output planning";
    dxfW = new dxfRW(file.c_str());
    if (needsDxfMLineNoRawSectionsGuard()
        && !dxfW->setDxfNoRawSectionsWriteGuard(true)) {
        reportPreflightFailure("MLINE geometry edit requires the qualified no-raw-section profile");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    const DRW_Block* modelSpaceBlock = nullptr;
    const DRW_Block* paperSpaceBlock = nullptr;
    const DRW_Block* modelSpaceFooter = nullptr;
    const DRW_Block* paperSpaceFooter = nullptr;
    bool fixedBlockIdentityAmbiguous = false;
    bool fixedFooterIdentityAmbiguous = false;
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (block == nullptr || !isFixedSpaceBlock(block))
            continue;
        std::string name = block->name;
        for (char& ch : name) {
            if (ch >= 'a' && ch <= 'z')
                ch = static_cast<char>(ch - 'a' + 'A');
        }
        const DRW_Block** selectedBlock = name == "*MODEL_SPACE"
            ? &modelSpaceBlock : &paperSpaceBlock;
        if (*selectedBlock != nullptr) {
            fixedBlockIdentityAmbiguous = true;
            break;
        }
        *selectedBlock = block;
        if (!block->hasEndBlockData)
            continue;
        const DRW_Block** selected = name == "*MODEL_SPACE"
            ? &modelSpaceFooter : &paperSpaceFooter;
        if (*selected != nullptr) {
            fixedFooterIdentityAmbiguous = true;
            break;
        }
        *selected = &block->endBlockData;
    }
    if (fixedBlockIdentityAmbiguous || fixedFooterIdentityAmbiguous
        || !dxfW->setFixedSpaceBlockBeginCarriers(modelSpaceBlock,
                                                  paperSpaceBlock)
        || !dxfW->setFixedSpaceBlockEndCarriers(modelSpaceFooter,
                                                paperSpaceFooter)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    dxfW->setDxfTextWritePolicy(targetTextPolicy);
    std::map<dxfRW::ImageDefinitionKey, dxfRW::ImageDefinitionPlanEntry> imageDefinitionsToPlan;
    bool imageDefinitionPlanValid = true;
    const auto collectImageDefinitions = [this, &imageDefinitionsToPlan,
                                           &imageDefinitionPlanValid](
            const std::list<DRW_Entity*>& entities) {
        for (const DRW_Entity* entity : entities) {
            if (entity == nullptr || entity->eType != DRW::IMAGE)
                continue;
            const auto* image = dynamic_cast<const dx_ifaceImg*>(entity);
            if (image == nullptr || image->ref == 0
                || image->ref == DRW::NoHandle)
                continue;
            const dxfRW::ImageDefinitionKey key{
                image->sourceImportGeneration, image->ref};
            if (cData->conflictingImageDefinitions.count(key) != 0
                || cData->invalidImageDefinitionGenerations.count(
                       image->sourceImportGeneration) != 0) {
                imageDefinitionPlanValid = false;
                return;
            }
            const DRW_ImageDef* definition = cData->findImageDefinition(
                image->sourceImportGeneration, image->ref);
            if (definition == nullptr) {
                // Authored records with a caller-supplied path retain the
                // legacy filename route. Imported identities must resolve to
                // their full source object or the output graph is ambiguous.
                if (image->sourceImportGeneration != 0) {
                    imageDefinitionPlanValid = false;
                    return;
                }
                continue;
            }
            try {
                auto inserted = imageDefinitionsToPlan.emplace(key, dxfRW::ImageDefinitionPlanEntry{});
                auto& planned = inserted.first->second;
                if (inserted.second) {
                    planned.importGeneration = key.first;
                    planned.sourceHandle = key.second;
                    planned.definition = *definition;
                }
                if (image->m_imageDefReactorHandle != 0u) {
                    const auto reactor = cData->imageDefinitionReactors.find(
                        {key.first, image->m_imageDefReactorHandle});
                    if (reactor == cData->imageDefinitionReactors.end()) {
                        imageDefinitionPlanValid = false; return;
                    }
                    planned.selectedReactors.push_back(reactor->second);
                }
            } catch (...) {
                imageDefinitionPlanValid = false;
                return;
            }
        }
    };
    if (cData->mBlock != nullptr)
        collectImageDefinitions(cData->mBlock->ent);
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (block != nullptr)
            collectImageDefinitions(block->ent);
    }
    {
        std::map<dx_data::ImageDefinitionKey, const DRW_ImageDef*> rooted;
        const auto accept = []() { return true; };
        try {
            if (!collectRootedImageDefinitions(*cData, sourceImageDictionary, rooted, accept, accept))
                imageDefinitionPlanValid = false;
            std::size_t retained = 0u;
            for (const auto& entry : rooted) {
                std::size_t bytes = 0u;
                if (!addImageDefinitionRetainedBytes(*entry.second, bytes)
                    || bytes > ImageDefinitionCaptureMaxRetainedBytes - retained) {
                    imageDefinitionPlanValid = false; break;
                }
                retained += bytes;
            }
            if (!imageDefinitionPlanValid) {
                reportPreflightFailure("IMAGE dictionary definition inventory is incomplete or over budget");
                delete dxfW; dxfW = nullptr; return false;
            }
            for (const auto& entry : rooted) {
                auto inserted = imageDefinitionsToPlan.emplace(entry.first, dxfRW::ImageDefinitionPlanEntry{});
                if (inserted.second) {
                    inserted.first->second.importGeneration = entry.first.first;
                    inserted.first->second.sourceHandle = entry.first.second;
                    inserted.first->second.definition = *entry.second;
                }
            }
        } catch (...) { imageDefinitionPlanValid = false; }
    }
    if (!imageDefinitionPlanValid) {
        reportPreflightFailure(
            "IMAGE source-definition identity/metadata graph is ambiguous");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    std::vector<dxfRW::ImageDefinitionPlanEntry> imageDefinitionPlan;
    try {
        imageDefinitionPlan.reserve(imageDefinitionsToPlan.size());
        for (auto& entry : imageDefinitionsToPlan) {
            imageDefinitionPlan.push_back(std::move(entry.second));
            if (!dxfW->reserveHandle(entry.first.second))
                imageDefinitionPlanValid = false;
        }
    } catch (...) {
        imageDefinitionPlanValid = false;
    }
    // The sorted plan now owns the definitions; release the staging nodes and
    // their duplicate keys before the writer processes the rest of the file.
    imageDefinitionsToPlan.clear();
    const bool imageDefinitionPlanInstalled = imageDefinitionPlanValid
        && dxfW->setImageDefinitionPlan(std::move(imageDefinitionPlan));
    // setImageDefinitionPlan consumes each definition but takes the vector by
    // rvalue reference, so its moved-from element buffer is still ours to free.
    std::vector<dxfRW::ImageDefinitionPlanEntry>().swap(imageDefinitionPlan);
    if (!imageDefinitionPlanInstalled) {
        reportPreflightFailure("IMAGE source-definition plan setup failed");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }



    return true;
}

bool dx_iface::prepareDxfExportOutputAndWrite(
        DRW::Version v, bool binary, bool debug, bool requireResolvedOwners,
        const char*& exportStage, bool& exportComplete,
        DxfExportPreflightState& preflightState,
        const DRW_Dictionary* sourceImageDictionary,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries,
        bool appendedAcdsDataSection) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    const std::vector<DRW_AssociativeObject>* associativeSourceObjects =
        nullptr;
    if (cData->sourceFormat == dx_source_format::DWG)
        associativeSourceObjects = &cData->dwgAssociativeObjects;
    else if (cData->sourceFormat == dx_source_format::DXF)
        associativeSourceObjects = &cData->associativeObjects;
    // Associative source IDs participate in the shared DXF identity space,
    // even while strict graph closure still keeps these records from output.
    // Reserve them before collision replacements and generated records mint IDs.
    if (associativeSourceObjects != nullptr) {
        for (const DRW_AssociativeObject& object :
             *associativeSourceObjects) {
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !dxfW->reserveHandle(object.handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
        if (dictionary.handle != 0 && !dxfW->reserveHandle(dictionary.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_DictionaryWithDefault& dictionary :
         cData->dictionaryWithDefaults) {
        if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
            || !dxfW->reserveHandle(dictionary.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const auto& output : m_dwgIdBufferState.outputs) {
        if (!dxfW->reserveHandle(output.object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_AcDbPlaceholder& placeholder : cData->placeholders) {
        if (placeholder.handle == 0 || placeholder.handle == DRW::NoHandle
            || !dxfW->reserveHandle(placeholder.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_RawDxfObject& placeholder : cData->rawPlaceholders) {
        if (placeholder.handle == 0 || placeholder.handle == DRW::NoHandle
            || !dxfW->reserveHandle(placeholder.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_Layout& layout : cData->layouts) {
        if (layout.handle != 0 && !dxfW->reserveHandle(layout.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_PlotSettings& settings : cData->plotSettings) {
        if (!dxfW->reserveHandle(settings.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionGeoDataHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionRasterVariablesHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionWipeoutVariablesHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionSunStudyHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW; dxfW = nullptr; return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExDefinitionHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExReactorHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicDefinitionHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicReactorHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_UCS& ucs : cData->ucsList) {
        if (ucs.handle != 0 && ucs.handle != DRW::NoHandle
            && !dxfW->reserveHandle(ucs.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_XRecord& record : cData->xRecords) {
        if (record.handle != 0 && !dxfW->reserveHandle(record.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    // Reserve named-resource source identities before collision replacements
    // or generated records advance the allocator. A peer's metadata variable
    // can otherwise share the replacement selected for an earlier dictionary.
    for (const auto* handles : {&m_extensionDictionaryVarHandles, &m_extensionScaleHandles}) {
        for (const auto handle : *handles) {
            if (!dxfW->reserveHandle(handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    for (const DRW_SortEntsTable& table : cData->sortEntsTables) {
        if (!dxfW->reserveHandle(table.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_VisualStyle& style : cData->visualStyles) {
        if (!dxfW->reserveHandle(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    // Reserve selected render-preset identities before generated BLOCK/table
    // handles advance the allocator. Collision remapping alone only covers
    // fixed low handles; an unchanged source ID can otherwise be allocated
    // first to generated output and fail when its raw preset is emitted.
    for (const std::uint32_t handle : m_extensionRenderSettingsHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_backgroundHandlesToWrite) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_sunHandlesToWrite) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_liveSectionHandlesToWrite) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_dxfMaterialHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMaterialHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_MLineStyle& style : cData->mLineStyles) {
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !dxfW->reserveHandle(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !dxfW->reserveHandle(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    std::unordered_set<std::uint32_t> proxyHandles;
    for (const DRW_RawDxfObject& object : cData->rawProxyObjects) {
        if (object.handle == 0 || !proxyHandles.insert(object.handle).second
            || !dxfW->reserveHandle(object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
        if (object.handle == 0 || object.handle == DRW::NoHandle
            || !proxyHandles.insert(object.handle).second
            || !dxfW->reserveHandle(object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle :
         m_extensionBlockRepresentationDataHandles) {
        if (handle == 0u || handle == DRW::NoHandle
            || !proxyHandles.insert(handle).second
            || !dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const auto& row : m_acdsDxfHistoryObjects) {
        if (!dxfW->reserveHandle(row.handle)) {
            delete dxfW; dxfW = nullptr; return false;
        }
    }
    for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs) {
        if (cData->dataStorageSections.empty()
            && (graph.handle == 0
                || !proxyHandles.insert(graph.handle).second
                || !dxfW->reserveHandle(graph.handle))) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if (!cData->dataStorageSections.empty()
        || !m_acdsTypedHistoryObjects.empty()) {
        for (const DRW_RawDxfObject& object : m_acdsHistoryObjects) {
            if (!proxyHandles.insert(object.handle).second
                || !dxfW->reserveHandle(object.handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
        for (const DRW_RawDxfObject& object : m_acdsTypedHistoryObjects) {
            if (object.handle == 0
                || !proxyHandles.insert(object.handle).second
                || !dxfW->reserveHandle(object.handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
        if (!cData->dataStorageSections.empty()) {
            for (const DRW_EvaluationGraph& graph :
                 m_acdsTypedEvaluationGraphs) {
                if (graph.handle == 0
                    || !proxyHandles.insert(graph.handle).second
                    || !dxfW->reserveHandle(graph.handle)) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
            }
        }
        for (const std::uint32_t handle : m_acdsMaterialHandles) {
            if (!dxfW->reserveHandle(handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    std::unordered_set<std::uint32_t>().swap(proxyHandles);
    if (!prepareDxfExportHandleRemap(
            sourceImageDictionary, associativeSourceObjects))
        return false;
    for (const DRW_Section& section : cData->sectionRecords) {
        const std::uint32_t emittedHandle =
            dxfW->remapHandle(section.handle);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || !dxfW->reserveHandle(emittedHandle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    // Keep the adapter's selection list intact: writeTables() must preallocate
    // these source identities before table-record handles are minted, while
    // the DXF writer also needs the same list to validate TABLE code 342.
    dxfW->setResolvedTableStyleHandles(m_tableStylesToEmit);
    dxfW->setResolvedTableStyleBaseIds(
        std::move(m_extensionTableStyleBaseIds));
    const auto hasRawXdataHandle = [](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
            for (const DRW_Variant& group : event.record.groups) {
                if (group.code() == 1005)
                    return true;
            }
        }
        return false;
    };
    bool rawXdataHandleInventory = hasRawXdataHandle(cData->mBlock);
    for (const dx_ifaceBlock* block : cData->blocks)
        rawXdataHandleInventory = rawXdataHandleInventory
            || hasRawXdataHandle(block);
    const bool blockRecordInsertInventory = std::any_of(
        cData->blockRecords.cbegin(), cData->blockRecords.cend(),
        [](const DRW_Block_Record& record) {
            return !record.insertHandles.empty();
        });
    const bool needsShadeOutput = m_dxfShadeConsumerEntities
        || std::any_of(m_dxfShadeConsumers.begin(), m_dxfShadeConsumers.end(),
            [](const auto& source) { return source.kind != DxfShadeConsumerSource::Viewport; });
    const auto dimensionAssociationBegin =
        cData->dwgDimensionAssociations.lower_bound(
            {cData->importGeneration, 0u});
    const bool needsDimensionAssociationInventory =
        dimensionAssociationBegin != cData->dwgDimensionAssociations.end()
        && dimensionAssociationBegin->first.first == cData->importGeneration;
    exportStage = "dynamic-block immutable output-source capture";
    if (!prepareDwgDynamicBlockOutputSources(
            debug || requireResolvedOwners)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    exportStage = "DXF output inspector setup";
    dxfW->setDxfWriteRecordInventoryEnabled(
        !m_dwgIdBufferState.outputs.empty() || !m_hatchTargets.empty() || rawXdataHandleInventory
        || blockRecordInsertInventory || !m_acdsDxfHistoryObjects.empty()
        || !cData->m_standardDwgObjectFrames.empty()
        || !m_dwgLayoutOutputSources.empty()
        || m_dwgDynamicBlockOutputPrepared
        || m_dxfDynamicReplayPrepared
        || m_dxfAssociativeReplayPrepared
        || sourceImageDictionary != nullptr || !cData->imageDefinitions.empty()
        || cData->hasNamedObjectDictionary || needsShadeOutput || !m_dxfFullStyleState.sources.empty() || m_dxfLayerMaterialState.active
        || !m_dxfMLineLinetypes.empty()
        || !m_dxfAssociativeGeometrySources.empty()
        || !m_dxfAssociativeValueSources.empty()
        || needsDimensionAssociationInventory
        || cData->m_verifiedStyleResourceSource != nullptr
        || cData->dwgProxyEntityPresent
        || !m_dwgAssociativeDimensionDependencies.empty());
    if ((!m_dxfMLineStyles.empty() || needsDxfMLineConsumerInspection()
         || (cData->sourceFormat == dx_source_format::DWG
             && dx_legacy_dwg_wire::supported(cData->sourceVersion) && !cData->layouts.empty()))
        && !dxfW->setDxfStagedOutputAuthentication(true)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    if (m_dxfHeaderMaterialState.active && !dxfW->setDxfHeaderWriteInspector([this](const auto& view) {
            return inspectDxfHeaderMaterial(view);
        })) {
        delete dxfW; dxfW=nullptr; return false;
    }
    const bool needsPlotSettingsNames = std::any_of(
        cData->m_dwgPlotSettingsSources.begin(),
        cData->m_dwgPlotSettingsSources.end(),
        [generation = cData->importGeneration](const auto& source) {
            return source.first.first == generation
                && (!source.second.typedBaseline.dwgEedAppIdReferences.empty()
                    || !source.second.typedBaseline.dwgEedLayerReferences.empty());
        });
    const bool needsStandardNames = needsPlotSettingsNames
        || std::any_of(cData->m_standardDwgObjectFrames.begin(),
        cData->m_standardDwgObjectFrames.end(), [](const auto& source) {
            return !source.second.appIdDependencies.empty() || !source.second.layerDependencies.empty();
        });
    const auto hasRawEntityRecords = [](const dx_ifaceBlock* block) {
        return block != nullptr && !block->rawEntities.empty();
    };
    const bool needsRawEntityNameReferences =
        hasRawEntityRecords(cData->mBlock)
        || std::any_of(cData->blocks.begin(), cData->blocks.end(),
            hasRawEntityRecords);
    std::uint32_t layerControlSourceHandle = 0u;
    std::uint32_t layerControlSourceDictionary = 0u;
    const bool needsLayerControlOutput =
        cData->sourceFormat == dx_source_format::DWG
        && cData->getLayerTableControlExtensionDictionary(
            layerControlSourceHandle, layerControlSourceDictionary)
        && layerControlSourceHandle != 0u
        && layerControlSourceDictionary != 0u;
    const bool needsDwgLayoutsOutput =
        !m_dwgLayoutOutputSources.empty();
    const bool needsLegacyLayoutOutput = cData->sourceFormat == dx_source_format::DWG
        && dx_legacy_dwg_wire::supported(cData->sourceVersion)
        && !cData->layouts.empty();
    const bool needsDwgLayerStateOutput =
        m_dwgLayerStateOutputPrepared;
    const bool needsAerialTableStyleOutput = m_dwgTableStyleOutputSources.count(0x87u) != 0u
        && requiresAc1024AerialDwgTableStyleProof(*cData);
    const bool needsAerialGlobalMaterialEedOutput =
        requiresAc1024AerialGlobalMaterialEedOutput();
    if ((needsStandardNames || needsRawEntityNameReferences
            || needsLayerControlOutput
            || needsAerialGlobalMaterialEedOutput || needsDwgLayerStateOutput
            || m_dwgAerialMLeaderProofRequired
            || needsAerialTableStyleOutput
            || m_dwgLtypeControlOutputRequired
            || m_dxfLayerMaterialState.active || m_dxfLayerMaterialState.legacyPlotCrossVersion || !m_dxfMLineLinetypes.empty()
            || needsDwgLayoutsOutput || needsLegacyLayoutOutput || !m_dwgGeoDataGraphs.empty() || usesAc1027DefaultLayerProfile() || usesAc1024DefaultLayersProfile()) && !dxfW->setDxfTablesWriteInspector([this, needsStandardNames, needsRawEntityNameReferences, needsLayerControlOutput, needsAerialGlobalMaterialEedOutput, needsDwgLayerStateOutput, needsDwgLayoutsOutput, needsLegacyLayoutOutput, debug, requireResolvedOwners, &reportPreflightFailure](const auto& view) {
            if (needsDwgLayerStateOutput && !inspectDwgLayerStateAppIdTables(view)) {
                reportPreflightFailure("LayerStates APPID table dependency");
                return false;
            }
            if (!inspectAerialDwgMLeaderStyleTables(view)) {
                reportPreflightFailure("DWG MLEADERSTYLE table dependencies");
                return false;
            }
            if (!inspectAerialDwgTableStyleTables(view)) {
                reportPreflightFailure("DWG TABLESTYLE table dependencies");
                return false;
            }
            if (needsAerialGlobalMaterialEedOutput
                && !inspectAc1024AerialGlobalMaterialEedTables(view)) {
                reportPreflightFailure(
                    "Global MATERIAL APPID table dependency");
                return false;
            }
            if (m_dwgLtypeControlOutputRequired
                && !inspectDwgLineTypeControlOutput(view)) {
                reportPreflightFailure(
                    "LTYPE_CONTROL emitted table-row identity and reference closure");
                return false;
            }
            if (!inspectDwgGeoDataTables(view)) {
                reportPreflightFailure("GEODATA table-row identity");
                return false;
            }
            if (!inspectLegacyPlotTables(view) || !inspectDxfLayerMaterials(view) || !inspectAc1027DefaultLayerOutput(view)
                || !inspectAc1024DefaultLayersOutput(view) || !inspectAc1024BoundLineLayer(view)) {
                reportPreflightFailure(
                    "LAYER material or source-bound default-layer output proof");
                return false;
            }
            if (!inspectDxfMLineLinetypes(view)) {
                reportPreflightFailure("MLINE LTYPE table-row identity");
                return false;
            }
            if ((needsStandardNames || needsLayerControlOutput)
                && !inspectStandardDwgTablesOutput(view)) {
                reportPreflightFailure(
                    "standard DWG table-name reference output proof");
                return false;
            }
            if (needsDwgLayoutsOutput
                && !inspectDwgLayoutBlockRecords(
                    view, debug || requireResolvedOwners)) {
                reportPreflightFailure("LAYOUT BLOCK_RECORD output proof");
                return false;
            }
            if (needsLegacyLayoutOutput && !inspectLegacyLayoutBlockRecords(view)) {
                reportPreflightFailure("legacy LAYOUT BLOCK_RECORD output proof");
                return false;
            }
            if (needsRawEntityNameReferences
                && !inspectRawEntityTableNameReferences(*cData, view)) {
                reportPreflightFailure(
                    "raw entity table-name reference output proof");
                return false;
            }
            return true;
        })) {
        delete dxfW; dxfW = nullptr; return false;
    }
    const bool needsRasterOutput = !cData->imageDefinitions.empty() || sourceImageDictionary;
    const bool needsDwgOle2FrameOutput =
        cData->sourceFormat == dx_source_format::DWG
        && std::any_of(cData->m_dwgOle2FrameSources.begin(),
            cData->m_dwgOle2FrameSources.end(), [&](const auto& source) {
                return source.first.first == cData->importGeneration;
            });
    const bool needsGeneratedRoots = cData->hasNamedObjectDictionary;
    const bool needsRenderingOutput = !cData->renderSettings.empty();
    const bool needsVisualStyleOutput = !m_dxfVisualStyles.empty();
    const bool needsDwgDictionaryVarOutput =
        !m_dwgDictionaryVarOutputSources.empty();
    const bool needsDwgScaleOutput = !m_dwgScaleOutputSources.empty();
    const bool needsDwgMLeaderStyleOutput =
        !m_dwgMLeaderStyleOutputSources.empty();
    const bool needsDwgMLineStyleOutput =
        !m_dwgMLineStyleOutputSources.empty();
    const bool needsDwgAssociativeVariableOutput =
        !m_dwgAssociativeVariableSources.empty();
    const bool needsDwgAssociativeDimensionDependencyOutput =
        !m_dwgAssociativeDimensionDependencies.empty();
    const bool needsDwgBlockRepresentationDataOutput =
        !m_extensionBlockRepresentationDataHandles.empty();
    const bool needsDwgDynamicBlockOutput =
        m_dwgDynamicBlockOutputPrepared;
    const bool needsDxfDynamicReplay = m_dxfDynamicReplayPrepared;
    const bool needsDxfAssociativeReplay =
        m_dxfAssociativeReplayPrepared;
    const auto underlayDefinitionCount = static_cast<std::size_t>(std::count_if(
        cData->underlayDefinitions.begin(), cData->underlayDefinitions.end(),
        [this](const auto& entry) { return entry.first.first == cData->importGeneration; }));
    // The observer is bounded; larger previously supported documents retain
    // their existing path and are not claimed as inspected by this profile.
    const bool needsUnderlayDefinitions = underlayDefinitionCount > 0
        && underlayDefinitionCount <= UnderlayOutputPlan::maxRecords;
    UnderlayOutputPlan underlayPlan;
    if (needsUnderlayDefinitions) {
        try {
            underlayPlan.captureDefinitions(*cData, underlayDefinitionCount);
        } catch (...) {
            reportPreflightFailure("underlay definition output snapshot");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if ((!m_dwgIdBufferState.outputs.empty() || !cData->m_standardDwgObjectFrames.empty() || needsRasterOutput || needsGeneratedRoots || needsRenderingOutput || needsShadeOutput || !m_extensionDictionaryHandles.empty() || !m_extensionSunStudyHandles.empty() || !m_acdsDxfHistoryObjects.empty()
            || needsUnderlayDefinitions
            || !m_dxfScales.empty() || !m_dxfDictionaryVars.empty()
            || needsDwgDictionaryVarOutput
            || needsDwgScaleOutput
            || !m_dxfMLineStyles.empty() || !m_dxfMLeaderStyles.empty()
            || needsDwgMLeaderStyleOutput
            || needsDwgMLineStyleOutput
            || needsDwgLayoutsOutput || needsLegacyLayoutOutput
            || needsDwgLayerStateOutput
            || needsVisualStyleOutput
            || needsDwgAssociativeVariableOutput
            || needsDwgAssociativeDimensionDependencyOutput
            || !m_extensionMaterialHandles.empty()
            || !m_dxfMaterialWriteSources.empty()
            || !m_dwgDictionaryDefaultOutputSources.empty()
            || !m_dwgTableStyleOutputSources.empty()
            || m_dwgModelDocViewStyleRootCaptured
            || !m_dwgSortEntsOutputSources.empty()
            || !m_dxfAssociativeGeometrySources.empty()
            || !m_dxfAssociativeValueSources.empty()
            || needsDwgBlockRepresentationDataOutput
            || needsDwgDynamicBlockOutput
            || needsDxfDynamicReplay || needsDxfAssociativeReplay
            || m_dxfLayerMaterialState.legacyPlotCrossVersion
            || m_dxfLayerMaterialState.auditedDefaultPlotSource)
        && !dxfW->setDxfObjectsWriteInspector([this, underlayDefinitions = std::move(underlayPlan.definitions), needsRasterOutput, needsGeneratedRoots, needsShadeOutput, needsVisualStyleOutput, needsDwgDictionaryVarOutput, needsDwgScaleOutput, needsDwgMLeaderStyleOutput, needsDwgMLineStyleOutput, needsDwgLayoutsOutput, needsLegacyLayoutOutput, needsDwgLayerStateOutput, needsDwgAssociativeVariableOutput, needsDwgAssociativeDimensionDependencyOutput, needsDwgBlockRepresentationDataOutput, needsDwgDynamicBlockOutput, needsDxfDynamicReplay, needsDxfAssociativeReplay, debug, requireResolvedOwners](const auto& view) {
            const auto reject = [debug, requireResolvedOwners](
                    const char* stage) {
                if (debug || requireResolvedOwners)
                    std::cerr << "DXF OBJECTS output inspection failed: "
                              << stage << '\n';
                return false;
            };
            if (!hasUnchangedExtensionDictionaryOwnerSources())
                return reject("extension DICTIONARY owner source snapshot");
            if (!inspectDwgGeoDataObjects(view))
                return reject("GEODATA graph and fields");
            if (!hasUnchangedXrecordWriteSources())
                return reject("XRECORD source snapshot");
            if (needsShadeOutput
                && !inspectDxfShadeConsumers(view, "OBJECTS"))
                return reject("shade consumer references");
            if (!inspectDxfRenderSettingsOutput(view))
                return reject("render settings");
            if (!inspectDwgIdBufferOutput(view))
                return reject("IDBUFFER emitted owner and members");
            if (!inspectDxfMaterialOutput(view))
                return reject("MATERIAL");
            if (!inspectLegacyPlotObjects(view) || !inspectDxfLayerPlotObjects(view))
                return reject("LAYER plotstyle graph");
            if (!inspectDwgTableStylesOutput(view))
                return reject("TABLESTYLE DWG physical source/output binding");
            if (!inspectDwgModelDocViewStylesOutput(view))
                return reject(
                    "ModelDocViewStyle DWG physical source/output binding");
            if (!inspectDwgDictionaryDefaultOutput(view))
                return reject("DICTIONARYWDFLT/PLACEHOLDER DWG physical source/output binding");
            if (!inspectDwgSortEntsOutput(
                    view, debug || requireResolvedOwners))
                return reject("SORTENTSTABLE DWG physical source/output binding");
            if (needsDwgBlockRepresentationDataOutput
                && !inspectDwgBlockRepresentationDataOutput(
                    view, debug || requireResolvedOwners))
                return reject(
                    "BLOCKREPRESENTATIONDATA source/reference/output binding");
            if (!inspectDxfAssociativeGeometryOutput(view))
                return reject("associative geometry-dependency source/reference mapping");
            if (!inspectDxfAssociativeValueOutput(view))
                return reject("associative value-dependency source/reference mapping");
            if (needsDwgAssociativeVariableOutput
                && !inspectDwgAssociativeVariables(view, debug))
                return reject("ACDBASSOCVARIABLE physical source/output binding");
            if (needsDwgAssociativeDimensionDependencyOutput
                && !inspectDwgAssociativeDimensionDependencies(view, debug))
                return reject("ACDBASSOCDEPENDENCY/body physical source/output binding");
            if (!inspectDxfDictionaryVars(view))
                return reject("DICTIONARYVAR");
            if (!inspectDxfScales(view))
                return reject("SCALE");
            if (!m_extensionSunStudyHandles.empty() && !inspectDxfSunStudyOutput(view))
                return reject("SUNSTUDY source/output graph");
            if (needsDwgDictionaryVarOutput
                && !inspectDwgDictionaryVars(view, debug))
                return reject("DICTIONARYVAR DWG physical source/output binding");
            if (needsDwgScaleOutput
                && !inspectDwgScales(view, debug))
                return reject("SCALE DWG source identity/field binding");
            if (!inspectDxfMLineStyles(view))
                return reject("MLINESTYLE");
            if (!inspectDxfMLeaderStyles(view))
                return reject("MLEADERSTYLE");
            if (needsDwgMLeaderStyleOutput
                && !inspectDwgMLeaderStyles(view))
                return reject("MLEADERSTYLE DWG physical source/output binding");
            if (needsDwgMLineStyleOutput
                && !inspectDwgMLineStyles(
                    view, debug || requireResolvedOwners))
                return reject("MLINESTYLE DWG physical source/output binding");
            if (needsDwgLayoutsOutput
                && !inspectDwgLayouts(
                    view, debug || requireResolvedOwners))
                return reject("LAYOUT DWG physical source/output binding");
            if (needsLegacyLayoutOutput && !inspectLegacyLayoutObjects(view, debug || requireResolvedOwners))
                return reject("legacy LAYOUT OBJECTS output proof");
            if (needsDwgLayerStateOutput
                && !inspectDwgLayerStateOutput(
                    view, debug || requireResolvedOwners))
                return reject("LayerStates DWG physical source/output binding");
            if (needsVisualStyleOutput
                && !inspectDxfVisualStyles(view, debug))
                return reject("VISUALSTYLE physical source identity/field binding");
            if (!inspectAcdsDxfHistory(view))
                return reject("ACDS history");
            if (needsDxfDynamicReplay
                && !inspectDxfDynamicBlockReplay(
                    view, debug || requireResolvedOwners))
                return reject("DXF dynamic typed/raw staged-body replay");
            if (needsDxfAssociativeReplay
                && !inspectDxfAssociativeReplay(
                    view, debug || requireResolvedOwners))
                return reject("DXF associative typed/raw staged-body replay");
            if (cData->sourceFormat == dx_source_format::DWG
                && cData->dwgReadOutcome.attempted
                && !inspectDwgPlotSettingsOutput(view))
                return reject("PLOTSETTINGS DWG source/output field and reference proof");
            if (needsDwgDynamicBlockOutput
                && !inspectDwgDynamicBlockOutput(
                    view, debug || requireResolvedOwners))
                return reject(
                    "dynamic-block graph/object/entity source-to-output binding");
            if (!inspectDwgViewportXrecords(view))
                return reject("VIEWPORT extension XRECORD physical source/output binding");
            if (needsRasterOutput && !inspectRasterOutput(view))
                return reject("raster objects");
            if (!underlayDefinitions.empty()) {
                try {
                    if (!UnderlayOutputPlan::inspectDefinitions(*dxfW, view, underlayDefinitions))
                        return reject("underlay definition output links");
                } catch (...) {
                    return reject("underlay definition output inspection");
                }
            }
            // Inspect the generated root projection before generic standard
            // object comparison. The NOD's exact source-to-output projection
            // is then available to qualify its one intentionally generated
            // root record without weakening other DICTIONARY comparisons.
            if (needsGeneratedRoots
                && !inspectGeneratedRootOutput(view))
                return reject("generated NOD roots");
            if (!cData->m_standardDwgObjectFrames.empty()
                && !inspectStandardDwgOutput(view))
                return reject("standard DWG object frame");
            return true;
        })) {
        delete dxfW; dxfW = nullptr; return false;
    }
    const bool needsShadeEntities = m_dxfShadeConsumerEntities;
    const bool needsFullStyles=!m_dxfFullStyleState.sources.empty();
    const bool needsMaterialReferences=!m_dxfMaterialReferenceState.sources.empty();
    const bool needsMlines=needsDxfMLineConsumerInspection();
    bool needsUnderlayReferences = !cData->underlays.empty()
        && cData->underlays.size() <= UnderlayOutputPlan::maxRecords;
    if (needsUnderlayReferences) try {
        std::set<std::uint32_t> identities;
        for (const auto* underlay : cData->underlays) {
            if (!underlay || !underlay->handle || underlay->handle == DRW::NoHandle ||
                underlay->sourceImportGeneration != cData->importGeneration ||
                !identities.insert(underlay->handle).second) {
                needsUnderlayReferences = false;
                break;
            }
        }
        const auto hasRawUnderlay = [](const dx_ifaceBlock* block) {
            if (!block) return false;
            for (const auto& event : block->rawEntities) {
                const auto name = layoutSymbolKey(event.record.name);
                if (name == "PDFUNDERLAY" || name == "DGNUNDERLAY" || name == "DWFUNDERLAY") return true;
            }
            return false;
        };
        if (needsUnderlayReferences && hasRawUnderlay(cData->mBlock)) needsUnderlayReferences = false;
        for (const auto* block : cData->blocks) {
            if (!needsUnderlayReferences) break;
            if (hasRawUnderlay(block)) needsUnderlayReferences = false;
        }
    } catch (...) { needsUnderlayReferences = false; }
    if (needsUnderlayReferences) {
        bool captured = false;
        try { captured = underlayPlan.captureReferences(*cData); }
        catch (...) {}
        if (!captured) {
            reportPreflightFailure("underlay reference output snapshot");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if ((needsUnderlayReferences || needsRasterOutput || needsDwgOle2FrameOutput || needsShadeEntities || needsFullStyles || needsMaterialReferences || needsMlines || m_ac1024BoundLineRequired)
        && !dxfW->setDxfEntitySectionsWriteInspector([this, underlayReferences = std::move(underlayPlan.references), needsUnderlayReferences, needsRasterOutput, needsDwgOle2FrameOutput, needsShadeEntities, needsFullStyles, needsMaterialReferences, needsMlines](const auto& view, auto section) {
            if (needsUnderlayReferences) {
                try {
                    if (section != "BLOCKS" && section != "ENTITIES") return false;
                    const auto& expected = section == "BLOCKS"
                        ? underlayReferences.blocks : underlayReferences.entities;
                    if (!UnderlayOutputPlan::inspectReferences(*dxfW, view, expected)) return false;
                } catch (...) { return false; }
            }
            return inspectAc1024BoundLineEntity(view,section)
                && (!needsMlines || inspectDxfMLineConsumers(view,section))
                && (!needsFullStyles || inspectDxfFullStyles(view,section))
                && (!needsMaterialReferences || inspectDxfCommonReferences(view,section,347,m_dxfMaterialReferenceState))
                && (!needsRasterOutput || inspectRasterImageEdges(view, section))
                && (!needsDwgOle2FrameOutput
                    || inspectDwgOle2FrameOutput(view, section))
                && (!needsShadeEntities || inspectDxfShadeConsumers(view, section));
        })) {
        delete dxfW; dxfW = nullptr; return false;
    }
    exportStage = "named-object dictionary output closure";
    if (!prepareDxfExportRootDictionaryOutput(
            v, debug, requireResolvedOwners, preflightState,
            sourceImageDictionary, backgroundRootEntries,
            materialDictionaries, materialRootEntries))
        return false;
    if (m_dxfLayerMaterialState.defaultPlotSourceActive
        && !dxfW->setDxfDefaultPlotStyleSourceHandles(
            m_dxfLayerMaterialState.defaultPlotDictionarySource,
            m_dxfLayerMaterialState.defaultPlotPlaceholderSource)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    exportStage = "GROUP output preparation";
    if (cData->groups.size() > GroupCaptureMaxRecords) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    // GROUP members use source entity IDs even after an earlier export. The
    // scoped identity guard already used for HATCH references must also apply
    // here, before adopting the GROUP list temporarily empties cData->groups.
    // All adapter models can carry deferred source references (including
    // ACDSDATA and TABLE raw companions), not only HATCH/GROUP graphs. Never
    // let one export replace their source namespace with minted output IDs.
    m_preserveGraphSourceIdentities = true;
    // Both the codec and the adapter's writeObjects callback consume these
    // lists during dxfW->write(), so retain adapter ownership and copy into
    // the codec's independent validation view.
    dxfW->setResolvedBackgroundHandles(
        std::move(m_backgroundHandlesToWrite));
    dxfW->setResolvedSunHandles(std::move(m_sunHandlesToWrite));
    dxfW->setResolvedLiveSectionHandles(m_liveSectionHandlesToWrite);
    exportStage = "DXF serialization and staged-output proof";
    bool success = false;
    if (appendedAcdsDataSection) {
        success = dxfW->write(this, v, binary);
    } else {
        if (!dxfW->adoptGroupsForWrite(cData->groups)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        m_standardDwgBorrowedGroups = &dxfW->groupsForWrite();
        struct GroupsRestore {
            dxfRW& codec;
            std::list<DRW_Group>& source;
            const std::vector<DRW_Group>*& borrowed;
            ~GroupsRestore() {
                borrowed = nullptr;
                codec.returnAdoptedGroupsForWrite(source);
            }
        } groupsRestore{*dxfW, cData->groups, m_standardDwgBorrowedGroups};
        if (!dxfW->adoptRawDxfSectionsForWrite(
                std::move(cData->rawDxfSections))) {
            // Let the GROUP scope guard restore source ownership before the
            // codec is destroyed by the common failure path below.
        } else {
            struct RawDxfSectionsRestore {
                dxfRW& codec;
                std::vector<DRW_RawDxfSection>& source;
                ~RawDxfSectionsRestore() {
                    codec.returnAdoptedRawDxfSections(source);
                }
            } restore{*dxfW, cData->rawDxfSections};
            success = dxfW->write(this, v, binary);
        }
    }
    if (!success && (debug || requireResolvedOwners)) {
        const DRW_OperationDiagnostic diagnostic = dxfW->getLastDiagnostic();
        std::cerr << "DXF export failed: " << diagnostic.code << ": "
                  << diagnostic.message;
        if (diagnostic.hasHandle)
            std::cerr << " handle=" << diagnostic.handle;
        std::cerr << '\n';
        for (const auto& omission : dxfW->leftOut()) {
            std::cerr << "DXF export omission detail: " << omission.first
                      << " count=" << omission.second << '\n';
        }
    }
    if (success) {
        const auto omission = dxfW->leftOut().find("PELLIPSE (not in this DXF version)");
        if (omission != dxfW->leftOut().end())
            std::cerr << "DXF export omitted PELLIPSE (not in this DXF version)\n";
    }
    if (success && cData->sourceFormat == dx_source_format::DWG
        && cData->dwgReadOutcome.attempted) {
        cData->m_opaqueDwgOutputQualifiedFrameIdentities.swap(
            m_pendingOpaqueDwgOutputQualificationFrameIdentities);
        cData->dwgReadOutcome.opaqueFramesOutputQualified =
            cData->m_opaqueDwgOutputQualifiedFrameIdentities.size();
    }
    if (success && m_standardDwgOutputInspected && m_standardDwgOutputFinalized)
        m_standardDwgOutputPublished = true;
    if (success && m_dwgPlotSettingsOutputInspected
        && m_dwgPlotSettingsOutputFinalized)
        m_dwgPlotSettingsOutputPublished = true;
    if (success && m_rasterOutputInspected && m_rasterOutputFinalized)
        m_rasterOutputPublished = true;
    if (success && m_generatedRootOutputInspected && m_generatedRootOutputFinalized)
        m_generatedRootOutputPublished = true;
    if (success && m_dxfAssociativeReplayPrepared
        && m_dxfAssociativeReplayInspected && cData != nullptr) {
        cData->associativeDxfImport.qualifiedRecords =
            m_dxfAssociativeReplayPreparedRecords;
    }
    delete dxfW;
    dxfW = nullptr;
    exportComplete = success;
    return success;
}

bool dx_iface::fileExport(const std::string& file, DRW::Version v, bool binary,
                          dx_data *fData, bool debug, bool requireResolvedOwners,
                          dx_dxfSourceTextPolicy sourceTextPolicy,
                          DRW::DxfTextWritePolicy targetTextPolicy,
                          dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy,
                          dx_dwgReadCompletenessPolicy readCompletenessPolicy){
    const bool previousOutputQualificationDebug =
        m_debugDwgOutputQualification;
    m_debugDwgOutputQualification = debug;
    struct OutputQualificationDebugScope {
        bool& value;
        bool previous;
        ~OutputQualificationDebugScope() { value = previous; }
    } outputQualificationDebugScope{
        m_debugDwgOutputQualification, previousOutputQualificationDebug};
    const bool ac1027GuardStrict = readCompletenessPolicy!=dx_dwgReadCompletenessPolicy::Legacy || requireResolvedOwners;
    const bool requireCompleteDwgRead =
        readCompletenessPolicy == dx_dwgReadCompletenessPolicy::RequireComplete
        || (readCompletenessPolicy == dx_dwgReadCompletenessPolicy::Legacy
            && requireResolvedOwners);
    StrictDxfExportLease strictExportLease(fData,ac1027GuardStrict);
    m_dwgLtypeControlOutputRequired = false;
    m_dwgLtypeControlOutputInspected = false;
    m_dwgOle2FrameOutputInspected = false;
    std::vector<DwgLtypeOutputBinding>().swap(
        m_dwgLtypeControlOutputBindings);
    std::unordered_map<std::uint32_t, std::size_t>().swap(
        m_dwgLtypeControlOutputBindingIndex);
    m_dwgLayerOutputInspected = false;
    std::vector<DwgLayerOutputBinding>().swap(m_dwgLayerOutputBindings);
    std::unordered_map<std::uint32_t, std::size_t>().swap(
        m_dwgLayerOutputBindingIndex);
    m_sunStudyOutputInspected = false;
    m_sunStudyRootSnapshot.reset();
    m_sunStudyOwnerSnapshot.reset();
    const char* exportStage = "output preparation";
    bool exportComplete = false;
    const struct ExportStageDiagnostic {
        const char*& stage;
        bool& complete;
        bool enabled;
        ~ExportStageDiagnostic() {
            if (enabled && !complete)
                std::cerr << "DXF export stopped during: " << stage << '\n';
        }
    } exportStageDiagnostic{exportStage, exportComplete,
                            debug || requireResolvedOwners};
    const bool previousCompleteOutputRequirement =
        m_requireCompleteDwgOutputQualification;
    m_requireCompleteDwgOutputQualification = false;
    struct CompleteOutputRequirementScope {
        bool& value;
        bool previous;
        ~CompleteOutputRequirementScope() { value = previous; }
    } completeOutputRequirementScope{
        m_requireCompleteDwgOutputQualification,
        previousCompleteOutputRequirement};
    m_pendingOpaqueDwgOutputQualificationFrameIdentities.clear();
    m_dwgProxyEntityClassIdToOutput.clear();
    m_dwgProxyEntityTargets.clear();
    m_dwgProxyEntityOutputs.clear();
    m_dwgProxyEntityGraphPlanned = false;
    struct DwgProxyClassOutputScope {
        dx_iface& owner;
        ~DwgProxyClassOutputScope() {
            owner.m_dwgProxyEntityClassIdToOutput.clear();
            owner.m_dwgProxyEntityTargets.clear();
            owner.m_dwgProxyEntityOutputs.clear();
            owner.m_dwgProxyEntityGraphPlanned = false;
        }
    } dwgProxyClassOutputScope{*this};
    struct PendingOutputQualificationScope {
        std::set<OpaqueDwgOutputKey>& identities;
        ~PendingOutputQualificationScope() { identities.clear(); }
    } pendingOutputQualificationScope{
        m_pendingOpaqueDwgOutputQualificationFrameIdentities};
    m_dxfMLineDependencySourceLivePreflightPassed=false;
    m_dwgIdBufferState = {};
    struct DwgIdBufferOutputScope {
        DwgIdBufferState& state;
        ~DwgIdBufferOutputScope() { state = {}; }
    } dwgIdBufferOutputScope{m_dwgIdBufferState};
    m_dxfHeaderMaterialState={};
    m_dxfLayerMaterialState.clear();
    m_dxfFullStyleState.clear();m_dxfMaterialReferenceState.clear();
    struct CommonReferenceScope {dx_iface& owner;~CommonReferenceScope(){
        owner.m_dxfHeaderMaterialState={};
        owner.m_dxfLayerMaterialState.clear();
        owner.m_dxfFullStyleState.clear();owner.m_dxfMaterialReferenceState.clear();
    }} commonReferenceScope{*this};
    m_dxfRenderPresetSources.clear(); m_dxfRenderPresetOwner = nullptr;
    m_dxfRenderPresetCount = 0u; m_dxfRenderPresetBytes = 0u; m_dxfRenderPresetInspected = false;
    struct RenderPresetScope {
        dx_iface& owner;
        ~RenderPresetScope() {
            decltype(owner.m_dxfRenderPresetSources){}.swap(owner.m_dxfRenderPresetSources);
            owner.m_dxfRenderPresetOwner = nullptr; owner.m_dxfRenderPresetGeneration = 0u;
            owner.m_dxfRenderPresetCount = 0u; owner.m_dxfRenderPresetBytes = 0u; owner.m_dxfRenderPresetInspected = false;
        }
    } renderPresetScope{*this};
    m_dxfVisualStyles.clear(); m_dxfVisualStyleOwner = nullptr;
    m_dxfVisualStyleGeneration = 0u;
    m_dxfVisualStyleOutputVersion = DRW::UNKNOWNV;
    m_dxfVisualStyleOutputBinary = false;
    m_dxfVisualStylesInspected = false;
    m_dxfVisualStyleOutputBytes = 0u;
    struct VisualStyleScope {
        dx_iface& owner;
        ~VisualStyleScope() {
            decltype(owner.m_dxfVisualStyles){}.swap(owner.m_dxfVisualStyles);
            owner.m_dxfVisualStyleOwner = nullptr;
            owner.m_dxfVisualStyleGeneration = 0u;
            owner.m_dxfVisualStyleOutputVersion = DRW::UNKNOWNV;
            owner.m_dxfVisualStyleOutputBinary = false;
            owner.m_dxfVisualStylesInspected = false;
            owner.m_dxfVisualStyleOutputBytes = 0u;
        }
    } visualStyleScope{*this};
    m_dwgDictionaryVarOutputSources.clear();
    m_dwgDictionaryVarOutputDictionaries.clear();
    m_dwgDictionaryVarOutputOwner = nullptr;
    m_dwgDictionaryVarOutputGeneration = 0u;
    m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarOutputBinary = false;
    m_dwgDictionaryVarsInspected = false;
    m_dwgDictionaryVarOutputBytes = 0u;
    struct DwgDictionaryVarOutputScope {
        dx_iface& owner;
        ~DwgDictionaryVarOutputScope() {
            decltype(owner.m_dwgDictionaryVarOutputSources){}.swap(
                owner.m_dwgDictionaryVarOutputSources);
            decltype(owner.m_dwgDictionaryVarOutputDictionaries){}.swap(
                owner.m_dwgDictionaryVarOutputDictionaries);
            owner.m_dwgDictionaryVarOutputOwner = nullptr;
            owner.m_dwgDictionaryVarOutputGeneration = 0u;
            owner.m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
            owner.m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
            owner.m_dwgDictionaryVarOutputBinary = false;
            owner.m_dwgDictionaryVarsInspected = false;
            owner.m_dwgDictionaryVarOutputBytes = 0u;
        }
    } dwgDictionaryVarOutputScope{*this};
    m_dwgScaleOutputSources.clear();
    m_dwgScaleOutputDictionaries.clear();
    m_dwgScaleOutputOwner = nullptr;
    m_dwgScaleOutputGeneration = 0u;
    m_dwgScaleOutputVersion = DRW::UNKNOWNV;
    m_dwgScaleTargetVersion = DRW::UNKNOWNV;
    m_dwgScaleOutputBinary = false;
    m_dwgScalesInspected = false;
    m_dwgScaleOutputBytes = 0u;
    struct DwgScaleOutputScope {
        dx_iface& owner;
        ~DwgScaleOutputScope() {
            decltype(owner.m_dwgScaleOutputSources){}.swap(
                owner.m_dwgScaleOutputSources);
            decltype(owner.m_dwgScaleOutputDictionaries){}.swap(
                owner.m_dwgScaleOutputDictionaries);
            owner.m_dwgScaleOutputOwner = nullptr;
            owner.m_dwgScaleOutputGeneration = 0u;
            owner.m_dwgScaleOutputVersion = DRW::UNKNOWNV;
            owner.m_dwgScaleTargetVersion = DRW::UNKNOWNV;
            owner.m_dwgScaleOutputBinary = false;
            owner.m_dwgScalesInspected = false;
            owner.m_dwgScaleOutputBytes = 0u;
        }
    } dwgScaleOutputScope{*this};
    m_dxfShadeConsumers.clear(); m_dxfShadeConsumerOwner = nullptr;
    m_dxfShadeConsumerBytes = 0u; m_dxfShadeConsumerSections = 0u; m_dxfShadeConsumerEntities = false;
    struct ShadeConsumerScope {
        dx_iface& owner;
        ~ShadeConsumerScope() {
            std::vector<DxfShadeConsumerSource>().swap(owner.m_dxfShadeConsumers);
            owner.m_dxfShadeConsumerOwner = nullptr; owner.m_dxfShadeConsumerGeneration = 0u;
            owner.m_dxfShadeConsumerBytes = 0u; owner.m_dxfShadeConsumerSections = 0u;
            owner.m_dxfShadeConsumerActive = false;
            owner.m_dxfShadeConsumerEntities = false;
        }
    } shadeConsumerScope{*this};
    m_xrecordWriteSources.clear(); m_xrecordWriteSourceHandles.clear(); m_xrecordWriteSourceOwner = nullptr; m_xrecordWriteSourceBytes = 0u;
    m_xrecordWriteDictionaries.clear(); m_xrecordWriteDictionaryHandles.clear();
    struct XrecordSourceScope {
        dx_iface& owner;
        ~XrecordSourceScope() {
            std::vector<DRW_XRecord>().swap(owner.m_xrecordWriteSources);
            std::vector<std::uint32_t>().swap(owner.m_xrecordWriteSourceHandles);
            std::vector<DRW_Dictionary>().swap(owner.m_xrecordWriteDictionaries);
            std::vector<std::uint32_t>().swap(owner.m_xrecordWriteDictionaryHandles);
            owner.m_xrecordWriteSourceOwner = nullptr;
            owner.m_xrecordWriteSourceBytes = 0u;
        }
    } xrecordSourceScope{*this};
    resetStandardDwgOutputProofs();
    struct OutputProofScope {
        dx_iface& owner;
        ~OutputProofScope() {
            if (!owner.m_standardDwgOutputPublished && !owner.m_rasterOutputPublished && !owner.m_generatedRootOutputPublished) owner.resetStandardDwgOutputProofs();
        }
    } outputProofScope{*this};
    m_standardDwgBorrowedGroups = nullptr;
    m_dwgViewportProjections.clear();
    m_dwgViewportXrecordOutputProofs.clear();
    m_dwgViewportXrecordsInspected = false;
    struct ViewportProjectionScope {
        decltype(m_dwgViewportProjections)& projections;
        decltype(m_dwgViewportXrecordOutputProofs)& xrecordProofs;
        bool& xrecordsInspected;
        ~ViewportProjectionScope() {
            projections.clear();
            xrecordProofs.clear();
            xrecordsInspected = false;
        }
    } viewportProjectionScope{m_dwgViewportProjections,
        m_dwgViewportXrecordOutputProofs, m_dwgViewportXrecordsInspected};
    m_mlineStyleNamesToWrite.clear();
    struct MLineStyleNameScope {
        decltype(m_mlineStyleNamesToWrite)& names;
        ~MLineStyleNameScope() { names.clear(); }
    } mlineStyleNameScope{m_mlineStyleNamesToWrite};
    m_sourceTextAdmission = {};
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
    m_dwgAerialTableStyleTablesInspected = false;
    m_dwgDictionaryDefaultOutputSources.clear();
    m_dwgDictionaryDefaultOutputSourceOwner = nullptr;
    m_dwgDictionaryDefaultOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgDictionaryDefaultOutputGeneration = 0u;
    m_dwgDictionaryDefaultOutputInspected = false;
    m_ac1027DefaultLayerInspected = false;
    m_ac1024DefaultLayersInspected = false;
    m_sortDictionaryHandles.clear();
    m_sortOwnerHandles.clear();
    m_sortDictionaryOutputs.clear();
    m_sortEmissionTables.clear();
    m_dwgSortEntsOutputSources.clear();
    m_dwgOmittedSortEntsOutputSources.clear();
    m_dwgSortEntsOutputSourceOwner = nullptr;
    m_dwgSortEntsOutputGeneration = 0u;
    m_dwgSortEntsOutputInspected = false;
    if (sourceTextPolicy == dx_dxfSourceTextPolicy::RequireValidSource) {
        m_sourceTextAdmission = fData == nullptr
            ? dx_dxfSourceTextAdmission{dx_dxfSourceTextStatus::EvidenceUnavailable, 0}
            : admitDxfSourceText(*fData);
        if (!m_sourceTextAdmission.admitted()) {
            const auto reason = m_sourceTextAdmission.status;
            const char* code = reason == dx_dxfSourceTextStatus::ImportNotSuccessful ? "import-not-successful"
                : reason == dx_dxfSourceTextStatus::ObservedIssues ? "observed-source-issues"
                : reason == dx_dxfSourceTextStatus::UnsupportedProfile ? "unsupported-source-profile"
                : reason == dx_dxfSourceTextStatus::UnknownRevision ? "unknown-source-revision"
                : "source-evidence-unavailable";
            try {
                std::cerr << "DXF source-text admission failed: " << code
                          << " issueMask=" << m_sourceTextAdmission.issueMask << '\n';
            } catch (...) { /* optional reporting cannot authorize publication */ }
            return false;
        }
    }
    m_hatchSourceHandles.clear();
    m_hatchTargets.clear();
    m_hatchOwnerAliases.clear();
    m_hatchOwnerBlocks.clear();
    m_hatchOwnerContext.clear();
    m_hatchPlanningFailed = false;
    m_preserveGraphSourceIdentities = false;
    struct HatchPlanScope {
        std::vector<std::uint32_t>& handles;
        std::unordered_map<std::uint32_t, HatchPublication>& targets;
        std::unordered_map<std::uint32_t, std::string>& aliases;
        std::unordered_map<std::string, bool>& blocks;
        std::string& context;
        bool& failed;
        bool& preserveIdentities;
        ~HatchPlanScope() {
            handles.clear(); targets.clear(); aliases.clear(); blocks.clear();
            context.clear(); failed = false; preserveIdentities = false;
        }
    } hatchPlanScope{m_hatchSourceHandles, m_hatchTargets, m_hatchOwnerAliases,
                     m_hatchOwnerBlocks, m_hatchOwnerContext, m_hatchPlanningFailed,
                     m_preserveGraphSourceIdentities};
    cData = fData;
    m_ac1024BoundLineRequired = fData && v==DRW::AC1024 && ac1027GuardStrict
        && fData->m_ac1024LineLayerReadToken
        && fData->m_ac1024GeneratedBlockCandidate
        && fData->m_ac1024LineLayerReadToken->lineSnapshot();
    m_ac1024BoundLineLayerInspected = false;
    m_ac1024BoundLineEntitiesInspected = false;
    m_ac1024BoundLineEmitted = m_ac1024BoundLayerEmitted = 0u;
    m_dwgDynamicBlockOutputSources.clear();
    m_dwgDynamicAssociativeDependencies.clear();
    m_dwgDynamicAssociativeGroups.clear();
    m_dwgDynamicAssociativeOutputProofs.clear();
    m_dwgDynamicBlockSourceFrameSnapshots.clear();
    m_dwgDynamicBlockEntityOutputSources.clear();
    m_dwgDynamicBlockOutputDictionaries.clear();
    m_dwgDynamicBlockOutputBlocks.clear();
    m_dwgDynamicBlockOutputOwners.clear();
    m_dwgDynamicBlockOutputSourceOwner = nullptr;
    m_dwgDynamicBlockOutputGeneration = 0u;
    m_dwgDynamicBlockOutputDictionary = 0u;
    m_dwgDynamicBlockOutputBlock = 0u;
    m_dwgDynamicBlockOutputPrepared = false;
    m_dwgDynamicBlockOutputInspected = false;
    struct DwgDynamicBlockOutputScope {
        dx_iface& owner;
        ~DwgDynamicBlockOutputScope() {
            owner.m_dwgDynamicBlockOutputSources.clear();
            owner.m_dwgDynamicAssociativeDependencies.clear();
            owner.m_dwgDynamicAssociativeGroups.clear();
            owner.m_dwgDynamicAssociativeOutputProofs.clear();
            owner.m_dwgDynamicBlockSourceFrameSnapshots.clear();
            owner.m_dwgDynamicBlockEntityOutputSources.clear();
            owner.m_dwgDynamicBlockOutputDictionaries.clear();
            owner.m_dwgDynamicBlockOutputBlocks.clear();
            owner.m_dwgDynamicBlockOutputOwners.clear();
            owner.m_dwgDynamicBlockOutputSourceOwner = nullptr;
            owner.m_dwgDynamicBlockOutputGeneration = 0u;
            owner.m_dwgDynamicBlockOutputDictionary = 0u;
            owner.m_dwgDynamicBlockOutputBlock = 0u;
            owner.m_dwgDynamicBlockOutputPrepared = false;
            owner.m_dwgDynamicBlockOutputInspected = false;
        }
    } dwgDynamicBlockOutputScope{*this};
    std::map<std::uint32_t,std::uint32_t> selectedBlockRecordXdicts;
    std::vector<std::pair<std::string, std::uint32_t>> backgroundRootEntries;
    m_acdsHistoryObjects.clear();
    m_acdsDxfHistoryObjects.clear();
    m_acdsDxfHistoryClasses.clear();
    m_acdsDxfHistoryReceipt = {};
    m_acdsDxfHistoryInspected = false;
    m_acdsDxfHistoryGeneration = 0u;
    m_acdsTypedHistoryObjects.clear();
    m_acdsTypedEvaluationGraphs.clear();
    m_acdsMaterialHandles.clear();
    m_dxfMaterialHandles.clear();
    m_dxfMaterialWriteSources.clear();
    m_customDxfDictionaryVarHandles.clear();m_dxfDictionaryVars.clear();m_dxfDictionaryVarOwner=nullptr;m_dxfDictionaryVarsInspected=false;
    m_dxfScales.clear(); m_dxfScaleState.dictionaries.clear(); m_dxfScaleState.owner=nullptr; m_dxfScalesInspected=false;
    m_dxfMLineStyles.clear(); m_dxfMLineStyleState={}; m_dxfMLineStylesInspected=false;
    m_dxfMLeaderStyles.clear(); m_dwgMLeaderStyleOutputSources.clear();
    m_dwgMLeaderStyleOutputOwner=nullptr;
    m_dwgMLeaderStyleOutputGeneration=0u;
    m_dwgMLeaderStylesInspected=false;
    m_dwgAerialMLeaderProofRequired=false;
    m_dwgAerialMLeaderTablesInspected=false;
    m_dwgMLineStyleOutputSources.clear();
    m_dwgMLineStyleOutputOwner=nullptr;
    m_dwgMLineStyleOutputGeneration=0u;
    m_dwgMLineStylesInspected=false;
    m_dwgLayoutOutputSources.clear();
    m_dwgNodDictionaryOutputSources.clear();
    m_dwgLayoutOutputDictionary = DRW_Dictionary{};
    m_dwgLayoutOutputNod = DRW_Dictionary{};
    m_dwgLayoutOutputNodComplete = false;
    m_dwgLayoutOutputNodHandle = 0u;
    m_dwgLayoutOutputNodHardOwner = 0;
    m_dwgLayoutOutputNodEntry = {};
    m_dwgLayoutOutputOwner = nullptr;
    m_dwgLayoutOutputGeneration = 0u;
    m_dwgLayoutOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayoutsObjectsInspected = false;
    m_dwgLayoutBlocksInspected = false;
    m_legacyLayoutBlocksInspected = false;
    m_dwgLayerStateOutputSource = {};
    m_dwgLayerStateOutputOwner = nullptr;
    m_dwgLayerStateOutputGeneration = 0u;
    m_dwgLayerStateOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayerStateOutputPrepared = false;
    m_dwgLayerStateOutputInspected = false;
    m_dwgLayerStateAppIdTableInspected = false;
    m_dwgLayerStateNestedInspected = false;
    m_dxfMLeaderStyleState={}; m_dxfMLeaderStylesInspected=false;
    m_dxfMLineLinetypes.clear();m_dxfMLineAppIds.clear();m_dxfMLineLinetypesInspected=false;m_dxfMLineLinetypeCount=0u;
    m_dxfMaterialWriteDictionaries.clear();
    m_dxfMaterialWriteReceipt = {};
    m_dxfMaterialWriteInspected = false;
    m_dwgAerialByBlockMaterialInspected = false;
    m_dwgAerialGlobalMaterialEedTablesInspected = false;
    m_dwgAerialGlobalMaterialEedObjectsInspected = false;
    m_dxfMaterialWriteRequired = false;
    m_backgroundHandlesToWrite.clear();
    m_sunHandlesToWrite.clear();
    m_liveSectionHandlesToWrite.clear();
    m_spatialFilterHandlesToWrite.clear();
    m_pointCloudExDictionaryHandle = 0u;
    m_pointCloudExDefinitionHandles.clear();
    m_pointCloudExReactorHandles.clear();
    m_pointCloudClassicDictionaryHandle = 0u;
    m_pointCloudClassicRootKey.clear();
    m_pointCloudClassicDefinitionHandles.clear();
    m_pointCloudClassicReactorHandles.clear();
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    DxfExportPreflightState preflightState;
    if (!prepareDxfExportPreflight(
            cData, v, binary, debug, requireResolvedOwners,
            readCompletenessPolicy, requireCompleteDwgRead,
            ac1027GuardStrict, preflightState))
        return false;
    std::string backgroundSunPairingFailure;
    if (!validateBackgroundSunCarrierPairs(
            *cData, backgroundSunPairingFailure)) {
        reportPreflightFailure(
            "Background/SUN typed/raw carrier pairing: "
            + backgroundSunPairingFailure);
        return false;
    }
    std::string sunGraphFailure;
    std::vector<std::uint32_t> sunDictionaryHandles;
    if (!collectSunOwnerGraph(*cData, v, m_sunHandlesToWrite,
                              sunDictionaryHandles,
                              sunGraphFailure)) {
        reportPreflightFailure("SUN owner graph closure: " + sunGraphFailure);
        return false;
    }
    for (const std::uint32_t handle : sunDictionaryHandles) {
        if (std::find(m_extensionDictionaryHandles.begin(),
                      m_extensionDictionaryHandles.end(), handle)
            == m_extensionDictionaryHandles.end())
            m_extensionDictionaryHandles.push_back(handle);
    }
    for (const DRW_Vport& vport : cData->VPorts) {
        if (vport.m_sunHandle != 0
            && std::find(m_sunHandlesToWrite.begin(),
                         m_sunHandlesToWrite.end(), vport.m_sunHandle)
                == m_sunHandlesToWrite.end()) {
            reportPreflightFailure("VPORT 361 SUN target is not in the validated owner graph");
            return false;
        }
        const bool hasShadePlotFields = vport.hasDxfShadePlotMode
            || vport.shadePlotMode != 0 || vport.hasDxfShadePlotHandle
            || vport.shadePlotHandle != 0;
        if (hasShadePlotFields && v < DRW::AC1021) {
            reportPreflightFailure(
                "VPORT shade-plot fields require a conservative AC1021+ target");
            return false;
        }
        if (vport.shadePlotMode < 0 || vport.shadePlotMode > 3) {
            reportPreflightFailure(
                "VPORT modern shade-plot modes lack a qualified target graph");
            return false;
        }
        if (vport.shadePlotHandle != 0) {
            reportPreflightFailure(
                "VPORT code-333 shade target lacks a qualified object closure");
            return false;
        }
    }
    if (!dxfProxyGraphicsPolicyPreserved(
            cData, v, proxyGraphicsPolicy))
        return false;
    if (!dxfDataLinkOutputGraphClosed(
            cData, debug, requireResolvedOwners))
        return false;
    if (!validateDxfOutputCaptureProfiles(
            cData, v, debug, requireResolvedOwners))
        return false;
    const bool hasCellStyleMapCarriers =
        !cData->cellStyleMaps.empty() || !cData->rawCellStyleMaps.empty();
    if (hasCellStyleMapCarriers
        && cData->sourceFormat != dx_source_format::DXF
        && cData->sourceFormat != dx_source_format::DWG) {
        reportPreflightFailure(
            "CELLSTYLEMAP output requires a qualified DXF or DWG source");
        return false;
    }
    if (hasCellStyleMapCarriers
        && cData->sourceFormat == dx_source_format::DXF
        && (cData->sourceVersion == DRW::UNKNOWNV
            || cData->sourceVersion != v
            || !cData->dxfReadOutcome.attempted
            || !cData->dxfReadOutcome.readReturned
            || !cData->dxfReadOutcome.operationSucceeded
            || cData->dxfReadOutcome.sourceVersion != cData->sourceVersion)) {
        reportPreflightFailure(
            "DXF-origin CELLSTYLEMAP replay requires the successful exact source version");
        return false;
    }
    if (cData->rawDictionaryDefaultCaptureFailed
        || cData->dictionaryDefaultImport.captureFailed
        || cData->dictionaryDefaultImport.resourceLimitExceeded) {
        reportPreflightFailure(
            "DICTIONARYWDFLT/PLACEHOLDER raw carrier capture incomplete or over budget");
        return false;
    }
    if (!validateDxfExportCoreGraphPreflight(
            cData, v, debug, requireResolvedOwners, preflightState))
        return false;
    if (!prepareDxfExportOutputRootProfile(
            cData, v, debug, requireResolvedOwners, preflightState))
        return false;
    if (!prepareDxfExportNamedObjectGraph(
            cData, v, binary, debug, requireResolvedOwners,
            readCompletenessPolicy, targetTextPolicy, preflightState,
            selectedBlockRecordXdicts, backgroundRootEntries))
        return false;
    if (preflightState.validateMLineStyles
        && m_extensionMLineStyleHandles.size() != cData->mLineStyles.size()) {
        reportPreflightFailure(
            "MLINESTYLE records are not fully reachable from the validated object graph");
        return false;
    }
    if (preflightState.validateMLeaderStyles
        && m_extensionMLeaderStyleHandles.size() != cData->mLeaderStyles.size()) {
        reportPreflightFailure(
            "MLEADERSTYLE records are not fully reachable from the validated object graph");
        return false;
    }
    if (preflightState.validateMLeaderStyles) {
        try {
            std::unordered_map<std::uint32_t, std::size_t> lineTypeTargets;
            std::unordered_map<std::uint32_t, std::size_t> textStyleTargets;
            std::unordered_map<std::uint32_t, std::size_t> mleaderStyleTargets;
            std::unordered_map<std::uint32_t, std::string> blockRecordTargets;
            struct AttDefTarget {
                std::size_t count{0};
                std::uint32_t owner{0};
            };
            struct MLeaderOwner {
                const DRW_MLeader* entity{nullptr};
                const dx_ifaceBlock* containingBlock{nullptr};
            };
            std::unordered_map<std::uint32_t, AttDefTarget> attDefTargets;
            std::unordered_map<std::uint32_t, std::size_t> otherTargets;
            std::vector<MLeaderOwner> mleaderEntities;
            const auto countTarget = [](auto& targets, std::uint32_t handle) {
                if (handle != 0 && handle != DRW::NoHandle)
                    ++targets[handle];
            };
            for (const DRW_LType& lineType : cData->lineTypes)
                countTarget(lineTypeTargets, lineType.handle);
            for (const DRW_Textstyle& textStyle : cData->textStyles)
                countTarget(textStyleTargets, textStyle.handle);
            for (const DRW_MLeaderStyle& style : cData->mLeaderStyles)
                countTarget(mleaderStyleTargets, style.handle);

            const auto countOtherTableHandles = [&otherTargets](
                    const auto& records) {
                for (const auto& record : records)
                    if (record.handle != 0 && record.handle != DRW::NoHandle)
                        ++otherTargets[record.handle];
            };
            countOtherTableHandles(cData->layers);
            countOtherTableHandles(cData->dimStyles);
            countOtherTableHandles(cData->VPorts);
            countOtherTableHandles(cData->views);
            countOtherTableHandles(cData->ucsList);
            countOtherTableHandles(cData->appIds);
            countOtherTableHandles(cData->dictionaries);
            countOtherTableHandles(cData->plotSettings);
            countOtherTableHandles(cData->sortEntsTables);
            countOtherTableHandles(cData->tables);
            countOtherTableHandles(cData->fields);
            countOtherTableHandles(cData->fieldLists);
            countOtherTableHandles(cData->dictionaryWithDefaults);
            countOtherTableHandles(cData->placeholders);
            countOtherTableHandles(cData->mLineStyles);
            countOtherTableHandles(cData->tableStyles);
            countOtherTableHandles(cData->detailViewStyles);
            countOtherTableHandles(cData->sectionViewStyles);
            countOtherTableHandles(cData->scales);
            countOtherTableHandles(cData->dictionaryVars);
            countOtherTableHandles(cData->xRecords);
            countOtherTableHandles(cData->materials);
            countOtherTableHandles(cData->backgrounds);
            countOtherTableHandles(cData->suns);
            countOtherTableHandles(cData->visualStyles);
            countOtherTableHandles(cData->proxyObjects);
            if (cData->namedObjectDictionary.handle != 0
                && cData->namedObjectDictionary.handle != DRW::NoHandle)
                ++otherTargets[cData->namedObjectDictionary.handle];

            const auto collectEntityTargets = [&] (
                    const std::list<DRW_Entity*>& entities,
                    const dx_ifaceBlock* containingBlock) {
                for (const DRW_Entity* entity : entities) {
                    if (entity == nullptr)
                        continue;
                    if (entity->eType == DRW::ATTDEF) {
                        const auto* attDef =
                            dynamic_cast<const DRW_Attdef*>(entity);
                        if (attDef != nullptr && attDef->handle != 0
                            && attDef->handle != DRW::NoHandle) {
                            AttDefTarget& target =
                                attDefTargets[attDef->handle];
                            if (target.count == 0)
                                target.owner = attDef->parentHandle;
                            ++target.count;
                        }
                    } else {
                        countTarget(otherTargets, entity->handle);
                    }
                    if (entity->eType == DRW::MLEADER) {
                        const auto* mleader =
                            dynamic_cast<const DRW_MLeader*>(entity);
                        if (mleader == nullptr)
                            return false;
                        mleaderEntities.push_back(
                            {mleader, containingBlock});
                    }
                }
                return true;
            };
            if ((cData->mBlock != nullptr
                    && !collectEntityTargets(
                        cData->mBlock->ent, cData->mBlock))) {
                reportPreflightFailure(
                    "MLEADER entity typed identity inventory");
                return false;
            }
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block != nullptr
                    && !collectEntityTargets(block->ent, block)) {
                    reportPreflightFailure(
                        "MLEADER entity typed identity inventory");
                    return false;
                }
            }

            // BLOCK_RECORD callbacks are authoritative. A BLOCK wrapper's
            // parentHandle is only the adapter's identity alias when that
            // table callback is absent; matching aliases do not create a
            // second target, while duplicate wrappers remain ambiguous.
            for (const DRW_Block_Record& record : cData->blockRecords) {
                if (record.handle == 0 || record.handle == DRW::NoHandle
                    || record.name.empty()
                    || !blockRecordTargets.emplace(
                        record.handle, record.name).second) {
                    reportPreflightFailure(
                        "MLEADERSTYLE BLOCK_RECORD target inventory is ambiguous");
                    return false;
                }
            }
            std::unordered_set<std::uint32_t> wrapperOnlyBlockHandles;
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block == nullptr || block->parentHandle == 0
                    || block->parentHandle == DRW::NoHandle)
                    continue;
                if (block->name.empty()) {
                    reportPreflightFailure(
                        "MLEADERSTYLE BLOCK wrapper target has no name");
                    return false;
                }
                const auto explicitRecord =
                    blockRecordTargets.find(block->parentHandle);
                if (explicitRecord != blockRecordTargets.end()) {
                    if (layoutSymbolKey(explicitRecord->second)
                        != layoutSymbolKey(block->name)) {
                        reportPreflightFailure(
                            "MLEADERSTYLE BLOCK_RECORD alias has conflicting names");
                        return false;
                    }
                    continue;
                }
                if (!wrapperOnlyBlockHandles.insert(block->parentHandle).second
                    || !blockRecordTargets.emplace(
                        block->parentHandle, block->name).second) {
                    reportPreflightFailure(
                        "MLEADERSTYLE BLOCK wrapper target is ambiguous");
                    return false;
                }
            }

            const auto hasUniqueTarget = [&lineTypeTargets, &textStyleTargets,
                                          &mleaderStyleTargets,
                                          &blockRecordTargets, &attDefTargets,
                                          &otherTargets](
                    std::uint32_t handle, int expectedKind) {
                if (handle == 0)
                    return true;
                const std::size_t lineTypes = lineTypeTargets.count(handle) != 0
                    ? lineTypeTargets.at(handle) : 0u;
                const std::size_t textStyles = textStyleTargets.count(handle) != 0
                    ? textStyleTargets.at(handle) : 0u;
                const std::size_t mleaderStyles =
                    mleaderStyleTargets.count(handle) != 0
                        ? mleaderStyleTargets.at(handle) : 0u;
                const std::size_t blockRecords =
                    blockRecordTargets.count(handle) != 0 ? 1u : 0u;
                const auto attDef = attDefTargets.find(handle);
                const std::size_t attDefs = attDef != attDefTargets.end()
                    ? attDef->second.count : 0u;
                const std::size_t others = otherTargets.count(handle) != 0
                    ? otherTargets.at(handle) : 0u;
                const std::size_t total = lineTypes + textStyles
                    + mleaderStyles + blockRecords + attDefs + others;
                const std::size_t expected = expectedKind == 0 ? lineTypes
                    : expectedKind == 1 ? blockRecords
                    : expectedKind == 2 ? textStyles : mleaderStyles;
                return total == 1u && expected == 1u;
            };
            for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
                if (!hasUniqueTarget(style.leaderLineTypeHandle.ref, 0)
                    || !hasUniqueTarget(style.arrowHeadBlockHandle.ref, 1)
                    || !hasUniqueTarget(style.textStyleHandle.ref, 2)
                    || !hasUniqueTarget(style.blockHandle.ref, 1)) {
                    reportPreflightFailure(
                        "MLEADERSTYLE property reference has a dangling, ambiguous, or wrong-kind target");
                    return false;
                }
            }

            const auto hasUniqueAttDefTarget = [&attDefTargets,
                                                 &lineTypeTargets,
                                                 &textStyleTargets,
                                                 &mleaderStyleTargets,
                                                 &blockRecordTargets,
                                                 &otherTargets](
                    std::uint32_t handle, std::uint32_t expectedOwner) {
                if (handle == 0 || expectedOwner == 0)
                    return false;
                const auto target = attDefTargets.find(handle);
                if (target == attDefTargets.end() || target->second.count != 1u
                    || target->second.owner != expectedOwner)
                    return false;
                const std::size_t otherKinds =
                    (lineTypeTargets.count(handle) != 0
                        ? lineTypeTargets.at(handle) : 0u)
                    + (textStyleTargets.count(handle) != 0
                        ? textStyleTargets.at(handle) : 0u)
                    + (mleaderStyleTargets.count(handle) != 0
                        ? mleaderStyleTargets.at(handle) : 0u)
                    + (blockRecordTargets.count(handle) != 0 ? 1u : 0u)
                    + (otherTargets.count(handle) != 0
                        ? otherTargets.at(handle) : 0u);
                return otherKinds == 0u;
            };
            std::string mleaderReferenceFailure;
            const auto validateMLeaderEntities =
                [this, &blockRecordTargets, &mleaderStyleTargets,
                 &hasUniqueTarget,
                 &hasUniqueAttDefTarget, &mleaderReferenceFailure, v](
                    const std::vector<MLeaderOwner>& entities) {
                const auto reject = [&mleaderReferenceFailure](
                        const char* reason) {
                    mleaderReferenceFailure = reason;
                    return false;
                };
                const auto isRootedStyle = [this](
                        std::uint32_t handle) {
                    return std::find(m_extensionMLeaderStyleHandles.begin(),
                                     m_extensionMLeaderStyleHandles.end(),
                                     handle)
                        != m_extensionMLeaderStyleHandles.end();
                };
                const auto expectedContainingOwner =
                    [this, &blockRecordTargets](const MLeaderOwner& owned) {
                    if (owned.containingBlock == nullptr)
                        return std::uint32_t{0};
                    if (owned.containingBlock != cData->mBlock)
                        return owned.containingBlock->parentHandle;
                    const std::string expectedName =
                        owned.entity != nullptr
                            && owned.entity->space == DRW::PaperSpace
                        ? "*PAPER_SPACE" : "*MODEL_SPACE";
                    std::uint32_t owner = 0;
                    std::size_t matches = 0;
                    for (const auto& target : blockRecordTargets) {
                        if (layoutSymbolKey(target.second) == expectedName) {
                            owner = target.first;
                            ++matches;
                        }
                    }
                    return matches == 1u ? owner : std::uint32_t{0};
                };
                for (const MLeaderOwner& owned : entities) {
                    const DRW_MLeader* entity = owned.entity;
                    if (entity == nullptr || entity->styleHandle.ref == 0
                        || !hasUniqueTarget(entity->styleHandle.ref, 3)
                        || mleaderStyleTargets.count(entity->styleHandle.ref)
                            != 1u
                        || !isRootedStyle(entity->styleHandle.ref))
                        return reject(
                            "style group-340 target is missing, wrong-kind, ambiguous, or unrooted");
                    const std::uint32_t owner = entity->parentHandle;
                    const std::uint32_t expectedOwner =
                        expectedContainingOwner(owned);
                    if (owner == 0 || owner == DRW::NoHandle
                        || blockRecordTargets.count(owner) != 1u
                        || expectedOwner == 0
                        || expectedOwner == DRW::NoHandle
                        || owner != expectedOwner)
                        return reject(
                            "entity group-330 owner does not match its containing BLOCK_RECORD");
                    const auto validateOptional = [&hasUniqueTarget](
                            std::uint32_t handle, int expectedKind) {
                        return handle == 0
                            || hasUniqueTarget(handle, expectedKind);
                    };
                    if (!validateOptional(
                            entity->leaderLineTypeHandle.ref, 0)
                        || !validateOptional(entity->arrowHeadHandle.ref, 1)
                        || !validateOptional(
                            entity->styleTextStyleHandle.ref, 2)
                        || !validateOptional(entity->styleBlockHandle.ref, 1))
                        return reject(
                            "entity groups 341-344 contain a dangling, ambiguous, or wrong-kind target");
                    if ((!entity->context.hasTextContents
                            && entity->context.textStyleHandle.ref != 0)
                        || !validateOptional(
                            entity->context.textStyleHandle.ref, 2)
                        || (!entity->context.hasContentsBlock
                            && entity->context.blockTableRecordHandle.ref != 0)
                        || !validateOptional(
                            entity->context.blockTableRecordHandle.ref, 1))
                        return reject(
                            "context group-340/341 target is absent from its content branch or has the wrong kind");
                    for (const DRW_MLeaderRoot& root : entity->context.roots) {
                        for (const DRW_MLeaderLeaderLine& line :
                             root.leaderLines) {
                            if (!validateOptional(
                                    line.lineTypeHandle.ref, 0)
                                || !validateOptional(line.arrowHandle.ref, 1))
                                return reject(
                                    "leader-line group-340/341 target has the wrong kind or is not unique");
                        }
                    }
                    if (v > DRW::AC1021
                        && (!entity->arrowHeads.empty()
                            || !entity->blockLabels.empty()))
                        return reject(
                            "AC1021 legacy reference arrays cannot be represented by the selected target version");
                    if (v <= DRW::AC1021) {
                        for (const DRW_MLeader::ArrowHeadEntry& entry :
                             entity->arrowHeads) {
                            if (!validateOptional(entry.handle.ref, 1))
                                return reject(
                                    "legacy arrowhead group-345 target is not a unique BLOCK_RECORD");
                        }
                        if (!entity->blockLabels.empty()
                            && !entity->context.hasContentsBlock)
                            return reject(
                                "legacy block-label array has no block content context");
                        for (const DRW_MLeader::BlockLabelEntry& entry :
                             entity->blockLabels) {
                            if (!hasUniqueAttDefTarget(
                                    entry.attDefHandle.ref,
                                    entity->context.blockTableRecordHandle.ref))
                                return reject(
                                    "legacy block-label group-330 target is not a unique ATTDEF in the content BLOCK_RECORD");
                        }
                    }
                }
                return true;
            };
            if (!validateMLeaderEntities(mleaderEntities)) {
                reportPreflightFailure(std::string(
                    "MLEADER entity owner/reference graph closure: ")
                    + mleaderReferenceFailure);
                return false;
            }
        } catch (...) {
            reportPreflightFailure(
                "MLEADERSTYLE property-reference inventory allocation");
            return false;
        }
    }
    if (preflightState.hasMLineEntity) {
        try {
            std::unordered_map<std::uint32_t, const DRW_MLineStyle*> styles;
            styles.reserve(cData->mLineStyles.size());
            for (const DRW_MLineStyle& style : cData->mLineStyles) {
                if (!styles.emplace(style.handle, &style).second) {
                    reportPreflightFailure(
                        "MLINE style handle is ambiguous");
                    return false;
                }
            }
            std::unordered_set<std::uint32_t> reachableStyles;
            reachableStyles.reserve(m_extensionMLineStyleHandles.size());
            reachableStyles.insert(m_extensionMLineStyleHandles.begin(),
                                   m_extensionMLineStyleHandles.end());
            const auto validateMLineEntities = [this, &styles,
                                                &reachableStyles](
                    const std::list<DRW_Entity*>& entities) {
                for (const DRW_Entity* entity : entities) {
                    if (entity == nullptr || entity->eType != DRW::MLINE)
                        continue;
                    const auto* mline = dynamic_cast<const DRW_MLine*>(entity);
                    if (mline == nullptr || mline->styleHandle == 0
                        || mline->styleHandle == DRW::NoHandle)
                        return false;
                    const auto style = styles.find(mline->styleHandle);
                    if (style==styles.end()) return false;
                    const auto source=m_dxfMLineStyles.find(mline->styleHandle);
                    const bool selectedCountProjection=source!=m_dxfMLineStyles.end()
                        && source->second.countChanged && mline->numLines!=style->second->elements.size();
                    if (reachableStyles.count(mline->styleHandle) != 1u
                        || (mline->numLines != style->second->elements.size() && !selectedCountProjection)
                        || (style->second->name.empty() && !m_mlineStyleNamesToWrite.count(mline->styleHandle)))
                        return false;
                    const bool authority=cData->sourceFormat==dx_source_format::DXF
                        && source!=m_dxfMLineStyles.end() && source->second.dictionaryOrigin;
                    if (!authority && !mline->styleName.empty()
                        && layoutSymbolKey(mline->styleName)!=layoutSymbolKey(style->second->name)) return false;
                    if (!m_mlineStyleNamesToWrite.count(mline->styleHandle))
                        m_mlineStyleNamesToWrite.emplace(mline->styleHandle,style->second->name);
                }
                return true;
            };
            if ((cData->mBlock != nullptr
                 && !validateMLineEntities(cData->mBlock->ent))) {
                reportPreflightFailure(
                    "MLINE code-340 style target/name or element count is invalid");
                return false;
            }
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block != nullptr
                    && !validateMLineEntities(block->ent)) {
                    reportPreflightFailure(
                        "MLINE code-340 style target/name or element count is invalid");
                    return false;
                }
            }
        } catch (...) {
            reportPreflightFailure("MLINE style-reference inventory allocation");
            return false;
        }
    }
    if (!prepareDxfMLineConsumers(v,binary)) {
        reportPreflightFailure("MLINE original redundant-name/reference binding");
        return false;
    }
    for (const std::uint32_t handle : m_tableStyleDictionaryHandles) {
        if (std::find(m_extensionDictionaryHandles.begin(),
                      m_extensionDictionaryHandles.end(), handle)
            == m_extensionDictionaryHandles.end())
            m_extensionDictionaryHandles.push_back(handle);
    }
    for (const std::uint32_t handle : m_tableStylesToEmit) {
        if (std::find(m_extensionTableStyleHandles.begin(),
                      m_extensionTableStyleHandles.end(), handle)
            == m_extensionTableStyleHandles.end())
            m_extensionTableStyleHandles.push_back(handle);
    }
    if (preflightState.includeNamedObjectRoot) {
        const char* visualStyleFailure = nullptr;
        if (!validateVisualStyleReferences(*cData, v,
                                           &visualStyleFailure)) {
            reportPreflightFailure(visualStyleFailure != nullptr
                                       ? visualStyleFailure
                                       : "VISUALSTYLE reference closure");
            return false;
        }
    }
    const DRW_Dictionary* sourceImageDictionary = nullptr;
    if (!prepareDxfExportWriterInputPlan(
            file, v, binary, debug, requireResolvedOwners, targetTextPolicy,
            exportStage, sourceImageDictionary))
        return false;
    bool appendedAcdsDataSection = false;
    std::vector<DRW_Dictionary> materialDictionaries;
    std::vector<std::pair<std::string, std::string>> materialRootEntries;
    if (!prepareDxfExportClassAndMaterialOutput(
            v, debug, requireResolvedOwners, selectedBlockRecordXdicts,
            appendedAcdsDataSection, materialDictionaries,
            materialRootEntries))
        return false;
    return prepareDxfExportOutputAndWrite(
        v, binary, debug, requireResolvedOwners, exportStage, exportComplete,
        preflightState, sourceImageDictionary, backgroundRootEntries,
        materialDictionaries, materialRootEntries, appendedAcdsDataSection);
}
