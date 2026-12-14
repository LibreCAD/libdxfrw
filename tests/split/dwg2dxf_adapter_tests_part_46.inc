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
static bool dbColorExternalEvidenceGate() {
    const auto fail = [](const char* message) {
        std::cerr << "DBCOLOR ACAD_COLOR graph: " << message << '\n';
        return false;
    };
    const auto nonce = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto inputPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-dbcolor-acad-color-" + nonce + ".dwg");
    const auto outputPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-dbcolor-acad-color-" + nonce + ".dxf");
    struct Cleanup {
        std::filesystem::path input;
        std::filesystem::path output;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(input, ignored);
            std::filesystem::remove(output, ignored);
        }
    } cleanup{inputPath, outputPath};

    class Author final : public dx_iface {
    public:
        explicit Author(dwgRW& writer) : output(writer) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dictionary.handle = 0xD200u;
            dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.hardOwner = 1u;
            dictionary.cloning = 2u;
            color.handle = 0xD201u;
            color.parentHandle = dictionary.handle;
            color.rgb = 0x2468AC;
            color.colorIndex = 256u;
            color.colorMethod = 0xC2u;
            color.colorDwgFlags = 0x03u;
            color.colorDwgMetadataPresent = true;
            color.name = "ACCENT";
            color.bookName = "LOCAL";
            eedReady = color.addExtData(std::make_unique<DRW_Variant>(
                           1001, std::string("ACAD")))
                && color.addExtData(std::make_unique<DRW_Variant>(
                           1000, std::string("LOCAL_COLOR")))
                && color.addExtData(std::make_unique<DRW_Variant>(1070, 254))
                && color.addExtData(std::make_unique<DRW_Variant>(
                           1003, std::string("0"), true));
            dictionary.m_entries = {{"LOCAL$ACCENT", color.handle}};
        }

        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeDwgClasses() override {
            registered = output.registerDbColorObjectClass(&color)
                && output.registerDwgNamedObjectDictionaryEntry(
                    "ACAD_COLOR", dictionary.handle);
        }
        void writeObjects() override {
            wrote = output.writeDictionary(&dictionary)
                && output.writeDbColor(&color);
        }
        bool finalizeDwgWrite() override { return registered && wrote && eedReady; }
        bool finalizeDwgWriteStructure() override { return true; }

        dwgRW& output;
        dx_data storage;
        DRW_Dictionary dictionary;
        DRW_DbColor color;
        bool registered{false};
        bool wrote{false};
        bool eedReady{false};
    };

    dwgRW writer(inputPath.string().c_str());
    Author author(writer);
    if (!writer.write(&author, DRW::AC1027, true))
        return fail("scratch AC1027 DBCOLOR source could not be authored");

    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(inputPath.string(), &imported, false))
        return fail("locally authored AC1027 DBCOLOR source could not be read");
    if (imported.dwgDbColorObjects.size() != 1u
        || imported.dwgDbColorObjectRetainedRecords != 1u
        || !imported.hasCompleteDwgDbColorTypedCapture()
        || !imported.hasCompleteDwgDbColorAppearanceBindings()
        || !imported.hasNamedObjectDictionary)
        return fail("typed callback or NOD root did not retain the authored record");

    const dx_data::DwgDbColorKey sourceKey{
        imported.importGeneration, author.color.handle};
    const auto eedSource = imported.dwgDbColorEedSourceRecords().find(sourceKey);
    const auto typedColor = imported.dwgDbColorObjects.find(sourceKey);
    if (imported.dwgDbColorEedSourceCaptureFailed()
        || eedSource == imported.dwgDbColorEedSourceRecords().end()
        || typedColor == imported.dwgDbColorObjects.end()
        || eedSource->second.version != DRW::AC1027
        || eedSource->second.appIds.size() != 1u
        || eedSource->second.appIds.front().indexInExtData != 0u
        || eedSource->second.appIds.front().handleRef
            != DRW::DwgAcadAppIdHandle
        || eedSource->second.layers.size() != 1u
        || eedSource->second.layers.front().indexInExtData != 3u
        || eedSource->second.layers.front().handleRef != DRW::DwgLayer0Handle
        || typedColor->second.extData.size() != 4u
        || typedColor->second.extData.front() == nullptr
        || typedColor->second.extData.front()->code() != 1001
        || typedColor->second.extData.front()->type() != DRW_Variant::STRING
        || std::string(typedColor->second.extData.front()->c_str()) != "ACAD"
        || typedColor->second.extData.back() == nullptr
        || typedColor->second.extData.back()->code() != 1003
        || typedColor->second.extData.back()->type() != DRW_Variant::STRING
        || std::string(typedColor->second.extData.back()->c_str()) != "0"
        || !typedColor->second.pendingAppIdResolutions.empty()
        || !typedColor->second.pendingLayerRefResolutions.empty())
        return fail("DBCOLOR EED APPID/LAYER source handles and resolved callback were not retained separately");

    const auto findColorRoot = [&imported]() {
        return std::find_if(
            imported.namedObjectDictionary.m_entries.begin(),
            imported.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_COLOR";
            });
    };
    const auto root = findColorRoot();
    if (root == imported.namedObjectDictionary.m_entries.end()
        || root->m_handle != author.dictionary.handle)
        return fail("ACAD_COLOR root was not present in the imported NOD");

    dx_iface graph;
    const auto dependencyProof = [&]() {
        return DxIfaceExtensionGraphTestAccess::dbColorEedDependencies(graph, imported);
    };
    if (!dependencyProof())
        return fail("generated APPID/LAYER dependencies did not bind to source rows");
    DRW_DbColor& mutableColor = typedColor->second;
    const DRW_DbColor originalColor = mutableColor;
    mutableColor.extData[1]->addString(1000, "TAMPERED");
    if (dependencyProof())
        return fail("edited DBCOLOR EED was accepted against the private baseline");
    mutableColor = originalColor;
    mutableColor.setDxfColorIndex(254u);
    if (dependencyProof())
        return fail("edited fallback was accepted as original DWG source evidence");
    mutableColor = originalColor;
    auto app = std::find_if(imported.appIds.begin(), imported.appIds.end(),
        [](const DRW_AppId& value) { return value.handle == DRW::DwgAcadAppIdHandle; });
    auto layer = std::find_if(imported.layers.begin(), imported.layers.end(),
        [](const DRW_Layer& value) { return value.handle == DRW::DwgLayer0Handle; });
    if (app == imported.appIds.end() || layer == imported.layers.end())
        return fail("generated APPID/LAYER rows were not retained");
    const std::string appName = app->name;
    app->name = "CHANGED";
    if (dependencyProof())
        return fail("edited APPID table row was accepted");
    app->name = appName;
    const std::string layerName = layer->name;
    layer->name = "CHANGED";
    if (dependencyProof())
        return fail("edited LAYER table row was accepted");
    layer->name = layerName;
    imported.appIds.push_back(*app);
    if (dependencyProof())
        return fail("duplicate APPID source identity was accepted");
    imported.appIds.pop_back();
    imported.layers.push_back(*layer);
    if (dependencyProof())
        return fail("duplicate LAYER source identity was accepted");
    imported.layers.pop_back();
    auto* mutableSource = DxIfaceStandardDwgCaptureTestAccess::
        mutableDbColorEedSource(imported, sourceKey);
    if (mutableSource == nullptr)
        return fail("source sidecar disappeared");
    const auto originalAppRef = mutableSource->appIds.front();
    mutableSource->appIds.front().handleRef = DRW::DwgLayer0Handle;
    if (dependencyProof())
        return fail("wrong APPID source handle was accepted");
    mutableSource->appIds.front() = originalAppRef;
    const auto originalLayerRef = mutableSource->layers.front();
    mutableSource->layers.front().indexInExtData = 0u;
    if (dependencyProof())
        return fail("duplicate EED source index was accepted");
    mutableSource->layers.front() = originalLayerRef;
    if (!dependencyProof())
        return fail("corrected source dependencies did not recover");
    const auto sourceDictionary = std::find_if(
        imported.dictionaries.begin(), imported.dictionaries.end(),
        [&author](const DRW_Dictionary& value) {
            return value.handle == author.dictionary.handle;
        });
    if (sourceDictionary == imported.dictionaries.end()
        || !dbColorSelectedEedProjection(*sourceDictionary, mutableColor, DRW::AC1027))
        return fail("selected generated color graph did not survive output rollback and retry");
    if (DxIfaceExtensionGraphTestAccess::prepare(graph, imported, true))
        return fail("generated same-implementation source incorrectly promoted DBCOLOR output support");
    const std::string gate =
        DxIfaceExtensionGraphTestAccess::failureDetail(graph);
    const bool repeatedPrepare =
        DxIfaceExtensionGraphTestAccess::prepare(graph, imported, true);
    const std::string repeatedGate =
        DxIfaceExtensionGraphTestAccess::failureDetail(graph);
    if (gate.find("independent producer source profile") == std::string::npos
        || repeatedPrepare || repeatedGate != gate) {
        std::cerr << "initial gate: " << gate << " repeated gate: "
                  << repeatedGate << " repeated prepare=" << repeatedPrepare
                  << '\n';
        return fail("independent-evidence gate did not remain stable after a repeated retry");
    }

    const auto baseline = std::string("old destination");
    {
        std::ofstream output(outputPath, std::ios::binary);
        output << baseline;
    }
    dx_iface exporter;
    const bool outputRefused = !exporter.fileExport(
        outputPath.string(), DRW::AC1027, false, &imported, false, true);
    std::ifstream preserved(outputPath, std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(preserved)),
                             std::istreambuf_iterator<char>());
    if (!outputRefused || actual != baseline)
        return fail("unqualified source frame was emitted or destination rollback failed");

    std::cout << "Generated AC1027 DBCOLOR/NOD self-consistency passed; independent-evidence gate, "
                 "strict-output rollback, and retry remain enforced\n";
    return true;
}

