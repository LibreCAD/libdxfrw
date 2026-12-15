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
bool rasterDwgSourceProfileEed(bool historyOnly = false, bool rootedOnly = false,
                               bool entryClosureOnly = false,
                               bool commonHandleImportOnly = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    if (!Access::rasterClassContextControls()) return fail("raster active class-read context mismatch was softened to unknown");
    const auto stamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    const auto prefix = commonHandleImportOnly ? "libdxfrw-imagedef-common-import-"
        : entryClosureOnly ? "libdxfrw-rooted-imagedef-entry-closure-"
        : rootedOnly ? "libdxfrw-rooted-custom-imagedef-"
        : historyOnly ? "libdxfrw-raster-class-history-" : "libdxfrw-raster-eed-";
    for (unsigned attempt = 0u; attempt < 64u; ++attempt) {
        const auto candidate = std::filesystem::temp_directory_path()
            / (prefix + std::to_string(stamp) + "-" + std::to_string(attempt));
        std::error_code error;
        if (std::filesystem::create_directory(candidate, error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("could not create isolated raster fixture directory");
    }
    if (directory.empty()) return fail("raster fixture directory names exhausted");
    struct DirectoryCleanup { std::filesystem::path path;
        ~DirectoryCleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } directoryCleanup{directory};
    const auto path = directory / "raster";
    const auto native = std::filesystem::path(path.string() + ".dwg");
    const auto target = std::filesystem::path(path.string() + ".dxf");
    struct Cleanup { std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } nativeCleanup{native}, targetCleanup{target};
    class Author final : public dx_iface {
    public:
        explicit Author(dwgRW& writer, bool includeEed = true, unsigned alias = 0u, bool unusedDefinition = false)
            : output(writer), withEed(includeEed), aliasMode(alias), withUnusedDefinition(unusedDefinition) {
            cData = &storage; currentBlock = storage.mBlock;
            app.name = "RASTER_EED_APP"; layer.name = "RASTER_EED_LAYER";
        }
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void collectDwgAppIds() override { tables = output.addAppId(&app) && tables; }
        void writeAppId() override {}
        void writeLayers() override { tables = output.addLayer(&layer); }
        void writeDwgClasses() override {
            registered = output.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_DICT", 0xD101u);
            if (aliasMode != 0u) {
                DRW_UnsupportedObject alias;
                // Scratch-author ordinal only; not an asserted DWG dispatch code.
                alias.m_objectType = 650; alias.m_isCustomClass = alias.m_hasClassDefinition = true;
                alias.m_classAppName = "ACAD"; alias.m_classEntityFlagRaw = 0x1F3u;
                alias.m_recordName = aliasMode == 3u ? "SCRATCH_REACTOR_ALIAS" : "IMAGEDEF_REACTOR";
                alias.m_className = aliasMode == 2u ? "ScratchReactorAlias" : "AcDbRasterImageDefReactor";
                registered = output.registerRawDwgObjectClass(&alias) && registered;
            }
        }
        static void eed(DRW_TableEntry& record) {
            record.extData.push_back(new DRW_Variant(1001, std::string("RASTER_EED_APP")));
            auto* layer = new DRW_Variant(1003, std::string("RASTER_EED_LAYER"));
            layer->setLayerRefName("RASTER_EED_LAYER"); record.extData.push_back(layer);
            record.extData.push_back(new DRW_Variant(1000, std::string("raster-source-text")));
            record.extData.push_back(new DRW_Variant(1070, static_cast<std::int32_t>(7)));
        }
        void writeEntities() override {
            DRW_Image image; image.sizeu = 16.0; image.sizev = 8.0;
            image.secPoint = DRW_Coord(1.0, 0.0, 0.0); image.vVector = DRW_Coord(0.0, 1.0, 0.0);
            DRW_ImageDef definition; definition.parentHandle = 0xD101u;
            definition.u = 16.0; definition.v = 8.0; definition.up = 0.25; definition.vp = 0.5;
            definition.loaded = 1; definition.resolution = 5;
            if (withEed) eed(definition);
            const std::string name = "scratch-raster-eed.png";
            if (output.writeImage(&image, &name, &definition)) definitionHandle = image.ref;
        }
        void writeObjects() override {
            DRW_Dictionary images; images.handle = 0xD101u; images.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            images.m_entries = {{"SOURCE_IMAGE", definitionHandle}};
            bool unused = true;
            if (withUnusedDefinition) {
                DRW_ImageDef definition; definition.handle = output.allocNextHandle(); definition.parentHandle = images.handle;
                definition.name = "rooted-unused-image.png"; definition.u = 32.0; definition.v = 24.0;
                definition.up = 0.125; definition.vp = 0.25; definition.loaded = 1; definition.resolution = 5;
                images.m_entries.push_back({"UNUSED_IMAGE", definition.handle});
                unused = output.writeImageDef(&definition);
            }
            DRW_ImageDefinitionReactor reactor; reactor.handle = output.allocNextHandle(); reactor.m_classVersion = 2;
            if (withEed) eed(reactor); // Unselected retained reactor is not an invented output root.
            wrote = output.writeDictionary(&images) && output.writeImageDefinitionReactor(&reactor) && unused;
        }
        bool finalizeDwgWrite() override { return tables && registered && wrote && definitionHandle; }
        bool finalizeDwgWriteStructure() override { return true; }
        dwgRW& output; dx_data storage; DRW_AppId app; DRW_Layer layer;
        bool tables{false}, registered{false}, wrote{false};
        std::uint32_t definitionHandle{0u};
        bool withEed{true}; unsigned aliasMode{0u};
        bool withUnusedDefinition{false};
    };
    class CustomAuthor final : public dx_iface {
    public:
        CustomAuthor(dwgRW& writer, DRW_UnsupportedObject object, const dx_data& source,
                     bool rooted = false, unsigned alias = 0u)
            : output(writer), raw(std::move(object)), withRoot(rooted), aliasMode(alias) {
            cData = &storage; currentBlock = storage.mBlock;
            for (const auto& row : source.appIds) if (row.name == "RASTER_EED_APP") app = row;
            for (const auto& row : source.layers) if (row.name == "RASTER_EED_LAYER") layer = row;
            if (withRoot && source.images.size() == 1u) {
                image = *source.images.front();
                const auto selected = source.imageDefinitionReactors.find({source.importGeneration, image.m_imageDefReactorHandle});
                if (selected != source.imageDefinitionReactors.end()) reactor = selected->second;
            }
        }
        bool reserve() {
            return output.reserveHandle(raw.m_handle) && (!withRoot
                || (image.ref == raw.m_handle && reactor.handle == image.m_imageDefReactorHandle
                    && reactor.parentHandle == image.handle && image.handle != 0u && reactor.handle != 0u
                    && output.reserveHandle(image.handle) && output.reserveHandle(reactor.handle)
                    && output.reserveHandle(0xD101u)));
        }
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeDwgClasses() override {
            registered = output.registerRawDwgObjectClass(&raw);
            if (withRoot) registered = output.registerImageDefReactorObjectClass(&reactor)
                && output.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_DICT", 0xD101u) && registered;
            if (aliasMode != 0u) {
                auto alias = raw; alias.m_handle = 0u;
                // Scratch-author ordinal only, never a claimed dispatch code.
                alias.m_objectType = 650;
                alias.m_recordName = aliasMode == 3u ? "SCRATCH_IMAGEDEF_ALIAS" : "IMAGEDEF";
                alias.m_className = aliasMode == 2u ? "ScratchImageDefAlias" : "AcDbRasterImageDef";
                registered = output.registerRawDwgObjectClass(&alias) && registered;
            }
        }
        void collectDwgAppIds() override { tables = output.addAppId(&app) && tables; }
        void writeAppId() override {}
        void writeLayers() override { tables = output.addLayer(&layer); }
        void writeEntities() override { if (withRoot) entity = output.writeImage(&image); }
        void writeObjects() override {
            wrote = (!withRoot || Access::rebindScratchDefinitionEed(raw, app.handle, layer.handle))
                && output.writeRawDwgObject(&raw);
            if (withRoot) {
                DRW_Dictionary images; images.handle = 0xD101u; images.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
                images.m_entries = {{"SOURCE_IMAGE", raw.m_handle}};
                wrote = output.writeImageDefinitionReactor(&reactor) && output.writeDictionary(&images) && wrote;
            }
        }
        bool finalizeDwgWrite() override { return registered && tables && wrote && (!withRoot || entity); }
        dwgRW& output; DRW_UnsupportedObject raw; DRW_AppId app; DRW_Layer layer; dx_data storage;
        DRW_Image image; DRW_ImageDefinitionReactor reactor;
        bool withRoot{false}; unsigned aliasMode{0u};
        bool registered{false}, tables{false}, wrote{false}, entity{false};
    };
    class Exporter final : public dx_iface {
    public:
        bool late{false};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (late) for (auto& row : cData->appIds) if (row.name == "RASTER_EED_APP") row.name += "_LATE";
        }
    } exporter;
    const auto write = [&](dx_data& data, bool binary) {
        return exporter.fileExport(target.string(), DRW::AC1032, binary, &data, false, true,
            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    const auto readback = [&]() {
        dx_data result; dx_iface reader;
        if (!reader.fileImport(target.string(), &result, false) || result.images.size() != 1u
            || result.imageDefinitions.size() != 1u) return false;
        const auto& def = result.imageDefinitions.begin()->second;
        return def.extData.size() == 4u && def.extData[0] && def.extData[0]->c_str()
            && std::string(def.extData[0]->c_str()) == "RASTER_EED_APP"
            && def.extData[1] && def.extData[1]->c_str()
            && std::string(def.extData[1]->c_str()) == "RASTER_EED_LAYER";
    };
    unsigned cells = 0u, wireRefusals = 0u, sourceRefusals = 0u, classRefusals = 0u;
    unsigned ac1027Refusals = 0u, ac1027ClassRefusals = 0u;
    unsigned unknownCases = 0u, aliasCases = 0u, historyCases = 0u, lateRefusals = 0u, eedHistories = 0u, nameBudgetCases = 0u;
    unsigned mixedHistories = 0u, labelConflicts = 0u, nameCallbackRefusals = 0u, eedMixedHistories = 0u;
    unsigned rootedSources = 0u, rootedProjections = 0u, rootedRetries = 0u, rootedFreshRetries = 0u, cacheProjections = 0u;
    unsigned missingRowSources = 0u, missingRowProjections = 0u, missingRowRecoveries = 0u;
    unsigned ownerRoleRefusals = 0u;
    unsigned entryClosureCells = 0u, entryAc1027Refusals = 0u;
    unsigned rootedAc1027Refusals = 0u;
    const auto rootedGraph = [](const dx_data& value) {
        if (value.images.size() != 1u || value.imageDefinitions.size() != 1u
            || value.imageDefinitionReactors.size() != 1u || !value.hasNamedObjectDictionary) return false;
        if (value.sourceFormat == dx_source_format::DWG) {
            const auto root = value.headerC.dwgNamedObjectDictionaryReference();
            if (!root || !DRW_Header::isUsableDwgNamedObjectDictionaryReference(*root)
                || !root->ref64 || root->ref64 != value.namedObjectDictionary.handle
                || !value.namedObjectDictionary.hasCompleteDwgEntries()) return false;
        }
        const auto& image = *value.images.front();
        const auto& def = value.imageDefinitions.begin()->second;
        const auto& reactor = value.imageDefinitionReactors.begin()->second;
        if (image.sourceImportGeneration != value.importGeneration
            || value.imageDefinitions.begin()->first != dx_data::ImageDefinitionKey{value.importGeneration, def.handle}
            || value.imageDefinitionReactors.begin()->first != dx_data::ImageDefinitionKey{value.importGeneration, reactor.handle}
            || image.ref != def.handle || image.m_imageDefReactorHandle != reactor.handle
            || reactor.parentHandle != image.handle || def.reactorHandles != std::vector<std::uint32_t>{reactor.handle}
            || image.path != "scratch-raster-eed.png" || def.name != image.path
            || image.sizeu != 16.0 || image.sizev != 8.0
            || image.secPoint.x != 1.0 || image.secPoint.y != 0.0 || image.secPoint.z != 0.0
            || image.vVector.x != 0.0 || image.vVector.y != 1.0 || image.vVector.z != 0.0
            || def.u != 16.0 || def.v != 8.0 || def.up != 0.25 || def.vp != 0.5
            || def.imgVersion != 0 || def.loaded != 1 || def.resolution != 5 || reactor.m_classVersion != 2
            || def.extData.size() != 4u || !def.extData[0] || !def.extData[1]
            || !def.extData[2] || !def.extData[3] || !def.extData[2]->c_str()
            || !def.extData[0]->c_str() || !def.extData[1]->c_str()
            || std::string(def.extData[0]->c_str()) != "RASTER_EED_APP"
            || std::string(def.extData[1]->c_str()) != "RASTER_EED_LAYER"
            || std::string(def.extData[2]->c_str()) != "raster-source-text" || def.extData[3]->i_val() != 7) return false;
        unsigned dictionaries = 0u, roots = 0u;
        for (const auto& dictionary : value.dictionaries) if (dictionary.handle == def.parentHandle) {
            ++dictionaries;
            if (dictionary.parentHandle != value.namedObjectDictionary.handle
                || dictionary.m_entries.size() != 1u || dictionary.m_entries.front().m_name != "SOURCE_IMAGE"
                || dictionary.m_entries.front().m_handle != def.handle) return false;
        }
        for (const auto& entry : value.namedObjectDictionary.m_entries) if (entry.m_name == "ACAD_IMAGE_DICT") {
            ++roots; if (entry.m_handle != def.parentHandle) return false;
        }
        return dictionaries == 1u && roots == 1u;
    };
    const auto rootedReadback = [&]() {
        dx_data value; dx_iface importer;
        return importer.fileImport(target.string(), &value, false) && rootedGraph(value)
            && Access::rasterOutputPublished(exporter, 2u, 1u);
    };
    const auto refuseUnqualifiedAc1027 = [&](dx_data& source, bool binary) {
        const std::string sentinel = "AC1027_ROOTED_RASTER_DESTINATION";
        {
            std::ofstream prior(target, std::ios::binary | std::ios::trunc);
            if (!(prior << sentinel)) return false;
        }
        std::ostringstream diagnostics;
        bool wrote = false;
        {
            struct Redirect {
                std::streambuf* old;
                ~Redirect() { std::cerr.rdbuf(old); }
            } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
            wrote = write(source, binary);
        }
        std::ifstream prior(target, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(prior)), {});
        return !wrote && actual == sentinel
            && diagnostics.str().find("AC1027 DWG source references are not fully qualified")
                != std::string::npos;
    };
    for (auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
        if (commonHandleImportOnly && version < DRW::AC1021)
            continue;
        dwgRW output(native.string().c_str()); Author author(output, true, 0u, entryClosureOnly);
        dx_data data; dx_iface reader;
        const bool authored = output.write(&author, version, true);
        const bool imported = authored && reader.fileImport(native.string(), &data, false);
        if (!authored || !imported
            || !Access::rasterReady(data, entryClosureOnly ? 4u : 3u) || !Access::rasterEedReady(data, 4u)
            || !Access::rasterUnchanged(reader) || !Access::rasterClassBindings(data)) return fail("raster native EED/profile source did not bind: " + std::to_string(version)
                + " authored=" + std::to_string(authored) + " imported=" + std::to_string(imported)
                + " definitions=" + std::to_string(data.imageDefinitions.size()) + " reactors=" + std::to_string(data.imageDefinitionReactors.size())
                + " tables=" + std::to_string(author.tables) + " objects=" + std::to_string(author.wrote)
                + " image=" + std::to_string(author.definitionHandle) + " code=" + output.getLastDiagnostic().code);
        if (!Access::rasterClassBindingControls(data, reader)) return fail("raster class ownership/metadata/retry controls failed");
        if (commonHandleImportOnly) {
            if (data.images.size() != 1u || data.imageDefinitions.size() != 1u
                || data.imageDefinitionReactors.empty())
                return fail("generated IMAGEDEF common hard-owner import cardinality mismatch: "
                    + std::to_string(version) + " images=" + std::to_string(data.images.size())
                    + " definitions=" + std::to_string(data.imageDefinitions.size())
                    + " reactors=" + std::to_string(data.imageDefinitionReactors.size()));
            const auto& image = *data.images.front();
            const auto definitionIt = data.imageDefinitions.find(
                {data.importGeneration, image.ref});
            const auto reactorIt = data.imageDefinitionReactors.find(
                {data.importGeneration, image.m_imageDefReactorHandle});
            if (definitionIt == data.imageDefinitions.end()
                || reactorIt == data.imageDefinitionReactors.end())
                return fail("generated IMAGEDEF common hard-owner identity lookup failed: "
                            + std::to_string(version));
            const auto& definition = definitionIt->second;
            const auto& reactor = reactorIt->second;
            if (image.ref != definition.handle
                || image.m_imageDefReactorHandle != reactor.handle
                || definition.parentHandle != 0xD101u
                || definition.reactorHandles != std::vector<std::uint32_t>{reactor.handle}
                || reactor.parentHandle != image.handle)
                return fail("generated IMAGEDEF common hard-owner import graph mismatch: "
                            + std::to_string(version));
            continue;
        }
        if (entryClosureOnly) {
            // A dictionary-reachable definition is not an unreachable object
            // merely because no IMAGE entity references it (ODA ch20 p103).
            const auto imageDictionary = [](const dx_data& value) -> const DRW_Dictionary* {
                const DRW_Dictionary* result = nullptr;
                for (const auto& root : value.namedObjectDictionary.m_entries) if (root.m_name == "ACAD_IMAGE_DICT")
                    for (const auto& dictionary : value.dictionaries) if (dictionary.handle == root.m_handle) {
                        if (result || dictionary.parentHandle != value.namedObjectDictionary.handle) return nullptr;
                        result = &dictionary;
                    }
                return result;
            };
            const auto* sourceDictionary = imageDictionary(data);
            const auto root = data.headerC.dwgNamedObjectDictionaryReference();
            const auto unused = std::find_if(data.imageDefinitions.begin(), data.imageDefinitions.end(), [](const auto& entry) {
                return entry.second.name == "rooted-unused-image.png";
            });
            if (!sourceDictionary || sourceDictionary->m_entries.size() != 2u || !sourceDictionary->hasCompleteDwgEntries()
                || !root || !DRW_Header::isUsableDwgNamedObjectDictionaryReference(*root)
                || root->ref64 != data.namedObjectDictionary.handle || data.images.size() != 1u || data.imageDefinitions.size() != 2u
                || unused == data.imageDefinitions.end() || unused->second.parentHandle != sourceDictionary->handle
                || !unused->second.reactorHandles.empty() || unused->second.xDictHandle != 0u
                || std::count_if(sourceDictionary->m_entries.begin(), sourceDictionary->m_entries.end(), [&](const auto& entry) {
                    return entry.m_name == "UNUSED_IMAGE" && entry.m_handle == unused->second.handle;
                }) != 1) return fail("entry-closure diagnostic did not author a complete HEADER-rooted unused IMAGEDEF");
            if (version == DRW::AC1027) {
                for (const bool binary : {false, true}) {
                    if (!refuseUnqualifiedAc1027(data, binary))
                        return fail("unqualified AC1027 entry-closure source did not preserve the destination");
                    ++entryAc1027Refusals;
                }
                continue;
            }
            for (const bool binary : {false, true}) {
                if (!write(data, binary)) return fail("entry-closure diagnostic could not project its baseline");
                dx_data projected; dx_iface importer;
                if (!importer.fileImport(target.string(), &projected, false)) return fail("entry-closure diagnostic output could not be read");
                const auto* emitted = imageDictionary(projected);
                if (projected.images.size() != 1u || projected.imageDefinitions.size() != 2u || !emitted
                    || emitted->m_entries.size() != 2u || emitted->m_entries.front().m_name != "SOURCE_IMAGE"
                    || emitted->m_entries.back().m_name != "UNUSED_IMAGE"
                    || !Access::rasterOutputPublished(exporter, 3u, 1u)) return fail("rooted unused IMAGEDEF entry was lost");
                const auto retained = projected.imageDefinitions.find({projected.importGeneration, emitted->m_entries.back().m_handle});
                if (retained == projected.imageDefinitions.end() || retained->second.name != "rooted-unused-image.png"
                    || retained->second.parentHandle != emitted->handle || retained->second.u != 32.0 || retained->second.v != 24.0
                    || retained->second.up != 0.125 || retained->second.vp != 0.25) return fail("unused IMAGEDEF value/owner readback mismatch");
                ++entryClosureCells;
            }
            continue;
        }
        if (rootedOnly) {
            for (unsigned alias = 0u; alias != 4u; ++alias) {
                dwgRW writer(native.string().c_str());
                CustomAuthor custom(writer, Access::customDefinition(data), data, true, alias);
                dx_data selected; dx_iface importer;
                const bool reserved = custom.reserve();
                const bool authoredCustom = reserved && writer.write(&custom, version, true);
                const bool importedCustom = authoredCustom && importer.fileImport(native.string(), &selected, false);
                const bool ready = importedCustom && Access::rootedCustomDefinitionReady(selected, alias != 0u);
                const bool unchanged = importedCustom && Access::rasterUnchanged(importer);
                const bool graph = importedCustom && rootedGraph(selected);
                if (!reserved || !authoredCustom || !importedCustom || !ready || !unchanged || !graph)
                    return fail("rooted custom IMAGEDEF actual-source graph/class binding failed: version="
                        + std::to_string(version) + " alias=" + std::to_string(alias) + " code=" + writer.getLastDiagnostic().code
                        + " reserved/authored/imported/ready/unchanged/graph=" + std::to_string(reserved) + "/"
                        + std::to_string(authoredCustom) + "/" + std::to_string(importedCustom) + "/" + std::to_string(ready)
                        + "/" + std::to_string(unchanged) + "/" + std::to_string(graph));
                if (version == DRW::AC1027) {
                    for (const bool binary : {false, true}) {
                        if (!refuseUnqualifiedAc1027(selected, binary))
                            return fail("unqualified AC1027 rooted custom source did not preserve the destination");
                        ++rootedAc1027Refusals;
                    }
                    continue;
                }
                const auto bindings = Access::rasterClassSnapshot(selected, selected.importGeneration);
                const auto charges = Access::rasterChargeSnapshot(selected);
                Access::finishRaster(importer);
                if (!Access::rasterUnchanged(importer)
                    || charges != Access::rasterChargeSnapshot(selected)
                    || !Access::rasterClassSnapshotUnchanged(selected, selected.importGeneration, bindings))
                    return fail("rooted custom IMAGEDEF repeat finish refreshed class evidence");
                ++rootedSources;
                for (const bool binary : {false, true}) {
                    if (!write(selected, binary) || !rootedReadback()) return fail("rooted custom IMAGEDEF compatible output proof/readback failed");
                    ++rootedProjections;
                }
                if (alias == 0u) {
                    class MissingRows final : public dx_iface {
                    public:
                        bool omit{true};
                        void addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& report) override {
                            if (!omit) dx_iface::addDwgClassCoverageReport(report);
                        }
                    } missing;
                    dx_data unknown;
                    if (!missing.fileImport(native.string(), &unknown, false)
                        || !Access::rootedCustomDefinitionReady(unknown, false, true) || !Access::rasterUnchanged(missing)
                        || !rootedGraph(unknown)) return fail("rooted custom IMAGEDEF missing class rows gained authority or lost compatible graph");
                    const auto frozen = Access::rasterClassSnapshot(unknown, unknown.importGeneration);
                    const auto retained = Access::rasterChargeSnapshot(unknown);
                    // A real late public callback cannot fill the sealed unknown
                    // private table or change either custom frame's authority.
                    missing.dx_iface::addDwgClassCoverageReport(selected.dwgClassCoverage);
                    Access::finishRaster(missing);
                    if (!Access::rasterUnchanged(missing) || !Access::rootedCustomDefinitionReady(unknown, false, true)
                        || !Access::rasterClassSnapshotUnchanged(unknown, unknown.importGeneration, frozen)
                        || retained != Access::rasterChargeSnapshot(unknown)) return fail("late class rows refreshed rooted custom unknown authority");
                    ++missingRowSources;
                    for (const bool binary : {false, true}) {
                        if (!write(unknown, binary) || !rootedReadback()) return fail("rooted custom unknown-class compatible output failed");
                        ++missingRowProjections;
                    }
                    missing.omit = false; dx_data recovered;
                    if (!missing.fileImport(native.string(), &recovered, false)
                        || !Access::rootedCustomDefinitionReady(recovered, false) || !Access::rasterUnchanged(missing))
                        return fail("rooted custom missing class rows did not recover on fresh actual import");
                    for (const bool binary : {false, true}) {
                        if (!write(recovered, binary) || !rootedReadback()) return fail("rooted custom unknown-class fresh-import output failed");
                        ++missingRowRecoveries;
                    }
                }
                const auto definitions = selected.imageDefinitions;
                const auto reactors = selected.imageDefinitionReactors;
                const auto dictionaries = selected.dictionaries;
                const auto nod = selected.namedObjectDictionary;
                const auto image = *selected.images.front();
                const auto restore = [&]() {
                    selected.imageDefinitions = definitions; selected.imageDefinitionReactors = reactors;
                    selected.dictionaries = dictionaries; selected.namedObjectDictionary = nod;
                    *selected.images.front() = image;
                };
                // The linked IMAGE path is a display cache, not a second
                // filename authority. Existing source-keyed output uses the
                // retained IMAGEDEF name; preserve that compatibility contract.
                selected.images.front()->path += "_CACHE_EDIT";
                for (const bool binary : {false, true}) {
                    if (!write(selected, binary) || !rootedReadback()) return fail("IMAGE path cache replaced the bound IMAGEDEF filename");
                    ++cacheProjections;
                }
                restore();
                const auto refuse = [&](dx_data& rejected, bool binary, bool rasterFault) {
                    const std::string sentinel = "ROOTED_CUSTOM_IMAGEDEF_DESTINATION";
                    { std::ofstream file(target, std::ios::binary); file << sentinel; }
                    std::ostringstream diagnostics;
                    bool wrote = false;
                    {
                        struct Redirect { std::streambuf* old; ~Redirect() { std::cerr.rdbuf(old); } } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                        wrote = write(rejected, binary);
                    }
                    std::ifstream file(target, std::ios::binary);
                    const std::string kept((std::istreambuf_iterator<char>(file)), {});
                    const auto message = diagnostics.str();
                    return !wrote && kept == sentinel && message.find("ACAD_GROUP root") == std::string::npos
                        && (!rasterFault || message.find("DWG IMAGEDEF/reactor source capture or immutable payload correlation failed") != std::string::npos);
                };
                const std::vector<std::function<void()>> faults{
                    [&]() { selected.imageDefinitions.begin()->second.name += "_EDIT"; },
                    [&]() { ++selected.imageDefinitions.begin()->second.parentHandle; },
                    [&]() { selected.imageDefinitions.begin()->second.reactorHandles.clear(); },
                    [&]() { ++selected.imageDefinitionReactors.begin()->second.parentHandle; },
                    [&]() { selected.images.front()->ref = 0xDEADu; },
                    [&]() { selected.images.front()->m_imageDefReactorHandle = 0xDEADu; },
                    [&]() { ++selected.images.front()->sourceImportGeneration; },
                    [&]() { for (auto& d : selected.dictionaries) if (d.handle == definitions.begin()->second.parentHandle) d.m_entries.front().m_handle = 0xDEADu; },
                    [&]() { for (auto& d : selected.dictionaries) if (d.handle == definitions.begin()->second.parentHandle) ++d.parentHandle; },
                    [&]() { for (auto& e : selected.namedObjectDictionary.m_entries) if (e.m_name == "ACAD_IMAGE_DICT") e.m_handle = 0xDEADu; },
                    [&]() { for (const auto& d : dictionaries) if (d.handle == definitions.begin()->second.parentHandle) selected.dictionaries.push_back(d); },
                    [&]() { selected.namedObjectDictionary.m_entries.push_back({"ACAD_IMAGE_DICT", definitions.begin()->second.parentHandle}); },
                    [&]() { selected.imageDefinitions.begin()->second.extData.front()->addString(1001, "EDITED_APP"); }
                };
                for (std::size_t fault = 0u; fault != faults.size(); ++fault) {
                    faults[fault]();
                    const bool rasterFault = fault < 4u || fault == 12u;
                    if (rasterFault && Access::rasterUnchanged(importer)) return fail("rooted custom source mutation escaped immutable correlation");
                    for (const bool binary : {false, true}) {
                        if (!refuse(selected, binary, rasterFault)) return fail("rooted custom source/graph fault was not atomically refused: " + std::to_string(fault));
                        restore();
                        if (!Access::rasterUnchanged(importer) || !Access::rasterClassSnapshotUnchanged(selected, selected.importGeneration, bindings)
                            || charges != Access::rasterChargeSnapshot(selected)
                            || !write(selected, binary) || !rootedReadback()) return fail("rooted custom source restoration did not recover output/readback");
                        ++rootedRetries;
                        faults[fault]();
                    }
                    restore();
                }
                if (alias == 0u) {
                    class OwnerRoleFault final : public dx_iface {
                    public:
                        Access::RasterWireFault fault;
                        bool enabled{true}, changed{false};
                        void addUnsupportedObject(const DRW_UnsupportedObject& original) override {
                            auto raw = original;
                            if (enabled && raw.m_handle == fault.handle) {
                                for (unsigned n = 0u; n < fault.width; ++n) {
                                    const auto bit = fault.begin + n;
                                    const auto mask = static_cast<std::uint8_t>(1u << (7u - bit % 8u));
                                    auto& byte = raw.m_rawBytes.at(bit / 8u);
                                    byte = static_cast<std::uint8_t>((byte & ~mask)
                                        | (((fault.value >> (fault.width - 1u - n)) & 1u) ? mask : 0u));
                                }
                                changed = true;
                            }
                            dx_iface::addUnsupportedObject(raw);
                        }
                    } owner;
                    // The existing observer returns Owner first, then reactor/
                    // dictionary fields. Use its actual custom-body span, not a
                    // hardcoded bit offset. ODA pp207-208 distinguishes roles.
                    bool foundOwner = false;
                    for (const auto& fault : Access::rasterWireFaults(selected))
                        if (fault.handle == definitions.begin()->second.handle && fault.width == 4u) {
                            owner.fault = fault; foundOwner = true; break;
                        }
                    dx_data bad;
                    if (!foundOwner || !owner.fileImport(native.string(), &bad, false) || !owner.changed
                        || bad.dwgClassEvidence().state != dx_class_evidence::State::Joined || Access::rasterUnchanged(owner))
                        return fail("custom IMAGEDEF owner-role byte fault escaped independent source correlation");
                    for (const bool binary : {false, true}) {
                        if (!refuse(bad, binary, true)) return fail("custom IMAGEDEF owner-role source fault was not atomically refused");
                        owner.enabled = false; dx_data recovered;
                        if (!owner.fileImport(native.string(), &recovered, false) || !Access::rootedCustomDefinitionReady(recovered, false)
                            || !Access::rasterUnchanged(owner) || !write(recovered, binary) || !rootedReadback())
                            return fail("custom IMAGEDEF owner-role fault did not recover on corrected actual import");
                        ++ownerRoleRefusals;
                    }
                }
                importer.addDwgClassCoverageReport(selected.dwgClassCoverage);
                for (const bool binary : {false, true}) {
                    if (Access::rasterUnchanged(importer) || !refuse(selected, binary, true)) return fail("rooted custom late class callback refreshed authority");
                    dx_data fresh;
                    if (!importer.fileImport(native.string(), &fresh, false) || !Access::rootedCustomDefinitionReady(fresh, alias != 0u)
                        || !Access::rasterUnchanged(importer) || !write(fresh, binary) || !rootedReadback())
                        return fail("rooted custom late class refusal did not recover on fresh actual import");
                    // Check the poisoned dataset itself, not whichever fresh read the adapter now owns.
                    importer.cData = &selected;
                    ++rootedFreshRetries;
                }
            }
            continue;
        }
        if (historyOnly && version == DRW::AC1027) {
            // The whole-source reference gate precedes class projection.
            // Keep this revision's import controls and verify atomic refusal.
            for (const bool binary : {false, true}) {
                const std::string sentinel = "RASTER_HISTORY_AC1027_DESTINATION";
                { std::ofstream file(target, std::ios::binary); file << sentinel; }
                const bool wrote = write(data, binary);
                std::ifstream file(target, std::ios::binary);
                const std::string kept((std::istreambuf_iterator<char>(file)), {});
                if (wrote || kept != sentinel)
                    return fail("unqualified AC1027 raster history changed destination");
            }
            continue;
        }
        if (historyOnly) {
            using ClassState = dx_class_evidence::State;
            using RasterState = dx_class_evidence::RasterState;
            class EvidenceFault final : public dx_iface {
            public:
                unsigned mode{0u}; bool sourceCopyFailed{false};
                bool wantsDwgClassSource() const override { return mode != 3u; }
                void addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& original) override {
                    if (mode == 1u) return;
                    auto rows = original;
                    if (mode == 4u && !rows.m_entries.empty()) rows.m_entries.front().m_appName += "_EDIT";
                    dx_iface::addDwgClassCoverageReport(rows);
                    if (mode == 5u) dx_iface::addDwgClassCoverageReport(rows);
                }
                void addDwgClassSourceReport(const DRW_DwgClassSourceReport& original) noexcept override {
                    try {
                        if (mode == 2u) return;
                        auto source = original;
                        if (mode == 8u && source.m_bytes) {
                            auto bytes = std::make_shared<std::vector<std::uint8_t>>(*source.m_bytes);
                            bytes->front() ^= 1u; source.m_bytes = std::move(bytes);
                        }
                        dx_iface::addDwgClassSourceReport(source);
                        if (mode == 6u) dx_iface::addDwgClassSourceReport(source);
                    } catch (...) { sourceCopyFailed = true; }
                }
            };
            for (unsigned mode = 1u; mode <= 8u; ++mode) {
                dx_data unknown; EvidenceFault importer; importer.mode = mode;
                if (mode == 7u) Access::rasterClassBudget(unknown, 0u);
                const auto expected = mode == 1u ? ClassState::MissingRows : mode == 2u ? ClassState::MissingSource
                    : mode == 3u ? ClassState::SourceUnavailable : mode == 4u ? ClassState::RowMismatch
                    : mode == 7u ? ClassState::TooLarge : mode == 8u ? ClassState::FramingRefused : ClassState::CaptureFailed;
                if (!importer.fileImport(native.string(), &unknown, false) || importer.sourceCopyFailed || unknown.dwgClassEvidence().state != expected
                    || !Access::rasterClassGeneration(unknown, unknown.importGeneration, RasterState::TableUnavailable)
                    || !Access::rasterUnchanged(importer)) return fail("actual unavailable class table did not stay advisory: " + std::to_string(mode));
                const auto frozen = Access::rasterClassSnapshot(unknown, unknown.importGeneration);
                for (const bool binary : {false, true})
                    if (!write(unknown, binary) || !readback()) return fail("unavailable class compatibility projection/readback failed mode=" + std::to_string(mode) + " binary=" + std::to_string(binary));
                // Real late callbacks must not fill a failed private attempt.
                importer.dx_iface::addDwgClassCoverageReport(data.dwgClassCoverage);
                if (!Access::rasterUnchanged(importer)
                    || !Access::rasterClassSnapshotUnchanged(unknown, unknown.importGeneration, frozen))
                    return fail("late public class rows refreshed unavailable private raster authority");
                Access::rasterClassBudget(unknown, DRW::kMaxDwgClassSourceBytes);
                importer.mode = 0u; dx_data recovered;
                if (!importer.fileImport(native.string(), &recovered, false)
                    || !Access::rasterClassGeneration(recovered, recovered.importGeneration, RasterState::Joined))
                    return fail("unavailable-table adapter did not recover on fresh actual import");
                ++unknownCases;
            }
            // Isolate class poisoning on one otherwise exportable drawing:
            // the later combined-document tests have separate root aliases.
            for (const bool binary : {false, true})
                if (!write(data, binary) || !readback()) return fail("isolated class-poison control was not initially exportable");
            reader.addDwgClassCoverageReport(data.dwgClassCoverage);
            if (data.dwgClassEvidence().state != ClassState::LateCallback || Access::rasterUnchanged(reader))
                return fail("late class callback did not invalidate an otherwise exportable raster source");
            for (const bool binary : {false, true}) {
                const std::string sentinel = "RASTER_SINGLE_LATE_CLASS_DESTINATION";
                { std::ofstream file(target, std::ios::binary); file << sentinel; }
                const bool wrote = write(data, binary);
                std::ifstream file(target, std::ios::binary); const std::string kept((std::istreambuf_iterator<char>(file)), {}); file.close();
                dx_data recovered;
                if (wrote || kept != sentinel || !reader.fileImport(native.string(), &recovered, false)
                    || !write(recovered, binary) || !readback()) return fail("late class atomic refusal/fresh-data retry failed");
                ++lateRefusals;
            }
            for (unsigned alias = 1u; alias <= 3u; ++alias) {
                dwgRW aliasOutput(native.string().c_str()); Author aliasAuthor(aliasOutput, true, alias);
                dx_data ambiguous; dx_iface importer;
                if (!aliasOutput.write(&aliasAuthor, version, true) || !importer.fileImport(native.string(), &ambiguous, false)
                    || ambiguous.dwgClassEvidence().state != ClassState::Joined
                    || !Access::rasterClassGeneration(ambiguous, ambiguous.importGeneration, RasterState::AliasedIdentity)
                    || !Access::rasterUnchanged(importer)) return fail("actual class role alias did not remain unqualified: " + std::to_string(alias));
                for (const bool binary : {false, true})
                    if (!write(ambiguous, binary) || !readback()) return fail("class role alias compatibility projection failed");
                ++aliasCases;
            }
            {
                dwgRW historyOutput(native.string().c_str()); Author historyAuthor(historyOutput, false);
                dx_data history; EvidenceFault importer;
                if (!historyOutput.write(&historyAuthor, version, true) || !importer.fileImport(native.string(), &history, false)
                    || !Access::rasterClassGeneration(history, 1u, RasterState::Joined)) return fail("class history first actual import failed");
                const auto first = Access::rasterClassSnapshot(history, 1u);
                importer.mode = 1u;
                if (!importer.fileImport(native.string(), &history, false) || history.dwgClassEvidence().state != ClassState::MissingRows
                    || !Access::rasterClassGeneration(history, 2u, RasterState::TableUnavailable)
                    || !Access::rasterClassSnapshotUnchanged(history, 1u, first) || !Access::rasterUnchanged(importer))
                    return fail("class history missing table borrowed or poisoned another import");
                const auto second = Access::rasterClassSnapshot(history, 2u);
                const auto retained = Access::rasterClassBytes(history);
                if (importer.fileImport(native.string() + ".missing.dwg", &history, false)
                    || history.dwgClassEvidence().state != ClassState::ReadFailed || history.hasUnchangedDwgClassEvidence()
                    || Access::rasterClassBytes(history) != retained
                    || !Access::rasterClassSnapshotUnchanged(history, 1u, first)
                    || !Access::rasterClassSnapshotUnchanged(history, 2u, second))
                    return fail("failed actual history attempt borrowed current class authority or leaked its budget");
                importer.mode = 0u;
                if (!importer.fileImport(native.string(), &history, false) || !Access::rasterClassGeneration(history, 4u, RasterState::Joined)
                    || !Access::rasterClassSnapshotUnchanged(history, 1u, first)
                    || !Access::rasterClassSnapshotUnchanged(history, 2u, second) || !Access::rasterUnchanged(importer))
                    return fail("genuine later class import refreshed historical bindings");
                const auto fourth = Access::rasterClassSnapshot(history, 4u);
                if (!Access::rasterClassSnapshotsIndependent(first, second) || !Access::rasterClassSnapshotsIndependent(first, fourth)
                    || !Access::rasterClassSnapshotsIndependent(second, fourth)) return fail("actual histories reused a private read token or row owner");
                importer.addDwgClassCoverageReport(history.dwgClassCoverage);
                if (history.dwgClassEvidence().state != ClassState::LateCallback || Access::rasterUnchanged(importer))
                    return fail("late actual class callback did not invalidate its joined raster frames");
                for (const bool binary : {false, true}) {
                    const std::string sentinel = "RASTER_HISTORY_DESTINATION";
                    { std::ofstream file(target, std::ios::binary); file << sentinel; }
                    const bool wrote = write(history, binary);
                    std::ifstream file(target, std::ios::binary); const std::string kept((std::istreambuf_iterator<char>(file)), {});
                    if (wrote || kept != sentinel) return fail("late class history conflict changed destination");
                }
                dx_data recovered;
                if (!importer.fileImport(native.string(), &recovered, false) || !Access::rasterUnchanged(importer))
                    return fail("late class-history adapter did not recover on fresh actual import");
                ++historyCases;
            }
            {
                const auto otherVersion = version == DRW::AC1032 ? DRW::AC1015 : DRW::AC1032;
                dx_data mixed; dx_iface importer;
                if (!importer.fileImport(native.string(), &mixed, false) || !Access::rasterUnchanged(importer))
                    return fail("mixed-version class history initial import failed");
                const auto first = Access::rasterClassSnapshot(mixed, 1u);
                dwgRW mixedOutput(native.string().c_str()); Author mixedAuthor(mixedOutput, false);
                if (!mixedOutput.write(&mixedAuthor, otherVersion, true) || !importer.fileImport(native.string(), &mixed, false)
                    || !Access::rasterClassGeneration(mixed, 2u, RasterState::Joined)
                    || !Access::rasterClassSnapshotUnchanged(mixed, 1u, first) || !Access::rasterUnchanged(importer)
                    || !Access::rasterClassSnapshotsIndependent(first, Access::rasterClassSnapshot(mixed, 2u)))
                    return fail("mixed-version raster history borrowed the latest global file profile");
                ++mixedHistories;
                dwgRW originalOutput(native.string().c_str()); Author originalAuthor(originalOutput, false);
                if (!originalOutput.write(&originalAuthor, version, true)) return fail("history original source regeneration failed");
            }
            {
                dx_data collision; dx_iface importer;
                if (!importer.fileImport(native.string(), &collision, false) || !Access::rasterUnchanged(importer))
                    return fail("class-label collision initial actual import failed");
                collision.importGeneration = 0u;
                if (!importer.fileImport(native.string(), &collision, false) || collision.dwgClassEvidence().state != ClassState::ContextMismatch
                    || Access::rasterUnchanged(importer) || collision.hasUnchangedDwgClassEvidence())
                    return fail("reused public label revived old raster/table authority");
                dx_data recovered;
                if (!importer.fileImport(native.string(), &recovered, false) || !Access::rasterUnchanged(importer))
                    return fail("label-collision adapter did not recover with fresh data");
                ++labelConflicts;
            }
            {
                dwgRW historyOutput(native.string().c_str()); Author eedAuthor(historyOutput);
                dx_data history; dx_iface importer;
                if (!historyOutput.write(&eedAuthor, version, true) || !importer.fileImport(native.string(), &history, false)
                    || !Access::rasterUnchanged(importer)) return fail("EED-bearing history first import failed");
                const auto first = Access::rasterClassSnapshot(history, 1u);
                // Per-read name owners distinguish equal-looking historical
                // rows; neither import may borrow the other's table events.
                if (!importer.fileImport(native.string(), &history, false) || history.dwgClassEvidence().state != ClassState::Joined
                    || !Access::rasterUnchanged(importer) || !Access::rasterEedReady(history, 8u)
                    || !Access::rasterClassSnapshotUnchanged(history, 1u, first))
                    return fail("generation-scoped EED history did not bind its own names");
                dx_data recovered;
                if (!importer.fileImport(native.string(), &recovered, false) || !Access::rasterUnchanged(importer))
                    return fail("EED history adapter did not accept fresh data");
                if (!Access::rasterNameScope(history, 1u, true) || !Access::rasterNameScope(history, 2u, true)
                    || !Access::rasterEedHistoryControls(history, recovered)) return fail("EED read identity/owner mutation-restoration failed");
                const auto charge = Access::rasterNameBytes(recovered);
                for (unsigned limit = 0u; limit < 4u; ++limit) {
                    dx_data bounded;
                    Access::rasterNameBudget(bounded, limit == 0u ? charge : limit == 1u ? charge - 1u : limit == 2u ? 0u : charge,
                        limit == 3u ? 0u : 1024u);
                    if (!importer.fileImport(native.string(), &bounded, false) || !Access::rasterUnchanged(importer)
                        || !Access::rasterNameScope(bounded, bounded.importGeneration, limit == 0u)
                        || (limit != 0u && Access::rasterNameBytes(bounded) != 0u))
                        return fail("raster name budget did not keep missing actual-read evidence unqualified");
                    for (const bool binary : {false, true})
                        if (!write(bounded, binary) || !readback()) return fail("name-budget compatible projection/readback failed");
                    ++nameBudgetCases;
                }
                {
                    dx_data capped;
                    Access::rasterNameBudget(capped, DRW::kMaxDwgClassSourceBytes, 1u);
                    if (!importer.fileImport(native.string(), &capped, false) || !Access::rasterNameScope(capped, 1u, true))
                        return fail("name receipt import-count cap initial import failed");
                    const auto bytes = Access::rasterNameBytes(capped);
                    if (!importer.fileImport(native.string(), &capped, false) || !Access::rasterNameScope(capped, 2u, false)
                        || !Access::rasterNameScope(capped, 1u, true) || Access::rasterNameBytes(capped) != bytes)
                        return fail("name import-count cap borrowed or refreshed an older receipt");
                }
                {
                    const auto otherVersion = version == DRW::AC1032 ? DRW::AC1015 : DRW::AC1032;
                    dwgRW mixedOutput(native.string().c_str()); Author mixedAuthor(mixedOutput);
                    if (!mixedOutput.write(&mixedAuthor, otherVersion, true) || !importer.fileImport(native.string(), &history, false)
                        || !Access::rasterUnchanged(importer) || !Access::rasterNameScope(history, 3u, true)
                        || !Access::rasterEedReady(history, 12u) || !Access::rasterClassSnapshotUnchanged(history, 1u, first))
                        return fail("mixed-version EED history borrowed a global name/codepage profile");
                    dwgRW originalOutput(native.string().c_str()); Author originalAuthor(originalOutput);
                    if (!originalOutput.write(&originalAuthor, version, true)) return fail("EED history original source regeneration failed");
                    ++eedMixedHistories;
                }
                ++eedHistories;
            }
            {
                class NameFault final : public dx_iface {
                public:
                    unsigned mode{0u}; bool changed{false};
                    void addAppId(const DRW_AppId& row) override {
                        if (row.name != "RASTER_EED_APP" || (mode != 1u && mode != 3u)) { dx_iface::addAppId(row); return; }
                        changed = true;
                        if (mode == 3u) { dx_iface::addAppId(row); dx_iface::addAppId(row); }
                    }
                    void addLayer(const DRW_Layer& row) override {
                        if (row.name != "RASTER_EED_LAYER" || (mode != 2u && mode != 4u)) { dx_iface::addLayer(row); return; }
                        changed = true;
                        if (mode == 4u) { dx_iface::addLayer(row); dx_iface::addLayer(row); }
                    }
                };
                for (unsigned mode = 1u; mode <= 4u; ++mode) {
                    dx_data bad; NameFault importer; importer.mode = mode;
                    if (!importer.fileImport(native.string(), &bad, false) || !importer.changed || Access::rasterUnchanged(importer))
                        return fail("missing/duplicate actual EED table callback did not refuse raster evidence");
                    for (const bool binary : {false, true}) {
                        const std::string sentinel = "RASTER_NAME_CALLBACK_DESTINATION";
                        { std::ofstream file(target, std::ios::binary); file << sentinel; }
                        const bool wrote = write(bad, binary);
                        std::ifstream file(target, std::ios::binary); const std::string kept((std::istreambuf_iterator<char>(file)), {}); file.close();
                        importer.mode = 0u; dx_data recovered;
                        if (wrote || kept != sentinel || !importer.fileImport(native.string(), &recovered, false)
                            || !Access::rasterNameScope(recovered, recovered.importGeneration, true)
                            || !write(recovered, binary) || !readback())
                            return fail("EED name callback atomic refusal/fresh-data retry failed");
                        ++nameCallbackRefusals;
                    }
                }
            }
            continue;
        }
        for (bool binary : {false, true}) {
            if (version == DRW::AC1027) {
                // The overall AC1027 source-reference gate precedes raster
                // output. Keep checking its atomic refusal until the full
                // source profile is qualified, then restore readback here.
                const std::string sentinel = "RASTER_AC1027_DESTINATION";
                { std::ofstream file(target, std::ios::binary); file << sentinel; }
                const bool wrote = write(data, binary);
                std::ifstream file(target, std::ios::binary);
                const std::string kept((std::istreambuf_iterator<char>(file)), {});
                if (wrote || kept != sentinel)
                    return fail("unqualified AC1027 raster source changed destination");
                ++ac1027Refusals;
                continue;
            }
            if (!write(data, binary) || !readback()) return fail("raster EED compatibility projection/readback failed");
            ++cells;
        }
        if (version == DRW::AC1015 || version == DRW::AC1032) {
            class Fault final : public dx_iface {
            public:
                Access::RasterWireFault fault; bool changed{false};
                void addUnsupportedObject(const DRW_UnsupportedObject& original) override {
                    if (original.m_handle != fault.handle) { dx_iface::addUnsupportedObject(original); return; }
                    auto raw = original;
                    for (unsigned n = 0; n < fault.width; ++n) {
                        const auto bit = fault.begin + n; const auto mask = static_cast<std::uint8_t>(1u << (7u - bit % 8u));
                        auto& byte = raw.m_rawBytes.at(bit / 8u);
                        byte = static_cast<std::uint8_t>((byte & ~mask) | (((fault.value >> (fault.width - n - 1u)) & 1u) ? mask : 0u));
                    }
                    changed = true; dx_iface::addUnsupportedObject(raw);
                }
            };
            for (const auto& fault : Access::rasterEedFaults(data)) {
                dx_data bad; Fault importer; importer.fault = fault;
                if (!importer.fileImport(native.string(), &bad, false) || !importer.changed
                    || Access::rasterUnchanged(importer)) return fail("raster EED raw dependency fault did not close admission");
                for (bool binary : {false, true}) {
                    const std::string sentinel = "RASTER_EED_WIRE_DESTINATION";
                    { std::ofstream file(target, std::ios::binary); file << sentinel; }
                    const bool wrote = write(bad, binary);
                    std::ifstream file(target, std::ios::binary); const std::string kept((std::istreambuf_iterator<char>(file)), {}); file.close();
                    if (wrote || kept != sentinel || !write(data, binary) || !readback())
                        return fail("raster EED atomic refusal/corrected-source retry failed");
                    ++wireRefusals;
                }
            }
        }
        if (version == DRW::AC1021) {
            if (!Access::rasterCaptureControls(data)) return fail("raster EED capture ownership/no-refresh controls failed");
            if (!Access::rasterEedProfileControls(data)) return fail("raster EED profile/no-refresh controls failed");
            const auto apps = data.appIds; const auto layers = data.layers;
            const auto app = [&]() { return std::find_if(data.appIds.begin(), data.appIds.end(), [](const auto& row) { return row.name == "RASTER_EED_APP"; }); };
            const auto layer = [&]() { return std::find_if(data.layers.begin(), data.layers.end(), [](const auto& row) { return row.name == "RASTER_EED_LAYER"; }); };
            for (unsigned fault = 0; fault != 9u; ++fault) for (bool binary : {false, true}) {
                const std::string sentinel = "RASTER_EED_NAME_DESTINATION";
                { std::ofstream file(target, std::ios::binary); file << sentinel; }
                if (fault == 0u) app()->name += "_EDIT";
                if (fault == 1u) layer()->name += "_EDIT";
                if (fault == 2u) data.appIds.erase(app());
                if (fault == 3u) data.layers.erase(layer());
                if (fault == 4u) data.appIds.push_back(*app());
                if (fault == 5u) data.layers.push_back(*layer());
                if (fault == 6u) { auto at = app(); const auto id = at->handle; *at = DRW_AppId{}; at->handle = id; at->name = "RASTER_EED_APP"; }
                if (fault == 7u) { auto at = layer(); const auto id = at->handle; *at = DRW_Layer{}; at->handle = id; at->name = "RASTER_EED_LAYER"; }
                exporter.late = fault == 8u;
                const bool wrote = write(data, binary);
                std::ifstream file(target, std::ios::binary); const std::string kept((std::istreambuf_iterator<char>(file)), {}); file.close();
                data.appIds = apps; data.layers = layers; exporter.late = false;
                if (wrote || kept != sentinel || !write(data, binary) || !readback())
                    return fail("raster EED name-source mutation/restore retry failed: " + std::to_string(fault));
                ++sourceRefusals;
            }
        }
        if (data.dwgClassEvidence().state == dx_class_evidence::State::Joined) {
            class ClassFault final : public dx_iface {
            public:
                unsigned fault{0u}; bool changed{false}, enabled{true};
                void addUnsupportedObject(const DRW_UnsupportedObject& original) override {
                    auto raw = original;
                    if (enabled && raw.m_recordName == "IMAGEDEF_REACTOR") {
                        if (fault == 0u) ++raw.m_classProxyFlag;
                        if (fault == 1u) raw.m_classWasProxy = !raw.m_classWasProxy;
                        if (fault == 2u) ++raw.m_classDwgVersion;
                        if (fault == 3u) ++raw.m_classMaintenanceVersion;
                        if (fault == 4u) ++raw.m_classUnknown1;
                        if (fault == 5u) ++raw.m_classUnknown2;
                        if (fault == 6u) raw.m_classAppName += "_EDIT";
                        changed = changed || fault < 7u;
                    }
                    dx_iface::addUnsupportedObject(raw);
                }
                void addDwgFramePublication(const DRW_DwgFramePublication& original) override {
                    auto publication = original;
                    if (enabled && publication.m_recordName == "IMAGEDEF_REACTOR") {
                        if (fault == 7u) publication.m_classStreamOrdinal.reset();
                        if (fault == 8u) publication.m_classStreamOrdinal = UINT64_MAX;
                        if (fault == 9u) ++publication.m_encodedType;
                        if (fault == 10u) ++publication.m_resolvedType;
                        changed = changed || fault >= 7u;
                    }
                    dx_iface::addDwgFramePublication(publication);
                }
            };
            for (unsigned fault = 0; fault != 11u; ++fault) {
                ClassFault importer; importer.fault = fault; dx_data bad;
                if (!importer.fileImport(native.string(), &bad, false) || !importer.changed
                    || Access::rasterUnchanged(importer)) return fail("actual raster class contradiction did not reject source binding");
                for (const bool binary : {false, true}) {
                    const std::string sentinel = "RASTER_CLASS_DESTINATION";
                    { std::ofstream file(target, std::ios::binary); file << sentinel; }
                    const bool wrote = write(bad, binary);
                    std::ifstream file(target, std::ios::binary);
                    const std::string kept((std::istreambuf_iterator<char>(file)), {}); file.close();
                    if (wrote || kept != sentinel)
                        return fail("raster class atomic refusal/corrected-source retry failed");
                    const bool recovered = write(data, binary);
                    if (version == DRW::AC1027) {
                        std::ifstream retry(target, std::ios::binary);
                        const std::string retryKept((std::istreambuf_iterator<char>(retry)), {});
                        if (recovered || retryKept != sentinel)
                            return fail("AC1027 class-source retry escaped the whole-source gate");
                        ++ac1027ClassRefusals;
                    } else {
                        if (!recovered || !readback())
                            return fail("raster class corrected-source retry failed");
                        ++classRefusals;
                    }
                }
                importer.enabled = false; dx_data recovered;
                if (!importer.fileImport(native.string(), &recovered, false) || !Access::rasterUnchanged(importer))
                    return fail("raster class fresh-import recovery failed");
            }
        }
        {
            dwgRW customOutput(native.string().c_str());
            CustomAuthor custom(customOutput, Access::customDefinition(data), data);
            dx_data importedCustom; dx_iface customReader;
            if (!custom.reserve() || !customOutput.write(&custom, version, true)
                || !customReader.fileImport(native.string(), &importedCustom, false)
                || !Access::customDefinitionReady(importedCustom) || !Access::rasterUnchanged(customReader)
                || !Access::rasterClassBindings(importedCustom))
                return fail("custom-class IMAGEDEF encoded/resolved source profile failed");
            if (!Access::rasterClassBindingControls(importedCustom, customReader)) return fail("custom IMAGEDEF class binding controls failed");
            auto& definition = importedCustom.imageDefinitions.begin()->second;
            const auto name = definition.name; definition.name += "_EDIT";
            if (Access::rasterUnchanged(customReader)) return fail("custom-class IMAGEDEF source edit was refreshed");
            definition.name = name;
            if (!Access::rasterUnchanged(customReader)) return fail("custom-class IMAGEDEF source restoration did not retry");
        }
    }
    if (entryClosureOnly) {
        if (entryClosureCells != 10u || entryAc1027Refusals != 2u)
            return fail("entry-closure matrix skipped a revision/encoding or AC1027 refusal");
        std::cout << "Rooted mixed IMAGEDEF entry closure projections=" << entryClosureCells
                  << " AC1027 refusals=" << entryAc1027Refusals << "; semantic admission unchanged\n";
        return true;
    }
    if (commonHandleImportOnly) {
        std::cout << "Generated IMAGEDEF hard-owner source import profiles="
                  << "AC1021/AC1024/AC1027/AC1032; typed image/dictionary/reactor identities matched\n";
        return true;
    }
    if (rootedOnly) {
        if (rootedSources != 20u || rootedProjections != 40u || rootedRetries != 520u || rootedFreshRetries != 40u || cacheProjections != 40u
            || missingRowSources != 5u || missingRowProjections != 10u || missingRowRecoveries != 10u || ownerRoleRefusals != 10u
            || rootedAc1027Refusals != 8u)
            return fail("rooted custom IMAGEDEF matrix skipped a source/projection/retry");
        std::cout << "Rooted custom IMAGEDEF sources=" << rootedSources << " projections=" << rootedProjections
                  << " atomic refusal/restoration retries=" << rootedRetries << " fresh-import retries=" << rootedFreshRetries
                  << " cache-only projections=" << cacheProjections << " missing-row sources=" << missingRowSources
                  << " unknown-class projections=" << missingRowProjections << " class recovery projections=" << missingRowRecoveries
                  << " owner-role refusal/fresh-import retries=" << ownerRoleRefusals
                  << " AC1027 refusals=" << rootedAc1027Refusals << '\n';
        return true;
    }
    if (historyOnly) {
        if (unknownCases != 40u || aliasCases != 15u || historyCases != 5u || lateRefusals != 10u || eedHistories != 5u || nameBudgetCases != 20u
            || mixedHistories != 5u || labelConflicts != 5u || nameCallbackRefusals != 40u || eedMixedHistories != 5u)
            return fail("raster class history matrix skipped a case");
        std::cout << "Raster class integration: unavailable=" << unknownCases << " aliases=" << aliasCases << " histories=" << historyCases
                  << " isolated late refusal/retries=" << lateRefusals << " EED histories=" << eedHistories << " name budgets=" << nameBudgetCases
                  << " mixed histories=" << mixedHistories << " label conflicts=" << labelConflicts
                  << " name callback refusal/retries=" << nameCallbackRefusals << " mixed EED histories=" << eedMixedHistories << '\n';
        return true;
    }
    if (classRefusals != 110u || ac1027Refusals != 2u || ac1027ClassRefusals != 22u)
        return fail("raster class contradiction or AC1027 refusal matrix was unexpectedly skipped");
    std::cout << "Raster source-profile/EED native projections=" << cells << " wire refusal/retries=" << wireRefusals
              << " name-source refusal/retries=" << sourceRefusals << " class refusal/retries=" << classRefusals
              << " AC1027 whole-source/class refusals=" << ac1027Refusals << '/' << ac1027ClassRefusals << '\n';
    return true;
}

