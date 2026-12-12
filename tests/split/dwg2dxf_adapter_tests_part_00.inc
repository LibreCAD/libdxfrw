#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

class DwgBlockOwnershipTestAccess {
public:
    static void markSortEntsEntriesComplete(DRW_SortEntsTable& table) {
        table.m_dwgEntriesComplete = true;
    }
};

template <typename T, typename = void>
struct ExposesDbColorTypedBaseline : std::false_type {};
template <typename T>
struct ExposesDbColorTypedBaseline<T,
    std::void_t<decltype(std::declval<T&>().typedBaseline)>> : std::true_type {};
static_assert(!ExposesDbColorTypedBaseline<dx_data::DwgDbColorEedSource>::value,
              "DBCOLOR source baseline must not expose mutable variant pointees");
static_assert(!std::is_assignable<decltype((std::declval<dx_data&>()
                  .dwgDbColorEedSourceRecords().begin()->second
                  .appIds.front().handleRef)), std::uint32_t>::value,
              "DBCOLOR source handle evidence must not be mutable by consumers");

class DrwMLeaderProxyTestAccess {
public:
    static bool markParsedAc1021(DRW_MLeader& entity) {
        DRW_ProxyGraphicsProvenance& provenance =
            entity.m_proxyGraphicsProvenance;
        if (entity.proxyGraphics.empty()
            || entity.numProxyGraph
                != static_cast<int>(entity.proxyGraphics.size()))
            return false;
        provenance.origin = DRW_ProxyGraphicsOrigin::ParsedDwg;
        provenance.encoding = DRW_ProxyGraphicsEncoding::DwgBitStream;
        provenance.sourceVersion = DRW::AC1021;
        provenance.sourceCodePage.clear();
        provenance.countCode = 0;
        provenance.declaredByteCount = entity.proxyGraphics.size();
        return true;
    }
};

class DxIfaceExtensionGraphTestAccess {
public:
    static void attachDxfWriter(dx_iface& interface_, dx_data& data,
                                dxfRW& writer) {
        interface_.cData = &data;
        interface_.currentBlock = data.mBlock;
        interface_.dxfW = &writer;
    }
    static bool prepareGeoData(dx_iface& interface_, dx_data& data) {
        interface_.cData = &data;
        return interface_.prepareDwgGeoDataOutput(false);
    }
    static bool prepareRasterVariables(dx_iface& interface_, dx_data& data) {
        interface_.cData = &data;
        return interface_.prepareDwgRasterVariablesOutput(DRW::AC1018, false);
    }
    static bool prepareWipeoutVariables(dx_iface& interface_, dx_data& data) {
        interface_.cData = &data;
        return interface_.prepareDwgWipeoutVariablesOutput(DRW::AC1018, false);
    }
    static void setOpaqueClassFrame(dx_data& data, std::uint64_t generation,
                                    std::uint32_t handle, int type,
                                    const char* className, const char* recordName) {
        DRW_UnsupportedObject frame;
        frame.m_handle = handle;
        frame.m_objectType = type;
        frame.m_className = className;
        frame.m_recordName = recordName;
        data.m_opaqueDwgSourceFrames[{generation, handle}] = std::move(frame);
    }
    static void eraseOpaqueClassFrame(dx_data& data, std::uint64_t generation,
                                      std::uint32_t handle) {
        data.m_opaqueDwgSourceFrames.erase({generation, handle});
    }
    static bool unchangedGeoData(dx_iface& interface_) {
        return interface_.hasUnchangedDwgGeoDataGraphs();
    }
    static bool dbColorEedDependencies(const dx_iface& interface_,
                                       const dx_data& data) {
        return interface_.hasUnchangedDwgDbColorEedDependencies(data);
    }
    static bool prepare(dx_iface& interface_, dx_data& data,
                        bool includeNamedObjectRoot = false) {
        return interface_.prepareExtensionObjectGraph(
            &data, includeNamedObjectRoot);
    }
    static bool validateSortEnts(dx_iface& interface_, const dx_data& data) {
        return interface_.validateSortEntsGraph(data, true);
    }
    static bool seedSortEntsSourceProof(
            dx_data& data, const DRW_Dictionary& ownerDictionary,
            const DRW_SortEntsTable& table, int resolvedType) {
        const dx_data::StandardDwgFrameKey ownerKey{
            data.importGeneration, ownerDictionary.handle};
        const dx_data::StandardDwgFrameKey tableKey{
            data.importGeneration, table.handle};
        dx_data::StandardDwgObjectFrame ownerFrame;
        ownerFrame.generation = data.importGeneration;
        ownerFrame.raw.m_handle = ownerDictionary.handle;
        ownerFrame.raw.m_parentHandle = ownerDictionary.parentHandle;
        ownerFrame.raw.m_objectType = dwgObjType::DICTIONARY;
        ownerFrame.raw.m_version = data.sourceVersion;
        ownerFrame.payloadMatched = true;
        ownerFrame.typedBaseline =
            std::make_shared<const DRW_Dictionary>(ownerDictionary);
        DRW_UnsupportedObject tableFrame;
        tableFrame.m_handle = table.handle;
        tableFrame.m_parentHandle = table.parentHandle;
        tableFrame.m_objectType = resolvedType;
        tableFrame.m_version = data.sourceVersion;
        tableFrame.m_isCustomClass = true;
        tableFrame.m_recordName = "SORTENTSTABLE";
        tableFrame.m_className = "AcDbSortentsTable";
        try {
            return data.m_standardDwgObjectFrames.emplace(
                       ownerKey, std::move(ownerFrame)).second
                && data.m_opaqueDwgSourceFrames.emplace(
                       tableKey, std::move(tableFrame)).second;
        } catch (...) {
            return false;
        }
    }
    static bool seedDimensionAssociationFrame(
            dx_data& data, const DRW_DimensionAssociation& association) {
        const dx_data::StandardDwgFrameKey key{
            data.importGeneration, association.handle};
        DRW_UnsupportedObject frame;
        frame.m_handle = association.handle;
        frame.m_parentHandle = association.parentHandle;
        frame.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
        try {
            return data.m_opaqueDwgSourceFrames.emplace(key, frame).second
                && data.m_opaqueDwgSourceFrameIdentities.insert(key).second;
        } catch (...) {
            return false;
        }
    }
    static bool prepareDxfLayerPlot(dx_iface& interface_, dx_data& data,
                                   DRW::Version version, bool strict) {
        interface_.cData = &data;
        return interface_.prepareDxfLayerPlot(version, strict);
    }

    static const std::vector<std::uint32_t>& cellStyleMapHandles(
        const dx_iface& interface_) {
        return interface_.m_extensionCellStyleMapHandles;
    }

    static const std::vector<std::uint32_t>& materialHandles(
        const dx_iface& interface_) {
        return interface_.m_extensionMaterialHandles;
    }

    static const std::string& failureDetail(const dx_iface& interface_) {
        return interface_.m_extensionGraphFailureDetail;
    }

    static bool extensionDictionaryQueued(const dx_iface& interface_,
                                          std::uint32_t handle) {
        return std::find(interface_.m_extensionDictionaryHandles.begin(),
                         interface_.m_extensionDictionaryHandles.end(), handle)
            != interface_.m_extensionDictionaryHandles.end();
    }

    static bool materialSourcesUnchanged(const dx_iface& interface_) {
        return interface_.hasUnchangedExtensionMaterialSources();
    }

    static void seedLayerTableControlSource(dx_data& data,
            std::uint32_t handle, std::uint32_t xDictHandle) {
        data.m_dxfLayerControlHandle = handle;
        data.m_dxfLayerControlXDictHandle = xDictHandle;
        data.m_dxfLayerControlGeneration = data.importGeneration;
        data.m_dxfLayerControlSourceSeen = true;
        data.m_dxfLayerControlCaptureFailed = false;
    }

    static void setLayerTableControlDictionary(dx_data& data,
                                                std::uint32_t handle) {
        data.m_dxfLayerControlXDictHandle = handle;
    }
};

class DxfDimensionDstyleTestAccess {
public:
    static void setStyleHandle(DRW_Dimension& dimension,
                               std::uint32_t handle) {
        dimension.dimStyleH.code = 5;
        dimension.dimStyleH.ref = handle;
        dimension.dimStyleH.ref64 = handle;
    }
};

class DxfLeaderDstyleTestAccess {
public:
    static void setStyleHandle(DRW_Leader& leader, std::uint32_t handle) {
        leader.dimStyleH.code = 5;
        leader.dimStyleH.ref = handle;
        leader.dimStyleH.ref64 = handle;
    }
};

class DrwEntityEncodeTestAccess {
public:
    static void setParsedDwgProxy(DRW_Entity& entity, DRW::Version version) {
        entity.m_proxyGraphicsProvenance = {
            DRW_ProxyGraphicsOrigin::ParsedDwg,
            DRW_ProxyGraphicsEncoding::DwgBitStream,
            version, {}, 0,
            static_cast<std::uint64_t>(entity.proxyGraphics.size()), false};
    }
};

template<class Record> class RasterProductionProbe final : public Record {
public:
    using Record::parseDwg;
};

class DxIfaceStandardDwgCaptureTestAccess {
public:
    static bool ac1021DictionaryVarBindingControls(dx_iface& reader, dx_data& data) ;
    static bool ac1021DictionaryVarBinding(dx_iface& reader, const dx_data& data) {
        return reader.hasBoundAc1021DictionaryVarSource(data);
    }
    static void setPlotSourceCaptureFailure(dx_data& data,bool value) noexcept {
        data.m_tableDxfSource.plotSourceCaptureFailed=value;
    }
    static bool legacyPlotLayerIsIsolated(const dx_data& data) noexcept {
        const auto& source=data.m_tableDxfSource;
        const auto resource=source.resources.find(0x10u);
        const auto audit=source.resourceOriginAudits.find(0x10u);
        return resource!=source.resources.end() && audit!=source.resourceOriginAudits.end() && audit->second
            &&resource->second.legacyPlotLayerRawTypedMatched && !resource->second.rawTypedMatched
            &&resource->second.rawTypedMismatch && audit->second->legacyPlotLayerBodyMatched
            &&audit->second->legacyPlotLayerOriginBound && !audit->second->bodyMatched && !audit->second->originBound;
    }
    static bool legacyPlotLayersAreIsolated(const dx_data& data) noexcept {
        const auto& source=data.m_tableDxfSource;
        if (data.layers.size()!=2u || source.resourceOriginRecords!=2u
            || source.resourceOriginInputs.size()!=2u || source.resourceOriginAudits.size()!=2u)
            return false;
        for (const auto& layer:data.layers) {
            const auto resource=source.resources.find(layer.handle);
            const auto audit=source.resourceOriginAudits.find(layer.handle);
            if(resource==source.resources.end() || audit==source.resourceOriginAudits.end() || !audit->second
                || !resource->second.legacyPlotLayerRawTypedMatched || resource->second.rawTypedMatched
                || !audit->second->legacyPlotLayerBodyMatched || !audit->second->legacyPlotLayerOriginBound
                || audit->second->bodyMatched || audit->second->originBound) return false;
        }
        const auto report=dx_iface::plotStyleSourceReport(data);
        return report.legacyLayerInventoryMatched&&report.legacyLiveLayerInventoryMatched&&report.legacyLayerReferencesMatched
            &&!report.legacyLayerMatched;
    }
    static bool inspectLegacyNullPlotLayers(const dxfRW::DxfTablesWriteView& view,
                                           const std::map<std::uint32_t, UTF8STRING>& rows) noexcept {
        return dx_iface::inspectLegacyNullPlotLayers(view,rows);
    }
    static bool legacyPlotRootIsIsolated(const dx_data& data) noexcept {
        const auto& source=data.m_tableDxfSource;
        const auto resource=source.resources.find(0xCu);
        const auto audit=source.structuralAudits.find(0xCu);
        return source.legacyPlotAc1018Selected && resource!=source.resources.end()
            && audit!=source.structuralAudits.end() && audit->second
            && resource->second.legacyPlotRootRawTypedMatched && !resource->second.rawTypedMatched
            && audit->second->legacyPlotRootBodyMatched && audit->second->legacyPlotRootOriginBound
            && !audit->second->bodyMatched && !audit->second->originBound;
    }
    static bool prepareDwgLayoutSource(dx_iface& iface, dx_data& data,
                                       DRW::Version version,
                                       bool debug = false) noexcept {
        iface.cData = &data;
        return iface.prepareDwgLayouts(version, debug);
    }
    static bool dwgLayoutSourceUnchanged(const dx_iface& iface) noexcept {
        return iface.hasUnchangedDwgLayoutOutputSources();
    }
    static bool hasExactAc1024AerialLayoutSource(
            const dx_iface& iface) noexcept {
        const auto model = iface.m_dwgLayoutOutputSources.find(0x22u);
        const auto layout1 = iface.m_dwgLayoutOutputSources.find(0x59u);
        const auto layout2 = iface.m_dwgLayoutOutputSources.find(0x5Eu);
        if (model == iface.m_dwgLayoutOutputSources.end()
            || layout1 == iface.m_dwgLayoutOutputSources.end()
            || layout2 == iface.m_dwgLayoutOutputSources.end())
            return false;
        return iface.m_dwgLayoutOutputSources.size() == 3u
            && model->second.model.name == "Model"
            && model->second.extensionDictionary.handle == 0x301u
            && std::count(model->second.extensionXRecordHandles.begin(),
                          model->second.extensionXRecordHandles.end(),
                          0x302u) == 1u
            && layout1->second.model.name == "Layout1"
            && layout2->second.model.name == "Layout2"
            && iface.m_dwgLayoutOutputDictionary.handle == 0x1Au
            && iface.m_dwgLayoutOutputNodHandle == 0x0Cu
            && iface.m_dwgLayoutOutputNodEntry.m_name == "ACAD_LAYOUT"
            && iface.m_dwgLayoutOutputNodEntry.m_handle == 0x1Au
            && !iface.m_dwgLayoutOutputNodComplete;
    }
    static bool hasStagedLayoutExtension(const dx_iface& iface) noexcept {
        return std::find(iface.m_extensionDictionaryHandles.begin(),
                         iface.m_extensionDictionaryHandles.end(), 0x301u)
                    != iface.m_extensionDictionaryHandles.end()
            && std::find(iface.m_extensionXRecordHandles.begin(),
                         iface.m_extensionXRecordHandles.end(), 0x302u)
                    != iface.m_extensionXRecordHandles.end();
    }
    static bool qualifiedAerialAdvMaterial(
            const dx_iface& iface, const dx_data& data,
            const dx_ac1024_aerial_advmaterial_wire::Profile& profile =
                dx_ac1024_aerial_advmaterial_wire::first) noexcept {
        return iface.hasQualifiedAc1024AerialAdvMaterial(data, profile);
    }
    static bool writeXRecordWithSourceCompatibility(
            dx_iface& iface, DRW_XRecord& record,
            bool* useAdskMaterialCompatibility = nullptr,
            bool* useAdskMaterialWideCompatibility = nullptr) {
        return iface.writeXRecordWithSourceCompatibility(
            record, useAdskMaterialCompatibility, nullptr, nullptr, nullptr,
            useAdskMaterialWideCompatibility);
    }
    static bool qualifiedAerialDiffuseBump(
            const dx_iface& iface, const dx_data& data) noexcept {
        return iface.hasQualifiedAc1024AerialDiffuseBump(data);
    }
    static bool qualifiedAerialMaterialAppId(dx_iface& iface,
                                             dx_data& data) noexcept {
        iface.cData = &data;
        return iface.hasQualifiedAerialMaterialAppIdSource();
    }
    static std::vector<std::uint8_t>& aerialMaterialAppIdWire(
            dx_iface& iface, bool control) noexcept {
        return control ? iface.m_dwgAerialMaterialAppIdControl.raw.m_rawBytes
                       : iface.m_dwgAerialMaterialAppId.raw.m_rawBytes;
    }
    static bool qualifiedAerialOtherMaterialEed(
            dx_iface& iface, dx_data& data, std::uint32_t handle) noexcept {
        iface.cData = &data;
        return iface.hasQualifiedAc1024AerialOtherMaterialEed(data, handle);
    }
    static bool qualifiedAerialGlobalMaterialEed(
            dx_iface& iface, dx_data& data) noexcept {
        iface.cData = &data;
        return iface.hasQualifiedAc1024AerialGlobalMaterialEed(data);
    }
    static std::uint8_t& aerialAdvMaterialRawFirstByte(dx_data& data) {
        return data.m_standardDwgObjectFrames.at(
            {data.importGeneration, 0x2C4u}).raw.m_rawBytes.front();
    }
    static DRW_UnsupportedObject& aerialAdvMaterialRawFrame(
            dx_data& data, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at(
            {data.importGeneration, handle}).raw;
    }
    static bool hasCurrentDwgLayerControlSourceProof(
            const dx_iface& iface, const dx_data& data) noexcept {
        return iface.hasCurrentDwgLayerControlSourceProof(data);
    }
    static std::uint8_t layerControlXDictFlag(const dx_data& data) noexcept {
        return data.m_dwgLayerControlPublication.m_xDictFlag;
    }
    static std::size_t layerControlPublishedMemberCount(
            const dx_data& data) noexcept {
        return data.m_dwgLayerControlPublication.m_controlHandles.size();
    }
    static bool layerControlPublicationSeen(const dx_data& data) noexcept {
        return data.m_dwgLayerControlPublicationSeen;
    }
    static bool layerControlCaptureFailed(const dx_data& data) noexcept {
        return data.m_dwgLayerControlCaptureFailed;
    }
    static bool layerControlSessionCaptureFailed(
            const dx_iface& iface) noexcept {
        return iface.m_dwgLayerControlSourceCaptureFailed;
    }

