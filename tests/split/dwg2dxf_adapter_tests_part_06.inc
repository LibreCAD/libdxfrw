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
bool generatedRootCommonReferenceClosure() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-generated-root-common-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate, error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("generated root temporary directory failed");
    }
    if (directory.empty()) return fail("generated root temporary directory exhausted");
    const auto path = directory / "roots.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path, error); std::filesystem::remove(directory, error);
    } } cleanup{path, directory};
    const auto configure = [](dx_data& data, unsigned mode) {
        dx_iface author; author.cData = &data; author.currentBlock = data.mBlock;
        DRW_AppId app; app.name = "GENERATED_ROOT_APP"; author.addAppId(app);
        data.hasNamedObjectDictionary = true;
        auto& nod = data.namedObjectDictionary; nod.handle = 0xA000u; nod.cloning = 2; nod.hardOwner = 1;
        nod.m_entries = {{"ACAD_GROUP", 0xA010u, DRW_Dictionary::Entry::DxfHandleCode::HardOwner}};
        DRW_Dictionary groups; groups.handle = 0xA010u; groups.parentHandle = nod.handle; groups.cloning = 3;
        groups.m_entries = {{"ROOT_GROUP", 0xA020u, DRW_Dictionary::Entry::DxfHandleCode::SoftOwner}};
        DRW_Line line; line.handle = 0xA300u; line.secPoint.x = 1.0; author.addLine(line);
        DRW_Group group; group.handle = 0xA020u; group.parentHandle = groups.handle; group.name = "ROOT_GROUP";
        group.m_entityHandles = {line.handle}; author.addGroup(group);
        const auto common = [&](DRW_Dictionary& root, std::uint32_t extension, std::uint32_t other) {
            root.xDictHandle = extension; root.reactorHandles = {other, extension + 1u};
            root.extData.push_back(new DRW_Variant(1001, std::string("GENERATED_ROOT_APP")));
            root.extData.push_back(new DRW_Variant(1000, std::string("generated-root-eed")));
            root.appData.push_back({{102, std::string("{ROOT_META")}, {1, std::string("generated-root-appdata")},
                {330, [&]() { std::ostringstream value; value << std::uppercase << std::hex << (extension + 1u); return value.str(); }()},
                {320, std::string("DEADBEEF")}, {102, std::string("}")}});
            DRW_Dictionary dictionary; dictionary.handle = extension; dictionary.parentHandle = root.handle;
            dictionary.hardOwner = 1; dictionary.m_entries = {{"ROOT_VALUE", extension + 1u}};
            data.dictionaries.push_back(dictionary);
            DRW_XRecord record; record.handle = extension + 1u; record.parentHandle = extension;
            record.m_values = {{1, std::string("root-child")}, {330, static_cast<std::int64_t>(root.handle)}};
            record.m_dataEntries = record.m_values; data.xRecords.push_back(record);
        };
        if (mode != 1u) common(nod, 0xA100u, groups.handle);
        if (mode != 0u) common(groups, 0xA200u, nod.handle);
        data.dictionaries.push_back(groups);
    };
    const auto inspect = [](const dx_data& data, unsigned mode) {
        if (!data.hasNamedObjectDictionary || data.namedObjectDictionary.handle != 0xCu || data.groups.size() != 1u
            || data.mBlock->ent.size() != 1u || data.groups.front().m_entityHandles != std::vector<std::uint32_t>{data.mBlock->ent.front()->handle}) return false;
        const DRW_Dictionary* groups = nullptr;
        for (const auto& root : data.namedObjectDictionary.m_entries) if (root.m_name == "ACAD_GROUP")
            for (const auto& dictionary : data.dictionaries) if (dictionary.handle == root.m_handle) groups = &dictionary;
        if (!groups || groups->handle != 0xDu || groups->parentHandle != 0xCu || groups->m_entries.size() != 1u
            || groups->cloning != 3 || groups->hardOwner != 0 || data.namedObjectDictionary.cloning != 2
            || data.namedObjectDictionary.hardOwner != 1 || groups->m_entries.front().m_name != "ROOT_GROUP"
            || groups->m_entries.front().m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || groups->m_entries.front().m_handle != data.groups.front().handle) return fail("generated root dictionary flags, key, edge role or identity changed");
        const auto common = [&](const DRW_Dictionary& root, std::uint32_t other, const char* opaqueHandle) {
            if (!root.xDictHandle || root.reactorHandles.size() != 2u || root.reactorHandles.front() != other
                || root.extData.size() != 2u || !root.extData.back()->c_str()
                || std::string(root.extData.back()->c_str()) != "generated-root-eed") return false;
            const auto extension = std::find_if(data.dictionaries.begin(), data.dictionaries.end(), [&](const auto& d) { return d.handle == root.xDictHandle; });
            if (extension == data.dictionaries.end() || extension->parentHandle != root.handle || extension->m_entries.size() != 1u
                || extension->m_entries.front().m_handle != root.reactorHandles.back()) return false;
            const auto metadata = std::find_if(root.appData.begin(), root.appData.end(), [](const auto& group) {
                return !group.empty() && group.front().c_str() && std::string(group.front().c_str()) == "ROOT_META";
            });
            if (metadata == root.appData.end() || metadata->size() != 5u) return fail("generated root custom appData framing changed");
            auto field = std::next(metadata->begin());
            if (!field->c_str() || std::string(field->c_str()) != "generated-root-appdata") return fail("generated root custom appData text changed");
            ++field;
            // Unknown custom-group schemas remain opaque; this is lexical
            // preservation, not proof of translated application semantics.
            if (field->code() != 330 || !field->c_str() || std::string(field->c_str()) != opaqueHandle) return fail("generated root custom appData opaque handle changed");
            ++field;
            if (field->code() != 320 || !field->c_str() || std::string(field->c_str()) != "DEADBEEF") return fail("generated root custom appData opaque handle changed");
            const auto record = std::find_if(data.xRecords.begin(), data.xRecords.end(), [&](const auto& r) { return r.handle == root.reactorHandles.back(); });
            return record != data.xRecords.end() && record->parentHandle == extension->handle
                && record->m_dataEntries.size() == 2u && record->m_dataEntries.back().i64_val() == root.handle;
        };
        return (mode == 1u || common(data.namedObjectDictionary, groups->handle, "A101"))
            && (mode == 0u || common(*groups, data.namedObjectDictionary.handle, "A201"));
    };
    class Exporter : public dx_iface {
    public:
        std::function<void()> afterObjects, beforeFinalize;
        void writeObjects() override { dx_iface::writeObjects(); if (afterObjects) afterObjects(); }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
    };
    unsigned cells = 0u, compatibleCells = 0u, retries = 0u, limitRetries = 0u, lateRetries = 0u, emptyCells = 0u;
    for (unsigned mode = 0u; mode != 3u; ++mode) {
        dx_data data; configure(data, mode); Exporter exporter;
        for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false, true}) {
            if (!exporter.fileExport(path.string(), version, binary, &data, false, true) || !Access::generatedRootsFinal(exporter, 2u, true)
                || Access::generatedRootCommonCount(exporter) != 2u)
                return fail("generated root common-reference closure refused its valid authored graph: " + exporter.extensionGraphFailureDetail());
            dx_data first; dx_iface reader;
            if (!reader.fileImport(path.string(), &first, false) || !inspect(first, mode)) return fail("generated root common-reference output/readback lost metadata or ownership");
            if (!exporter.fileExport(path.string(), version, binary, &first, false, true)) return fail("generated root actual-import reexport failed");
            dx_data second;
            if (!reader.fileImport(path.string(), &second, false) || !inspect(second, mode)) return fail("generated root reexport/readback lost metadata or ownership");
            ++cells;
        }
        for (const bool binary : {false, true}) {
            if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false))
                return fail("generated root compatible export refused a valid common graph");
            dx_data actual; dx_iface reader;
            if (!reader.fileImport(path.string(), &actual, false) || !inspect(actual, mode))
                return fail("generated root compatible export lost its common graph");
            ++compatibleCells;
        }
    }
    dx_data data; configure(data, 2u); Exporter exporter; dx_iface reader;
    const auto nod = data.namedObjectDictionary;
    const auto dictionaries = data.dictionaries;
    const auto records = data.xRecords;
    const auto restore = [&]() { data.namedObjectDictionary = nod; data.dictionaries = dictionaries; data.xRecords = records; };
    const auto writeAndCheck = [&](bool binary) {
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true)) return false;
        dx_data actual;
        return reader.fileImport(path.string(), &actual, false) && inspect(actual, 2u);
    };
    const auto refused = [&](bool binary) {
        const std::string sentinel = "GENERATED_ROOT_ATOMIC_DESTINATION";
        { std::ofstream output(path, std::ios::binary); output << sentinel; }
        const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true);
        std::ifstream input(path, std::ios::binary);
        return !wrote && std::string((std::istreambuf_iterator<char>(input)), {}) == sentinel;
    };
    const std::vector<std::function<void()>> faults{
        [&]() { data.namedObjectDictionary.xDictHandle = 0xDEADu; },
        [&]() { data.namedObjectDictionary.xDictHandle = 0xA101u; },
        [&]() { data.namedObjectDictionary.reactorHandles.push_back(0xDEADu); },
        [&]() { data.namedObjectDictionary.reactorHandles.push_back(0u); },
        [&]() { data.dictionaries.front().parentHandle = 0xDEADu; },
        [&]() { data.dictionaries.back().xDictHandle = 0xDEADu; },
        [&]() { data.dictionaries.back().reactorHandles.push_back(0xDEADu); },
        [&]() { data.dictionaries.back().reactorHandles.push_back(DRW::NoHandle); },
        [&]() { data.dictionaries.back().m_entries.front().m_handle = 0xDEADu; },
        [&]() { data.xRecords.clear(); },
        [&]() { data.namedObjectDictionary.m_entries.push_back(data.namedObjectDictionary.m_entries.front()); },
        [&]() { data.dictionaries.back().handle = data.namedObjectDictionary.handle; }
    };
    for (const auto& fault : faults) for (const bool binary : {false, true}) {
        fault();
        if (!refused(binary)) return fail("generated root invalid common graph was not atomically refused");
        restore();
        if (!writeAndCheck(binary)) return fail("generated root restored source did not retry on the same facade");
        ++retries;
    }
    const auto observed = exporter.extensionGraphStats();
    dx_iface::ExtensionGraphLimits exact;
    exact.maxNodes = observed.visitedNodes; exact.maxEdges = observed.examinedEdges;
    exact.maxStagedHandles = observed.stagedHandles; exact.maxSourceRecords = observed.sourceRecords;
    exact.maxXRecordPayloadSlots = observed.inspectedXRecordPayloadSlots;
    using Limits = dx_iface::ExtensionGraphLimits;
    for (const auto member : {&Limits::maxNodes, &Limits::maxEdges, &Limits::maxStagedHandles,
            &Limits::maxSourceRecords, &Limits::maxXRecordPayloadSlots}) {
        if (exact.*member == 0u) return fail("generated root fixture missed a resource dimension");
        auto below = exact; --(below.*member); exporter.setExtensionGraphLimits(below);
        if (!refused(false)) return fail("generated root graph exceeded its resource allowance");
        exporter.setExtensionGraphLimits(exact);
        if (!writeAndCheck(false)) return fail("generated root exact resource retry failed");
        ++limitRetries;
    }
    exporter.setExtensionGraphLimits({});
    // Existing compatible text may lack an exact modeled comparison. Keep
    // physical fields/references and final source guards without a false
    // common/text certificate or a newly narrowed consumer contract.
    for (const auto version : {DRW::AC1015, DRW::AC1032}) for (const bool binary : {false, true}) {
        std::next(data.namedObjectDictionary.appData.back().begin())->addString(1, "unqualified\\path");
        if (!exporter.fileExport(path.string(), version, binary, &data, false, true)
            || !Access::generatedRootsFinal(exporter, 2u, true) || Access::generatedRootCommonCount(exporter) != 1u)
            return fail("generated root compatible-unqualified text gained a common certificate or was refused");
        restore();
    }
    for (const bool binary : {false, true}) {
        data.namedObjectDictionary.extData.push_back(new DRW_Variant(1070, static_cast<std::int32_t>(65535)));
        data.namedObjectDictionary.appData.back().insert(std::prev(data.namedObjectDictionary.appData.back().end()), {70, static_cast<std::int32_t>(65535)});
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true)
            || Access::generatedRootCommonCount(exporter) != 2u) return fail("generated root signed short transport comparison failed");
        restore();
    }
    const std::vector<std::function<void()>> lateFaults{
        [&]() { data.namedObjectDictionary.cloning = 4; },
        [&]() { data.namedObjectDictionary.xDictHandle = 0u; },
        [&]() { data.namedObjectDictionary.reactorHandles.clear(); },
        [&]() { data.namedObjectDictionary.m_entries.front().m_dxfHandleCode = DRW_Dictionary::Entry::DxfHandleCode::SoftOwner; },
        [&]() { data.namedObjectDictionary.extData.back()->addString(1000, "late-edit"); },
        [&]() { data.dictionaries.back().cloning = 4; },
        [&]() { data.dictionaries.back().parentHandle = 0u; },
        [&]() { data.dictionaries.back().appData.clear(); },
        [&]() { data.dictionaries.back().m_entries.clear(); },
        [&]() { data.hasNamedObjectDictionary = false; }
    };
    for (const auto& fault : lateFaults) for (const bool final : {false, true}) for (const bool binary : {false, true}) {
        if (final) exporter.beforeFinalize = fault; else exporter.afterObjects = fault;
        if (!refused(binary)) return fail("generated root late source mutation was published");
        exporter.beforeFinalize = {}; exporter.afterObjects = {}; restore(); data.hasNamedObjectDictionary = true;
        if (!writeAndCheck(binary) || !Access::generatedRootsFinal(exporter, 2u, true)) return fail("generated root late-source restoration retry failed");
        ++lateRetries;
    }
    for (const bool groupRoot : {false, true}) {
        dx_data empty; empty.hasNamedObjectDictionary = true; empty.namedObjectDictionary.handle = 0xA000u;
        if (groupRoot) {
            empty.namedObjectDictionary.m_entries = {{"ACAD_GROUP", 0xA010u}};
            DRW_Dictionary groups; groups.handle = 0xA010u; groups.parentHandle = 0xA000u; empty.dictionaries.push_back(groups);
        }
        for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false, true}) {
            if (!exporter.fileExport(path.string(), version, binary, &empty, false, true)
                || !Access::generatedRootsFinal(exporter, groupRoot ? 2u : 1u, true)) return fail("empty generated root proof failed");
            dx_data actual;
            if (!reader.fileImport(path.string(), &actual, false) || !actual.groups.empty() || !actual.hasNamedObjectDictionary)
                return fail("empty generated root output/readback failed");
            ++emptyCells;
        }
    }
    class Direct : public dx_iface {
    public:
        bool earlyViewsHidden{true};
        void writeHeader(DRW_Header& header) override {
            earlyViewsHidden = !dxfW->dxfWriteGeneratedRootSource(false) && !dxfW->dxfWriteGeneratedRootSource(true)
                && !dxfW->dxfWriteRootEntries() && !dxfW->dxfWriteImageDictionaryHandle();
            dx_iface::writeHeader(header);
        }
        void writeObjects() override {
            for (auto& dictionary : cData->dictionaries) if (dictionary.handle != 0xA010u) (void)dxfW->writeDictionary(&dictionary);
            for (auto& record : cData->xRecords) (void)dxfW->writeXRecord(&record);
        }
    } direct;
    direct.cData = &data; direct.currentBlock = data.mBlock; Access::preserveGraphIdentities(direct);
    unsigned wireRetries = 0u, guardRetries = 0u;
    struct Field { int code; unsigned occurrence; };
    const std::vector<Field> fields{{0,0},{5,0},{330,0},{330,1},{330,2},{330,3},{360,0},{100,0},
        {280,0},{281,0},{3,0},{-1,0},{1001,0},{1000,0},{1,0},{320,0},{102,4}};
    for (const bool binary : {false, true}) {
        dxfRW codec(path.string().c_str()); direct.dxfW = &codec;
        codec.setHandleRemap({{nod.handle, 0xCu}, {0xA010u, 0xDu}});
        codec.setGroups(std::vector<DRW_Group>(data.groups.begin(), data.groups.end()));
        if (!codec.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(nod),
                std::make_unique<DRW_Dictionary>(data.dictionaries.back()), nullptr, 0u)) return fail("direct generated root setup failed");
        for (const auto handle : {0xA100u,0xA101u,0xA200u,0xA201u,0xA300u}) (void)codec.reserveHandle(handle);
        codec.setDxfWriteRecordInventoryEnabled(true);
        const Field* selected = nullptr; unsigned mode = 0u, guard = 0u; bool groups = false, applied = false;
        codec.setDxfObjectsWriteInspector([&](auto view) {
            if (guard == 1u) throw std::runtime_error("generated root inspector exception");
            if (guard == 2u) (void)codec.write(&direct, DRW::AC1032, binary);
            if (guard == 3u) (void)codec.setDxfObjectsWriteInspector({});
            if (guard == 4u) (void)codec.read(&direct, false);
            if (guard == 5u) codec.setDxfWriteRecordInventoryEnabled(false);
            std::string changed(view.bytes);
            if (selected) {
                dx_raster_output::Cursor input(view.bytes, view.binary); dx_raster_output::Token token;
                bool target = false; unsigned occurrence = 0u;
                const int code = selected->code == -1 ? (groups ? 350 : 360) : selected->code;
                const unsigned wanted = selected->code == -1 && !groups ? 1u : selected->occurrence;
                while (!input.done()) {
                    const auto begin = input.position(); if (!input.next(token)) break;
                    if (token.code == 0) {
                        occurrence = 0u; target = false;
                        dx_raster_output::Cursor peek(view.bytes.substr(input.position()), view.binary); dx_raster_output::Token self; std::uint32_t handle = 0u;
                        target = token.text == "DICTIONARY" && peek.next(self) && self.code == 5
                            && dx_raster_output::integer(self.text, handle, 16) && handle == (groups ? 0xDu : 0xCu);
                    }
                    if (!target || token.code != code || occurrence++ != wanted) continue;
                    const auto end = input.position();
                    if (mode == 1u) changed.erase(begin, end - begin);
                    else if (mode == 2u) changed.insert(end, changed.substr(begin, end - begin));
                    else if (mode == 3u) {
                        if (view.binary) changed[begin] = static_cast<char>(code + 1);
                        else changed.replace(begin, changed.find('\n', begin) - begin, std::to_string(code + 1));
                    } else {
                        const auto value = view.binary ? begin + 2u : view.bytes.find('\n', begin) + 1u;
                        if (view.binary) changed[value] ^= 1;
                        else changed[value] = changed[value] == '2' ? '3' : '2';
                    }
                    applied = true; break;
                }
            }
            view.bytes = changed; return Access::generatedRoots(direct, view);
        });
        const auto write = [&]() { Access::resetRasterOutput(direct); return codec.write(&direct, DRW::AC1032, binary); };
        const auto check = [&]() { dx_data actual; return reader.fileImport(path.string(), &actual, false) && inspect(actual, 2u); };
        if (!write() || !check() || !direct.earlyViewsHidden || !Access::generatedRootsFinal(direct, 2u)) return fail("direct generated root positive/readback proof failed");
        if (codec.dxfWriteGeneratedRootSource(false) || codec.dxfWriteGeneratedRootSource(true)
            || codec.dxfWriteRootEntries() || codec.dxfWriteImageDictionaryHandle()) return fail("generated root view escaped its write attempt");
        std::size_t low = 0u, high = 65536u;
        while (low < high) { const auto middle = low + (high - low) / 2u; Access::generatedRootBudget(direct, middle); if (write()) high = middle; else low = middle + 1u; }
        Access::generatedRootBudget(direct, low ? low - 1u : 0u); const bool below = write(); Access::generatedRootBudget(direct, low);
        if (!low || below || !write() || !check()) return fail("generated root output one-under/exact budget retry failed");
        Access::generatedRootBudget(direct, dx_iface::ImageDefinitionCaptureMaxRetainedBytes);
        const auto atomicFailure = [&]() {
            const std::string sentinel = "GENERATED_ROOT_OUTPUT_DESTINATION";
            { std::ofstream output(path, std::ios::binary); output << sentinel; }
            const bool wrote = write(); std::ifstream input(path, std::ios::binary);
            return !wrote && std::string((std::istreambuf_iterator<char>(input)), {}) == sentinel;
        };
        for (groups = false; ; groups = true) {
            for (const auto& field : fields) for (mode = 0u; mode < 4u; ++mode) {
                selected = &field; applied = false; const bool failed = atomicFailure(); selected = nullptr;
                if (!applied || !failed || !write() || !check()) {
                    std::cerr << "generated root fault groups=" << groups << " code=" << field.code << " mode=" << mode << " applied=" << applied << '\n';
                    return fail("generated root field/role fault or same-codec retry failed");
                }
                ++wireRetries;
            }
            if (groups) break;
        }
        for (guard = 1u; guard != 6u; ++guard) {
            const bool failed = atomicFailure(); const auto saved = guard; guard = 0u;
            if (!failed || !write() || !check()) return fail("generated root inspector guard/exception retry failed");
            guard = saved; ++guardRetries;
        }
        direct.dxfW = nullptr;
    }
    if (cells != 36u || compatibleCells != 6u || retries != 24u || limitRetries != 5u || lateRetries != 40u || emptyCells != 24u
        || wireRetries != 272u || guardRetries != 10u)
        return fail("generated root common-reference matrix skipped a control");
    std::cout << "Generated NOD/GROUP authored/imported reexport cells=" << cells << " compatible cells=" << compatibleCells
              << " graph restoration retries=" << retries << " exact-budget retries=" << limitRetries << " late retries=" << lateRetries
              << " empty cells=" << emptyCells << " wire retries=" << wireRetries << " inspector retries=" << guardRetries << '\n';
    return true;
}