static bool dxfLayerDefaultPlotStyleGraph() {
    const auto fail = [](const char* detail) {
        std::cerr << "DXF default plot-style layers: " << detail << '\n';
        return false;
    };
    const auto nonce = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto source = std::filesystem::temp_directory_path()
        / ("libdxfrw-default-plotstyle-layers-" + nonce + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{source};
    std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n"
        "0\nENDSEC\n0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nLAYER\n5\n2\n330\n0\n"
        "100\nAcDbSymbolTable\n70\n4\n";
    const char* names[] = {"0", "LayerA", "LayerB", "LayerC"};
    const char* handles[] = {"10", "11", "12", "13"};
    for (std::size_t index = 0u; index < 4u; ++index) {
        drawing += "0\nLAYER\n5\n";
        drawing += handles[index];
        drawing += "\n330\n2\n100\nAcDbSymbolTableRecord\n"
                   "100\nAcDbLayerTableRecord\n2\n";
        drawing += names[index];
        drawing += "\n70\n0\n62\n7\n6\nCONTINUOUS\n390\nF\n";
    }
    drawing +=
        "0\nENDTAB\n0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n0\n281\n1\n3\nACAD_PLOTSTYLENAME\n350\nE\n"
        "3\nACAD_COLOR\n350\n20\n"
        "0\nACDBDICTIONARYWDFLT\n5\nE\n"
        "102\n{ACAD_REACTORS\n330\nC\n102\n}\n330\nC\n"
        "100\nAcDbDictionary\n280\n0\n281\n1\n"
        "3\nNormal\n350\nF\n100\nAcDbDictionaryWithDefault\n340\nF\n"
        "0\nACDBPLACEHOLDER\n5\nF\n330\nE\n"
        "0\nDICTIONARY\n5\n20\n330\nC\n100\nAcDbDictionary\n"
        "280\n0\n281\n1\n3\nRAL CLASSIC$RAL 7047\n350\n50\n"
        "0\nDBCOLOR\n5\n50\n102\n{ACAD_REACTORS\n330\n20\n102\n}\n"
        "330\n20\n100\nAcDbColor\n420\n13619407\n"
        "430\nRAL CLASSIC$RAL 7047\n1001\nACAD\n"
        "1070\n254\n1071\n-1026567985\n"
        "0\nENDSEC\n0\nEOF\n";
    {
        std::ofstream output(source, std::ios::binary);
        if (!output || !(output << drawing))
            return fail("could not write locally authored DXF control");
    }
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(source.string(), &data, false)
        || data.sourceFormat != dx_source_format::DXF
        || data.sourceVersion != DRW::AC1021 || data.layers.size() != 4u
        || !data.hasNamedObjectDictionary
        || data.dictionaryWithDefaults.size() != 1u
        || data.rawDictionaryWithDefaults.size() != 1u
        || data.rawPlaceholders.size() != 1u
        || data.dictionaryWithDefaults.front().reactorHandles
            != std::vector<std::uint32_t>{0xCu}
        || data.dxfDbColorObjects.size() != 1u
        || data.dxfDbColorRawObjects.size() != 1u
        || !data.hasUnchangedDxfDbColorRawObjects()
        || std::any_of(data.layers.begin(), data.layers.end(),
            [](const DRW_Layer& layer) {
                return layer.handlePlotS != "F";
            }))
        return fail("could not import the exact four-layer default-only source graph");
    dx_iface adapter;
    if (!DxIfaceExtensionGraphTestAccess::prepare(adapter, data, true))
        return fail("default-only extension graph preparation failed");
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true)) {
        return fail("exact default-only graph was refused");
    }
    // The dictionary writer omits its default hard-owner flag. Both that
    // spelling and explicit zero must satisfy the same exact graph gate;
    // a nonzero or duplicated flag must still fail and permit correction.
    auto& rawPlot = data.rawDictionaryWithDefaults.front();
    const DRW_RawDxfObject originalPlot = rawPlot;
    const auto reactorMarker = std::find_if(
        rawPlot.groups.begin(), rawPlot.groups.end(),
        [](const DRW_Variant& group) {
            return group.code() == 102 && group.c_str() != nullptr
                && std::string(group.c_str()) == "{ACAD_REACTORS";
        });
    if (reactorMarker == rawPlot.groups.end())
        return fail("source-bound NOD reactor group was absent");
    const std::size_t reactorIndex = static_cast<std::size_t>(
        reactorMarker - rawPlot.groups.begin()) + 1u;
    if (reactorIndex >= rawPlot.groups.size()
        || rawPlot.groups[reactorIndex].code() != 330
        || rawPlot.groups[reactorIndex].type() != DRW_Variant::STRING
        || rawPlot.groups[reactorIndex].c_str() == nullptr
        || (rawPlot.hasRawValues
            && rawPlot.rawValues.size() != rawPlot.groups.size()))
        return fail("source-bound NOD reactor handle was absent");
    rawPlot.groups[reactorIndex].addString(330, "99");
    if (rawPlot.hasRawValues)
        rawPlot.rawValues[reactorIndex] = "99";
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("unbound default-dictionary NOD reactor was accepted");
    rawPlot = originalPlot;
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("restored source-bound NOD reactor did not retry");
    auto& typedPlot = data.dictionaryWithDefaults.front();
    const auto originalReactors = typedPlot.reactorHandles;
    typedPlot.reactorHandles.front() = 0x63u;
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("typed default-dictionary NOD reactor mismatch was accepted");
    typedPlot.reactorHandles = originalReactors;
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("corrected typed NOD reactor did not retry");
    auto hardOwner = std::find_if(rawPlot.groups.begin(), rawPlot.groups.end(),
        [](const DRW_Variant& group) { return group.code() == 280; });
    if (hardOwner == rawPlot.groups.end())
        return fail("default plot dictionary flag was absent from the control");
    const auto flagIndex = static_cast<std::size_t>(hardOwner - rawPlot.groups.begin());
    hardOwner->addInt(280, 1);
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("nonzero raw dictionary hard-owner flag was accepted");
    rawPlot = originalPlot;
    const DRW_Variant duplicateFlag = rawPlot.groups[flagIndex];
    rawPlot.groups.insert(rawPlot.groups.begin() + flagIndex,
                          duplicateFlag);
    if (rawPlot.hasRawValues) {
        const auto duplicateText = rawPlot.rawValues[flagIndex];
        rawPlot.rawValues.insert(rawPlot.rawValues.begin() + flagIndex,
                                 duplicateText);
    }
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("duplicate raw dictionary hard-owner flag was accepted");
    rawPlot = originalPlot;
    rawPlot.groups.erase(rawPlot.groups.begin() + flagIndex);
    if (rawPlot.hasRawValues)
        rawPlot.rawValues.erase(rawPlot.rawValues.begin() + flagIndex);
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("omitted default dictionary hard-owner flag was refused");
    rawPlot = originalPlot;
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("restored dictionary hard-owner flag did not retry");
    const std::string original = data.layers.front().handlePlotS;
    data.layers.front().handlePlotS = "10";
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("a non-default per-layer plot-style reference bypassed the source gate");
    data.layers.front().handlePlotS = original;
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("corrected default-only source did not recover");
    data.layers.front().handlePlotS = "0";
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("a mixed null/default plot-style graph was accepted");
    for (DRW_Layer& layer : data.layers)
        layer.handlePlotS = "0";
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("an all-null plot-style profile was refused");
    for (DRW_Layer& layer : data.layers)
        layer.handlePlotS = original;
    data.layers.front().handlePlotS = "0G";
    if (DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("a malformed plot-style reference was accepted");
    data.layers.front().handlePlotS = original;
    if (!DxIfaceExtensionGraphTestAccess::prepareDxfLayerPlot(
            adapter, data, DRW::AC1021, true))
        return fail("corrected plot-style reference did not recover");
    const auto colorKey = dx_data::DwgDbColorKey{
        data.importGeneration, 0x50u};
    auto rawColor = data.dxfDbColorRawObjects.find(colorKey);
    auto typedColor = data.dxfDbColorObjects.find(colorKey);
    if (rawColor == data.dxfDbColorRawObjects.end()
        || typedColor == data.dxfDbColorObjects.end()
        || typedColor->second.bookName != "RAL CLASSIC"
        || typedColor->second.name != "RAL 7047")
        return fail("locally authored DBCOLOR typed/raw source pair was not retained");
    const auto sourceRaw = rawColor->second;
    const auto rawColorEqual = [](const DRW_RawDxfObject& left,
                                  const DRW_RawDxfObject& right) {
        if (left.name != right.name || left.handle != right.handle
            || left.m_version != right.m_version
            || left.groups.size() != right.groups.size())
            return false;
        for (std::size_t index = 0u; index < left.groups.size(); ++index) {
            const DRW_Variant& a = left.groups[index];
            const DRW_Variant& b = right.groups[index];
            if (a.code() != b.code() || a.type() != b.type())
                return false;
            // The writer may remap the object's self, owner, and dictionary
            // target handles. Their graph roles are checked independently.
            if (a.code() == 5 || a.code() == 330 || a.code() == 350)
                continue;
            if (a.type() == DRW_Variant::STRING) {
                if (a.c_str() == nullptr || b.c_str() == nullptr
                    || std::string(a.c_str()) != b.c_str())
                    return false;
            } else if (a.type() == DRW_Variant::INTEGER) {
                if (a.i_val() != b.i_val())
                    return false;
            } else if (a.type() == DRW_Variant::INTEGER64) {
                if (a.i64_val() != b.i64_val())
                    return false;
            } else if (a.type() == DRW_Variant::DOUBLE) {
                if (a.d_val() != b.d_val())
                    return false;
            } else {
                return false;
            }
        }
        return true;
    };
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-default-plotstyle-layers-output-" + nonce + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } outputCleanup{output};
    for (const bool binary : {false, true}) {
        {
            std::ofstream prior(output, std::ios::binary);
            prior << "prior destination";
        }
        auto rgb = std::find_if(rawColor->second.groups.begin(),
            rawColor->second.groups.end(),
            [](const DRW_Variant& group) { return group.code() == 420; });
        if (rgb == rawColor->second.groups.end())
            return fail("DBCOLOR raw color group was absent");
        rgb->addInt(420, 0x123456);
        dx_iface exporter;
        if (exporter.fileExport(output.string(), DRW::AC1021, binary,
                &data, false, true))
            return fail("modified DXF-origin DBCOLOR raw carrier was emitted");
        std::ifstream preserved(output, std::ios::binary);
        if (std::string((std::istreambuf_iterator<char>(preserved)), {})
            != "prior destination")
            return fail("rejected DBCOLOR raw mutation changed destination");
        rawColor->second = sourceRaw;
        const bool rawUnchanged = data.hasUnchangedDxfDbColorRawObjects();
        const bool retryWritten = rawUnchanged
            && exporter.fileExport(output.string(), DRW::AC1021, binary,
                &data, false, true);
        if (!retryWritten) {
            std::cerr << "DBCOLOR retry diagnostics: raw-unchanged="
                      << rawUnchanged << " capture-failed="
                      << data.dxfDbColorRawCaptureFailed << " raw-count="
                      << data.dxfDbColorRawObjects.size() << " baseline-count="
                      << data.m_dxfDbColorRawBaselines.size()
                      << " typed-capture-failed="
                      << data.dxfDbColorCaptureFailed << '\n';
            return fail("corrected DBCOLOR raw carrier did not retry on the same adapter");
        }
        dx_data readback;
        dx_iface readbackAdapter;
        if (!readbackAdapter.fileImport(output.string(), &readback, false)
            || readback.sourceVersion != DRW::AC1021
            || readback.dxfDbColorObjects.size() != 1u
            || readback.dxfDbColorRawObjects.size() != 1u)
            return fail("DBCOLOR ASCII/Binary output did not import as one typed/raw record");
        const auto readbackPlotRoot = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        const auto readbackPlotDictionary =
            readbackPlotRoot == readback.namedObjectDictionary.m_entries.end()
                ? readback.dictionaryWithDefaults.end()
                : std::find_if(readback.dictionaryWithDefaults.begin(),
                    readback.dictionaryWithDefaults.end(),
                    [&readbackPlotRoot](
                        const DRW_DictionaryWithDefault& dictionary) {
                        return dictionary.handle == readbackPlotRoot->m_handle;
                    });
        if (readback.dictionaryWithDefaults.size() != 1u
            || readbackPlotRoot
                == readback.namedObjectDictionary.m_entries.end()
            || readbackPlotDictionary == readback.dictionaryWithDefaults.end()
            || readbackPlotDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || readbackPlotDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    readback.namedObjectDictionary.handle}
            || readbackPlotDictionary->m_entries.size() != 1u
            || readbackPlotDictionary->m_entries.front().m_name != "Normal"
            || readbackPlotDictionary->m_entries.front().m_handle
                != readbackPlotDictionary->m_defaultEntryHandle
            || readbackPlotDictionary->m_defaultEntryHandle == 0u
            || std::any_of(readback.layers.begin(), readback.layers.end(),
                [](const DRW_Layer& layer) {
                    return layer.handlePlotS != "F";
                }))
            return fail("default plot-style graph or its NOD reactor changed on readback");
        const auto readbackColor = readback.dxfDbColorRawObjects.find(
            {readback.importGeneration, 0x50u});
        const auto readbackTypedColor = readback.dxfDbColorObjects.find(
            {readback.importGeneration, 0x50u});
        const auto readbackColorRoot = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_COLOR";
            });
        const auto readbackColorDictionary = readbackColorRoot
                == readback.namedObjectDictionary.m_entries.end()
            ? readback.dictionaries.end()
            : std::find_if(readback.dictionaries.begin(),
                readback.dictionaries.end(),
                [&readbackColorRoot](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == readbackColorRoot->m_handle;
                });
        if (readbackColor == readback.dxfDbColorRawObjects.end()
            || readbackTypedColor == readback.dxfDbColorObjects.end()
            || readbackColorRoot
                == readback.namedObjectDictionary.m_entries.end()
            || readbackColorDictionary == readback.dictionaries.end()
            || readbackTypedColor->second.parentHandle
                != readbackColorDictionary->handle
            || readbackTypedColor->second.bookName != "RAL CLASSIC"
            || readbackTypedColor->second.name != "RAL 7047"
            || !rawColorEqual(sourceRaw, readbackColor->second)
            || !std::any_of(readbackColor->second.groups.begin(),
                readbackColor->second.groups.end(),
                [](const DRW_Variant& group) {
                    return group.code() == 1071
                        && group.type() == DRW_Variant::INTEGER
                        && group.i_val() == -1026567985;
                }))
            return fail("DBCOLOR raw group and typed book/name fields failed readback");
    }
    std::cout << "Four-layer AC1021 default plot-style and DBCOLOR graphs pass admission; bad targets/raw mutation refuse, correction retries, and ASCII/Binary readback passes\n";
    return true;
}

