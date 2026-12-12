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

bool dx_iface::validateDwgAssociativeCompletePreflight(
        dx_data* cData, bool requireCompleteDwgRead) {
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
    return true;
}

template<typename Report>
bool dx_iface::validateDxfExportModelDocPreflight(
        dx_data* cData, DRW::Version v, DxfExportPreflightState& state,
        const Report& reportPreflightFailure) {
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
    if (!validateDwgAssociativeCompletePreflight(
            cData, requireCompleteDwgRead)) return false;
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
    if (!validateDxfExportModelDocPreflight(
            cData, v, state, reportPreflightFailure)) return false;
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

template<typename Report>
bool dx_iface::stageDxfExportGeoData(
        DRW::Version v, bool debug, bool requireResolvedOwners,
        std::map<std::uint32_t,std::uint32_t>& selectedBlockRecordXdicts,
        const Report& reportPreflightFailure) {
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
    return true;
}

template<typename Report>
bool dx_iface::stageDxfExportSpatialViewAndBackground(
        dx_data* cData, DRW::Version v, DxfExportPreflightState& preflightState,
        std::vector<std::pair<std::string,std::uint32_t>>& backgroundRootEntries,
        const Report& reportPreflightFailure) {
    std::vector<std::uint32_t> backgroundDictionaryHandles;
    std::vector<std::uint32_t> backgroundHandles;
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
    if (!stageDxfExportGeoData(
            v, debug, requireResolvedOwners, selectedBlockRecordXdicts,
            reportPreflightFailure)) return false;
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
    return stageDxfExportSpatialViewAndBackground(
        cData, v, preflightState, backgroundRootEntries, reportPreflightFailure);
}