class RootedImageDictionaryAuthor final : public dx_iface {
public:
    RootedImageDictionaryAuthor(dwgRW& writer, unsigned fixture) : output(writer), mode(fixture) {
        cData = &storage; currentBlock = storage.mBlock;
        app.name = "CLOSURE_APP"; layer.name = "CLOSURE_LAYER";
        for (const auto h : {0xD201u,0xD210u,0xD211u,0xD230u,0xD231u,0xD240u,0xD241u,0xD250u,0xD251u})
            reserved = output.reserveHandle(h) && reserved;
    }
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override { registered = output.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_DICT", 0xD201u); }
    void writeEntities() override {}
    void writeAppId() override {}
    void writeLayers() override { tables = output.addLayer(&layer); }
    void collectDwgAppIds() override { tables = output.addAppId(&app) && tables; }
    static void eed(DRW_TableEntry& record) {
        record.extData.push_back(new DRW_Variant(1001, std::string("CLOSURE_APP")));
        auto* value = new DRW_Variant(1003, std::string("CLOSURE_LAYER")); value->setLayerRefName("CLOSURE_LAYER");
        record.extData.push_back(value); record.extData.push_back(new DRW_Variant(1000, std::string("closure-text")));
    }
    bool extension(std::uint32_t owner, std::uint32_t handle) {
        DRW_Dictionary dictionary; dictionary.handle = handle; dictionary.parentHandle = owner; dictionary.hardOwner = 1;
        dictionary.m_entries = {{"VALUE", handle + 1u}};
        DRW_XRecord record; record.handle = handle + 1u; record.parentHandle = handle;
        record.m_values = {{1, std::string("closure-child")}, {330, static_cast<std::int64_t>(owner)}}; record.m_dataEntries = record.m_values;
        return output.writeDictionary(&dictionary) && output.writeXRecord(&record);
    }
    void writeObjects() override {
        DRW_Dictionary dictionary; dictionary.handle = 0xD201u; dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.cloning = 2; dictionary.hardOwner = 1;
        wrote = true;
        if (mode != 2u) for (unsigned n = 0u; n != 2u; ++n) {
            DRW_ImageDef definition; definition.handle = 0xD210u + n; definition.parentHandle = dictionary.handle;
            definition.name = "shared-unused.png"; definition.u = 32.0 + n; definition.v = 24.0 + n;
            definition.up = 0.125; definition.vp = 0.25; definition.loaded = 1; definition.resolution = 5;
            if (mode == 1u) {
                definition.xDictHandle = 0xD230u + 16u * n; definition.reactorHandles = {definition.xDictHandle + 1u}; eed(definition);
                wrote = extension(definition.handle, definition.xDictHandle) && wrote;
            }
            dictionary.m_entries.push_back({n ? "SECOND_UNUSED" : "FIRST_UNUSED", definition.handle});
            wrote = output.writeImageDef(&definition) && wrote;
        }
        if (mode == 1u) {
            dictionary.xDictHandle = 0xD250u; dictionary.reactorHandles = {0xD251u}; eed(dictionary);
            wrote = extension(dictionary.handle, dictionary.xDictHandle) && wrote;
        }
        wrote = output.writeDictionary(&dictionary) && wrote;
    }
    bool finalizeDwgWrite() override { return reserved && registered && tables && wrote; }
    dwgRW& output; unsigned mode; dx_data storage; DRW_AppId app; DRW_Layer layer;
    bool reserved{true}, registered{false}, tables{false}, wrote{false};
};
class RootedImageDictionaryExporter final : public dx_iface {
public:
    unsigned late{0u};
    bool injectUnexpectedLayer{false},injectedLayerWritten{false};
    std::function<void()> afterObjects, beforeFinalize;
    void writeLayers() override {
        dx_iface::writeLayers();
        if(injectUnexpectedLayer){DRW_Layer extra;extra.name="UNEXPECTED_LAYER";injectedLayerWritten=dxfW->writeLayer(&extra);}
    }
    void writeObjects() override { dx_iface::writeObjects(); if (afterObjects) afterObjects(); }
    bool finalizeDxfWrite() override {
        if (late == 1u) cData->imageDefinitions.begin()->second.u += 1.0;
        if (late == 2u) for (auto& d : cData->dictionaries) if (d.handle == 0xD201u) d.m_entries.front().m_name += "_LATE";
        if (beforeFinalize) beforeFinalize();
        return dx_iface::finalizeDxfWrite();
    }
};

template <typename Dictionary>
bool verifyRootedImageDictionaryOutput(const std::filesystem::path& target,
        unsigned mode, const Dictionary& dictionary, const dx_iface& exporter,
        bool importedCommon, const dx_iface* inspected) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
        const auto& proof = inspected ? *inspected : exporter;
        dx_data result; dx_iface importer;
        if (!importer.fileImport(target.string(), &result, false) || !result.images.empty()
            || result.imageDefinitions.size() != (mode == 2u ? 0u : 2u)
            || !(inspected ? Access::rasterFinal(proof, mode == 2u ? 0u : 2u)
                : Access::rasterOutputPublished(proof, mode == 2u ? 0u : 2u, 0u))) return false;
        const auto* root = dictionary(result);
        if (!root || root->cloning != 2 || root->hardOwner != 1 || root->m_entries.size() != result.imageDefinitions.size()) return false;
        if (mode == 1u && (root->xDictHandle == 0u || root->reactorHandles.size() != 1u || root->extData.size() != 3u
            || result.xRecords.size() != 3u)) return false;
        const auto common = [&](const DRW_TableEntry& owner) {
            if (owner.extData.size() != 3u || !owner.extData[0]->c_str() || std::string(owner.extData[0]->c_str()) != "CLOSURE_APP"
                || !owner.extData[1]->c_str() || std::string(owner.extData[1]->c_str()) != "CLOSURE_LAYER"
                || !owner.extData[2]->c_str() || std::string(owner.extData[2]->c_str()) != "closure-text"
                || owner.reactorHandles.size() != 1u) return false;
            const auto extension = std::find_if(result.dictionaries.begin(), result.dictionaries.end(), [&](const auto& value) { return value.handle == owner.xDictHandle; });
            const auto child = std::find_if(result.xRecords.begin(), result.xRecords.end(), [&](const auto& value) { return value.handle == owner.reactorHandles.front(); });
            return extension != result.dictionaries.end() && extension->parentHandle == owner.handle && extension->m_entries.size() == 1u
                && extension->m_entries.front().m_handle == owner.reactorHandles.front() && child != result.xRecords.end()
                && child->parentHandle == extension->handle && child->m_dataEntries.size() == 2u
                && child->m_dataEntries.back().i64_val() == owner.handle;
        };
        if (mode == 1u && !common(*root)) return false;
        if (importedCommon) {
            const auto app = std::find_if(root->appData.begin(), root->appData.end(), [](const auto& group) {
                return !group.empty() && group.front().c_str() && std::string(group.front().c_str()) == "IMAGE_ROOT_META";
            });
            if (app == root->appData.end() || app->size() != 5u || !Access::rasterDictionaryCommon(proof)) return false;
            auto value = std::next(app->begin());
            if (!value->c_str() || std::string(value->c_str()) != "opaque-image-root") return false;
            ++value;
            if (value->code() != 330 || !value->c_str() || std::string(value->c_str()) != "DEADBEEF") return false;
            ++value;
            if (value->code() != 320 || !value->c_str() || std::string(value->c_str()) != "CAFEBABE") return false;
        }
        for (std::size_t n = 0u; n != root->m_entries.size(); ++n) {
            const auto& entry = root->m_entries[n];
            const auto* def = result.findImageDefinition(result.importGeneration, entry.m_handle);
            if (!def || def->parentHandle != root->handle || def->name != "shared-unused.png" || def->u != 32.0 + n
                || def->v != 24.0 + n || def->up != 0.125 || def->vp != 0.25
                || entry.m_name != (n ? "SECOND_UNUSED" : "FIRST_UNUSED")
                || entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::HardOwner) return false;
            if (mode == 1u && (def->xDictHandle == 0u || def->reactorHandles.size() != 1u || def->extData.size() != 3u)) return false;
            if (mode == 1u && !common(*def)) return false;
        }
        return true;
}

template <typename ExporterType, typename Write, typename Check>
bool verifyRootedImageDictionaryRefusals(
        dx_data& data, dx_iface& reader, ExporterType& exporter,
        const std::filesystem::path& native, const std::filesystem::path& target,
        const Write& write, const Check& check, unsigned& retries,
        unsigned& lateRetries, unsigned& freshRetries) {
    const auto definitions = data.imageDefinitions; const auto dictionaries = data.dictionaries; const auto records = data.xRecords;
    const auto nod = data.namedObjectDictionary;
    const auto restore = [&]() { data.imageDefinitions = definitions; data.dictionaries = dictionaries; data.xRecords = records; data.namedObjectDictionary = nod; };
    const std::vector<std::function<void()>> faults{
        [&]() { data.imageDefinitions.begin()->second.u += 1.0; },
        [&]() { ++data.imageDefinitions.begin()->second.parentHandle; },
        [&]() { data.imageDefinitions.begin()->second.xDictHandle = 0xDEADu; },
        [&]() { data.imageDefinitions.begin()->second.reactorHandles = {0xDEADu}; },
        [&]() { data.imageDefinitions.clear(); },
        [&]() { data.xRecords.clear(); },
        [&]() { for (auto& d : data.dictionaries) if (d.handle == 0xD201u) d.m_entries.back().m_handle = 0xDEADu; },
        [&]() { for (auto& d : data.dictionaries) if (d.handle == 0xD201u) d.m_entries.push_back(d.m_entries.front()); },
        [&]() { for (auto& d : data.dictionaries) if (d.handle == 0xD201u) d.m_entries.back().m_handle = 0xD231u; },
        [&]() { data.imageDefinitions.emplace(dx_data::ImageDefinitionKey{99u, definitions.begin()->first.second}, definitions.begin()->second); },
        [&]() { data.namedObjectDictionary.m_entries.push_back({"ACAD_IMAGE_DICT", 0xD201u}); }
    };
    const auto refused = [&](bool binary) {
        const std::string sentinel = "IMAGE_ENTRY_CLOSURE_DESTINATION";
        { std::ofstream file(target, std::ios::binary); file << sentinel; }
        const bool wrote = write(DRW::AC1032, binary);
        std::ifstream file(target, std::ios::binary); const std::string kept((std::istreambuf_iterator<char>(file)), {});
        return !wrote && kept == sentinel;
    };
    for (const auto& fault : faults) for (const bool binary : {false, true}) {
        fault(); if (!refused(binary)) return fail("unselected common graph edit was not atomically refused");
        restore(); if (!write(DRW::AC1032, binary) || !check()) return fail("unselected graph restoration did not retry");
        ++retries;
    }
    for (unsigned late = 1u; late != 3u; ++late) for (const bool binary : {false, true}) {
        exporter.late = late; if (!refused(binary)) return fail("late rooted dictionary/definition edit was published");
        exporter.late = 0u; restore();
        if (!write(DRW::AC1032, binary) || !check()) return fail("late rooted edit restoration did not retry");
        ++lateRetries;
    }
    for (const bool binary : {false, true}) {
        dx_data fresh;
        if (!reader.fileImport(native.string(), &fresh, false)
            || !exporter.fileExport(target.string(), DRW::AC1032, binary, &fresh, false, true,
                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial) || !check())
            return fail("unselected IMAGEDEF fresh native import retry failed");
        ++freshRetries;
    }
    return true;
}