    // Synthetic receipt for profile-guard controls; physical-source tests
    // separately prove that real captured frames match their typed payloads.
    static void seedVisualStyleProfileFrame(dx_data& data,
                                            std::uint32_t handle, int type) {
        dx_data::StandardDwgObjectFrame frame;
        frame.generation = data.importGeneration;
        frame.raw.m_objectType = type;
        frame.payloadMatched = true;
        data.m_standardDwgObjectFrames[{data.importGeneration, handle}] = frame;
    }
    static void eraseVisualStyleProfileFrame(dx_data& data,
                                             std::uint32_t handle) {
        data.m_standardDwgObjectFrames.erase({data.importGeneration, handle});
    }
    static bool prepareEmptyWipeoutVariablesClass(dx_iface& iface,
                                                   const std::string& appName,
                                                   std::int32_t instances) ;

    static bool prepareMLineStyleOutputSource(dx_iface& iface,
                                              DRW::Version target) {
        return iface.prepareDwgMLineStyles(target);
    }

    static void setMLineStyleOutputHandle(dx_iface& iface,
                                          std::uint32_t handle) {
        iface.m_extensionMLineStyleHandles.assign(1u, handle);
    }

    static std::size_t mLineStyleOutputSourceCount(
            const dx_iface& iface) noexcept {
        return iface.m_dwgMLineStyleOutputSources.size();
    }

    static bool mLineStyleOutputSourcesUnchanged(
            const dx_iface& iface) noexcept {
        return iface.hasUnchangedDwgMLineStyleOutputSources();
    }

    static void copyAc1027MaterialSourceProof(const dx_data& source,
                                               dx_data& projection) {
        projection.dwgClassCoverage = source.dwgClassCoverage;
        projection.m_opaqueDwgSourceFrames = source.m_opaqueDwgSourceFrames;
        projection.m_opaqueDwgSourceFrameIdentities =
            source.m_opaqueDwgSourceFrameIdentities;
        projection.m_opaqueDwgSourceFrameRetainedBytes =
            source.m_opaqueDwgSourceFrameRetainedBytes;
        projection.m_classEvidenceImports = source.m_classEvidenceImports;
        projection.m_classEvidenceFailure = source.m_classEvidenceFailure;
        projection.m_classEvidenceAttempt = source.m_classEvidenceAttempt;
        projection.m_classEvidenceGeneration = source.m_classEvidenceGeneration;
        projection.m_classEvidenceHighWater = source.m_classEvidenceHighWater;
        projection.m_classEvidenceOwner = source.m_classEvidenceOwner;
        projection.m_classEvidenceBytes = source.m_classEvidenceBytes;
        projection.m_classEvidenceByteLimit = source.m_classEvidenceByteLimit;
        projection.m_classEvidenceCountLimit = source.m_classEvidenceCountLimit;
        projection.m_classEvidenceFallback = source.m_classEvidenceFallback;
        projection.m_classSourceReports = source.m_classSourceReports;
        projection.m_classSourceFailure = source.m_classSourceFailure;
        projection.m_classSourceFailureGeneration =
            source.m_classSourceFailureGeneration;
    }

    static bool copyStandardObjectFrame(const dx_data& source,
                                        dx_data& projection,
                                        std::uint32_t handle) {
        const dx_data::StandardDwgFrameKey key{source.importGeneration, handle};
        const auto found = source.m_standardDwgObjectFrames.find(key);
        return found != source.m_standardDwgObjectFrames.end()
            && projection.m_standardDwgObjectFrames.emplace(*found).second;
    }

    static bool selectPhysicalAc1024AerialLayoutProjection(
            const dx_data& source, dx_data& projection) ;

    static bool dynamicBlockOwnerDictionaryProfile(
            const dx_data& data, std::uint32_t handle) noexcept {
        return dx_iface::testAc1024DynamicBlockOwnerDictionary(data, handle);
    }

    static bool selectPhysicalAc1021RasterVariablesGraph(
            const dx_data& source, dx_data& projection,
            std::uint32_t handle) ;

    static bool selectPhysicalAc1021TableStyleGraph(
            const dx_data& source, dx_data& projection) ;

    static bool selectPhysicalAc1021RecomposeDataGraph(
            const dx_data& source, dx_data& projection) ;

    static bool selectPhysicalAc1021CellStyleMapGraph(
            const dx_data& source, dx_data& projection) ;

    static bool selectPhysicalAc1021AcDsDecomposeDataGraph(
            const dx_data& source, dx_data& projection) ;

    static bool selectPhysicalAc1021SiberiaDictionaryGraph(
            const dx_data& source, dx_data& projection) ;

    static bool selectPhysicalMLineStyleGraph(
            const dx_data& source, dx_data& projection) ;

    static void setScaleExtensionHandles(
            dx_iface& iface, const std::vector<std::uint32_t>& handles) {
        iface.m_extensionScaleHandles = handles;
    }

    static void setDictionaryVarExtensionHandles(
            dx_iface& iface, const std::vector<std::uint32_t>& handles) {
        iface.m_extensionDictionaryVarHandles = handles;
    }

