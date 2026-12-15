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
bool threeDimensionalTypedCallbackExactRuntimeGuard() {
    struct DerivedMesh final : DRW_Mesh {
        std::uint32_t unrepresentedState{17u};
    };
    struct DerivedSpline final : DRW_Spline {
        std::uint32_t unrepresentedState{19u};
    };
    struct DerivedHelix final : DRW_Helix {
        std::uint32_t unrepresentedState{23u};
    };
    struct DerivedPlaneSurface final : DRW_PlaneSurface {
        std::uint32_t unrepresentedState{29u};
    };
    struct DerivedModeler final : DRW_ModelerGeometry {
        DerivedModeler() : DRW_ModelerGeometry(DRW::E3DSOLID) {}
        std::uint32_t unrepresentedState{31u};
    };

    const auto verifyRefusalAndRetry = [](
            const char* family, const auto& rejectDerived,
            const auto& acceptExact, const auto& exactRuntimeType) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        rejectDerived(adapter);
        if (!data.typedEntityCaptureFailed || data.mBlock == nullptr
            || !data.mBlock->ent.empty()
            || data.typedEntityRetainedRecords != 0u)
            return fail(std::string(family)
                        + " callback retained a derived runtime object by slicing");

        data.typedEntityCaptureFailed = false;
        acceptExact(adapter);
        if (data.typedEntityCaptureFailed || data.mBlock->ent.size() != 1u
            || data.typedEntityRetainedRecords != 1u
            || !exactRuntimeType(data.mBlock->ent.front()))
            return fail(std::string(family)
                        + " exact callback retry did not retain the built-in type");
        return true;
    };

    DerivedMesh derivedMesh;
    if (!verifyRefusalAndRetry(
            "MESH",
            [&](dx_iface& adapter) { adapter.addMesh(derivedMesh); },
            [](dx_iface& adapter) {
                const DRW_Mesh exact;
                adapter.addMesh(exact);
            },
            [](const DRW_Entity* entity) {
                return entity != nullptr && entity->eType == DRW::MESH
                    && typeid(*entity) == typeid(DRW_Mesh);
            }))
        return false;

    DerivedSpline derivedSpline;
    if (!verifyRefusalAndRetry(
            "SPLINE",
            [&](dx_iface& adapter) { adapter.addSpline(&derivedSpline); },
            [](dx_iface& adapter) {
                const DRW_Spline exact;
                adapter.addSpline(&exact);
            },
            [](const DRW_Entity* entity) {
                return entity != nullptr && entity->eType == DRW::SPLINE
                    && typeid(*entity) == typeid(DRW_Spline);
            }))
        return false;

    DerivedHelix derivedHelix;
    if (!verifyRefusalAndRetry(
            "HELIX",
            [&](dx_iface& adapter) { adapter.addHelix(&derivedHelix); },
            [](dx_iface& adapter) {
                const DRW_Helix exact;
                adapter.addHelix(&exact);
            },
            [](const DRW_Entity* entity) {
                return entity != nullptr && entity->eType == DRW::HELIX
                    && typeid(*entity) == typeid(DRW_Helix);
            }))
        return false;

    DerivedPlaneSurface derivedPlane;
    if (!verifyRefusalAndRetry(
            "PLANESURFACE",
            [&](dx_iface& adapter) { adapter.addSurface(&derivedPlane); },
            [](dx_iface& adapter) {
                const DRW_PlaneSurface exact;
                adapter.addSurface(&exact);
            },
            [](const DRW_Entity* entity) {
                return entity != nullptr
                    && entity->eType == DRW::PLANESURFACE
                    && typeid(*entity) == typeid(DRW_PlaneSurface);
            }))
        return false;

    DerivedModeler derivedModeler;
    return verifyRefusalAndRetry(
        "3DSOLID",
        [&](dx_iface& adapter) {
            adapter.addModelerGeometry(derivedModeler);
        },
        [](dx_iface& adapter) {
            const DRW_ModelerGeometry exact(DRW::E3DSOLID);
            adapter.addModelerGeometry(exact);
        },
        [](const DRW_Entity* entity) {
            return entity != nullptr && entity->eType == DRW::E3DSOLID
                && typeid(*entity) == typeid(DRW_ModelerGeometry);
        });
}