bool rootedImageDictionaryUnselectedControls(bool importedCommonOnly = false, bool focusedLegacyPair = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    std::filesystem::path directory;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned n = 0u; n != 64u; ++n) {
        auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-rooted-image-closure-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate, error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("image closure temporary directory failed");
    }
    if (directory.empty()) return fail("image closure temporary directory exhausted");
    const auto native = directory / "source.dwg", target = directory / "output.dxf";
    struct Cleanup { std::filesystem::path a, b, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(a, error); std::filesystem::remove(b, error); std::filesystem::remove(directory, error);
    } } cleanup{native, target, directory};
    RootedImageDictionaryExporter exporter;
    const auto dictionary = [](const dx_data& data) -> const DRW_Dictionary* {
        for (const auto& entry : data.namedObjectDictionary.m_entries) if (entry.m_name == "ACAD_IMAGE_DICT")
            for (const auto& d : data.dictionaries) if (d.handle == entry.m_handle && d.parentHandle == data.namedObjectDictionary.handle) return &d;
        return nullptr;
    };
    unsigned cells = 0u, retries = 0u, lateRetries = 0u, freshRetries = 0u, importedSources = 0u, importedCells = 0u;
    unsigned ac1027Refusals = 0u;
    unsigned importedRetries = 0u, importedLateRetries = 0u, compatibleCells = 0u, wireRetries = 0u, guardRetries = 0u, isolationCells = 0u, outputBudgets = 0u;
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (unsigned mode = 0u; mode != 3u; ++mode) {
        if (importedCommonOnly && (version != DRW::AC1032 || mode != 1u)) continue;
        dwgRW writer(native.string().c_str()); RootedImageDictionaryAuthor author(writer, mode);
        dx_data data; dx_iface reader;
        if (!writer.write(&author, version, true) || !reader.fileImport(native.string(), &data, false)
            || !data.images.empty() || data.imageDefinitions.size() != (mode == 2u ? 0u : 2u)
            || !Access::rasterUnchanged(reader) || !dictionary(data)) return fail("unselected/empty native image dictionary setup failed");
        if (version == DRW::AC1032 && mode == 1u) {
            std::uint32_t layerControl = 0u;
            std::uint32_t layerDictionary = 0u;
            if (!data.getLayerTableControlExtensionDictionary(
                    layerControl, layerDictionary)
                || layerControl == 0u || layerDictionary != 0u)
                return fail("generated AC1032 layer control without extension dictionary was not captured");
        }
        const auto write = [&](DRW::Version targetVersion, bool binary) {
            return exporter.fileExport(target.string(), targetVersion, binary, &data, false, true,
                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        const auto check = [&](bool importedCommon = false, const dx_iface* inspected = nullptr) {
            return verifyRootedImageDictionaryOutput(
                target, mode, dictionary, exporter, importedCommon, inspected);
        };
        for (const auto targetVersion : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false, true}) {
            if (version == DRW::AC1027) {
                const std::string sentinel = "AC1027_UNSELECTED_RASTER_DESTINATION";
                {
                    std::ofstream prior(target, std::ios::binary | std::ios::trunc);
                    if (!(prior << sentinel)) return fail("could not write AC1027 refusal sentinel");
                }
                std::ostringstream diagnostics;
                bool wrote = false;
                {
                    struct Redirect {
                        std::streambuf* old;
                        ~Redirect() { std::cerr.rdbuf(old); }
                    } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                    wrote = write(targetVersion, binary);
                }
                std::ifstream prior(target, std::ios::binary);
                const std::string actual((std::istreambuf_iterator<char>(prior)), {});
                if (wrote || actual != sentinel
                    || diagnostics.str().find("AC1027 DWG source references are not fully qualified") == std::string::npos)
                    return fail("AC1027 unselected image source bypassed atomic refusal");
                ++ac1027Refusals;
                continue;
            }
            if (!write(targetVersion, binary) || !check()) {
                for (const auto& dim : data.dimStyles) {
                    std::cerr << "dimension style=" << dim.name << " fx=" << dim.dimfxl
                        << " jog=" << dim.dimjogang << " fill=" << dim.dimtfill
                        << " fillclr=" << dim.dimtfillclr << " method="
                        << static_cast<unsigned>(dim.dimtfillclrMethod)
                        << " arc=" << dim.dimarcsym << " vars=" << dim.vars.size() << '\n';
                    for (const auto& kv : dim.vars) if (kv.second)
                        std::cerr << " dimvar=" << kv.first << " code=" << kv.second->code()
                            << " type=" << kv.second->type() << '\n';
                }
                return fail("unselected/empty IMAGEDEF closure output/readback failed: mode="
                    + std::to_string(mode) + " source=" + std::to_string(static_cast<int>(version)) + " target="
                    + std::to_string(static_cast<int>(targetVersion))
                    + " binary=" + std::to_string(binary));
            }
            ++cells;
            if (importedCommonOnly) {
                dx_data imported;
                if (!reader.fileImport(target.string(), &imported, false)) return fail("image dictionary actual-DXF source import failed");
                const auto* root = dictionary(imported);
                if (!root || root->appData.size() != 2u || !root->xDictHandle || root->reactorHandles.size() != 1u)
                    return fail("image dictionary source lacks the required explicit reserved common groups");
                for (auto& item : imported.dictionaries) if (item.handle == root->handle) {
                    item.appData.push_back({{102, std::string("{IMAGE_ROOT_META")}, {1, std::string("opaque-image-root")},
                        {330, std::string("DEADBEEF")}, {320, std::string("CAFEBABE")}, {102, std::string("}")}});
                }
                ++importedSources;
                if(focusedLegacyPair&&targetVersion>=DRW::AC1021) {
                    const auto layers=imported.layers;auto report=dx_iface::plotStyleSourceReport(imported);
                    if(!report.legacyLayerInventoryMatched||!report.legacyLiveLayerInventoryMatched||!report.legacyLayerReferencesMatched)
                        return fail("modern IMAGE LAYER source inventory did not bind");
                    imported.layers.front().color=3;report=dx_iface::plotStyleSourceReport(imported);
                    if(!report.legacyLayerInventoryMatched||report.legacyLiveLayerInventoryMatched||report.legacyLayerReferencesMatched)
                        return fail("changed modern IMAGE LAYER source was accepted");
                    imported.layers=layers;imported.layers.push_back(imported.layers.front());report=dx_iface::plotStyleSourceReport(imported);
                    if(!report.legacyLayerInventoryMatched||report.legacyLiveLayerInventoryMatched)
                        return fail("duplicate modern IMAGE LAYER source was accepted");
                    imported.layers=layers;report=dx_iface::plotStyleSourceReport(imported);
                    if(!report.legacyLiveLayerInventoryMatched||!report.legacyLayerReferencesMatched)
                        return fail("restored modern IMAGE LAYER source did not retry");
                }
                for (const auto outputVersion : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool outputBinary : {false, true}) {
                    if(focusedLegacyPair&&targetVersion==outputVersion)continue;
                    if (!exporter.fileExport(target.string(), outputVersion, outputBinary, &imported, false, true) || !check(true))
                        return fail("image dictionary actual-DXF common metadata reexport/readback failed: source="
                            + std::to_string(static_cast<int>(targetVersion)) + " output="
                            + std::to_string(static_cast<int>(outputVersion)) + " binary="
                            + std::to_string(outputBinary));
                    ++importedCells;
                    if(focusedLegacyPair) {
                        const auto layers=imported.layers;const auto definitions=imported.imageDefinitions;
                        const std::string sentinel="IMAGE_TWO_LAYER_LEGACY_DESTINATION";
                        for(unsigned fault=0u;fault!=5u;++fault) {
                            if(fault==0u)imported.layers.front().handlePlotS="E";
                            if(fault==1u)imported.layers.push_back(imported.layers.front());
                            if(fault==2u)exporter.afterObjects=[&](){imported.layers.front().flags^=1;};
                            if(fault==3u)exporter.beforeFinalize=[&](){imported.imageDefinitions.begin()->second.u+=1.0;};
                            if(fault==4u){exporter.injectUnexpectedLayer=true;exporter.injectedLayerWritten=false;}
                            {std::ofstream output(target,std::ios::binary|std::ios::trunc);output<<sentinel;}
                            if(exporter.fileExport(target.string(),outputVersion,outputBinary,&imported,false,true)
                                ||(fault==4u&&!exporter.injectedLayerWritten))return fail("changed IMAGE/two-layer source or output was accepted");
                            std::ifstream output(target,std::ios::binary);
                            if(std::string((std::istreambuf_iterator<char>(output)),{})!=sentinel)
                                return fail("changed IMAGE/two-layer attempt replaced the destination");
                            output.close();imported.layers=layers;imported.imageDefinitions=definitions;
                            exporter.afterObjects={};exporter.beforeFinalize={};exporter.injectUnexpectedLayer=false;
                            if(!exporter.fileExport(target.string(),outputVersion,outputBinary,&imported,false,true)||!check(true))
                                return fail("restored IMAGE/two-layer source did not retry");
                            ++importedRetries;
                        }
                    }
                }
                if(focusedLegacyPair)continue;
                if (targetVersion != DRW::AC1032 || !binary) continue;
                const auto sourceDictionaries = imported.dictionaries;
                const auto sourceDefinitions = imported.imageDefinitions;
                const auto sourceRecords = imported.xRecords;
                const auto rootHandle = root->handle;
                const auto restoreImported = [&]() { imported.dictionaries = sourceDictionaries; imported.imageDefinitions = sourceDefinitions; imported.xRecords = sourceRecords; };
                const auto rootSource = [&]() -> DRW_Dictionary& {
                    return *std::find_if(imported.dictionaries.begin(), imported.dictionaries.end(), [&](const auto& value) { return value.handle == rootHandle; });
                };
                const auto writeImported = [&](bool encoding) { return exporter.fileExport(target.string(), DRW::AC1032, encoding, &imported, false, true); };
                const auto refusedImported = [&](bool encoding) {
                    const std::string sentinel = "IMPORTED_IMAGE_ROOT_DESTINATION";
                    { std::ofstream output(target, std::ios::binary); output << sentinel; }
                    const bool wrote = writeImported(encoding); std::ifstream input(target, std::ios::binary);
                    return !wrote && std::string((std::istreambuf_iterator<char>(input)), {}) == sentinel;
                };
                const std::vector<std::function<void()>> faults{
                    [&]() { rootSource().xDictHandle = 0xDEADu; },
                    [&]() { rootSource().xDictHandle = rootSource().reactorHandles.front(); },
                    [&]() { rootSource().reactorHandles = {0xDEADu}; },
                    [&]() { rootSource().appData.push_back(rootSource().appData.front()); },
                    [&]() { rootSource().appData.front().front().addString(102, "{ACAD_XDICTIONARY"); },
                    [&]() { std::next(rootSource().appData.front().begin())->addString(330, "DEAD"); },
                    [&]() { rootSource().m_entries.front().m_handle = 0xDEADu; },
                    [&]() { rootSource().m_entries.push_back(rootSource().m_entries.front()); },
                    [&]() { imported.xRecords.clear(); },
                    [&]() { for (auto& d : imported.dictionaries) if (d.handle == rootSource().xDictHandle) d.parentHandle = 0xDEADu; }
                };
                for (const auto& fault : faults) for (const bool encoding : {false, true}) {
                    fault(); if (!refusedImported(encoding)) return fail("imported image dictionary malformed common metadata was not atomically refused");
                    restoreImported(); if (!writeImported(encoding) || !check(true)) return fail("imported image dictionary restored source did not retry");
                    ++importedRetries;
                }
                const std::vector<std::function<void()>> lateFaults{
                    [&]() { rootSource().cloning = 4; },
                    [&]() { rootSource().xDictHandle = 0u; },
                    [&]() { rootSource().reactorHandles.clear(); },
                    [&]() { rootSource().m_entries.front().m_name += "_LATE"; },
                    [&]() { rootSource().extData.back()->addString(1000, "late-eed"); },
                    [&]() { rootSource().appData.pop_back(); }
                };
                for (const auto& fault : lateFaults) for (const bool final : {false, true}) for (const bool encoding : {false, true}) {
                    if (final) exporter.beforeFinalize = fault; else exporter.afterObjects = fault;
                    if (!refusedImported(encoding)) return fail("imported image dictionary late source mutation was published");
                    exporter.beforeFinalize = {}; exporter.afterObjects = {}; restoreImported();
                    if (!writeImported(encoding) || !check(true)) return fail("imported image dictionary late-source restoration retry failed");
                    ++importedLateRetries;
                }
                for (const auto outputVersion : {DRW::AC1015, DRW::AC1032}) for (const bool encoding : {false, true}) {
                    std::next(rootSource().appData.back().begin())->addString(1, "unqualified\\path");
                    if (!exporter.fileExport(target.string(), outputVersion, encoding, &imported, false, true)
                        || Access::rasterDictionaryCommon(exporter)) return fail("imported image dictionary compatible-unqualified text was refused or falsely compared");
                    restoreImported(); ++compatibleCells;
                }
                class Direct final : public dx_iface {
                public:
                    std::uint32_t imageRoot{0u}, groupRoot{0u};
                    void writeObjects() override {
                        for (const auto& source : cData->dictionaries) if (source.handle != imageRoot && source.handle != groupRoot) {
                            auto value = source; (void)dxfW->writeDictionary(&value);
                        }
                        for (const auto& source : cData->xRecords) { auto value = source; (void)dxfW->writeXRecord(&value); }
                        for (const auto& source : cData->dictionaryWithDefaults) { auto value = source; (void)dxfW->writeDictionaryWithDefault(&value); }
                        for (const auto& source : cData->rawPlaceholders) { auto value = source; (void)dxfW->writeRawDxfObject(&value); }
                    }
                } direct;
                direct.cData = &imported; direct.currentBlock = imported.mBlock; direct.imageRoot = rootHandle;
                for (const auto& entry : imported.namedObjectDictionary.m_entries) if (entry.m_name == "ACAD_GROUP") direct.groupRoot = entry.m_handle;
                const auto group = std::find_if(imported.dictionaries.begin(), imported.dictionaries.end(), [&](const auto& value) { return value.handle == direct.groupRoot; });
                if (group == imported.dictionaries.end()) return fail("direct imported image test lacks its generated GROUP dictionary source");
                Access::preserveGraphIdentities(direct);
                struct Field { int code; unsigned occurrence; };
                const std::vector<Field> fields{{0,0},{5,0},{330,0},{330,1},{330,2},{360,0},{100,0},{280,0},{281,0},
                    {3,0},{3,1},{360,1},{360,2},{102,0},{102,2},{102,4},{102,5},{1,0},{320,0},{1001,0},{1003,0},{1000,0}};
                for (const bool encoding : {false, true}) {
                    dxfRW codec(target.string().c_str()); direct.dxfW = &codec;
                    auto directClasses=imported.dxfClasses;
                    for(auto& cls:directClasses)if(cls.recName=="DICTIONARYWDFLT")cls.recName="ACDBDICTIONARYWDFLT";
                    codec.setDxfClasses(std::move(directClasses));
                    std::vector<DRW_LType> canonicalLineTypes;
                    for (const auto& row : imported.lineTypes) {
                        std::string name = row.name;
                        for (char& character : name)
                            if (character >= 'a' && character <= 'z') character -= 'a' - 'A';
                        if (name != "BYBLOCK" && name != "BYLAYER" && name != "CONTINUOUS") continue;
                        DRW_LType metadata;
                        static_cast<DRW_TableEntry&>(metadata) = static_cast<const DRW_TableEntry&>(row);
                        metadata.desc = row.desc;
                        canonicalLineTypes.push_back(std::move(metadata));
                    }
                    codec.setCanonicalLineTypeMetadata(std::move(canonicalLineTypes));
                    codec.setHandleRemap({{imported.namedObjectDictionary.handle,0xCu},{direct.groupRoot,0xDu}});
                    if(imported.dictionaryWithDefaults.size()!=1u||imported.rawPlaceholders.size()!=1u)
                        return fail("direct imported image test lacks the default plot graph");
                    const auto& plotDictionary=imported.dictionaryWithDefaults.front();
                    codec.setRootDictEntries({{"ACAD_PLOTSTYLENAME",DRW::toHexStr(plotDictionary.handle)}});
                    if(!codec.setDxfDefaultPlotStyleSourceHandles(plotDictionary.handle,plotDictionary.m_defaultEntryHandle))
                        return fail("direct imported image default plot setup failed");
                    codec.setDxfWriteRecordInventoryEnabled(true);
                    for (const auto& item : imported.dictionaries) if (item.handle != direct.groupRoot) (void)codec.reserveHandle(item.handle);
                    for (const auto& item : imported.xRecords) (void)codec.reserveHandle(item.handle);
                    std::vector<dxfRW::ImageDefinitionPlanEntry> plan;
                    for (const auto& item : imported.imageDefinitions) {
                        (void)codec.reserveHandle(item.first.second); plan.push_back({item.first.first,item.first.second,item.second});
                    }
                    if (!codec.setImageDefinitionPlan(std::move(plan)) || !codec.setGeneratedDictionarySourceRecords(
                            std::make_unique<DRW_Dictionary>(imported.namedObjectDictionary), std::make_unique<DRW_Dictionary>(*group),
                            std::make_unique<DRW_Dictionary>(rootSource()), imported.importGeneration)) return fail("direct imported image source plan setup failed");
                    const Field* selected = nullptr; unsigned faultMode = 0u, guard = 0u; bool applied = false, unrelated = false;
                    codec.setDxfObjectsWriteInspector([&](auto view) {
                        if (guard == 1u) throw std::runtime_error("image dictionary inspector exception");
                        if (guard == 2u) (void)codec.write(&direct, DRW::AC1032, encoding);
                        if (guard == 3u) (void)codec.setDxfObjectsWriteInspector({});
                        if (guard == 4u) (void)codec.read(&direct, false);
                        if (guard == 5u) codec.setDxfWriteRecordInventoryEnabled(false);
                        std::string changed(view.bytes);
                        if (selected) {
                            dx_raster_output::Cursor input(view.bytes, view.binary); dx_raster_output::Token token;
                            bool targetRecord = false; unsigned occurrence = 0u;
                            while (!input.done()) {
                                const auto begin = input.position(); if (!input.next(token)) break;
                                if (token.code == 0) {
                                    occurrence = 0u; targetRecord = false;
                                    dx_raster_output::Cursor peek(view.bytes.substr(input.position()), view.binary); dx_raster_output::Token self; std::uint32_t handle = 0u;
                                    targetRecord = token.text == "DICTIONARY" && peek.next(self) && self.code == 5
                                        && dx_raster_output::integer(self.text, handle, 16) && handle == codec.dxfWriteImageDictionaryHandle();
                                }
                                if (!targetRecord || token.code != selected->code || occurrence++ != selected->occurrence) continue;
                                const auto end = input.position();
                                if (faultMode == 1u) changed.erase(begin, end - begin);
                                else if (faultMode == 2u) changed.insert(end, changed.substr(begin, end - begin));
                                else if (faultMode == 3u) {
                                    if (view.binary) changed[begin] = static_cast<char>(selected->code + 1);
                                    else changed.replace(begin, changed.find('\n', begin) - begin, std::to_string(selected->code + 1));
                                } else {
                                    const auto value = view.binary ? begin + 2u : view.bytes.find('\n', begin) + 1u;
                                    if (view.binary) changed[value] ^= 1;
                                    else changed[value] = changed[value] == '2' ? '3' : '2';
                                }
                                applied = true; break;
                            }
                        }
                        if (unrelated) {
                            // Observer-input profile-isolation probe only. It
                            // is never written or treated as a MATERIAL receipt.
                            if (!view.binary) changed += "0\nMATERIAL\n5\n7FFFFFFE\n330\nC\n100\nAcDbMaterial\n90\n4294967295\n";
                            else {
                                const auto word = [&](std::uint32_t value, unsigned count) { for (unsigned n = 0; n < count; ++n) changed.push_back(static_cast<char>((value >> (8u * n)) & 255u)); };
                                const auto text = [&](unsigned code, const char* value) { word(code,2u); changed += value; changed.push_back('\0'); };
                                text(0,"MATERIAL"); text(5,"7FFFFFFE"); text(330,"C"); text(100,"AcDbMaterial"); word(90,2u); word(0xFFFFFFFFu,4u);
                            }
                        }
                        view.bytes = changed;
                        return Access::rasterObjects(direct, view) && Access::generatedRoots(direct, view);
                    });
                    codec.setDxfEntitySectionsWriteInspector([&](const auto& view, auto section) { return Access::rasterImages(direct, view, section); });
                    const auto directWrite = [&]() { Access::resetRasterOutput(direct); return codec.write(&direct, DRW::AC1032, encoding); };
                    const bool directWritten=directWrite();
                    const bool directReadback=directWritten&&check(true,&direct);
                    const bool directRoots=directWritten&&Access::generatedRootsFinal(direct,2u);
                    if(!directWritten||!directReadback||!directRoots) {
                        const auto diagnostic=codec.getLastDiagnostic();
                        return fail("direct imported image dictionary proof failed: binary="+std::to_string(encoding)
                            +" write="+std::to_string(directWritten)+" readback="+std::to_string(directReadback)
                            +" roots="+std::to_string(directRoots)+" code="+diagnostic.code+" message="+diagnostic.message);
                    }
                    std::size_t low = 0u, high = 1024u * 1024u;
                    while (low < high) { const auto middle = low + (high - low) / 2u; Access::rasterOutputBudget(direct,middle); if (directWrite()) high = middle; else low = middle + 1u; }
                    Access::rasterOutputBudget(direct,low ? low - 1u : 0u); const bool below = directWrite(); Access::rasterOutputBudget(direct,low);
                    if (!low || below || !directWrite() || !check(true,&direct)) return fail("imported image output one-under/exact budget retry failed");
                    Access::rasterOutputBudget(direct,dx_iface::ImageDefinitionCaptureMaxRetainedBytes); ++outputBudgets;
                    const auto atomicFailure = [&]() {
                        const std::string sentinel = "IMPORTED_IMAGE_OUTPUT_DESTINATION";
                        { std::ofstream output(target,std::ios::binary); output << sentinel; }
                        const bool wrote = directWrite(); std::ifstream input(target,std::ios::binary);
                        return !wrote && std::string((std::istreambuf_iterator<char>(input)),{}) == sentinel;
                    };
                    for (const auto& field : fields) for (faultMode = 0u; faultMode != 4u; ++faultMode) {
                        selected = &field; applied = false; const bool failed = atomicFailure(); selected = nullptr;
                        if (!applied || !failed || !directWrite() || !check(true,&direct)) {
                            std::cerr << "image dictionary field=" << field.code << " occurrence=" << field.occurrence << " mode=" << faultMode << " applied=" << applied << '\n';
                            return fail("imported image dictionary field/role refusal or same-codec retry failed");
                        }
                        ++wireRetries;
                    }
                    for (guard = 1u; guard != 6u; ++guard) {
                        const bool failed = atomicFailure(); const auto saved = guard; guard = 0u;
                        if (!failed || !directWrite() || !check(true,&direct)) return fail("imported image inspector guard/exception retry failed");
                        guard = saved; ++guardRetries;
                    }
                    guard = 0u; unrelated = true;
                    if (!directWrite() || !check(true,&direct)) return fail("unrelated MATERIAL color profile contaminated IMAGE dictionary comparison");
                    ++isolationCells; direct.dxfW = nullptr;
                }
            }
        }
        if (importedCommonOnly) continue;
        if (mode != 1u || version != DRW::AC1032) continue;
        if (!verifyRootedImageDictionaryRefusals(data, reader, exporter, native, target,
                write, check, retries, lateRetries, freshRetries))
            return false;
    }
    if (importedCommonOnly) {
        if(focusedLegacyPair) {
            if(cells!=12u||importedSources!=12u||importedCells!=120u||importedRetries!=600u)
                return fail("focused IMAGE/two-layer matrix skipped a control");
            std::cout<<"IMAGE/two-layer legacy cells="<<importedCells<<" atomic retries="<<importedRetries<<'\n';return true;
        }
        if (cells != 12u || importedSources != 12u || importedCells != 144u || importedRetries != 20u || importedLateRetries != 24u || compatibleCells != 4u
            || wireRetries != 176u || guardRetries != 10u || isolationCells != 2u || outputBudgets != 2u)
            return fail("imported image dictionary common matrix skipped a cell");
        std::cout << "Image dictionary actual-DXF sources=" << importedSources << " common metadata reexports=" << importedCells
                  << " source retries=" << importedRetries << " late retries=" << importedLateRetries << " compatible text cells=" << compatibleCells
                  << " wire retries=" << wireRetries << " inspector retries=" << guardRetries << " isolation cells=" << isolationCells << " output budget controls=" << outputBudgets << '\n';
        return true;
    }
    if (cells != 180u || ac1027Refusals != 36u || retries != 22u || lateRetries != 4u || freshRetries != 2u)
        return fail("unselected dictionary closure matrix skipped a control");
    std::cout << "Unselected/empty image dictionary projections=" << cells << " graph retry controls=" << retries << " late retries=" << lateRetries
              << " fresh native retries=" << freshRetries << " AC1027 refusals=" << ac1027Refusals << '\n';
    return true;
}