    static void retainStandardFrames(const dx_data& source,
                                    dx_data& projection,
                                    const std::set<std::uint32_t>& handles) {
        for (const std::uint32_t handle : handles) {
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame != source.m_standardDwgObjectFrames.end())
                projection.m_standardDwgObjectFrames.emplace(*frame);
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(key);
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
        }
        projection.dictionaryCaptureFailed = source.dictionaryCaptureFailed;
        projection.xRecordCaptureFailed = source.xRecordCaptureFailed;
        projection.dictionaryRetainedRecords =
            source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries =
            source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.xRecordRetainedRecords = source.xRecordRetainedRecords;
        projection.xRecordRetainedItems = source.xRecordRetainedItems;
        projection.xRecordRetainedBytes = source.xRecordRetainedBytes;
    }

    static void retainDictionaries(dx_data& data,
                                   const std::set<std::uint32_t>& keep) ;

    static bool collectAc1024AcdsOpaqueProxyObjects(
            const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
            std::vector<std::uint32_t>& materialHandles, bool debug = false) {
        return dx_iface::collectAc1024AcdsOpaqueProxyObjects(
            data, objects, materialHandles, debug);
    }

    static DRW_UnsupportedObject& mutableStandardRaw(dx_data& data, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).raw;
    }
    static DRW_UnsupportedObject& mutableOpaqueRaw(dx_data& data, std::uint32_t handle) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, handle});
    }
    static const DRW_UnsupportedObject& opaqueRaw(
            const dx_data& data, std::uint32_t handle) {
        return data.m_opaqueDwgSourceFrames.at(
            {data.importGeneration, handle});
    }
    static std::size_t geoDataSourceRoleCount(const dx_data& data) {
        return data.m_dwgGeoDataSourceRoles.size();
    }
    static bool geoDataSourceRoleMatches(const dx_data& data,
            const dx_data::GeoDataKey& key, std::int32_t version,
            std::uint32_t host) {
        const auto found = data.m_dwgGeoDataSourceRoles.find(key);
        return found != data.m_dwgGeoDataSourceRoles.end()
            && found->second.first == version && found->second.second == host;
    }
    static void setGeoHostSourceProfile(dx_data& data, bool eligible) {
        data.m_dwgGeoHostProfile = eligible;
    }
    // Test-only projection: retain the physical GEODATA graph and its
    // original private receipts, but omit unrelated source object families.
    // It is not a claim that the original whole drawing can be exported.
    static bool selectPhysicalGeoDataGraph(dx_data& data,
                                           std::uint32_t dictionary,
                                           std::uint32_t object) ;
    static bool selectPhysicalDbColorGraph(const dx_data& source,
            dx_data& projection, std::uint32_t colorHandle,
            std::uint32_t dictionaryHandle, std::uint32_t appIdHandle) ;
    static bool selectPhysicalModelDocViewStyleGraph(
            const dx_data& source, dx_data& projection) ;
    static bool selectPhysicalDictionaryDefaultGraph(
            const dx_data& source, dx_data& projection) ;
    static bool selectPhysicalAc1021MLeaderStyleGraph(
            const dx_data& source, dx_data& projection) ;
    static void setDbColorEedSourceBytes(dx_data& data, std::size_t bytes) {
        data.dwgDbColorEedRetainedBytes = bytes;
    }
    static dx_data::DwgDbColorEedSource* mutableDbColorEedSource(
            dx_data& data, const dx_data::DwgDbColorKey& key) {
        const auto found = data.dwgDbColorEedSources.find(key);
        return found == data.dwgDbColorEedSources.end() ? nullptr : &found->second;
    }
    static bool makeLayerStateOutputProjection(
            const dx_data& source, dx_data& projection,
            const std::vector<std::uint32_t>& dictionaryHandles,
            std::uint32_t xrecordHandle) ;

    static bool makeEmptyAc1021LayerStateProjection(dx_data& data,
                                                     std::uint32_t& control,
                                                     std::uint32_t& extension) ;

    static bool makeAc1021EmptyLayerExtensionProjection(
            dx_data& data, std::uint32_t layerHandle,
            std::uint32_t dictionaryHandle) ;

    static bool inspectLayerStateDependencyViews(dx_iface& iface, dx_data& data,
            const dxfRW::DxfTablesWriteView& tables,
            const dxfRW::DxfObjectsWriteView& objects) {
        iface.cData = &data;
        return iface.inspectAc1024LayerStateDependencyViews(tables, objects);
    }

    static bool consistentLayerStateSourceGraph(dx_iface& iface, dx_data& data) {
        iface.cData = &data;
        return iface.hasConsistentAc1024LayerStateSourceGraph();
    }

    static bool ac1021LayerStateWireControls(dx_iface& iface, dx_data& data) ;

    static bool layerStateSourceGraphControls(dx_iface& iface, dx_data& data) ;

    static bool layerStateScaleClassContextControls(dx_iface& iface, dx_data& data) ;

    static bool layerStateScaleClassResetControls(dx_iface& iface, dx_data& original) {
        if (iface.m_dwgLayerStateScaleSourceOwner != &original
            || iface.m_dwgLayerStateScalePublications.empty()) return false;
        dx_data next;
        const bool opened = iface.fileImport("/dev/null/libdxfrw-missing-scale.dwg", &next, false);
        iface.cData = &original;
        return !opened && iface.m_dwgLayerStateScalePublications.empty()
            && iface.m_dwgLayerStateScaleSourceOwner == nullptr
            && !iface.m_dwgLayerStateScaleCaptureFailed;
    }

    static bool layerStateAppIdContextControls(dx_iface& iface, dx_data& data) ;

    static bool aerialMaterialAppIdSourceControls(dx_iface& iface,
                                                  dx_data& data) ;

    static bool mechanicalGlobalMaterialEedWireControls(dx_iface& iface,
                                                         dx_data& data) ;

    static bool mechanicalGlobalTileSourceControls(dx_iface& iface, dx_data& data) ;

    static bool mechanicalMaterialQualified(dx_iface& iface, dx_data& data) {
        iface.cData = &data;
        return iface.hasQualifiedAc1024MechanicalGlobalTileSources(data);
    }

    static bool aerialGlobalMaterialEedSourceControls(dx_iface& iface,
                                                       dx_data& data) ;

    static bool aerialOtherMaterialEedSourceControls(
            dx_iface& iface, dx_data& data, std::uint32_t handle) ;

    static bool aerialTileSourceControls(dx_iface& iface, dx_data& data) ;

    static bool qualifiedAerialFbxAssets(dx_iface& iface, dx_data& data) {
        iface.cData = &data;
        return iface.hasQualifiedAc1024AerialFbxAssetFrames(data);
    }

    static bool aerialFbxAssetSourceControls(dx_iface& iface, dx_data& data) ;

    static bool aerialAdvMaterialSourceControls(dx_iface& iface,
                                                dx_data& data) ;

    static bool writeAerialMaterialAppIdSourceFrames(
            const dx_iface& iface) {
        const char* prefix = std::getenv("LIBDXFRW_APPID_RESEARCH_CAPTURE");
        if (prefix == nullptr || *prefix == '\0') return true;
        const std::array<std::pair<std::string, const std::vector<std::uint8_t>*>, 2>
            outputs{{
                {std::string(prefix) + "-appid.raw",
                 &iface.m_dwgAerialMaterialAppId.raw.m_rawBytes},
                {std::string(prefix) + "-appid-control.raw",
                 &iface.m_dwgAerialMaterialAppIdControl.raw.m_rawBytes}
            }};
        for (const auto& output : outputs) {
            std::error_code error;
            if (std::filesystem::exists(output.first, error) || error
                || output.second == nullptr || output.second->empty())
                return false;
            std::ofstream file(output.first,
                std::ios::binary | std::ios::out | std::ios::trunc);
            if (!file) return false;
            file.write(reinterpret_cast<const char*>(output.second->data()),
                       static_cast<std::streamsize>(output.second->size()));
            if (!file) return false;
        }
        return true;
    }

    static bool writeAerialAdvMaterialSourceFrames(
            const dx_data& data) ;

    static bool prepareLayerStateOutput(dx_iface& iface,
                                        DRW::Version targetVersion) {
        return iface.prepareDwgLayerStateOutput(targetVersion, false);
    }
    static bool inspectLayerStateAppIdTables(dx_iface& iface,
                                             const dxfRW::DxfTablesWriteView& view) {
        return iface.inspectDwgLayerStateAppIdTables(view);
    }
    static bool inspectLayerStateNestedObjects(dx_iface& iface,
                                               const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgLayerStateNestedObjects(view);
    }
    static bool prepareSelectedLayerStateGraph(dx_iface& iface, dx_data& data, bool binary) {
        iface.cData = &data;
        iface.m_standardDwgOutputNameProofs.clear();
        iface.m_standardDwgOutputNameBytes = 0u;
        iface.m_standardDwgOutputNamesInspected = false;
        iface.m_standardDwgLayerControlOutputProof = {};
        iface.m_pendingOpaqueDwgOutputQualificationFrameIdentities.clear();
        iface.m_extensionScaleHandles.clear();
        for (const auto& scale : data.scales) iface.m_extensionScaleHandles.push_back(scale.handle);
        return iface.prepareDwgLayerStateOutput(DRW::AC1024, true)
            && iface.prepareDwgScales(DRW::AC1024, binary, true);
    }
    static bool inspectSelectedLayerStateGraphTables(dx_iface& iface,
                                                       const dxfRW::DxfTablesWriteView& view) {
        return iface.inspectDwgLayerStateAppIdTables(view)
            && iface.inspectStandardDwgTablesOutput(view);
    }
    static bool inspectSelectedLayerStateGraphObjects(dx_iface& iface,
                                                        const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgScales(view, true) && iface.inspectDwgLayerStateOutput(view, true);
    }
    static bool finalizeSelectedLayerStateGraph(const dx_iface& iface) {
        return iface.finalizeDwgLayerStateOutputDependencies();
    }
    static bool ac1024LayerStateAdmissionControls(dx_iface& iface, dx_data& data) ;
    static bool unrelatedLayerStateBaselineSkips(dx_iface& iface, dx_data& data,
                                                 std::uint32_t handle) {
        auto frame = data.m_standardDwgObjectFrames.find({data.importGeneration, handle});
        if (frame == data.m_standardDwgObjectFrames.end()) return false;
        const auto* baseline = dynamic_cast<const DRW_Dictionary*>(
            frame->second.typedBaseline.get());
        if (!baseline) return false;
        auto unrelated = std::make_shared<DRW_Dictionary>(*baseline);
        const auto root = std::find_if(unrelated->m_entries.begin(), unrelated->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES";
            });
        if (root == unrelated->m_entries.end()) return false;
        root->m_name = "UNRELATED_ROOT";
        const auto saved = frame->second.typedBaseline;
        frame->second.typedBaseline = unrelated;
        const bool skipped = iface.prepareDwgLayerStateOutput(DRW::AC1024, false)
            && !iface.m_dwgLayerStateOutputPrepared;
        frame->second.typedBaseline = saved;
        return skipped;
    }
    static bool layerStateOutputPrepared(const dx_iface& iface) {
        return iface.m_dwgLayerStateOutputPrepared;
    }
    static bool layerStateOutputHasRecord(const dx_iface& iface) {
        return iface.m_dwgLayerStateOutputSource.hasLayerStateRecord;
    }
    static bool layerStateDictionaryQueued(const dx_iface& iface,
                                           std::uint32_t handle) {
        return std::find(iface.m_extensionDictionaryHandles.begin(),
                         iface.m_extensionDictionaryHandles.end(), handle)
            != iface.m_extensionDictionaryHandles.end();
    }
    static bool layerStateSourceUnchanged(const dx_iface& iface) {
        return iface.hasUnchangedDwgLayerStateOutputSource();
    }
    static bool layerStateXRecordQueued(const dx_iface& iface,
                                        std::uint32_t handle) {
        return std::find(iface.m_extensionXRecordHandles.begin(),
                         iface.m_extensionXRecordHandles.end(), handle)
            != iface.m_extensionXRecordHandles.end();
    }
    static bool layerStateCompatibilityRecord(
            const dx_iface& iface, const DRW_XRecord& record) {
        return iface.isDwgLayerStateCompatibilityRecord(record);
    }
    static void attachDxfWriter(dx_iface& iface, dxfRW* writer) {
        iface.dxfW = writer;
    }
    static const DRW_UnsupportedObject* opaqueSourceFrame(
            const dx_data& data, std::uint64_t generation,
            std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find(
            {generation, handle});
        return found == data.m_opaqueDwgSourceFrames.end()
            ? nullptr : &found->second;
    }
    static const DRW_UnsupportedObject* standardSourceFrame(
            const dx_data& data, std::uint64_t generation,
            std::uint32_t handle) {
        const auto found = data.m_standardDwgObjectFrames.find(
            {generation, handle});
        return found == data.m_standardDwgObjectFrames.end()
            ? nullptr : &found->second.raw;
    }
    static bool replaceStandardDictionaryBaseline(
            dx_data& data, std::uint32_t handle,
            std::shared_ptr<const DRW_TableEntry> replacement,
            std::shared_ptr<const DRW_TableEntry>& previous) {
        const auto found = data.m_standardDwgObjectFrames.find(
            {data.importGeneration, handle});
        if (found == data.m_standardDwgObjectFrames.end()) return false;
        previous = found->second.typedBaseline;
        found->second.typedBaseline = std::move(replacement);
        return true;
    }
    static std::size_t standardSourceFrameCount(const dx_data& data) {
        return data.m_standardDwgObjectFrames.size();
    }
    static std::vector<std::uint32_t> standardDictionarySourceHandles(
            const dx_data& data, std::uint64_t generation) {
        std::vector<std::uint32_t> handles;
        for (const auto& entry : data.m_standardDwgObjectFrames) {
            if (entry.first.first == generation
                && entry.second.raw.m_objectType == 42)
                handles.push_back(entry.first.second);
        }
        return handles;
    }
    static bool standardDwgOutputQualified(const dx_iface& iface,
                                           std::uint64_t generation,
                                           std::uint32_t handle) {
        const auto proof = iface.m_standardDwgOutputProofs.find(handle);
        return proof != iface.m_standardDwgOutputProofs.end()
            && proof->second.generation == generation;
    }
    static void printStandardDwgOutputProofHandles(
            const dx_iface& iface, std::uint64_t generation) {
        std::cout << "standard DWG output-proof handles:";
        for (const auto& proof : iface.m_standardDwgOutputProofs) {
            if (proof.second.generation != generation)
                continue;
            std::cout << " 0x" << std::hex << proof.first << std::dec;
        }
        std::cout << '\n';
    }
    static std::size_t opaqueSourceFrameCount(const dx_data& data) {
        return data.m_opaqueDwgSourceFrames.size();
    }
    static void printOpaqueSourceFrames(const dx_data& data,
                                        std::uint64_t generation) ;
    static void printStandardSourceFrames(const dx_data& data,
                                         std::uint64_t generation) ;
    static void printAcDsHistorySourceFrames(const dx_data& data) {
        for (const DRW_UnsupportedObject& frame : data.acdsHistoryDwgFrames) {
            std::cerr << " acds handle=" << frame.m_handle
                      << " type=" << frame.m_objectType
                      << " record=" << frame.m_recordName
                      << " class=" << frame.m_className
                      << " custom=" << frame.m_isCustomClass
                      << " owner=" << frame.m_parentHandle
                      << " blockOwner=" << frame.m_blockOwnerHandle
                      << " xdict=" << frame.m_xDictHandle
                      << " reactors=";
            for (std::size_t index = 0u;
                 index < frame.m_reactorHandles.size(); ++index)
                std::cerr << (index == 0u ? "" : ",")
                          << frame.m_reactorHandles[index];
            std::cerr << " commonEvidence="
                      << static_cast<unsigned>(frame.m_commonLinkEvidence)
                      << " offset=" << frame.m_objectOffset
                      << " size=" << frame.m_objectSize
                      << " dataStorage=" << frame.m_hasDataStorage
                      << " rawBodyBytes=" << frame.m_rawBytes.size()
                      << '\n';
        }
    }
    static void printUnrepresentedSourceFrameIdentities(
            const dx_data& data, std::uint64_t generation) {
        std::size_t unrepresented = 0u;
        for (const dx_data::StandardDwgFrameKey& identity :
                data.m_opaqueDwgSourceFrameIdentities) {
            const bool acdsFramePresent = std::any_of(
                data.acdsHistoryDwgFrames.begin(),
                data.acdsHistoryDwgFrames.end(),
                [&identity](const DRW_UnsupportedObject& frame) {
                    return frame.m_handle == identity.second;
                });
            if (identity.first != generation
                || data.m_opaqueDwgSourceFrames.count(identity) != 0u
                || data.m_standardDwgObjectFrames.count(identity) != 0u
                || acdsFramePresent)
                continue;
            ++unrepresented;
            std::cerr << " unrepresentedSourceFrameIdentity handle="
                      << identity.second << '\n';
        }
        std::cerr << " sourceFrameIdentityProjection generation="
                  << generation << " unrepresented=" << unrepresented << '\n';
    }
    static void printStandardObjectPayloadSummaries(
            const dx_data& data, std::uint64_t generation) ;
    static bool opaqueOutputQualified(const dx_data& data,
            std::uint64_t generation, std::uint32_t handle) {
        return data.m_opaqueDwgOutputQualifiedFrameIdentities.count(
            {generation, handle}) == 1u;
    }
    static std::uint32_t remapOutputHandle(
            const dx_iface& iface, std::uint32_t sourceHandle) {
        return iface.dxfW == nullptr ? 0u
            : iface.dxfW->remapHandle(sourceHandle);
    }
    static bool tableStylesInspected(const dx_iface& iface) {
        return iface.m_dwgTableStylesInspected;
    }
    static std::size_t tableStyleOutputSourceCount(const dx_iface& iface) {
        return iface.m_dwgTableStyleOutputSources.size();
    }
    static std::size_t opaqueOutputQualificationCount(const dx_data& data) {
        return data.m_opaqueDwgOutputQualifiedFrameIdentities.size();
    }
    static bool captureDwgMLeaderStyleSources(dx_iface& iface,
                                              dx_data& data) {
        iface.cData = &data;
        iface.m_extensionMLeaderStyleHandles.clear();
        for (const DRW_MLeaderStyle& style : data.mLeaderStyles)
            iface.m_extensionMLeaderStyleHandles.push_back(style.handle);
        return iface.prepareDxfMLeaderStyles(
            DRW::AC1024, false, DRW::DxfTextWritePolicy::RequireLossless);
    }
    static bool unchangedDwgMLeaderStyleSources(const dx_iface& iface) {
        return iface.hasUnchangedDwgMLeaderStyleOutputSources();
    }
    static void reportOpaqueOutputGaps(const dx_data& data) ;
    static bool opaqueSourceIsEntityType(const dx_data& data,
            std::uint64_t generation, std::uint32_t handle, int type) {
        const auto key = std::make_pair(generation, handle);
        const auto frame = data.m_opaqueDwgSourceFrames.find(key);
        return data.m_opaqueDwgSourceFrameIdentities.count(key) == 1u
            && frame != data.m_opaqueDwgSourceFrames.end()
            && frame->second.m_objectType == type
            && frame->second.m_isEntity
            && frame->second.m_handle == handle;
    }
    static bool opaqueSourceHasType(const dx_data& data,
            std::uint64_t generation, std::uint32_t handle, int type,
            bool entity) {
        const auto key = std::make_pair(generation, handle);
        const auto generic = data.m_opaqueDwgSourceFrames.find(key);
        if (generic != data.m_opaqueDwgSourceFrames.end())
            return data.m_opaqueDwgSourceFrameIdentities.count(key) == 1u
                && generic->second.m_objectType == type
                && generic->second.m_isEntity == entity
                && generic->second.m_handle == handle;
        const auto standard = data.m_standardDwgObjectFrames.find(key);
        return !entity && data.m_opaqueDwgSourceFrameIdentities.count(key) == 1u
            && standard != data.m_standardDwgObjectFrames.end()
            && standard->second.raw.m_objectType == type
            && !standard->second.raw.m_isEntity
            && standard->second.raw.m_handle == handle;
    }
    static const DRW_Ole2Frame* ole2FrameSource(
            const dx_data& data, std::uint64_t generation,
            std::uint32_t handle) {
        const auto found = data.m_dwgOle2FrameSources.find(
            {generation, handle});
        return found == data.m_dwgOle2FrameSources.end()
            ? nullptr : &found->second;
    }
    static bool stageOpaqueOutputQualification(dx_iface& iface,
                                               std::uint32_t handle) {
        return iface.recordOpaqueDwgOutputQualification(handle);
    }
    static std::size_t pendingOpaqueOutputQualificationCount(
            const dx_iface& iface) {
        return iface.m_pendingOpaqueDwgOutputQualificationFrameIdentities.size();
    }
    static bool pendingOpaqueOutputQualificationComplete(
            const dx_iface& iface) {
        return iface.hasCompletePendingOpaqueDwgOutputQualification();
    }
    static std::size_t opaqueSourceFrameRetainedBytes(const dx_data& data) {
        return data.m_opaqueDwgSourceFrameRetainedBytes;
    }
    static void seedOpaqueSourceFrameRetainedBytes(
            dx_data& data, std::size_t bytes) {
        data.m_opaqueDwgSourceFrameRetainedBytes = bytes;
    }
    static std::size_t xrecordWriteSourceBytes(const dx_iface& iface) { return iface.m_xrecordWriteSourceBytes; }
    static std::pair<std::size_t,std::size_t> xrecordWriteSourceCounts(const dx_iface& iface) {
        return {iface.m_xrecordWriteSources.size(),iface.m_xrecordWriteDictionaries.size()};
    }
    static void xrecordWriteSourceLimit(dx_iface& iface, std::size_t bytes) { iface.m_xrecordWriteSourceByteLimit = bytes; }
    static bool standardSourceEligible(const dx_data& data, std::uint32_t handle) {
        const auto found = data.m_standardDwgObjectFrames.find({data.importGeneration,handle});
        if (found == data.m_standardDwgObjectFrames.end()) return false;
        const auto& frame = found->second;
        return frame.typedBaseline && frame.payloadMatched && !frame.opaquePayload && frame.hasNoObservedTextDecodeIssues()
            && drwDwgCommonLinkEvidenceValidated(frame.raw.m_commonLinkEvidence)
            && (!frame.sourceCodePageFieldPresent || frame.sourceCodePageRecognized);
    }
    static bool standardOutputHas(const dx_iface& iface, std::uint32_t handle) {
        return iface.m_standardDwgOutputPublished && iface.m_standardDwgOutputFinalized && iface.m_standardDwgOutputProofs.count(handle) == 1u;
    }
    static void setLegacyDictionaryMembershipFault(dx_data& data, unsigned mode, bool restore) {
        auto& frame = data.m_standardDwgObjectFrames.at({data.importGeneration, 0xB010u});
        if (mode == 0u) frame.membershipSeen = restore;
        else if (mode == 1u) frame.dictionaryMembership.m_complete = restore;
        else frame.dictionaryMembership.m_dictionaryHandle = restore ? 0xB010u : 0xB011u;
    }
    static bool rasterDictionaryCommon(const dx_iface& iface) { return iface.m_rasterDictionaryCommonCompared; }
    static bool rasterFinal(const dx_iface& iface, std::size_t count) {
        return iface.m_rasterOutputFinalized && iface.m_rasterOutputProofs.size() == count && iface.m_rasterDictionaryCommonCompared;
    }
    static bool generatedRoots(dx_iface& iface, const dxfRW::DxfObjectsWriteView& view) { return iface.inspectGeneratedRootOutput(view); }
    static bool inspectEmptyNodChildren(dx_iface& iface, dx_data& data,
            const dxfRW::DxfObjectsWriteView& view) {
        iface.cData = &data;
        return iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool emptyNodChildrenSelected(const dx_iface& iface) {
        return iface.m_ac1024EmptyNodChildrenSelected;
    }
    static bool finalizeEmptyNodChildren(dx_iface& iface) {
        return iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput();
    }
    static std::uint8_t& standardFrameTail(dx_data& data, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).raw.m_rawBytes.back();
    }
    static std::uint8_t& mlineStyleFrameTail(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, 0x18u}).m_rawBytes.back();
    }
    static bool prepareSelectedNodMLineStyle(dx_iface& iface) {
        iface.m_extensionMLineStyleHandles = {0x18u};
        return iface.prepareDwgMLineStyles(DRW::AC1024);
    }
    static bool inspectSelectedNodMLineStyle(dx_iface& iface, const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgMLineStyles(view, true);
    }
    static bool finalizeSelectedNodMLineStyle(const dx_iface& iface) {
        return iface.m_dwgMLineStylesInspected && iface.hasUnchangedDwgMLineStyleOutputSources();
    }
    static bool selectedNodMLineStyleProof(const dx_iface& iface) {
        const auto proof = iface.m_dwgMLineStyleOutputSources.find(0x18u);
        return proof != iface.m_dwgMLineStyleOutputSources.end() && proof->second.ac1024WireProof;
    }
    static bool prepareSelectedNodDictionaryVars(dx_iface& iface, const dx_data& data, bool binary) {
        iface.m_extensionDictionaryVarHandles.clear();
        for (const auto& value : data.dictionaryVars)
            iface.m_extensionDictionaryVarHandles.push_back(value.handle);
        return iface.prepareDwgDictionaryVars(DRW::AC1024, binary, true);
    }
    static bool inspectSelectedNodDictionaryVars(dx_iface& iface,
            const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgDictionaryVars(view, true)
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedNodDictionaryVars(dx_iface& iface) {
        return iface.m_dwgDictionaryVarsInspected && iface.hasUnchangedDwgDictionaryVars()
            && iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput();
    }
    static std::uint8_t& dictionaryVarOwnerWire(dx_data& data) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, 0x66u}).raw.m_rawBytes.at(0u);
    }
    static std::uint8_t& dictionaryVarChildWire(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, 0x313u}).m_rawBytes.at(16u);
    }
    static bool prepareSelectedRenderGlobal(dx_iface& iface, const dx_data& data) {
        iface.m_extensionRenderSettingsHandles = {0x237u};
        iface.m_extensionDictionaryHandles = {0x251u};
        iface.m_extensionXRecordHandles = {0x252u};
        iface.m_dwgRenderSettingsInspected = false;
        return iface.hasQualifiedAc1024DwgRenderGlobal(data);
    }
    static bool selectedRenderGlobalClass(const dx_iface& iface, const dx_data& data, DRW_Class& row) {
        return iface.hasQualifiedAc1024DwgRenderGlobal(data, &row);
    }
    static bool inspectSelectedRenderGlobal(dx_iface& iface,
            const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgRenderSettingsOutput(view)
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedRenderGlobal(dx_iface& iface) {
        return iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput()
            && iface.finalizeDwgRenderSettingsOutput();
    }
    static std::uint8_t& renderGlobalWire(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, 0x237u}).m_rawBytes.at(16u);
    }
    static bool prepareSelectedThreeRenders(dx_iface& iface, const dx_data& data) {
        iface.m_extensionRenderSettingsHandles = {0x1CCu, 0x237u, 0x256u};
        iface.m_extensionDictionaryHandles = {0x1CDu, 0x251u, 0x255u};
        iface.m_extensionXRecordHandles = {0x1CEu, 0x252u};
        iface.m_dwgRenderSettingsInspected = false;
        return iface.hasQualifiedAc1024DwgRenderGlobal(data)
            && iface.hasQualifiedAc1024DwgMentalRay(data);
    }
    static bool selectedMentalRayClass(const dx_iface& iface, const dx_data& data, DRW_Class& row) {
        return iface.hasQualifiedAc1024DwgMentalRay(data, &row);
    }
    static bool writeSelectedDwgRenders(dx_iface& iface) {
        return iface.writeDwgRenderSettings();
    }
    static std::uint8_t& mentalRayWire(dx_data& data, std::uint32_t handle) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, handle}).m_rawBytes.at(0u);
    }
    static std::uint8_t& mentalRayWireAt(dx_data& data, std::uint32_t handle, std::size_t offset) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, handle}).m_rawBytes.at(offset);
    }
    static bool prepareSelectedAerialMLeaders(dx_iface& iface, bool binary) {
        iface.m_extensionMLeaderStyleHandles = {0x148u, 0x157u};
        return iface.hasQualifiedAc1024DwgAerialMLeaderStyles()
            && iface.prepareDxfMLeaderStyles(DRW::AC1024, binary,
                                             DRW::DxfTextWritePolicy::Compatible);
    }
    static bool selectedAerialMLeaderClass(const dx_iface& iface, DRW_Class& row) {
        return iface.hasQualifiedAc1024DwgAerialMLeaderStyles(&row);
    }
    static bool inspectSelectedAerialMLeaderTables(dx_iface& iface,
            const dxfRW::DxfTablesWriteView& view) {
        return iface.inspectAerialDwgMLeaderStyleTables(view);
    }
    static bool inspectSelectedAerialMLeaders(dx_iface& iface,
            const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgMLeaderStyles(view) && iface.m_dwgMLeaderStylesInspected
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedAerialMLeaders(dx_iface& iface) {
        return iface.m_dwgMLeaderStylesInspected
            && iface.hasUnchangedDwgMLeaderStyleOutputSources()
            && iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput()
            && iface.finalizeAerialDwgMLeaderStyleOutput();
    }
    static bool prepareSelectedAerialTableStyle(dx_iface& iface, dx_data& data,
            const DRW_Dictionary& owner, const DRW_TableStyle& style) {
        if (!iface.hasQualifiedAc1024AerialDwgTableStyle(data)) return false;
        iface.m_dwgTableStyleOutputSources.clear();
        iface.m_dwgTableStyleDictionarySources.clear();
        iface.m_dwgTableStyleCellMapDictionarySources.clear();
        iface.m_dwgTableStyleCellMapSources.clear();
        iface.m_dwgTableStyleOutputSources.emplace(style.handle, style);
        iface.m_dwgTableStyleDictionarySources.emplace(owner.handle, owner);
        iface.m_dwgTableStyleNamedObjectDictionarySource = data.namedObjectDictionary;
        iface.m_dwgTableStyleRootSourceCaptured = true;
        iface.m_dwgTableStyleOutputSourceOwner = &data;
        iface.m_dwgTableStyleOutputSourceVersion = data.sourceVersion;
        iface.m_dwgTableStyleOutputSourceGeneration = data.importGeneration;
        iface.m_dwgTableStylesInspected = false;
        iface.m_dwgAerialTableStyleTablesInspected = false;
        return iface.hasUnchangedDwgTableStyleOutputSources();
    }
    static bool selectedAerialTableStyleClass(const dx_iface& iface,
            const dx_data& data, DRW_Class& row) {
        return iface.hasQualifiedAc1024AerialDwgTableStyle(data, &row);
    }
    static bool inspectSelectedAerialTableStyleTables(dx_iface& iface,
            const dxfRW::DxfTablesWriteView& view) {
        return iface.inspectAerialDwgTableStyleTables(view);
    }
    static bool inspectSelectedAerialTableStyle(dx_iface& iface,
            const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDwgTableStylesOutput(view)
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedAerialTableStyle(dx_iface& iface) {
        return iface.m_dwgTableStylesInspected
            && iface.hasUnchangedDwgTableStyleOutputSources()
            && iface.finalizeAerialDwgTableStyleOutput()
            && iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput();
    }
    static bool prepareSelectedAerialByBlock(dx_iface& iface, dx_data& data,
            const DRW_Material& material, const DRW_Dictionary& extension) {
        if (!iface.hasQualifiedAc1024AerialDwgByBlockMaterial(data, nullptr, material.handle)) return false;
        iface.m_extensionMaterialHandles = {material.handle};
        iface.m_extensionMaterialSources = {material};
        iface.m_extensionMaterialDictionaryHandles = {extension.handle};
        iface.m_extensionMaterialDictionaries = {extension};
        iface.m_extensionMaterialSourceOwner = &data;
        iface.m_extensionMaterialSourceVersion = data.sourceVersion;
        iface.m_extensionMaterialSourceGeneration = data.importGeneration;
        iface.m_dxfMaterialWriteInspected = false;
        iface.m_dwgAerialByBlockMaterialInspected = false;
        return iface.hasUnchangedExtensionMaterialSources();
    }
    static bool selectedAerialByBlockClass(const dx_iface& iface,
            const dx_data& data, DRW_Class& row, std::uint32_t handle = 0x97u) {
        return iface.hasQualifiedAc1024AerialDwgByBlockMaterial(data, &row, handle);
    }
    static bool inspectSelectedAerialByBlock(dx_iface& iface,
            const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDxfMaterialOutput(view)
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedAerialByBlock(dx_iface& iface) {
        return iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput()
            && iface.finalizeAc1024AerialDwgByBlockMaterial();
    }
    static bool prepareSelectedAerialGlobalMaterialEed(
            dx_iface& iface, dx_data& data, const DRW_Material& material,
            const DRW_Dictionary& extension) {
        if (!iface.hasQualifiedAc1024AerialGlobalMaterialEed(data)
            || material.handle != 0x98u)
            return false;
        iface.m_extensionMaterialHandles = {0x98u};
        iface.m_extensionMaterialSources = {material};
        iface.m_extensionMaterialDictionaryHandles = {extension.handle};
        iface.m_extensionMaterialDictionaries = {extension};
        iface.m_extensionMaterialSourceOwner = &data;
        iface.m_extensionMaterialSourceVersion = data.sourceVersion;
        iface.m_extensionMaterialSourceGeneration = data.importGeneration;
        iface.m_dxfMaterialWriteInspected = false;
        iface.m_dwgAerialByBlockMaterialInspected = false;
        iface.m_dwgAerialGlobalMaterialEedTablesInspected = false;
        iface.m_dwgAerialGlobalMaterialEedObjectsInspected = false;
        return iface.hasUnchangedExtensionMaterialSources();
    }
    static bool architecturalQualified(dx_iface& iface, dx_data& data) {
        iface.cData = &data;
        return iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true)
            && iface.hasCompleteAc1024MechanicalLayerMaterialSource(data);
    }
    static std::vector<std::uint8_t>& architecturalControlBytes(dx_iface& iface) {
        return iface.m_dwgAerialMaterialAppIdControl.raw.m_rawBytes;
    }
    static std::vector<std::uint8_t>& architecturalRootBytes(dx_data& data) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, 0xcu}).raw.m_rawBytes;
    }
    static DRW_DwgAc1024LayerSource& architecturalLayerSource(dx_data& data, std::uint32_t handle) {
        return data.m_ac1024LayerSources.at(handle);
    }
    static bool architecturalCrossImportControls(dx_iface& a, dx_data& ad,
                                                  dx_iface& b, dx_data& bd) {
        a.cData = &ad; b.cData = &bd;
        if (!a.hasQualifiedAc1024MechanicalGlobalTileSources(ad, true)
            || !b.hasQualifiedAc1024MechanicalGlobalTileSources(bd, true)) return false;
        const auto first = a.m_dwgAerialMaterialAppIdControl;
        const auto second = b.m_dwgAerialMaterialAppIdControl;
        a.m_dwgAerialMaterialAppIdControl = second;
        const bool firstRejected = !a.hasQualifiedAc1024MechanicalGlobalTileSources(ad, true);
        a.m_dwgAerialMaterialAppIdControl = first;
        b.m_dwgAerialMaterialAppIdControl = first;
        const bool secondRejected = !b.hasQualifiedAc1024MechanicalGlobalTileSources(bd, true);
        b.m_dwgAerialMaterialAppIdControl = second;
        return firstRejected && secondRejected
            && a.hasQualifiedAc1024MechanicalGlobalTileSources(ad, true)
            && b.hasQualifiedAc1024MechanicalGlobalTileSources(bd, true);
    }
    static bool mechanicalLargeDictionaryControls(dx_iface& iface, dx_data& data) {
        iface.cData = &data;
        if (!iface.hasQualifiedAc1024MechanicalGlobalTileSources(data)
            || !iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true)) return false;
        const auto original = data.dictionaries.size();
        for (std::uint32_t i = 0; i < 4097u; ++i) {
            DRW_Dictionary row; row.handle = 0xf0000000u + i;
            data.dictionaries.push_back(row);
        }
        const bool accepted = iface.hasQualifiedAc1024MechanicalGlobalTileSources(data)
            && iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true);
        while (data.dictionaries.size() > original) data.dictionaries.pop_back();
        return accepted && iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true);
    }
    static bool architecturalDictionaryBudgetControls(dx_iface& iface, dx_data& data) {
        iface.cData = &data;
        if (!iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true)
            || data.dictionaries.size() + data.dictionaryWithDefaults.size() > 4096u)
            return false;
        const auto original = data.dictionaries.size();
        while (data.dictionaries.size() + data.dictionaryWithDefaults.size() < 4096u) {
            DRW_Dictionary row;
            row.handle = 0xf0000000u + static_cast<std::uint32_t>(data.dictionaries.size());
            data.dictionaries.push_back(row);
        }
        const bool atLimit = iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true);
        DRW_Dictionary overflow;
        overflow.handle = 0xe0000000u;
        data.dictionaries.push_back(overflow);
        const bool rejected = !iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true);
        while (data.dictionaries.size() > original) data.dictionaries.pop_back();
        return atLimit && rejected && iface.hasQualifiedAc1024MechanicalGlobalTileSources(data, true);
    }
    static bool selectedAerialGlobalMaterialEedClass(
            dx_iface& iface, dx_data& data, DRW_Class& row) {
        const auto& proof = iface.m_dwgAerialGlobalMaterialEed;
        if (!iface.hasQualifiedAc1024AerialGlobalMaterialEed(data)
            || iface.boundAc1024DwgClassObject(
                data, 0x98u, proof.frame, &row) == nullptr)
            return false;
        row.instanceCount = 1;
        return true;
    }
    static bool inspectSelectedAerialGlobalMaterialEedTables(
            dx_iface& iface, const dxfRW::DxfTablesWriteView& view) {
        return iface.inspectAc1024AerialGlobalMaterialEedTables(view);
    }
    static bool inspectSelectedAerialGlobalMaterialEedObjects(
            dx_iface& iface, const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDxfMaterialOutput(view)
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedAerialGlobalMaterialEed(dx_iface& iface) {
        return iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput()
            && iface.finalizeAc1024AerialDwgByBlockMaterial()
            && iface.finalizeAc1024AerialGlobalMaterialEedOutput();
    }
    static std::uint8_t& aerialMLeaderWire(dx_data& data, std::uint32_t handle) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, handle}).m_rawBytes.at(0u);
    }
    static std::vector<std::uint8_t>& globalMaterialEedFrame(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at(
            {data.importGeneration, 0x98u}).m_rawBytes;
    }
    static bool prepareSelectedAerialVisualStyles(dx_iface& iface,
            const dx_data& data, bool binary) {
        iface.m_extensionVisualStyleHandles.clear();
        iface.m_extensionDictionaryHandles = {0x99u};
        iface.m_extensionXRecordHandles.clear();
        for (const auto& style : data.visualStyles) {
            if (style.xDictHandle != 0u) return false;
            iface.m_extensionVisualStyleHandles.push_back(style.handle);
        }
        return iface.hasQualifiedAc1024AerialDwgVisualStyles(data)
            && iface.prepareDxfVisualStyles(DRW::AC1024, binary);
    }
    static bool selectedAerialVisualStyleClass(const dx_iface& iface,
            const dx_data& data, DRW_Class& row) {
        return iface.hasQualifiedAc1024AerialDwgVisualStyles(data, &row);
    }
    static bool writeSelectedAerialVisualStyle(dx_iface& iface,
            const DRW_VisualStyle& style) {
        return iface.writeVisualStyleRaw(nullptr, &style);
    }
    static bool inspectSelectedAerialVisualStyles(dx_iface& iface,
            const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectDxfVisualStyles(view, true)
            && iface.inspectGeneratedRootOutput(view)
            && iface.inspectStandardDwgOutput(view);
    }
    static bool finalizeSelectedAerialVisualStyles(dx_iface& iface) {
        return iface.m_dxfVisualStylesInspected
            && iface.hasUnchangedDxfVisualStyles()
            && iface.finalizeStandardDwgOutputProofs()
            && iface.finalizeGeneratedRootOutput();
    }
    static bool generatedRootsFinal(const dx_iface& iface, std::size_t count, bool published = false) {
        return iface.m_generatedRootOutputInspected && iface.m_generatedRootOutputFinalized
            && iface.m_generatedRootOutputProofs.size() == count && (!published || iface.m_generatedRootOutputPublished);
    }
    static void generatedRootBudget(dx_iface& iface, std::size_t bytes) { iface.m_generatedRootOutputByteLimit = bytes; }
    static std::size_t generatedRootCommonCount(const dx_iface& iface) {
        return static_cast<std::size_t>(std::count_if(iface.m_generatedRootOutputProofs.begin(), iface.m_generatedRootOutputProofs.end(),
            [](const auto& proof) { return proof.commonCompared; }));
    }
    static void preserveGraphIdentities(dx_iface& iface) { iface.m_preserveGraphSourceIdentities = true; }
    static bool rasterOutputPublished(const dx_iface& iface, std::size_t fields, std::size_t images) {
        return iface.m_rasterOutputPublished && iface.m_rasterOutputFinalized
            && iface.m_rasterOutputProofs.size() == fields && iface.m_rasterImageEdges.size() == images;
    }
    static std::size_t mlineStyleOutputSourceCount(const dx_iface& iface) {
        return iface.m_dwgMLineStyleOutputSources.size();
    }
    static std::size_t mlineStyleOutputHandleCount(const dx_iface& iface) {
        return iface.m_extensionMLineStyleHandles.size();
    }
    static bool mlineStyleOutputSourcesUnchanged(const dx_iface& iface) {
        return iface.hasUnchangedDwgMLineStyleOutputSources();
    }
    static void resetRasterOutput(dx_iface& iface) { iface.resetStandardDwgOutputProofs(); }
    static void rasterOutputBudget(dx_iface& iface, std::size_t bytes) { iface.m_rasterOutputByteLimit = bytes; }
    static bool rasterObjects(dx_iface& iface, const dxfRW::DxfObjectsWriteView& view) {
        return iface.inspectRasterOutput(view);
    }
    static bool rasterImages(dx_iface& iface, const dxfRW::DxfObjectsWriteView& view, std::string_view section) {
        return iface.inspectRasterImageEdges(view, section);
    }
    static void rasterDebug(const dx_iface& iface) {
        std::cerr << "raster proof state inspected=" << iface.m_rasterOutputInspected
            << " finalized=" << iface.m_rasterOutputFinalized << " fields=" << iface.m_rasterOutputProofs.size()
            << " edges=" << iface.m_rasterImageEdges.size() << " sections=" << iface.m_rasterEntitySectionsInspected
            << " sourceUnchanged=" << iface.hasUnchangedRasterDwgSources() << '\n';
        if (iface.dxfW) for (const auto& p : iface.m_rasterOutputProofs) {
            std::cerr << " output=" << p.emitted << " reactor=" << p.reactor << " owner=" << p.owner
                << " own=" << iface.dxfW->dxfWriteRecordHasOwner(p.emitted, p.owner) << " xdict=" << p.extension;
            for (const auto r : p.references) std::cerr << " ref=" << r << ':' << iface.dxfW->dxfWriteRecordHandleCount(r);
            std::cerr << '\n';
        }
    }
    static bool definitionSource(const DRW_UnsupportedObject& raw) {
        return raw.m_objectType == dwgObjType::IMAGEDEF
            || (raw.m_recordName == "IMAGEDEF" && raw.m_className == "AcDbRasterImageDef");
    }
    static DRW_UnsupportedObject customDefinition(const dx_data& source) {
        for (const auto& item : source.m_rasterDwgSources) if (definitionSource(item.second.raw)) {
            auto raw = item.second.raw;
            const auto oldTypeBits = item.second.wire.at(dx_raster_wire::Field::Type).width();
            // Scratch authoring ordinal, not an asserted source dispatch code.
            // The native writer may remap its collision; readback must observe it.
            raw.m_objectType = 532;
            dwgBufferW body; body.putObjType(raw.m_version, 532u);
            const auto delta = static_cast<std::uint32_t>(body.bitCount()) - oldTypeBits;
            for (std::uint64_t bit = oldTypeBits; bit < raw.m_rawBytes.size() * 8u; ++bit)
                body.putBit((raw.m_rawBytes[bit / 8u] >> (7u - bit % 8u)) & 1u);
            if (raw.m_version < DRW::AC1024)
                body.patchRawLong32AtBit(item.second.wire.at(dx_raster_wire::Field::DataEnd).begin + delta,
                                        item.second.wire.dataEnd + delta);
            raw.m_rawBytes = body.data(); raw.m_objectSize = static_cast<std::uint32_t>(raw.m_rawBytes.size());
            raw.m_isCustomClass = raw.m_hasClassDefinition = true;
            raw.m_recordName = "IMAGEDEF"; raw.m_className = "AcDbRasterImageDef"; raw.m_classAppName = "RASTER_PROFILE_CONTROL";
            return raw;
        }
        return {};
    }
    static bool customDefinitionReady(const dx_data& data) {
        if (data.m_rasterDwgSources.size() != 1u || !rasterReady(data, 1u)) return false;
        const auto& frame = data.m_rasterDwgSources.begin()->second;
        std::cout << "Custom IMAGEDEF observed encoded type=" << frame.raw.m_objectType << '\n';
        return definitionSource(frame.raw) && frame.raw.m_isCustomClass && frame.raw.m_hasClassDefinition
            && frame.raw.m_objectType >= 500 && frame.publication.m_encodedType == frame.raw.m_objectType
            && frame.publication.m_resolvedType == dwgObjType::IMAGEDEF && frame.publication.m_classStreamOrdinal
            && frame.wire.status == dx_raster_wire::Status::Proven && frame.profile.knownBodyClass
            && frame.eedDependencies.size() == 2u;
    }
    static bool rebindScratchDefinitionEed(DRW_UnsupportedObject& raw, std::uint32_t app, std::uint32_t layer) ;
    static bool rasterUnchanged(const dx_iface& iface) {
        return iface.hasUnchangedRasterDwgSources();
    }
    static bool physicalDirectRaster1032Wire(
            const dx_data& data, std::int32_t expectedFrame = 0) ;
    static bool physicalDirectRaster1024Wire(
            const dx_data& data, std::int32_t expectedFrame = 1) ;
    static bool physicalDirectRaster1018Wire(
            const dx_data& data, std::int32_t expectedFrame = 1) ;
    static bool physicalDirectWipeoutWire(
            const dx_data& data, std::uint8_t expectedFrame = 0u) ;
    static bool retainedHandleStart(const DRW_UnsupportedObject& raw,
                                    std::uint32_t& start) {
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        if (raw.m_version == DRW::AC1018) {
            dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u, total};
            (void)body.shortValue();
            start = static_cast<std::uint32_t>(body.little(4u));
            return body.good && start < total;
        }
        if (raw.m_version == DRW::AC1021) {
            dx_raster_wire::detail::Bits prefix{raw.m_rawBytes.data(), 0u, total};
            const auto type = prefix.shortValue();
            start = static_cast<std::uint32_t>(prefix.little(4u));
            return type == static_cast<std::uint32_t>(raw.m_objectType)
                && prefix.good && start > prefix.pos && start < total;
        }
        if (!raw.m_bodyBitSize || raw.m_bodyBitSize >= total)
            return false;
        start = total - raw.m_bodyBitSize;
        return true;
    }
    static bool toggleRetainedOwnerRole(dx_data& data, std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = raw.m_rawBytes.size() * 8u;
        std::size_t start = 0u;
        std::uint32_t handleStart = 0u;
        if (!retainedHandleStart(raw, handleStart)) return false;
        start = handleStart;
        const auto bit = start + 3u;
        if (bit >= total) return false;
        raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(1u << (7u - bit % 8u));
        return true;
    }
    static bool setRetainedFrameVersion(dx_data& data, std::uint32_t handle,
                                        DRW::Version version) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        found->second.m_version = version;
        return true;
    }
    static bool toggleRetainedDataStorage(dx_data& data, std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        found->second.m_hasDataStorage = !found->second.m_hasDataStorage;
        return true;
    }
    static bool toggleWipeoutWireStorageBit(dx_data& data, std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        if (raw.m_version < DRW::AC1027 || !raw.m_bodyBitSize || raw.m_bodyBitSize >= total)
            return false;
        dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u, total - raw.m_bodyBitSize};
        const auto tag = body.take(2u);
        const auto type = tag == 0u ? body.take(8u)
            : tag == 1u ? body.take(8u) + 0x1F0u : body.little(2u);
        if (tag == 3u || type != static_cast<std::uint32_t>(raw.m_objectType)
            || dx_raster_wire::detail::handle(body, 0u, 0u, true).value != handle
            || body.shortValue() != 0u || body.longValue() != 1u || body.take(1u) != 1u
            || !body.good || body.pos >= body.end) return false;
        const auto bit = body.pos;
        raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(1u << (7u - bit % 8u));
        return true;
    }
    static bool toggleWipeoutFrameOneWireValue(dx_data& data, std::uint32_t handle) ;
    static bool makeWipeoutFrameOneLongBitShort(dx_data& data, std::uint32_t handle) ;
    static bool toggleAc1018RasterFrameBit(dx_data& data, std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        if (raw.m_version != DRW::AC1018) return false;
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u, total};
        if (body.shortValue() != static_cast<std::uint32_t>(raw.m_objectType)) return false;
        const auto end = static_cast<std::uint32_t>(body.little(4u));
        if (!body.good || end > total || end <= body.pos) return false;
        body.end = end;
        if (dx_raster_wire::detail::handle(body, 0u, 0u, true).value != handle
            || body.shortValue() != 0u || body.longValue() != 1u || body.take(1u) != 1u
            || body.longValue() != 0u || body.take(2u) != 1u) return false;
        const auto lowByte = body.pos;
        const auto value = body.take(8u);
        if (!body.good || (value != 1u && value != 3u)) return false;
        const auto bit = lowByte + 6u;
        raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        return true;
    }
    static bool makeRasterFrameOneLongBitShort(dx_data& data, std::uint32_t handle) ;
    static bool toggleRetainedReactorRole(dx_data& data, std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = raw.m_rawBytes.size() * 8u;
        std::uint32_t start = 0u;
        if (!retainedHandleStart(raw, start)) return false;
        dx_raster_wire::detail::Bits cursor{raw.m_rawBytes.data(), start, static_cast<std::uint32_t>(total)};
        (void)dx_raster_wire::detail::handle(cursor, 4u, handle);
        const auto bit = static_cast<std::size_t>(cursor.pos) + 3u;
        if (!cursor.good || bit >= total) return false;
        raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(1u << (7u - bit % 8u));
        return true;
    }
    static bool toggleRetainedModernRasterFrame(dx_data& data, std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        if ((raw.m_version != DRW::AC1024 && raw.m_version != DRW::AC1032) || !raw.m_bodyBitSize
            || raw.m_bodyBitSize >= total) return false;
        dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u, total - raw.m_bodyBitSize};
        const auto tag = body.take(2u);
        const auto type = tag == 0u ? body.take(8u)
            : tag == 1u ? body.take(8u) + 0x1F0u : body.little(2u);
        if (tag == 3u || type != static_cast<std::uint32_t>(raw.m_objectType)
            || dx_raster_wire::detail::handle(body, 0u, 0u, true).value != handle
            || body.shortValue() != 0u || body.longValue() != 1u
            || body.take(1u) != 1u
            || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u)
            || body.longValue() != 0u
            || !body.good || body.end - body.pos < 2u) return false;
        const auto bit = body.pos;
        const auto frameTag = body.take(2u);
        if (!body.good || (frameTag != 1u && frameTag != 2u)) return false;
        for (std::uint32_t index = bit; index != bit + 2u; ++index)
            raw.m_rawBytes[index / 8u] ^= static_cast<std::uint8_t>(1u << (7u - index % 8u));
        return true;
    }
    static bool physicalRasterParentBackReference(const dx_data& data) {
        if (data.m_rasterDwgSourceFailed || data.m_rasterDwgSources.size() != 2u)
            return false;
        const auto definition = data.m_rasterDwgSources.find({data.importGeneration, 0x31u});
        const auto reactor = data.m_rasterDwgSources.find({data.importGeneration, 0x33u});
        if (definition == data.m_rasterDwgSources.end() || reactor == data.m_rasterDwgSources.end())
            return false;
        for (const auto* frame : {&definition->second, &reactor->second})
            if (!frame->publicationSeen || !frame->typedBaseline || !frame->sourceProfileBound
                || !frame->payloadMatched || !frame->wireObserved || !frame->dependenciesObserved)
                return false;
        const auto& d = definition->second;
        const auto& r = reactor->second;
        return d.wire.status
                == dx_raster_wire::Status::KnownSoftPointerOwnerBackReference
            && d.wire.ownerRole == 4u && d.wire.owner == 0x30u
            && d.raw.m_reactorHandles == std::vector<std::uint32_t>{0x30u, 0x33u}
            && !(d.profileIssues & dx_raster_wire::UnknownWire)
            && r.wire.status == dx_raster_wire::Status::Proven
            && r.wire.ownerRole == 4u && r.wire.owner == 0x32u;
    }
    static bool rejectPhysicalRasterMutation(dx_data& data, dx_iface& iface, bool changeEed) {
        const auto item = data.imageDefinitions.find({data.importGeneration, 0x31u});
        if (item == data.imageDefinitions.end()) return false;
        if (changeEed) item->second.extData.push_back(new DRW_Variant(1070, 17));
        else item->second.name += "_mutated";
        iface.finishRasterDwgSources(true);
        return data.m_rasterDwgSourceFailed;
    }
    static bool rootedCustomDefinitionReady(const dx_data& data, bool alias, bool missingRows = false) ;
    static bool rasterClassBindings(const dx_data& data) {
        using State = dx_class_evidence::RasterState;
        for (const auto& source : data.m_rasterDwgSources) {
            const auto& frame = source.second;
            if (data.dwgClassEvidence().state != dx_class_evidence::State::Joined) return false;
            const auto expected = !frame.raw.m_isCustomClass ? State::FixedType : State::Joined;
            std::cout << "Raster class binding version=" << frame.raw.m_version << " type=" << frame.raw.m_objectType
                << " state=" << static_cast<unsigned>(frame.classBinding.state)
                << " table=" << static_cast<unsigned>(data.dwgClassEvidence().state) << '\n';
            if (!frame.classBindingObserved || frame.classBinding.state != expected || !frame.classReadAttempt
                || frame.classReadAttempt != frame.classPublicationAttempt
                || frame.classBinding.attempt != frame.classReadAttempt
                || (expected == State::Joined && !frame.classBinding.rows)
                || (frame.raw.m_isCustomClass && !(frame.profileIssues & dx_raster_wire::ClassEnvelope))) return false;
        }
        return true;
    }
    static bool rasterClassGeneration(const dx_data& data, std::uint64_t generation,
                                      dx_class_evidence::RasterState customState) {
        unsigned fixed = 0u, custom = 0u;
        for (const auto& source : data.m_rasterDwgSources) {
            if (source.first.first != generation) continue;
            const auto& frame = source.second;
            const auto expected = frame.raw.m_isCustomClass ? customState : dx_class_evidence::RasterState::FixedType;
            if (!frame.classBindingObserved || frame.classBinding.state != expected
                || !frame.classReadAttempt || frame.classReadAttempt != frame.classPublicationAttempt
                || frame.classBinding.attempt != frame.classReadAttempt
                || (frame.raw.m_isCustomClass && !(frame.profileIssues & dx_raster_wire::ClassEnvelope))
                || ((customState == dx_class_evidence::RasterState::Joined
                        || customState == dx_class_evidence::RasterState::AliasedIdentity)
                    && frame.raw.m_isCustomClass && !frame.classBinding.rows)) return false;
            if (frame.raw.m_isCustomClass) ++custom; else ++fixed;
        }
        return fixed == 1u && custom == 2u;
    }
    static std::vector<dx_class_evidence::RasterBinding> rasterClassSnapshot(const dx_data& data, std::uint64_t generation) {
        std::vector<dx_class_evidence::RasterBinding> result;
        for (const auto& source : data.m_rasterDwgSources)
            if (source.first.first == generation) result.push_back(source.second.classBinding);
        return result;
    }
    static bool rasterClassSnapshotUnchanged(const dx_data& data, std::uint64_t generation,
                                             const std::vector<dx_class_evidence::RasterBinding>& original) {
        const auto current = rasterClassSnapshot(data, generation);
        if (current.size() != original.size()) return false;
        for (std::size_t n = 0u; n < current.size(); ++n)
            if (!dx_class_evidence::sameRasterBinding(current[n], original[n])) return false;
        return true;
    }
    static bool rasterClassSnapshotsIndependent(const std::vector<dx_class_evidence::RasterBinding>& a,
                                                const std::vector<dx_class_evidence::RasterBinding>& b) {
        if (a.empty() || a.size() != b.size()) return false;
        for (std::size_t n = 0u; n < a.size(); ++n)
            if (a[n].attempt == b[n].attempt || (a[n].rows && a[n].rows == b[n].rows)) return false;
        return true;
    }
    static void rasterClassBudget(dx_data& data, std::size_t bytes) { data.m_classEvidenceByteLimit = bytes; }
    static std::size_t rasterClassBytes(const dx_data& data) { return data.m_classEvidenceBytes; }
    static void rasterNameBudget(dx_data& data, std::size_t bytes, std::size_t imports = 1024u) {
        data.m_rasterDwgNameByteLimit = bytes; data.m_rasterDwgNameImportLimit = imports;
    }
    static std::size_t rasterNameBytes(const dx_data& data) { return data.m_rasterDwgNameBytes; }
    static bool rasterNameScope(const dx_data& data, std::uint64_t generation, bool bound) {
        unsigned dependencies = 0u;
        for (const auto& source : data.m_rasterDwgSources) {
            if (source.first.first != generation) continue;
            const auto& frame = source.second;
            if (static_cast<bool>(frame.nameImport) != bound) return false;
            for (const auto& dep : frame.eedDependencies) {
                ++dependencies;
                if (bound) {
                    if (!dep.event || !dep.read || dep.read != frame.nameImport
                        || dep.read->attempt != frame.classReadAttempt || dep.read->generation != generation
                        || !dep.read->closed || !dep.read->valid || !dep.event->source
                        || dep.event->duplicate || dep.event->handle != dep.wire.value
                        || dep.event->ordinal >= (dep.wire.code == 1001u ? dep.read->appEvents : dep.read->layerEvents)
                        || dep.binding != dx_data::RasterDwgDependency::Binding::SourceName) return false;
                } else if (dep.event || dep.read || dep.source
                    || dep.binding != dx_data::RasterDwgDependency::Binding::MissingSource
                    || !(frame.profileIssues & dx_raster_wire::UnboundDependency)) return false;
            }
        }
        return dependencies == 4u;
    }
    static bool rasterEedHistoryControls(dx_data& data, const dx_data& foreign) ;
    static bool rasterClassBindingControls(dx_data& data, dx_iface& iface) ;
    static bool rasterClassContextControls() {
        for (unsigned fault = 0; fault != 6u; ++fault) {
            dx_data data, redirected; dx_iface iface;
            iface.cData = &data; iface.m_classEvidenceReadData = &data; iface.m_classEvidenceReadAttempt = 7u;
            data.m_classEvidenceOwner = &iface; data.m_classEvidenceAttempt = 7u;
            data.importGeneration = data.m_classEvidenceGeneration = 41u; data.sourceFormat = dx_source_format::DWG;
            data.m_classEvidenceFailure.state = dx_class_evidence::State::Pending;
            if (fault == 1u) data.m_classEvidenceOwner = nullptr;
            if (fault == 2u) ++data.m_classEvidenceAttempt;
            if (fault == 3u) ++data.importGeneration;
            if (fault == 4u) data.sourceFormat = dx_source_format::DXF;
            if (fault == 5u) iface.cData = &redirected;
            const auto token = iface.rasterClassReadAttempt();
            iface.m_classEvidenceReadData = nullptr; iface.m_classEvidenceReadAttempt = 0u; data.m_classEvidenceOwner = nullptr;
            if (fault == 0u ? token != 7u || data.m_rasterDwgSourceFailed
                : token != 0u || !data.m_rasterDwgSourceFailed
                    || data.m_classEvidenceFailure.state != dx_class_evidence::State::ContextMismatch) return false;
            if (fault == 5u && !redirected.m_rasterDwgSourceFailed) return false;
        }
        return true;
    }
    static bool rasterReady(const dx_data& data, std::size_t expected) {
        if (data.m_rasterDwgSources.size() != expected || data.m_rasterDwgSourceFailed) return false;
        for (const auto& entry : data.m_rasterDwgSources) {
            const auto& frame = entry.second;
            if (!frame.publicationSeen || !frame.sourceProfileBound || !frame.payloadMatched
                || !frame.typedBaseline || !frame.textDecodeObserved || frame.raw.m_rawBytes.empty()
                || !frame.wireObserved || frame.wire.status == dx_raster_wire::Status::Malformed) return false;
        }
        return true;
    }
    static bool rasterWireReady(const dx_data& data) {
        for (const auto& source : data.m_rasterDwgSources) {
            const auto& frame = source.second;
            const bool definition = definitionSource(frame.raw);
            const auto& proof = frame.wire;
            if (!frame.wireObserved || proof.status != dx_raster_wire::Status::Proven
                || !proof.at(dx_raster_wire::Field::ClassVersion).present
                || proof.ownerRole != (definition ? 3u : 4u)
                || (definition && (proof.at(dx_raster_wire::Field::ImageU).width() != 64u
                    || proof.at(dx_raster_wire::Field::PixelV).width() != 64u
                    || proof.at(dx_raster_wire::Field::Loaded).width() != 1u
                    || proof.at(dx_raster_wire::Field::Resolution).width() != 8u))) return false;
        }
        return !data.m_rasterDwgSources.empty();
    }
    static bool rasterEedReady(const dx_data& data, std::size_t expected, bool bound = true) {
        std::size_t dependencies = 0u;
        bool definition = false, reactor = false;
        for (const auto& source : data.m_rasterDwgSources) {
            const auto& frame = source.second;
            if (!frame.dependenciesObserved || !frame.wireObserved || !frame.profile.knownRevision
                || !frame.profile.knownBodyClass) return false;
            if (!frame.eedDependencies.empty()) {
                if (!frame.profile.eedPresent || !frame.wire.eedLayerEndianConflict
                    || !(frame.profileIssues & dx_raster_wire::LayerByteOrderDisagreement)) return false;
                if (definitionSource(frame.raw)) definition = true; else reactor = true;
            }
            for (const auto& dep : frame.eedDependencies) {
                ++dependencies;
                if ((dep.binding == dx_data::RasterDwgDependency::Binding::SourceName) != bound
                    || (bound && !dep.source && !dep.event) || !dep.wire.valueSpan.present
                    || (dep.wire.code == 1003u && dep.wire.valueSpan.width() != 64u)) {
                    std::cerr << "raster dependency code=" << dep.wire.code << " value=" << dep.wire.value
                              << " binding=" << static_cast<int>(dep.binding) << '\n'; return false;
                }
            }
        }
        return dependencies == expected && definition && reactor;
    }
    static void finishRaster(dx_iface& iface) { iface.finishRasterDwgSources(true); }
    static std::array<std::size_t, 3> rasterChargeSnapshot(const dx_data& data) {
        return {{data.m_rasterDwgSourceBytes, data.m_rasterDwgNameBytes, data.m_classEvidenceBytes}};
    }
    static bool rasterEedProfileControls(const dx_data& source) ;
    struct RasterWireFault {
        std::uint32_t handle{0u}, begin{0u};
        unsigned width{0u};
        std::uint64_t value{0u};
    };
    static std::vector<RasterWireFault> rasterEedFaults(const dx_data& data) {
        std::vector<RasterWireFault> faults;
        for (const auto& item : data.m_rasterDwgSources) for (const auto& dep : item.second.eedDependencies) {
            if (dep.wire.code == 1001u) {
                faults.push_back({item.first.second, dep.wire.valueSpan.begin, 4u, 4u});
                faults.push_back({item.first.second, dep.wire.valueSpan.end - 1u, 1u,
                    static_cast<std::uint64_t>((dep.wire.value & 1u) ^ 1u)});
            } else {
                faults.push_back({item.first.second, dep.wire.valueSpan.begin, 8u,
                    static_cast<std::uint64_t>((dep.wire.value & 255u) ^ 1u)});
                faults.push_back({item.first.second, dep.wire.span.begin, 8u, 5u});
            }
        }
        return faults;
    }
    static std::vector<RasterWireFault> rasterWireFaults(const dx_data& data) {
        std::vector<RasterWireFault> faults;
        for (const auto& source : data.m_rasterDwgSources) {
            const auto& frame = source.second;
            const auto handle = frame.raw.m_handle;
            for (auto field : {dx_raster_wire::Field::Owner, dx_raster_wire::Field::Reactors,
                               dx_raster_wire::Field::XDictionary}) {
                const auto& span = frame.wire.at(field);
                if (span.present && span.width()) faults.push_back({handle, span.begin, 4u, 5u});
            }
            const auto& cls = frame.wire.at(dx_raster_wire::Field::ClassVersion);
            faults.push_back({handle, cls.begin, 2u, 3u}); // unused BL code
            if (definitionSource(frame.raw)) {
                const auto& path = frame.wire.at(dx_raster_wire::Field::PathLength);
                faults.push_back({handle, path.begin, 2u, 0u}); // wrong length width consumes code units
                const auto& number = frame.wire.at(dx_raster_wire::Field::ImageU);
                // Set the IEEE exponent, leaving the raw field's64-bit width.
                faults.push_back({handle, number.begin + 48u, 16u, 0xF07Fu});
            }
        }
        return faults;
    }
    static bool rasterCaptureControls(const dx_data& source) ;
    static bool output(const dx_iface& iface, std::size_t expected) {
        return iface.m_standardDwgOutputPublished && iface.m_standardDwgOutputFinalized
            && iface.m_standardDwgOutputProofs.size() == expected;
    }
    static std::size_t frames(const dx_data& data) {
        return data.m_standardDwgObjectFrames.size();
    }
    static std::size_t bytes(const dx_data& data) {
        return data.m_standardDwgObjectRetainedBytes;
    }
    static std::size_t entries(const dx_data& data) {
        return data.m_standardDwgObjectMembershipEntries;
    }
    static std::size_t appIdSources(const dx_data& data) {
        return data.m_standardDwgAppIdSources.size();
    }
    static std::size_t layerSources(const dx_data& data) {
        return data.m_standardDwgLayerSources.size();
    }
    static std::uint16_t codePage(const dx_data& data,
            std::uint64_t generation, std::uint32_t handle) {
        const auto& frame = data.m_standardDwgObjectFrames.at({generation, handle});
        return frame.sourceProfileBound ? frame.sourceCodePageId : 0xffffu;
    }
    static const DRW_UnsupportedObject& raw(const dx_data& data, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).raw;
    }
    static const DRW_UnsupportedObject& raw(const dx_data& data,
            std::uint64_t generation, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at({generation, handle}).raw;
    }
    static const DRW_DwgFramePublication& publication(const dx_data& data, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).publication;
    }
    static const DRW_DwgDictionaryMembership& dictionary(const dx_data& data, std::uint32_t handle) {
        return data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).dictionaryMembership;
    }
    static void seedBytes(dx_data& data, std::size_t bytes) {
        data.m_standardDwgObjectRetainedBytes = bytes;
    }
    static void seedEntries(dx_data& data, std::size_t entries) {
        data.m_standardDwgObjectMembershipEntries = entries;
    }
    static void finish(dx_iface& iface, bool success) {
        iface.finishStandardDwgObjectCapture(success);
    }
    static void validate(dx_iface& iface, std::size_t xRecordBegin = 0u,
                         std::size_t appIdBegin = 0u, std::size_t layerBegin = 0u) {
        iface.validateStandardDwgObjectPayloads(
            {0u, 0u, xRecordBegin, appIdBegin, layerBegin});
    }
    static bool payloadMatched(const dx_data& data, std::uint64_t generation,
                               std::uint32_t handle, bool opaque) {
        const auto& frame = data.m_standardDwgObjectFrames.at({generation, handle});
        return frame.payloadMatched && frame.typedBaseline && frame.opaquePayload == opaque;
    }
    static bool unchanged(const dx_iface& iface) {
        return iface.hasUnchangedStandardDwgObjectSources();
    }
    static bool textObservation(const dx_data& data, std::uint32_t handle,
                                std::uint32_t expectedIssues) {
        const auto& frame = data.m_standardDwgObjectFrames.at({data.importGeneration, handle});
        return frame.textDecodeObserved && frame.textDecodeIssues == expectedIssues
            && frame.hasNoObservedTextDecodeIssues() == (expectedIssues == 0u);
    }
    static bool replaceRawBytes(dx_data& data, std::uint32_t handle,
                                const std::vector<std::uint8_t>& bytes) {
        auto& raw = data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).raw;
        if (raw.m_rawBytes.size() != bytes.size()) return false;
        raw.m_rawBytes = bytes;
        return true;
    }
    static bool proxySourceNamespaceCollisionControls(dx_data& data,
            std::uint32_t handle,
            const std::function<bool()>& refusesAtomically) ;
};