bool ac1018MinimalRootGroupSource(const std::string& source) {
    const auto fail = [](const std::string& reason) { std::cerr << reason << '\n'; return false; };
    dx_data data; dx_iface importer;
    if (!importer.fileImport(source, &data, false) || data.sourceVersion != DRW::AC1018
        || !data.hasNamedObjectDictionary || data.namedObjectDictionary.m_entries.size() != 1u)
        return fail("minimal AC1018 source import failed");
    const auto root = data.namedObjectDictionary.handle;
    const auto child = data.namedObjectDictionary.m_entries.front().m_handle;
    auto& rootRaw = DxIfaceStandardDwgCaptureTestAccess::mutableStandardRaw(data, root);
    auto& childRaw = DxIfaceStandardDwgCaptureTestAccess::mutableStandardRaw(data, child);
    const auto rootBytes = rootRaw.m_rawBytes;
    const auto childBytes = childRaw.m_rawBytes;
    for (const auto* body : {&rootBytes, &childBytes}) {
        // Reconstruct an uncompressed frame from the exact captured body.
        // Corruption is deliberately not CRC-resealed; this is not a
        // corrupted compressed whole-file import.
        dwgBufferW framed;
        framed.putModularShort(static_cast<std::int32_t>(body->size()));
        framed.putBytes(body->data(), body->size());
        framed.putRawShort16(framed.crc16(0xC0C1u, 0u, framed.size()));
        auto bytes = framed.data();
        if (bytes.size() != body->size() + 4u) return fail("unexpected object-frame envelope");
        dwgBuffer buffer(bytes.data(), bytes.size(), nullptr);
        DwgObjectFrame frame;
        if (!frame.readAt(buffer, DRW::AC1018, 0u) || frame.body() != *body)
            return fail("reconstructed dictionary frame did not read");
        bytes[2] ^= 0x01u;
        if (frame.readAt(buffer, DRW::AC1018, 0u) || !frame.body().empty())
            return fail("unsealed corrupt dictionary frame accepted");
        bytes[2] ^= 0x01u;
        if (!frame.readAt(buffer, DRW::AC1018, 0u) || frame.body() != *body)
            return fail("dictionary frame retry failed");
    }
    std::uint32_t owner = DRW::NoHandle;
    if (!data.getCompleteDwgDictionaryOwner(root, owner) || owner != 0u
        || !data.getCompleteDwgDictionaryOwner(child, owner) || owner != root)
        return fail("minimal AC1018 source owner proof failed");
    const auto output = std::filesystem::temp_directory_path() /
        ("libdxfrw-ac1018-dictionary-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); } } cleanup{output};
    dx_iface exporter;
    const auto write = [&](bool binary) { return exporter.fileExport(output.string(), DRW::AC1018, binary, &data, true, true,
        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::RequireComplete); };
    std::string readbackFailure;
    const auto readback = [&]() {
        dx_data actual; dx_iface reader;
        if (!reader.fileImport(output.string(), &actual, false)) {
            readbackFailure = "fresh DXF import failed";
            return false;
        }
        if (!actual.hasNamedObjectDictionary) {
            readbackFailure = "fresh DXF has no NOD";
            return false;
        }
        const auto groupRoot = std::find_if(
            actual.namedObjectDictionary.m_entries.begin(),
            actual.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_GROUP";
            });
        const auto plotRoot = std::find_if(
            actual.namedObjectDictionary.m_entries.begin(),
            actual.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        const bool knownRootEntries = std::all_of(
            actual.namedObjectDictionary.m_entries.begin(),
            actual.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_GROUP"
                    || entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        if (groupRoot == actual.namedObjectDictionary.m_entries.end()
            || std::count_if(actual.namedObjectDictionary.m_entries.begin(),
                actual.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_GROUP";
                }) != 1
            || plotRoot == actual.namedObjectDictionary.m_entries.end()
            || std::count_if(actual.namedObjectDictionary.m_entries.begin(),
                actual.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME";
                }) != 1
            || !knownRootEntries) {
            readbackFailure = "unexpected NOD roots";
            for (const auto& entry : actual.namedObjectDictionary.m_entries)
                readbackFailure += " [" + entry.m_name + "="
                    + std::to_string(entry.m_handle) + "]";
            return false;
        }
        const auto target = groupRoot->m_handle;
        const auto matches = std::count_if(actual.dictionaries.begin(), actual.dictionaries.end(), [&](const DRW_Dictionary& value) {
            return value.handle == target && value.parentHandle == actual.namedObjectDictionary.handle && value.m_entries.empty();
        }) == 1;
        if (!matches)
            readbackFailure = "empty child dictionary target="
                + std::to_string(target) + " dictionaries="
                + std::to_string(actual.dictionaries.size());
        if (!matches)
            return false;
        if (actual.dictionaryWithDefaults.size() != 1u
            || actual.placeholders.size() + actual.rawPlaceholders.size()
                != 1u) {
            readbackFailure = "default plot-style pair counts="
                + std::to_string(actual.dictionaryWithDefaults.size()) + "/"
                + std::to_string(actual.placeholders.size()) + "/"
                + std::to_string(actual.rawPlaceholders.size());
            return false;
        }
        const DRW_DictionaryWithDefault& plot =
            actual.dictionaryWithDefaults.front();
        const bool typedPlaceholderMatches =
            actual.placeholders.size() == 1u
            && actual.placeholders.front().handle
                == plot.m_defaultEntryHandle
            && actual.placeholders.front().parentHandle == plot.handle;
        const bool rawPlaceholderMatches =
            actual.placeholders.empty()
            && actual.rawPlaceholders.size() == 1u
            && actual.rawPlaceholders.front().name == "ACDBPLACEHOLDER"
            && actual.rawPlaceholders.front().handle
                == plot.m_defaultEntryHandle
            && actual.rawPlaceholders.front().parentHandle == plot.handle
            && actual.rawPlaceholders.front().groups.size() == 2u;
        if (!typedPlaceholderMatches && !rawPlaceholderMatches) {
            readbackFailure = "Normal placeholder identity/owner changed";
            return false;
        }
        if (plotRoot->m_handle != plot.handle
            || plot.parentHandle != actual.namedObjectDictionary.handle
            || plot.m_defaultEntryHandle == 0u
            || plot.m_defaultEntryHandle == DRW::NoHandle
            || plot.m_entries.size() != 1u
            || plot.m_entries.front().m_name != "Normal"
            || plot.m_entries.front().m_handle
                != plot.m_defaultEntryHandle) {
            readbackFailure = "default plot-style NOD/dictionary/placeholder closure changed";
            return false;
        }
        return true;
    };
    for (const bool binary : {false, true}) {
        if (!write(binary))
            return fail("minimal AC1018 source write failed: "
                + exporter.extensionGraphFailureDetail());
        if (!readback())
            return fail("minimal AC1018 source readback failed: "
                + readbackFailure);
        // The scratch producer's source spans are independently checked in the
        // companion receipt; flip one bit in each role/boundary/padding field.
        for (unsigned fault = 0; fault < 6u; ++fault) {
            const std::string sentinel = "prior destination";
            { std::ofstream stream(output, std::ios::binary); stream << sentinel; }
            auto& raw = fault == 1u || fault == 4u ? childRaw : rootRaw;
            const std::size_t bit = fault == 0u ? 189u : fault == 1u ? 83u
                : fault == 2u ? 197u : fault == 3u ? 2u
                : fault == 4u ? 103u : 215u;
            if (bit >= raw.m_rawBytes.size() * 8u) return fail("test source span changed");
            raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            const bool accepted = write(binary);
            std::ifstream prior(output, std::ios::binary);
            const std::string actual((std::istreambuf_iterator<char>(prior)), {});
            rootRaw.m_rawBytes = rootBytes; childRaw.m_rawBytes = childBytes;
            if (accepted || actual != sentinel || !write(binary) || !readback())
                return fail("AC1018 source corruption was published or retry failed");
        }
        const auto entries = data.namedObjectDictionary.m_entries;
        const auto dictionaries = data.dictionaries;
        for (unsigned fault = 0; fault < 4u; ++fault) {
            const auto it = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
                [child](const DRW_Dictionary& value) { return value.handle == child; });
            if (it == data.dictionaries.end()) return fail("AC1018 group dictionary missing from source");
            if (fault == 0u) data.namedObjectDictionary.m_entries.clear();
            if (fault == 1u) data.dictionaries.erase(it);
            if (fault == 2u) it->m_entries.push_back({"EXTRA", root});
            if (fault == 3u) it->parentHandle = 0u;
            { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
            const bool accepted = write(binary);
            std::ifstream prior(output, std::ios::binary);
            const std::string actual((std::istreambuf_iterator<char>(prior)), {});
            data.namedObjectDictionary.m_entries = entries;
            data.dictionaries = dictionaries;
            if (accepted || actual != "prior destination" || !write(binary) || !readback())
                return fail("edited AC1018 graph was published or retry failed");
        }
    }
    std::cout << "AC1018 minimal NOD/group wire and transaction controls PASS\n";
    return true;
}