bool rasterDxfLiteralControls() {
    const std::string ascii = "0\nIMAGEDEF\n5\nABC\n330\nD\n100\nAcDbRasterImageDef\n90\n0\n1\nx.png\n"
        "10\n16\n20\n8\n11\n0.25\n12\n0.5\n280\n1\n281\n5\n";
    const std::string_view hex = "0000494d414745444546000500414243004a014400640041634462526173746572496d61676544656600"
        "5a00000000000100782e706e67000a00000000000000304014000000000000002040"
        "0b00000000000000d03f0c00000000000000e03f1801010019010500";
    std::string binary;
    for (std::size_t at = 0; at < hex.size(); at += 2u) {
        unsigned value = 0;
        if (!dx_raster_output::integer(hex.substr(at, 2u), value, 16)) return false;
        binary.push_back(static_cast<char>(value));
    }
    unsigned negatives = 0u;
    for (const bool bin : {false, true}) {
        const auto& bytes = bin ? binary : ascii;
        const auto verify = [&](std::string_view bytes) {
            bool seen = false;
            const bool valid = dx_raster_output::inspect(bytes, bin,
                [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                    if (seen || name != "IMAGEDEF" || handle != 0xABCu) return false;
                    seen = true;
                    dx_raster_output::Match m(body, bin);
                    return m.handle(5, 0xABCu) && m.handle(330, 0xDu) && m.text(100, "AcDbRasterImageDef")
                        && m.number(90, 0) && m.text(1, "x.png") && m.real(10, 16.0) && m.real(20, 8.0)
                        && m.real(11, 0.25) && m.real(12, 0.5) && m.number(280, 1) && m.number(281, 5) && m.done();
                });
            return seen && valid;
        };
        if (!verify(bytes)) return fail("independent DXF frozen literal failed");
        for (std::size_t size = 0; size < bytes.size(); ++size) {
            if (verify(std::string_view(bytes).substr(0, size))) return fail("independent DXF literal truncation admitted");
            ++negatives;
        }
    }
    std::cout << "Independent raster DXF literal cells=2 short-prefix refusals=" << negatives << '\n';
    return true;
}