bool DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBindingControls(dx_iface& reader,  dx_data& data) {
        const auto bound = [&]() { return reader.hasBoundAc1021DictionaryVarSource(data); };
        if (!bound()) return false;
        dx_iface other;
        if (!other.hasBoundAc1021DictionaryVarSource(data)) return false;
        auto& receipt = data.m_ac1021DictionaryVarPublication;
        const auto raw = data.m_opaqueDwgSourceFrames.find({data.importGeneration, 0x5acu});
        const auto owner = data.m_standardDwgObjectFrames.find({data.importGeneration, 0x5abu});
        const auto classes = data.m_classEvidenceImports.find(data.importGeneration);
        if (raw == data.m_opaqueDwgSourceFrames.end()
            || owner == data.m_standardDwgObjectFrames.end()
            || classes == data.m_classEvidenceImports.end()
            || data.dictionaryVars.size() != 1u || raw->second.m_rawBytes.size() < 13u)
            return false;
        const auto reject = [&](auto& field, const auto& bad) {
            const auto saved = field;
            field = bad;
            const bool rejected = !bound();
            field = saved;
            return rejected && bound();
        };
        if (!reject(data.m_ac1021DictionaryVarCaptureFailed, true)
            || !reject(data.m_ac1021DictionaryVarSourceOwner,
                       static_cast<const dx_data*>(nullptr))
            || !reject(receipt.generation, receipt.generation + 1u)
            || !reject(receipt.attempt, receipt.attempt + 1u)
            || !reject(receipt.publication.m_sourceOffset,
                       receipt.publication.m_sourceOffset + 1u)
            || !reject(receipt.publication.m_classStreamOrdinal,
                       std::optional<std::uint64_t>{999999u})
            || !reject(receipt.publication.m_parentHandle, std::uint32_t{1u})
            || !reject(receipt.publication.m_controlHandles,
                       std::vector<std::uint32_t>{1u})
            || !reject(raw->second.m_classEntityFlagRaw, std::uint16_t{0x1f2u})
            || !reject(raw->second.m_className, std::string("WrongClass"))
            || !reject(raw->second.m_rawBytes[12],
                       static_cast<std::uint8_t>(raw->second.m_rawBytes[12] ^ 1u))
            || !reject(owner->second.raw.m_rawBytes[0],
                       static_cast<std::uint8_t>(owner->second.raw.m_rawBytes[0] ^ 1u))
            || !reject(classes->second.result.attempt, classes->second.result.attempt + 1u)
            || !reject(classes->second.closed, false)
            || !reject(data.dictionaryVars.front().m_value, std::string("OTHER")))
            return false;
        auto& entries = data.namedObjectDictionary.m_entries;
        entries.push_back({});
        entries.back().m_name = "alias";
        entries.back().m_handle = 0x5abu;
        const bool aliasRejected = !bound();
        entries.pop_back();
        if (!aliasRejected || !bound()) return false;
        const auto latePublication = receipt.publication;
        reader.addDwgFramePublication(latePublication);
        return !bound();
    }