bool standardOutputFramingControls() {
    using namespace dx_standard_output;
    unsigned cells = 0u, truncations = 0u, faults = 0u, profileRefusals = 0u;
    for (const auto version : {DRW::AC1014,DRW::AC1021,DRW::AC1032}) for (const bool binary : {false,true})
      for (const bool legacy : {false,true}) {
        std::ostringstream stream(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer;
        if (binary) writer = std::make_unique<dxfWriterBinary>(&stream); else writer = std::make_unique<dxfWriterAscii>(&stream);
        writer->setClassifierProfile(legacy ? DxfClassifierProfile::LibreCadMasterLegacy : DxfClassifierProfile::StandaloneSafe);
        writer->setVersion(version == DRW::AC1014 ? "AC1014" : version == DRW::AC1021 ? "AC1021" : "AC1032",true);
        writer->setCodePage("ANSI_1252");
        writer->writeString(0,"FOREIGN_FRAME"); writer->writeString(5,"F001"); writer->writeString(330,"C"); writer->writeString(100,"ForeignBody");
        for (const auto code : {106,107,108,109}) writer->writeString(code,"known-width-string");
        writer->writeInt16(1063,17); writer->writeInt64(160,1234567890123LL);
        writer->writeInt32(90,-1); // Unsigned color transport is covered by the live MATERIAL facade below.
        if (legacy) {
            writer->writeString(80,"legacy-string"); writer->writeDouble(240,4.25); writer->writeBool(260,true);
            writer->writeDouble(500,8.5); writer->writeString(1006,"legacy-extended-string");
        }
        const auto prefix = stream.str();
        writer->writeString(0,"XRECORD"); writer->writeString(5,"F010"); writer->writeString(330,"C"); writer->writeString(100,"AcDbXrecord");
        const auto header = stream.str().size();
        if (version > DRW::AC1014) writer->writeInt16(280,0);
        const auto application = stream.str().size();
        writer->writeString(102,"{ordinary-application-text"); writer->writeInt16(280,7); writer->writeString(330,"F222");
        writer->writeString(100,"ordinary-application-subclass"); writer->writeString(1,"application-string1");
        writer->writeString(1001,"APP_FRAME"); writer->writeString(1004,"13A5");
        if (writer->hasWriteError()) return fail("standard framing scratch writer rejected a requested profile field");
        const auto bytes = stream.str();
        DRW_XRecord expected; expected.handle = 0xF010u; expected.parentHandle = 0xCu;
        expected.m_dataEntries = {{102,std::string("{ordinary-application-text")},{280,7},{330,static_cast<std::int64_t>(0xF222u)},
            {100,std::string("ordinary-application-subclass")},{1,std::string("application-string1")}};
        expected.extData.push_back(new DRW_Variant(1001,std::string("APP_FRAME")));
        expected.extData.push_back(new DRW_Variant(1004,std::vector<std::uint8_t>{0x13u,0xA5u}));
        const auto profile = legacy ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy : dxfRW::DxfCompatibilityProfile::StandaloneSafe;
        bool explain = false;
        const auto probe = [&](std::string_view input, bool selected, auto compatibility) {
            const dxfRW::DxfObjectsWriteView view{input,version,binary,"ANSI_1252",compatibility};
            Decoder decoder(view); unsigned seen = 0u;
            auto identity = [](std::uint32_t source, std::uint32_t& actual) { actual = source; return true; };
            const auto visit = [&](const Shape& shape, std::string_view body) {
                if (shape.handle != expected.handle) return true;
                if (++seen != 1u || shape.kind != Family::Xrecord || !shape.complete()) {
                    if (explain) std::cerr << "framing selected shape valid=" << shape.valid << " complete=" << shape.complete() << " self/owner/subclass=" << shape.self << '/' << shape.owner << '/' << shape.subclass << '\n';
                    return false;
                }
                const bool decoded = decoder.decodeRecord<DRW_XRecord>(body,[&](const auto& actual) {
                    std::vector<std::uint32_t> references;
                    const bool same = equal(expected,actual,identity,references);
                    if (explain && !same) std::cerr << "framing XRECORD equality entries=" << actual.m_dataEntries.size() << '/' << expected.m_dataEntries.size()
                        << " extData=" << actual.extData.size() << '/' << expected.extData.size() << '\n';
                    return same;
                });
                if (explain && !decoded) std::cerr << "framing selected decode/comparison refused\n";
                return decoded;
            };
            const bool scanned = selected
                ? inspectSelected(view,[&](std::string_view, std::uint32_t handle) { return handle == expected.handle; },visit)
                : inspect(view,visit);
            if (explain) std::cerr << "framing scan=" << scanned << " selected seen=" << seen << '\n';
            return scanned && seen == 1u;
        };
        if (!probe(bytes,true,profile) || !probe(bytes,false,profile)) {
            explain = true; (void)probe(bytes,true,profile);
            return fail("standard raw framing changed profile widths or XRECORD application scope version="
                + std::to_string(version) + " binary=" + std::to_string(binary) + " legacy=" + std::to_string(legacy));
        }
        ++cells;
        for (std::size_t cut = 0u; cut < bytes.size(); ++cut) {
            if (probe(std::string_view(bytes).substr(0u,cut),true,profile)) return fail("standard raw framing accepted truncated selected fields");
            ++truncations;
        }
        std::vector<std::string> malformed;
        malformed.push_back(bytes + bytes.substr(prefix.size())); // Duplicate selected identity.
        if (version > DRW::AC1014) { auto missing = bytes; missing.erase(header,application - header); malformed.push_back(std::move(missing)); }
        auto changed = bytes;
        const auto self = binary ? std::string("F010\0",5) : std::string("F010\n");
        const auto at = changed.find(self,prefix.size());
        if (at == std::string::npos) return fail("standard framing fault lacks selected self field");
        changed[at + 3u] = '1'; malformed.push_back(std::move(changed));
        auto marker = bytes;
        std::string unbalanced;
        if (binary) { unbalanced.push_back(102); unbalanced.push_back(0); unbalanced += "}"; unbalanced.push_back(0); }
        else unbalanced = "102\n}\n";
        const auto subclass = binary ? std::string("AcDbXrecord\0",12) : std::string("AcDbXrecord\n");
        const auto classAt = marker.find(subclass,prefix.size());
        if (classAt == std::string::npos) return fail("standard framing fault lacks subclass");
        const auto classCode = binary ? classAt - 2u : marker.rfind("100\n",classAt);
        if (classCode == std::string::npos) return fail("standard framing fault lacks subclass code");
        marker.insert(classCode,unbalanced); malformed.push_back(std::move(marker));
        for (const auto& bad : malformed) {
            if (probe(bad,true,profile) || !probe(bytes,true,profile)) return fail("standard malformed selected record qualified or failed restored-byte retry");
            ++faults;
        }
        if (binary && legacy) {
            if (probe(bytes,true,dxfRW::DxfCompatibilityProfile::StandaloneSafe)) return fail("standard framing guessed unknown standalone binary field widths");
            ++profileRefusals;
        }
        if (probe(bytes,true,static_cast<dxfRW::DxfCompatibilityProfile>(99))) return fail("standard framing accepted unknown compatibility profile");
        ++profileRefusals;
    }
    if (cells != 12u || faults != 44u || profileRefusals != 15u || truncations == 0u) return fail("standard framing controls skipped a case");
    std::cout << "Standard framing profile cells=" << cells << " truncations=" << truncations << " selected faults/restoration=" << faults
        << " unknown profile/width refusals=" << profileRefusals << '\n';
    return true;
}

bool rasterObserverProfiles(bool faultsOnly = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-raster-profiles-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("raster profile scratch directory failed");
    }
    if (directory.empty()) return fail("raster profile scratch directory exhausted");
    const auto path = directory / "profile.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    class Direct final : public dx_iface {
    public:
        std::function<void()> afterObjects, beforeFinalize, headerPolicy;
        void writeHeader(DRW_Header& header) override { header.vars.clear(); if (headerPolicy) headerPolicy(); }
        void writeEntities() override {
            for (const auto* image : cData->images) {
                auto output = *image;
                (void)dxfW->writeImage(&output,image->path,image->sourceImportGeneration,image->ref);
            }
            auto output = entity; (void)dxfW->writeRawDxfEntity(&output,0x1Fu);
        }
        void writeObjects() override {
            (void)dxfW->writeXRecord(&record); (void)dxfW->writeRawDxfObject(&object);
            if (afterObjects) afterObjects();
        }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
        DRW_XRecord record;
        DRW_RawDxfObject object, entity;
    };
    class Readback final : public dx_iface {
    public:
        void addDictionary(const DRW_Dictionary& record) override { dictionaries.push_back(record); }
        void addNamedObjectDictionary(const DRW_Dictionary& record) override { dictionaries.push_back(record); }
        void addXRecord(const DRW_XRecord& record) override { records.push_back(record); }
        void addRawDxfObject(const DRW_RawDxfObject& record) override { if (record.name == "PROFILE_RAW_OBJECT") objects.push_back(record); }
        void addRawDxfEntity(const DRW_RawDxfObject& record) override { if (record.name == "PROFILE_RAW_ENTITY") entities.push_back(record); }
        void addRawDxfSection(const DRW_RawDxfSection& section) override { if (section.m_name == "PROFILE_SECTION") sections.push_back(section); }
        std::vector<DRW_Dictionary> dictionaries;
        std::vector<DRW_XRecord> records;
        std::vector<DRW_RawDxfObject> objects, entities;
        std::vector<DRW_RawDxfSection> sections;
    };
    unsigned cells = 0u, viewRetries = 0u, fieldRetries = 0u, lateRetries = 0u, entityRetries = 0u, policyCells = 0u;
    for (const auto version : {DRW::AC1015,DRW::AC1021,DRW::AC1032}) for (const bool binary : {false,true})
      for (const bool legacy : {false,true}) for (unsigned kind = 0u; kind != 3u; ++kind) {
        if (faultsOnly && version != DRW::AC1032) continue;
        dx_data data; Direct direct; direct.cData = &data; direct.currentBlock = data.mBlock;
        data.hasNamedObjectDictionary = true; data.namedObjectDictionary.handle = 0xA000u;
        DRW_Dictionary* root = &data.namedObjectDictionary;
        if (kind) {
            root->m_entries = {{kind == 1u ? "ACAD_GROUP" : "ACAD_IMAGE_DICT",0xA010u}};
            DRW_Dictionary child; child.handle = 0xA010u; child.parentHandle = root->handle;
            data.dictionaries.push_back(child); root = &data.dictionaries.back();
        }
        data.namedObjectDictionary.m_entries.push_back({"PROFILE_XRECORD",0xA050u});
        data.namedObjectDictionary.m_entries.push_back({"PROFILE_RAW_OBJECT",0xA060u});
        const auto payload = [legacy](const char* text) {
            std::vector<DRW_Variant> values{{1,std::string(text)}};
            if (legacy) { values.emplace_back(80,std::string("legacy-payload")); values.emplace_back(240,4.25); values.emplace_back(260,1); }
            return values;
        };
        direct.record.handle = 0xA050u; direct.record.parentHandle = 0xA000u; direct.record.m_dataEntries = payload("record-payload");
        direct.object.name = "PROFILE_RAW_OBJECT"; direct.object.handle = 0xA060u; direct.object.parentHandle = 0xCu; direct.object.m_version = version;
        direct.object.groups = {{5,std::string("A060")},{330,std::string("C")},{100,std::string("ProfileRawObject")}};
        const auto objectValues = payload("object-payload"); direct.object.groups.insert(direct.object.groups.end(),objectValues.begin(),objectValues.end());
        direct.entity.name = "PROFILE_RAW_ENTITY"; direct.entity.handle = 0xA070u; direct.entity.parentHandle = 0x1Fu; direct.entity.m_version = version;
        direct.entity.groups = {{5,std::string("A070")},{330,std::string("1F")},{100,std::string("AcDbEntity")},{8,std::string("0")},{100,std::string("ProfileRawEntity")}};
        const auto entityValues = payload("entity-payload"); direct.entity.groups.insert(direct.entity.groups.end(),entityValues.begin(),entityValues.end());
        DRW_RawDxfSection section; section.m_name = "PROFILE_SECTION"; section.m_version = version;
        section.m_groups = {{0,std::string("PROFILE_SECTION_RECORD")}};
        const auto sectionValues = payload("section-payload"); section.m_groups.insert(section.m_groups.end(),sectionValues.begin(),sectionValues.end());
        root->cloning = 2; root->hardOwner = 1;
        std::list<DRW_Variant> metadata{{102,std::string("{PROFILE_META")},{1,std::string("profile-common")}};
        if (legacy) {
            for (const int code : {80,89,150,159,180,209}) metadata.emplace_back(code,std::string("legacy-string"));
            for (const int code : {240,259}) metadata.emplace_back(code,4.25);
            for (const int code : {260,269}) metadata.emplace_back(code,1);
        }
        metadata.emplace_back(102,std::string("}")); root->appData.push_back(metadata);
        std::vector<dxfRW::ImageDefinitionPlanEntry> plan;
        if (kind == 2u) {
            DRW_Image image; image.handle = 0xA030u; image.ref = 0xA020u; image.m_imageDefReactorHandle = 0xA031u;
            image.secPoint = {1,0,0}; image.vVector = {0,1,0}; image.sizeu = 8; image.sizev = 4; direct.addImage(&image);
            DRW_ImageDef definition; definition.handle = image.ref; definition.parentHandle = root->handle;
            definition.name = "profile-image.png"; definition.u = 8; definition.v = 4; definition.up = 0.5; definition.vp = 0.25;
            definition.loaded = 1; definition.resolution = 5; definition.reactorHandles = {image.m_imageDefReactorHandle}; direct.linkImage(&definition);
            DRW_ImageDefinitionReactor reactor; reactor.handle = image.m_imageDefReactorHandle; reactor.parentHandle = image.handle;
            reactor.m_classVersion = 2; direct.addImageDefinitionReactor(reactor);
            root->m_entries = {{"PROFILE_IMAGE",definition.handle}};
            plan.push_back({data.importGeneration,definition.handle,definition,{reactor}});
        }
        dxfRW codec(path.string().c_str()); direct.dxfW = &codec;
        codec.setRootDictEntries({{"PROFILE_XRECORD","A050"},{"PROFILE_RAW_OBJECT","A060"}});
        codec.setRawDxfSections({section});
        for (const auto handle : {0xA050u,0xA060u,0xA070u}) if (!codec.reserveHandle(handle)) return fail("profile companion handle reservation failed");
        codec.setDxfCompatibilityProfile(legacy ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy : dxfRW::DxfCompatibilityProfile::StandaloneSafe);
        std::map<std::uint32_t,std::uint32_t> aliases{{0xA000u,0xCu}};
        if (kind == 1u) aliases.emplace(0xA010u,0xDu);
        codec.setHandleRemap(aliases); codec.setDxfWriteRecordInventoryEnabled(true);
        if (!codec.setImageDefinitionPlan(std::move(plan)) || !codec.setGeneratedDictionarySourceRecords(
                std::make_unique<DRW_Dictionary>(data.namedObjectDictionary),kind == 1u ? std::make_unique<DRW_Dictionary>(*root) : nullptr,
                kind == 2u ? std::make_unique<DRW_Dictionary>(*root) : nullptr,data.importGeneration)) return fail("profile codec source plan setup failed");
        bool objectsSeen = false, fieldApplied = false; unsigned fault = 0u, entityFault = 0u;
        auto activeProfile = codec.dxfCompatibilityProfile(), observedProfile = activeProfile;
        codec.setDxfObjectsWriteInspector([&](auto view) {
            objectsSeen = true;
            observedProfile = view.compatibilityProfile;
            if (view.compatibilityProfile != activeProfile) return false;
            std::string changed;
            if (fault == 1u) view.compatibilityProfile = static_cast<dxfRW::DxfCompatibilityProfile>(99);
            if (fault == 2u) view.compatibilityProfile = dxfRW::DxfCompatibilityProfile::StandaloneSafe;
            if (fault == 3u) {
                changed.assign(view.bytes);
                const auto profile = legacy ? dx_raster_output::Profile::LibreCadMasterLegacy : dx_raster_output::Profile::StandaloneSafe;
                dx_raster_output::Cursor cursor(view.bytes,view.binary,profile); dx_raster_output::Token token;
                while (!cursor.done()) {
                    const auto begin = cursor.position(); if (!cursor.next(token)) return false;
                    if (token.code != 1 || token.text != "profile-common") continue;
                    const auto at = view.binary ? begin + 2u : changed.find('\n',begin) + 1u;
                    changed[at] = 'X'; fieldApplied = true; break;
                }
                if (!fieldApplied) return false;
                view.bytes = changed;
            }
            return (kind != 2u || Access::rasterObjects(direct,view)) && Access::generatedRoots(direct,view);
        });
        if (kind == 2u) codec.setDxfEntitySectionsWriteInspector([&](auto view, auto section) {
            if ((entityFault == 1u && section == "BLOCKS") || (entityFault == 2u && section == "ENTITIES"))
                view.compatibilityProfile = static_cast<dxfRW::DxfCompatibilityProfile>(99);
            return Access::rasterImages(direct,view,section);
        });
        const auto write = [&]() { Access::resetRasterOutput(direct); objectsSeen = false; activeProfile = codec.dxfCompatibilityProfile(); return codec.write(&direct,version,binary); };
        const auto check = [&]() {
            if (!objectsSeen || !Access::generatedRootsFinal(direct,kind == 1u ? 2u : 1u) || (kind == 2u && !Access::rasterFinal(direct,2u))) return false;
            Readback reader; dx_data actual; reader.cData = &actual; reader.currentBlock = actual.mBlock;
            dxfRW input(path.string().c_str()); input.setDxfCompatibilityProfile(legacy
                ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy : dxfRW::DxfCompatibilityProfile::StandaloneSafe);
            if (!input.read(&reader,false)) return false;
            const auto exactPayload = [&](const auto& expected, const auto& values) {
                if (expected.size() != values.size()) return false;
                for (std::size_t n = 0u; n < expected.size(); ++n) {
                    const auto& a = expected[n]; const auto& b = values[n];
                    if (a.code() != b.code() || a.type() != b.type()) return false;
                    if (a.type() == DRW_Variant::STRING) { if (!a.content.s || !b.content.s || *a.content.s != *b.content.s) return false; }
                    else if (a.type() == DRW_Variant::DOUBLE) { if (a.d_val() != b.d_val()) return false; }
                    else if (a.i_val() != b.i_val()) return false;
                }
                return true;
            };
            const auto tail = [](const auto& values, std::size_t count) { return std::vector<DRW_Variant>(values.end() - static_cast<std::ptrdiff_t>(count),values.end()); };
            if (reader.records.size() != 1u || reader.objects.size() != 1u || reader.entities.size() != 1u || reader.sections.size() != 1u
                || reader.objects.front().groups.size() < objectValues.size() || reader.entities.front().groups.size() < entityValues.size()
                || reader.sections.front().m_groups.size() < sectionValues.size()
                || !exactPayload(direct.record.m_dataEntries,reader.records.front().m_dataEntries)
                || !exactPayload(objectValues,tail(reader.objects.front().groups,objectValues.size()))
                || !exactPayload(entityValues,tail(reader.entities.front().groups,entityValues.size()))
                || !exactPayload(sectionValues,tail(reader.sections.front().m_groups,sectionValues.size()))) return false;
            const auto found = std::find_if(reader.dictionaries.begin(),reader.dictionaries.end(),[&](const auto& record) { return record.cloning == 2 && record.hardOwner == 1; });
            if (found == reader.dictionaries.end()) return false;
            const auto group = std::find_if(found->appData.begin(),found->appData.end(),[](const auto& app) {
                return !app.empty() && app.front().c_str() && std::string_view(app.front().c_str()) == "PROFILE_META";
            });
            if (group == found->appData.end() || group->size() != metadata.size()) return false;
            auto expected = metadata.begin();
            for (const auto& value : *group) {
                if (value.code() != expected->code() || value.type() != expected->type()) return false;
                if (value.type() == DRW_Variant::STRING) {
                    const auto text = expected == metadata.begin() ? "PROFILE_META" : *expected->content.s;
                    if (!value.content.s || *value.content.s != text) return false;
                } else if (value.type() == DRW_Variant::DOUBLE) {
                    if (value.d_val() != expected->d_val()) return false;
                } else if (value.i_val() != expected->i_val()) return false;
                ++expected;
            }
            return kind != 2u || (actual.images.size() == 1u && actual.imageDefinitions.size() == 1u && actual.imageDefinitionReactors.size() == 1u
                && actual.imageDefinitions.begin()->second.name == "profile-image.png"
                && actual.images.front()->ref == actual.imageDefinitions.begin()->second.handle
                && actual.images.front()->m_imageDefReactorHandle == actual.imageDefinitionReactors.begin()->second.handle);
        };
        if (!write() || !check()) return fail("real profile observer write/readback refused version=" + std::to_string(version)
                + " binary=" + std::to_string(binary) + " legacy=" + std::to_string(legacy) + " kind=" + std::to_string(kind)
                + " objectsSeen=" + std::to_string(objectsSeen));
        if (!faultsOnly) {
            const auto admitted = codec.dxfCompatibilityProfile();
            const auto future = legacy ? dxfRW::DxfCompatibilityProfile::StandaloneSafe : dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy;
            direct.headerPolicy = [&]() { codec.setDxfCompatibilityProfile(future); };
            const bool wrote = write(), checked = wrote && check();
            if (!wrote || !checked || codec.dxfCompatibilityProfile() != future)
                return fail("observer profile changed inside admitted write version=" + std::to_string(version) + " binary=" + std::to_string(binary)
                    + " legacy=" + std::to_string(legacy) + " kind=" + std::to_string(kind) + " wrote=" + std::to_string(wrote)
                    + " readback=" + std::to_string(checked) + " objectsSeen=" + std::to_string(objectsSeen)
                    + " expected=" + std::to_string(static_cast<int>(activeProfile)) + " observed=" + std::to_string(static_cast<int>(observedProfile)));
            direct.headerPolicy = {}; codec.setDxfCompatibilityProfile(admitted); ++policyCells;
        }
        if (faultsOnly) {
            const auto refused = [&]() {
                const std::string sentinel = "RASTER_PROFILE_ATOMIC_DESTINATION";
                { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
                const bool wrote = write(); std::ifstream prior(path,std::ios::binary);
                return !wrote && std::string((std::istreambuf_iterator<char>(prior)),{}) == sentinel;
            };
            for (const auto mode : {1u,2u,3u}) {
                if (mode == 2u && !legacy) continue; // Common widths can agree across profiles.
                fault = mode; fieldApplied = false; const bool failed = refused(); fault = 0u;
                if (!failed || (mode == 3u && !fieldApplied) || !write() || !check()) return fail("profile view/field refusal-restored same-codec readback failed");
                if (mode == 3u) ++fieldRetries; else ++viewRetries;
            }
            const auto original = *root;
            for (const bool final : {false,true}) {
                const auto edit = [&]() { auto field = std::next(root->appData.front().begin()); field->addString(1,"late-profile-common"); };
                if (final) direct.beforeFinalize = edit; else direct.afterObjects = edit;
                const bool failed = refused(); direct.beforeFinalize = {}; direct.afterObjects = {}; *root = original;
                if (!failed || !write() || !check()) return fail("profile late-source refusal-restored same-codec retry failed");
                ++lateRetries;
            }
            if (kind == 2u) for (entityFault = 1u; entityFault != 3u; ++entityFault) {
                const bool failed = refused(); const auto saved = entityFault; entityFault = 0u;
                if (!failed || !write() || !check()) return fail("entity observer unknown-profile refusal-restored same-codec retry failed");
                entityFault = saved; ++entityRetries;
            }
        }
        ++cells; direct.dxfW = nullptr;
    }
    if (cells != (faultsOnly ? 12u : 36u) || policyCells != (faultsOnly ? 0u : 36u) || viewRetries != (faultsOnly ? 18u : 0u) || fieldRetries != (faultsOnly ? 12u : 0u)
        || lateRetries != (faultsOnly ? 24u : 0u) || entityRetries != (faultsOnly ? 8u : 0u)) return fail("profile observer matrix skipped a cell");
    std::cout << "Actual public codec observer profile cells=" << cells << " view retries=" << viewRetries << " field retries=" << fieldRetries
        << " late-source retries=" << lateRetries << " entity-profile retries=" << entityRetries << " snapped/future-policy cells=" << policyCells << '\n';
    return true;
}