bool selectedRasterReactorMetadata() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto base = std::filesystem::temp_directory_path() / ("libdxfrw-selected-raster-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto path = std::filesystem::path(base.string() + ".dxf");
    const auto native = std::filesystem::path(base.string() + ".dwg");
    struct Cleanup { std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } cleanup{path}, nativeCleanup{native};
    dx_data data;
    dx_iface author; author.cData = &data; author.currentBlock = data.mBlock;
    DRW_AppId app; app.name = "RASTER_META_APP"; author.addAppId(app);
    DRW_Layer layer; layer.name = "RASTER_META_LAYER"; author.addLayer(layer);
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xE100u;
    data.namedObjectDictionary.m_entries = {{"ACAD_IMAGE_DICT", 0xE101u}};
    DRW_Dictionary images; images.handle = 0xE101u; images.parentHandle = 0xE100u;
    images.m_entries = {{"SOURCE_IMAGE", 0xE110u}}; data.dictionaries.push_back(images);
    DRW_Image image; image.handle = 0xE120u; image.ref = 0xE110u; image.m_imageDefReactorHandle = 0xE121u;
    image.sizeu = 16.0; image.sizev = 8.0; image.secPoint = {1, 0, 0}; image.vVector = {0, 1, 0};
    author.addImage(&image);
    DRW_ImageDef definition; definition.handle = image.ref; definition.parentHandle = images.handle;
    definition.name = "selected-reactor.png"; definition.u = 16.0; definition.v = 8.0;
    definition.up = 0.25; definition.vp = 0.5; definition.loaded = 1; definition.resolution = 5;
    definition.reactorHandles = {image.m_imageDefReactorHandle}; author.linkImage(&definition);
    const auto addEed = [](DRW_TableEntry& record) {
        record.extData.push_back(new DRW_Variant(1001, std::string("RASTER_META_APP")));
        auto* layerRef = new DRW_Variant(1003, std::string("RASTER_META_LAYER"));
        layerRef->setLayerRefName("RASTER_META_LAYER"); record.extData.push_back(layerRef);
        record.extData.push_back(new DRW_Variant(1000, std::string("selected-reactor-xdata")));
        record.extData.push_back(new DRW_Variant(1070, static_cast<std::int32_t>(7)));
    };
    DRW_ImageDefinitionReactor reactor; reactor.handle = image.m_imageDefReactorHandle;
    reactor.parentHandle = image.handle; reactor.m_classVersion = 2; reactor.xDictHandle = 0xE130u;
    reactor.reactorHandles = {0xE131u}; addEed(reactor);
    reactor.extData.push_back(new DRW_Variant(1004, std::vector<std::uint8_t>{0u, 1u, 127u, 255u}));
    reactor.extData.push_back(new DRW_Variant(1005, std::string("E110")));
    reactor.extData.push_back(new DRW_Variant(1071, static_cast<std::int32_t>(123456)));
    reactor.extData.push_back(new DRW_Variant(1040, -0.0));
    reactor.extData.push_back(new DRW_Variant(1010, DRW_Coord(1.25, -2.5, 3.75)));
    reactor.appData.push_back({{102, std::string("{RASTER_META")}, {1, std::string("selected-reactor-appdata")},
        {330, std::string("E131")}, {102, std::string("}")}});
    author.addImageDefinitionReactor(reactor);
    DRW_Dictionary extension; extension.handle = reactor.xDictHandle; extension.parentHandle = reactor.handle;
    extension.hardOwner = 1; extension.m_entries = {{"REACTOR_VALUE", 0xE131u}}; data.dictionaries.push_back(extension);
    DRW_XRecord child; child.handle = 0xE131u; child.parentHandle = extension.handle;
    child.m_values = {{1, std::string("reactor-child")}, {330, static_cast<std::int64_t>(reactor.handle)}};
    child.m_dataEntries = child.m_values; data.xRecords.push_back(child);
    class Exporter final : public dx_iface {
    public:
        unsigned late{0u};
        bool finalizeDxfWrite() override {
            if (late == 1u) cData->imageDefinitionReactors.begin()->second.m_classVersion = 3;
            if (late == 2u) cData->imageDefinitions.clear();
            if (late == 3u) cData->images.front()->ref = 0xDEADu;
            if (late == 4u) cData->images.front()->m_imageDefReactorHandle = 0xDEADu;
            if (late == 5u) cData->imageDefinitionReactors.clear();
            if (late == 6u) cData->images.front()->space = static_cast<DRW::Space>(1);
            const bool ok = dx_iface::finalizeDxfWrite();
            if (!ok && !late) Access::rasterDebug(*this);
            return ok;
        }
    } exporter;
    const auto check = [&]() {
        dx_data actual; dx_iface reader;
        if (!reader.fileImport(path.string(), &actual, false) || actual.imageDefinitions.size() != 1u
            || actual.imageDefinitionReactors.size() != 1u || actual.images.size() != 1u) return false;
        const auto& r = actual.imageDefinitionReactors.begin()->second;
        const auto& d = actual.imageDefinitions.begin()->second;
        return r.m_classVersion == 2 && r.parentHandle == actual.images.front()->handle
            && r.handle == actual.images.front()->m_imageDefReactorHandle && r.xDictHandle != 0u
            && r.reactorHandles.size() == 1u && r.extData.size() == 9u && actual.xRecords.size() == 1u
            && r.reactorHandles.front() == actual.xRecords.front().handle
            && actual.xRecords.front().m_dataEntries.back().i64_val() == r.handle
            && std::count(d.reactorHandles.begin(), d.reactorHandles.end(), r.handle) == 1;
    };
    unsigned cells = 0u, retries = 0u, wireRefusals = 0u, nativeCells = 0u,
        nativeRefusals = 0u, guardRefusals = 0u;
    std::size_t outputBudget = 0u;
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032})
      for (const bool binary : {false, true}) {
        if (!exporter.fileExport(path.string(), version, binary, &data, false, true) || !check()
            || !Access::rasterOutputPublished(exporter, 2u, 1u)) return fail("selected-reactor metadata/proofs missing");
        dx_data readback; dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || !exporter.fileExport(path.string(), version, binary, &readback, false, true) || !check()
            || !Access::rasterOutputPublished(exporter, 2u, 1u)) return fail("selected-reactor readback/reexport failed");
        ++cells;
    }
    auto* block = new dx_ifaceBlock(); block->name = "RASTER_BLOCK"; data.blocks.push_back(block);
    block->ent.splice(block->ent.end(), data.mBlock->ent);
    for (const bool binary : {false, true}) {
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true) || !check()
            || !Access::rasterOutputPublished(exporter, 2u, 1u)) return fail("BLOCKS raster edge proof failed");
    }
    data.mBlock->ent.splice(data.mBlock->ent.end(), block->ent);
    const auto originalReactors = data.imageDefinitionReactors;
    const auto originalDefinitions = data.imageDefinitions;
    const auto originalDictionaries = data.dictionaries;
    const std::vector<std::function<void()>> faults{
        [&]() { data.imageDefinitionReactors.begin()->second.m_classVersion = 3; },
        [&]() { data.imageDefinitionReactors.begin()->second.parentHandle = definition.handle; },
        [&]() { data.imageDefinitionReactors.begin()->second.xDictHandle = child.handle; },
        [&]() { data.imageDefinitionReactors.begin()->second.reactorHandles = {0xDEADu}; },
        [&]() { data.dictionaries.back().parentHandle = definition.handle; },
        [&]() { data.imageDefinitionReactors.begin()->second.extData.front()->addString(1001, "MISSING_APP"); },
        [&]() { data.imageDefinitionReactors.begin()->second.appData.push_back({
            {102, std::string("{ACAD_REACTORS")}, {330, std::string("E130")}, {102, std::string("}")}}); },
        [&]() { for (unsigned i = 0; i < 2u; ++i) data.imageDefinitionReactors.begin()->second.appData.push_back({
            {102, std::string("{ACAD_XDICTIONARY")}, {360, std::string("E130")}, {102, std::string("}")}}); },
        [&]() { data.imageDefinitionReactors.begin()->second.setDwgCommonObjectState(1, 0, true); },
        [&]() { exporter.late = 1u; },
        [&]() { exporter.late = 2u; },
        [&]() { exporter.late = 3u; },
        [&]() { exporter.late = 4u; },
        [&]() { exporter.late = 5u; },
        [&]() { exporter.late = 6u; },
    };
    const std::string sentinel = "SELECTED_RASTER_ATOMIC_DESTINATION";
    for (const bool binary : {false, true}) for (const auto& fault : faults) {
        { std::ofstream file(path, std::ios::binary); file << sentinel; }
        fault(); const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true);
        std::ifstream file(path, std::ios::binary); const std::string actual((std::istreambuf_iterator<char>(file)), {});
        file.close(); exporter.late = 0u; data.imageDefinitionReactors = originalReactors; data.dictionaries = originalDictionaries;
        data.imageDefinitions = originalDefinitions; data.images.front()->ref = image.ref;
        data.images.front()->m_imageDefReactorHandle = image.m_imageDefReactorHandle; data.images.front()->space = image.space;
        if (wrote || actual != sentinel || Access::rasterOutputPublished(exporter, 2u, 1u)
            || !exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true) || !check())
            return fail("selected-reactor failure/restoration retry failed");
        ++retries;
    }
    // Keep compatible projections distinct from qualified literal-text facts.
    for (const bool binary : {false, true}) for (const auto& name : {
            std::string("legacy-\xC3\xA9.png"), std::string("C:\\literal\\selected.png")}) {
        data.imageDefinitions.begin()->second.name = name;
        if (!exporter.fileExport(path.string(), DRW::AC1015, binary, &data, false, true)
            || !Access::rasterOutputPublished(exporter, 1u, 1u)) return fail("unqualified text broke compatible raster projection");
    }
    data.imageDefinitions = originalDefinitions;
    for (const bool binary : {false, true}) {
        std::vector<std::uint8_t> bytes(260u);
        for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<std::uint8_t>(i);
        data.imageDefinitionReactors.begin()->second.extData.at(4)->addBinary(1004, bytes);
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true)
            || !Access::rasterOutputPublished(exporter, 2u, 1u)) return fail("multi-chunk XDATA byte proof failed");
        dx_data actual; dx_iface reader;
        if (!reader.fileImport(path.string(), &actual, false) || actual.imageDefinitionReactors.begin()->second.extData.size() != 11u
            || !exporter.fileExport(path.string(), DRW::AC1032, binary, &actual, false, true)
            || !Access::rasterOutputPublished(exporter, 2u, 1u)) return fail("multi-chunk XDATA readback proof failed");
        data.imageDefinitionReactors = originalReactors;
    }
    // Direct facade session: substitute a copied staged view, never mutate the
    // real stream. Inspector refusal must abort publication and permit retry.
    class Direct final : public dx_iface {
    public:
        void writeEntities() override {
            auto image = *cData->images.front();
            (void)dxfW->writeImage(&image, "", image.sourceImportGeneration, image.ref);
        }
        void writeObjects() override {
            auto extension = cData->dictionaries.back(); auto child = cData->xRecords.front();
            (void)dxfW->writeDictionary(&extension); (void)dxfW->writeXRecord(&child);
        }
    } direct;
    direct.cData = &data; direct.currentBlock = data.mBlock;
    struct Fault { const char* name; int code; unsigned occurrence; };
    const std::vector<Fault> fields{
        {"IMAGEDEF", 0, 0}, {"IMAGEDEF", 5, 0}, {"IMAGEDEF", 330, 0}, {"IMAGEDEF", 330, 1},
        {"IMAGEDEF", 100, 0}, {"IMAGEDEF", 90, 0}, {"IMAGEDEF", 1, 0},
        {"IMAGEDEF", 10, 0}, {"IMAGEDEF", 20, 0}, {"IMAGEDEF", 11, 0}, {"IMAGEDEF", 21, 0},
        {"IMAGEDEF", 280, 0}, {"IMAGEDEF", 281, 0},
        {"IMAGEDEF_REACTOR", 0, 0}, {"IMAGEDEF_REACTOR", 5, 0}, {"IMAGEDEF_REACTOR", 330, 0}, {"IMAGEDEF_REACTOR", 330, 1},
        {"IMAGEDEF_REACTOR", 360, 0}, {"IMAGEDEF_REACTOR", 1, 0}, {"IMAGEDEF_REACTOR", 100, 0},
        {"IMAGEDEF_REACTOR", 90, 0}, {"IMAGEDEF_REACTOR", 330, 2}, {"IMAGEDEF_REACTOR", 330, 3},
        {"IMAGEDEF_REACTOR", 102, 0}, {"IMAGEDEF_REACTOR", 102, 2}, {"IMAGEDEF_REACTOR", 102, 4},
        {"IMAGEDEF_REACTOR", 1001, 0}, {"IMAGEDEF_REACTOR", 1003, 0},
        {"IMAGEDEF_REACTOR", 1000, 0}, {"IMAGEDEF_REACTOR", 1070, 0},
        {"IMAGEDEF_REACTOR", 1004, 0}, {"IMAGEDEF_REACTOR", 1005, 0}, {"IMAGEDEF_REACTOR", 1071, 0},
        {"IMAGEDEF_REACTOR", 1040, 0}, {"IMAGEDEF_REACTOR", 1010, 0},
        {"IMAGE", 340, 0}, {"IMAGE", 360, 0},
        {"RASTER_DICTIONARY", 0, 0}, {"RASTER_DICTIONARY", 5, 0}, {"RASTER_DICTIONARY", 330, 0},
        {"RASTER_DICTIONARY", 100, 0}, {"RASTER_DICTIONARY", 280, 0}, {"RASTER_DICTIONARY", 281, 0},
        {"RASTER_DICTIONARY", 3, 0}, {"RASTER_DICTIONARY", 350, 0}
    };
    for (const bool binary : {false, true}) {
        dxfRW codec(path.string().c_str()); direct.dxfW = &codec;
        dxfRW::ImageDefinitionPlanEntry planned{0u, definition.handle, definition}; planned.selectedReactors = {reactor};
        if (!codec.setImageDefinitionPlan({planned}) || !codec.setGeneratedDictionarySourceRecords(
            std::make_unique<DRW_Dictionary>(data.namedObjectDictionary), nullptr,
            std::make_unique<DRW_Dictionary>(images), 0u)) return fail("direct selected-reactor plan setup failed");
        codec.setHandleRemap({{data.namedObjectDictionary.handle, 0xCu}});
        codec.setDxfWriteRecordInventoryEnabled(true);
        for (const auto handle : {definition.handle, reactor.handle, extension.handle, child.handle}) codec.reserveHandle(handle);
        const Fault* selected = nullptr; unsigned mode = 0u, guardFault = 0u; bool faultApplied = false;
        const auto mutate = [&](const auto& view) {
            std::string result(view.bytes);
            if (!selected) return result;
            dx_raster_output::Cursor input(view.bytes, view.binary); dx_raster_output::Token token;
            std::string_view name; unsigned occurrence = 0u; bool rasterDictionary = false;
            while (!input.done()) {
                const auto start = input.position(); if (!input.next(token)) break;
                if (token.code == 0) {
                    name = token.text; occurrence = 0u; rasterDictionary = false;
                    if (name == "DICTIONARY" && std::string_view(selected->name) == "RASTER_DICTIONARY") {
                        std::uint32_t output = 0u, self = 0u;
                        (void)codec.dxfWriteImageDictionarySource(output);
                        dx_raster_output::Cursor peek(view.bytes.substr(input.position()), view.binary); dx_raster_output::Token next;
                        rasterDictionary = peek.next(next) && next.code == 5 && dx_raster_output::integer(next.text, self, 16) && self == output;
                    }
                    if (selected->code != 0) continue;
                }
                if ((!rasterDictionary && name != selected->name) || token.code != selected->code || occurrence++ != selected->occurrence) continue;
                const auto end = input.position();
                if (mode == 1u) result.erase(start, end - start);
                else if (mode == 2u) result.insert(end, result.substr(start, end - start));
                else if (mode == 3u) {
                    if (view.binary) result[start] = static_cast<char>(selected->code + 1);
                    else result.replace(start, result.find('\n', start) - start, std::to_string(selected->code + 1));
                } else {
                    const auto value = view.binary ? start + 2u : view.bytes.find('\n', start) + 1u;
                    if (view.binary) result[value] ^= 1;
                    else result[value] = result[value] == '2' ? '3' : '2';
                }
                faultApplied = true; break;
            }
            return result;
        };
        codec.setDxfObjectsWriteInspector([&](auto view) {
            const auto changed = mutate(view); view.bytes = changed;
            return Access::rasterObjects(direct, view);
        });
        codec.setDxfEntitySectionsWriteInspector([&](auto view, auto section) {
            if (section == "ENTITIES") {
                if (guardFault == 1u) throw std::runtime_error("raster inspector controlled exception");
                if (guardFault == 2u) (void)codec.write(&direct, DRW::AC1032, binary);
                if (guardFault == 3u) (void)codec.setDxfEntitySectionsWriteInspector({});
                if (guardFault == 4u) (void)codec.read(&direct, false);
                if (guardFault == 5u) codec.setDxfWriteRecordInventoryEnabled(false);
            }
            const auto changed = mutate(view); view.bytes = changed;
            return Access::rasterImages(direct, view, section);
        });
        const auto write = [&]() { Access::resetRasterOutput(direct); return codec.write(&direct, DRW::AC1032, binary); };
        if (!write()) return fail("direct staged raster proof positive failed");
        std::uint32_t inactive = 1u;
        if (codec.dxfWriteImageDictionarySource(inactive) || inactive != 0u) return fail("frozen image dictionary view escaped its write attempt");
        std::size_t low = 0u, high = 65536u;
        while (low < high) {
            const auto middle = low + (high - low) / 2u;
            Access::rasterOutputBudget(direct, middle);
            if (write()) high = middle; else low = middle + 1u;
        }
        outputBudget = low;
        Access::rasterOutputBudget(direct, low ? low - 1u : 0u);
        const bool below = write(); Access::rasterOutputBudget(direct, low);
        if (!low || below || !write()) return fail("raster output exact/one-under accounted allowance failed");
        Access::rasterOutputBudget(direct, dx_iface::ImageDefinitionCaptureMaxRetainedBytes);
        for (guardFault = 1u; guardFault <= 5u; ++guardFault) {
            { std::ofstream file(path, std::ios::binary); file << sentinel; }
            const bool wrote = write();
            std::ifstream file(path, std::ios::binary); const std::string actual((std::istreambuf_iterator<char>(file)), {}); file.close();
            const auto saved = guardFault; guardFault = 0u;
            if (wrote || actual != sentinel || !write()) return fail("raster entity inspector guard/exception retry failed");
            guardFault = saved; ++guardRefusals;
        }
        guardFault = 0u;
        for (const auto& field : fields) for (mode = 0u; mode < 4u; ++mode) {
            { std::ofstream file(path, std::ios::binary); file << sentinel; }
            selected = &field; faultApplied = false; const bool wrote = write(); selected = nullptr;
            std::ifstream file(path, std::ios::binary); const std::string actual((std::istreambuf_iterator<char>(file)), {}); file.close();
            if (!faultApplied || wrote || actual != sentinel || !write()) {
                std::cerr << "raster output fault name=" << field.name << " code=" << field.code
                    << " occurrence=" << field.occurrence << " mode=" << mode << " applied=" << faultApplied << " wrote=" << wrote << '\n';
                return fail("exact raster field/role refusal or same-facade retry failed");
            }
            ++wireRefusals;
        }
        direct.dxfW = nullptr;
    }
    // Independently framed native source profiles, with selected EED/extension
    // metadata (foreign DXF appdata is authored above, not invented in DWG).
    class Native final : public dx_iface {
    public:
        explicit Native(dwgRW& output) : output(output) { cData = &storage; currentBlock = storage.mBlock;
            app.name = "RASTER_META_APP"; layer.name = "RASTER_META_LAYER"; }
        void writeHeader(DRW_Header& h) override { h.vars.clear(); }
        void collectDwgAppIds() override { ok = output.addAppId(&app) && ok; }
        void writeAppId() override {}
        void writeLayers() override { ok = output.addLayer(&layer); }
        void writeDwgClasses() override { ok = output.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_DICT", 0xE101u) && ok; }
        void writeEntities() override {
            auto image = sourceImage; auto definition = sourceDefinition; auto reactor = sourceReactor;
            reactor.appData.clear(); const std::string path = definition.name;
            ok = output.writeImage(&image, &path, &definition, &reactor) && ok;
            definitionHandle = image.ref; reactorHandle = image.m_imageDefReactorHandle;
        }
        void writeObjects() override {
            auto images = sourceImages; images.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            images.m_entries.front().m_handle = definitionHandle;
            auto extension = sourceExtension; extension.parentHandle = reactorHandle;
            auto child = sourceChild; child.m_values.back().addInt64(330, reactorHandle); child.m_dataEntries = child.m_values;
            ok = output.writeDictionary(&images) && output.writeDictionary(&extension) && output.writeXRecord(&child) && ok;
        }
        bool finalizeDwgWrite() override { return ok && definitionHandle && reactorHandle; }
        bool finalizeDwgWriteStructure() override { return true; }
        dwgRW& output; dx_data storage; DRW_AppId app; DRW_Layer layer; bool ok{false};
        DRW_Image sourceImage; DRW_ImageDef sourceDefinition; DRW_ImageDefinitionReactor sourceReactor;
        DRW_Dictionary sourceImages, sourceExtension; DRW_XRecord sourceChild;
        std::uint32_t definitionHandle{0}, reactorHandle{0};
    };
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        dwgRW writer(native.string().c_str()); Native fixture(writer);
        fixture.sourceImage = image; fixture.sourceDefinition = definition; fixture.sourceDefinition.reactorHandles.clear();
        fixture.sourceReactor = reactor; fixture.sourceImages = images; fixture.sourceExtension = extension; fixture.sourceChild = child;
        // Native writeImage mints the definition identity. Target the stable
        // authored child, not the definition's obsolete DXF source alias.
        fixture.sourceReactor.extData.at(5)->addString(1005, "E131");
        if (!writer.write(&fixture, version, false)) return fail("native selected-reactor fixture author failed");
        dx_data imported; dx_iface reader;
        if (!reader.fileImport(native.string(), &imported, false) || !Access::rasterWireReady(imported))
            return fail("native selected-reactor source observation failed");
        for (const bool binary : {false, true}) {
            const bool exported = exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
            if (version == DRW::AC1027) {
                if (exported || Access::rasterOutputPublished(exporter, 2u, 1u))
                    return fail("unqualified AC1027 source bypassed strict-output refusal");
                ++nativeRefusals;
                continue;
            }
            if (!exported || !check() || !Access::rasterOutputPublished(exporter, 2u, 1u))
                return fail("native selected-reactor projection/readback/output proof failed");
            ++nativeCells;
        }
    }
    if (wireRefusals != 360u) return fail("raster dictionary/field fault matrix skipped a control");
    if (nativeRefusals != 2u) return fail("AC1027 incomplete-source refusal matrix skipped a control");
    std::cout << "Selected raster metadata authored/reexports=" << cells << " native=" << nativeCells
        << " native incomplete-source refusals=" << nativeRefusals
        << " refusal/retries=" << retries << " exact field/role fault retries=" << wireRefusals
        << " inspector guards=" << guardRefusals << " accounted output allowance=" << outputBudget << '\n';
    return true;
}

