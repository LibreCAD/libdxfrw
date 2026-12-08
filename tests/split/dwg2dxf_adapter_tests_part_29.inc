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
namespace {
bool physicalAssociativeNetworkInventory(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG)
        return fail("associative-network inventory source did not import as DWG");

    std::size_t networks = 0u;
    for (const DRW_AssociativeObject& object : data.dwgAssociativeObjects) {
        if (object.m_recordName != "ACDBASSOCNETWORK")
            continue;
        ++networks;
        std::cout << "network handle=" << object.handle
                  << " classVersion=" << object.m_classVersion
                  << " owner=" << object.parentHandle
                  << " owningNetwork=" << object.m_owningNetworkHandle
                  << " actionIndex=" << object.m_actionIndex
                  << " networkVersion=" << object.m_networkVersion
                  << " networkActionIndex=" << object.m_networkActionIndex
                  << " fieldsParsed=" << object.m_networkFieldsParsed
                  << " actions=" << object.m_actions.size()
                  << " ownedActions=" << object.m_ownedActions.size()
                  << '\n';
        for (const DRW_AssociativeHandleRef& action : object.m_actions)
            std::cout << "  action owned=" << action.m_isOwned
                      << " handle=" << action.m_handle << '\n';
        for (const DRW_AssociativePrefixStatus& status : object.m_prefixStatuses)
            if (status.m_kind
                == DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork
                || status.m_kind
                    == DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                std::cout << "  prefix kind="
                          << static_cast<unsigned>(status.m_kind)
                          << " startBit=" << status.m_startBit
                          << " bitSize=" << status.m_bitSize
                          << " classVersion=" << status.m_classVersion
                          << " status="
                          << static_cast<unsigned>(status.m_status) << '\n';
    }
    if (networks == 0u)
        return fail("associative-network inventory found no ACDBASSOCNETWORK records");

    std::cout << "sourceVersion=" << static_cast<unsigned>(data.sourceVersion)
              << " networkCount=" << networks
              << " dwgReadAttempted=" << data.dwgReadOutcome.attempted
              << " operationSucceeded="
              << data.dwgReadOutcome.operationSucceeded << '\n';
    return true;
}

bool generatedDimassocExtensionGraphNode() {
    dx_data data;
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1032;
    data.importGeneration = 1u;
    data.dwgReadOutcome.attempted = true;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 1u;
    data.namedObjectDictionary.parentHandle = 0u;
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_DIMASSOC", 2u});

    DRW_DimensionAssociation association;
    association.handle = 2u;
    association.parentHandle = 1u;
    association.m_dimensionHandle = 0x10u;
    if (!data.dwgDimensionAssociations.emplace(
            std::make_pair(data.importGeneration, association.handle),
            association).second
        || !DxIfaceExtensionGraphTestAccess::seedDimensionAssociationFrame(
            data, association))
        return fail("could not seed generated DIMASSOC source identity");

    dx_iface graph;
    if (!DxIfaceExtensionGraphTestAccess::prepare(graph, data, true))
        return fail("generated NOD-to-DIMASSOC graph was not admitted: "
            + graph.extensionGraphFailureDetail());

    data.dwgDimensionAssociations.begin()->second
        .m_hasUnrepresentableDetail = true;
    if (DxIfaceExtensionGraphTestAccess::prepare(graph, data, true)
        || graph.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph)
        return fail("DIMASSOC with unrepresentable body details passed graph preflight");
    data.dwgDimensionAssociations.begin()->second
        .m_hasUnrepresentableDetail = false;
    if (!DxIfaceExtensionGraphTestAccess::prepare(graph, data, true))
        return fail("generated DIMASSOC graph did not recover on same-adapter retry: "
            + graph.extensionGraphFailureDetail());
    std::cerr << "Generated NOD-to-DIMASSOC typed graph admission, "
                 "detail refusal and same-adapter retry PASS\n";
    return true;
}

struct PhysicalViewportLocatedViewport {
    const DRW_Viewport* viewport{nullptr};
    std::string blockName;
    bool mainContainer{false};
};

struct PhysicalViewportLocatedCircle {
    const DRW_Circle* circle{nullptr};
    std::string blockName;
    bool mainContainer{false};
};

struct PhysicalViewportSourceProfile {
    bool ac1021Source{false};
    bool ac1021LineweightsSource{false};
    bool ac1021TabletSource{false};
    bool ac1021ColorwhSource{false};
    bool ac1021TrueTypeSource{false};
    bool ac1021PlotScreeningSource{false};
    DRW::Version outputVersion{DRW::AC1021};
    std::vector<std::uint32_t> expectedHandles;
    std::vector<std::pair<std::uint32_t, int>> expectedOpaqueCallbacks;
};

bool selectPhysicalViewportSourceProfile(
        const dx_data& source, PhysicalViewportSourceProfile& profile) {
    const bool ac1021Source = source.sourceVersion == DRW::AC1021;
    const DRW::Version outputVersion = ac1021Source
        ? DRW::AC1021 : DRW::AC1024;
    const auto hasLayoutIdentity = [&source](std::uint32_t handle,
                                               const char* name) {
        return std::count_if(source.layouts.begin(), source.layouts.end(),
            [handle, name](const DRW_Layout& layout) {
                return layout.handle == handle && layout.name == name;
            }) == 1u;
    };
    const bool ac1021LineweightsSource = ac1021Source
        && source.layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x102u, "ISO A4 Size")
        && hasLayoutIdentity(0x108u, "Letter Size")
        && source.dwgReadOutcome.opaqueViewCallbacks == 49u;
    const bool ac1021TabletSource = ac1021Source
        && source.layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x1B18u, "ISO A2 Plot")
        && hasLayoutIdentity(0x2B16u, "ANSI C Plot")
        && source.dwgReadOutcome.opaqueViewCallbacks == 51u;
    const bool ac1021ColorwhSource = ac1021Source
        && source.layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x6E6u, "AutoCAD Color Index")
        && hasLayoutIdentity(0x1DBDu, "True Color")
        && source.dwgReadOutcome.opaqueViewCallbacks == 52u;
    const bool ac1021TrueTypeSource = ac1021Source
        && source.layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x18Eu, "ANSI A Plot")
        && hasLayoutIdentity(0x194u, "ISO A4 Plot")
        && source.dwgReadOutcome.opaqueViewCallbacks == 53u;
    const bool ac1021PlotScreeningSource = ac1021Source
        && source.layouts.size() == 7u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x2BDu, "Fill Patterns")
        && hasLayoutIdentity(0x2C5u, "Grayscales")
        && hasLayoutIdentity(0x2CDu, "Screening 100%")
        && hasLayoutIdentity(0x2D4u, "Screening 25%")
        && hasLayoutIdentity(0x2DBu, "Screening 50%")
        && hasLayoutIdentity(0x2E2u, "Screening 75%")
        && source.dwgReadOutcome.opaqueViewCallbacks == 69u;
    std::vector<std::uint32_t> expectedHandles;
    std::vector<std::pair<std::uint32_t, int>> expectedOpaqueCallbacks;
    if (ac1021LineweightsSource) {
        expectedHandles = {0x104u, 0x105u, 0x10Au, 0x10Bu};
        expectedOpaqueCallbacks = {
            {0x104u, 34}, {0x105u, 34},
            {0x10Au, 34}, {0x10Bu, 34}};
    } else if (ac1021TabletSource) {
        expectedHandles = {0x1B1Au, 0x1B1Bu, 0x2B18u, 0x2B19u};
        expectedOpaqueCallbacks = {
            {0x1B1Au, 34}, {0x1B1Bu, 34},
            {0x2B18u, 34}, {0x2B19u, 34}, {0x2B80u, 74}};
    } else if (ac1021ColorwhSource) {
        expectedHandles = {0x6A7u, 0x6A8u, 0x6AAu, 0x6ABu,
                           0x1D7Eu, 0x1D81u};
        expectedOpaqueCallbacks = {
            {0x6A7u, 34}, {0x6A8u, 34}, {0x6AAu, 34}, {0x6ABu, 34},
            {0x1D7Eu, 34}, {0x1D81u, 34}};
    } else if (ac1021TrueTypeSource) {
        expectedHandles = {0x190u, 0x191u, 0x196u, 0x197u};
        expectedOpaqueCallbacks = {
            {0x22u, 82}, {0x18Eu, 82}, {0x194u, 82},
            {0x190u, 34}, {0x191u, 34},
            {0x196u, 34}, {0x197u, 34}};
    } else if (ac1021PlotScreeningSource) {
        expectedHandles = {0x2BFu, 0x2C0u, 0x2C7u, 0x2C8u,
                           0x2CFu, 0x2D0u, 0x2D6u, 0x2D7u,
                           0x2DDu, 0x2DEu, 0x2E4u, 0x2E5u};
        expectedOpaqueCallbacks = {
            {0x22u, 82}, {0x2BDu, 82}, {0x2C5u, 82}, {0x2CDu, 82},
            {0x2D4u, 82}, {0x2DBu, 82}, {0x2E2u, 82},
            {0x2BFu, 34}, {0x2C0u, 34}, {0x2C7u, 34}, {0x2C8u, 34},
            {0x2CFu, 34}, {0x2D0u, 34}, {0x2D6u, 34}, {0x2D7u, 34},
            {0x2DDu, 34}, {0x2DEu, 34}, {0x2E4u, 34}, {0x2E5u, 34}};
    } else if (ac1021Source
        && source.dwgReadOutcome.opaqueViewCallbacks == 186u) {
        expectedHandles = {0x266u, 0x26Au};
        expectedOpaqueCallbacks = {
            {0x266u, 34}, {0x26Au, 34}, {0x268u, 79}, {0x26Cu, 79}};
    } else if (!ac1021Source
               && source.dwgReadOutcome.opaqueViewCallbacks == 228u) {
        expectedHandles = {0x28Bu, 0x290u};
        expectedOpaqueCallbacks = {
            {0x28Bu, 34}, {0x290u, 34}, {0x28Du, 79}, {0x292u, 79}};
    } else if (!ac1021Source
               && source.dwgReadOutcome.opaqueViewCallbacks == 109u) {
        expectedHandles = {0x52u};
        expectedOpaqueCallbacks = {{0x52u, 34}};
    } else {
        return fail("physical VIEWPORT witness is outside the admitted source censuses");
    }
    for (const auto& callback : expectedOpaqueCallbacks) {
        const bool entity = callback.second == 34 || callback.second == 74;
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueSourceHasType(
                source, source.importGeneration, callback.first,
                callback.second, entity))
            return fail("the physical VIEWPORT does not match its opaque type-34 callback identity");
    }
    profile.ac1021Source = ac1021Source;
    profile.ac1021LineweightsSource = ac1021LineweightsSource;
    profile.ac1021TabletSource = ac1021TabletSource;
    profile.ac1021ColorwhSource = ac1021ColorwhSource;
    profile.ac1021TrueTypeSource = ac1021TrueTypeSource;
    profile.ac1021PlotScreeningSource = ac1021PlotScreeningSource;
    profile.outputVersion = outputVersion;
    profile.expectedHandles = std::move(expectedHandles);
    profile.expectedOpaqueCallbacks = std::move(expectedOpaqueCallbacks);
    return true;
}