bool rasterFiniteRealControls() {
    const std::vector<std::pair<std::string,double>> values{{"0",0.0},{"-0",-0.0},{" \t+1.25",1.25},{".5",0.5},{"-.5",-0.5},{"1.",1.0},
        {"1.0 ",1.0},{" \t+1.25 \t",1.25},{"\v\f -0 \r",-0.0},
        {"2.2250738585072014e-308",(std::numeric_limits<double>::min)()},{"-2.2250738585072014e-308",-(std::numeric_limits<double>::min)()},
        {"1.7976931348623157e+308",(std::numeric_limits<double>::max)()},{"-1.7976931348623157e+308",-(std::numeric_limits<double>::max)()},
        {"4.9406564584124654e-324",std::numeric_limits<double>::denorm_min()},{"-4.9406564584124654e-324",-std::numeric_limits<double>::denorm_min()}};
    unsigned cells = 0u, malformed = 0u, nonfinite = 0u, truncated = 0u;
    const auto word = [](std::string& bytes, std::uint64_t value, unsigned count) {
        for (unsigned n = 0u; n < count; ++n) bytes.push_back(static_cast<char>((value >> (8u * n)) & 255u));
    };
    for (const int code : {18,38,40,1040}) for (const auto& value : values) for (const bool binary : {false,true}) {
        std::string first;
        if (binary) { std::uint64_t bits = 0u; std::memcpy(&bits,&value.second,sizeof(bits)); word(first,code,2u); word(first,bits,8u); }
        else first = std::to_string(code) + "\n" + value.first + "\n";
        const auto suffix = binary ? std::string("\0\0DICTIONARY\0",13u) : std::string("0\nDICTIONARY\n");
        const auto bytes = first + suffix;
        dx_raster_output::Cursor cursor(bytes,binary); dx_raster_output::Token token;
        if (!cursor.next(token) || token.code != code || token.type != dx_raster_output::Kind::Double
            || std::memcmp(&token.real,&value.second,sizeof(double)) != 0 || cursor.position() != first.size()
            || !cursor.next(token) || token.code != 0 || token.text != "DICTIONARY" || !cursor.done()) return fail("independent finite-real exact-bit/span control failed");
        for (std::size_t n = 0u; n < first.size(); ++n) {
            dx_raster_output::Cursor partial(std::string_view(first).substr(0,n),binary);
            if (partial.next(token)) return fail("independent finite-real partial token was accepted");
            ++truncated;
        }
        ++cells;
    }
    const std::vector<std::string> invalid{"","+","-",".","+.","--1","+-1","1.0 x","1. 0","1e 2"," \t ","1x","4.9406564584124654e-324x", "4.9406564584124654e-324e+",
        "4.9406564584124654e-324-1","4.9406564584124654e-324.1","4.9406564584124654e-324e1","1e","1e+","1e-","nan","NaN","inf","infinity","+INF","-INF",
        "1e309","-1e309","1e-9999","-1e-9999",std::string(129u,'0'),std::string("1\0junk",6u)};
    for (const auto& value : invalid) {
        const auto bytes = std::string("40\n") + value + "\n";
        dx_raster_output::Cursor cursor(bytes,false); dx_raster_output::Token token;
        if (cursor.next(token)) return fail("independent finite-real observer accepted malformed, overflowing or underflow-to-zero input");
        ++malformed;
    }
    for (const int code : {18,38,40,1040}) for (const auto bits : {UINT64_C(0x7ff0000000000000),UINT64_C(0xfff0000000000000),UINT64_C(0x7ff8000000000001)}) {
        std::string bytes; word(bytes,code,2u); word(bytes,bits,8u);
        dx_raster_output::Cursor cursor(bytes,true); dx_raster_output::Token token;
        if (cursor.next(token)) return fail("independent finite-real observer accepted nonfinite binary bits");
        ++nonfinite;
    }
    if (cells != 120u || malformed != 32u || nonfinite != 12u || truncated == 0u) return fail("independent finite-real matrix skipped a case");
    std::cout << "Independent finite-real cells=" << cells << " malformed ASCII refusals=" << malformed << " nonfinite binary refusals=" << nonfinite
        << " partial-token refusals=" << truncated << '\n';
    return true;
}