bool sunStudyDxfGraph(const std::string& source) {
    dx_data data; dx_iface importer;
    if (!importer.enableWholeDxfSourceObservation()
        || !importer.fileImport(source, &data, false) || data.sunStudies.size() != 1u
        || data.rawSunStudies.size() != 1u || data.dictionaries.empty())
        return fail("SUNSTUDY typed/raw import failed");
    const auto version = data.sourceVersion;
    if (version != DRW::AC1024 && version != DRW::AC1027 && version != DRW::AC1032)
        return fail("unexpected SUNSTUDY test source revision");
    const auto output = std::filesystem::temp_directory_path() /
        ("libdxfrw-sunstudy-graph-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); } } cleanup{output};
    struct Exporter : dx_iface {
        std::function<void()> afterObjects;
        void writeObjects() override { dx_iface::writeObjects(); if (afterObjects) afterObjects(); }
    } exporter;
    const auto write = [&](bool binary) { return exporter.fileExport(output.string(), version, binary,
        &data, false, true, dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::RequireComplete); };
    const auto check = [&]() {
        dx_data actual; dx_iface reader;
        if (!reader.fileImport(output.string(), &actual, false) || actual.sunStudies.size() != 1u
            || !actual.hasNamedObjectDictionary) return false;
        const auto& study = actual.sunStudies.front();
        const auto owner = std::find_if(actual.dictionaries.begin(), actual.dictionaries.end(),
            [&](const DRW_Dictionary& dictionary) { return dictionary.handle == study.parentHandle; });
        const auto groupEntry = std::find_if(actual.namedObjectDictionary.m_entries.begin(),
            actual.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "ACAD_GROUP"; });
        if (groupEntry == actual.namedObjectDictionary.m_entries.end()) return false;
        const auto group = std::find_if(actual.dictionaries.begin(), actual.dictionaries.end(),
            [&](const DRW_Dictionary& dictionary) { return dictionary.handle == groupEntry->m_handle; });
        const auto plotStyleEntry = std::find_if(actual.namedObjectDictionary.m_entries.begin(),
            actual.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "ACAD_PLOTSTYLENAME"; });
        const auto plotStyle = plotStyleEntry == actual.namedObjectDictionary.m_entries.end()
            ? actual.dictionaryWithDefaults.end()
            : std::find_if(actual.dictionaryWithDefaults.begin(), actual.dictionaryWithDefaults.end(),
                [&](const DRW_DictionaryWithDefault& dictionary) {
                    return dictionary.handle == plotStyleEntry->m_handle;
                });
        return owner != actual.dictionaries.end() && owner->parentHandle == actual.namedObjectDictionary.handle
            && actual.namedObjectDictionary.m_entries.size() == 3u
            && std::count_if(actual.namedObjectDictionary.m_entries.begin(), actual.namedObjectDictionary.m_entries.end(),
                [&](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "MY_SUNSTUDIES" && entry.m_handle == owner->handle
                        && entry.m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
                }) == 1
            && plotStyleEntry != actual.namedObjectDictionary.m_entries.end()
            && plotStyleEntry->m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            && plotStyle != actual.dictionaryWithDefaults.end()
            && plotStyle->parentHandle == actual.namedObjectDictionary.handle
            && plotStyle->hasCompleteDxfPayload() && plotStyle->m_entries.size() == 1u
            && plotStyle->m_entries.front().m_name == "Normal"
            && plotStyle->m_entries.front().m_handle == plotStyle->m_defaultEntryHandle
            && actual.hasSingleSuccessfulDictionaryDefaultImport()
            && groupEntry->m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            && group != actual.dictionaries.end() && group->parentHandle == actual.namedObjectDictionary.handle
            && group->m_entries.empty() && group->handle != owner->handle && group->handle != study.handle
            && study.reactorHandles == std::vector<std::uint32_t>{owner->handle}
            && owner->m_entries.size() == 1u && owner->m_entries.front().m_handle == study.handle
            && study.m_setupName == "Morning" && study.m_dates.size() == 1u
            && study.m_dates[0].m_julianDay == 2460000 && study.m_dates[0].m_milliseconds == 3600000
            && study.m_hours == std::vector<bool>({true, false});
    };
    const auto savedStudies = data.sunStudies;
    const auto savedRoot = data.namedObjectDictionary;
    const auto savedDictionaries = data.dictionaries;
    const auto savedRaw = data.rawSunStudies.front();
    const auto savedClasses = data.dxfClasses;
    for (const bool binary : {false, true}) {
        if (!write(binary) || !check()) return fail("SUNSTUDY graph output/readback failed");
        for (unsigned fault = 0u; fault < 15u; ++fault) {
            { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
            if (fault == 0u) data.sunStudies.front().m_viewHandle = 0x100u;
            if (fault == 1u) data.sunStudies.front().m_dates.front().m_milliseconds += 1;
            if (fault == 2u) data.sunStudies.front().reactorHandles.clear();
            if (fault == 3u) data.sunStudies.front().m_setupName = "changed";
            if (fault == 4u) data.dictionaries.front().parentHandle = 0u;
            if (fault == 5u) data.dictionaries.front().m_entries.clear();
            if (fault == 6u) data.namedObjectDictionary.m_entries.clear();
            if (fault == 7u) data.rawSunStudies.front().groups.emplace_back(999, std::string("unmodeled"));
            if (fault == 8u) data.sunStudies.clear();
            if (fault == 9u) data.sunStudies.front().handle = data.namedObjectDictionary.handle;
            if (fault == 10u) data.sunStudies.front().handle = data.dictionaries.front().handle;
            if (fault == 11u) data.dictionaries.push_back(data.dictionaries.front());
            if (fault == 12u) data.sunStudies.push_back(data.sunStudies.front());
            if (fault == 13u) data.dxfClasses.front().instanceCount = 2;
            if (fault == 14u) data.dxfClasses.push_back(data.dxfClasses.front());
            const bool accepted = write(binary);
            std::ifstream prior(output, std::ios::binary);
            const std::string actual((std::istreambuf_iterator<char>(prior)), {});
            data.sunStudies = savedStudies; data.namedObjectDictionary = savedRoot;
            data.dictionaries = savedDictionaries; data.rawSunStudies.front() = savedRaw;
            data.dxfClasses = savedClasses;
            if (accepted || actual != "prior destination" || !write(binary) || !check())
                return fail("SUNSTUDY input mutation was published or retry failed");
        }
        { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
        exporter.afterObjects = [&]() { data.dictionaries.front().m_entries.clear(); };
        const bool accepted = write(binary); exporter.afterObjects = {};
        std::ifstream prior(output, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(prior)), {});
        data.dictionaries = savedDictionaries;
        if (accepted || actual != "prior destination" || !write(binary) || !check())
            return fail("late SUNSTUDY owner mutation was published or retry failed");

        // Re-import the emitted NOD + generated empty GROUP graph with a new
        // observation. Every source identity and edge must remain bound.
        dx_data repeated; dx_iface repeatedReader;
        if (!repeatedReader.enableWholeDxfSourceObservation()
            || !repeatedReader.fileImport(output.string(), &repeated, false)
            || repeated.namedObjectDictionary.m_entries.size() != 3u)
            return fail("SUNSTUDY emitted graph failed fresh source qualification");
        const auto repeatRoot = repeated.namedObjectDictionary;
        const auto repeatDictionaries = repeated.dictionaries;
        const auto groupHandle = repeatRoot.m_entries[1].m_handle;
        const auto repeatWrite = [&]() { return exporter.fileExport(output.string(), version, binary,
            &repeated, false, true, dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::RequireComplete); };
        for (unsigned fault = 0u; fault < 8u; ++fault) {
            auto group = std::find_if(repeated.dictionaries.begin(), repeated.dictionaries.end(),
                [&](const DRW_Dictionary& value) { return value.handle == groupHandle; });
            if (group == repeated.dictionaries.end()) return fail("SUNSTUDY GROUP source missing");
            if (fault == 0u) repeated.namedObjectDictionary.m_entries.pop_back();
            if (fault == 1u) repeated.namedObjectDictionary.m_entries[1].m_handle = repeated.sunStudies.front().handle;
            if (fault == 2u) repeated.namedObjectDictionary.m_entries[1].m_name = "OTHER";
            if (fault == 3u) repeated.namedObjectDictionary.m_entries[1].m_dxfHandleCode = DRW_Dictionary::Entry::DxfHandleCode::HardOwner;
            if (fault == 4u) group->parentHandle = 0u;
            if (fault == 5u) group->m_entries.push_back({"EXTRA", repeated.sunStudies.front().handle});
            if (fault == 6u) repeated.dictionaries.erase(group);
            if (fault == 7u) repeated.dictionaries.push_back(*group);
            { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
            const bool badAccepted = repeatWrite();
            std::ifstream saved(output, std::ios::binary);
            const std::string prior((std::istreambuf_iterator<char>(saved)), {});
            repeated.namedObjectDictionary = repeatRoot; repeated.dictionaries = repeatDictionaries;
            if (badAccepted || prior != "prior destination" || !repeatWrite() || !check())
                return fail("SUNSTUDY repeat graph mutation was published or retry failed");
        }
        { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
        exporter.afterObjects = [&]() { repeated.namedObjectDictionary.m_entries[1].m_handle = 0u; };
        const bool lateAccepted = repeatWrite(); exporter.afterObjects = {};
        std::ifstream saved(output, std::ios::binary);
        const std::string latePrior((std::istreambuf_iterator<char>(saved)), {});
        repeated.namedObjectDictionary = repeatRoot;
        if (lateAccepted || latePrior != "prior destination" || !repeatWrite() || !check())
            return fail("late SUNSTUDY repeat graph edit was published or retry failed");
    }
    for (const bool binary : {false, true}) {
        for (const auto target : {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
            if (target == version) continue;
            { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
            const bool accepted = exporter.fileExport(output.string(), target, binary,
                &data, false, true);
            std::ifstream prior(output, std::ios::binary);
            const std::string actual((std::istreambuf_iterator<char>(prior)), {});
            if (accepted || actual != "prior destination" || !write(binary) || !check())
                return fail("SUNSTUDY neighboring target was published or retry failed");
        }
    }
    {
        dx_data unobserved; dx_iface unobservedReader;
        if (!unobservedReader.fileImport(source, &unobserved, false))
            return fail("SUNSTUDY unobserved source import failed");
        { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
        const bool accepted = exporter.fileExport(output.string(), version, false,
            &unobserved, false, true);
        std::ifstream prior(output, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(prior)), {});
        if (accepted || actual != "prior destination" || !write(false) || !check())
            return fail("SUNSTUDY unobserved source was published or retry failed");
    }
    const auto unsupported = output.string() + ".input.dxf";
    struct InputCleanup { std::string path; ~InputCleanup() { std::error_code error; std::filesystem::remove(path, error); } } inputCleanup{unsupported};
    for (unsigned fault = 0u; fault < 8u; ++fault) {
        std::ifstream input(source, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(input)), {});
        if (fault == 0u) {
            const std::string marker = "294\n0\n  0\nENDSEC";
            const auto position = text.find(marker);
            if (position == std::string::npos) return fail("SUNSTUDY unknown-tag marker missing");
            text.insert(position + std::string("294\n0\n").size(), "300\nunmodeled\n");
        } else if (fault < 3u) {
            const std::string marker = "100\nAcDbDictionary\n";
            auto position = text.find(marker);
            if (fault == 2u && position != std::string::npos) position = text.find(marker, position + marker.size());
            if (position == std::string::npos) return fail("dictionary unknown-tag marker missing");
            text.insert(position + marker.size(), "300\nunmodeled\n");
        } else if (fault < 5u) {
            const std::string marker = fault == 3u ? "350\nE0\n" : "350\nF0\n";
            const auto position = text.find(marker);
            if (position == std::string::npos) return fail("dictionary role marker missing");
            text.replace(position, 3u, "360");
        } else if (fault == 5u) {
            const auto position = text.find(" 90\n1153\n");
            if (position == std::string::npos) return fail("CLASS extra-field marker missing");
            text.insert(position, "300\nunmodeled-class-field\n");
        } else if (fault == 6u) {
            const auto position = text.find(" 91\n1\n");
            if (position == std::string::npos) return fail("CLASS count marker missing");
            text.replace(position, std::string(" 91\n1\n").size(), " 91\n2\n");
        } else {
            const char* sourceVersion = version == DRW::AC1024 ? "AC1024"
                : version == DRW::AC1027 ? "AC1027" : "AC1032";
            const auto position = text.find(sourceVersion);
            if (position == std::string::npos) return fail("SUNSTUDY version marker missing");
            text.replace(position, 6u, "AC1021");
        }
        { std::ofstream outputSource(unsupported, std::ios::binary); outputSource << text; }
        dx_data bad; dx_iface badReader;
        if (!badReader.enableWholeDxfSourceObservation()
            || !badReader.fileImport(unsupported, &bad, false) || bad.sunStudies.size() != 1u)
            return fail("unmodeled SUNSTUDY source did not import tolerantly");
        { std::ofstream stream(output, std::ios::binary); stream << "prior destination"; }
        const bool unsupportedAccepted = exporter.fileExport(output.string(),
            fault == 7u ? DRW::AC1021 : version, false, &bad, false, true);
        std::ifstream prior(output, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(prior)), {});
        if (unsupportedAccepted || actual != "prior destination" || !write(false) || !check())
            return fail("unmodeled SUNSTUDY source was published or valid retry failed");
    }
    std::cout << "SUNSTUDY DXF graph output and transaction controls PASS\n";
    return true;
}

static bool inventoryPhysicalAc1018SatV1(const std::string& sourcePath) {
    const auto fail = [](const char* reason) {
        std::cerr << "AC1018 physical SAT-v1 inventory: " << reason << '\n';
        return false;
    };
    dx_data source;
    dx_iface importer;
    if (!importer.fileImport(sourcePath, &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018)
        return fail("could not import the AC1018 source");
    std::set<std::uint32_t> handles;
    std::size_t count = 0u;
    std::size_t totalBytes = 0u;
    std::size_t largestBytes = 0u;
    std::uint32_t largestHandle = 0u;
    const auto inspectBlock = [&handles, &count, &totalBytes, &largestBytes,
                               &largestHandle](const dx_ifaceBlock* block) {
        if (block == nullptr) return true;
        for (const DRW_Entity* entity : block->ent) {
            const auto* modeler = dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler == nullptr || modeler->eType != DRW::E3DSOLID
                || modeler->m_modelerVersion != 1u
                || modeler->m_dwgSourceVersion != DRW::AC1018
                || modeler->m_dwgAcisPayload.empty())
                continue;
            if (modeler->handle == DRW::NoHandle
                || !handles.insert(modeler->handle).second)
                return false;
            ++count;
            totalBytes += modeler->m_dwgAcisPayload.size();
            if (modeler->m_dwgAcisPayload.size() > largestBytes) {
                largestBytes = modeler->m_dwgAcisPayload.size();
                largestHandle = modeler->handle;
            }
            std::cout << "handle=0x" << std::hex << modeler->handle << std::dec
                      << " satBytes=" << modeler->m_dwgAcisPayload.size()
                      << " objectBytes=" << modeler->m_objectSize
                      << " payloadRanges=" << modeler->m_payloadRanges.size()
                      << " layer=" << modeler->layer << '\n';
        }
        return true;
    };
    if (!inspectBlock(source.mBlock))
        return fail("modeler handles are null or duplicated");
    for (const dx_ifaceBlock* block : source.blocks) {
        if (!inspectBlock(block))
            return fail("modeler handles are null or duplicated");
    }
    if (count == 0u)
        return fail("no parsed AC1018 3DSOLID SAT-v1 carriers were available");
    std::cout << "count=" << count << " totalSatBytes=" << totalBytes
              << " largestHandle=0x" << std::hex << largestHandle << std::dec
              << " largestSatBytes=" << largestBytes << '\n';
    return true;
}

static bool physicalAc1024WireframePresence(const std::string& sourcePath) {
    const auto fail = [](const char* reason) {
        std::cerr << "AC1024 physical wireframe presence: " << reason << '\n';
        return false;
    };
    dx_data source;
    dx_iface importer;
    if (!importer.fileImport(sourcePath, &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("could not import the AC1024 source");

    const std::set<std::uint32_t> expectedHandles{
        0x183u, 0x191u, 0x195u, 0x1DAu, 0x20Fu};
    std::set<std::uint32_t> seenHandles;
    const auto inspectBlock = [&expectedHandles, &seenHandles](
                                  const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            const auto* modeler =
                dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler == nullptr || modeler->eType != DRW::E3DSOLID)
                continue;
            if (expectedHandles.find(modeler->handle)
                    == expectedHandles.end()
                || !modeler->m_hasWireframe
                || modeler->m_dwgAcisPayload.empty()
                || !seenHandles.insert(modeler->handle).second)
                return false;
        }
        return true;
    };
    if (!inspectBlock(source.mBlock))
        return fail("unexpected, duplicate, or unqualified modeler record");
    for (const dx_ifaceBlock* block : source.blocks) {
        if (!inspectBlock(block))
            return fail("unexpected, duplicate, or unqualified modeler record");
    }
    if (seenHandles != expectedHandles)
        return fail("wireframe-positive source handles did not all decode");
    std::cout << "AC1024 physical wireframe presence: "
              << seenHandles.size()
              << " inline-SAB 3DSOLID records matched LibreDWG\n";
    return true;
}

static bool readHeaderInteger(const DRW_Header& header, const char* name,
                              int expectedCode, int& value) {
    auto found = header.vars.find(name);
    if (found == header.vars.end() && name[0] == '$')
        found = header.vars.find(name + 1);
    if (found == header.vars.end() || found->second == nullptr
        || found->second->type() != DRW_Variant::INTEGER
        || found->second->code() != expectedCode)
        return false;
    value = found->second->i_val();
    return true;
}

static bool physicalAc1018SatV1Projection(const std::string& sourcePath,
                                          std::uint32_t requestedHandle) {
    const auto fail = [](const char* reason) {
        std::cerr << "AC1018 physical SAT-v1 projection: " << reason << '\n';
        return false;
    };
    dx_data source;
    dx_iface importer;
    if (!importer.fileImport(sourcePath, &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018)
        return fail("could not import the AC1018 source");
    int sourceUnits = -1;
    if (!readHeaderInteger(source.headerC, "$INSUNITS", 70, sourceUnits)) {
        const auto found = source.headerC.vars.find("$INSUNITS");
        const auto unprefixed = source.headerC.vars.find("INSUNITS");
        const auto actual = found != source.headerC.vars.end()
            ? found : unprefixed;
        std::cerr << "source INSUNITS entry="
                  << (actual == source.headerC.vars.end() ? "missing"
                      : actual->second == nullptr ? "null"
                      : ("code=" + std::to_string(actual->second->code())
                         + " type=" + std::to_string(actual->second->type())
                         + " value=" + std::to_string(actual->second->i_val())))
                  << '\n';
        return fail("source DWG did not retain a typed INSUNITS value");
    }
    if (sourceUnits != 4)
        return fail("source DWG unit value is not millimeters");

    const DRW_ModelerGeometry* selected = nullptr;
    const dx_ifaceBlock* selectedBlock = nullptr;
    unsigned requestedMatches = 0u;
    const auto findInBlock = [&selected, &selectedBlock, &requestedMatches,
                              requestedHandle](
            const dx_ifaceBlock* block) {
        if (block == nullptr) return;
        for (const DRW_Entity* entity : block->ent) {
            const auto* modeler = dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler == nullptr || modeler->eType != DRW::E3DSOLID
                || modeler->m_modelerVersion != 1u
                || modeler->m_dwgSourceVersion != DRW::AC1018
                || modeler->m_dwgAcisPayload.empty())
                continue;
            if (requestedHandle != 0u && modeler->handle != requestedHandle)
                continue;
            if (requestedHandle != 0u) {
                ++requestedMatches;
                selected = modeler;
                selectedBlock = block;
                continue;
            }
            if (selected == nullptr
                || modeler->m_dwgAcisPayload.size()
                    > selected->m_dwgAcisPayload.size()) {
                selected = modeler;
                selectedBlock = block;
            }
        }
    };
    findInBlock(source.mBlock);
    for (const dx_ifaceBlock* block : source.blocks)
        findInBlock(block);
    if (requestedHandle != 0u && requestedMatches != 1u)
        return fail("requested source handle is missing or ambiguous");
    if (selected == nullptr || selectedBlock == nullptr)
        return fail("no parsed AC1018 3DSOLID SAT-v1 carrier was available");
    // LibreDWG 0.14 reports wireframe_data_present=0 for all 48 3DSOLID
    // records in this exact hash-bound source. Keep the independent field
    // comparison alongside the carrier projection check.
    if (selected->m_hasWireframe)
        return fail("source wireframe-presence bit differs from LibreDWG");

    dx_data projection;
    projection.sourceVersion = DRW::AC1018;
    projection.sourceFormat = dx_source_format::DWG;
    projection.headerC = source.headerC;
    // Copy only the DRW_Block metadata. dx_ifaceBlock's implicit assignment
    // also copies its owned `ent` pointers, which would duplicate source
    // entities here and double-delete them when the projection is destroyed.
    static_cast<DRW_Block&>(*projection.mBlock)
        = static_cast<const DRW_Block&>(*selectedBlock);
    projection.layers = source.layers;
    projection.appIds = source.appIds;
    projection.blockRecords = source.blockRecords;
    DRW_ModelerGeometry* projectedModeler = nullptr;
    try {
        auto projectedSolid = std::make_unique<DRW_ModelerGeometry>(*selected);
        projectedModeler = projectedSolid.get();
        projection.mBlock->ent.push_back(projectedSolid.get());
        projectedSolid.release();
    } catch (...) {
        return fail("could not copy the selected modeler record");
    }
    if (projectedModeler == nullptr
        || projectedModeler->m_payloadRanges.empty())
        return fail("selected modeler payload range is unavailable");

    const auto directory = std::filesystem::temp_directory_path()
        / "libdxfrw-ac1018-sat-v1-physical-projection";
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) return fail("could not create scratch output directory");
    dx_iface exporter;
    unsigned readbacks = 0u;
    std::uint32_t readbackHandle = 0u;
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary ? "solid-binary.dxf"
                                                 : "solid-ascii.dxf");
        {
            std::ofstream prior(output, std::ios::binary);
            prior << "prior destination";
            if (!prior) return fail("could not seed the output destination");
        }
        DRW_ModelerPayloadRange& range =
            projectedModeler->m_payloadRanges.front();
        const std::size_t originalDeclaredByteSize = range.m_declaredByteSize;
        ++range.m_declaredByteSize;
        const bool rejected = !exporter.fileExport(
            output.string(), DRW::AC1018, binary, &projection, false, false);
        range.m_declaredByteSize = originalDeclaredByteSize;
        std::ifstream prior(output, std::ios::binary);
        const std::string priorBytes((std::istreambuf_iterator<char>(prior)), {});
        if (!rejected || priorBytes != "prior destination")
            return fail("invalid physical SAT range changed the destination");
        if (!exporter.fileExport(output.string(), DRW::AC1018, binary,
                                 &projection, false, false))
            return fail("corrected physical SAT range retry was refused");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false))
            return fail("fresh DXF readback failed");
        int readbackUnits = -1;
        if (!readHeaderInteger(readback.headerC, "$INSUNITS", 70,
                               readbackUnits)
            || readbackUnits != sourceUnits)
            return fail("selected SAT projection changed source $INSUNITS");
        const DRW_ModelerGeometry* actual = nullptr;
        for (const DRW_Entity* entity : readback.mBlock->ent) {
            const auto* modeler = dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler != nullptr && modeler->eType == DRW::E3DSOLID) {
                if (actual != nullptr)
                    return fail("readback contains multiple 3DSOLID records");
                actual = modeler;
            }
        }
        if (actual == nullptr || actual->m_dxfPayloadChunks.empty()
            || actual->m_rawBytes.empty())
            return fail("readback did not retain the selected ACIS text chunks");
        if (actual->handle == 0u || actual->layer != selected->layer
            || actual->extData.size() != selected->extData.size()) {
            return fail("readback changed the selected handle, layer, or EED field count");
        }
        if (readbackHandle != 0u && readbackHandle != actual->handle)
            return fail("ASCII and Binary outputs assigned different solid identities");
        readbackHandle = actual->handle;
        for (std::size_t i = 0u; i < selected->extData.size(); ++i) {
            const auto& expectedEed = selected->extData[i];
            const auto& actualEed = actual->extData[i];
            if (!expectedEed || !actualEed
                || actualEed->code() != expectedEed->code()
                || actualEed->type() != expectedEed->type())
                return fail("readback changed the selected EED field shape");
            if (expectedEed->type() == DRW_Variant::STRING
                && (!expectedEed->c_str() || !actualEed->c_str()
                    || std::string_view(expectedEed->c_str())
                        != std::string_view(actualEed->c_str())))
                return fail("readback changed a selected EED string dependency");
        }
        std::string expected;
        const std::string_view sat(
            reinterpret_cast<const char*>(selected->m_dwgAcisPayload.data()),
            selected->m_dwgAcisPayload.size());
        std::size_t lineStart = 0u;
        while (lineStart < sat.size()) {
            std::size_t lineEnd = sat.find('\n', lineStart);
            if (lineEnd == std::string_view::npos) lineEnd = sat.size();
            std::size_t contentEnd = lineEnd;
            if (contentEnd > lineStart && sat[contentEnd - 1u] == '\r')
                --contentEnd;
            if (contentEnd > lineStart) {
                if (!expected.empty()) expected.push_back('\n');
                expected.append(sat.data() + lineStart, contentEnd - lineStart);
            }
            if (lineEnd == sat.size()) break;
            lineStart = lineEnd + 1u;
        }
        if (!expected.empty()) expected.push_back('\n');
        std::vector<std::uint8_t> decoded = actual->m_rawBytes;
        for (std::uint8_t& byte : decoded) {
            const auto value = byte;
            if (value > 0x20u)
                byte = static_cast<std::uint8_t>(0x9Fu - value);
        }
        const auto differs = std::mismatch(decoded.begin(), decoded.end(),
            expected.begin(), expected.end(),
            [](std::uint8_t actualByte, char expectedByte) {
                return actualByte == static_cast<std::uint8_t>(expectedByte);
            });
        if (decoded.size() != expected.size() || differs.first != decoded.end()) {
            std::cerr << "SAT payload sizes: expected=" << expected.size()
                      << " decoded=" << decoded.size();
            if (differs.first != decoded.end())
                std::cerr << " first-difference="
                          << std::distance(decoded.begin(), differs.first)
                          << " expected-byte="
                          << static_cast<unsigned>(static_cast<std::uint8_t>(*differs.second))
                          << " decoded-byte=" << static_cast<unsigned>(*differs.first);
            std::cerr << '\n';
            return fail("readback SAT text differs from the selected DWG payload");
        }
        ++readbacks;
    }
    std::cout << "AC1018 physical SAT-v1 projection: source handle 0x"
              << std::hex << selected->handle << " -> 0x" << readbackHandle
              << std::dec << ", "
              << readbacks << " ASCII/Binary readbacks\n";
    return true;
}