bool DxIfaceStandardDwgCaptureTestAccess::prepareEmptyWipeoutVariablesClass(dx_iface& iface,
                                                   const std::string& appName,
                                                   std::int32_t instances) {
        if (iface.cData == nullptr)
            return false;
        dx_data& data = *iface.cData;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1018;
        data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.operationSucceeded = true;
        data.dwgReadOutcome.error = DRW::BAD_NONE;
        data.dwgReadOutcome.sourceVersion = DRW::AC1018;
        data.dwgClassCoverage.m_status =
            DRW_DwgClassCoverageStatus::FinalizedComplete;
        data.dwgClassCoverage.m_complete = true;
        DRW_DwgClassCoverageEntry entry;
        entry.m_streamOrdinal = 0u;
        entry.m_classNumber = 508u;
        entry.m_recordName = "WIPEOUTVARIABLES";
        entry.m_className = "AcDbWipeoutVariables";
        entry.m_appName = appName;
        entry.m_entityFlagRaw = 0x1F3u;
        entry.m_instanceCount = instances;
        entry.m_dwgVersion = 23;
        entry.m_state = DRW_DwgClassCoverageState::Published;
        entry.m_reason = DRW_DwgClassCoverageReason::None;
        data.dwgClassCoverage.m_entries.push_back(entry);

        auto rows = std::make_shared<dx_class_evidence::Rows>();
        rows->status = data.dwgClassCoverage.m_status;
        rows->complete = data.dwgClassCoverage.m_complete;
        rows->entries.push_back(dx_class_evidence::fields(entry));
        const std::array<std::string, 3> names{{
            entry.m_appName, entry.m_className, entry.m_recordName}};
        for (std::size_t n = 0u; n < names.size(); ++n) {
            auto& span = rows->entries.front().names[n];
            span.offset = rows->text.size();
            span.size = names[n].size();
            rows->text.insert(rows->text.end(), names[n].begin(),
                              names[n].end());
        }

        data.m_classEvidenceFallback = false;
        data.m_classEvidenceGeneration = 1u;
        data.m_classEvidenceAttempt = 1u;
        dx_data::ClassEvidenceImport evidence;
        evidence.result.state = dx_class_evidence::State::Joined;
        evidence.result.attempt = 1u;
        evidence.result.generation = 1u;
        evidence.result.version = DRW::AC1018;
        evidence.result.rows = 1u;
        evidence.rows = std::move(rows);
        evidence.closed = true;
        data.m_classEvidenceImports.emplace(1u, std::move(evidence));
        return iface.prepareDwgWipeoutVariablesOutput(DRW::AC1018, false);
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1024AerialLayoutProjection(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024
            || source.importGeneration == 0u
            || !source.hasNamedObjectDictionary
            || source.namedObjectDictionary.handle != 0x0Cu
            || source.layouts.size() != 3u
            || source.blockRecords.size() != 3u
            || source.blocks.size() != 3u
            || source.dictionaries.size() != 46u
            || source.xRecords.size() != 131u)
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.headerC = source.headerC;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        // The selected output contains no opaque callback carriers. Keep the
        // copied import receipt internally consistent with that projection.
        projection.dwgReadOutcome.opaqueViewCallbacks = 0u;
        projection.dwgReadOutcome.opaqueSourceFramesCaptured = 0u;
        projection.dwgReadOutcome.opaqueFramesOutputQualified = 0u;
        projection.dwgReadOutcome.opaqueFramesRetainedByAdapter = 0u;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_LAYOUT"
                        || entry.m_handle != 0x1Au;
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 1u)
            return false;

        projection.layouts = source.layouts;
        projection.blockRecords = source.blockRecords;
        for (const dx_ifaceBlock* block : source.blocks) {
            if (block == nullptr || !block->ent.empty()
                || !block->hasEndBlockData)
                return false;
            auto* retained = new dx_ifaceBlock(*block);
            retained->endBlockData = block->endBlockData;
            retained->hasEndBlockData = block->hasEndBlockData;
            projection.blocks.push_back(retained);
        }
        projection.lineTypes = source.lineTypes;
        projection.VPorts = source.VPorts;
        projection.textStyles = source.textStyles;
        projection.appIds = source.appIds;
        if (projection.VPorts.size() != 1u
            || projection.VPorts.front().handle != 0x94u
            || projection.VPorts.front().m_sunHandle != 0x187u)
            return false;
        const auto sun = std::find_if(source.suns.begin(), source.suns.end(),
            [](const DRW_Sun& value) {
                return value.handle == 0x187u && value.parentHandle == 0x94u;
            });
        if (sun == source.suns.end()
            || std::count_if(source.suns.begin(), source.suns.end(),
                [](const DRW_Sun& value) { return value.handle == 0x187u; })
                != 1u)
            return false;
        projection.suns.push_back(*sun);

        const auto selectDictionary = [&source, &projection](
                std::uint32_t handle) {
            const DRW_Dictionary* found = nullptr;
            for (const DRW_Dictionary& candidate : source.dictionaries) {
                if (candidate.handle != handle)
                    continue;
                if (found != nullptr)
                    return false;
                found = &candidate;
            }
            if (found == nullptr)
                return false;
            projection.dictionaries.push_back(*found);
            return true;
        };
        if (!selectDictionary(0x1Au) || !selectDictionary(0x301u))
            return false;
        const auto thumbnail = std::find_if(source.xRecords.begin(),
            source.xRecords.end(), [](const DRW_XRecord& value) {
                return value.handle == 0x302u;
            });
        if (thumbnail == source.xRecords.end()
            || std::count_if(source.xRecords.begin(), source.xRecords.end(),
                [](const DRW_XRecord& value) { return value.handle == 0x302u; })
                != 1u)
            return false;
        projection.xRecords.push_back(*thumbnail);

        copyAc1027MaterialSourceProof(source, projection);
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.basicTableRetainedRecords = source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.dictionaryCaptureFailed = source.dictionaryCaptureFailed;
        projection.dictionaryRetainedRecords = source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries = source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.xRecordCaptureFailed = source.xRecordCaptureFailed;
        projection.xRecordRetainedRecords = source.xRecordRetainedRecords;
        projection.xRecordRetainedItems = source.xRecordRetainedItems;
        projection.xRecordRetainedBytes = source.xRecordRetainedBytes;
        projection.m_dwgBlockControlPublication =
            source.m_dwgBlockControlPublication;
        projection.m_dwgBlockControlGeneration =
            source.m_dwgBlockControlGeneration;
        projection.m_dwgBlockControlPublicationSeen =
            source.m_dwgBlockControlPublicationSeen;
        projection.m_dwgBlockControlCaptureFailed =
            source.m_dwgBlockControlCaptureFailed;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;

        projection.m_opaqueDwgSourceFrames.clear();
        projection.m_opaqueDwgSourceFrameIdentities.clear();
        projection.m_opaqueDwgSourceFrameRetainedBytes = 0u;
        for (const std::uint32_t handle : {0x22u, 0x59u, 0x5Eu}) {
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_opaqueDwgSourceFrames.find(key);
            if (frame == source.m_opaqueDwgSourceFrames.end()
                || source.m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || !projection.m_opaqueDwgSourceFrames.emplace(*frame).second
                || !projection.m_opaqueDwgSourceFrameIdentities.insert(key).second)
                return false;
            projection.m_opaqueDwgSourceFrameRetainedBytes +=
                frame->second.m_rawBytes.size();
        }
        projection.dwgReadOutcome.opaqueViewCallbacks = 3u;
        projection.dwgReadOutcome.opaqueSourceFramesCaptured = 3u;
        projection.dwgReadOutcome.opaqueFramesRetainedByAdapter = 3u;
        projection.m_standardDwgObjectFrames.clear();
        projection.m_standardDwgObjectOrdinals.clear();
        projection.m_standardDwgObjectLocations.clear();
        projection.m_standardDwgObjectRetainedBytes = 0u;
        const auto includeFrame = [&source, &projection](std::uint32_t handle) {
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame == source.m_standardDwgObjectFrames.end()) {
                std::cerr << "LAYOUT projection missing standard frame/ordinal 0x"
                          << std::hex << handle << std::dec << '\n';
                return false;
            }
            const dx_data::StandardDwgOrdinalKey ordinalKey{
                source.importGeneration,
                frame->second.publication.m_sourceMapOrdinal};
            const auto ordinal =
                source.m_standardDwgObjectOrdinals.find(ordinalKey);
            if (ordinal == source.m_standardDwgObjectOrdinals.end()) {
                std::cerr << "LAYOUT projection missing standard ordinal 0x"
                          << std::hex << handle << std::dec << '\n';
                return false;
            }
            const dx_data::StandardDwgLocationKey locationKey{
                source.importGeneration,
                {frame->second.publication.m_sourceOffsetSpace,
                 frame->second.publication.m_sourceOffset}};
            const auto location = source.m_standardDwgObjectLocations.find(
                locationKey);
            if (location == source.m_standardDwgObjectLocations.end()) {
                std::cerr << "LAYOUT projection missing standard location 0x"
                          << std::hex << handle << std::dec << '\n';
                return false;
            }
            if (!standardSourceEligible(source, handle)) {
                std::cerr << "LAYOUT projection ineligible standard frame 0x"
                          << std::hex << handle << std::dec << '\n';
                return false;
            }
            if (!projection.m_standardDwgObjectFrames.emplace(*frame).second
                || !projection.m_standardDwgObjectOrdinals.emplace(*ordinal).second
                || !projection.m_standardDwgObjectLocations.emplace(*location).second)
                return false;
            projection.m_standardDwgObjectRetainedBytes +=
                frame->second.raw.m_rawBytes.size();
            return true;
        };
        for (const std::uint32_t handle : {0x301u, 0x302u})
            if (!includeFrame(handle)) return false;
        projection.m_standardDwgObjectMembershipEntries =
            source.m_standardDwgObjectMembershipEntries;
        projection.m_standardDwgObjectCaptureFailed =
            source.m_standardDwgObjectCaptureFailed;
        projection.m_standardDwgObjectPayloadFailed =
            source.m_standardDwgObjectPayloadFailed;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources =
            source.m_standardDwgAppIdSources;
        projection.m_standardDwgLayerSources =
            source.m_standardDwgLayerSources;
        projection.dwgReadOutcome.standardObjectFramesCaptured =
            projection.m_standardDwgObjectFrames.size();
        projection.dwgReadOutcome.standardObjectSourceReceiptsMatched =
            projection.m_standardDwgObjectFrames.size();
        projection.dwgReadOutcome.standardObjectTypedPayloadsMatched =
            projection.m_standardDwgObjectFrames.size();
        projection.dwgReadOutcome.standardObjectOpaquePayloadsMatched = 0u;
        const bool completeNod =
            projection.namedObjectDictionary.hasCompleteDwgEntries()
            && projection.namedObjectDictionary.hasCompleteDxfEntries();
        const bool completeBlocks =
            projection.hasCompleteDwgBlockRecordControlMembership();
        const bool completeLtypes =
            projection.hasCompleteDwgLineTypeControlMembership();
        if (!completeNod || !completeBlocks || !completeLtypes)
            std::cerr << "LAYOUT projection final audit nod=" << completeNod
                      << " blocks=" << completeBlocks
                      << " ltypes=" << completeLtypes << '\n';
        return completeNod && completeBlocks && completeLtypes;
    }