bool rasterProfileTokenControls() {
    using Profile = dx_raster_output::Profile;
    unsigned strings = 0u, doubles = 0u, booleans = 0u, standalone = 0u, invalid = 0u, truncated = 0u;
    const auto word = [](std::string& bytes, std::uint64_t value, unsigned width) {
        for (unsigned n = 0u; n < width; ++n) bytes.push_back(static_cast<char>((value >> (8u * n)) & 255u));
    };
    const auto verify = [&](int code, const std::string& first, bool binary, const auto& check) {
        const auto suffix = binary ? std::string("\0\0DICTIONARY\0",13u) : std::string("0\nDICTIONARY\n");
        const auto bytes = first + suffix;
        dx_raster_output::Cursor cursor(bytes,binary,Profile::LibreCadMasterLegacy); dx_raster_output::Token token;
        if (!cursor.next(token) || token.code != code || !check(token) || cursor.position() != first.size()
            || !cursor.next(token) || token.code != 0 || token.text != "DICTIONARY" || !cursor.done()) return false;
        for (std::size_t n = 0u; n < first.size(); ++n) {
            dx_raster_output::Cursor partial(std::string_view(first).substr(0,n),binary,Profile::LibreCadMasterLegacy);
            if (partial.next(token)) return false;
            ++truncated;
        }
        if (binary) {
            dx_raster_output::Cursor safe(bytes,true);
            if (safe.next(token)) return false;
            ++standalone;
        }
        return true;
    };
    // These explicit compatibility widths are hand-encoded independently.
    // A positive transport cell is not a schema/native support receipt.
    for (const bool binary : {false,true}) {
        for (const auto& range : {std::pair<int,int>{80,89},{150,159},{180,209},{1006,1008}})
          for (int code = range.first; code <= range.second; ++code) for (const auto* text : {"","profile-string","caf\xC3\xA9"}) {
            std::string first;
            if (binary) { word(first,code,2u); first += text; first.push_back('\0'); }
            else first = std::to_string(code) + "\n" + text + "\n";
            if (!verify(code,first,binary,[&](const auto& token) { return token.type == dx_raster_output::Kind::Text && token.text == text; }))
                return fail("independent legacy string width/span control failed");
            ++strings;
        }
        for (const auto& range : {std::pair<int,int>{240,259},{482,998},{1009,1009}})
          for (int code = range.first; code <= range.second; ++code) for (const bool negativeZero : {false,true}) {
            const std::uint64_t bits = negativeZero ? UINT64_C(0x8000000000000000) : UINT64_C(0x4011000000000000);
            std::string first;
            if (binary) { word(first,code,2u); word(first,bits,8u); }
            else first = std::to_string(code) + "\n" + (negativeZero ? "-0.0\n" : "4.25\n");
            if (!verify(code,first,binary,[&](const auto& token) {
                    std::uint64_t actual = 0u; std::memcpy(&actual,&token.real,sizeof(actual));
                    return token.type == dx_raster_output::Kind::Double && actual == bits;
                })) return fail("independent legacy double width/bits/span control failed");
            ++doubles;
        }
        for (int code = 260; code <= 269; ++code) for (const unsigned value : {0u,1u,255u}) {
            std::string first;
            if (binary) { word(first,code,2u); word(first,value,1u); }
            else first = std::to_string(code) + "\n" + std::to_string(value) + "\n";
            if (!verify(code,first,binary,[&](const auto& token) { return token.type == dx_raster_output::Kind::Integer && token.number == value; }))
                return fail("independent legacy Boolean transport was widened or truthiness-normalized");
            ++booleans;
        }
        // The pinned bundled reader's adjacent 1008 string and 1009 double
        // must leave the following record marker aligned in both transports.
        // StandaloneSafe keeps its prior opaque-ASCII/binary-refusal policy.
        std::string adjacent, numeric;
        if (binary) {
            word(adjacent,1008u,2u); adjacent += "x"; adjacent.push_back('\0');
            word(numeric,1009u,2u); word(numeric,UINT64_C(0x4011000000000000),8u);
            adjacent += numeric; adjacent += std::string("\0\0DICTIONARY\0",13u);
        } else {
            numeric = "1009\n4.25\n";
            adjacent = "1008\nx\n" + numeric + "0\nDICTIONARY\n";
        }
        dx_raster_output::Cursor boundary(adjacent,binary,Profile::LibreCadMasterLegacy);
        dx_raster_output::Token boundaryToken;
        if (!boundary.next(boundaryToken) || boundaryToken.code != 1008
            || boundaryToken.type != dx_raster_output::Kind::Text || boundaryToken.text != "x"
            || !boundary.next(boundaryToken) || boundaryToken.code != 1009
            || boundaryToken.type != dx_raster_output::Kind::Double || boundaryToken.real != 4.25
            || !boundary.next(boundaryToken) || boundaryToken.code != 0
            || boundaryToken.text != "DICTIONARY" || !boundary.done())
            return fail("legacy 1008/1009 adjacent token alignment failed");
        dx_raster_output::Cursor safeNumeric(numeric,binary,Profile::StandaloneSafe);
        if (binary ? safeNumeric.next(boundaryToken)
                   : (!safeNumeric.next(boundaryToken) || boundaryToken.code != 1009
                      || boundaryToken.type != dx_raster_output::Kind::Text || boundaryToken.text != "4.25"
                      || !safeNumeric.done()))
            return fail("standalone 1009 transport policy changed");
        for (const auto profile : {Profile::Invalid,static_cast<Profile>(99)}) {
            const auto bytes = binary ? std::string("\0\0DICTIONARY\0",13u) : std::string("0\nDICTIONARY\n");
            dx_raster_output::Cursor cursor(bytes,binary,profile); dx_raster_output::Token token; bool visited = false;
            if (cursor.next(token) || dx_raster_output::inspect(bytes,binary,[&](auto, auto, auto) { visited = true; return true; },profile)
                || dx_raster_output::inspect({},binary,[](auto, auto, auto) { return true; },profile) || visited)
                return fail("independent observer accepted an invalid profile or invoked its visitor");
            ++invalid;
        }
    }
    if (strings != 318u || doubles != 2152u || booleans != 60u || standalone != 1265u || invalid != 4u || truncated == 0u)
        return fail("independent profile token matrix skipped a cell");
    std::cout << "Independent legacy string cells=" << strings << " double cells=" << doubles << " Boolean transport cells=" << booleans
        << " standalone binary refusals=" << standalone << " invalid-profile cells=" << invalid << " partial-token refusals=" << truncated << '\n';
    return true;
}