// Scoped controls for decoded source mutations; this is not a malformed-DWG
// producer test. The caller creates a fresh scratch directory and passes two
// retained AC1024 inputs. Outputs remain there for independent peer readback.
bool physicalAc1024ArchitecturalFullExportControls(
        const std::filesystem::path& architecturalPath,
        const std::filesystem::path& mechanicalPath,
        const std::filesystem::path& outputDirectory) {
    dx_iface reader, other, mechanical;
    dx_data source, otherSource, mechanicalSource;
    const auto import = [](dx_iface& iface, dx_data& data,
                           const std::filesystem::path& path) {
        return iface.fileImport(path.string(), &data, false)
            && data.sourceFormat == dx_source_format::DWG
            && data.sourceVersion == DRW::AC1024;
    };
    if (!std::filesystem::is_directory(outputDirectory)
        || !import(reader, source, architecturalPath)
        || !import(other, otherSource, architecturalPath)
        || !import(mechanical, mechanicalSource, mechanicalPath))
        return fail("AC1024 architectural/mechanical source import failed");
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    if (!Access::architecturalQualified(reader, source)
        || !Access::architecturalQualified(other, otherSource)
        || !Access::architecturalCrossImportControls(reader, source, other, otherSource)
        || !Access::architecturalCrossImportControls(reader, source, mechanical, mechanicalSource))
        return fail("architectural initial or cross-import control failed");
    if (!Access::architecturalDictionaryBudgetControls(reader, source))
        return fail("architectural dictionary budget boundary failed");
    if (!Access::mechanicalLargeDictionaryControls(mechanical, mechanicalSource))
        return fail("existing mechanical route changed with unrelated dictionaries");
    if (source.layers.empty()) return fail("architectural layer is absent");
    auto& layer = source.layers.front();
    const auto& spans = layer.dwgHandleFieldSpans();
    const auto material = std::find_if(spans.begin(), spans.end(),
        [](const auto& span) { return span.m_name == "material"; });
    if (material == spans.end() || !material->m_parseComplete
        || material->m_bitSize != 16u) return fail("layer material span missing");
    const auto materialStartBit = material->m_startBit;
    auto& layerBytes = Access::architecturalLayerSource(source, layer.handle).m_raw.m_rawBytes;
    const auto bit = materialStartBit + 8u;
    if (bit >= layerBytes.size() * 8u) return fail("layer mutation span outside frame");
    auto& control = Access::architecturalControlBytes(reader);
    auto& root = Access::architecturalRootBytes(source);
    const auto app = std::find_if(source.appIds.begin(), source.appIds.end(),
        [](const DRW_AppId& value) { return value.name != "ACAD"; });
    if (control.empty() || root.empty() || app == source.appIds.end())
        return fail("architectural control, NOD, or additional APPID missing");
    const auto originalAppName = app->name;
    const auto duplicateLayer = layer;
    const auto originalOwner = layer.parentHandle;
    const auto originalLayerBytes = layerBytes;
    auto& layerRaw = Access::architecturalLayerSource(source, layer.handle).m_raw;
    const auto originalLayerSize = layerRaw.m_objectSize;
    const auto originalBodyBits = layerRaw.m_bodyBitSize;
    const auto setBit = [&](std::size_t position, bool value) {
        auto& byte = layerBytes[position / 8u];
        const auto mask = static_cast<std::uint8_t>(0x80u >> (position % 8u));
        byte = value ? static_cast<std::uint8_t>(byte | mask)
                     : static_cast<std::uint8_t>(byte & ~mask);
    };
    struct Mutation {
        const char* label;
        std::function<void()> apply;
        std::function<void()> restore;
    };
    const std::vector<Mutation> mutations{
        {"duplicate layer", [&] { source.layers.push_back(duplicateLayer); }, [&] { source.layers.pop_back(); }},
        {"missing layer", [&] { source.layers.erase(source.layers.begin()); },
            [&] { source.layers.insert(source.layers.begin(), duplicateLayer); }},
        {"layer owner", [&] { source.layers.front().parentHandle ^= 1u; },
            [&] { source.layers.front().parentHandle = originalOwner; }},
        {"layer material role", [&] { setBit(materialStartBit + 3u, false); },
            [&] { layerBytes = originalLayerBytes; }},
        {"wide material alias", [&] {
            const auto requiredBytes = (materialStartBit + 48u + 7u) / 8u;
            if (layerBytes.size() < requiredBytes) {
                const auto extra = requiredBytes - layerBytes.size();
                layerBytes.resize(requiredBytes, 0u);
                layerRaw.m_objectSize = static_cast<std::uint32_t>(layerBytes.size());
                layerRaw.m_bodyBitSize += static_cast<std::uint32_t>(extra * 8u);
            }
            const std::uint8_t alias[] = {0x55u, 1u, 0u, 0u, 0u, 0x98u};
            for (std::size_t i = 0; i < 48u; ++i)
                setBit(materialStartBit + i, (alias[i / 8u] & (0x80u >> (i % 8u))) != 0u);
        }, [&] {
            layerBytes = originalLayerBytes;
            layerRaw.m_objectSize = originalLayerSize;
            layerRaw.m_bodyBitSize = originalBodyBits;
        }},
        {"control type", [&] { control[0] ^= 0x80u; }, [&] { control[0] ^= 0x80u; }},
        {"NOD type", [&] { root[0] ^= 0x80u; }, [&] { root[0] ^= 0x80u; }},
        {"layer material target", [&] { layerBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u)); },
            [&] { layerBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u)); }},
        {"additional APPID name", [&] { app->name = originalAppName + "_changed"; },
            [&] { app->name = originalAppName; }}
    };
    const std::string sentinel = "architectural destination preserved\n";
    for (const bool binary : {false, true}) {
        const auto out = outputDirectory / (binary ? "architectural-binary.dxf" : "architectural-ascii.dxf");
        if (std::filesystem::exists(out)) return fail("test output already exists");
        const auto write = [&]() {
            return reader.fileExport(out.string(), DRW::AC1024, binary, &source,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        const auto contents = [&]() {
            std::ifstream in(out, std::ios::binary);
            return std::string{std::istreambuf_iterator<char>(in), {}};
        };
        if (!write()) return fail("architectural initial strict export failed");
        const auto expected = contents();
        if (expected.empty()) return fail("architectural initial export empty");
        for (const auto& mutation : mutations) {
            mutation.apply();
            const bool sourceRejected = !Access::architecturalQualified(reader, source);
            { std::ofstream seeded(out, std::ios::binary | std::ios::trunc);
              if (!seeded || !(seeded << sentinel)) { mutation.restore(); return fail("could not seed sentinel"); } }
            const bool wrote = write();
            const bool preserved = contents() == sentinel;
            mutation.restore();
            if (!sourceRejected || wrote || !preserved
                || !Access::architecturalQualified(reader, source)
                || !write() || contents() != expected) {
                std::cerr << "architectural mutation failed: " << mutation.label
                          << " binary=" << binary << '\n';
                return false;
            }
        }
    }
    std::cerr << "PASS: cross-import, legacy mechanical budget, both encodings and nine source mutation/refusal/same-adapter retry controls\n";
    return true;
}

namespace {
constexpr int kNoAdapterCommand = std::numeric_limits<int>::min();

int dispatchAdapterCommandGroup1(int argc, char** argv) {
    if (argc == 5 && std::string(argv[1]) == "--ac1024-architectural-full-export-controls")
        return physicalAc1024ArchitecturalFullExportControls(argv[2], argv[3], argv[4]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--modeler-ac1024-wireframe-presence")
        return physicalAc1024WireframePresence(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--modeler-ac1018-physical-sat-v1-inventory") {
        return inventoryPhysicalAc1018SatV1(argv[2]) ? 0 : 1;
    }
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--modeler-ac1018-physical-sat-v1-projection") {
        std::uint32_t requestedHandle = 0u;
        if (argc == 4) {
            try {
                const auto parsed = std::stoull(argv[3], nullptr, 0);
                if (parsed == 0u || parsed > std::numeric_limits<std::uint32_t>::max())
                    return 2;
                requestedHandle = static_cast<std::uint32_t>(parsed);
            } catch (...) {
                return 2;
            }
        }
        return physicalAc1018SatV1Projection(argv[2], requestedHandle) ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-scalar-override-output")
        return tableScalarOverrideOutput(false)
                && tableScalarOverrideOutput(true) ? 0 : 1;
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--tablestyle-ac1021-cellstylemap-selected-output")
        return physicalAc1021CellStyleMapSelectedOutput(
            argv[2], argc == 4 ? std::filesystem::path(argv[3])
                               : std::filesystem::path{}) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--tablestyle-ac1021-cellstylemap-source-probe")
        return physicalAc1021CellStyleMapSourceProbe(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mline-style-ac1021-selected-output")
        return physicalMLineStyleSourceProbe(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mline-ac1018-source-probe")
        return physicalAc1018MLineSourceProbe(argv[2]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--mline-ac1018-selected-output")
        return physicalAc1018MLineSelectedOutput(argv[2], argv[3]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mline-style-ac1021-same-version-selected-output")
        return physicalMLineStyleSourceProbe(argv[2], true) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--mline-style-ac1027-selected-output")
        return physicalMLineStyleSourceProbe(argv[2], false, argv[3]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--mline-style-ac1027-selected-output")
        return physicalMLineStyleSourceProbe(argv[2], false, argv[3]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--tablestyle-ac1021-physical-selected-output")
        return physicalAc1021TableStyleSelectedOutput(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--tablestyle-ac1021-physical-source-probe")
        return physicalAc1021TableStyleSourceProbe(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-source-output-identity-collision")
        return typedDwgTableStyleIdentityCollision(false)
                && typedDwgTableStyleIdentityCollision(true) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--sunstudy-dxf-graph")
        return sunStudyDxfGraph(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1018-minimal-root-group")
        return ac1018MinimalRootGroupSource(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--modeldoc-view-style-ac1021-source-profile")
        return physicalModelDocStyleSourceProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dbcolor-physical-eed-source")
        return dbColorPhysicalEedSource(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dbcolor-eed-source-capture")
        return dbColorEedSourceCaptureControls() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--tolerance-dimstyle-reference-binding")
        return toleranceDimstyleReferenceBinding() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dimension-dimstyle-reference-binding")
        return dimensionDimstyleReferenceBinding() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--leader-dimstyle-reference-binding")
        return leaderDimstyleReferenceBinding() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dbcolor-late-callback-binding")
        return dbColorLateCallbackBinding() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dbcolor-external-evidence-gate")
        return dbColorExternalEvidenceGate() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dxf-default-plotstyle-layers")
        return dxfLayerDefaultPlotStyleGraph() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--ucs-base-name-target-closure")
        return ucsBaseHeaderNameTargetClosure() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--field-graph-export-refusal") {
        return rejectUnserializableFieldCarriers()
                && validateAutoCadFieldGraph()
                && rejectIncompleteAutoCadFieldGraph()
            ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--fieldlist-membership-output")
        return fieldListMembershipOutput() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dimension-picture-block-full-conversion") {
        const auto nonce = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        return dimensionPictureBlockFullConversion(nonce) ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--data-storage-move-callback")
        return dataStorageMoveCallback() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--data-storage-capture-limits")
        return dataStorageCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--modeler-geometry-move-callback-fallback")
        return modelerGeometryMoveCallbackFallback() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--dxf-modeler-move-dispatch")
        return dxfModelerGeometryMoveDispatch() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--extension-graph-limits")
        return extensionGraphLimits() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--extension-dictionary-owner-graphs")
        return extensionDictionaryOwnerGraphs()
                && layerTableControlDictionaryOwnerOutput()
                && layerTableControlHeaderInventory()
            ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-block-purge-preventer")
        return dynamicBlockPurgePreventerOutputProfile() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-block-grip-location")
        return dynamicBlockGripLocationOutputProfile() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-block-visibility-grip")
        return dynamicBlockVisibilityGripRecordOutputProfile() ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--dynamic-block-oriented-grips")
        return dynamicBlockOrientedGripRecordOutputProfiles(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dynamic-block-visibility-parameter")
        return dynamicBlockVisibilityParameterRecordOutputProfile() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dynamic-block-visibility-parameter-door-profile")
        return dynamicBlockVisibilityParameterDoorProfile() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--block-representation-data-output")
        return blockRepresentationDataOutputProfile() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--insert-block-record-source-handle-binding")
        return insertBlockRecordSourceHandleBinding() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--ownerless-fixed-space-insert-output")
        return ownerlessFixedSpaceInsertOutput() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--object-context-data-loss-refusal")
        return objectContextDataLossRefusesExport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-block-capture-limits")
        return dynamicBlockCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dynamic-block-source-graph-census")
        return dynamicBlockSourceGraphCensus(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dynamic-block-visibility-composed-graph")
        return dynamicBlockVisibilityComposedGraphOutputProfile()
                && dynamicBlockOwnerDictionaryOptionalSortEntsProfiles()
            ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--dynamic-block-graph-failure-readback")
        return dynamicBlockGraphFailureReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dynamic-block-proxy-node-body-closure")
        return dynamicBlockProxyNodeBodyClosure(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-block-proxy-node-dxf-readback")
        return dynamicBlockProxyNodeDxfReadback() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-block-proxy-node-dxf-writer")
        return dynamicBlockProxyNodeDxfWriter() ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1])
            == "--dynamic-block-basepoint-parameter-dxf-writer")
        return dynamicBlockBasePointParameterDxfWriter(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1])
            == "--dynamic-block-alignment-parameter-dxf-writer")
        return dynamicBlockAlignmentParameterDxfWriter(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1])
            == "--dynamic-block-flip-action-dxf-writer")
        return dynamicBlockFlipActionDxfWriter(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1])
            == "--dynamic-block-actions-dxf-writer")
        return dynamicBlockActionDxfWriter(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1])
            == "--dynamic-block-lookup-action-dxf-writer")
        return dynamicBlockLookupActionDxfWriter(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if ((argc == 2 || argc == 3)
        && std::string(argv[1])
            == "--dynamic-block-two-point-parameter-dxf-writer")
        return dynamicBlockTwoPointParameterDxfWriter(
            argc == 3 ? std::filesystem::path(argv[2])
                      : std::filesystem::path{}) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dynamic-block-parameter-dependency-body-dxf-writer")
        return dynamicBlockParameterDependencyBodyDxfWriter() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--dynamic-block-parameter-dependency-body-dxf-writer")
        return dynamicBlockParameterDependencyBodyDxfWriter(argv[2]) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--proxy-object-capture-limits")
        return proxyObjectCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--acds-opaque-proxy-codec-readback")
        return acdsOpaqueProxyCodecReadback() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--raw-dxf-object-list-node-accounting")
        return rawDxfObjectListNodeCaptureAccounting() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--acsh-history-capture-limits")
        return acShHistoryCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--acds-history-dwg-frame-capture-limits")
        return acDsHistoryDwgFrameCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--acds-opaque-proxy-oda-compare")
        return ac1024AcdsOpaqueProxyMatchesOda(argv[2], argv[3]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--opaque-dwg-source-capture-and-output-gate")
        return opaqueDwgSourceCaptureAndStrictOutputGate() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--opaque-dwg-source-inventory")
        return opaqueDwgSourceInventory(argv[2]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--visual-style-ac1021-physical-extension-graph")
        return physicalVisualStyleExtensionGraphOutput(
            argv[2], argv[3]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--visual-style-ac1024-physical-extension-graph")
        return physicalVisualStyleExtensionGraphOutput(
            argv[2], argv[3]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionaryvar-ac1024-mixed-generated")
        return generatedAc1024MixedDictionaryVarGraph(argv[2]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--dictionaryvar-ac1024-mixed-physical-graph")
        return physicalAc1024MixedDictionaryVarGraphOutput(argv[2], argv[3]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--scale-ac1021-physical-selected-graph")
        return physicalAc1021ScaleSelectedGraphOutput(
            argv[2], argv[3]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionaryvar-ac1021-source-binding")
        return physicalAc1021DictionaryVarBinding(argv[2]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1])
            == "--dictionaryvar-ac1021-physical-selected-graph")
        return physicalAc1021DictionaryVarSelectedGraphOutput(
            argv[2], argv[3]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--geodata-dwg-adapter-transport")
        return geodataDwgAdapterTransport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--geodata-dwg-adapter-preflight")
        return geodataDwgAdapterTransport(true) ? 0 : 1;
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--physical-geodata-dictionary-graph")
        return physicalGeoDataDictionaryGraph(argv[2], argc == 4 ? argv[3] : "") ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--physical-geodata-north-span")
        return physicalGeoDataNorthSpan(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--rastervariables-dwg-adapter-transport")
        return rasterVariablesDwgAdapterTransport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--rastervariables-dwg-adapter-transport-direct-nod")
        return rasterVariablesDwgAdapterTransport({}, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--rastervariables-dwg-adapter-transport-ac1021-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            {}, true, DRW::AC1021) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--rastervariables-dwg-adapter-transport-ac1018-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            {}, true, DRW::AC1018) ? 0 : 1;
    return kNoAdapterCommand;
}

int dispatchAdapterCommandGroup2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1])
            == "--rastervariables-dwg-adapter-transport-ac1032-direct-nod")
        return rasterVariablesDwgAdapterTransport({}, true, DRW::AC1032) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--rastervariables-dwg-adapter-transport-ac1024-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            {}, true, DRW::AC1024) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--rastervariables-dwg-adapter-transport-ac1018-frame1")
        return rasterVariablesDwgAdapterTransport({}, true, DRW::AC1018, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--rastervariables-dwg-adapter-transport-ac1032-frame1")
        return rasterVariablesDwgAdapterTransport({}, true, DRW::AC1032, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--rastervariables-dwg-adapter-transport-ac1024-frame1")
        return rasterVariablesDwgAdapterTransport(
            {}, true, DRW::AC1024, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1027-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1027) ? 0 : 1;
    if ((argc == 3 || argc == 4)
        && std::string(argv[1])
            == "--rastervariables-physical-ac1021-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1021, false,
            argc == 4 ? std::filesystem::path(argv[3])
                      : std::filesystem::path{}) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1032-direct-nod")
        return rasterVariablesDwgAdapterTransport(argv[2], true, DRW::AC1032) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1032-frame1-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1032, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1024-frame1-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1024, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1018-frame1-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1018, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1018-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1018) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--rastervariables-physical-ac1024-direct-nod")
        return rasterVariablesDwgAdapterTransport(
            argv[2], true, DRW::AC1024) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1027-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1027, false, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1024-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1024, false, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1018-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1018, false, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1032-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1032, false, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1018-frame1-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1018, true, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1024-frame1-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1024, true, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1027-frame1-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1027, true, argv[2]) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--wipeoutvariables-physical-ac1032-frame1-direct-nod") {
        return wipeoutVariablesDwgAdapterTransport(
            true, DRW::AC1032, true, argv[2]) ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--wipeoutvariables-empty-class-gate")
        return classFamilyRawFrameGuards() && geodataDwgAdapterTransport(true)
            && wipeoutVariablesEmptyClassGate() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-direct-nod")
        return wipeoutVariablesDwgAdapterTransport(true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1021-direct-nod")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1021)
            ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1024-direct-nod")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1024) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1024-frame1")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1024, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1027-frame1")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1027, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1032-frame1")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1032, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1018-direct-nod")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1018) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1018-frame1")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1018, true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1024-nested-refusal")
        return wipeoutVariablesDwgAdapterTransport(false, DRW::AC1024) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1032-direct-nod")
        return wipeoutVariablesDwgAdapterTransport(true, DRW::AC1032) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-ac1032-nested-refusal")
        return wipeoutVariablesDwgAdapterTransport(false, DRW::AC1032) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-adapter-transport")
        return wipeoutVariablesDwgAdapterTransport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--standard-dwg-object-source-capture")
        return standardDwgObjectSourceCapture() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dwg-block-record-control-membership")
        return dwgBlockRecordControlMembershipCapture() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dwg-ltype-table-control-membership")
        return dwgLtypeTableControlMembershipCapture() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--dwg-layer-table-control-dictionary")
        return dwgLayerTableControlDictionaryCapture()
                && layerTableControlHeaderInventory()
            ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--xrecord-group-reference-admission")
        return xrecordGroupReferenceAdmission() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--material-ac1024-typed-graph-output")
        return materialAc1024TypedGraphOutput() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--standard-dwg-object-payload-correlation")
        return standardDwgObjectPayloadCorrelation() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--standard-dwg-source-text-observations")
        return standardDwgSourceTextObservations() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--standard-dwg-source-eed-text-observations")
        return standardDwgSourceEedTextObservations() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--standard-dwg-appid-dependencies")
        return standardDwgAppIdDependencies() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--standard-dwg-layer-dependencies")
        return standardDwgLayerDependencies() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--acds-raw-dxf-source-baseline")
        return acdsRawDxfSourceBaseline() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--raw-dxf-entity-capture-limits")
        return rawDxfEntityAdapterCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--raw-dxf-entity-table-name-references")
        return rawDxfEntityTableNameReferencesCloseAtOutput() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--raw-dxf-section-capture-limits")
        return rawDxfSectionAdapterCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--plotsettings-capture-limits")
        return plotSettingsCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--typed-entity-capture-limits")
        return typedEntityCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--action-path-object-capture-limits")
        return actionPathObjectCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--sunstudy-callback-capture-limits")
        return sunStudyCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--lightlist-callback-capture-limits")
        return lightListCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--geomapimage-callback-capture-limits")
        return geoMapImageCallbackCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--hatch-mpolygon-runtime-dispatch")
        return hatchMPolygonRuntimeDispatchGuard() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--viewport-runtime-dispatch")
        return viewportRuntimeDispatchGuard() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--insert-runtime-dispatch")
        return insertRuntimeDispatchGuard() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--entity-runtime-dispatch")
        return entityRuntimeDispatchGuard()
                && meshHelixRuntimeSubclassDispatchGuard()
                && threeDimensionalTypedCallbackExactRuntimeGuard() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--point-cloud-adapter-transport")
        return pointCloudAndNavisworksAdapterTransport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dwg-proxy-entity-output-gate")
        return dwgProxyEntityOutputGate() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--light-adapter-transport")
        return lightAdapterTransport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--camera-view-reference-closure")
        return cameraViewReferenceClosure() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--evaluation-graph-capture-limits")
        return evaluationGraphCaptureLimitsFailClosed(false)
                && evaluationGraphCaptureLimitsFailClosed(true)
            ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--file-extension-case")
        return fileExtensionAsciiCaseAndNonAsciiSafety() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--mleader-adapter-writer")
        return qualifyMLeaderAdapterSerializer()
                && objectContextDataLossRefusesExport() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mleader-physical-proxy-roundtrip")
        return physicalMLeaderProxyCacheRoundtrip(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--arcalignedtext-d2t-output-guard")
        return qualifyArcAlignedTextD2tOutputGuard() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--retain-named-object-callbacks")
        return retainNamedObjectCallbacks() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--field-dxf-multichunk-value")
        return parseFieldDxfCallback() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--field-ac1021-physical-profile-census")
        return physicalAc1021FieldFlag4Type2ProfileCensus(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--modeldoc-view-style-callbacks")
        return retainModelDocViewStyleCallbacks() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--spatial-filter-graph-roundtrip")
        return spatialFilterCallbackCaptureAndLossGate() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--associative-dxf-callback-contract")
        return associativeDxfCallbackContract() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--associative-dxf-strict-loss-gate")
        return associativeDxfStrictLossGate() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dictionary-default-adapter-roundtrip")
        return dictionaryWithDefaultAdapterRoundTrip() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--retain-datalink-callback-and-fail-closed")
        return retainDataLinkCallbackAndFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--datalink-typed-capture-limits")
        return dataLinkTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--xrecord-typed-capture-limits")
        return xRecordTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--material-typed-capture-limits")
        return materialTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--background-sun-typed-capture-limits")
        return backgroundSunTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--dwg-typed-sun-output")
        return dwgTypedSunOutputProfile() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--visual-style-typed-capture-limits")
        return visualStyleTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dictionary-typed-capture-limits")
        return dictionaryTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dxf-class-typed-capture-limits")
        return dxfClassTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--basic-table-typed-capture-limits")
        return basicTableTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--retain-plotsettings-callback-and-fail-closed")
        return retainPlotSettingsCallbackAndFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--retain-render-settings-callback-and-fail-closed")
        return retainRenderSettingsCallbackAndFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--plotsettings-visualstyle-shade-reference")
        return plotSettingsVisualStyleShadeReferenceRoundTrip() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--retain-table-callback")
        return retainTableCallback() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--table-dwg-proxy-graphics-roundtrip") {
        const auto nonce = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        return tableDwgProxyGraphicsRoundTrip(false, nonce)
                && tableDwgProxyGraphicsRoundTrip(true, nonce)
            ? 0 : 1;
    }
    return kNoAdapterCommand;
}
}