template <typename ExporterType, typename Check, typename CleanupType>
bool verifyGeneratedImageDefinitionNativeControls(
        const std::filesystem::path& path, ExporterType& exporter,
        const Check& check, const CleanupType&, unsigned& cells,
        unsigned& refusals, unsigned& resourceRefusals, unsigned& nativeCells,
        unsigned& reexports, unsigned& reactorRefusals, unsigned& immutableRefusals,
        unsigned& wireRefusals, unsigned& permissiveRoleWitnesses,
        unsigned& unqualifiedAc1027Faults, unsigned& unqualifiedAc1027Refusals) {
    class NativeAuthor final : public dx_iface {
    public:
        explicit NativeAuthor(dwgRW& writer) : output(writer) { cData = &storage; currentBlock = storage.mBlock; }
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeDwgClasses() override {
            registered = output.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_DICT", 0xB601u);
        }
        void writeEntities() override {
            DRW_Image image;
            image.sizeu = 16.0; image.sizev = 8.0;
            image.secPoint = DRW_Coord(1.0, 0.0, 0.0); image.vVector = DRW_Coord(0.0, 1.0, 0.0);
            DRW_ImageDef definition;
            definition.parentHandle = 0xB601u; definition.xDictHandle = 0xB630u;
            definition.reactorHandles = {0xB631u};
            definition.u = 16.0; definition.v = 8.0; definition.up = 0.25; definition.vp = 0.5;
            definition.loaded = 1; definition.resolution = 5;
            const std::string name = "native-image-extension.png";
            if (output.writeImage(&image, &name, &definition)) definitionHandle = image.ref;
        }
        void writeObjects() override {
            DRW_Dictionary images;
            images.handle = 0xB601u; images.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            images.m_entries = {{"SOURCE_IMAGE", definitionHandle}};
            DRW_Dictionary extension;
            extension.handle = 0xB630u; extension.parentHandle = definitionHandle;
            extension.hardOwner = 1; extension.cloning = 2;
            extension.m_entries = {{"IMAGE_EXTENSION_VALUE", 0xB631u}};
            DRW_XRecord child;
            child.handle = 0xB631u; child.parentHandle = extension.handle;
            child.m_values.emplace_back(1, std::string("IMAGE_EXTENSION_CHILD"));
            child.m_values.emplace_back(330, static_cast<std::int64_t>(definitionHandle));
            child.m_dataEntries = child.m_values;
            wrote = output.writeDictionary(&images) && output.writeDictionary(&extension)
                && output.writeXRecord(&child);
        }
        bool finalizeDwgWrite() override { return registered && wrote && definitionHandle; }
        bool finalizeDwgWriteStructure() override { return true; }
        dwgRW& output; dx_data storage; bool registered{false}, wrote{false};
        std::uint32_t definitionHandle{0u};
    };
    const auto native = std::filesystem::path(path.string() + ".dwg");
    CleanupType nativeCleanup{native};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        dwgRW writer(native.string().c_str());
        NativeAuthor source(writer);
        dx_data imported;
        dx_iface importer;
        if (!writer.write(&source, version, true) || !importer.fileImport(native.string(), &imported, false)
            || imported.images.size() != 1u
            || imported.imageDefinitions.size() != 1u || imported.xRecords.size() != 1u
            || !DxIfaceStandardDwgCaptureTestAccess::rasterReady(imported, 2u)
            || !DxIfaceStandardDwgCaptureTestAccess::rasterWireReady(imported)
            || !DxIfaceStandardDwgCaptureTestAccess::rasterUnchanged(importer)
            || imported.imageDefinitionReactors.size() != 1u
            || imported.imageDefinitions.begin()->second.handle != imported.images.front()->ref
            || imported.imageDefinitionReactors.begin()->second.handle != imported.images.front()->m_imageDefReactorHandle
            || imported.imageDefinitionReactors.begin()->second.parentHandle != imported.images.front()->handle
            || imported.imageDefinitions.begin()->second.xDictHandle != 0xB630u
            || imported.imageDefinitions.begin()->second.reactorHandles != std::vector<std::uint32_t>{
                0xB631u, imported.images.front()->m_imageDefReactorHandle})
            return fail("native IMAGEDEF extension source did not import");
        class WireFaultImporter final : public dx_iface {
        public:
            DxIfaceStandardDwgCaptureTestAccess::RasterWireFault fault;
            bool changed{false};
            bool roleStillParsed{false};
            void addUnsupportedObject(const DRW_UnsupportedObject& original) override {
                if (original.m_handle != fault.handle) {
                    dx_iface::addUnsupportedObject(original); return;
                }
                auto raw = original;
                for (unsigned n = 0; n < fault.width; ++n) {
                    const auto bit = fault.begin + n;
                    const auto mask = static_cast<std::uint8_t>(1u << (7u - bit % 8u));
                    auto& byte = raw.m_rawBytes.at(bit / 8u);
                    byte = static_cast<std::uint8_t>((byte & ~mask)
                        | (((fault.value >> (fault.width - n - 1u)) & 1u) ? mask : 0u));
                }
                changed = true;
                if (fault.width == 4u) {
                    // Witness only, never the independent oracle: ordinary
                    // typed parsing may accept a different edge role/value0.
                    DRW_TextCodec codec; codec.setVersion(raw.m_version, false);
                    dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
                    if (DxIfaceStandardDwgCaptureTestAccess::definitionSource(raw)) {
                        RasterProductionProbe<DRW_ImageDef> probe;
                        roleStillParsed = probe.parseDwg(raw.m_version, &body, raw.m_bodyBitSize) && body.isGood();
                    } else {
                        RasterProductionProbe<DRW_ImageDefinitionReactor> probe;
                        roleStillParsed = probe.parseDwg(raw.m_version, &body, raw.m_bodyBitSize) && body.isGood();
                    }
                }
                dx_iface::addUnsupportedObject(raw);
            }
        };
        for (const auto fault : DxIfaceStandardDwgCaptureTestAccess::rasterWireFaults(imported)) {
            dx_data bad;
            WireFaultImporter reader;
            reader.fault = fault;
            if (!reader.fileImport(native.string(), &bad, false) || !reader.changed
                || DxIfaceStandardDwgCaptureTestAccess::rasterUnchanged(reader))
                return fail("independent raster byte fault did not close source admission");
            if (reader.roleStillParsed) ++permissiveRoleWitnesses;
            // The AC1027 whole-source guard rejects even the corrected input.
            // Keep observing its byte faults, but do not count the outer guard
            // as evidence that the raster output gate rejected those faults.
            if (version == DRW::AC1027) {
                ++unqualifiedAc1027Faults;
                continue;
            }
            for (const bool binary : {false, true}) {
                const std::string sentinel = "RASTER_WIRE_ATOMIC_DESTINATION";
                { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
                const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &bad, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                std::ifstream prior(path, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)), {});
                prior.close();
                if (wrote || retained != sentinel
                    || !exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                    || !check(false))
                    return fail("raster byte fault refusal/corrected source retry failed");
                ++wireRefusals;
            }
        }
        if (version == DRW::AC1021) {
            if (!DxIfaceStandardDwgCaptureTestAccess::rasterCaptureControls(imported))
                return fail("raster DWG raw/publication/baseline capture bounds or identity controls failed");
            const auto originalReactors = imported.imageDefinitionReactors;
            const auto originalEntities = imported.mBlock->ent;
            auto* image = imported.images.front();
            const auto sourceImage = *image;
            const auto originalDefinitions = imported.imageDefinitions;
            const std::vector<std::function<void()>> sourceEdits{
                [&]() { ++imported.imageDefinitions.begin()->second.imgVersion; },
                [&]() { imported.imageDefinitions.begin()->second.name += "EDITED"; },
                [&]() { imported.imageDefinitions.begin()->second.u += 1.0; },
                [&]() { imported.imageDefinitions.begin()->second.v += 1.0; },
                [&]() { imported.imageDefinitions.begin()->second.up += 1.0; },
                [&]() { imported.imageDefinitions.begin()->second.vp += 1.0; },
                [&]() { imported.imageDefinitions.begin()->second.loaded = 0; },
                [&]() { imported.imageDefinitions.begin()->second.resolution = 2; },
                [&]() { ++imported.imageDefinitions.begin()->second.handle; },
                [&]() { ++imported.imageDefinitions.begin()->second.parentHandle; },
                [&]() { ++imported.imageDefinitions.begin()->second.xDictHandle; },
                [&]() { imported.imageDefinitions.begin()->second.reactorHandles.pop_back(); },
                [&]() { imported.imageDefinitions.begin()->second.reactors.emplace("EDIT", "1"); },
                [&]() { imported.imageDefinitions.begin()->second.flags ^= 1; },
                [&]() { imported.imageDefinitions.begin()->second.appData.push_back({{1, std::string("EDITED")}}); },
                [&]() { imported.imageDefinitions.clear(); },
                [&]() { auto value = imported.imageDefinitions.begin()->second; imported.imageDefinitions.clear();
                    imported.imageDefinitions.emplace(dx_data::ImageDefinitionKey{99u, value.handle}, value); },
                [&]() { ++imported.imageDefinitionReactors.begin()->second.m_classVersion; },
                [&]() { ++imported.imageDefinitionReactors.begin()->second.handle; },
                [&]() { ++imported.imageDefinitionReactors.begin()->second.parentHandle; },
                [&]() { imported.imageDefinitionReactors.begin()->second.flags ^= 1; },
                [&]() { imported.imageDefinitionReactors.begin()->second.reactorHandles = {0xB631u}; },
                [&]() { imported.imageDefinitionReactors.begin()->second.appData.push_back({{1, std::string("EDITED")}}); },
                [&]() { imported.imageDefinitionReactors.clear(); },
            };
            std::size_t sourceEditIndex = 0u;
            for (const bool binary : {false, true}) for (const auto& edit : sourceEdits) {
                const std::string sentinel = "IMMUTABLE_RASTER_SOURCE_DESTINATION";
                { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
                edit();
                const bool unchanged = DxIfaceStandardDwgCaptureTestAccess::rasterUnchanged(importer);
                const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                imported.imageDefinitions = originalDefinitions;
                imported.imageDefinitionReactors = originalReactors;
                std::ifstream prior(path, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)), {});
                prior.close();
                const bool restored = DxIfaceStandardDwgCaptureTestAccess::rasterUnchanged(importer);
                const bool retried = restored && exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                const bool checked = retried && check(false);
                if (unchanged || wrote || retained != sentinel || !restored || !retried || !checked) {
                    std::cerr << "raster source edit=" << sourceEditIndex << " unchanged=" << unchanged
                              << " wrote=" << wrote << " sentinel=" << (retained == sentinel)
                              << " restored=" << restored << " retried=" << retried << " checked=" << checked << '\n';
                    return fail("immutable raster single-field refusal/corrected retry failed");
                }
                ++sourceEditIndex;
                ++immutableRefusals;
            }
            for (const bool binary : {false, true}) {
                const std::string sentinel = "LATE_RASTER_SOURCE_DESTINATION";
                { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
                exporter.lateSourceMutation = [&]() { imported.imageDefinitions.begin()->second.u += 1.0; };
                const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                exporter.lateSourceMutation = {};
                imported.imageDefinitions = originalDefinitions;
                std::ifstream prior(path, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)), {});
                prior.close();
                if (wrote || retained != sentinel
                    || !exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial))
                    return fail("late raster source mutation did not refuse publication and retry");
                ++immutableRefusals;
            }
            const std::vector<std::function<void()>> faults{
                [&]() { imported.imageDefinitionReactors.clear(); },
                [&]() { ++imported.imageDefinitionReactors.begin()->second.parentHandle; },
                [&]() { imported.imageDefinitionReactors.begin()->second.m_classVersion = 1; },
                [&]() { imported.imageDefinitionReactors.begin()->second.xDictHandle = 0xB630u; },
                [&]() { imported.imageDefinitionReactors.begin()->second.reactorHandles = {0xB631u}; },
                [&]() { imported.imageDefinitionReactors.begin()->second.appData.push_back({
                    {102, std::string("{UNSUPPORTED")}, {102, std::string("}")}}); },
                [&]() { if (!imported.imageDefinitionReactors.begin()->second.addExtData(
                    std::make_unique<DRW_Variant>(1000, std::string("SOURCE_REACTOR_XDATA"))))
                        throw std::runtime_error("could not build source-reactor XDATA fault"); },
                [&]() { imported.imageDefinitionReactors.begin()->second.setDwgCommonObjectState(0, 0, true); },
                [&]() { auto value = imported.imageDefinitionReactors.begin()->second;
                    imported.imageDefinitionReactors.clear();
                    imported.imageDefinitionReactors.emplace(dx_data::ImageDefinitionKey{99u, value.handle}, value); },
                [&]() { ++image->m_imageDefReactorHandle; },
                [&]() { imported.mBlock->ent.push_back(image); },
                [&]() { imported.imageDefinitionReactorCaptureFailed = true; },
                [&]() { imported.imageDefinitions.begin()->second.reactorHandles.push_back(0xDEADu); },
                [&]() { imported.imageDefinitions.begin()->second.reactorHandles.push_back(0u); },
                [&]() { imported.imageDefinitions.begin()->second.reactorHandles.push_back(0xB631u); },
            };
            for (const bool binary : {false, true}) for (const auto& fault : faults) {
                const std::string sentinel = "SOURCE_REACTOR_ATOMIC_DESTINATION";
                { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
                fault();
                const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                imported.imageDefinitionReactors = originalReactors;
                imported.mBlock->ent = originalEntities; *image = sourceImage;
                imported.imageDefinitions = originalDefinitions;
                imported.imageDefinitionReactorCaptureFailed = false;
                std::ifstream prior(path, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)), {});
                prior.close();
                if (wrote || retained != sentinel) return fail("bad source IMAGE reactor did not refuse atomically");
                if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                    || !check(false)) return fail("corrected source IMAGE reactor retry failed");
                ++reactorRefusals;
            }
        }
        for (const auto target : {DRW::AC1018, DRW::AC1032}) for (const bool binary : {false, true}) {
            if (version == DRW::AC1027) {
                const std::string sentinel = "AC1027_IMAGE_EXTENSION_DESTINATION";
                {
                    std::ofstream prior(path, std::ios::binary | std::ios::trunc);
                    if (!(prior << sentinel)) return fail("could not write AC1027 image-extension refusal sentinel");
                }
                std::ostringstream diagnostics;
                bool wrote = false;
                {
                    struct Redirect {
                        std::streambuf* old;
                        ~Redirect() { std::cerr.rdbuf(old); }
                    } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                    wrote = exporter.fileExport(path.string(), target, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                }
                std::ifstream prior(path, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)), {});
                if (wrote || retained != sentinel
                    || !DxIfaceStandardDwgCaptureTestAccess::unchanged(importer)
                    || diagnostics.str().find("AC1027 DWG source references are not fully qualified")
                        == std::string::npos)
                    return fail("unqualified AC1027 image-extension source did not refuse atomically");
                ++unqualifiedAc1027Refusals;
                continue;
            }
            const bool wrote = exporter.fileExport(path.string(), target, binary, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
            const bool checked = wrote && check(false);
            if (!wrote || !checked || imported.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u
                || !DxIfaceStandardDwgCaptureTestAccess::unchanged(importer)) {
                std::cerr << "IMAGEDEF native source=" << static_cast<int>(version)
                    << " target=" << static_cast<int>(target) << " binary=" << binary
                    << " wrote=" << wrote << " checked=" << checked
                    << " extension=" << imported.imageDefinitions.begin()->second.xDictHandle
                    << " graph=" << exporter.extensionGraphFailureDetail() << '\n';
                return fail("native IMAGEDEF extension closure was lost or promoted source completeness");
            }
            ++nativeCells;
        }
    }
    if (nativeCells != 20u || unqualifiedAc1027Refusals != 4u
        || unqualifiedAc1027Faults == 0u)
        return fail("native image-extension matrix skipped a projection or AC1027 refusal/fault");
    std::cout << "IMAGEDEF extension cells=" << cells << " refusal/retries=" << refusals
              << " exact-resource retries=" << resourceRefusals << " native cells=" << nativeCells
              << " readback reexports=" << reexports << " source-reactor refusal/retries=" << reactorRefusals
              << " immutable-source refusal/retries=" << immutableRefusals
              << " wire refusal/retries=" << wireRefusals
              << " permissive-role witnesses=" << permissiveRoleWitnesses
              << " AC1027 observed faults=" << unqualifiedAc1027Faults
              << " AC1027 refusals=" << unqualifiedAc1027Refusals << '\n';
    return true;
}