bool rasterTokenWidthControls() {
    unsigned strings = 0u, shorts = 0u, truncations = 0u, unknowns = 0u;
    const auto field = [](int code, std::string_view text, bool binary) {
        if (!binary) return std::to_string(code) + "\n" + std::string(text) + "\n";
        std::string bytes; bytes.push_back(static_cast<char>(code & 255)); bytes.push_back(static_cast<char>((code >> 8) & 255));
        bytes.append(text.data(),text.size()); bytes.push_back('\0'); return bytes;
    };
    const auto truncated = [&](const std::string& bytes, bool binary) {
        for (std::size_t n = 0u; n < bytes.size(); ++n) {
            dx_raster_output::Cursor cursor(std::string_view(bytes).substr(0,n),binary); dx_raster_output::Token token;
            if (cursor.next(token)) return false;
            ++truncations;
        }
        return true;
    };
    // Independently hand-encode the exact transport and expected spans. The
    // production reader, writer and classifier are not the oracle here.
    for (const bool binary : {false,true}) for (int code = 100; code <= 109; ++code)
      for (const auto* value : {"","{literal } 1001","caf\xC3\xA9 string"}) {
        const auto first = field(code,value,binary), bytes = first + field(0,"DICTIONARY",binary);
        dx_raster_output::Cursor cursor(bytes,binary); dx_raster_output::Token token;
        if (!cursor.next(token) || token.code != code || token.type != dx_raster_output::Kind::Text || token.text != value
            || cursor.position() != first.size() || !cursor.next(token) || token.code != 0 || token.text != "DICTIONARY" || !cursor.done()
            || !truncated(first,binary)) return fail("independent string token width/span/truncation control failed");
        ++strings;
    }
    for (const bool binary : {false,true}) for (int code = 1060; code <= 1070; ++code) for (const int value : {-32768,-1,0,32767}) {
        std::string first;
        if (binary) {
            for (const auto word : {static_cast<unsigned>(code),static_cast<unsigned>(value) & 65535u}) {
                first.push_back(static_cast<char>(word & 255u)); first.push_back(static_cast<char>(word >> 8u));
            }
        } else first = field(code,std::to_string(value),false);
        const auto bytes = first + field(0,"DICTIONARY",binary);
        dx_raster_output::Cursor cursor(bytes,binary); dx_raster_output::Token token;
        if (!cursor.next(token) || token.code != code || token.type != dx_raster_output::Kind::Integer || token.number != value
            || cursor.position() != first.size() || !cursor.next(token) || token.code != 0 || token.text != "DICTIONARY" || !cursor.done()
            || !truncated(first,binary)) return fail("independent short token width/span/truncation control failed");
        ++shorts;
    }
    for (const int code : {80,89,150,159,180,209,240,259,260,269,482,998,1006,1009,1072,65535}) {
        const auto bytes = field(code,"opaque",true) + field(0,"DICTIONARY",true);
        dx_raster_output::Cursor cursor(bytes,true); dx_raster_output::Token token;
        if (cursor.next(token) || dx_raster_output::kind(code) != dx_raster_output::Kind::Invalid)
            return fail("independent standalone observer guessed an unassigned binary width");
        ++unknowns;
    }
    if (strings != 60u || shorts != 88u || unknowns != 16u || truncations == 0u) return fail("independent width controls skipped a cell");
    std::cout << "Independent string width cells=" << strings << " short width cells=" << shorts << " partial-token refusals=" << truncations
        << " unknown binary width refusals=" << unknowns << '\n';
    return true;
}