struct PhysicalViewportReadbackHelpers {
    std::function<bool(double, double)> sameDouble;
    std::function<bool(const DRW_Coord&, const DRW_Coord&)> sameCoord;
    std::function<bool(const DRW_Viewport&, const DRW_Viewport&, bool, bool)>
        sameProfile;
    std::function<bool(const std::vector<DRW_Variant>&,
                       const std::vector<DRW_Variant>&)> sameVariants;
    std::function<const DRW_Dictionary*(const dx_data&, std::uint32_t)>
        uniqueDictionary;
    std::function<const DRW_XRecord*(const dx_data&, std::uint32_t)>
        uniqueXRecord;
    std::function<const DRW_Scale*(const dx_data&, std::uint32_t)>
        uniqueScaleByHandle;
    std::function<const DRW_Scale*(const dx_data&, const std::string&)>
        uniqueScaleByName;
    std::function<const DRW_Layout*(const dx_data&, std::uint32_t)>
        uniqueLayoutForViewport;
    std::function<const DRW_Layout*(const dx_data&, const std::string&)>
        uniqueLayoutByName;
    std::function<const DRW_Block_Record*(const dx_data&, std::uint32_t)>
        uniqueBlockRecord;
    std::function<PhysicalViewportLocatedCircle(const dx_data&, std::uint32_t)>
        uniqueCircleByHandle;
};