bool generatedImageDefinitionExtensions() {
    const auto path = std::filesystem::temp_directory_path() / ("libdxfrw-image-extension-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    if (std::filesystem::exists(path)) return fail("image extension scratch path exists");
    struct Cleanup { std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } cleanup{path};
    dx_data data;
    dx_iface author;
    author.cData = &data; author.currentBlock = data.mBlock;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xB600u;
    data.namedObjectDictionary.m_entries = {{"ACAD_IMAGE_DICT", 0xB601u}};
    DRW_Dictionary images;
    images.handle = 0xB601u; images.parentHandle = 0xB600u;
    images.m_entries = {{"SOURCE_IMAGE", 0xB610u}};
    data.dictionaries.push_back(images);
    DRW_Image image;
    image.handle = 0xB620u; image.ref = 0xB610u;
    image.sizeu = 16.0; image.sizev = 8.0;
    image.secPoint = DRW_Coord(1.0, 0.0, 0.0); image.vVector = DRW_Coord(0.0, 1.0, 0.0);
    author.addImage(&image);
    DRW_ImageDef definition;
    definition.handle = image.ref; definition.parentHandle = images.handle;
    definition.name = "image-extension.png"; definition.u = 16.0; definition.v = 8.0;
    definition.up = 0.25; definition.vp = 0.5; definition.loaded = 1; definition.resolution = 5;
    definition.xDictHandle = 0xB630u;
    definition.reactorHandles = {0xB631u};
    definition.appData.push_back({{102, std::string("{IMAGE_META")},
        {1, std::string("retained-definition")}, {102, std::string("}")}});
    author.linkImage(&definition);
    DRW_Dictionary extension;
    extension.handle = definition.xDictHandle; extension.parentHandle = definition.handle;
    extension.hardOwner = 1; extension.cloning = 2;
    extension.m_entries = {{"IMAGE_EXTENSION_VALUE", 0xB631u}};
    data.dictionaries.push_back(extension);
    DRW_XRecord record;
    record.handle = 0xB631u; record.parentHandle = extension.handle;
    record.m_values.emplace_back(1, std::string("IMAGE_EXTENSION_CHILD"));
    record.m_values.emplace_back(330, static_cast<std::int64_t>(definition.handle));
    record.m_dataEntries = record.m_values;
    data.xRecords.push_back(record);
    DRW_ImageDef unselected = definition;
    unselected.handle = 0xB640u; unselected.parentHandle = 0xDEADu;
    unselected.xDictHandle = 0xDEADu;
    author.linkImage(&unselected); // no IMAGE selects this retained definition
    class Exporter final : public dx_iface {
    public:
        bool lateFailure{false};
        std::function<void()> lateSourceMutation;
        void writeObjects() override {
            dx_iface::writeObjects();
            if (lateSourceMutation) lateSourceMutation();
            if (lateFailure) {
                DRW_XRecord invalid; invalid.handle = 0xB900u; invalid.m_cloning = 6;
                (void)dxfW->writeXRecord(&invalid);
            }
        }
    } exporter;
    unsigned cells = 0u, refusals = 0u, resourceRefusals = 0u, nativeCells = 0u, reexports = 0u, reactorRefusals = 0u;
    unsigned immutableRefusals = 0u;
    unsigned wireRefusals = 0u;
    unsigned permissiveRoleWitnesses = 0u;
    unsigned unqualifiedAc1027Faults = 0u, unqualifiedAc1027Refusals = 0u;
    const auto write = [&](DRW::Version version, bool binary) {
        return exporter.fileExport(path.string(), version, binary, &data, false, true);
    };
    const auto check = [&](bool customMetadata = true) {
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.imageDefinitions.size() != 1u || readback.xRecords.size() != 1u)
            return false;
        const auto& actual = readback.imageDefinitions.begin()->second;
        const auto dictionary = std::find_if(readback.dictionaries.begin(), readback.dictionaries.end(),
            [&](const auto& value) { return value.handle == actual.xDictHandle; });
        const auto& child = readback.xRecords.front();
        return actual.xDictHandle != 0u && dictionary != readback.dictionaries.end()
            && dictionary->parentHandle == actual.handle && dictionary->hardOwner == 1
            && dictionary->cloning == 2 && dictionary->m_entries.size() == 1u
            && dictionary->m_entries.front().m_name == "IMAGE_EXTENSION_VALUE"
            && dictionary->m_entries.front().m_handle == child.handle
            && child.parentHandle == dictionary->handle && child.m_dataEntries.size() == 2u
            && child.m_dataEntries.front().c_str()
            && std::string(child.m_dataEntries.front().c_str()) == "IMAGE_EXTENSION_CHILD"
            && child.m_dataEntries.back().i64_val() == actual.handle
            && actual.up == 0.25 && actual.vp == 0.5 && actual.loaded == 1 && actual.resolution == 5
            && actual.appData.size() == (customMetadata ? 3u : 2u) && actual.reactorHandles.size() == 2u
            && readback.images.size() == 1u && readback.imageDefinitionReactors.size() == 1u
            && std::count(actual.reactorHandles.begin(), actual.reactorHandles.end(), child.handle) == 1
            && std::count(actual.reactorHandles.begin(), actual.reactorHandles.end(),
                readback.images.front()->m_imageDefReactorHandle) == 1
            && data.imageDefinitions.begin()->second.xDictHandle == definition.xDictHandle
            && data.dictionaries.back().parentHandle == definition.handle;
    };
    for (const auto version : {DRW::AC1018, DRW::AC1032}) for (const bool binary : {false, true}) {
        if (!write(version, binary) || !check())
            return fail("IMAGEDEF extension dictionary/child/back-reference did not reach actual output graph");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || !exporter.fileExport(path.string(), version, binary, &readback, false, true)
            || !check()) return fail("IMAGEDEF extension was lost on readback reexport");
        ++reexports;
        ++cells;
    }
    const auto originalDictionaries = data.dictionaries;
    const auto originalDefinitions = data.imageDefinitions;
    const auto originalRecords = data.xRecords;
    const std::vector<std::function<void()>> edits{
        [&]() { data.dictionaries.pop_back(); },
        [&]() { data.dictionaries.back().parentHandle = images.handle; },
        [&]() { data.dictionaries.push_back(extension); },
        [&]() { data.imageDefinitions.begin()->second.xDictHandle = record.handle; },
        [&]() { data.imageDefinitions.begin()->second.xDictHandle = 0xDEADu; },
        [&]() { data.dictionaries.back().m_entries.front().m_handle = 0xDEADu; },
        [&]() { data.xRecords.front().m_values.back().addInt64(330, 0xDEADu);
                  data.xRecords.front().m_dataEntries = data.xRecords.front().m_values; },
        [&]() { data.imageDefinitions.begin()->second.parentHandle = 0xDEADu; },
        [&]() { ++data.importGeneration; },
        [&]() { ++data.imageDefinitions.begin()->second.handle; },
        [&]() { data.dictionaries.back().handle = definition.handle; },
        [&]() { data.dictionaries.back().m_entries.front().m_handle = definition.handle; },
        [&]() { exporter.lateFailure = true; },
    };
    for (const bool binary : {false, true}) for (const auto& edit : edits) {
        const std::string sentinel = "IMAGE_EXTENSION_ATOMIC_DESTINATION";
        { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
        edit();
        const bool wrote = write(DRW::AC1032, binary);
        std::ifstream previous(path, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(previous)), {});
        previous.close();
        if (wrote || retained != sentinel)
            return fail("invalid IMAGEDEF extension graph did not refuse atomically");
        data.dictionaries = originalDictionaries; data.imageDefinitions = originalDefinitions;
        data.xRecords = originalRecords;
        data.importGeneration = 0u;
        exporter.lateFailure = false;
        if (!write(DRW::AC1032, binary) || !check())
            return fail("corrected IMAGEDEF extension retry failed");
        ++refusals;
    }
    const auto observed = exporter.extensionGraphStats();
    dx_iface::ExtensionGraphLimits exact;
    exact.maxNodes = observed.visitedNodes; exact.maxEdges = observed.examinedEdges;
    exact.maxStagedHandles = observed.stagedHandles; exact.maxSourceRecords = observed.sourceRecords;
    exact.maxXRecordPayloadSlots = observed.inspectedXRecordPayloadSlots;
    using Limits = dx_iface::ExtensionGraphLimits;
    for (const auto member : {&Limits::maxNodes, &Limits::maxEdges, &Limits::maxStagedHandles,
            &Limits::maxSourceRecords, &Limits::maxXRecordPayloadSlots}) {
        if (exact.*member == 0u) return fail("IMAGEDEF extension recipe missed resource dimension");
        auto below = exact; --(below.*member);
        exporter.setExtensionGraphLimits(below);
        if (write(DRW::AC1032, false)) return fail("IMAGEDEF extension exceeded resource allowance");
        exporter.setExtensionGraphLimits(exact);
        if (!write(DRW::AC1032, false) || !check()) return fail("IMAGEDEF exact resource retry failed");
        ++resourceRefusals;
    }
    exporter.setExtensionGraphLimits({});
    return verifyGeneratedImageDefinitionNativeControls(
        path, exporter, check, cleanup, cells, refusals, resourceRefusals,
        nativeCells, reexports, reactorRefusals, immutableRefusals, wireRefusals,
        permissiveRoleWitnesses, unqualifiedAc1027Faults, unqualifiedAc1027Refusals);
}

bool generate(const std::string& path, bool binary) {
    if (!imageDefinitionCaptureControl())
        return false;
    if (!imageDefinitionOutputIdentityControl(path))
        return false;
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.currentBlock = data.mBlock;

    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    const auto addRootDictionary = [&data](const std::string& name,
                                           std::uint32_t handle) {
        DRW_Dictionary dictionary;
        dictionary.handle = handle;
        dictionary.name = name;
        dictionary.parentHandle = data.namedObjectDictionary.handle;
        dictionary.hardOwner = 1;
        data.dictionaries.push_back(dictionary);
        data.namedObjectDictionary.m_entries.push_back({name, handle});
    };
    addRootDictionary("BEFORE_IMAGE", 0xD710u);
    DRW_Dictionary sourceImageDictionary;
    sourceImageDictionary.handle = 0xD712u;
    sourceImageDictionary.name = "ACAD_IMAGE_DICT";
    sourceImageDictionary.parentHandle = data.namedObjectDictionary.handle;
    sourceImageDictionary.hardOwner = 1;
    sourceImageDictionary.m_entries.push_back({"IMAGE_A", 0xD700u});
    sourceImageDictionary.m_entries.push_back({"IMAGE_B", 0xD701u});
    data.dictionaries.push_back(sourceImageDictionary);
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_IMAGE_DICT", sourceImageDictionary.handle});
    addRootDictionary("AFTER_IMAGE", 0xD711u);

    DRW_Image image;
    image.ref = 0xD700u;
    image.basePoint = DRW_Coord(1.0, 2.0, 3.0);
    image.secPoint = DRW_Coord(5.0, 2.0, 3.0);
    image.vVector = DRW_Coord(0.0, 3.0, 0.0);
    image.sizeu = 640.0;
    image.sizev = 480.0;
    image.clip = 1;
    image.brightness = 60;
    image.contrast = 70;
    image.fade = 10;
    image.m_classVersion = 2;
    iface.addImage(&image);
    DRW_Image sharedImage(image);
    sharedImage.basePoint.x = 20.0;
    iface.addImage(&sharedImage);
    DRW_Image samePathDistinctDefinition(image);
    samePathDistinctDefinition.ref = 0xD701u;
    samePathDistinctDefinition.basePoint.x = 30.0;
    iface.addImage(&samePathDistinctDefinition);

    DRW_ImageDef definition;
    definition.handle = image.ref;
    definition.parentHandle = sourceImageDictionary.handle;
    definition.name = kImagePath;
    definition.imgVersion = 2;
    definition.u = 640.0;
    definition.v = 480.0;
    definition.up = 0.25;
    definition.vp = 0.5;
    definition.loaded = 1;
    definition.resolution = 2;
    DRW_AppId imageMetadataApp;
    imageMetadataApp.name = "IMAGE_META";
    data.appIds.push_back(imageMetadataApp);
    definition.appData.push_back({
        DRW_Variant(102, std::string("{IMAGEDEF_TEST")),
        DRW_Variant(1, std::string("retained appdata")),
        DRW_Variant(102, std::string("}"))});
    if (!definition.addExtData(std::make_unique<DRW_Variant>(
            1001, std::string("IMAGE_META")))
        || !definition.addExtData(std::make_unique<DRW_Variant>(
            1000, std::string("retained xdata"))))
        return fail("could not prepare IMAGEDEF metadata controls");
    iface.linkImage(&definition);
    DRW_ImageDef distinctDefinition;
    distinctDefinition.handle = samePathDistinctDefinition.ref;
    distinctDefinition.parentHandle = sourceImageDictionary.handle;
    distinctDefinition.name = kImagePath;
    distinctDefinition.imgVersion = 4;
    distinctDefinition.u = 1920.0;
    distinctDefinition.v = 1080.0;
    distinctDefinition.up = 0.75;
    distinctDefinition.vp = 1.25;
    distinctDefinition.loaded = 0;
    distinctDefinition.resolution = 5;
    iface.linkImage(&distinctDefinition);

    if (data.mBlock->ent.size() != 3)
        return fail("generated image entity count is not three");
    auto* stored = dynamic_cast<dx_ifaceImg*>(data.mBlock->ent.front());
    if (stored == nullptr || stored->path != kImagePath)
        return fail("image-definition callback did not update stored entity");
    if (!iface.fileExport(path, DRW::AC1027, binary, &data, false)) {
        std::cerr << "generated IMAGE path capture state: typedEntity="
                  << data.typedEntityCaptureFailed
                  << " typedBytes=" << data.typedEntityRetainedBytes
                  << " imageDefinitions=" << data.imageDefinitions.size()
                  << " imageDefinitionFailed=" << data.imageDefinitionCaptureFailed
                  << " layerCount=" << data.layers.size()
                  << " graph=" << iface.extensionGraphFailureName()
                  << " detail=" << iface.extensionGraphFailureDetail() << '\n';
        return fail("could not export generated image-path DXF control");
    }

    const auto imageRoot = std::find_if(
        data.namedObjectDictionary.m_entries.begin(),
        data.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_IMAGE_DICT";
        });
    if (imageRoot == data.namedObjectDictionary.m_entries.end())
        return fail("generated image graph has no ACAD_IMAGE_DICT source edge");
    const std::uint32_t imageDictionaryHandle = imageRoot->m_handle;
    std::ifstream validOutput(path, std::ios::binary);
    const std::string validBytes{
        std::istreambuf_iterator<char>(validOutput),
        std::istreambuf_iterator<char>()};
    if (validBytes.empty())
        return fail("generated image graph output is unexpectedly empty");
    const auto outputMatches = [&path, &validBytes]() {
        std::ifstream output(path, std::ios::binary);
        const std::string bytes{
            std::istreambuf_iterator<char>(output),
            std::istreambuf_iterator<char>()};
        return bytes == validBytes;
    };

    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_IMAGE_DICT", imageDictionaryHandle});
    const bool duplicateImageRootRejected = !iface.fileExport(
            path, DRW::AC1027, binary, &data, false)
        && outputMatches();
    data.namedObjectDictionary.m_entries.pop_back();
    if (!duplicateImageRootRejected)
        return fail("duplicate ACAD_IMAGE_DICT source edge was not refused atomically");

    data.namedObjectDictionary.m_entries.push_back(
        {"GENERATED_IMAGE_DICT_ALIAS", imageDictionaryHandle});
    const bool aliasedImageRootRejected = !iface.fileExport(
            path, DRW::AC1027, binary, &data, false)
        && outputMatches();
    data.namedObjectDictionary.m_entries.pop_back();
    if (!aliasedImageRootRejected)
        return fail("aliased ACAD_IMAGE_DICT source edge was not refused atomically");

    if (!iface.fileExport(path, DRW::AC1027, binary, &data, false)
        || !outputMatches())
        return fail("corrected ACAD_IMAGE_DICT source graph did not retry identically");
    return true;
}