bool rootedXrecordStringWidths(bool faultsOnly = false) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-rooted-xrecord-widths-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("rooted XRECORD width scratch directory failed");
    }
    if (directory.empty()) return fail("rooted XRECORD width scratch directory exhausted");
    const auto source = directory / "source.dxf", target = directory / "target.dxf";
    struct Cleanup { std::filesystem::path a, b, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(a,error); std::filesystem::remove(b,error); std::filesystem::remove(directory,error);
    } } cleanup{source,target,directory};
    class Author final : public dx_iface {
    public:
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeEntities() override {
            if (!withImage) return;
            DRW_Image image; image.basePoint = {1,2,3}; image.secPoint = {0.5,0,0}; image.vVector = {0,0.25,0};
            image.sizeu = 8; image.sizev = 4;
            imageWrote = dxfW->writeImage(&image,"string-widths.png") != nullptr;
        }
        void writeObjects() override { wrote = dxfW->writeXRecord(&record); }
        DRW_XRecord record;
        bool wrote{false}, withImage{false}, imageWrote{false};
    } author;
    dx_data storage; author.cData = &storage; author.currentBlock = storage.mBlock;
    author.record.handle = 0xA010u; author.record.parentHandle = 0xCu;
    for (const int code : {103,104,106,107,108,109}) for (const auto* value : {"","literal {string}","caf\xC3\xA9 string"})
        author.record.m_dataEntries.emplace_back(code,std::string(value));
    author.record.m_dataEntries.emplace_back(1,std::string("after-string-widths"));
    const auto check = [&](const dx_data& data) {
        if (!data.hasNamedObjectDictionary || data.xRecords.size() != 1u) return false;
        const auto& record = data.xRecords.front();
        const auto root = std::find_if(data.namedObjectDictionary.m_entries.begin(),data.namedObjectDictionary.m_entries.end(),
            [](const auto& entry) { return entry.m_name == "STRING_WIDTHS"; });
        if (root == data.namedObjectDictionary.m_entries.end() || root->m_handle != record.handle
            || record.parentHandle != data.namedObjectDictionary.handle || !record.appData.empty()
            || !record.reactorHandles.empty() || record.xDictHandle || record.m_dataEntries.size() != author.record.m_dataEntries.size()) return false;
        for (std::size_t n = 0u; n < record.m_dataEntries.size(); ++n) {
            const auto& expected = author.record.m_dataEntries[n]; const auto& actual = record.m_dataEntries[n];
            if (actual.type() != DRW_Variant::STRING || actual.code() != expected.code() || !actual.content.s || *actual.content.s != *expected.content.s) return false;
        }
        if (data.mBlock->ent.size() != (author.withImage ? 1u : 0u)) return false;
        if (author.withImage) {
            const auto* image = dynamic_cast<const dx_ifaceImg*>(data.mBlock->ent.front());
            if (!image || image->path != "string-widths.png" || image->sizeu != 8.0 || image->sizev != 4.0
                || image->basePoint.x != 1 || image->basePoint.y != 2 || image->basePoint.z != 3
                || image->secPoint.x != 0.5 || image->vVector.y != 0.25 || !image->ref || !image->m_imageDefReactorHandle
                || !data.findImageDefinition(image->sourceImportGeneration,image->ref)) return false;
        }
        return true;
    };
    class Exporter final : public dx_iface {
    public:
        std::function<void()> afterObjects, beforeFinalize;
        void writeObjects() override { dx_iface::writeObjects(); if (afterObjects) afterObjects(); }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
    };
    unsigned sources = 0u, exports = 0u, reexports = 0u, lateRetries = 0u, sourceRetries = 0u, budgetRetries = 0u;
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool sourceBinary : {false,true}) {
        if (faultsOnly && version != DRW::AC1032) continue;
        author.withImage = sourceBinary; author.imageWrote = false;
        dxfRW codec(source.string().c_str()); author.dxfW = &codec;
        DRW_Dictionary nod; nod.handle = 0xCu; nod.m_entries = {{"STRING_WIDTHS",author.record.handle}};
        codec.setRootDictEntries({{"STRING_WIDTHS","A010"}});
        if (!codec.reserveHandle(author.record.handle) || !codec.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(nod),nullptr)
            || !codec.write(&author,version,sourceBinary) || !author.wrote || (author.withImage && !author.imageWrote)) return fail("public rooted XRECORD source writer failed");
        author.dxfW = nullptr;
        dx_data data; dx_iface importer;
        if (!importer.fileImport(source.string(),&data,false) || !check(data)) return fail("public rooted XRECORD source import/value/owner check failed");
        ++sources;
        Exporter exporter;
        if (faultsOnly) {
            const auto original = data.xRecords.front();
            const auto originalGeneration = data.importGeneration;
            const auto originalVersion = data.sourceVersion;
            const auto restore = [&]() {
                data.xRecords.clear(); data.xRecords.push_back(original);
                data.importGeneration = originalGeneration; data.sourceVersion = originalVersion;
            };
            const auto write = [&](bool binary) { return exporter.fileExport(target.string(),DRW::AC1032,binary,&data,false,true); };
            const auto refused = [&](bool binary) {
                const std::string sentinel = "ROOTED_XRECORD_STRING_WIDTH_ATOMIC_DESTINATION";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const bool wrote = write(binary); std::ifstream prior(target,std::ios::binary);
                return !wrote && std::string((std::istreambuf_iterator<char>(prior)),{}) == sentinel;
            };
            const auto retry = [&](bool binary) {
                if (!write(binary)) return false;
                dx_data actual; dx_iface reader;
                return reader.fileImport(target.string(),&actual,false) && check(actual) && check(data);
            };
            for (const bool binary : {false,true}) {
                for (unsigned mode = 0u; mode != 10u; ++mode) for (const bool final : {false,true}) {
                    const auto edit = [&]() {
                        switch (mode) {
                        case 0u: data.xRecords.front().m_dataEntries.front().addString(103,"late-replaced-string"); break;
                        case 1u: data.xRecords.front().m_dataEntries.emplace_back(109,std::string("late-new-string")); break;
                        case 2u: data.xRecords.clear(); break;
                        case 3u: data.xRecords.push_back(data.xRecords.front()); break;
                        case 4u: ++data.xRecords.front().handle; break;
                        case 5u: ++data.xRecords.front().parentHandle; break;
                        case 6u: ++data.xRecords.front().m_cloning; break;
                        case 7u: data.xRecords.front().m_values.front().addString(103,"late-mirror-string"); break;
                        case 8u: ++data.importGeneration; break;
                        case 9u: data.sourceVersion = DRW::AC1015; break;
                        }
                    };
                    if (final) exporter.beforeFinalize = edit; else exporter.afterObjects = edit;
                    if (!refused(binary)) return fail("rooted XRECORD late string edit escaped atomic source checks mode=" + std::to_string(mode));
                    exporter.beforeFinalize = {}; exporter.afterObjects = {}; restore();
                    if (!retry(binary)) return fail("rooted XRECORD restored string source did not retry");
                    ++lateRetries;
                }
                for (const int code : {103,104,106,107,108,109}) {
                    const auto selected = std::find_if(data.xRecords.front().m_dataEntries.begin(),data.xRecords.front().m_dataEntries.end(),
                        [&](const auto& field) { return field.code() == code; });
                    if (selected == data.xRecords.front().m_dataEntries.end()) return fail("rooted XRECORD string source fault lacks field");
                    selected->addInt(code,7);
                    if (!refused(binary)) return fail("rooted XRECORD wrong string variant was not refused atomically");
                    data.xRecords.front() = original;
                    if (!retry(binary)) return fail("rooted XRECORD corrected variant did not retry");
                    ++sourceRetries;
                }
                std::size_t retained = 0u;
                exporter.afterObjects = [&]() { retained = DxIfaceStandardDwgCaptureTestAccess::xrecordWriteSourceBytes(exporter); };
                if (!retry(binary) || retained == 0u) return fail("selected XRECORD snapshot exact budget premise failed");
                exporter.afterObjects = {};
                for (const auto cap : {std::size_t(0),retained - 1u}) {
                    DxIfaceStandardDwgCaptureTestAccess::xrecordWriteSourceLimit(exporter,cap);
                    if (!refused(binary)) return fail("selected XRECORD snapshot under-budget source was published");
                    DxIfaceStandardDwgCaptureTestAccess::xrecordWriteSourceLimit(exporter,retained);
                    if (!retry(binary)) return fail("selected XRECORD snapshot exact-budget retry failed");
                    ++budgetRetries;
                }
                DxIfaceStandardDwgCaptureTestAccess::xrecordWriteSourceLimit(exporter,dx_iface::ImageDefinitionCaptureMaxRetainedBytes);
            }
            continue;
        }
        for (const auto targetVersion : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false,true}) {
            if (!exporter.fileExport(target.string(),targetVersion,binary,&data,false,true))
                return fail("rooted XRECORD facade width export refused source=" + std::to_string(version) + " sourceBinary=" + std::to_string(sourceBinary)
                    + " target=" + std::to_string(targetVersion) + " binary=" + std::to_string(binary));
            if (author.withImage && !DxIfaceStandardDwgCaptureTestAccess::rasterFinal(exporter,2u))
                return fail("rooted XRECORD string widths bypassed exact IMAGEDEF/reactor output proof");
            dx_data first; dx_iface reader;
            if (!reader.fileImport(target.string(),&first,false) || !check(first)) return fail("rooted XRECORD facade width readback failed");
            ++exports;
            if (!exporter.fileExport(target.string(),targetVersion,!binary,&first,false,true)) return fail("actual imported XRECORD cross-encoding reexport refused");
            dx_data second;
            if (!reader.fileImport(target.string(),&second,false) || !check(second) || !check(data)) return fail("rooted XRECORD reexport changed fields, owners or original source");
            ++reexports;
        }
    }
    if (sources != (faultsOnly ? 2u : 12u) || exports != (faultsOnly ? 0u : 144u) || reexports != (faultsOnly ? 0u : 144u)
        || lateRetries != (faultsOnly ? 80u : 0u) || sourceRetries != (faultsOnly ? 24u : 0u) || budgetRetries != (faultsOnly ? 8u : 0u)) return fail("rooted XRECORD width matrix skipped a cell");
    std::cout << "Rooted XRECORD string sources=" << sources << " facade exports=" << exports << " actual-import reexports=" << reexports
        << " late-source retries=" << lateRetries << " source-variant retries=" << sourceRetries << " snapshot-budget retries=" << budgetRetries << '\n';
    return true;
}