bool verifyPhysicalViewportOutputReadback(
        const dx_data& source, const std::filesystem::path& outputPath,
        bool binary, const PhysicalViewportSourceProfile& profile,
        const std::vector<PhysicalViewportLocatedViewport>& sourceViewports,
        const DRW_Ole2Frame* sourceOle2Frame,
        const DRW_XRecord* sourceAseHierarchyCache,
        const PhysicalViewportReadbackHelpers& helpers) {
    const bool ac1021Source = profile.ac1021Source;
    const bool ac1021LineweightsSource = profile.ac1021LineweightsSource;
    const bool ac1021TabletSource = profile.ac1021TabletSource;
    const bool ac1021ColorwhSource = profile.ac1021ColorwhSource;
    const bool ac1021PlotScreeningSource = profile.ac1021PlotScreeningSource;
    const DRW::Version outputVersion = profile.outputVersion;
    const auto& expectedHandles = profile.expectedHandles;
    const auto& sameDouble = helpers.sameDouble;
    const auto& sameCoord = helpers.sameCoord;
    const auto& sameProfile = helpers.sameProfile;
    const auto& sameVariants = helpers.sameVariants;
    const auto& uniqueDictionary = helpers.uniqueDictionary;
    const auto& uniqueXRecord = helpers.uniqueXRecord;
    const auto& uniqueScaleByHandle = helpers.uniqueScaleByHandle;
    const auto& uniqueScaleByName = helpers.uniqueScaleByName;
    const auto& uniqueLayoutForViewport = helpers.uniqueLayoutForViewport;
    const auto& uniqueLayoutByName = helpers.uniqueLayoutByName;
    const auto& uniqueBlockRecord = helpers.uniqueBlockRecord;
    const auto& uniqueCircleByHandle = helpers.uniqueCircleByHandle;
        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != outputVersion)
            return fail("physical VIEWPORT output did not freshly reimport at its selected DXF version");
        if (ac1021PlotScreeningSource) {
            const auto sameSymbol = [](const std::string& lhs,
                                       const std::string& rhs) {
                if (lhs.size() != rhs.size())
                    return false;
                for (std::size_t index = 0u; index < lhs.size(); ++index)
                    if (std::toupper(static_cast<unsigned char>(lhs[index]))
                        != std::toupper(static_cast<unsigned char>(rhs[index])))
                        return false;
                return true;
            };
            const auto outputAseRoot = std::find_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ASE_INDEX_DICTIONARY";
                });
            const DRW_Dictionary* outputAseDictionary =
                outputAseRoot == output.namedObjectDictionary.m_entries.end()
                    ? nullptr : uniqueDictionary(output, outputAseRoot->m_handle);
            const DRW_XRecord* outputAseCache =
                outputAseDictionary == nullptr
                    || outputAseDictionary->m_entries.size() != 1u
                    || outputAseDictionary->m_entries.front().m_name
                        != "ASEBlockHierarchyIndexRecord"
                    ? nullptr
                    : uniqueXRecord(output,
                        outputAseDictionary->m_entries.front().m_handle);
            const DRW_Block_Record* outputColorSwatch = nullptr;
            std::size_t outputColorSwatchCount = 0u;
            for (const DRW_Block_Record& record : output.blockRecords)
                if (sameSymbol(record.name, "Color Swatch")) {
                    outputColorSwatch = &record;
                    ++outputColorSwatchCount;
                }
            if (outputAseRoot == output.namedObjectDictionary.m_entries.end()
                || std::count_if(
                    output.namedObjectDictionary.m_entries.begin(),
                    output.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ASE_INDEX_DICTIONARY";
                    }) != 1u
                || outputAseDictionary == nullptr
                || outputAseDictionary->parentHandle
                    != output.namedObjectDictionary.handle
                || outputAseDictionary->reactorHandles
                    != std::vector<std::uint32_t>{
                        output.namedObjectDictionary.handle}
                || outputAseCache == nullptr
                || outputAseCache->parentHandle != outputAseDictionary->handle
                || outputAseCache->reactorHandles
                    != std::vector<std::uint32_t>{outputAseDictionary->handle}
                || outputAseCache->m_cloning != 1
                || !outputAseCache->m_values.empty()
                || outputAseCache->m_handleValues.size() != 240u
                || outputAseCache->m_dataEntries.size() != 240u
                || outputColorSwatchCount != 1u
                || outputColorSwatch == nullptr)
                return fail("AC1021 plot-screening ASE NOD/dictionary/XRECORD graph changed on typed readback");
            const auto outputColorLayer = std::find_if(
                output.layers.begin(), output.layers.end(),
                [](const DRW_Layer& layer) {
                    return layer.name == "Color Table";
                });
            if (outputColorLayer == output.layers.end()
                || std::count_if(output.layers.begin(), output.layers.end(),
                    [](const DRW_Layer& layer) {
                        return layer.name == "Color Table";
                    }) != 1u)
                return fail("AC1021 plot-screening ASE target LAYER is missing or ambiguous on readback");
            std::set<std::uint32_t> outputAseTargetHandles;
            std::set<std::tuple<double, double, double>> outputAseTargetPoints;
            for (std::size_t targetIndex = 0u; targetIndex < 240u;
                 ++targetIndex) {
                const auto& sourceReference =
                    sourceAseHierarchyCache->m_handleValues[targetIndex];
                const auto& outputReference =
                    outputAseCache->m_handleValues[targetIndex];
                const DRW_Variant& outputPayload =
                    outputAseCache->m_dataEntries[targetIndex];
                const DRW_Insert* sourceTarget = nullptr;
                std::size_t sourceTargetMatches = 0u;
                for (const DRW_Entity* entity : source.mBlock->ent) {
                    if (entity == nullptr
                        || entity->handle != sourceReference.second)
                        continue;
                    sourceTarget = dynamic_cast<const DRW_Insert*>(entity);
                    ++sourceTargetMatches;
                }
                const DRW_Insert* outputTarget = nullptr;
                std::size_t outputTargetMatches = 0u;
                for (const DRW_Entity* entity : output.mBlock->ent) {
                    if (entity == nullptr
                        || entity->handle != outputReference.second)
                        continue;
                    outputTarget = dynamic_cast<const DRW_Insert*>(entity);
                    ++outputTargetMatches;
                }
                if (sourceReference.first != 330
                    || outputReference.first != 330
                    || outputPayload.code() != 330
                    || !((outputPayload.type() == DRW_Variant::INTEGER
                            && outputPayload.i_val() >= 0
                            && static_cast<std::uint32_t>(
                                outputPayload.i_val())
                                == outputReference.second)
                        || (outputPayload.type() == DRW_Variant::INTEGER64
                            && outputPayload.i64_val() >= 0
                            && static_cast<std::uint64_t>(
                                outputPayload.i64_val())
                                == outputReference.second))
                    || !outputAseTargetHandles.insert(
                        outputReference.second).second
                    || sourceTargetMatches != 1u || sourceTarget == nullptr
                    || outputTargetMatches != 1u || outputTarget == nullptr
                    || sourceTarget->basePoint.x != outputTarget->basePoint.x
                    || sourceTarget->basePoint.y != outputTarget->basePoint.y
                    || sourceTarget->basePoint.z != outputTarget->basePoint.z
                    || !sameSymbol(sourceTarget->name, outputTarget->name)
                    || !sameSymbol(outputTarget->name,
                                   outputColorSwatch->name)
                    || outputTarget->layer != outputColorLayer->name
                    || outputTarget->space != DRW::ModelSpace
                    || !outputAseTargetPoints.emplace(
                        outputTarget->basePoint.x, outputTarget->basePoint.y,
                        outputTarget->basePoint.z).second)
                {
                    std::cerr << "ASE target readback mismatch at ordered slot "
                              << targetIndex << ": source=0x" << std::hex
                              << sourceReference.second << " output=0x"
                              << outputReference.second << std::dec << '\n';
                    return fail("AC1021 plot-screening ASE XRECORD ordered reference did not resolve to its exact remapped Color Swatch INSERT on readback");
                }
            }
        }
        if (ac1021TabletSource) {
            const DRW_Ole2Frame* outputOle2Frame = nullptr;
            std::size_t outputOle2FrameCount = 0u;
            for (const DRW_Entity* entity : output.mBlock->ent) {
                const auto* frame =
                    dynamic_cast<const DRW_Ole2Frame*>(entity);
                if (frame == nullptr)
                    continue;
                outputOle2Frame = frame;
                ++outputOle2FrameCount;
            }
            for (const dx_ifaceBlock* block : output.blocks) {
                if (block == nullptr)
                    return fail("physical OLE2FRAME output has a null block container");
                for (const DRW_Entity* entity : block->ent)
                    if (entity != nullptr
                        && entity->eType == DRW::OLE2FRAME)
                        return fail("physical OLE2FRAME output moved out of model space");
            }
            if (outputOle2FrameCount != 1u || outputOle2Frame == nullptr
                || outputOle2Frame->handle == 0u
                || outputOle2Frame->handle == DRW::NoHandle
                || outputOle2Frame->parentHandle
                    != DRW::DxfModelSpaceBlockRecordHandle
                || outputOle2Frame->m_oleVersion
                    != sourceOle2Frame->m_oleVersion
                || outputOle2Frame->m_oleClient
                    != sourceOle2Frame->m_oleClient
                || outputOle2Frame->m_pt1.x != sourceOle2Frame->m_pt1.x
                || outputOle2Frame->m_pt1.y != sourceOle2Frame->m_pt1.y
                || outputOle2Frame->m_pt1.z != sourceOle2Frame->m_pt1.z
                || outputOle2Frame->m_pt2.x != sourceOle2Frame->m_pt2.x
                || outputOle2Frame->m_pt2.y != sourceOle2Frame->m_pt2.y
                || outputOle2Frame->m_pt2.z != sourceOle2Frame->m_pt2.z
                || outputOle2Frame->m_flags != sourceOle2Frame->m_flags
                || outputOle2Frame->m_mode != sourceOle2Frame->m_mode
                || outputOle2Frame->m_lockAspect
                    != sourceOle2Frame->m_lockAspect
                || outputOle2Frame->m_declaredPayloadLength
                    != sourceOle2Frame->m_payloadBytes.size()
                || outputOle2Frame->m_payloadBytes
                    != sourceOle2Frame->m_payloadBytes) {
                if (outputOle2Frame != nullptr)
                    std::cerr << "OLE2FRAME readback detail: count="
                        << outputOle2FrameCount << " handle=0x" << std::hex
                        << outputOle2Frame->handle << " owner=0x"
                        << outputOle2Frame->parentHandle << std::dec
                        << " payload-length="
                        << outputOle2Frame->m_declaredPayloadLength
                        << " expected-length="
                        << sourceOle2Frame->m_payloadBytes.size()
                        << " payload=" << outputOle2Frame->m_payloadBytes.size()
                        << '/' << sourceOle2Frame->m_payloadBytes.size() << '\n';
                return fail("physical OLE2FRAME DXF readback changed source fields, payload, identity or model-space ownership");
            }
        }
        std::vector<PhysicalViewportLocatedViewport> outputViewports;
        const auto appendOutputViewports = [&outputViewports](
                const dx_ifaceBlock* block, bool mainContainer) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport != nullptr)
                    outputViewports.push_back(
                        {viewport, block->name, mainContainer});
            }
        };
        appendOutputViewports(output.mBlock, true);
        for (const dx_ifaceBlock* block : output.blocks)
            appendOutputViewports(block, false);
        if (outputViewports.size() != expectedHandles.size())
            return fail("one or more physical census VIEWPORTs disappeared on readback");
        const auto sameFrozenLayerReferences = [&source, &output](
                const DRW_Viewport& expected, const DRW_Viewport& actual) {
            if (expected.frozenLayerHandles.size()
                != actual.frozenLayerHandles.size())
                return false;
            for (std::size_t index = 0u;
                 index < expected.frozenLayerHandles.size(); ++index) {
                const std::uint32_t sourceHandle =
                    expected.frozenLayerHandles[index];
                const auto sourceLayer = std::find_if(
                    source.layers.begin(), source.layers.end(),
                    [sourceHandle](const DRW_Layer& layer) {
                        return layer.handle == sourceHandle;
                    });
                if (sourceLayer == source.layers.end()
                    || std::count_if(source.layers.begin(), source.layers.end(),
                        [sourceHandle](const DRW_Layer& layer) {
                            return layer.handle == sourceHandle;
                        }) != 1u)
                    return false;
                const auto outputLayer = std::find_if(
                    output.layers.begin(), output.layers.end(),
                    [&sourceLayer](const DRW_Layer& layer) {
                        return layer.name == sourceLayer->name;
                    });
                if (outputLayer == output.layers.end()
                    || std::count_if(output.layers.begin(), output.layers.end(),
                        [&sourceLayer](const DRW_Layer& layer) {
                            return layer.name == sourceLayer->name;
                        }) != 1u
                    || actual.frozenLayerHandles[index] != outputLayer->handle)
                    return false;
            }
            return true;
        };
        std::vector<bool> matchedOutput(expectedHandles.size(), false);
        std::set<std::pair<int, int>> outputViewportStatusAndIds;
        std::set<std::pair<int, int>> expectedViewportStatusAndIds;
        std::set<std::uint32_t> outputViewportHandles;
        for (std::size_t index = 0; index < sourceViewports.size(); ++index) {
            std::size_t match = outputViewports.size();
            const DRW_Layout* matchSourceLayout =
                uniqueLayoutForViewport(source,
                    sourceViewports[index].viewport->handle);
            const DRW_Layout* matchOutputLayout = matchSourceLayout == nullptr
                ? nullptr : uniqueLayoutByName(output, matchSourceLayout->name);
            const DRW_Block_Record* matchOutputOwner =
                matchOutputLayout == nullptr ? nullptr
                    : uniqueBlockRecord(output,
                        matchOutputLayout->paperSpaceBlockRecordHandle.ref);
            if (ac1021PlotScreeningSource && matchOutputOwner == nullptr)
                return fail("AC1021 plot-screening output LAYOUT/BLOCK_RECORD is missing during VIEWPORT matching");
            for (std::size_t candidate = 0; candidate < outputViewports.size();
                 ++candidate) {
                if (ac1021PlotScreeningSource
                    && outputViewports[candidate].viewport->parentHandle
                        != matchOutputOwner->handle)
                    continue;
                if (sameProfile(*sourceViewports[index].viewport,
                                *outputViewports[candidate].viewport,
                                ac1021ColorwhSource,
                                ac1021PlotScreeningSource)
                    && sameFrozenLayerReferences(
                        *sourceViewports[index].viewport,
                        *outputViewports[candidate].viewport)) {
                    if (match != outputViewports.size())
                        return fail("physical VIEWPORT source projection is ambiguous on readback");
                    match = candidate;
                }
            }
            if (match == outputViewports.size() || matchedOutput[match]
                || (!ac1021PlotScreeningSource
                    && sourceViewports[index].mainContainer
                        != outputViewports[match].mainContainer)
                || (!ac1021LineweightsSource && !ac1021ColorwhSource
                    && !ac1021PlotScreeningSource
                    && sourceViewports[index].blockName
                        != outputViewports[match].blockName)) {
                std::cerr << "VIEWPORT readback match detail: source=0x"
                          << std::hex << sourceViewports[index].viewport->handle
                          << std::dec << " source-clip=0x" << std::hex
                          << sourceViewports[index].viewport->clipBoundaryHandle
                          << std::dec << " main="
                          << sourceViewports[index].mainContainer << " block='"
                          << sourceViewports[index].blockName << "' match="
                          << match << '/' << outputViewports.size() << '\n';
                for (const auto& candidate : outputViewports)
                    std::cerr << "  output handle=0x" << std::hex
                              << candidate.viewport->handle << " clip=0x"
                              << candidate.viewport->clipBoundaryHandle
                              << std::dec << " main=" << candidate.mainContainer
                              << " block='" << candidate.blockName << "' layer='"
                              << candidate.viewport->layer << "' visual=0x"
                              << std::hex << candidate.viewport->visualStyleHandle
                              << std::dec << '\n';
                return fail("physical VIEWPORT source fields, identity, or entity-container membership changed on readback");
            }
            const DRW_Viewport& sourceViewport =
                *sourceViewports[index].viewport;
            const DRW_Viewport& outputViewport =
                *outputViewports[match].viewport;
            const DRW_Layout* sourceLayout = uniqueLayoutForViewport(
                source, sourceViewport.handle);
            const DRW_Layout* outputLayout = sourceLayout == nullptr
                ? nullptr : uniqueLayoutByName(output, sourceLayout->name);
            // DXF LAYOUT has no physical viewport-list field. The source list
            // and output VIEWPORT owner are validated independently through
            // their shared named LAYOUT/BLOCK_RECORD route.
            if (sourceLayout == nullptr || outputLayout == nullptr)
                return fail("physical VIEWPORT paper-space LAYOUT record is missing or ambiguous on readback");
            const DRW_Block_Record* sourceOwner = uniqueBlockRecord(
                source, sourceLayout->paperSpaceBlockRecordHandle.ref);
            const DRW_Block_Record* outputOwner = uniqueBlockRecord(
                output, outputLayout->paperSpaceBlockRecordHandle.ref);
            const std::size_t outputStyleMatches = static_cast<std::size_t>(
                std::count_if(output.visualStyles.begin(),
                    output.visualStyles.end(), [&outputViewport](
                            const DRW_VisualStyle& style) {
                        return style.handle
                            == outputViewport.visualStyleHandle;
                    }));
            const std::size_t outputLayerMatches = static_cast<std::size_t>(
                std::count_if(output.layers.begin(), output.layers.end(),
                    [&outputViewport](const DRW_Layer& layer) {
                        return layer.name == outputViewport.layer;
                    }));
            if (sourceOwner == nullptr || outputOwner == nullptr
                || sourceOwner->layoutHandle != sourceLayout->handle
                || outputOwner->layoutHandle != outputLayout->handle
                || outputViewport.parentHandle != outputOwner->handle
                || outputStyleMatches != 1u || outputLayerMatches != 1u)
                return fail("physical VIEWPORT owner, layer, or visual-style target does not resolve after readback");
            if (ac1021PlotScreeningSource) {
                if (sourceViewport.frozenLayerHandles.size()
                    != outputViewport.frozenLayerHandles.size())
                    return fail("AC1021 plot-screening VIEWPORT frozen-layer reference count changed on readback");
                for (std::size_t frozenIndex = 0u;
                     frozenIndex < sourceViewport.frozenLayerHandles.size();
                     ++frozenIndex) {
                    const std::uint32_t sourceFrozenHandle =
                        sourceViewport.frozenLayerHandles[frozenIndex];
                    const auto sourceFrozen = std::find_if(
                        source.layers.begin(), source.layers.end(),
                        [sourceFrozenHandle](const DRW_Layer& layer) {
                            return layer.handle == sourceFrozenHandle;
                        });
                    if (sourceFrozen == source.layers.end()
                        || std::count_if(source.layers.begin(),
                            source.layers.end(),
                            [sourceFrozenHandle](const DRW_Layer& layer) {
                                return layer.handle == sourceFrozenHandle;
                            }) != 1u)
                        return fail("AC1021 plot-screening frozen-layer source handle is unresolved or ambiguous");
                    const auto outputFrozen = std::find_if(
                        output.layers.begin(), output.layers.end(),
                        [&sourceFrozen](const DRW_Layer& layer) {
                            return layer.name == sourceFrozen->name;
                        });
                    if (outputFrozen == output.layers.end()
                        || std::count_if(output.layers.begin(),
                            output.layers.end(),
                            [&sourceFrozen](const DRW_Layer& layer) {
                                return layer.name == sourceFrozen->name;
                            }) != 1u
                        || outputViewport.frozenLayerHandles[frozenIndex]
                            != outputFrozen->handle)
                        return fail("AC1021 plot-screening frozen-layer reference did not resolve to the remapped output LAYER");
                }
            }
            if (ac1021ColorwhSource) {
                if ((sourceViewport.clipBoundaryHandle == 0u)
                    != (outputViewport.clipBoundaryHandle == 0u))
                    return fail("AC1021 colorwh VIEWPORT clip-boundary reference presence changed on readback");
                if (sourceViewport.clipBoundaryHandle != 0u) {
                    const PhysicalViewportLocatedCircle sourceBoundary = uniqueCircleByHandle(
                        source, sourceViewport.clipBoundaryHandle);
                    const PhysicalViewportLocatedCircle outputBoundary = uniqueCircleByHandle(
                        output, outputViewport.clipBoundaryHandle);
                    if (sourceBoundary.circle == nullptr
                        || outputBoundary.circle == nullptr
                        || sourceBoundary.circle->parentHandle
                            != sourceViewport.parentHandle
                        || outputBoundary.circle->parentHandle
                            != outputOwner->handle
                        || outputBoundary.circle->layer
                            != outputViewport.layer
                        || outputBoundary.mainContainer
                            != outputViewports[match].mainContainer
                        || outputBoundary.blockName
                            != outputViewports[match].blockName
                        || !sameCoord(sourceBoundary.circle->basePoint,
                                      outputBoundary.circle->basePoint)
                        || !sameDouble(sourceBoundary.circle->radious,
                                      outputBoundary.circle->radious)
                        || !sameCoord(sourceBoundary.circle->extPoint,
                                      outputBoundary.circle->extPoint))
                        return fail("AC1021 colorwh remapped clip-boundary CIRCLE does not resolve in the same output paper-space owner with unchanged geometry");
                }
            }
            const auto sourceLayoutViewport = std::find(
                sourceLayout->viewportHandles.begin(),
                sourceLayout->viewportHandles.end(), sourceViewport.handle);
            if (sourceLayoutViewport == sourceLayout->viewportHandles.end())
                return fail("physical VIEWPORT source is absent from its LAYOUT member list");
            const int projectedStatus = static_cast<int>(
                sourceLayoutViewport - sourceLayout->viewportHandles.begin() + 1);
            expectedViewportStatusAndIds.emplace(
                projectedStatus, projectedStatus);
            if (outputViewport.handle == 0u
                || outputViewport.handle == DRW::NoHandle
                || !outputViewportHandles.insert(outputViewport.handle).second)
                return fail("physical VIEWPORT output handles are missing or aliased");
            const DRW_Dictionary* sourceExtension =
                sourceViewport.xDictHandle == 0u ? nullptr
                    : uniqueDictionary(source, sourceViewport.xDictHandle);
            const DRW_Dictionary* outputExtension =
                outputViewport.xDictHandle == 0u ? nullptr
                    : uniqueDictionary(output, outputViewport.xDictHandle);
            if ((sourceViewport.xDictHandle == 0u)
                    != (sourceExtension == nullptr)
                || (outputViewport.xDictHandle == 0u)
                    != (outputExtension == nullptr))
                return fail("physical VIEWPORT extension dictionary presence changed on output/readback");
            if (sourceExtension != nullptr) {
                if (sourceExtension->parentHandle != sourceViewport.handle
                    || outputExtension->parentHandle != outputViewport.handle
                    || sourceExtension->cloning != outputExtension->cloning
                    || sourceExtension->hardOwner != outputExtension->hardOwner
                    || !sourceExtension->hasCompleteDwgEntries()
                    || !outputExtension->hasCompleteDxfEntries()
                    || sourceExtension->m_entries.size()
                        != outputExtension->m_entries.size())
                    return fail("physical VIEWPORT extension dictionary owner or body changed on output/readback");
                for (std::size_t entry = 0;
                     entry < sourceExtension->m_entries.size(); ++entry) {
                    const DRW_Dictionary::Entry& sourceEntry =
                        sourceExtension->m_entries[entry];
                    const DRW_Dictionary::Entry& outputEntry =
                        outputExtension->m_entries[entry];
                    const DRW_XRecord* sourceChild =
                        uniqueXRecord(source, sourceEntry.m_handle);
                    const DRW_XRecord* outputChild =
                        uniqueXRecord(output, outputEntry.m_handle);
                    if (sourceEntry.m_name != outputEntry.m_name
                        || sourceChild == nullptr || outputChild == nullptr
                        || sourceChild->parentHandle != sourceExtension->handle
                        || outputChild->parentHandle != outputExtension->handle
                        || sourceChild->m_dataEntries.size()
                            != outputChild->m_dataEntries.size()
                        || !sameVariants(sourceChild->m_dataEntries,
                                         outputChild->m_dataEntries))
                        return fail("physical VIEWPORT extension dictionary key or XRECORD owner edge changed on output/readback");
                    if (ac1021Source && sourceChild->m_handleValues.size() == 1u
                        && sourceChild->m_handleValues.front().first == 340) {
                        const std::uint32_t sourceScaleHandle =
                            sourceChild->m_handleValues.front().second;
                        const DRW_Scale* sourceScale = uniqueScaleByHandle(
                            source, sourceScaleHandle);
                        const DRW_Scale* outputScale = sourceScale == nullptr
                            ? nullptr : uniqueScaleByName(
                                  output, sourceScale->name);
                        if (sourceScale == nullptr || outputScale == nullptr
                            || sourceScale->parentHandle == 0u
                            || sourceScale->parentHandle == DRW::NoHandle
                            || outputScale->parentHandle == 0u
                            || outputScale->parentHandle == DRW::NoHandle
                            || outputChild->m_handleValues.size() != 1u
                            || outputChild->m_handleValues.front().first != 340
                            || outputChild->m_handleValues.front().second
                                != outputScale->handle
                            || outputScale->name != sourceScale->name
                            || outputScale->paperUnits != sourceScale->paperUnits
                            || outputScale->drawingUnits
                                != sourceScale->drawingUnits)
                            return fail("AC1021 VIEWPORT annotation XRECORD group-340 target did not resolve to its remapped SCALE record");
                    }
                }
            }
            matchedOutput[match] = true;
            outputViewportStatusAndIds.emplace(
                outputViewports[match].viewport->vpstatus,
                outputViewports[match].viewport->vpID);
        }
        if (outputViewportStatusAndIds
            != expectedViewportStatusAndIds)
            return fail("physical VIEWPORT group 68/69 output projection did not produce the ordered paper-space identities");
        std::cerr << "Physical VIEWPORT " << (binary ? "binary" : "ASCII")
                  << " readback passed: " << sourceViewports.size()
                  << (ac1021TabletSource
                      ? " source projection(s) and OLE2FRAME, "
                      : " source projection(s), ")
                  << source.dwgReadOutcome.opaqueFramesOutputQualified << '/'
                  << source.dwgReadOutcome.opaqueViewCallbacks
                  << " source callbacks qualified, full typed "
                     "view fields, entity-container membership, extension "
                     "dictionary/XRECORD owner edges, derived group 68/69, atomic "
                     "refusal and same-adapter retry.\n";
    return true;
}