bool verify(const std::string& path, bool binary) {
    dx_data data;
    dx_iface iface;
    if (!iface.fileImport(path, &data, false))
        return fail("could not read image-path DXF control");
    if (data.mBlock->ent.size() != 3)
        return fail("read-back image entity count is not three");
    std::vector<const dx_ifaceImg*> images;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        const auto* image = dynamic_cast<const dx_ifaceImg*>(entity);
        if (image == nullptr || image->path != kImagePath)
            return fail("read-back image path or adapter subtype changed");
        images.push_back(image);
    }
    if (images[0]->ref == 0 || images[0]->ref != images[1]->ref
        || images[2]->ref == 0 || images[2]->ref == images[0]->ref
        || images[0]->m_imageDefReactorHandle == 0
        || images[1]->m_imageDefReactorHandle == 0
        || images[2]->m_imageDefReactorHandle == 0
        || images[0]->m_imageDefReactorHandle
               == images[1]->m_imageDefReactorHandle)
        return fail("shared and distinct IMAGEDEF/IMAGEDEF_REACTOR identities collapsed");
    const DRW_ImageDef* shared = data.findImageDefinition(
        data.importGeneration, images[0]->ref);
    const DRW_ImageDef* distinct = data.findImageDefinition(
        data.importGeneration, images[2]->ref);
    if (data.imageDefinitions.size() != 2u || shared == nullptr
        || distinct == nullptr || shared == distinct
        || shared->name != distinct->name
        || shared->imgVersion != 2 || shared->u != 640.0
        || shared->v != 480.0 || shared->up != 0.25
        || shared->vp != 0.5 || shared->loaded != 1
        || shared->resolution != 2 || shared->parentHandle == 0
        || shared->reactorHandles.size() != 2u
        || shared->appData.empty() || shared->extData.size() != 2u
        || shared->extData[0]->code() != 1001
        || shared->extData[0]->c_str() == nullptr
        || std::string(shared->extData[0]->c_str()) != "IMAGE_META"
        || shared->extData[1]->code() != 1000
        || shared->extData[1]->c_str() == nullptr
        || std::string(shared->extData[1]->c_str()) != "retained xdata"
        || distinct->imgVersion != 4 || distinct->u != 1920.0
        || distinct->v != 1080.0 || distinct->up != 0.75
        || distinct->vp != 1.25 || distinct->loaded != 0
        || distinct->resolution != 5 || distinct->parentHandle == 0
        || distinct->reactorHandles.size() != 1u)
        return fail("IMAGEDEF payload, dictionary owner, or reactor cardinality changed");

    if (binary) {
        std::vector<std::pair<std::string, std::string>> objectRecordOrder;
        if (!readDxfObjectsRecordOrder(path, true, objectRecordOrder)
            || objectRecordOrder.empty())
            return fail("could not inspect Binary DXF OBJECTS record order");
        const std::string nodHandle = std::to_string(
            data.namedObjectDictionary.handle);
        if (objectRecordOrder.front()
            != std::make_pair(std::string("DICTIONARY"), nodHandle))
            return fail("Binary DXF OBJECTS must begin with the actual NOD");

        std::vector<const DRW_Dictionary::Entry*> imageRootEntries;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (entry.m_name == "ACAD_IMAGE_DICT")
                imageRootEntries.push_back(&entry);
        }
        if (imageRootEntries.size() != 1u
            || imageRootEntries.front()->m_handle == 0
            || imageRootEntries.front()->m_handle == DRW::NoHandle)
            return fail("Binary DXF NOD must own one resolvable ACAD_IMAGE_DICT entry");
        const std::uint32_t imageDictionaryHandle =
            imageRootEntries.front()->m_handle;
        std::vector<const DRW_Dictionary*> imageDictionaries;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == imageDictionaryHandle)
                imageDictionaries.push_back(&dictionary);
        }
        if (imageDictionaries.size() != 1u
            || imageDictionaries.front()->parentHandle
                != data.namedObjectDictionary.handle)
            return fail("Binary DXF ACAD_IMAGE_DICT must resolve to one NOD-owned dictionary");

        const DRW_Dictionary& imageDictionary = *imageDictionaries.front();
        const std::string sharedHandle = std::to_string(shared->handle);
        const std::string distinctHandle = std::to_string(distinct->handle);
        std::set<std::string> imageKeys;
        std::set<std::uint32_t> imageDefinitionTargets;
        for (const DRW_Dictionary::Entry& entry : imageDictionary.m_entries) {
            if (entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::HardOwner)
                return fail("Binary DXF source image dictionary lost its hard-owner entry role");
            imageKeys.insert(entry.m_name);
            imageDefinitionTargets.insert(entry.m_handle);
        }
        if (imageDictionary.m_entries.size() != 2u
            || imageDictionary.hardOwner != 1 || imageDictionary.cloning != 0
            || imageDictionary.m_entries[0].m_name != "IMAGE_A" || imageDictionary.m_entries[1].m_name != "IMAGE_B"
            || imageKeys.size() != 2u || imageKeys.count("") != 0u
            || imageDefinitionTargets.size() != 2u
            || imageDefinitionTargets.count(shared->handle) != 1u
            || imageDefinitionTargets.count(distinct->handle) != 1u
            || shared->parentHandle != imageDictionaryHandle
            || distinct->parentHandle != imageDictionaryHandle)
            return fail("Binary DXF IMAGEDEF dictionary targets and owners must match the read-back definitions");

        std::size_t imageDictionaryPosition = objectRecordOrder.size();
        std::size_t imageDictionaryMatches = 0;
        std::size_t sharedDefinitionPosition = objectRecordOrder.size();
        std::size_t sharedDefinitionMatches = 0;
        std::size_t distinctDefinitionPosition = objectRecordOrder.size();
        std::size_t distinctDefinitionMatches = 0;
        for (std::size_t index = 0; index < objectRecordOrder.size(); ++index) {
            const auto& record = objectRecordOrder[index];
            if (record.first == "DICTIONARY"
                && record.second == std::to_string(imageDictionaryHandle)) {
                imageDictionaryPosition = index;
                ++imageDictionaryMatches;
            } else if (record.first == "IMAGEDEF"
                       && record.second == sharedHandle) {
                sharedDefinitionPosition = index;
                ++sharedDefinitionMatches;
            } else if (record.first == "IMAGEDEF"
                       && record.second == distinctHandle) {
                distinctDefinitionPosition = index;
                ++distinctDefinitionMatches;
            }
        }
        if (imageDictionaryMatches != 1u
            || sharedDefinitionMatches != 1u
            || distinctDefinitionMatches != 1u
            || imageDictionaryPosition == 0u
            || sharedDefinitionPosition <= imageDictionaryPosition
            || distinctDefinitionPosition <= imageDictionaryPosition)
            return fail("Binary DXF must emit ACAD_IMAGE_DICT before both owned IMAGEDEF records");
        return true;
    }

    std::vector<ImageGraphRecord> wireRecords;
    if (!readAsciiRecords(path, wireRecords))
        return fail("could not inspect generated IMAGE relationship tags");
    std::vector<const ImageGraphRecord*> imageRecords;
    std::vector<const ImageGraphRecord*> definitionRecords;
    std::vector<const ImageGraphRecord*> reactorRecords;
    std::vector<const ImageGraphRecord*> dictionaries;
    for (const ImageGraphRecord& record : wireRecords) {
        if (record.kind == "IMAGE") imageRecords.push_back(&record);
        else if (record.kind == "IMAGEDEF") definitionRecords.push_back(&record);
        else if (record.kind == "IMAGEDEF_REACTOR") reactorRecords.push_back(&record);
        else if (record.kind == "DICTIONARY") dictionaries.push_back(&record);
    }
    if (imageRecords.size() != 3u || definitionRecords.size() != 2u
        || reactorRecords.size() != 3u)
        return fail("IMAGE graph record cardinality changed on wire");
    std::set<std::string> definitionHandles;
    for (const ImageGraphRecord* record : definitionRecords)
        definitionHandles.insert(imageGroupValue(*record, 5));
    std::vector<std::string> imageDictionaryKeys;
    std::string imageDictionaryHandle;
    for (const ImageGraphRecord* dictionary : dictionaries) {
        std::vector<std::string> keys;
        std::vector<std::string> targets;
        for (const auto& group : dictionary->groups) {
            if (group.first == 3) keys.push_back(group.second);
            if (group.first == 350 || group.first == 360) targets.push_back(group.second);
        }
        if (targets.size() == definitionHandles.size()
            && std::all_of(targets.begin(), targets.end(),
                [&definitionHandles](const std::string& handle) {
                    return definitionHandles.count(handle) != 0;
                })) {
            imageDictionaryKeys = std::move(keys);
            imageDictionaryHandle = imageGroupValue(*dictionary, 5);
            const auto exactInteger = [dictionary](int code, int expected) {
                std::istringstream input(imageGroupValue(*dictionary, code));
                int value = 0;
                if (!(input >> value) || value != expected) return false;
                input >> std::ws;
                return input.eof();
            };
            if (!exactInteger(280, 1) || !exactInteger(281, 0)
                || std::any_of(dictionary->groups.begin(), dictionary->groups.end(), [](const auto& group) {
                    return group.first == 350;
                })) return fail("ASCII DXF source image dictionary lost its hard-owner flags/entry roles");
            break;
        }
    }
    const auto rootDictionary = std::find_if(
        dictionaries.begin(), dictionaries.end(),
        [&imageDictionaryHandle](const ImageGraphRecord* dictionary) {
            if (imageGroupValue(*dictionary, 5) != "C")
                return false;
            for (std::size_t i = 0; i + 1 < dictionary->groups.size(); ++i) {
                if (dictionary->groups[i].first == 3
                    && dictionary->groups[i].second == "ACAD_IMAGE_DICT"
                    && dictionary->groups[i + 1].first == 350
                    && dictionary->groups[i + 1].second
                           == imageDictionaryHandle)
                    return true;
            }
            return false;
        });
    const auto definitionDictionaryOwnersMatch =
        !imageDictionaryHandle.empty()
        && std::all_of(definitionRecords.begin(), definitionRecords.end(),
            [&imageDictionaryHandle](const ImageGraphRecord* definition) {
                return imageGroupValue(*definition, 330)
                    == imageDictionaryHandle;
            });
    std::set<std::string> imageReactors;
    std::map<std::string, std::set<std::string>> reactorsByDefinition;
    bool linksAreClosed = true;
    for (const ImageGraphRecord* image : imageRecords) {
        const std::string definition = imageGroupValue(*image, 340);
        const std::string reactor = imageGroupValue(*image, 360);
        if (definitionHandles.count(definition) != 1
            || reactor.empty() || !imageReactors.insert(reactor).second) {
            linksAreClosed = false;
            break;
        }
        reactorsByDefinition[definition].insert(reactor);
        std::vector<std::pair<int, std::string>> clipBoundary;
        int clipVertexCount = -1;
        std::istringstream clipCountStream(imageGroupValue(*image, 91));
        clipCountStream >> clipVertexCount;
        for (const auto& group : image->groups) {
            if (group.first == 14 || group.first == 24)
                clipBoundary.push_back(group);
        }
        if (clipVertexCount != 2
            || clipBoundary != std::vector<std::pair<int, std::string>>{
                {14, "-0.5"}, {24, "-0.5"},
                {14, "639.5"}, {24, "479.5"}})
            linksAreClosed = false;
        const std::string imageHandle = imageGroupValue(*image, 5);
        const auto object = std::find_if(
            reactorRecords.begin(), reactorRecords.end(),
            [&reactor](const ImageGraphRecord* candidate) {
                return imageGroupValue(*candidate, 5) == reactor;
            });
        if (object == reactorRecords.end()
            || imageGroupValue(**object, 330) != imageHandle)
            linksAreClosed = false;
    }
    for (const ImageGraphRecord* definition : definitionRecords) {
        std::set<std::string> linkedReactors;
        bool inReactors = false;
        for (const auto& group : definition->groups) {
            if (group.first == 102) {
                inReactors = group.second == "{ACAD_REACTORS";
                continue;
            }
            if (inReactors && group.first == 330)
                linkedReactors.insert(group.second);
        }
        if (linkedReactors != reactorsByDefinition[
                imageGroupValue(*definition, 5)])
            linksAreClosed = false;
    }
    if (!linksAreClosed || imageReactors.size() != 3u
        || imageDictionaryKeys.size() != 2u
        || imageDictionaryKeys != std::vector<std::string>{"IMAGE_A", "IMAGE_B"}
        || rootDictionary == dictionaries.end()
        || !definitionDictionaryOwnersMatch
        || std::set<std::string>(imageDictionaryKeys.begin(),
                                 imageDictionaryKeys.end()).size() != 2u)
        return fail("IMAGE 340/360, reactor owner, or sibling dictionary key graph is not closed");

    std::vector<const ImageGraphRecord*> objectRecords;
    for (const ImageGraphRecord& record : wireRecords) {
        if (record.section == "OBJECTS" && record.kind != "ENDSEC")
            objectRecords.push_back(&record);
    }
    std::size_t nodMatches = 0;
    std::size_t imageDictionaryMatches = 0;
    std::size_t imageDefinitionCount = 0;
    std::size_t nodIndex = objectRecords.size();
    std::size_t imageDictionaryIndex = objectRecords.size();
    bool outputImageDictionaryOwnerIsNod = false;
    for (std::size_t index = 0; index < objectRecords.size(); ++index) {
        const ImageGraphRecord& record = *objectRecords[index];
        const std::string handle = imageGroupValue(record, 5);
        if (record.kind == "DICTIONARY" && handle == "C") {
            ++nodMatches;
            nodIndex = index;
        }
        if (record.kind == "DICTIONARY"
            && handle == imageDictionaryHandle) {
            ++imageDictionaryMatches;
            imageDictionaryIndex = index;
            outputImageDictionaryOwnerIsNod =
                imageGroupValue(record, 330) == "C";
        }
        if (record.kind == "IMAGEDEF") {
            const std::string definition = imageGroupValue(record, 5);
            if (definitionHandles.count(definition) != 0)
                ++imageDefinitionCount;
        }
    }
    if (objectRecords.empty() || objectRecords.front()->kind != "DICTIONARY"
        || imageGroupValue(*objectRecords.front(), 5) != "C"
        || nodMatches != 1u || nodIndex != 0u
        || imageDictionaryMatches != 1u
        || !outputImageDictionaryOwnerIsNod
        || imageDictionaryIndex <= nodIndex
        || imageDefinitionCount != definitionHandles.size())
        return fail("IMAGE OBJECTS order must emit the NOD first, the ACAD_IMAGE_DICT owner next, and all IMAGEDEF children afterward");
    for (std::size_t index = 0; index < objectRecords.size(); ++index) {
        const ImageGraphRecord& record = *objectRecords[index];
        if (record.kind != "IMAGEDEF"
            || definitionHandles.count(imageGroupValue(record, 5)) == 0)
            continue;
        if (index <= imageDictionaryIndex
            || imageGroupValue(record, 330) != imageDictionaryHandle)
            return fail("IMAGEDEF child must follow and name its ACAD_IMAGE_DICT owner");
    }

    const std::vector<std::string> expectedSiblingOrder = {
        "BEFORE_IMAGE", "AFTER_IMAGE"};
    std::vector<std::string> semanticSiblingOrder;
    std::map<std::string, std::uint32_t> semanticSiblingHandles;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (entry.m_name == "BEFORE_IMAGE" || entry.m_name == "AFTER_IMAGE") {
            semanticSiblingOrder.push_back(entry.m_name);
            semanticSiblingHandles.emplace(entry.m_name, entry.m_handle);
        }
    }
    if (semanticSiblingOrder != expectedSiblingOrder
        || semanticSiblingHandles.size() != expectedSiblingOrder.size())
        return fail("parsed NOD did not retain both IMAGEDEF sibling entries in source order");
    for (const std::string& name : expectedSiblingOrder) {
        const std::uint32_t handle = semanticSiblingHandles.at(name);
        const std::size_t matches = static_cast<std::size_t>(std::count_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [handle, &data](const DRW_Dictionary& dictionary) {
                return dictionary.handle == handle
                    && dictionary.parentHandle
                        == data.namedObjectDictionary.handle;
            }));
        if (handle == 0 || handle == DRW::NoHandle || matches != 1u)
            return fail("parsed IMAGEDEF sibling entry does not resolve to one NOD-owned dictionary");
    }

    if (rootDictionary == dictionaries.end())
        return fail("wire NOD dictionary was not found");
    std::vector<std::string> wireSiblingOrder;
    std::map<std::string, std::string> wireSiblingHandles;
    for (std::size_t i = 0; i + 1 < (*rootDictionary)->groups.size(); ++i) {
        const auto& name = (*rootDictionary)->groups[i];
        const auto& target = (*rootDictionary)->groups[i + 1];
        if (name.first != 3 || target.first != 350)
            continue;
        if (name.second == "BEFORE_IMAGE" || name.second == "AFTER_IMAGE") {
            wireSiblingOrder.push_back(name.second);
            wireSiblingHandles.emplace(name.second, target.second);
        }
        ++i;
    }
    if (wireSiblingOrder != expectedSiblingOrder
        || wireSiblingHandles.size() != expectedSiblingOrder.size())
        return fail("wire NOD did not retain both IMAGEDEF sibling entries in source order");
    for (const std::string& name : expectedSiblingOrder) {
        const std::string& handle = wireSiblingHandles.at(name);
        const auto target = std::find_if(
            dictionaries.begin(), dictionaries.end(), [&handle](
                const ImageGraphRecord* dictionary) {
                return imageGroupValue(*dictionary, 5) == handle;
            });
        if (handle.empty() || target == dictionaries.end()
            || imageGroupValue(**target, 330) != "C")
            return fail("wire IMAGEDEF sibling entry does not resolve to one root-owned dictionary");
    }
    return true;
}

bool generate3DLine(const std::string& path, bool binary) {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.currentBlock = data.mBlock;

    DRW_3DLine line;
    line.basePoint = DRW_Coord(1.25, -2.5, 3.75);
    line.secPoint = DRW_Coord(-4.5, 5.25, -6.75);
    line.extPoint = DRW_Coord(0.0, 1.0, 0.0);
    line.thickness = 2.5;
    iface.add3DLine(line);

    if (data.mBlock->ent.size() != 1
        || dynamic_cast<DRW_3DLine*>(data.mBlock->ent.front()) == nullptr)
        return fail("generated 3DLINE lost its adapter subtype");
    if (!iface.fileExport(path, DRW::AC1027, binary, &data, false))
        return fail("could not export generated 3DLINE control");
    return true;
}
}