// The branched source exercises XRECORD root relocation. Remove the writer's
// default plot-style graph as a unit before relocating that source root.
bool omitBranchedXrecordFixturePlotStyle(std::string& bytes, std::size_t prefix, bool binary) {
    using namespace dx_raster_output;
    Cursor cursor(std::string_view(bytes).substr(prefix),binary);
    std::vector<std::pair<std::size_t,std::size_t>> omissions;
    std::string_view section, record;
    std::size_t recordStart = prefix;
    bool removeRecord = false, root = false;
    unsigned classes = 0u, dictionary = 0u, placeholder = 0u, layers = 0u, rootEntries = 0u;
    Token token;
    while (!cursor.done()) {
        const auto start = prefix + cursor.position();
        if (!cursor.next(token)) return false;
        if (token.type != Kind::Text) continue;
        if (token.code == 0) {
            if (removeRecord) omissions.emplace_back(recordStart,start);
            record = token.text;
            recordStart = start;
            removeRecord = root = false;
            if (record == "ENDSEC") section = {};
        } else if (record == "SECTION" && token.code == 2) {
            section = token.text;
        } else if (section == "CLASSES" && record == "CLASS" && token.code == 1
            && (token.text == "ACDBDICTIONARYWDFLT" || token.text == "ACDBPLACEHOLDER")) {
            removeRecord = true;
            ++classes;
        } else if (section == "TABLES" && record == "LAYER" && token.code == 390 && token.text == "F") {
            omissions.emplace_back(start,prefix + cursor.position());
            ++layers;
        } else if (section == "OBJECTS" && token.code == 5) {
            root = record == "DICTIONARY" && token.text == "C";
            if (record == "ACDBDICTIONARYWDFLT" && token.text == "E") {
                removeRecord = true;
                ++dictionary;
            }
            if (record == "ACDBPLACEHOLDER" && token.text == "F") {
                removeRecord = true;
                ++placeholder;
            }
        } else if (root && token.code == 3 && token.text == "ACAD_PLOTSTYLENAME") {
            if (!cursor.next(token) || token.code != 350 || token.type != Kind::Text || token.text != "E") return false;
            omissions.emplace_back(start,prefix + cursor.position());
            ++rootEntries;
        }
    }
    if (removeRecord || classes != 2u || dictionary != 1u || placeholder != 1u || layers != 1u || rootEntries != 1u) return false;
    for (auto omission = omissions.rbegin(); omission != omissions.rend(); ++omission)
        bytes.erase(omission->first,omission->second - omission->first);
    return true;
}

template <typename FindDictionary>
bool multipleSelectedXrecordsCheck(const dx_data& data, bool original,
                                   bool branches,
                                   FindDictionary&& dictionary) {
    const bool nativeSource = original && data.sourceFormat == dx_source_format::DWG;
    const auto common = [&](const DRW_TableEntry& value, std::uint32_t reactor) {
        if (!value.extData.empty() || value.xDictHandle || value.hasDataStorageBinaryData()) return false;
        if (!branches) return value.appData.empty() && value.reactorHandles.empty();
        if (value.reactorHandles != std::vector<std::uint32_t>{reactor}) return false;
        if (nativeSource) return value.appData.empty() && value.reactorCount() == 1;
        if (value.appData.size() != 1u || value.appData.front().size() != 3u) return false;
        const auto& group = value.appData.front();
        auto field = group.begin();
        if (field->code() != 102 || field->type() != DRW_Variant::STRING || !field->content.s || *field->content.s != "ACAD_REACTORS") return false;
        ++field;
        if (field->code() != 330 || field->type() != DRW_Variant::STRING || !field->content.s) return false;
        std::uint32_t handle = 0u;
        const auto& text = *field->content.s;
        const auto parsed = std::from_chars(text.data(),text.data() + text.size(),handle,16);
        if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || handle != reactor) return false;
        ++field;
        return field->code() == 102 && field->type() == DRW_Variant::STRING && field->content.s && *field->content.s == "}";
    };
    const auto owner = dictionary(data);
    if (!data.hasNamedObjectDictionary || owner == data.dictionaries.end()
        || owner->hardOwner != 1 || owner->cloning != 2 || data.xRecords.size() != (original ? 3u : 2u)) return false;
    const auto ancestor = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[&](const auto& value) {
        if (branches) return value.m_entries.size() == 2u && value.m_entries[0].m_name == "SECOND_BRANCH" && value.m_entries[1].m_name == "FIRST_BRANCH";
        return value.m_entries.size() == 1u && value.m_entries.front().m_name == "LEAVES";
    });
    if (ancestor == data.dictionaries.end() || ancestor->parentHandle != data.namedObjectDictionary.handle
        || owner->parentHandle != ancestor->handle || ancestor->m_entries[branches ? 1u : 0u].m_handle != owner->handle) return false;
    const auto other = branches ? std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& value) {
        return value.m_entries.size() == 1u && value.m_entries.front().m_name == "SECOND";
    }) : owner;
    if (other == data.dictionaries.end()) return false;
    if (branches) {
        if (other == owner || other->hardOwner != 0 || other->cloning != 2 || other->parentHandle != ancestor->handle
            || ancestor->m_entries[0].m_handle != other->handle || !common(*owner,ancestor->handle)
            || !common(*other,ancestor->handle) || !common(*ancestor,data.namedObjectDictionary.handle)) return false;
        if (!nativeSource) {
            using Role = DRW_Dictionary::Entry::DxfHandleCode;
            if (owner->m_entries.front().m_dxfHandleCode != Role::HardOwner || other->m_entries.front().m_dxfHandleCode != Role::SoftOwner
                || ancestor->m_entries[0].m_dxfHandleCode != Role::HardOwner || ancestor->m_entries[1].m_dxfHandleCode != Role::HardOwner) return false;
        }
    }
    const auto root = std::find_if(data.namedObjectDictionary.m_entries.begin(),data.namedObjectDictionary.m_entries.end(),
        [](const auto& entry) { return entry.m_name == "MULTIPLE_XRECORDS"; });
    if (root == data.namedObjectDictionary.m_entries.end() || root->m_handle != ancestor->handle) return false;
    if (branches && data.namedObjectDictionary.handle != (original && !nativeSource ? 0xA000u : 0xCu)) return false;
    const auto first = owner->m_entries[branches ? 0u : 1u].m_handle, second = other->m_entries[0].m_handle;
    for (const auto& record : data.xRecords) {
        const bool selected = record.handle == first || record.handle == second;
        if (!selected && !original) return false;
        const auto parent = branches && record.handle == second ? other->handle : owner->handle;
        if (record.parentHandle != parent || record.m_cloning != 2 || !record.hasExactDxfCoordinateTuples() || !common(record,parent)) return false;
        const std::string label = !selected ? "UNSELECTED" : record.handle == first ? "FIRST" : "SECOND";
        const auto& values = record.m_dataEntries;
        const bool native = original && data.sourceFormat == dx_source_format::DWG;
        const std::size_t afterBinary = native ? 7u : 8u;
        if (values.size() != afterBinary + (selected ? 2u : 1u) || values[0].code() != 1 || values[0].type() != DRW_Variant::STRING
            || !values[0].content.s || *values[0].content.s != label || values[1].code() != 102 || !values[1].content.s
            || *values[1].content.s != "{application-literal" || values[2].code() != 100 || !values[2].content.s
            || *values[2].content.s != "AcDbXrecord" || values[3].code() != 280 || values[3].type() != DRW_Variant::INTEGER || values[3].i_val() != 7
            || values[4].code() != 18 || values[4].type() != DRW_Variant::COORD || !values[4].coord()
            || !std::signbit(values[4].coord()->x) || values[4].coord()->x != 0.0
            || values[4].coord()->y != std::numeric_limits<double>::denorm_min() || values[4].coord()->z != 3.75
            || values[5].code() != 38 || values[5].type() != DRW_Variant::DOUBLE || values[5].d_val() != 4.25) return false;
        for (std::size_t n = 6u; n != afterBinary; ++n) if (values[n].code() != 310 || values[n].type() != DRW_Variant::BINARY || !values[n].binary()
            || values[n].binary()->size() != (native ? 128u : n == 6u ? 127u : 1u)
            || !std::all_of(values[n].binary()->begin(),values[n].binary()->end(),[&](auto byte) { return byte == (record.handle == first ? 0xA1u : 0xB2u); })) return false;
        if (selected && (values[afterBinary].code() != 330 || values[afterBinary].type() != DRW_Variant::INTEGER64
            || values[afterBinary].i64_val() != (record.handle == first ? second : first))) return false;
        if (values.back().code() != 1 || !values.back().content.s || *values.back().content.s != "after-reference"
            || record.m_values.size() != values.size() - (selected ? 1u : 0u)
            || record.m_handleValues.size() != (selected ? 1u : 0u)) return false;
        if (selected && (record.m_handleValues.front().first != 330
            || record.m_handleValues.front().second != (record.handle == first ? second : first))) return false;
        std::size_t ordinary = 0u;
        for (std::size_t n = 0u; n < values.size(); ++n) {
            if (values[n].code() == 330) continue;
            auto identity = [](std::uint32_t h, std::uint32_t& out) { out = h; return true; };
            std::vector<std::uint32_t> refs;
            if (!dx_standard_output::valueEqual(values[n],record.m_values[ordinary++],identity,refs)) return false;
        }
    }
    return first != second;
}