bool physicalViewportOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || (source.sourceVersion != DRW::AC1021
            && source.sourceVersion != DRW::AC1024))
        return fail("physical viewport source is outside the admitted AC1021/AC1024 profiles");
    PhysicalViewportSourceProfile profile;
    if (!selectPhysicalViewportSourceProfile(source, profile))
        return false;
    const bool ac1021Source = profile.ac1021Source;
    const bool ac1021LineweightsSource = profile.ac1021LineweightsSource;
    const bool ac1021TabletSource = profile.ac1021TabletSource;
    const bool ac1021ColorwhSource = profile.ac1021ColorwhSource;
    const bool ac1021TrueTypeSource = profile.ac1021TrueTypeSource;
    const bool ac1021PlotScreeningSource = profile.ac1021PlotScreeningSource;
    const DRW::Version outputVersion = profile.outputVersion;
    const auto& expectedHandles = profile.expectedHandles;
    const auto& expectedOpaqueCallbacks = profile.expectedOpaqueCallbacks;
    std::vector<PhysicalViewportLocatedViewport> sourceViewports(
        expectedHandles.size());
    const auto findViewports = [&expectedHandles](
            const dx_data& data, std::vector<PhysicalViewportLocatedViewport>& found) {
        const auto visit = [&expectedHandles, &found](
                const dx_ifaceBlock* block, bool mainContainer) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport == nullptr
                    || std::find(expectedHandles.begin(), expectedHandles.end(),
                                 viewport->handle) == expectedHandles.end())
                    continue;
                const std::size_t index = static_cast<std::size_t>(
                    std::find(expectedHandles.begin(), expectedHandles.end(),
                              viewport->handle) - expectedHandles.begin());
                if (found[index].viewport != nullptr)
                    return false;
                found[index] = {viewport, block->name, mainContainer};
            }
            return true;
        };
        if (!visit(data.mBlock, true))
            return false;
        for (const dx_ifaceBlock* block : data.blocks)
            if (!visit(block, false))
                return false;
        return std::all_of(found.begin(), found.end(),
            [](const PhysicalViewportLocatedViewport& item) { return item.viewport != nullptr; });
    };
    if (!findViewports(source, sourceViewports))
        return fail("opaque-census VIEWPORT handles are not unique typed block members");
    const DRW_Ole2Frame* sourceOle2Frame = nullptr;
    if (ac1021TabletSource) {
        for (const DRW_Entity* entity : source.mBlock->ent) {
            const auto* frame = dynamic_cast<const DRW_Ole2Frame*>(entity);
            if (frame == nullptr)
                continue;
            if (sourceOle2Frame != nullptr)
                return fail("AC1021 tablet OLE2FRAME source membership is ambiguous");
            sourceOle2Frame = frame;
        }
        for (const dx_ifaceBlock* block : source.blocks) {
            if (block == nullptr)
                return fail("AC1021 tablet contains a null typed block");
            for (const DRW_Entity* entity : block->ent)
                if (entity != nullptr && entity->eType == DRW::OLE2FRAME)
                    return fail("AC1021 tablet OLE2FRAME is outside the model-space callback container");
        }
        const DRW_Ole2Frame* snapshot =
            DxIfaceStandardDwgCaptureTestAccess::ole2FrameSource(
                source, source.importGeneration, 0x2B80u);
        if (sourceOle2Frame == nullptr || sourceOle2Frame->handle != 0x2B80u
            || snapshot == nullptr
            || snapshot->m_rawBytes != sourceOle2Frame->m_rawBytes
            || snapshot->m_payloadBytes
                != sourceOle2Frame->m_payloadBytes
            || !DxIfaceStandardDwgCaptureTestAccess::opaqueSourceHasType(
                source, source.importGeneration, 0x2B80u, 74, true))
            return fail("AC1021 tablet OLE2FRAME is not bound to the independent source-frame and model-space membership evidence");
    }
    const auto sameDouble = [](double lhs, double rhs) {
        return lhs == rhs;
    };
    const auto sameCoord = [&sameDouble](const DRW_Coord& lhs,
                                         const DRW_Coord& rhs) {
        return sameDouble(lhs.x, rhs.x) && sameDouble(lhs.y, rhs.y)
            && sameDouble(lhs.z, rhs.z);
    };
    const auto sameProfile = [&sameDouble, &sameCoord](
            const DRW_Viewport& expected, const DRW_Viewport& actual,
            bool remappedClipBoundary, bool remappedFrozenLayerHandles) {
        return actual.eType == DRW::VIEWPORT
            && actual.space == expected.space
            && actual.layer == expected.layer
            && actual.lineType == expected.lineType
            && actual.color == expected.color
            && actual.color24 == expected.color24
            && actual.colorName == expected.colorName
            && actual.transparency == expected.transparency
            && actual.lWeight == expected.lWeight
            && sameDouble(actual.ltypeScale, expected.ltypeScale)
            && actual.material == expected.material
            && actual.plotStyle == expected.plotStyle
            && actual.shadow == expected.shadow
            && actual.shadowHandle == expected.shadowHandle
            && actual.fullVisualStyleHandle == expected.fullVisualStyleHandle
            && actual.faceVisualStyleHandle == expected.faceVisualStyleHandle
            && actual.edgeVisualStyleHandle == expected.edgeVisualStyleHandle
            && actual.reactorHandles == expected.reactorHandles
            && actual.visible == expected.visible
            && sameCoord(actual.basePoint, expected.basePoint)
            && sameDouble(actual.pswidth, expected.pswidth)
            && sameDouble(actual.psheight, expected.psheight)
            // ODA §20.4.38 does not store DXF groups 68/69 in the DWG
            // VIEWPORT entity body. The adapter derives those DXF values from
            // paper-space ownership/order, so validate them separately below.
            && sameDouble(actual.centerPX, expected.centerPX)
            && sameDouble(actual.centerPY, expected.centerPY)
            && sameDouble(actual.snapPX, expected.snapPX)
            && sameDouble(actual.snapPY, expected.snapPY)
            && sameDouble(actual.snapSpPX, expected.snapSpPX)
            && sameDouble(actual.snapSpPY, expected.snapSpPY)
            && sameDouble(actual.gridSpX, expected.gridSpX)
            && sameDouble(actual.gridSpY, expected.gridSpY)
            && sameCoord(actual.viewDir, expected.viewDir)
            && sameCoord(actual.viewTarget, expected.viewTarget)
            && sameDouble(actual.viewLength, expected.viewLength)
            && sameDouble(actual.frontClip, expected.frontClip)
            && sameDouble(actual.backClip, expected.backClip)
            && sameDouble(actual.viewHeight, expected.viewHeight)
            && sameDouble(actual.snapAngle, expected.snapAngle)
            && sameDouble(actual.twistAngle, expected.twistAngle)
            && sameDouble(actual.circleZoom, expected.circleZoom)
            && actual.majorGridLines == expected.majorGridLines
            && actual.statusFlags == expected.statusFlags
            && actual.styleSheet == expected.styleSheet
            && actual.renderMode == expected.renderMode
            && actual.ucsAtOrigin == expected.ucsAtOrigin
            && actual.ucsPerViewport == expected.ucsPerViewport
            && sameCoord(actual.ucsOrigin, expected.ucsOrigin)
            && sameCoord(actual.ucsXAxis, expected.ucsXAxis)
            && sameCoord(actual.ucsYAxis, expected.ucsYAxis)
            && sameDouble(actual.ucsElevation, expected.ucsElevation)
            && actual.ucsOrthographicType == expected.ucsOrthographicType
            && actual.shadePlotMode == expected.shadePlotMode
            && actual.useDefaultLighting == expected.useDefaultLighting
            && actual.defaultLightingType == expected.defaultLightingType
            && sameDouble(actual.brightness, expected.brightness)
            && sameDouble(actual.contrast, expected.contrast)
            && actual.ambientColor == expected.ambientColor
            && actual.ambientColorRgb == expected.ambientColorRgb
            && actual.ambientColorName == expected.ambientColorName
            && (remappedClipBoundary
                || actual.clipBoundaryHandle == expected.clipBoundaryHandle)
            && actual.namedUcsHandle == expected.namedUcsHandle
            && actual.baseUcsHandle == expected.baseUcsHandle
            && actual.backgroundHandle == expected.backgroundHandle
            && actual.visualStyleHandle == expected.visualStyleHandle
            && actual.shadePlotHandle == expected.shadePlotHandle
            && actual.m_sunHandle == expected.m_sunHandle
            && (remappedFrozenLayerHandles
                || actual.frozenLayerHandles == expected.frozenLayerHandles);
    };
    const auto sameVariant = [&sameCoord](const DRW_Variant& lhs,
                                          const DRW_Variant& rhs) {
        if (lhs.code() != rhs.code() || lhs.type() != rhs.type())
            return false;
        switch (lhs.type()) {
        case DRW_Variant::STRING:
            return lhs.content.s != nullptr && rhs.content.s != nullptr
                && *lhs.content.s == *rhs.content.s;
        case DRW_Variant::INTEGER:
            return lhs.i_val() == rhs.i_val();
        case DRW_Variant::INTEGER64:
            return lhs.i64_val() == rhs.i64_val();
        case DRW_Variant::DOUBLE:
            return lhs.d_val() == rhs.d_val();
        case DRW_Variant::COORD:
            return lhs.coord() != nullptr && rhs.coord() != nullptr
                && sameCoord(*lhs.coord(), *rhs.coord());
        case DRW_Variant::BINARY:
            return lhs.binary() != nullptr && rhs.binary() != nullptr
                && *lhs.binary() == *rhs.binary();
        case DRW_Variant::INVALID:
            return true;
        }
        return false;
    };
    const auto sameVariants = [&sameVariant](
            const std::vector<DRW_Variant>& lhs,
            const std::vector<DRW_Variant>& rhs) {
        return lhs.size() == rhs.size()
            && std::equal(lhs.begin(), lhs.end(), rhs.begin(), sameVariant);
    };
    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            found = &dictionary;
        }
        return found;
    };
    const auto uniqueXRecord = [](const dx_data& data, std::uint32_t handle) {
        const DRW_XRecord* found = nullptr;
        for (const DRW_XRecord& record : data.xRecords) {
            if (record.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_XRecord*>(nullptr);
            found = &record;
        }
        return found;
    };
    const auto uniqueScaleByHandle = [](const dx_data& data,
                                        std::uint32_t handle) {
        const DRW_Scale* found = nullptr;
        for (const DRW_Scale& scale : data.scales) {
            if (scale.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Scale*>(nullptr);
            found = &scale;
        }
        return found;
    };
    const auto uniqueScaleByName = [](const dx_data& data,
                                      const std::string& name) {
        const DRW_Scale* found = nullptr;
        for (const DRW_Scale& scale : data.scales) {
            if (scale.name != name)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Scale*>(nullptr);
            found = &scale;
        }
        return found;
    };
    const auto uniqueLayoutForViewport = [](const dx_data& data,
                                            std::uint32_t handle) {
        const DRW_Layout* found = nullptr;
        for (const DRW_Layout& layout : data.layouts) {
            if (std::count(layout.viewportHandles.begin(),
                           layout.viewportHandles.end(), handle) == 0)
                continue;
            if (std::count(layout.viewportHandles.begin(),
                           layout.viewportHandles.end(), handle) != 1
                || found != nullptr)
                return static_cast<const DRW_Layout*>(nullptr);
            found = &layout;
        }
        return found;
    };
    const auto uniqueLayoutByName = [](const dx_data& data,
                                       const std::string& name) {
        const DRW_Layout* found = nullptr;
        for (const DRW_Layout& layout : data.layouts) {
            if (layout.name != name)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Layout*>(nullptr);
            found = &layout;
        }
        return found;
    };
    const auto uniqueBlockRecord = [](const dx_data& data,
                                      std::uint32_t handle) {
        const DRW_Block_Record* found = nullptr;
        for (const DRW_Block_Record& block : data.blockRecords) {
            if (block.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Block_Record*>(nullptr);
            found = &block;
        }
        return found;
    };
    const auto uniqueCircleByHandle = [](const dx_data& data,
                                         std::uint32_t handle) {
        PhysicalViewportLocatedCircle found;
        std::size_t matches = 0u;
        const auto visit = [&found, &matches, handle](
                const dx_ifaceBlock* block, bool mainContainer) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->handle != handle
                    || entity->eType != DRW::CIRCLE)
                    continue;
                const auto* circle = dynamic_cast<const DRW_Circle*>(entity);
                if (circle == nullptr)
                    continue;
                found = {circle, block->name, mainContainer};
                ++matches;
            }
        };
        visit(data.mBlock, true);
        for (const dx_ifaceBlock* block : data.blocks)
            visit(block, false);
        return matches == 1u ? found : PhysicalViewportLocatedCircle{};
    };
    const DRW_XRecord* sourceAseHierarchyCache = nullptr;
    if (ac1021Source && !ac1021LineweightsSource
        && !ac1021TabletSource && !ac1021ColorwhSource
        && !ac1021TrueTypeSource && !ac1021PlotScreeningSource) {
        const DRW_Layout* layout =
            uniqueLayoutByName(source, "dwgmodels.com");
        if (layout == nullptr || layout->handle != 0xD7u
            || layout->viewportCount != 2
            || layout->viewportHandles.size() != 2u
            || std::count(layout->viewportHandles.begin(),
                          layout->viewportHandles.end(), 0x266u) != 1
            || std::count(layout->viewportHandles.begin(),
                          layout->viewportHandles.end(), 0x26Au) != 1)
            return fail("AC1021 dwgmodels.com LAYOUT does not own the exact two VIEWPORT handles");
        const DRW_Block_Record* owner = uniqueBlockRecord(
            source, layout->paperSpaceBlockRecordHandle.ref);
        if (owner == nullptr || owner->layoutHandle != layout->handle
            || owner->name != "*Paper_Space")
            return fail("AC1021 paper-space BLOCK_RECORD does not point back to dwgmodels.com");
        for (const auto& located : sourceViewports) {
            const DRW_Viewport& viewport = *located.viewport;
            const std::uint32_t expectedDictionary =
                viewport.handle == 0x266u ? 0x267u : 0x26Bu;
            const std::uint32_t expectedXrecord =
                viewport.handle == 0x266u ? 0x268u : 0x26Cu;
            const DRW_Dictionary* extension = uniqueDictionary(
                source, expectedDictionary);
            const DRW_XRecord* xrecord = uniqueXRecord(
                source, expectedXrecord);
            const std::size_t styleMatches = static_cast<std::size_t>(
                std::count_if(source.visualStyles.begin(),
                    source.visualStyles.end(), [&viewport](
                            const DRW_VisualStyle& style) {
                        return style.handle == viewport.visualStyleHandle;
                    }));
            const std::size_t layerMatches = static_cast<std::size_t>(
                std::count_if(source.layers.begin(), source.layers.end(),
                    [&viewport](const DRW_Layer& layer) {
                        return layer.name == viewport.layer;
                    }));
            if (uniqueLayoutForViewport(source, viewport.handle) != layout)
                return fail("AC1021 VIEWPORT is not uniquely listed by dwgmodels.com");
            if (located.blockName != "*U0"
                || viewport.space != DRW::PaperSpace
                || viewport.parentHandle != 0u)
                return fail("AC1021 VIEWPORT container profile changed: block="
                    + located.blockName + " main="
                    + std::to_string(located.mainContainer) + " space="
                    + std::to_string(static_cast<int>(viewport.space))
                    + " parent=" + std::to_string(viewport.parentHandle));
            if (viewport.xDictHandle != expectedDictionary
                || extension == nullptr
                || extension->parentHandle != viewport.handle
                || !extension->hasCompleteDwgEntries()
                || extension->m_entries.size() != 1u
                || extension->m_entries.front().m_name
                    != "ASDK_XREC_ANNOTATION_SCALE_INFO"
                || extension->m_entries.front().m_handle != expectedXrecord)
                return fail("AC1021 VIEWPORT extension-dictionary source role changed");
            if (xrecord == nullptr
                || xrecord->parentHandle != extension->handle
                || xrecord->m_dataEntries.empty()
                || xrecord->m_rawDataValid)
                return fail("AC1021 VIEWPORT XRECORD source role or payload is unavailable");
            if (!DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                    source, expectedDictionary)
                || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                    source, expectedXrecord))
                return fail("AC1021 VIEWPORT extension graph is missing standard source-frame eligibility");
            if (styleMatches != 1u || layerMatches != 1u)
                return fail("AC1021 VIEWPORT layer or visual-style dependency is missing/ambiguous");
        }
    } else if (ac1021PlotScreeningSource) {
        const auto verifyLayout = [&source, &uniqueLayoutByName,
                                   &uniqueBlockRecord](
                const char* name, std::uint32_t layoutHandle,
                std::uint32_t blockHandle,
                std::initializer_list<std::uint32_t> viewportHandles) {
            const DRW_Layout* layout = uniqueLayoutByName(source, name);
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(source,
                      layout->paperSpaceBlockRecordHandle.ref);
            return layout != nullptr && layout->handle == layoutHandle
                && layout->viewportCount
                    == static_cast<std::int32_t>(viewportHandles.size())
                && layout->viewportHandles
                    == std::vector<std::uint32_t>(viewportHandles)
                && owner != nullptr && owner->handle == blockHandle
                && owner->layoutHandle == layoutHandle;
        };
        if (!verifyLayout("Fill Patterns", 0x2BDu, 0x2BEu,
                          {0x2BFu, 0x2C0u})
            || !verifyLayout("Grayscales", 0x2C5u, 0x2C6u,
                             {0x2C7u, 0x2C8u})
            || !verifyLayout("Screening 100%", 0x2CDu, 0x2CEu,
                             {0x2CFu, 0x2D0u})
            || !verifyLayout("Screening 25%", 0x2D4u, 0x2D5u,
                             {0x2D6u, 0x2D7u})
            || !verifyLayout("Screening 50%", 0x2DBu, 0x2DCu,
                             {0x2DDu, 0x2DEu})
            || !verifyLayout("Screening 75%", 0x2E2u, 0x2E3u,
                             {0x2E4u, 0x2E5u}))
            return fail("AC1021 plot-screening LAYOUT/BLOCK_RECORD viewport lists are not exact and reciprocal");
        const DRW_Dictionary* aseDictionary =
            uniqueDictionary(source, 0x67Eu);
        sourceAseHierarchyCache = uniqueXRecord(source, 0x67Fu);
        const std::size_t aseRootMatches = static_cast<std::size_t>(
            std::count_if(source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ASE_INDEX_DICTIONARY"
                        && entry.m_handle == 0x67Eu;
                }));
        const DRW_Block_Record* colorSwatch =
            uniqueBlockRecord(source, 0x2Bu);
        if (!source.hasNamedObjectDictionary
            || source.namedObjectDictionary.handle != 0x0Cu
            || aseRootMatches != 1u || aseDictionary == nullptr
            || aseDictionary->parentHandle != 0x0Cu
            || aseDictionary->reactorHandles
                != std::vector<std::uint32_t>{0x0Cu}
            || aseDictionary->m_entries.size() != 1u
            || aseDictionary->m_entries.front().m_name
                != "ASEBlockHierarchyIndexRecord"
            || aseDictionary->m_entries.front().m_handle != 0x67Fu
            || sourceAseHierarchyCache == nullptr
            || sourceAseHierarchyCache->parentHandle != 0x67Eu
            || sourceAseHierarchyCache->reactorHandles
                != std::vector<std::uint32_t>{0x67Eu}
            || sourceAseHierarchyCache->m_cloning != 1
            || !sourceAseHierarchyCache->m_values.empty()
            || sourceAseHierarchyCache->m_handleValues.size() != 240u
            || sourceAseHierarchyCache->m_dataEntries.size() != 240u
            || source.mBlock == nullptr || colorSwatch == nullptr
            || colorSwatch->name != "Color Swatch")
            return fail("AC1021 plot-screening ASE NOD/dictionary/XRECORD or INSERT target profile changed");
        std::set<std::uint32_t> aseTargetHandles;
        std::set<std::tuple<double, double, double>> aseTargetPoints;
        for (std::size_t targetIndex = 0u; targetIndex < 240u;
             ++targetIndex) {
            const auto& reference =
                sourceAseHierarchyCache->m_handleValues[targetIndex];
            const DRW_Variant& payload =
                sourceAseHierarchyCache->m_dataEntries[targetIndex];
            if (reference.first != 330 || reference.second == 0u
                || reference.second == DRW::NoHandle
                || payload.code() != 330
                || !((payload.type() == DRW_Variant::INTEGER
                        && payload.i_val() >= 0
                        && static_cast<std::uint32_t>(payload.i_val())
                            == reference.second)
                    || (payload.type() == DRW_Variant::INTEGER64
                        && payload.i64_val() >= 0
                        && static_cast<std::uint64_t>(payload.i64_val())
                            == reference.second))
                || !aseTargetHandles.insert(reference.second).second)
                return fail("AC1021 plot-screening ASE XRECORD ordered handle payload is invalid");
            const DRW_Insert* target = nullptr;
            std::size_t targetMatches = 0u;
            for (const DRW_Entity* entity : source.mBlock->ent) {
                if (entity == nullptr || entity->handle != reference.second)
                    continue;
                target = dynamic_cast<const DRW_Insert*>(entity);
                ++targetMatches;
            }
            if (targetMatches != 1u || target == nullptr
                || target->eType != DRW::INSERT
                || target->blockRecH.ref != colorSwatch->handle
                || target->space != DRW::ModelSpace
                || target->layer != "Color Table"
                || !aseTargetPoints.emplace(target->basePoint.x,
                    target->basePoint.y, target->basePoint.z).second)
                return fail("AC1021 plot-screening ASE target is not a unique Color Swatch model-space INSERT");
        }
        for (const auto& located : sourceViewports) {
            const DRW_Viewport& viewport = *located.viewport;
            const DRW_Layout* layout = uniqueLayoutForViewport(
                source, viewport.handle);
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(
                      source, layout->paperSpaceBlockRecordHandle.ref);
            const bool firstLayer = viewport.handle == 0x2BFu
                || viewport.handle == 0x2C7u || viewport.handle == 0x2CFu
                || viewport.handle == 0x2D6u || viewport.handle == 0x2DDu
                || viewport.handle == 0x2E4u;
            const std::uint32_t expectedLayer = firstLayer ? 0x10u : 0x2BBu;
            const auto layer = std::find_if(
                source.layers.begin(), source.layers.end(),
                [expectedLayer, &viewport](const DRW_Layer& candidate) {
                    return candidate.handle == expectedLayer
                        && candidate.name == viewport.layer;
                });
            const auto style = std::find_if(
                source.visualStyles.begin(), source.visualStyles.end(),
                [&viewport](const DRW_VisualStyle& candidate) {
                    return candidate.handle == 0x6BEu
                        && candidate.handle == viewport.visualStyleHandle;
                });
            if (layout == nullptr || owner == nullptr
                || owner->layoutHandle != layout->handle
                || viewport.space != DRW::PaperSpace
                || viewport.xDictHandle != 0u
                || !viewport.reactorHandles.empty()
                || layer == source.layers.end()
                || style == source.visualStyles.end())
                return fail("AC1021 plot-screening VIEWPORT layout, layer/style, or optional-reference profile changed");
        }
    } else if (ac1021TrueTypeSource) {
        const auto verifyLayout = [&source, &uniqueLayoutByName,
                                   &uniqueBlockRecord](
                const char* name, std::uint32_t layoutHandle,
                std::uint32_t blockHandle,
                std::initializer_list<std::uint32_t> viewportHandles) {
            const DRW_Layout* layout = uniqueLayoutByName(source, name);
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(source,
                      layout->paperSpaceBlockRecordHandle.ref);
            return layout != nullptr && layout->handle == layoutHandle
                && layout->viewportCount
                    == static_cast<std::int32_t>(viewportHandles.size())
                && layout->viewportHandles
                    == std::vector<std::uint32_t>(viewportHandles)
                && owner != nullptr && owner->handle == blockHandle
                && owner->layoutHandle == layoutHandle;
        };
        if (!verifyLayout("ANSI A Plot", 0x18Eu, 0x18Fu,
                          {0x190u, 0x191u})
            || !verifyLayout("ISO A4 Plot", 0x194u, 0x195u,
                             {0x196u, 0x197u}))
            return fail("AC1021 truetype LAYOUT/BLOCK_RECORD viewport lists are not exact and reciprocal");
        for (const auto& located : sourceViewports) {
            const DRW_Viewport& viewport = *located.viewport;
            const DRW_Layout* layout = uniqueLayoutForViewport(
                source, viewport.handle);
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(
                      source, layout->paperSpaceBlockRecordHandle.ref);
            const std::uint32_t expectedLayout =
                viewport.handle == 0x190u || viewport.handle == 0x191u
                    ? 0x18Eu : 0x194u;
            const std::uint32_t expectedLayer =
                viewport.handle == 0x190u || viewport.handle == 0x196u
                    ? 0x10u : 0x18Cu;
            const auto layer = std::find_if(
                source.layers.begin(), source.layers.end(),
                [expectedLayer, &viewport](const DRW_Layer& candidate) {
                    return candidate.handle == expectedLayer
                        && candidate.name == viewport.layer;
                });
            const auto style = std::find_if(
                source.visualStyles.begin(), source.visualStyles.end(),
                [&viewport](const DRW_VisualStyle& candidate) {
                    return candidate.handle == 0x8F8u
                        && candidate.handle == viewport.visualStyleHandle;
                });
            if (layout == nullptr || layout->handle != expectedLayout
                || viewport.space != DRW::PaperSpace
                || owner == nullptr || owner->layoutHandle != layout->handle
                || viewport.xDictHandle != 0u
                || !viewport.reactorHandles.empty()
                || viewport.clipBoundaryHandle != 0u
                || layer == source.layers.end()
                || style == source.visualStyles.end())
                return fail("AC1021 truetype VIEWPORT layout, layer/style, or optional-reference profile changed");
        }
    } else if (ac1021TabletSource) {
        const auto verifyLayout = [&source, &uniqueLayoutByName,
                                   &uniqueBlockRecord](
                const char* name, std::uint32_t layoutHandle,
                std::uint32_t blockHandle,
                std::initializer_list<std::uint32_t> viewportHandles) {
            const DRW_Layout* layout = uniqueLayoutByName(source, name);
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(
                      source, layout->paperSpaceBlockRecordHandle.ref);
            return layout != nullptr && layout->handle == layoutHandle
                && layout->viewportCount
                    == static_cast<std::int32_t>(viewportHandles.size())
                && layout->viewportHandles
                    == std::vector<std::uint32_t>(viewportHandles)
                && owner != nullptr && owner->handle == blockHandle
                && owner->layoutHandle == layoutHandle;
        };
        if (!verifyLayout("ISO A2 Plot", 0x1B18u, 0x1B19u,
                          {0x1B1Au, 0x1B1Bu})
            || !verifyLayout("ANSI C Plot", 0x2B16u, 0x2B17u,
                             {0x2B18u, 0x2B19u}))
            return fail("AC1021 tablet LAYOUT/BLOCK_RECORD viewport lists are not exact and reciprocal");
        for (const auto& located : sourceViewports) {
            const DRW_Viewport& viewport = *located.viewport;
            const DRW_Layout* layout = uniqueLayoutForViewport(
                source, viewport.handle);
            const char* expectedLayout =
                viewport.handle == 0x1B1Au || viewport.handle == 0x1B1Bu
                    ? "ISO A2 Plot" : "ANSI C Plot";
            if (layout == nullptr || layout->name != expectedLayout
                || viewport.space != DRW::PaperSpace
                || viewport.xDictHandle != 0u)
                return fail("AC1021 tablet VIEWPORT owner/layout or extension profile changed");
        }
    } else if (ac1021ColorwhSource) {
        const auto verifyLayout = [&source, &uniqueLayoutByName,
                                   &uniqueBlockRecord](
                const char* name, std::uint32_t layoutHandle,
                std::uint32_t expectedBlockHandle,
                std::initializer_list<std::uint32_t> viewportHandles) {
            const DRW_Layout* layout = uniqueLayoutByName(source, name);
            const std::uint32_t blockHandle = layout == nullptr ? 0u
                : layout->paperSpaceBlockRecordHandle.ref;
            const DRW_Block_Record* owner = uniqueBlockRecord(source, blockHandle);
            return layout != nullptr && layout->handle == layoutHandle
                && blockHandle == expectedBlockHandle
                && layout->viewportCount
                    == static_cast<std::int32_t>(viewportHandles.size())
                && layout->viewportHandles
                    == std::vector<std::uint32_t>(viewportHandles)
                && owner != nullptr && owner->handle == blockHandle
                && owner->layoutHandle == layoutHandle;
        };
        if (!verifyLayout("AutoCAD Color Index", 0x6E6u, 0x6A6u,
                          {0x6A7u, 0x6A8u, 0x6AAu, 0x6ABu})
            || !verifyLayout("True Color", 0x1DBDu, 0x1D7Du,
                             {0x1D7Eu, 0x1D81u}))
            return fail("AC1021 colorwh LAYOUT/BLOCK_RECORD viewport lists are not exact and reciprocal");
        for (const auto& located : sourceViewports) {
            const DRW_Viewport& viewport = *located.viewport;
            const DRW_Layout* layout = uniqueLayoutForViewport(
                source, viewport.handle);
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(
                    source, layout->paperSpaceBlockRecordHandle.ref);
            const std::uint32_t expectedLayout =
                viewport.handle == 0x6A7u || viewport.handle == 0x6A8u
                    || viewport.handle == 0x6AAu || viewport.handle == 0x6ABu
                    ? 0x6E6u : 0x1DBDu;
            const std::uint32_t expectedLayer =
                viewport.handle == 0x6A7u || viewport.handle == 0x1D7Eu
                    ? 0x10u : 0x4D6u;
            const auto layer = std::find_if(
                source.layers.begin(), source.layers.end(),
                [expectedLayer, &viewport](const DRW_Layer& candidate) {
                    return candidate.handle == expectedLayer
                        && candidate.name == viewport.layer;
                });
            const auto style = std::find_if(
                source.visualStyles.begin(), source.visualStyles.end(),
                [&viewport](const DRW_VisualStyle& candidate) {
                    return candidate.handle == 0xBEF7u
                        && candidate.handle == viewport.visualStyleHandle;
                });
            if (layout == nullptr || layout->handle != expectedLayout
                || viewport.space != DRW::PaperSpace
                || owner == nullptr || owner->layoutHandle != layout->handle
                || (!located.mainContainer
                    && (located.blockName != owner->name
                        || (viewport.parentHandle != 0u
                            && viewport.parentHandle != owner->handle)))
                || (located.mainContainer && viewport.parentHandle != 0u
                    && viewport.parentHandle != owner->handle)
                || viewport.xDictHandle != 0u
                || !viewport.reactorHandles.empty()
                || layer == source.layers.end()
                || style == source.visualStyles.end())
                return fail("AC1021 colorwh VIEWPORT layout, layer/style, or optional-reference profile changed");
            const std::uint32_t expectedClip = viewport.handle == 0x6AAu
                ? 0x6A9u : viewport.handle == 0x1D81u ? 0x1D80u : 0u;
            if (viewport.clipBoundaryHandle != expectedClip)
                return fail("AC1021 colorwh VIEWPORT clip-boundary handle profile changed");
            constexpr int nonRectangularClipFlag = 0x10000;
            if (((viewport.statusFlags & nonRectangularClipFlag) != 0)
                != (expectedClip != 0u))
                return fail("AC1021 colorwh VIEWPORT clip flag and boundary handle disagree");
            if (expectedClip != 0u) {
                const PhysicalViewportLocatedCircle boundary = uniqueCircleByHandle(
                    source, expectedClip);
                if (boundary.circle == nullptr
                    || boundary.circle->parentHandle != viewport.parentHandle
                    || boundary.circle->space != DRW::PaperSpace
                    || boundary.circle->layer != viewport.layer
                    || boundary.mainContainer != located.mainContainer
                    || boundary.blockName != located.blockName)
                    return fail("AC1021 colorwh nonrectangular clip boundary is not a unique co-owned paper-space CIRCLE");
            }
        }
    } else if (ac1021LineweightsSource) {
        const auto verifyLayout = [&source, &uniqueLayoutByName,
                                   &uniqueBlockRecord](
                const char* name, std::uint32_t layoutHandle,
                std::uint32_t expectedBlockHandle,
                std::initializer_list<std::uint32_t> viewportHandles) {
            const DRW_Layout* layout = uniqueLayoutByName(source, name);
            const std::uint32_t blockHandle = layout == nullptr ? 0u
                : layout->paperSpaceBlockRecordHandle.ref;
            const DRW_Block_Record* owner = uniqueBlockRecord(source, blockHandle);
            return layout != nullptr && layout->handle == layoutHandle
                && blockHandle == expectedBlockHandle
                && layout->viewportCount
                    == static_cast<std::int32_t>(viewportHandles.size())
                && layout->viewportHandles
                    == std::vector<std::uint32_t>(viewportHandles)
                && owner != nullptr && owner->handle == blockHandle
                && owner->layoutHandle == layoutHandle;
        };
        const bool layoutsMatch =
            verifyLayout("ISO A4 Size", 0x102u, 0x103u,
                         {0x104u, 0x105u})
            && verifyLayout("Letter Size", 0x108u, 0x109u,
                            {0x10Au, 0x10Bu});
        if (!layoutsMatch) {
            for (const char* name : {"ISO A4 Size", "Letter Size"}) {
                const DRW_Layout* layout = uniqueLayoutByName(source, name);
                if (layout == nullptr) {
                    std::cerr << "LAYOUT profile missing: " << name << '\n';
                    continue;
                }
                const DRW_Block_Record* owner = uniqueBlockRecord(
                    source, layout->paperSpaceBlockRecordHandle.ref);
                std::cerr << "LAYOUT profile detail: name=" << name
                          << " handle=0x" << std::hex << layout->handle
                          << " block=0x"
                          << layout->paperSpaceBlockRecordHandle.ref
                          << std::dec << " count=" << layout->viewportCount
                          << " members=";
                for (const std::uint32_t handle : layout->viewportHandles)
                    std::cerr << "0x" << std::hex << handle << ' ';
                std::cerr << std::dec << " owner-name="
                          << (owner == nullptr ? "<missing>" : owner->name)
                          << " owner-layout=0x"
                          << (owner == nullptr ? 0u : owner->layoutHandle)
                          << '\n';
            }
            return fail("AC1021 lineweights LAYOUT-to-VIEWPORT or BLOCK_RECORD roles changed");
        }
        for (const auto& located : sourceViewports) {
            const DRW_Viewport& viewport = *located.viewport;
            const std::uint32_t expectedLayer =
                viewport.handle == 0x104u || viewport.handle == 0x10Au
                    ? 0x10u : 0x2Du;
            const DRW_Layout* layout = uniqueLayoutForViewport(
                source, viewport.handle);
            const std::uint32_t expectedLayout =
                viewport.handle == 0x104u || viewport.handle == 0x105u
                    ? 0x102u : 0x108u;
            const std::size_t layerMatches = static_cast<std::size_t>(
                std::count_if(source.layers.begin(), source.layers.end(),
                    [expectedLayer, &viewport](const DRW_Layer& layer) {
                        return layer.handle == expectedLayer
                            && layer.name == viewport.layer;
                    }));
            const std::size_t styleMatches = static_cast<std::size_t>(
                std::count_if(source.visualStyles.begin(),
                    source.visualStyles.end(), [&viewport](
                            const DRW_VisualStyle& style) {
                        return style.handle == 0x208u
                            && style.handle == viewport.visualStyleHandle;
                    }));
            const DRW_Block_Record* owner = layout == nullptr ? nullptr
                : uniqueBlockRecord(
                    source, layout->paperSpaceBlockRecordHandle.ref);
            if (located.mainContainer != (viewport.parentHandle == 0u)
                || viewport.space != DRW::PaperSpace
                || (viewport.parentHandle != 0u
                    && (owner == nullptr
                        || viewport.parentHandle != owner->handle))
                || layout == nullptr || layout->handle != expectedLayout
                || owner == nullptr || owner->layoutHandle != layout->handle
                || (!located.mainContainer
                    && located.blockName != owner->name)
                || layerMatches != 1u || styleMatches != 1u
                || viewport.xDictHandle != 0u
                || !viewport.reactorHandles.empty()
                || viewport.shadePlotMode != 0
                || viewport.shadePlotHandle != 0u
                || viewport.backgroundHandle != 0u
                || viewport.m_sunHandle != 0u
                || !viewport.frozenLayerHandles.empty()) {
                std::cerr << "VIEWPORT profile detail: handle=0x" << std::hex
                          << viewport.handle << " parent=0x"
                          << viewport.parentHandle << " layout=0x"
                          << (layout == nullptr ? 0u : layout->handle)
                          << " expected-layout=0x" << expectedLayout
                          << " owner=0x" << (owner == nullptr ? 0u : owner->handle)
                          << " owner-layout=0x"
                          << (owner == nullptr ? 0u : owner->layoutHandle)
                          << std::dec << " block='" << located.blockName
                          << "' owner-name='"
                          << (owner == nullptr ? "<missing>" : owner->name)
                          << "' layer='" << viewport.layer << "' layer-matches="
                          << layerMatches << " style=0x" << std::hex
                          << viewport.visualStyleHandle << std::dec
                          << " style-matches=" << styleMatches
                          << " xdict=" << viewport.xDictHandle
                          << " reactors=" << viewport.reactorHandles.size()
                          << " shade=" << viewport.shadePlotMode << '/'
                          << viewport.shadePlotHandle << " background="
                          << viewport.backgroundHandle << " sun="
                          << viewport.m_sunHandle << " frozen="
                          << viewport.frozenLayerHandles.size() << '\n';
                return fail("AC1021 lineweights VIEWPORT owner, layer/style, optional-link, or entity-container profile changed");
            }
        }
    }
    for (const bool binary : {false, true}) {
        const std::size_t initialQualifiedCount =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source);
        std::vector<bool> initiallyQualified(expectedOpaqueCallbacks.size(), false);
        for (std::size_t index = 0u;
             index < expectedOpaqueCallbacks.size(); ++index)
            initiallyQualified[index] =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration,
                    expectedOpaqueCallbacks[index].first);
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-viewport-physical-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "preserve physical VIEWPORT destination\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical VIEWPORT destination sentinel");
        }
        dx_iface writer;
        const auto exportSelected = [&]() {
            return writer.fileExport(
                outputPath.string(), outputVersion, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                ac1021Source ? dx_dwgReadCompletenessPolicy::AllowPartial
                             : dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        DRW_Viewport* mutableViewport = const_cast<DRW_Viewport*>(
            sourceViewports.front().viewport);
        if (mutableViewport == nullptr)
            return fail("the first census VIEWPORT could not be selected for the refusal control");
        const double originalHeight = mutableViewport->viewHeight;
        mutableViewport->viewHeight = std::numeric_limits<double>::infinity();
        const bool invalidPayloadRejected = !exportSelected();
        std::ifstream refusedOutput(outputPath, std::ios::binary);
        const std::string refusedContents{
            std::istreambuf_iterator<char>{refusedOutput}, {}};
        mutableViewport->viewHeight = originalHeight;
        if (!invalidPayloadRejected || refusedContents != sentinel)
            return fail("invalid physical VIEWPORT payload was not refused atomically");
        bool qualificationChanged =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != initialQualifiedCount;
        for (std::size_t index = 0u;
             !qualificationChanged
                 && index < expectedOpaqueCallbacks.size(); ++index) {
            qualificationChanged =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration,
                    expectedOpaqueCallbacks[index].first)
                != initiallyQualified[index];
        }
        if (qualificationChanged)
            return fail("refused physical VIEWPORT export changed published callback qualifications");
        if (!exportSelected())
            return fail("corrected physical VIEWPORT source could not retry on the same adapter");
        if (ac1021Source && !ac1021LineweightsSource
            && !ac1021TabletSource && !ac1021ColorwhSource
            && !ac1021TrueTypeSource && !ac1021PlotScreeningSource) {
            for (const std::uint32_t handle :
                    {0x267u, 0x268u, 0x26Bu, 0x26Cu}) {
                if (!DxIfaceStandardDwgCaptureTestAccess::standardDwgOutputQualified(
                        writer, source.importGeneration, handle)) {
                    return fail("physical AC1021 VIEWPORT extension DICTIONARY/XRECORD frame "
                        + std::to_string(handle)
                        + " lacks finalized standard output proof");
                }
            }
        }
        for (const auto& callback : expectedOpaqueCallbacks) {
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, callback.first))
                return fail("successful physical VIEWPORT/XRECORD retry did not publish its exact opaque source identity");
        }
        if (ac1021TabletSource) {
            if (sourceOle2Frame == nullptr
                || sourceOle2Frame->m_payloadBytes.empty())
                return fail("AC1021 tablet OLE2FRAME has no payload for the staged mismatch control");
            const std::string oleSentinel =
                "preserve physical OLE2FRAME destination\n";
            {
                std::ofstream existing(outputPath,
                    std::ios::binary | std::ios::trunc);
                if (!existing || !(existing << oleSentinel))
                    return fail("could not seed physical OLE2FRAME destination sentinel");
            }
            const std::size_t qualifiedBeforeOleFailure =
                DxIfaceStandardDwgCaptureTestAccess::
                    opaqueOutputQualificationCount(source);
            auto* mutableOle2Frame =
                const_cast<DRW_Ole2Frame*>(sourceOle2Frame);
            const std::uint8_t originalPayloadByte =
                mutableOle2Frame->m_payloadBytes.front();
            mutableOle2Frame->m_payloadBytes.front() ^= 0x01u;
            const bool oleMismatchRejected = !exportSelected();
            std::ifstream refusedOleOutput(outputPath, std::ios::binary);
            const std::string refusedOleContents{
                std::istreambuf_iterator<char>{refusedOleOutput}, {}};
            mutableOle2Frame->m_payloadBytes.front() = originalPayloadByte;
            if (!oleMismatchRejected || refusedOleContents != oleSentinel
                || DxIfaceStandardDwgCaptureTestAccess::
                    opaqueOutputQualificationCount(source)
                    != qualifiedBeforeOleFailure)
                return fail("changed OLE2FRAME payload was not refused atomically without publishing callback qualification");
            if (!exportSelected())
                return fail("restored physical OLE2FRAME could not retry on the same writer");
        }
        const std::size_t qualifiedOpaqueCallbacks =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source);
        if (!ac1021Source
            && (source.dwgReadOutcome.opaqueViewCallbacks
                    != (expectedHandles.size() == 2u ? 228u : 109u)
                || source.dwgReadOutcome.opaqueFramesOutputQualified
                    != source.dwgReadOutcome.opaqueViewCallbacks
                || qualifiedOpaqueCallbacks
                    != source.dwgReadOutcome.opaqueViewCallbacks))
            return fail("physical VIEWPORT retry did not qualify every source-bound callback in the admitted AC1024 witness");
        if (ac1021Source && !ac1021LineweightsSource
            && !ac1021TabletSource && !ac1021ColorwhSource
            && !ac1021TrueTypeSource && !ac1021PlotScreeningSource
            && source.dwgReadOutcome.opaqueViewCallbacks != 186u)
            return fail("physical AC1021 VIEWPORT source census changed during output");
        if (ac1021TabletSource
            && (source.dwgReadOutcome.opaqueViewCallbacks != 51u
                || qualifiedOpaqueCallbacks != 51u))
            return fail("physical AC1021 tablet VIEWPORT source census or selected callback proof count changed");
        if (ac1021LineweightsSource
            && source.dwgReadOutcome.opaqueViewCallbacks != 49u)
            return fail("physical AC1021 lineweights VIEWPORT source census changed during output");
        if (ac1021ColorwhSource
            && (source.dwgReadOutcome.opaqueViewCallbacks != 52u
                || qualifiedOpaqueCallbacks != 52u))
            return fail("physical AC1021 colorwh VIEWPORT source census or selected callback proof count changed");
        if (ac1021TrueTypeSource
            && (source.dwgReadOutcome.opaqueViewCallbacks != 53u
                || source.dwgReadOutcome.opaqueFramesOutputQualified != 53u
                || qualifiedOpaqueCallbacks != 53u))
            return fail("physical AC1021 truetype layout/viewport source census or strict callback proof count changed");
        if (ac1021PlotScreeningSource
            && (source.dwgReadOutcome.opaqueViewCallbacks != 69u
                || source.dwgReadOutcome.opaqueFramesOutputQualified != 69u
                || qualifiedOpaqueCallbacks != 69u))
            return fail("physical AC1021 plot-screening layout/viewport source census or strict callback proof count changed");

        PhysicalViewportReadbackHelpers readbackHelpers{
            sameDouble, sameCoord, sameProfile, sameVariants,
            uniqueDictionary, uniqueXRecord, uniqueScaleByHandle,
            uniqueScaleByName, uniqueLayoutForViewport, uniqueLayoutByName,
            uniqueBlockRecord, uniqueCircleByHandle};
        if (!verifyPhysicalViewportOutputReadback(
                source, outputPath, binary, profile, sourceViewports,
                sourceOle2Frame, sourceAseHierarchyCache, readbackHelpers))
            return false;
    }
    return true;
}
}