bool classicPointCloudGraphOutputControls(
        bool binary, const std::filesystem::path& graphPath) {
        // The classic POINTCLOUD profile is authored-only. Preserve the
        // caller's root key while exercising the same closed graph edges as
        // the Ex profile; this generated key is not a canonical-name claim.
        dx_data classicGraphData;
        classicGraphData.sourceFormat = dx_source_format::Unknown;
        classicGraphData.sourceVersion = DRW::AC1027;
        classicGraphData.hasNamedObjectDictionary = true;
        classicGraphData.namedObjectDictionary.handle = 0xCu;
        classicGraphData.namedObjectDictionary.hardOwner = 1;
        classicGraphData.namedObjectDictionary.m_entries.push_back(
            {"LOCAL_CLASSIC_POINTCLOUD_ROOT", 0xB600u,
             DRW_Dictionary::Entry::DxfHandleCode::SoftOwner});
        DRW_Dictionary classicPointCloudDictionary;
        classicPointCloudDictionary.handle = 0xB600u;
        classicPointCloudDictionary.parentHandle = 0xCu;
        classicPointCloudDictionary.hardOwner = 1;
        classicPointCloudDictionary.m_entries.push_back(
            {"LOCAL_CLASSIC_POINTCLOUD_DEF", 0xB601u,
             DRW_Dictionary::Entry::DxfHandleCode::HardOwner});
        classicGraphData.dictionaries.push_back(classicPointCloudDictionary);
        dx_iface classicGraphAdapter;
        classicGraphAdapter.cData = &classicGraphData;
        classicGraphAdapter.currentBlock = classicGraphData.mBlock;
        DRW_PointCloudDef classicDefinition;
        classicDefinition.m_kind = DRW_PointCloudDef::Definition;
        classicDefinition.handle = 0xB601u;
        classicDefinition.parentHandle = 0xB600u;
        classicDefinition.m_classVersion = 2;
        classicDefinition.m_sourceFilename = "local-classic-cloud.rcs";
        classicDefinition.m_pointCount = 21u;
        classicDefinition.m_extentsMin = DRW_Coord{-2.0, -3.0, -4.0};
        classicDefinition.m_extentsMax = DRW_Coord{5.0, 6.0, 7.0};
        classicDefinition.reactorHandles.push_back(0xB603u);
        classicDefinition.setDwgCommonObjectState(1, 0u, false);
        classicGraphAdapter.addPointCloudDef(classicDefinition);
        DRW_PointCloudDef classicReactor;
        classicReactor.m_kind = DRW_PointCloudDef::Reactor;
        classicReactor.handle = 0xB603u;
        classicReactor.parentHandle = 0xB602u;
        classicReactor.m_classVersion = 2;
        classicGraphAdapter.addPointCloudDef(classicReactor);
        DRW_PointCloud classicCloud;
        classicCloud.handle = 0xB602u;
        classicCloud.classVersion = 2u;
        classicCloud.definitionHandle = 0xB601u;
        classicCloud.reactorHandle = 0xB603u;
        classicCloud.savedFilename = "local-classic-cloud.rcs";
        classicCloud.sourceFileCount = 1;
        classicCloud.sourceFiles = {"local-classic-cloud.rcs"};
        classicCloud.pointCount = 21u;
        classicGraphAdapter.addPointCloud(&classicCloud);
        if (classicGraphData.pointCloudObjectCaptureFailed
            || classicGraphData.typedEntityCaptureFailed
            || classicGraphData.pointCloudObjectRetainedRecords != 2u
            || classicGraphData.pointCloudDefinitions.size() != 2u
            || classicGraphData.mBlock == nullptr
            || classicGraphData.mBlock->ent.size() != 1u)
            return fail("authored classic POINTCLOUD graph was not retained");

        const auto classicGraphPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-classic-cloud-graph-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(classicGraphPath))
            return fail("classic point-cloud graph output path unexpectedly exists");
        struct ClassicGraphCleanup {
            std::filesystem::path path;
            ~ClassicGraphCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } classicGraphCleanup{classicGraphPath};
        const std::string classicGraphSentinel =
            "CLASSIC_POINTCLOUD_GRAPH_DESTINATION\n";
        {
            std::ofstream existing(classicGraphPath, std::ios::binary);
            existing << classicGraphSentinel;
            if (!existing)
                return fail("could not create classic point-cloud graph sentinel");
        }
        if (classicGraphAdapter.fileExport(
                classicGraphPath.string(), DRW::AC1024, binary,
                &classicGraphData, false, true))
            return fail("classic point-cloud reference graph was emitted below AC1027");
        {
            std::ifstream previous(classicGraphPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != classicGraphSentinel)
                return fail("unsupported classic point-cloud target changed the destination");
        }
        DRW_PointCloudDef& retainedClassicDefinition =
            classicGraphData.pointCloudDefinitions.front();
        retainedClassicDefinition.name = "UNREPRESENTED_CLASSIC_CLOUD_NAME";
        retainedClassicDefinition.flags = 1;
        if (classicGraphAdapter.fileExport(
                classicGraphPath.string(), DRW::AC1027, binary,
                &classicGraphData, false, true))
            return fail("unrepresented classic definition metadata was emitted");
        {
            std::ifstream previous(classicGraphPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != classicGraphSentinel)
                return fail("unrepresented classic definition metadata changed the destination");
        }
        retainedClassicDefinition.name.clear();
        retainedClassicDefinition.flags = 0;
        classicReactor.parentHandle = 0xB604u;
        classicGraphData.pointCloudDefinitions.back().parentHandle = 0xB604u;
        if (classicGraphAdapter.fileExport(
                classicGraphPath.string(), DRW::AC1027, binary,
                &classicGraphData, false, true))
            return fail("nonreciprocal classic point-cloud reactor owner was emitted");
        {
            std::ifstream previous(classicGraphPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != classicGraphSentinel)
                return fail("invalid classic point-cloud graph changed the destination");
        }
        classicReactor.parentHandle = 0xB602u;
        classicGraphData.pointCloudDefinitions.back().parentHandle = 0xB602u;
        if (!classicGraphAdapter.fileExport(
                classicGraphPath.string(), DRW::AC1027, binary,
                &classicGraphData, false, true))
            return fail("corrected classic point-cloud graph retry failed");
        dx_data classicGraphReadback;
        dx_iface classicGraphReader;
        if (!classicGraphReader.fileImport(classicGraphPath.string(),
                                           &classicGraphReadback, false)
            || classicGraphReadback.pointCloudDefinitions.size() != 2u
            || !classicGraphReadback.hasNamedObjectDictionary
            || classicGraphReadback.namedObjectDictionary.m_entries.empty()
            || classicGraphReadback.mBlock == nullptr
            || classicGraphReadback.mBlock->ent.size() != 1u)
            return fail("classic point-cloud definition/reactor graph did not read back");
        const DRW_PointCloudDef* actualClassicDefinition = nullptr;
        const DRW_PointCloudDef* actualClassicReactor = nullptr;
        for (const DRW_PointCloudDef& object :
             classicGraphReadback.pointCloudDefinitions) {
            if (object.m_kind == DRW_PointCloudDef::Definition)
                actualClassicDefinition = &object;
            else if (object.m_kind == DRW_PointCloudDef::Reactor)
                actualClassicReactor = &object;
        }
        const auto* actualClassicCloud = dynamic_cast<const DRW_PointCloud*>(
            classicGraphReadback.mBlock->ent.front());
        const std::size_t classicRootLinks = static_cast<std::size_t>(
            std::count_if(
                classicGraphReadback.namedObjectDictionary.m_entries.begin(),
                classicGraphReadback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "LOCAL_CLASSIC_POINTCLOUD_ROOT"
                        && entry.m_handle == 0xB600u;
                }));
        const std::size_t classicDictionaryLinks = static_cast<std::size_t>(
            std::count_if(
                classicGraphReadback.dictionaries.begin(),
                classicGraphReadback.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xB600u
                        && dictionary.parentHandle == 0xCu
                        && dictionary.m_entries.size() == 1u
                        && dictionary.m_entries.front().m_name
                            == "LOCAL_CLASSIC_POINTCLOUD_DEF"
                        && dictionary.m_entries.front().m_handle == 0xB601u;
                }));
        const auto classicClassCount = [&classicGraphReadback](
                const char* recordName, const char* className) {
            return std::count_if(
                classicGraphReadback.dxfClasses.begin(),
                classicGraphReadback.dxfClasses.end(),
                [recordName, className](const DRW_Class& value) {
                    return value.recName == recordName
                        && value.className == className
                        && value.instanceCount == 1;
                });
        };
        if (actualClassicDefinition == nullptr
            || actualClassicReactor == nullptr || actualClassicCloud == nullptr
            || classicRootLinks != 1u || classicDictionaryLinks != 1u
            || classicClassCount("POINTCLOUDDEFINITION",
                                 "AcDbPointCloudDef") != 1
            || classicClassCount("POINTCLOUDDEFREACTOR",
                                 "AcDbPointCloudDefReactor") != 1
            || actualClassicDefinition->handle != 0xB601u
            || actualClassicDefinition->parentHandle != 0xB600u
            || actualClassicDefinition->m_sourceFilename
                != "local-classic-cloud.rcs"
            || actualClassicDefinition->m_pointCount != 21u
            || actualClassicDefinition->reactorHandles
                != std::vector<std::uint32_t>{0xB603u}
            || actualClassicReactor->handle != 0xB603u
            || actualClassicReactor->parentHandle != actualClassicCloud->handle
            || actualClassicCloud->handle == 0u
            || actualClassicCloud->definitionHandle
                != actualClassicDefinition->handle
            || actualClassicCloud->reactorHandle
                != actualClassicReactor->handle) {
            std::cerr << "classic point-cloud readback handles: rootLinks="
                      << classicRootLinks << " dictionaryLinks="
                      << classicDictionaryLinks << " definition="
                      << (actualClassicDefinition
                              ? actualClassicDefinition->handle : 0u)
                      << "/owner="
                      << (actualClassicDefinition
                              ? actualClassicDefinition->parentHandle : 0u)
                      << "/reactors="
                      << (actualClassicDefinition
                              ? actualClassicDefinition->reactorHandles.size()
                              : 0u)
                      << " reactor="
                      << (actualClassicReactor
                              ? actualClassicReactor->handle : 0u)
                      << "/owner="
                      << (actualClassicReactor
                              ? actualClassicReactor->parentHandle : 0u)
                      << " entity="
                      << (actualClassicCloud ? actualClassicCloud->handle : 0u)
                      << "/definition="
                      << (actualClassicCloud
                              ? actualClassicCloud->definitionHandle : 0u)
                      << "/reactor="
                      << (actualClassicCloud
                              ? actualClassicCloud->reactorHandle : 0u) << '\n';
            return fail("classic point-cloud output handles, fields, or reciprocal ownership changed on readback");
        }

        {
            const auto importedClassicPath =
                std::filesystem::temp_directory_path() /
                ("libdxfrw-imported-classic-cloud-graph-" +
                 std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch()
                                    .count()) +
                 (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct ImportedClassicCleanup {
                std::filesystem::path path;
                ~ImportedClassicCleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            } importedClassicCleanup{importedClassicPath};
            if (classicGraphReadback.sourceFormat != dx_source_format::DXF ||
                classicGraphReadback.sourceVersion != DRW::AC1027 ||
                importedClassicPath == classicGraphPath)
                return fail("classic graph source did not retain its exact DXF "
                            "revision");
            const std::string importedClassicSentinel =
                "IMPORTED_CLASSIC_POINTCLOUD_DESTINATION\n";
            {
                std::ofstream existing(importedClassicPath, std::ios::binary);
                existing << importedClassicSentinel;
                if (!existing)
                    return fail(
                        "could not create imported classic graph destination "
                        "sentinel");
            }
            dx_iface importedClassicWriter;
            if (importedClassicWriter.fileExport(
                    importedClassicPath.string(), DRW::AC1032, binary,
                    &classicGraphReadback, false, true))
                return fail(
                    "cross-revision imported classic point-cloud graph was "
                    "emitted");
            {
                std::ifstream previous(importedClassicPath, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != importedClassicSentinel)
                    return fail(
                        "cross-revision classic graph refusal changed the "
                        "destination");
            }
            auto *mutableClassicCloud = dynamic_cast<DRW_PointCloud *>(
                classicGraphReadback.mBlock->ent.front());
            if (mutableClassicCloud == nullptr)
                return fail(
                    "imported classic POINTCLOUD callback is not mutable "
                    "typed data");
            const std::uint32_t sourceDefinitionHandle =
                mutableClassicCloud->definitionHandle;
            mutableClassicCloud->definitionHandle =
                actualClassicReactor->handle;
            if (importedClassicWriter.fileExport(
                    importedClassicPath.string(), DRW::AC1027, binary,
                    &classicGraphReadback, false, true) ||
                !classicGraphReadback.pointCloudSourceBindingAttempted ||
                classicGraphReadback.pointCloudSourceBindingComplete ||
                classicGraphReadback.pointCloudSourceFieldProfileComplete ||
                classicGraphReadback.pointCloudSourceBoundEntities != 0u)
                return fail(
                    "changed classic definition reference passed physical "
                    "source binding");
            {
                std::ifstream previous(importedClassicPath, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != importedClassicSentinel)
                    return fail(
                        "changed classic definition reference changed the "
                        "destination");
            }
            const std::uint32_t sourceReactorHandle =
                mutableClassicCloud->reactorHandle;
            mutableClassicCloud->reactorHandle =
                actualClassicDefinition->handle;
            if (importedClassicWriter.fileExport(
                    importedClassicPath.string(), DRW::AC1027, binary,
                    &classicGraphReadback, false, true))
                return fail("changed classic reactor reference passed physical "
                            "source binding");
            {
                std::ifstream previous(importedClassicPath, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != importedClassicSentinel)
                    return fail("changed classic reactor reference changed the "
                                "destination");
            }
            mutableClassicCloud->reactorHandle = sourceReactorHandle;
            auto rootEntry = std::find_if(
                classicGraphReadback.namedObjectDictionary.m_entries.begin(),
                classicGraphReadback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry &entry) {
                    return entry.m_name == "LOCAL_CLASSIC_POINTCLOUD_ROOT";
                });
            if (rootEntry ==
                classicGraphReadback.namedObjectDictionary.m_entries.end())
                return fail(
                    "imported classic source root key is unavailable for "
                    "mutation control");
            const std::string sourceRootKey = rootEntry->m_name;
            rootEntry->m_name = "MUTATED_CLASSIC_POINTCLOUD_ROOT";
            if (importedClassicWriter.fileExport(
                    importedClassicPath.string(), DRW::AC1027, binary,
                    &classicGraphReadback, false, true))
                return fail("changed classic source root key passed physical "
                            "source binding");
            {
                std::ifstream previous(importedClassicPath, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != importedClassicSentinel)
                    return fail("changed classic source root key changed the "
                                "destination");
            }
            rootEntry->m_name = sourceRootKey;
            auto sourceDefinitionDictionary = std::find_if(
                classicGraphReadback.dictionaries.begin(),
                classicGraphReadback.dictionaries.end(),
                [actualClassicDefinition](const DRW_Dictionary &dictionary) {
                    return dictionary.handle ==
                           actualClassicDefinition->parentHandle;
                });
            if (sourceDefinitionDictionary ==
                    classicGraphReadback.dictionaries.end() ||
                sourceDefinitionDictionary->m_entries.size() != 1u)
                return fail("imported classic source definition dictionary is "
                            "unavailable for mutation control");
            const std::string sourceDefinitionEntryName =
                sourceDefinitionDictionary->m_entries.front().m_name;
            sourceDefinitionDictionary->m_entries.front().m_name =
                "MUTATED_CLASSIC_POINTCLOUD_DEFINITION";
            if (importedClassicWriter.fileExport(
                    importedClassicPath.string(), DRW::AC1027, binary,
                    &classicGraphReadback, false, true))
                return fail(
                    "changed classic source definition dictionary passed "
                    "physical source binding");
            {
                std::ifstream previous(importedClassicPath, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != importedClassicSentinel)
                    return fail("changed classic source definition dictionary "
                                "changed the destination");
            }
            sourceDefinitionDictionary->m_entries.front().m_name =
                sourceDefinitionEntryName;
            mutableClassicCloud->definitionHandle = sourceDefinitionHandle;
            if (!importedClassicWriter.fileExport(
                    importedClassicPath.string(), DRW::AC1027, binary,
                    &classicGraphReadback, false, true) ||
                !classicGraphReadback.pointCloudSourceBindingAttempted ||
                !classicGraphReadback.pointCloudSourceBindingComplete ||
                !classicGraphReadback.pointCloudSourceFieldProfileComplete ||
                classicGraphReadback.pointCloudSourceBoundEntities != 1u)
                return fail(
                    "corrected imported classic point-cloud graph retry "
                    "failed source binding");
            dx_data importedClassicRoundTrip;
            dx_iface importedClassicReader;
            if (!importedClassicReader.fileImport(importedClassicPath.string(),
                                                  &importedClassicRoundTrip,
                                                  false) ||
                importedClassicRoundTrip.sourceVersion != DRW::AC1027 ||
                importedClassicRoundTrip.pointCloudDefinitions.size() != 2u ||
                !importedClassicRoundTrip.hasNamedObjectDictionary ||
                importedClassicRoundTrip.mBlock == nullptr ||
                importedClassicRoundTrip.mBlock->ent.size() != 1u)
                return fail("imported classic point-cloud output failed fresh "
                            "typed readback");
            const DRW_PointCloudDef *importedDefinition = nullptr;
            const DRW_PointCloudDef *importedReactor = nullptr;
            for (const DRW_PointCloudDef &object :
                 importedClassicRoundTrip.pointCloudDefinitions) {
                if (object.m_kind == DRW_PointCloudDef::Definition)
                    importedDefinition = &object;
                else if (object.m_kind == DRW_PointCloudDef::Reactor)
                    importedReactor = &object;
            }
            const auto *importedCloud = dynamic_cast<const DRW_PointCloud *>(
                importedClassicRoundTrip.mBlock->ent.front());
            const DRW_Dictionary *importedDefinitionDictionary = nullptr;
            for (const DRW_Dictionary &dictionary :
                 importedClassicRoundTrip.dictionaries) {
                if (importedDefinition != nullptr &&
                    dictionary.handle == importedDefinition->parentHandle)
                    importedDefinitionDictionary = &dictionary;
            }
            const auto importedRoot = std::count_if(
                importedClassicRoundTrip.namedObjectDictionary.m_entries
                    .begin(),
                importedClassicRoundTrip.namedObjectDictionary.m_entries.end(),
                [importedDefinitionDictionary](
                    const DRW_Dictionary::Entry &entry) {
                    return entry.m_name == "LOCAL_CLASSIC_POINTCLOUD_ROOT" &&
                           importedDefinitionDictionary != nullptr &&
                           entry.m_handle ==
                               importedDefinitionDictionary->handle;
                });
            if (importedDefinition == nullptr || importedReactor == nullptr ||
                importedCloud == nullptr || importedRoot != 1 ||
                importedDefinitionDictionary == nullptr ||
                importedDefinitionDictionary->parentHandle !=
                    importedClassicRoundTrip.namedObjectDictionary.handle ||
                importedDefinitionDictionary->m_entries.size() != 1u ||
                importedDefinitionDictionary->m_entries.front().m_name !=
                    "LOCAL_CLASSIC_POINTCLOUD_DEF" ||
                importedDefinitionDictionary->m_entries.front().m_handle !=
                    importedDefinition->handle ||
                importedDefinition->m_sourceFilename !=
                    "local-classic-cloud.rcs" ||
                importedDefinition->m_pointCount != 21u ||
                importedDefinition->reactorHandles !=
                    std::vector<std::uint32_t>{importedReactor->handle} ||
                importedReactor->parentHandle != importedCloud->handle ||
                importedCloud->definitionHandle != importedDefinition->handle ||
                importedCloud->reactorHandle != importedReactor->handle)
                return fail("imported classic graph lost its source root key, "
                            "fields, or reciprocal handles");

            const auto ac1032SourcePath =
                std::filesystem::temp_directory_path() /
                ("libdxfrw-classic-cloud-ac1032-source-" +
                 std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch()
                                    .count()) +
                 (binary ? "-binary.dxf" : "-ascii.dxf"));
            const auto ac1032OutputPath =
                std::filesystem::temp_directory_path() /
                ("libdxfrw-classic-cloud-ac1032-output-" +
                 std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch()
                                    .count()) +
                 (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct Ac1032ClassicCleanup {
                std::filesystem::path source;
                std::filesystem::path output;
                ~Ac1032ClassicCleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(source, ignored);
                    std::filesystem::remove(output, ignored);
                }
            } ac1032ClassicCleanup{ac1032SourcePath, ac1032OutputPath};
            dx_data ac1032AuthoredData;
            ac1032AuthoredData.hasNamedObjectDictionary = true;
            ac1032AuthoredData.namedObjectDictionary.handle =
                classicGraphReadback.namedObjectDictionary.handle;
            ac1032AuthoredData.namedObjectDictionary.hardOwner =
                classicGraphReadback.namedObjectDictionary.hardOwner;
            for (const auto& entry : classicGraphReadback.namedObjectDictionary.m_entries)
                if (entry.m_name == "LOCAL_CLASSIC_POINTCLOUD_ROOT")
                    ac1032AuthoredData.namedObjectDictionary.m_entries.push_back(entry);
            for (const auto& dictionary : classicGraphReadback.dictionaries)
                if (dictionary.handle == 0xB600u)
                    ac1032AuthoredData.dictionaries.push_back(dictionary);
            dx_iface ac1032Author;
            ac1032Author.cData = &ac1032AuthoredData;
            ac1032Author.currentBlock = ac1032AuthoredData.mBlock;
            for (const DRW_PointCloudDef &object :
                 classicGraphReadback.pointCloudDefinitions)
                ac1032Author.addPointCloudDef(object);
            DRW_PointCloud ac1032AuthoredCloud(*actualClassicCloud);
            ac1032AuthoredCloud.parentHandle = 0u;
            ac1032Author.addPointCloud(&ac1032AuthoredCloud);
            if (ac1032AuthoredData.pointCloudObjectCaptureFailed ||
                ac1032AuthoredData.typedEntityCaptureFailed ||
                !ac1032Author.fileExport(ac1032SourcePath.string(), DRW::AC1032,
                                         binary, &ac1032AuthoredData, false,
                                         true))
                return fail("could not author the AC1032 classic graph source");
            dx_data ac1032Imported;
            dx_iface ac1032Reader;
            if (!ac1032Reader.fileImport(ac1032SourcePath.string(),
                                         &ac1032Imported, false) ||
                ac1032Imported.sourceVersion != DRW::AC1032 ||
                ac1032Imported.pointCloudDefinitions.size() != 2u)
                return fail("AC1032 classic graph source did not import");
            dx_iface ac1032StrictWriter;
            if (!ac1032StrictWriter.fileExport(ac1032OutputPath.string(),
                                               DRW::AC1032, binary,
                                               &ac1032Imported, false, true))
                return fail(
                    "same-revision imported AC1032 classic graph was refused");
            dx_data ac1032Readback;
            dx_iface ac1032OutputReader;
            if (!ac1032OutputReader.fileImport(ac1032OutputPath.string(),
                                               &ac1032Readback, false) ||
                ac1032Readback.sourceVersion != DRW::AC1032 ||
                ac1032Readback.pointCloudDefinitions.size() != 2u ||
                ac1032Readback.mBlock == nullptr ||
                ac1032Readback.mBlock->ent.size() != 1u)
                return fail(
                    "imported AC1032 classic graph failed fresh readback");
            const DRW_PointCloudDef *ac1032Definition = nullptr;
            const DRW_PointCloudDef *ac1032Reactor = nullptr;
            for (const DRW_PointCloudDef &object :
                 ac1032Readback.pointCloudDefinitions) {
                if (object.m_kind == DRW_PointCloudDef::Definition)
                    ac1032Definition = &object;
                else if (object.m_kind == DRW_PointCloudDef::Reactor)
                    ac1032Reactor = &object;
            }
            const auto *ac1032Cloud = dynamic_cast<const DRW_PointCloud *>(
                ac1032Readback.mBlock->ent.front());
            const DRW_Dictionary *ac1032DefinitionDictionary = nullptr;
            for (const DRW_Dictionary &dictionary :
                 ac1032Readback.dictionaries) {
                if (ac1032Definition != nullptr &&
                    dictionary.handle == ac1032Definition->parentHandle)
                    ac1032DefinitionDictionary = &dictionary;
            }
            const auto ac1032RootLinks = std::count_if(
                ac1032Readback.namedObjectDictionary.m_entries.begin(),
                ac1032Readback.namedObjectDictionary.m_entries.end(),
                [ac1032DefinitionDictionary](
                    const DRW_Dictionary::Entry &entry) {
                    return entry.m_name == "LOCAL_CLASSIC_POINTCLOUD_ROOT" &&
                           ac1032DefinitionDictionary != nullptr &&
                           entry.m_handle == ac1032DefinitionDictionary->handle;
                });
            if (ac1032Definition == nullptr || ac1032Reactor == nullptr ||
                ac1032Cloud == nullptr || ac1032RootLinks != 1 ||
                ac1032DefinitionDictionary == nullptr ||
                ac1032DefinitionDictionary->parentHandle !=
                    ac1032Readback.namedObjectDictionary.handle ||
                ac1032DefinitionDictionary->m_entries.size() != 1u ||
                ac1032DefinitionDictionary->m_entries.front().m_name !=
                    "LOCAL_CLASSIC_POINTCLOUD_DEF" ||
                ac1032DefinitionDictionary->m_entries.front().m_handle !=
                    ac1032Definition->handle ||
                ac1032Definition->m_sourceFilename !=
                    "local-classic-cloud.rcs" ||
                ac1032Definition->reactorHandles !=
                    std::vector<std::uint32_t>{ac1032Reactor->handle} ||
                ac1032Reactor->parentHandle != ac1032Cloud->handle ||
                ac1032Cloud->definitionHandle != ac1032Definition->handle ||
                ac1032Cloud->reactorHandle != ac1032Reactor->handle)
                return fail("imported AC1032 classic graph lost its root key "
                            "or reciprocal references");
        }

        if (!binary) {
            const auto duplicateDefinitionSourcePath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-cloud-duplicate-class-version-source-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            const auto duplicateDefinitionOutputPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-cloud-duplicate-class-version-output-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            struct DuplicateDefinitionCleanup {
                std::filesystem::path source;
                std::filesystem::path output;
                ~DuplicateDefinitionCleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(source, ignored);
                    std::filesystem::remove(output, ignored);
                }
            } duplicateDefinitionCleanup{duplicateDefinitionSourcePath,
                                         duplicateDefinitionOutputPath};
            if (std::filesystem::exists(duplicateDefinitionSourcePath)
                || std::filesystem::exists(duplicateDefinitionOutputPath))
                return fail("duplicate-definition POINTCLOUD paths unexpectedly exist");
            std::ifstream authoredGraph(graphPath, std::ios::binary);
            if (!authoredGraph)
                return fail("could not open generated point-cloud graph for field mutation");
            std::string duplicateDefinitionBytes{
                std::istreambuf_iterator<char>(authoredGraph), {}};
            if (authoredGraph.bad())
                return fail("could not read generated point-cloud graph for field mutation");
            const std::string lfMarker = "AcDbPointCloudDefEx\n";
            const std::string crlfMarker = "AcDbPointCloudDefEx\r\n";
            const std::string lineEnding =
                duplicateDefinitionBytes.find(crlfMarker)
                        == std::string::npos
                    ? "\n" : "\r\n";
            const std::string& marker = lineEnding == "\n"
                ? lfMarker : crlfMarker;
            const std::size_t markerOffset =
                duplicateDefinitionBytes.rfind(marker);
            if (markerOffset == std::string::npos)
                return fail("generated point-cloud graph lacked its DefinitionEx class-version field");
            duplicateDefinitionBytes.insert(
                markerOffset + marker.size(),
                "90" + lineEnding + "7" + lineEnding);
            {
                std::ofstream duplicateSource(duplicateDefinitionSourcePath,
                                              std::ios::binary);
                duplicateSource.write(
                    duplicateDefinitionBytes.data(),
                    static_cast<std::streamsize>(
                        duplicateDefinitionBytes.size()));
                if (!duplicateSource)
                    return fail("could not write duplicate-definition source");
            }
            dx_data duplicateDefinitionData;
            dx_iface duplicateDefinitionReader;
            if (!duplicateDefinitionReader.fileImport(
                    duplicateDefinitionSourcePath.string(),
                    &duplicateDefinitionData, false)
                || duplicateDefinitionData.sourceVersion != DRW::AC1027
                || duplicateDefinitionData.pointCloudDefinitions.size() != 2u)
                return fail("duplicate-definition source did not import for strict graph refusal");
            const std::string duplicateDefinitionSentinel =
                "DUPLICATE_POINTCLOUD_DEFINITION_DESTINATION\n";
            {
                std::ofstream existing(duplicateDefinitionOutputPath,
                                       std::ios::binary);
                existing << duplicateDefinitionSentinel;
                if (!existing)
                    return fail("could not create duplicate-definition output sentinel");
            }
            dx_iface duplicateDefinitionWriter;
            if (duplicateDefinitionWriter.fileExport(
                    duplicateDefinitionOutputPath.string(), DRW::AC1027,
                    false, &duplicateDefinitionData, false, true))
                return fail("duplicate physical DefinitionEx class-version field passed strict graph output");
            std::ifstream duplicatePrevious(duplicateDefinitionOutputPath,
                                            std::ios::binary);
            const std::string duplicatePreviousBytes{
                std::istreambuf_iterator<char>(duplicatePrevious), {}};
            if (duplicatePreviousBytes != duplicateDefinitionSentinel)
                return fail("duplicate DefinitionEx field changed the destination");
        }

    return true;
}