bool multipleSelectedXrecords(bool faultsOnly = false, bool branches = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-multiple-xrecords-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) break;
    }
    if (directory.empty()) return fail("multiple XRECORD scratch directory failed");
    const auto source = directory / "source.dxf", nativeSource = directory / "source.dwg", target = directory / "target.dxf";
    struct Cleanup { std::filesystem::path a,b,c,directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(a,error); std::filesystem::remove(b,error); std::filesystem::remove(c,error); std::filesystem::remove(directory,error);
    } } cleanup{source,nativeSource,target,directory};
    class Author final : public dx_iface {
    public:
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeEntities() override {}
        void collectDwgAppIds() override {}
        void writeAppId() override {}
        void writeDwgClasses() override { ok = native && native->registerDwgNamedObjectDictionaryEntry("MULTIPLE_XRECORDS",0xD010u); }
        bool finalizeDwgWrite() override { return ok; }
        void common(DRW_TableEntry& value) {
            if (!branches) return;
            value.reactorHandles = {value.parentHandle};
            value.setDwgCommonObjectState(1,1,false);
        }
        void writeObjects() override {
            DRW_Dictionary ancestor; ancestor.handle = 0xD010u; ancestor.parentHandle = 0xCu;
            ancestor.cloning = 2; ancestor.hardOwner = 1; ancestor.m_entries = {{"LEAVES",0xD050u}};
            if (branches) ancestor.m_entries = {{"SECOND_BRANCH",0xD060u},{"FIRST_BRANCH",0xD050u}};
            common(ancestor);
            ok = native ? native->writeDictionary(&ancestor) : dxfW->writeDictionary(&ancestor);
            DRW_Dictionary dictionary; dictionary.handle = 0xD050u; dictionary.parentHandle = ancestor.handle;
            dictionary.cloning = 2; dictionary.hardOwner = 1;
            dictionary.m_entries = {{"SECOND",0xD030u},{"FIRST",0xD020u}};
            if (branches) dictionary.m_entries = {{"FIRST",0xD020u}};
            common(dictionary);
            ok = (native ? native->writeDictionary(&dictionary) : dxfW->writeDictionary(&dictionary)) && ok;
            if (branches) {
                DRW_Dictionary second; second.handle = 0xD060u; second.parentHandle = ancestor.handle;
                second.cloning = 2; second.hardOwner = 0; second.m_entries = {{"SECOND",0xD030u}}; common(second);
                ok = (native ? native->writeDictionary(&second) : dxfW->writeDictionary(&second)) && ok;
            }
            for (const auto handle : {0xD020u,0xD040u,0xD030u}) {
                DRW_XRecord record; record.handle = handle; record.parentHandle = dictionary.handle; record.m_cloning = 2;
                if (branches && handle == 0xD030u) record.parentHandle = 0xD060u;
                common(record);
                const std::string label = handle == 0xD020u ? "FIRST" : handle == 0xD030u ? "SECOND" : "UNSELECTED";
                record.m_dataEntries = {{1,label},{102,std::string("{application-literal")},{100,std::string("AcDbXrecord")},{280,7},
                    {18,DRW_Coord(-0.0,std::numeric_limits<double>::denorm_min(),3.75)},{38,4.25},
                    {310,std::vector<std::uint8_t>(128u,handle == 0xD020u ? 0xA1u : 0xB2u)}};
                if (handle != 0xD040u) record.m_dataEntries.emplace_back(330,static_cast<std::int64_t>(handle == 0xD020u ? 0xD030u : 0xD020u));
                record.m_dataEntries.emplace_back(1,std::string("after-reference"));
                ok = (native ? native->writeXRecord(&record) : dxfW->writeXRecord(&record)) && ok;
            }
        }
        dwgRW* native{nullptr}; bool ok{false}, branches{false};
    } author;
    author.branches = branches;
    dx_data storage; author.cData = &storage; author.currentBlock = storage.mBlock;
    class Exporter final : public dx_iface {
    public:
        std::function<void()> afterObjects, beforeFinalize;
        void writeObjects() override { dx_iface::writeObjects(); if (afterObjects) afterObjects(); }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
    };
    const auto dictionary = [&](auto& data) {
        return std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[&](const auto& value) {
            if (branches) return value.m_entries.size() == 1u && value.m_entries.front().m_name == "FIRST";
            return value.m_entries.size() == 2u && value.m_entries[0].m_name == "SECOND" && value.m_entries[1].m_name == "FIRST";
        });
    };
    const auto check = [&](const dx_data& data, bool original) {
        return multipleSelectedXrecordsCheck(
            data, original, branches, dictionary);
    };
    unsigned sources = 0u, exports = 0u, reexports = 0u, lateRetries = 0u, budgetRetries = 0u, isolation = 0u, strictRefusals = 0u, rootAliases = 0u, ownershipRetries = 0u;
    unsigned unqualifiedAc1027Refusals = 0u;
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (unsigned format = 0u; format != 3u; ++format) {
        const bool native = format == 2u, sourceBinary = format == 1u;
        if (faultsOnly && (native ? version != DRW::AC1015 && version != DRW::AC1032 : version != DRW::AC1032)) continue;
        dxfRW codec(source.string().c_str()); dwgRW nativeCodec(nativeSource.string().c_str());
        author.dxfW = native ? nullptr : &codec; author.native = native ? &nativeCodec : nullptr; author.ok = false;
        DRW_Dictionary nod; nod.handle = 0xCu; nod.m_entries = {{"MULTIPLE_XRECORDS",0xD010u}};
        codec.setRootDictEntries({{"MULTIPLE_XRECORDS","D010"}});
        for (const auto handle : {0xD010u,0xD020u,0xD030u,0xD040u,0xD050u})
            if (!(native ? nativeCodec.reserveHandle(handle) : codec.reserveHandle(handle))) return fail("multiple source handle reservation failed");
        if (branches && !(native ? nativeCodec.reserveHandle(0xD060u) : codec.reserveHandle(0xD060u))) return fail("second branch source reservation failed");
        if (!(native ? nativeCodec.write(&author,version,true)
                : codec.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(nod),nullptr) && codec.write(&author,version,sourceBinary))
            || !author.ok) return fail("multiple public source authoring failed native=" + std::to_string(native));
        author.dxfW = nullptr; author.native = nullptr;
        if (branches && !native) {
            // Author a distinct physical DXF NOD identity and preserve the
            // other fields in the scratch fixture.
            std::ifstream input(source,std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(input)),{}); input.close();
            const std::size_t prefix = sourceBinary ? 22u : 0u;
            if (bytes.size() < prefix) return fail("branch source binary sentinel was truncated");
            if (!faultsOnly && !omitBranchedXrecordFixturePlotStyle(bytes,prefix,sourceBinary))
                return fail("branch fixture default plot-style graph did not match the generated profile");
            const std::string_view fields(bytes.data() + prefix,bytes.size() - prefix);
            dx_raster_output::Cursor cursor(fields,sourceBinary); dx_raster_output::Token token;
            std::string output = bytes.substr(0,prefix);
            std::size_t copied = 0u; unsigned selves = 0u, references = 0u;
            while (!cursor.done()) {
                const auto start = cursor.position();
                if (!cursor.next(token)) return fail("branch root-identity scratch framing failed");
                if ((token.code != 5 && token.code != 330) || token.type != dx_raster_output::Kind::Text || token.text != "C") continue;
                output.append(fields.data() + copied,start - copied);
                if (sourceBinary) {
                    if (cursor.position() - start != 4u) return fail("branch root-identity binary span mismatch");
                    output.append(fields.data() + start,2u); output.append("A000\0",5u);
                } else {
                    const auto value = fields.find('\n',start) + 1u;
                    if (!value || value >= cursor.position()) return fail("branch root-identity ASCII span mismatch");
                    output.append(fields.data() + start,value - start); output += "A000";
                    output += fields[cursor.position() - 2u] == '\r' ? "\r\n" : "\n";
                }
                copied = cursor.position();
                if (token.code == 5) ++selves; else ++references;
            }
            output.append(fields.data() + copied,fields.size() - copied);
            if (selves != 1u || references < 2u) return fail("branch scratch root identity/reference rewrite skipped an occurrence");
            std::ofstream changed(source,std::ios::binary | std::ios::trunc); changed.write(output.data(),static_cast<std::streamsize>(output.size())); changed.close();
            if (!changed) return fail("branch scratch root identity write failed");
            ++rootAliases;
        }
        dx_data data; dx_iface importer;
        const bool imported = importer.fileImport((native ? nativeSource : source).string(),&data,false);
        if (!imported || !check(data,true)) {
            if (branches) {
                const auto show = [](const auto& value) {
                    std::cerr << "Branch source handle=" << value.handle << " parent=" << value.parentHandle << " reactors=" << value.reactorHandles.size()
                        << " common-groups=" << value.appData.size() << '\n';
                    for (const auto& group : value.appData) for (const auto& field : group)
                        std::cerr << " common-code=" << field.code() << " kind=" << field.type() << " text=" << (field.c_str() ? field.c_str() : "<not-text>") << '\n';
                };
                for (const auto& value : data.dictionaries) { show(value); std::cerr << " hardOwner=" << value.hardOwner << " cloning=" << value.cloning << '\n'; }
                for (const auto& value : data.xRecords) show(value);
            }
            return fail("multiple actual source import/closure failed native=" + std::to_string(native) + " imported=" + std::to_string(imported));
        }
        ++sources; Exporter exporter;
        const auto write = [&](DRW::Version targetVersion, bool binary) {
            const bool result = native ? exporter.fileExport(target.string(),targetVersion,binary,&data,false,true,
                dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::AllowPartial)
                : exporter.fileExport(target.string(),targetVersion,binary,&data,false,true);
            if (!result && branches && exporter.extensionGraphFailure() != dx_iface::ExtensionGraphFailure::None)
                std::cerr << "Branch graph refusal=" << exporter.extensionGraphFailureName() << " detail=" << exporter.extensionGraphFailureDetail() << '\n';
            return result;
        };
        const auto readback = [&]() { dx_data actual; dx_iface reader; return reader.fileImport(target.string(),&actual,false) && check(actual,false); };
        std::size_t retained = 0u; bool captured = false;
        exporter.afterObjects = [&]() { retained = Access::xrecordWriteSourceBytes(exporter); captured = Access::xrecordWriteSourceCounts(exporter) == std::make_pair(std::size_t(2),std::size_t(branches ? 3 : 2)); };
        if (!faultsOnly) for (const auto targetVersion : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false,true}) {
            if (native && targetVersion == DRW::AC1015) {
                const std::string sentinel = "MULTIPLE_NATIVE_STRICT_GATE_CLOSED";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const bool accepted = exporter.fileExport(target.string(),targetVersion,binary,&data,false,true);
                std::ifstream prior(target,std::ios::binary); const std::string bytes((std::istreambuf_iterator<char>(prior)),{});
                if (accepted || bytes != sentinel) return fail("multiple native source bypassed strict admission");
                ++strictRefusals;
            }
            if (native && version == DRW::AC1027) {
                const std::string sentinel = "MULTIPLE_AC1027_PREFLIGHT_DESTINATION";
                {
                    std::ofstream prior(target,std::ios::binary | std::ios::trunc);
                    if (!(prior << sentinel)) return fail("could not seed AC1027 XRECORD refusal destination");
                }
                std::ostringstream diagnostics;
                bool accepted = false;
                {
                    struct Redirect {
                        std::streambuf* old;
                        ~Redirect() { std::cerr.rdbuf(old); }
                    } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                    accepted = write(targetVersion,binary);
                }
                std::ifstream prior(target,std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(prior)),{});
                if (accepted || bytes != sentinel || captured || retained || !check(data,true)
                    || !Access::unchanged(importer)
                    || diagnostics.str().find("DXF export preflight failed: AC1027 DWG source references are not fully qualified")
                        == std::string::npos)
                    return fail("multiple AC1027 XRECORD source did not refuse at preflight with destination intact");
                ++unqualifiedAc1027Refusals;
                continue;
            }
            if (!write(targetVersion,binary) || !captured || !retained || !readback()) return fail("multiple selected facade export/readback refused or changed selected order/edges");
            if (native) for (const auto handle : {0xD010u,0xD020u,0xD030u,0xD040u,0xD050u}) {
                const bool modern = version > DRW::AC1018;
                const bool legacyDictionary = version == DRW::AC1015
                    && (handle == 0xD010u || handle == 0xD050u);
                if (Access::standardSourceEligible(data,handle) != modern
                    || Access::standardOutputHas(exporter,handle)
                        != ((modern && handle != 0xD040u)
                            || legacyDictionary)) return fail("multiple native selected/unselected proof qualification changed");
            }
            if (native && branches && (Access::standardSourceEligible(data,0xD060u) != (version > DRW::AC1018)
                || Access::standardOutputHas(exporter,0xD060u)
                    != (version > DRW::AC1018 || version == DRW::AC1015))) return fail("second native dictionary branch proof missing or upgraded");
            ++exports;
            dx_data actual; dx_iface reader;
            if (!reader.fileImport(target.string(),&actual,false) || !exporter.fileExport(target.string(),targetVersion,!binary,&actual,false,true)
                || !readback() || !check(data,true) || (native && !Access::unchanged(importer))) return fail("multiple actual-import cross-encoding reexport failed");
            ++reexports;
        }
        if (!faultsOnly) continue;
        if (!write(DRW::AC1032,false) || !captured || !retained || !readback()) return fail("multiple cumulative snapshot budget premise failed");
        exporter.afterObjects = {};
        const auto originalRecords = data.xRecords;
        const auto originalDictionaries = data.dictionaries;
        const auto generation = data.importGeneration;
        const auto sourceVersion = data.sourceVersion;
        if (branches) for (const bool binary : {false,true}) for (unsigned mode = 0u; mode != 3u; ++mode) {
            auto first = std::find_if(data.xRecords.begin(),data.xRecords.end(),[](const auto& row) { return row.handle == 0xD020u; });
            auto owner = dictionary(data);
            auto other = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& row) { return row.handle == 0xD060u; });
            if (mode == 0u) other->m_entries[0].m_handle = first->handle;
            if (mode == 1u) first->parentHandle = other->handle;
            if (mode == 2u) owner->m_entries.push_back({"SECOND_KEY",first->handle});
            const std::string sentinel = "BRANCH_OWNERSHIP_ALIAS_ATOMIC_DESTINATION";
            { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
            const bool accepted = write(DRW::AC1032,binary);
            std::ifstream prior(target,std::ios::binary); const std::string bytes((std::istreambuf_iterator<char>(prior)),{}); prior.close();
            data.xRecords = originalRecords; data.dictionaries = originalDictionaries;
            if (accepted || bytes != sentinel || !write(DRW::AC1032,binary) || !readback()
                || (native && !Access::unchanged(importer))) return fail("branched cross-owner/same-target alias admission did not refuse and retry mode=" + std::to_string(mode));
            ++ownershipRetries;
        }
        for (const bool binary : {false,true}) for (const bool final : {false,true}) for (unsigned mode = 0u; mode != (branches ? 32u : 24u); ++mode) {
            const auto edit = [&]() {
                const auto find = [&](std::uint32_t handle) { return std::find_if(data.xRecords.begin(),data.xRecords.end(),[&](const auto& record) { return record.handle == handle; }); };
                auto first = find(0xD020u), last = find(0xD030u), unselected = find(0xD040u);
                auto owner = dictionary(data);
                auto ancestor = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& value) { return value.handle == 0xD010u; });
                auto other = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& value) { return value.handle == 0xD060u; });
                switch (mode) {
                case 0u: first->m_dataEntries.front().addString(1,"late-selected-body"); break;
                case 1u: data.xRecords.erase(last); break;
                case 2u: data.xRecords.push_back(*first); break;
                case 3u: data.xRecords.splice(data.xRecords.begin(),data.xRecords,last); break;
                case 4u: unselected->handle = first->handle; break;
                case 5u: ++last->parentHandle; break;
                case 6u: ++data.importGeneration; break;
                case 7u: data.sourceVersion = sourceVersion == DRW::AC1015 ? DRW::AC1032 : DRW::AC1015; break;
                case 8u: if (branches) owner->m_entries[0].m_handle = last->handle; else std::swap(owner->m_entries[0].m_handle,owner->m_entries[1].m_handle); break;
                case 9u: owner->m_entries[0].m_name = "RENAMED"; break;
                case 10u: if (branches) std::swap(ancestor->m_entries[0],ancestor->m_entries[1]); else std::swap(owner->m_entries[0],owner->m_entries[1]); break;
                case 11u: ++owner->parentHandle; break;
                case 12u: owner->extData.push_back(new DRW_Variant(1000,std::string("late-metadata"))); break;
                case 13u: unselected->handle = owner->handle; break;
                case 14u: data.sourceFormat = native ? dx_source_format::DXF : dx_source_format::DWG; break;
                case 15u: ancestor->m_entries.front().m_handle = first->handle; break;
                case 16u: data.dictionaries.splice(data.dictionaries.begin(),data.dictionaries,owner); break;
                case 17u: data.dictionaries.erase(ancestor); break;
                case 18u: data.dictionaries.push_back(*ancestor); break;
                case 19u: owner->handle = first->handle; break;
                case 20u: owner->countCap.emplace(); break;
                case 21u: {
                    using Role = DRW_Dictionary::Entry::DxfHandleCode;
                    owner->m_entries[0].m_dxfHandleCode = owner->m_entries[0].m_dxfHandleCode == Role::SoftOwner ? Role::HardOwner : Role::SoftOwner;
                    break;
                }
                case 22u: owner->cloning = 3; break;
                case 23u: owner->hardOwner = 0; break;
                case 24u: first->reactorHandles[0] = other->handle; break;
                case 25u: owner->reactorHandles[0] = last->handle; break;
                case 26u: ancestor->reactorHandles.clear(); break;
                case 27u: owner->m_entries.push_back({"SECOND_KEY",first->handle}); break;
                case 28u: other->m_entries[0].m_handle = first->handle; break;
                case 29u: other->handle = owner->handle; break;
                case 30u: other->setDwgCommonObjectState(1,1,true); break;
                case 31u: first->appData = {{{102,std::string("{ACAD_REACTORS")},{330,std::string("D060")},{102,std::string("}")}}}; break;
                }
            };
            if (final) exporter.beforeFinalize = edit; else exporter.afterObjects = edit;
            const std::string sentinel = "MULTIPLE_XRECORDS_ATOMIC_DESTINATION";
            { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
            const bool accepted = write(DRW::AC1032,binary);
            std::ifstream prior(target,std::ios::binary); const std::string retained((std::istreambuf_iterator<char>(prior)),{}); prior.close();
            if (accepted || retained != sentinel) return fail("multiple late closure edit was published mode=" + std::to_string(mode)
                + " final=" + std::to_string(final) + " binary=" + std::to_string(binary));
            exporter.afterObjects = {}; exporter.beforeFinalize = {};
            data.xRecords = originalRecords; data.dictionaries = originalDictionaries;
            data.importGeneration = generation; data.sourceVersion = sourceVersion; data.sourceFormat = native ? dx_source_format::DWG : dx_source_format::DXF;
            if (!write(DRW::AC1032,binary) || !readback() || !check(data,true) || (native && !Access::unchanged(importer))) return fail("multiple restored closure did not retry/read back");
            ++lateRetries;
        }
        for (const bool binary : {false,true}) {
            for (const auto cap : {std::size_t(0),retained - 1u}) {
                Access::xrecordWriteSourceLimit(exporter,cap);
                const std::string sentinel = "MULTIPLE_CUMULATIVE_SNAPSHOT_BUDGET";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const bool accepted = write(DRW::AC1032,binary);
                std::ifstream prior(target,std::ios::binary); const std::string bytes((std::istreambuf_iterator<char>(prior)),{}); prior.close();
                Access::xrecordWriteSourceLimit(exporter,retained);
                if (accepted || bytes != sentinel || !write(DRW::AC1032,binary) || !readback()) return fail("multiple exact cumulative snapshot refusal/retry failed");
                ++budgetRetries;
            }
            Access::xrecordWriteSourceLimit(exporter,dx_iface::ImageDefinitionCaptureMaxRetainedBytes);
            if (!native) for (const bool final : {false,true}) for (const bool reorder : {false,true}) {
                const auto edit = [&]() {
                    auto orphan = std::find_if(data.xRecords.begin(),data.xRecords.end(),[](const auto& record) { return record.handle == 0xD040u; });
                    if (reorder) data.xRecords.splice(data.xRecords.begin(),data.xRecords,orphan);
                    else orphan->m_dataEntries.front().addString(1,"unselected-body-edit");
                };
                if (final) exporter.beforeFinalize = edit; else exporter.afterObjects = edit;
                if (!write(DRW::AC1032,binary) || !readback()) return fail("unselected payload/reorder edit falsely changed selected closure");
                exporter.beforeFinalize = {}; exporter.afterObjects = {}; data.xRecords = originalRecords;
                ++isolation;
            }
        }
        if (Access::xrecordWriteSourceBytes(exporter) || Access::xrecordWriteSourceCounts(exporter) != std::make_pair(std::size_t(0),std::size_t(0)))
            return fail("multiple per-write snapshots retained after facade attempt");
    }
    if (sources != (faultsOnly ? 4u : 18u) || exports != (faultsOnly ? 0u : 204u) || reexports != (faultsOnly ? 0u : 204u)
        || unqualifiedAc1027Refusals != (faultsOnly ? 0u : 12u)
        || lateRetries != (faultsOnly ? branches ? 512u : 384u : 0u) || budgetRetries != (faultsOnly ? 16u : 0u) || isolation != (faultsOnly ? 16u : 0u)
        || strictRefusals != (faultsOnly ? 0u : 12u) || rootAliases != (branches ? faultsOnly ? 2u : 12u : 0u)
        || ownershipRetries != (branches && faultsOnly ? 24u : 0u)) return fail("multiple XRECORD matrix skipped a cell");
    std::cout << "Multiple XRECORD sources=" << sources << " exports=" << exports << " reexports=" << reexports << " late closure retries=" << lateRetries
        << " cumulative snapshot retries=" << budgetRetries << " unselected isolation=" << isolation << " strict refusals=" << strictRefusals
        << " AC1027 preflight refusals=" << unqualifiedAc1027Refusals
        << " actual source-root aliases=" << rootAliases << " ownership/alias admission retries=" << ownershipRetries << '\n';
    return true;
}
}