bool pointCloudAndNavisworksAdapterTransport() {
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;

        DRW_PointCloud cloud;
        cloud.classVersion = 2u;
        cloud.origin = DRW_Coord{1.0, 2.0, 3.0};
        cloud.savedFilename = "local-point-cloud.rcs";
        cloud.sourceFileCount = 1;
        cloud.sourceFiles.emplace_back("local-point-cloud.rcs");
        cloud.extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
        cloud.extentsMax = DRW_Coord{4.0, 5.0, 6.0};
        cloud.pointCount = 7u;
        cloud.ucsName = "LOCAL_UCS";
        cloud.ucsOrigin = DRW_Coord{0.5, 1.5, 2.5};
        adapter.addPointCloud(&cloud);

        DRW_PointCloudEx cloudEx;
        cloudEx.classVersion = 3u;
        cloudEx.extentsMin = DRW_Coord{-10.0, -20.0, -30.0};
        cloudEx.extentsMax = DRW_Coord{40.0, 50.0, 60.0};
        cloudEx.ucsOrigin = DRW_Coord{2.0, 3.0, 4.0};
        cloudEx.isLocked = true;
        cloudEx.name = "LOCAL_POINTCLOUDEX";
        cloudEx.stylizationType = 1;
        cloudEx.intensityColorScheme = "LOCAL_INTENSITY";
        cloudEx.currentColorScheme = "LOCAL_CURRENT";
        cloudEx.classificationColorScheme = "LOCAL_CLASSIFICATION";
        cloudEx.elevationMin = -2.0;
        cloudEx.elevationMax = 8.0;
        cloudEx.intensityMin = 3.0;
        cloudEx.intensityMax = 9.0;
        cloudEx.intensityOutOfRangeBehavior = 2;
        cloudEx.elevationOutOfRangeBehavior = 3;
        cloudEx.croppingCount = 1;
        DRW_PointCloudExCropping cropping;
        cropping.type = 2;
        cropping.isInside = true;
        cropping.cropPlane = DRW_Coord{0.0, 0.0, 1.0};
        cropping.cropXDirection = DRW_Coord{1.0, 0.0, 0.0};
        cropping.cropYDirection = DRW_Coord{0.0, 1.0, 0.0};
        cropping.pointCount = 3;
        cropping.points = {DRW_Coord{0.0, 0.0, 0.0},
                           DRW_Coord{2.0, 0.0, 0.0},
                           DRW_Coord{0.0, 2.0, 0.0}};
        cloudEx.croppings.push_back(cropping);
        adapter.addPointCloudEx(&cloudEx);

        DRW_NavisworksModel model;
        model.flags = 5u;
        model.transform[3] = 2.0;
        model.transform[7] = 3.0;
        model.transform[11] = 4.0;
        model.unitFactor = 2.5;
        adapter.addNavisworksModel(&model);

        if (data.mBlock == nullptr || data.mBlock->ent.size() != 3u
            || data.typedEntityCaptureFailed)
            return fail("point-cloud/NAVISWORKS callbacks were not retained");
        auto* retainedCloud = dynamic_cast<DRW_PointCloud*>(
            data.mBlock->ent.front());
        auto* retainedCloudEx = dynamic_cast<DRW_PointCloudEx*>(
            *std::next(data.mBlock->ent.begin()));
        auto* retainedModel = dynamic_cast<DRW_NavisworksModel*>(
            *std::next(data.mBlock->ent.begin(), 2));
        if (retainedCloud == nullptr || retainedCloudEx == nullptr
            || retainedModel == nullptr)
            return fail("typed point-cloud callback snapshots have wrong runtime types");

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-cloud-adapter-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("point-cloud adapter output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel = "POINTCLOUD_ADAPTER_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create point-cloud destination sentinel");
        }
        dx_data objectData;
        dx_iface objectAdapter;
        objectAdapter.cData = &objectData;
        DRW_PointCloudDef pointCloudDefinition;
        pointCloudDefinition.m_kind = DRW_PointCloudDef::DefinitionEx;
        pointCloudDefinition.m_classVersion = 7;
        pointCloudDefinition.name = "LOCAL_POINTCLOUD_DEF";
        pointCloudDefinition.m_sourceFilename = "local-point-cloud.rcs";
        pointCloudDefinition.reactorHandles.push_back(0xA601u);
        objectAdapter.addPointCloudDef(pointCloudDefinition);

        DRW_NavisworksModelDef navisworksDefinition;
        navisworksDefinition.m_flags = 5;
        navisworksDefinition.m_path = "local-model.nwd";
        navisworksDefinition.name = "LOCAL_NAVISWORKS_DEF";
        objectAdapter.addNavisworksModelDef(navisworksDefinition);

        DRW_PointCloudColorMap colorMap;
        colorMap.m_classVersion = 3;
        colorMap.m_defaultIntensityColorScheme = "INTENSITY_DEFAULT";
        DRW_PointCloudColorMapRamp colorRamp;
        colorRamp.m_classVersion = 2;
        colorRamp.m_rampCount = 2u;
        colorRamp.m_colorSchemes = {"RAMP_LOW", "RAMP_HIGH"};
        colorMap.m_colorRampCount = 1u;
        colorMap.m_colorRamps.push_back(colorRamp);
        objectAdapter.addPointCloudColorMap(colorMap);

        if (objectData.pointCloudObjectCaptureFailed
            || objectData.pointCloudObjectRetainedRecords != 3u
            || objectData.pointCloudDefinitions.size() != 1u
            || objectData.navisworksModelDefinitions.size() != 1u
            || objectData.pointCloudColorMaps.size() != 1u
            || objectData.pointCloudDefinitions.front().m_kind
                   != DRW_PointCloudDef::DefinitionEx
            || objectData.pointCloudDefinitions.front().m_sourceFilename
                   != "local-point-cloud.rcs"
            || objectData.pointCloudDefinitions.front().reactorHandles
                   != std::vector<std::uint32_t>{0xA601u}
            || objectData.navisworksModelDefinitions.front().m_path
                   != "local-model.nwd"
            || objectData.pointCloudColorMaps.front().m_colorRamps.size()
                   != 1u
            || objectData.pointCloudColorMaps.front()
                   .m_colorRamps.front().m_colorSchemes.size() != 2u
            || objectData.pointCloudObjectRetainedBytes == 0u
            || objectData.pointCloudObjectRetainedItems < 4u)
            return fail("typed point-cloud object snapshots were not retained");

        dx_data rejectedObjectData;
        dx_iface rejectedObjectAdapter;
        rejectedObjectAdapter.cData = &rejectedObjectData;
        DRW_PointCloudColorMap malformedColorMap;
        malformedColorMap.m_colorRampCount = 1u;
        rejectedObjectAdapter.addPointCloudColorMap(malformedColorMap);
        if (!rejectedObjectData.pointCloudObjectCaptureFailed
            || rejectedObjectData.pointCloudObjectRetainedRecords != 0u
            || !rejectedObjectData.pointCloudColorMaps.empty())
            return fail("invalid point-cloud object capture was not atomic");

        dx_data graphData;
        graphData.sourceFormat = dx_source_format::Unknown;
        graphData.sourceVersion = DRW::AC1032;
        graphData.hasNamedObjectDictionary = true;
        graphData.namedObjectDictionary.handle = 0xCu;
        graphData.namedObjectDictionary.hardOwner = 1;
        graphData.namedObjectDictionary.m_entries.push_back(
            {"ACAD_POINTCLOUD_EX_DICT", 0xA600u,
             DRW_Dictionary::Entry::DxfHandleCode::SoftOwner});
        DRW_Dictionary pointCloudDictionary;
        pointCloudDictionary.handle = 0xA600u;
        pointCloudDictionary.parentHandle = 0xCu;
        pointCloudDictionary.hardOwner = 1;
        pointCloudDictionary.m_entries.push_back(
            {"LOCAL_POINTCLOUD_DEF", 0xA601u,
             DRW_Dictionary::Entry::DxfHandleCode::HardOwner});
        graphData.dictionaries.push_back(pointCloudDictionary);
        dx_iface graphAdapter;
        graphAdapter.cData = &graphData;
        graphAdapter.currentBlock = graphData.mBlock;
        DRW_PointCloudDef graphDefinition;
        graphDefinition.m_kind = DRW_PointCloudDef::DefinitionEx;
        graphDefinition.handle = 0xA601u;
        graphDefinition.parentHandle = 0xA600u;
        graphDefinition.m_classVersion = 7;
        graphDefinition.m_sourceFilename = "local-point-cloud.rcs";
        graphDefinition.m_pointCount = 17u;
        graphDefinition.m_extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
        graphDefinition.m_extentsMax = DRW_Coord{4.0, 5.0, 6.0};
        graphDefinition.reactorHandles.push_back(0xA603u);
        graphDefinition.setDwgCommonObjectState(1, 0u, false);
        graphAdapter.addPointCloudDef(graphDefinition);
        DRW_PointCloudDef graphReactor;
        graphReactor.m_kind = DRW_PointCloudDef::ReactorEx;
        graphReactor.handle = 0xA603u;
        graphReactor.parentHandle = 0xA602u;
        graphReactor.m_classVersion = 7;
        graphAdapter.addPointCloudDef(graphReactor);
        DRW_PointCloudEx graphCloud;
        graphCloud.handle = 0xA602u;
        graphCloud.classVersion = 3u;
        graphCloud.definitionHandle = 0xA601u;
        graphCloud.reactorHandle = 0xA603u;
        graphCloud.name = "LOCAL_POINTCLOUDEX";
        graphAdapter.addPointCloudEx(&graphCloud);
        if (graphData.typedEntityCaptureFailed
            || graphData.pointCloudObjectCaptureFailed
            || graphData.pointCloudObjectRetainedRecords != 2u
            || graphData.pointCloudDefinitions.size() != 2u
            || graphData.mBlock == nullptr
            || graphData.mBlock->ent.size() != 1u)
            return fail("authored DefinitionEx/ReactorEx graph was not retained");

        const auto graphPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-cloud-graph-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(graphPath))
            return fail("point-cloud graph output path unexpectedly exists");
        struct GraphCleanup {
            std::filesystem::path path;
            ~GraphCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } graphCleanup{graphPath};
        const std::string graphSentinel = "POINTCLOUD_GRAPH_DESTINATION\n";
        {
            std::ofstream existing(graphPath, std::ios::binary);
            existing << graphSentinel;
            if (!existing)
                return fail("could not create point-cloud graph sentinel");
        }
        graphReactor.parentHandle = 0xA604u;
        graphData.pointCloudDefinitions.back().parentHandle = 0xA604u;
        if (graphAdapter.fileExport(graphPath.string(), DRW::AC1027, binary,
                                    &graphData, false, true))
            return fail("nonreciprocal point-cloud reactor owner was emitted");
        {
            std::ifstream previous(graphPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != graphSentinel)
                return fail("invalid point-cloud graph changed the destination");
        }
        graphReactor.parentHandle = 0xA602u;
        graphData.pointCloudDefinitions.back().parentHandle = 0xA602u;
        if (!graphAdapter.fileExport(graphPath.string(), DRW::AC1027, binary,
                                     &graphData, false, true))
            return fail("corrected point-cloud graph retry failed");
        dx_data graphReadback;
        dx_iface graphReader;
        if (!graphReader.fileImport(graphPath.string(), &graphReadback, false)
            || graphReadback.pointCloudDefinitions.size() != 2u
            || !graphReadback.hasNamedObjectDictionary
            || graphReadback.namedObjectDictionary.m_entries.size() < 2u
            || graphReadback.mBlock == nullptr
            || graphReadback.mBlock->ent.size() != 1u)
            return fail("point-cloud definition/reactor graph did not read back");
        const DRW_PointCloudDef* actualDefinition = nullptr;
        const DRW_PointCloudDef* actualReactor = nullptr;
        for (const DRW_PointCloudDef& object :
             graphReadback.pointCloudDefinitions) {
            if (object.m_kind == DRW_PointCloudDef::DefinitionEx)
                actualDefinition = &object;
            else if (object.m_kind == DRW_PointCloudDef::ReactorEx)
                actualReactor = &object;
        }
        auto* actualGraphCloud = dynamic_cast<DRW_PointCloudEx*>(
            graphReadback.mBlock->ent.front());
        const std::size_t rootDefinitionDictionaryLinks =
            static_cast<std::size_t>(std::count_if(
                graphReadback.namedObjectDictionary.m_entries.begin(),
                graphReadback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_POINTCLOUD_EX_DICT"
                        && entry.m_handle == 0xA600u;
                }));
        const std::size_t definitionDictionaryEntries =
            static_cast<std::size_t>(std::count_if(
                graphReadback.dictionaries.begin(),
                graphReadback.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xA600u
                        && dictionary.parentHandle == 0xCu
                        && dictionary.m_entries.size() == 1u
                        && dictionary.m_entries.front().m_name
                            == "LOCAL_POINTCLOUD_DEF"
                        && dictionary.m_entries.front().m_handle
                            == 0xA601u;
                }));
        const auto classCount = [&graphReadback](const char* recordName,
                                                  const char* className) {
            return std::count_if(
                graphReadback.dxfClasses.begin(),
                graphReadback.dxfClasses.end(),
                [recordName, className](const DRW_Class& value) {
                    return value.recName == recordName
                        && value.className == className
                        && value.instanceCount == 1;
                });
        };
        if (actualDefinition == nullptr || actualReactor == nullptr
            || actualGraphCloud == nullptr
            || rootDefinitionDictionaryLinks != 1u
            || definitionDictionaryEntries != 1u
            || classCount("POINTCLOUDDEFINITIONEX",
                          "AcDbPointCloudDefEx") != 1
            || classCount("POINTCLOUDDEFREACTOREX",
                          "AcDbPointCloudDefReactorEx") != 1
            || actualDefinition->handle != 0xA601u
            || actualDefinition->parentHandle != 0xA600u
            || actualDefinition->m_sourceFilename != "local-point-cloud.rcs"
            || actualDefinition->m_pointCount != 17u
            || actualDefinition->reactorHandles
                != std::vector<std::uint32_t>{0xA603u}
            || actualReactor->handle != 0xA603u
            || actualReactor->parentHandle != actualGraphCloud->handle
            || actualGraphCloud->handle == 0u
            || actualGraphCloud->definitionHandle != 0xA601u
            || actualGraphCloud->reactorHandle != 0xA603u) {
            std::cerr << "point-cloud readback handles: definition="
                      << (actualDefinition ? actualDefinition->handle : 0u)
                      << "/owner="
                      << (actualDefinition ? actualDefinition->parentHandle : 0u)
                      << "/reactors="
                      << (actualDefinition
                              ? actualDefinition->reactorHandles.size() : 0u)
                      << " reactor="
                      << (actualReactor ? actualReactor->handle : 0u)
                      << "/owner="
                      << (actualReactor ? actualReactor->parentHandle : 0u)
                      << " entity="
                      << (actualGraphCloud ? actualGraphCloud->handle : 0u)
                      << "/definition="
                      << (actualGraphCloud
                              ? actualGraphCloud->definitionHandle : 0u)
                      << "/reactor="
                      << (actualGraphCloud
                              ? actualGraphCloud->reactorHandle : 0u) << '\n';
            return fail("point-cloud output handles or reciprocal ownership changed on readback");
        }

        if (!classicPointCloudGraphOutputControls(binary, graphPath))
            return false;

        const auto importedAttemptPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-imported-pointcloud-binding-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct ImportedAttemptCleanup {
            std::filesystem::path path;
            ~ImportedAttemptCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } importedAttemptCleanup{importedAttemptPath};
        const std::string importedSentinel =
            "IMPORTED_POINTCLOUD_BINDING_DESTINATION\n";
        {
            std::ofstream existing(importedAttemptPath, std::ios::binary);
            existing << importedSentinel;
            if (!existing)
                return fail("could not create imported point-cloud destination sentinel");
        }
        dx_iface importedWriter;
        const std::uint32_t actualDefinitionHandle =
            actualGraphCloud->definitionHandle;
        actualGraphCloud->definitionHandle = actualReactor->handle;
        if (importedWriter.fileExport(importedAttemptPath.string(),
                                      DRW::AC1027, binary, &graphReadback,
                                      false, true)
            || !graphReadback.pointCloudExSourceBindingAttempted
            || graphReadback.pointCloudExSourceBindingComplete
            || graphReadback.pointCloudExSourceFieldProfileComplete
            || graphReadback.pointCloudExSourceBoundEntities != 0u)
            return fail("mismatched POINTCLOUDEX definition reference passed physical field-profile binding");
        {
            std::ifstream previous(importedAttemptPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != importedSentinel)
                return fail("mismatched point-cloud reference changed the destination");
        }
        actualGraphCloud->definitionHandle = actualDefinitionHandle;
        const std::uint32_t actualClassVersion =
            actualGraphCloud->classVersion;
        ++actualGraphCloud->classVersion;
        if (importedWriter.fileExport(importedAttemptPath.string(),
                                      DRW::AC1027, binary, &graphReadback,
                                      false, true)
            || graphReadback.pointCloudExSourceBindingComplete
            || graphReadback.pointCloudExSourceFieldProfileComplete
            || graphReadback.pointCloudExSourceBoundEntities != 0u)
            return fail("mismatched POINTCLOUDEX class-version value passed physical field-profile binding");
        {
            std::ifstream previous(importedAttemptPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != importedSentinel)
                return fail("mismatched point-cloud body field changed the destination");
        }
        actualGraphCloud->classVersion = actualClassVersion;
        if (!importedWriter.fileExport(importedAttemptPath.string(),
                                       DRW::AC1027, binary, &graphReadback,
                                       false, true))
            return fail("corrected imported point-cloud graph failed strict output");
        if (!graphReadback.pointCloudExSourceBindingAttempted
            || !graphReadback.pointCloudExSourceBindingComplete
            || !graphReadback.pointCloudExSourceFieldProfileComplete
            || graphReadback.pointCloudExSourceBoundEntities != 1u)
            return fail("imported POINTCLOUDEX source record, callback and supported field profile were not fully bound");
        dx_data importedRoundTrip;
        dx_iface importedReader;
        if (!importedReader.fileImport(importedAttemptPath.string(),
                                       &importedRoundTrip, false)
            || importedRoundTrip.pointCloudDefinitions.size() != 2u
            || !importedRoundTrip.hasNamedObjectDictionary
            || importedRoundTrip.mBlock == nullptr
            || importedRoundTrip.mBlock->ent.size() != 1u)
            return fail("imported point-cloud graph output did not read back");
        const DRW_PointCloudDef* roundTripDefinition = nullptr;
        const DRW_PointCloudDef* roundTripReactor = nullptr;
        for (const DRW_PointCloudDef& object :
             importedRoundTrip.pointCloudDefinitions) {
            if (object.m_kind == DRW_PointCloudDef::DefinitionEx)
                roundTripDefinition = &object;
            else if (object.m_kind == DRW_PointCloudDef::ReactorEx)
                roundTripReactor = &object;
        }
        const auto* roundTripCloud =
            dynamic_cast<const DRW_PointCloudEx*>(
                importedRoundTrip.mBlock->ent.front());
        const DRW_Dictionary* roundTripDefinitionDictionary = nullptr;
        std::size_t rootLinks = 0u;
        if (roundTripDefinition != nullptr && roundTripReactor != nullptr) {
            for (const DRW_Dictionary::Entry& entry :
                 importedRoundTrip.namedObjectDictionary.m_entries) {
                if (entry.m_name == "ACAD_POINTCLOUD_EX_DICT") {
                    ++rootLinks;
                    if (entry.m_handle != 0u
                        && entry.m_handle != DRW::NoHandle) {
                        for (const DRW_Dictionary& dictionary :
                             importedRoundTrip.dictionaries) {
                            if (dictionary.handle == entry.m_handle
                                && dictionary.parentHandle
                                    == importedRoundTrip.namedObjectDictionary.handle)
                                roundTripDefinitionDictionary = &dictionary;
                        }
                    }
                }
            }
        }
        if (roundTripCloud == nullptr || roundTripDefinition == nullptr
            || roundTripReactor == nullptr || rootLinks != 1u
            || roundTripDefinitionDictionary == nullptr
            || roundTripDefinition->handle == 0u
            || roundTripDefinition->handle == DRW::NoHandle
            || roundTripReactor->handle == 0u
            || roundTripReactor->handle == DRW::NoHandle
            || roundTripDefinition->parentHandle
                != roundTripDefinitionDictionary->handle
            || roundTripDefinition->reactorHandles
                != std::vector<std::uint32_t>{roundTripReactor->handle}
            || roundTripReactor->parentHandle != roundTripCloud->handle
            || roundTripCloud->definitionHandle
                != roundTripDefinition->handle
            || roundTripCloud->reactorHandle != roundTripReactor->handle
            || roundTripDefinitionDictionary->m_entries.size() != 1u
            || roundTripDefinitionDictionary->m_entries.front().m_name
                != "LOCAL_POINTCLOUD_DEF"
            || roundTripDefinitionDictionary->m_entries.front().m_handle
                != roundTripDefinition->handle)
            return fail("imported DefinitionEx/ReactorEx identities or reciprocal graph edges changed on readback");

        const auto ac1032SourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-cloud-graph-ac1032-source-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const auto ac1032OutputPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-cloud-graph-ac1032-output-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Ac1032GraphCleanup {
            std::filesystem::path source;
            std::filesystem::path output;
            ~Ac1032GraphCleanup() {
                std::error_code ignored;
                std::filesystem::remove(source, ignored);
                std::filesystem::remove(output, ignored);
            }
        } ac1032GraphCleanup{ac1032SourcePath, ac1032OutputPath};
        if (std::filesystem::exists(ac1032SourcePath)
            || std::filesystem::exists(ac1032OutputPath))
            return fail("AC1032 graph output path unexpectedly exists");
        dx_iface ac1032Author;
        if (!ac1032Author.fileExport(ac1032SourcePath.string(),
                                     DRW::AC1032, binary, &graphData,
                                     false, true))
            return fail("could not author the AC1032 point-cloud graph source");
        dx_data ac1032Source;
        dx_iface ac1032SourceReader;
        if (!ac1032SourceReader.fileImport(ac1032SourcePath.string(),
                                           &ac1032Source, false)
            || ac1032Source.sourceVersion != DRW::AC1032)
            return fail("AC1032 point-cloud graph source did not import at its declared revision");
        const std::string ac1032Sentinel =
            "AC1032_POINTCLOUD_GRAPH_DESTINATION\n";
        {
            std::ofstream existing(ac1032OutputPath, std::ios::binary);
            existing << ac1032Sentinel;
            if (!existing)
                return fail("could not create AC1032 graph output sentinel");
        }
        dx_iface ac1032Writer;
        if (ac1032Writer.fileExport(ac1032OutputPath.string(),
                                    DRW::AC1027, binary, &ac1032Source,
                                    false, true))
            return fail("AC1032 imported point-cloud graph was written to AC1027");
        {
            std::ifstream previous(ac1032OutputPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != ac1032Sentinel)
                return fail("wrong-revision AC1032 graph attempt changed the destination");
        }
        if (!ac1032Writer.fileExport(ac1032OutputPath.string(),
                                     DRW::AC1032, binary, &ac1032Source,
                                     false, true)
            || !ac1032Source.pointCloudExSourceBindingComplete
            || !ac1032Source.pointCloudExSourceFieldProfileComplete
            || ac1032Source.pointCloudExSourceBoundEntities != 1u)
            return fail("corrected same-adapter AC1032 graph export did not bind its source");
        dx_data ac1032RoundTrip;
        dx_iface ac1032RoundTripReader;
        if (!ac1032RoundTripReader.fileImport(ac1032OutputPath.string(),
                                              &ac1032RoundTrip, false)
            || ac1032RoundTrip.sourceVersion != DRW::AC1032
            || ac1032RoundTrip.pointCloudDefinitions.size() != 2u
            || !ac1032RoundTrip.hasNamedObjectDictionary
            || ac1032RoundTrip.mBlock == nullptr
            || ac1032RoundTrip.mBlock->ent.size() != 1u)
            return fail("same-revision AC1032 point-cloud graph did not read back");
        const DRW_PointCloudDef* ac1032Definition = nullptr;
        const DRW_PointCloudDef* ac1032Reactor = nullptr;
        for (const DRW_PointCloudDef& object :
             ac1032RoundTrip.pointCloudDefinitions) {
            if (object.m_kind == DRW_PointCloudDef::DefinitionEx)
                ac1032Definition = &object;
            else if (object.m_kind == DRW_PointCloudDef::ReactorEx)
                ac1032Reactor = &object;
        }
        const auto* ac1032Cloud = dynamic_cast<const DRW_PointCloudEx*>(
            ac1032RoundTrip.mBlock->ent.front());
        std::uint32_t ac1032DefinitionDictionaryHandle = 0u;
        std::size_t ac1032RootLinks = 0u;
        for (const DRW_Dictionary::Entry& entry :
             ac1032RoundTrip.namedObjectDictionary.m_entries) {
            if (entry.m_name == "ACAD_POINTCLOUD_EX_DICT") {
                ++ac1032RootLinks;
                ac1032DefinitionDictionaryHandle = entry.m_handle;
            }
        }
        const auto ac1032DefinitionDictionary = std::find_if(
            ac1032RoundTrip.dictionaries.begin(),
            ac1032RoundTrip.dictionaries.end(),
            [ac1032DefinitionDictionaryHandle](
                const DRW_Dictionary& dictionary) {
                return dictionary.handle == ac1032DefinitionDictionaryHandle;
            });
        if (ac1032Definition == nullptr || ac1032Reactor == nullptr
            || ac1032Cloud == nullptr || ac1032RootLinks != 1u
            || ac1032DefinitionDictionaryHandle == 0u
            || ac1032DefinitionDictionaryHandle == DRW::NoHandle
            || ac1032DefinitionDictionary
                == ac1032RoundTrip.dictionaries.end()
            || ac1032Definition->handle == 0u
            || ac1032Definition->handle == DRW::NoHandle
            || ac1032Reactor->handle == 0u
            || ac1032Reactor->handle == DRW::NoHandle
            || ac1032Definition->m_classVersion != 7
            || ac1032Definition->m_sourceFilename
                != "local-point-cloud.rcs"
            || ac1032Definition->m_pointCount != 17u
            || ac1032Reactor->m_classVersion != 7
            || ac1032Cloud->classVersion != 3u
            || ac1032Definition->parentHandle
                != ac1032DefinitionDictionaryHandle
            || ac1032Definition->reactorHandles
                != std::vector<std::uint32_t>{ac1032Reactor->handle}
            || ac1032Reactor->parentHandle != ac1032Cloud->handle
            || ac1032Cloud->definitionHandle != ac1032Definition->handle
            || ac1032Cloud->reactorHandle != ac1032Reactor->handle
            || ac1032DefinitionDictionary->parentHandle
                != ac1032RoundTrip.namedObjectDictionary.handle
            || ac1032DefinitionDictionary->m_entries.size() != 1u
            || ac1032DefinitionDictionary->m_entries.front().m_name
                != "LOCAL_POINTCLOUD_DEF"
            || ac1032DefinitionDictionary->m_entries.front().m_handle
                != ac1032Definition->handle)
            return fail("AC1032 same-revision readback changed point-cloud graph roles or edges");

        if (objectAdapter.fileExport(path.string(), DRW::AC1027, binary,
                                     &objectData, false, true))
            return fail("unqualified point-cloud object graph was emitted");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unqualified point-cloud object graph changed the destination");
        }

        if (adapter.fileExport(path.string(), DRW::AC1024, binary,
                               &data, false, true))
            return fail("POINTCLOUDEX was emitted below its writer target floor");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unsupported point-cloud target changed the destination");
        }
        // POINTCLOUDEX requires a closed definition/reactor graph even
        // for authored data. Supply the same bounded roles as the graph
        // control below before testing individual invalid references.
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xA600u;
        data.namedObjectDictionary.hardOwner = 1;
        data.namedObjectDictionary.m_entries.push_back(
            {"ACAD_POINTCLOUD_EX_DICT", 0xA601u,
             DRW_Dictionary::Entry::DxfHandleCode::SoftOwner});
        DRW_Dictionary cloudDictionary;
        cloudDictionary.handle = 0xA601u;
        cloudDictionary.parentHandle = 0xA600u;
        cloudDictionary.hardOwner = 1;
        cloudDictionary.m_entries.push_back(
            {"LOCAL_POINTCLOUD_DEF", 0xA602u,
             DRW_Dictionary::Entry::DxfHandleCode::HardOwner});
        data.dictionaries.push_back(cloudDictionary);
        DRW_PointCloudDef definition;
        definition.m_kind = DRW_PointCloudDef::DefinitionEx;
        definition.handle = 0xA602u;
        definition.parentHandle = 0xA601u;
        definition.m_classVersion = 7;
        definition.m_sourceFilename = "local-point-cloud.rcs";
        definition.reactorHandles = {0xA604u};
        definition.setDwgCommonObjectState(1, 0u, false);
        adapter.addPointCloudDef(definition);
        DRW_PointCloudDef reactor;
        reactor.m_kind = DRW_PointCloudDef::ReactorEx;
        reactor.handle = 0xA604u;
        reactor.parentHandle = 0xA603u;
        reactor.m_classVersion = 7;
        adapter.addPointCloudDef(reactor);
        retainedCloudEx->handle = 0xA603u;
        retainedCloudEx->definitionHandle = definition.handle;
        retainedCloudEx->reactorHandle = reactor.handle;
        const auto refuseUnqualifiedReference = [&](const char* label) {
            if (adapter.fileExport(path.string(), DRW::AC1027, binary,
                                   &data, false, true))
                return fail(std::string("unqualified ") + label
                            + " reference was emitted");
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail(std::string("unqualified ") + label
                            + " reference changed the destination");
            return true;
        };
        retainedCloud->definitionHandle = 0xA501u;
        if (!refuseUnqualifiedReference("POINTCLOUD definition"))
            return false;
        retainedCloud->definitionHandle = 0u;
        retainedCloud->reactorHandle = 0xA502u;
        if (!refuseUnqualifiedReference("POINTCLOUD reactor"))
            return false;
        retainedCloud->reactorHandle = 0u;
        retainedCloudEx->definitionHandle = 0xA503u;
        if (!refuseUnqualifiedReference("POINTCLOUDEX definition"))
            return false;
        retainedCloudEx->definitionHandle = definition.handle;
        retainedCloudEx->reactorHandle = 0xA504u;
        if (!refuseUnqualifiedReference("POINTCLOUDEX reactor"))
            return false;
        retainedCloudEx->reactorHandle = reactor.handle;
        retainedModel->definitionHandle = 0xA505u;
        if (!refuseUnqualifiedReference("NAVISWORKSMODEL definition"))
            return false;
        retainedModel->definitionHandle = 0u;
        if (!adapter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false, true))
            return fail("point-cloud/NAVISWORKS corrected target retry failed");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 3u)
            return fail("point-cloud/NAVISWORKS output did not read back");
        const DRW_PointCloud* actualCloud = nullptr;
        const DRW_PointCloudEx* actualCloudEx = nullptr;
        const DRW_NavisworksModel* actualModel = nullptr;
        for (const DRW_Entity* entity : readback.mBlock->ent) {
            if (const auto* value = dynamic_cast<const DRW_PointCloud*>(entity))
                actualCloud = value;
            else if (const auto* value =
                         dynamic_cast<const DRW_PointCloudEx*>(entity))
                actualCloudEx = value;
            else if (const auto* value =
                         dynamic_cast<const DRW_NavisworksModel*>(entity))
                actualModel = value;
        }
        if (actualCloud == nullptr || actualCloud->classVersion != 2u
            || actualCloud->origin.x != 1.0
            || actualCloud->origin.z != 3.0
            || actualCloud->savedFilename != "local-point-cloud.rcs"
            || actualCloud->sourceFileCount != 1
            || actualCloud->sourceFiles.size() != 1u
            || actualCloud->pointCount != 7u
            || actualCloud->definitionHandle != 0u
            || actualCloud->reactorHandle != 0u
            || actualCloud->extentsMax.z != 6.0
            || actualCloud->ucsName != "LOCAL_UCS")
            return fail("POINTCLOUD modeled fields changed on readback");
        if (actualCloudEx == nullptr || actualCloudEx->classVersion != 3u
            || actualCloudEx->name != "LOCAL_POINTCLOUDEX"
            || !actualCloudEx->isLocked
            || actualCloudEx->stylizationType != 1
            || actualCloudEx->intensityColorScheme != "LOCAL_INTENSITY"
            || actualCloudEx->currentColorScheme != "LOCAL_CURRENT"
            || actualCloudEx->classificationColorScheme != "LOCAL_CLASSIFICATION"
            || actualCloudEx->elevationMin != -2.0
            || actualCloudEx->elevationMax != 8.0
            || actualCloudEx->intensityMin != 3.0
            || actualCloudEx->intensityMax != 9.0
            || actualCloudEx->definitionHandle == 0u
            || actualCloudEx->reactorHandle == 0u
            || actualCloudEx->croppingCount != 1
            || actualCloudEx->croppings.size() != 1u
            || actualCloudEx->croppings.front().type != 2
            || !actualCloudEx->croppings.front().isInside
            || actualCloudEx->croppings.front().pointCount != 3
            || actualCloudEx->croppings.front().points.size() != 3u
            || actualCloudEx->croppings.front().points[1].x != 2.0)
            return fail("POINTCLOUDEX modeled fields changed on readback");
        if (actualModel == nullptr || actualModel->flags != 5u
            || actualModel->definitionHandle != 0u
            || actualModel->transform[3] != 2.0
            || actualModel->transform[7] != 3.0
            || actualModel->transform[11] != 4.0
            || actualModel->unitFactor != 2.5)
            return fail("NAVISWORKSMODEL modeled fields changed on readback");

        const auto importedClassicSourcePath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-imported-classic-pointcloud-source-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const auto importedClassicOutputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-imported-classic-pointcloud-output-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct ImportedClassicCleanup {
            std::filesystem::path source;
            std::filesystem::path output;
            ~ImportedClassicCleanup() {
                std::error_code ignored;
                std::filesystem::remove(source, ignored);
                std::filesystem::remove(output, ignored);
            }
        } importedClassicCleanup{importedClassicSourcePath,
                                 importedClassicOutputPath};
        if (std::filesystem::exists(importedClassicSourcePath)
            || std::filesystem::exists(importedClassicOutputPath))
            return fail("imported classic POINTCLOUD path unexpectedly exists");
        dx_data classicOnlyData;
        dx_iface classicOnlyWriter;
        classicOnlyWriter.cData = &classicOnlyData;
        classicOnlyWriter.currentBlock = classicOnlyData.mBlock;
        DRW_PointCloud authoredClassic(*retainedCloud);
        authoredClassic.handle = 0u;
        authoredClassic.parentHandle = 0u;
        authoredClassic.definitionHandle = 0u;
        authoredClassic.reactorHandle = 0u;
        classicOnlyWriter.addPointCloud(&authoredClassic);
        if (!classicOnlyWriter.fileExport(
                importedClassicSourcePath.string(), DRW::AC1027, binary,
                &classicOnlyData, false, true))
            return fail("could not author a standalone classic POINTCLOUD source");
        if (!binary) {
            const auto duplicateFieldSourcePath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-pointcloud-duplicate-field-source-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            const auto duplicateFieldOutputPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-pointcloud-duplicate-field-output-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            struct DuplicateFieldCleanup {
                std::filesystem::path source;
                std::filesystem::path output;
                ~DuplicateFieldCleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(source, ignored);
                    std::filesystem::remove(output, ignored);
                }
            } duplicateFieldCleanup{duplicateFieldSourcePath,
                                    duplicateFieldOutputPath};
            if (std::filesystem::exists(duplicateFieldSourcePath)
                || std::filesystem::exists(duplicateFieldOutputPath))
                return fail("duplicate-field POINTCLOUD paths unexpectedly exist");
            std::ifstream authoredSource(importedClassicSourcePath,
                                         std::ios::binary);
            if (!authoredSource)
                return fail("could not open generated POINTCLOUD source for field mutation");
            std::string duplicateFieldBytes{
                std::istreambuf_iterator<char>(authoredSource), {}};
            if (authoredSource.bad())
                return fail("could not read generated POINTCLOUD source for field mutation");
            const std::string lfMarker = "100\nAcDbPointCloud\n";
            const std::string crlfMarker = "100\r\nAcDbPointCloud\r\n";
            const std::string lf = duplicateFieldBytes.find(crlfMarker)
                    == std::string::npos
                ? "\n" : "\r\n";
            const std::string& marker = lf == "\n" ? lfMarker : crlfMarker;
            const std::size_t markerOffset = duplicateFieldBytes.find(marker);
            if (markerOffset == std::string::npos)
                return fail("generated POINTCLOUD source lacked its body subclass marker");
            duplicateFieldBytes.insert(
                markerOffset + marker.size(), "70" + lf + "2" + lf);
            {
                std::ofstream duplicateSource(duplicateFieldSourcePath,
                                              std::ios::binary);
                duplicateSource.write(duplicateFieldBytes.data(),
                                      static_cast<std::streamsize>(
                                          duplicateFieldBytes.size()));
                if (!duplicateSource)
                    return fail("could not write duplicate-field POINTCLOUD source");
            }
            dx_data duplicateFieldData;
            dx_iface duplicateFieldReader;
            if (!duplicateFieldReader.fileImport(
                    duplicateFieldSourcePath.string(), &duplicateFieldData,
                    false)
                || duplicateFieldData.sourceVersion != DRW::AC1027
                || duplicateFieldData.mBlock == nullptr
                || duplicateFieldData.mBlock->ent.size() != 1u)
                return fail("duplicate-field POINTCLOUD source did not import for strict refusal");
            const std::string duplicateFieldSentinel =
                "DUPLICATE_POINTCLOUD_FIELD_DESTINATION\n";
            {
                std::ofstream existing(duplicateFieldOutputPath,
                                       std::ios::binary);
                existing << duplicateFieldSentinel;
                if (!existing)
                    return fail("could not create duplicate-field output sentinel");
            }
            dx_iface duplicateFieldWriter;
            if (duplicateFieldWriter.fileExport(
                    duplicateFieldOutputPath.string(), DRW::AC1027, false,
                    &duplicateFieldData, false, true)
                || !duplicateFieldData.pointCloudSourceBindingAttempted
                || duplicateFieldData.pointCloudSourceBindingComplete
                || duplicateFieldData.pointCloudSourceFieldProfileComplete)
                return fail("duplicate physical POINTCLOUD field passed strict source binding");
            std::ifstream duplicatePrevious(duplicateFieldOutputPath,
                                            std::ios::binary);
            const std::string duplicatePreviousBytes{
                std::istreambuf_iterator<char>(duplicatePrevious), {}};
            if (duplicatePreviousBytes != duplicateFieldSentinel)
                return fail("duplicate physical POINTCLOUD field changed the destination");
        }
        dx_data classicSourceData;
        dx_iface classicSourceReader;
        if (!classicSourceReader.fileImport(importedClassicSourcePath.string(),
                                             &classicSourceData, false)
            || classicSourceData.sourceVersion != DRW::AC1027
            || classicSourceData.mBlock == nullptr
            || classicSourceData.mBlock->ent.size() != 1u)
            return fail("standalone classic POINTCLOUD source did not import");
        const std::string importedClassicSentinel =
            "IMPORTED_CLASSIC_POINTCLOUD_DESTINATION\n";
        {
            std::ofstream existing(importedClassicOutputPath, std::ios::binary);
            existing << importedClassicSentinel;
            if (!existing)
                return fail("could not create imported classic POINTCLOUD sentinel");
        }
        DRW_PointCloud* importedClassic = nullptr;
        for (DRW_Entity* entity : classicSourceData.mBlock->ent) {
            if (auto* value = dynamic_cast<DRW_PointCloud*>(entity))
                importedClassic = value;
        }
        if (importedClassic == nullptr)
            return fail("classic POINTCLOUD source model was unavailable for retry control");
        dx_iface importedClassicWriter;
        ++importedClassic->pointCount;
        if (importedClassicWriter.fileExport(
                importedClassicOutputPath.string(), DRW::AC1027, binary,
                &classicSourceData, false, true)
            || !classicSourceData.pointCloudSourceBindingAttempted
            || classicSourceData.pointCloudSourceBindingComplete
            || classicSourceData.pointCloudSourceFieldProfileComplete
            || classicSourceData.pointCloudSourceBoundEntities != 0u)
            return fail("mutated imported POINTCLOUD model passed source binding");
        {
            std::ifstream previous(importedClassicOutputPath, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != importedClassicSentinel)
                return fail("mutated imported POINTCLOUD model changed the destination");
        }
        --importedClassic->pointCount;
        if (!importedClassicWriter.fileExport(
                importedClassicOutputPath.string(), DRW::AC1027, binary,
                &classicSourceData, false, true)
            || !classicSourceData.pointCloudSourceBindingAttempted
            || !classicSourceData.pointCloudSourceBindingComplete
            || !classicSourceData.pointCloudSourceFieldProfileComplete
            || classicSourceData.pointCloudSourceBoundEntities != 1u)
            return fail("corrected imported classic POINTCLOUD graph failed same-adapter retry");
        dx_data importedClassicRoundTrip;
        dx_iface importedClassicReader;
        if (!importedClassicReader.fileImport(importedClassicOutputPath.string(),
                                               &importedClassicRoundTrip,
                                               false)
            || importedClassicRoundTrip.sourceVersion != DRW::AC1027
            || importedClassicRoundTrip.mBlock == nullptr)
            return fail("imported classic POINTCLOUD output did not read back");
        const DRW_PointCloud* importedClassicOutput = nullptr;
        for (const DRW_Entity* entity : importedClassicRoundTrip.mBlock->ent) {
            if (const auto* value = dynamic_cast<const DRW_PointCloud*>(entity))
                importedClassicOutput = value;
        }
        if (importedClassicOutput == nullptr
            || importedClassicOutput->classVersion != 2u
            || importedClassicOutput->savedFilename
                != "local-point-cloud.rcs"
            || importedClassicOutput->sourceFiles
                != std::vector<UTF8STRING>{"local-point-cloud.rcs"}
            || importedClassicOutput->pointCount != 7u
            || importedClassicOutput->definitionHandle != 0u
            || importedClassicOutput->reactorHandle != 0u
            || importedClassicOutput->ucsName != "LOCAL_UCS"
            || importedClassicOutput->ucsXDirection.x != 1.0
            || importedClassicOutput->ucsYDirection.y != 1.0
            || importedClassicOutput->ucsZDirection.z != 1.0)
            return fail("imported classic POINTCLOUD fields changed on typed readback");
    }
    return true;
}
}
