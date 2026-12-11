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
bool mLeaderStyleWriterClosureFocused(
        const std::filesystem::path& parentDirectory) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const auto directory = parentDirectory
        / ("mleaderstyle-focused-" + std::to_string(nonce));
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error)
        return fail("could not create focused MLEADERSTYLE test directory");
    bool passed = mleaderStylePackedColorProjection(directory, false)
        && mleaderStylePackedColorProjection(directory, true);
    if (passed)
        passed = rootMLeaderStyleWriterClosure(directory, false)
            && rootMLeaderStyleWriterClosure(directory, true);
    if (passed)
        passed = mleaderStyleDoubleCompositionTransaction(directory);
    if (passed)
        passed = mleaderStyleLeaderLineTypeHandleTransaction(directory);
    if (passed)
        passed = mleaderStyleTextStyleHandleTransaction(directory);
    if (passed)
        passed = mleaderStyleBlockRecordHandleTransaction(directory, 341);
    if (passed)
        passed = mleaderStyleBlockRecordHandleTransaction(directory, 343);
    std::filesystem::remove_all(directory, error);
    if (error)
        return fail("could not remove focused MLEADERSTYLE scratch files");
    return passed;
}

bool visualStyleGraphRejectsDanglingReference(
    const std::filesystem::path& directory, bool binary) {
    const auto path = directory / (binary ? "visual-style-reject-bin.dxf"
                                          : "visual-style-reject-ascii.dxf");
    dx_data data;
    populateVisualStyleGraph(data);
    data.views.front().m_visualStyleHandle = 0x999u;
    { std::ofstream original(path, std::ios::binary); original << "sentinel\n"; }
    const std::string before = "sentinel\n";
    dx_iface iface;
    if (iface.fileExport(path.string(), DRW::AC1027, binary, &data, false,
                         true))
        return fail("dangling VIEW VisualStyle reference was accepted");
    std::ifstream input(path, std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(input)),
                             std::istreambuf_iterator<char>());
    if (actual != before)
        return fail("dangling VisualStyle rejection replaced destination");
    return visualStyleGraphRoundTrip(directory, binary, true);
}

bool visualStyleGraphRejectsWrongOwner(const std::filesystem::path& directory,
                                       bool binary) {
    const auto path = directory / (binary ? "visual-style-owner-bin.dxf"
                                          : "visual-style-owner-ascii.dxf");
    dx_data data;
    populateVisualStyleGraph(data);
    data.visualStyles.front().parentHandle = 0x701u;
    data.rawVisualStyleObjects.front().parentHandle = 0x701u;
    { std::ofstream original(path, std::ios::binary); original << "sentinel\n"; }
    dx_iface iface;
    if (iface.fileExport(path.string(), DRW::AC1027, binary, &data, false,
                         true))
        return fail("wrong-owner VisualStyle carrier was accepted");
    if (iface.extensionGraphFailureDetail()
        != "raw VISUALSTYLE carrier identity/owner mismatch at handle 28")
        return fail("VisualStyle graph rejection did not identify its owner mismatch");
    std::ifstream input(path, std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(input)),
                             std::istreambuf_iterator<char>());
    if (actual != "sentinel\n")
        return fail("wrong-owner VisualStyle rejection replaced destination");
    return true;
}

bool visualStyleGraphRejectsTopologyMismatch(
    const std::filesystem::path& directory, bool binary,
    const std::string& mismatch) {
    const auto path = directory / ("visual-style-topology-" + mismatch
        + (binary ? "-bin.dxf" : "-ascii.dxf"));
    dx_data data;
    populateVisualStyleGraph(data);
    if (mismatch == "wrong-type") {
        data.views.front().m_visualStyleHandle = 0x700u; // DICTIONARY, not style.
    } else if (mismatch == "cross-root") {
        data.dictionaries.front().parentHandle = 0x701u;
    } else {
        return fail("unknown VisualStyle topology mismatch case");
    }

    const std::string before = "sentinel\n";
    { std::ofstream original(path, std::ios::binary); original << before; }
    dx_iface iface;
    if (iface.fileExport(path.string(), DRW::AC1027, binary, &data, false,
                         true))
        return fail("inconsistent VisualStyle topology was accepted: "
            + mismatch);
    std::ifstream input(path, std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(input)),
                             std::istreambuf_iterator<char>());
    if (actual != before)
        return fail("VisualStyle topology rejection replaced destination: "
            + mismatch);
    return true;
}

bool visualStyleGraphRejectsRawIdentityMismatch(
    const std::filesystem::path& directory, bool binary,
    const std::string& mismatch) {
    const auto path = directory / ("visual-style-identity-" + mismatch
        + (binary ? "-bin.dxf" : "-ascii.dxf"));
    dx_data data;
    populateVisualStyleGraph(data);
    DRW_RawDxfObject& raw = data.rawVisualStyleObjects.front();
    if (mismatch == "self") {
        raw.groups.front() = DRW_Variant(5, std::string("1D"));
    } else if (mismatch == "owner") {
        raw.groups[1] = DRW_Variant(330, std::string("701"));
    } else if (mismatch == "duplicate") {
        raw.groups.insert(raw.groups.begin() + 1,
                          DRW_Variant(5, std::string("1C")));
    } else if (mismatch == "source-spelling") {
        if (binary)
            return fail("ASCII source-spelling mismatch test selected binary DXF");
        raw.hasRawValues = true;
        for (const DRW_Variant& group : raw.groups) {
            switch (group.type()) {
            case DRW_Variant::STRING:
                raw.rawValues.emplace_back(group.c_str());
                break;
            case DRW_Variant::INTEGER:
                raw.rawValues.emplace_back(std::to_string(group.i_val()));
                break;
            case DRW_Variant::INTEGER64:
                raw.rawValues.emplace_back(std::to_string(group.i64_val()));
                break;
            case DRW_Variant::DOUBLE:
                raw.rawValues.emplace_back(std::to_string(group.d_val()));
                break;
            default:
                return fail("could not synthesize VisualStyle raw source spellings");
            }
        }
        raw.rawValues.front() = "1D";
    } else {
        return fail("unknown VisualStyle identity mismatch case");
    }

    const std::string before = "sentinel\n";
    { std::ofstream original(path, std::ios::binary); original << before; }
    dx_iface iface;
    if (iface.fileExport(path.string(), DRW::AC1027, binary, &data, false,
                         true))
        return fail("inconsistent raw VisualStyle identity was accepted: "
            + mismatch);
    std::ifstream input(path, std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(input)),
                             std::istreambuf_iterator<char>());
    if (actual != before)
        return fail("raw VisualStyle identity rejection replaced destination: "
            + mismatch);
    return true;
}

template <typename Expect>
void verifyExtensionInventoryLimits(
    const std::filesystem::path& directory, const Expect& expect) {
    using Failure = dx_iface::ExtensionGraphFailure;
    for (const std::size_t limit : {2u, 3u, 4u}) {
        dx_data data;
        populateExtensionChain(data, 2u);
        dx_iface interface_;
        interface_.setExtensionGraphLimits({100u, 100u, 100u, limit});
        const bool accepted = interface_.fileExport((directory / "inventory.dxf").string(),
                                                   DRW::AC1021, false, &data, false);
        expect(accepted == (limit >= 3u)
                   && interface_.extensionGraphStats().sourceRecords == std::min(limit, std::size_t{3u})
                   && interface_.extensionGraphFailure() == (accepted ? Failure::None : Failure::SourceRecordLimit),
               "source inventory has its own small deterministic record limit");
    }
    {
        dx_data data;
        populateExtensionChain(data, 2u);
        data.dictionaries.emplace_back(); // Unreachable/null slots still cost inventory work.
        dx_iface interface_;
        interface_.setExtensionGraphLimits({100u, 100u, 100u, 3u});
        expect(!interface_.fileExport((directory / "unreachable.dxf").string(),
                                      DRW::AC1021, false, &data, false)
                   && interface_.extensionGraphFailure() == Failure::SourceRecordLimit
                   && interface_.extensionGraphStats().sourceRecords == 3u
                   && interface_.extensionGraphStats().visitedNodes == 0u,
               "unreachable/null inventory records cannot bypass the indexing budget");
    }
    {
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        DRW_MLineStyle style;
        style.handle = 0x103u;
        style.parentHandle = 0x203u;
        data.mLineStyles.push_back(style);
        DRW_RawDxfObject rawStyle;
        rawStyle.name = "mLiNeStYle";
        rawStyle.handle = style.handle;
        rawStyle.parentHandle = style.parentHandle;
        rawStyle.groups = {
            DRW_Variant(5, std::string("103")),
            DRW_Variant(330, std::string("203"))};
        data.rawNamedResourceObjects.push_back(rawStyle);

        dx_iface interface_;
        auto limits = dx_iface::ExtensionGraphLimits{100u, 100u, 100u};
        limits.maxSourceRecords = 1u;
        interface_.setExtensionGraphLimits(limits);
        expect(!DxIfaceExtensionGraphTestAccess::prepare(interface_, data)
                   && interface_.extensionGraphFailure()
                       == Failure::SourceRecordLimit
                   && interface_.extensionGraphStats().sourceRecords == 1u,
               "raw named-resource carrier consumes its own source-record budget unit");
        limits.maxSourceRecords = 2u;
        interface_.setExtensionGraphLimits(limits);
        expect(DxIfaceExtensionGraphTestAccess::prepare(interface_, data)
                   && interface_.extensionGraphFailure() == Failure::None
                   && interface_.extensionGraphStats().sourceRecords == 2u,
               "raw named-resource inventory can be corrected and retried without double charging");
    }
    {
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xCu;
        data.namedObjectDictionary.m_entries = {
            {"FIRST_ROOT", 0x301u}, {"SECOND_ROOT", 0x302u}};
        for (const std::uint32_t handle : {0x301u, 0x302u}) {
            DRW_Dictionary dictionary;
            dictionary.handle = handle;
            dictionary.parentHandle = data.namedObjectDictionary.handle;
            data.dictionaries.push_back(dictionary);
        }
        dx_iface interface_;
        auto limits = dx_iface::ExtensionGraphLimits{100u, 1u, 100u};
        interface_.setExtensionGraphLimits(limits);
        expect(!DxIfaceExtensionGraphTestAccess::prepare(
                       interface_, data, true)
                   && interface_.extensionGraphFailure() == Failure::EdgeLimit
                   && interface_.extensionGraphStats().examinedEdges == 0u
                   && interface_.extensionGraphStats().visitedNodes == 0u,
               "NOD root-entry inspection is refused before scanning beyond the remaining edge budget");
    }
    {
        dx_data empty;
        dx_iface interface_;
        interface_.setExtensionGraphLimits({0u, 0u, 0u});
        expect(interface_.fileExport((directory / "empty.dxf").string(),
                                     DRW::AC1021, false, &empty, false)
                   && interface_.extensionGraphStats().visitedNodes == 0u
                   && interface_.extensionGraphStats().examinedEdges == 0u
                   && interface_.extensionGraphStats().stagedHandles == 0u
                   && interface_.extensionGraphStats()
                          .inspectedXRecordPayloadSlots == 0u,
               "zero graph budgets admit an empty extension graph");
    }
}

template <typename Expect>
void verifyExtensionVisualStyleLimits(
    const std::filesystem::path& directory, bool binary, const Expect& expect) {
        expect(visualStyleGraphRoundTrip(directory, binary, true),
               "closed VisualStyle graph remaps and reopens in both DXF encodings");
        expect(visualStyleGraphRoundTrip(directory, binary, false),
               "tolerant export still closes retained VisualStyle roots");
        expect(visualStyleGraphRejectsDanglingReference(directory, binary),
               "dangling VisualStyle rejection preserves output and permits retry");
        expect(visualStyleGraphRejectsWrongOwner(directory, binary),
               "wrong-owner VisualStyle rejection preserves output");
        for (const std::string mismatch : {"wrong-type", "cross-root"}) {
            expect(visualStyleGraphRejectsTopologyMismatch(
                       directory, binary, mismatch),
                   "VisualStyle " + mismatch
                       + " edge mismatch is rejected before publication");
        }
        for (const std::string mismatch : {"self", "owner", "duplicate"}) {
            expect(visualStyleGraphRejectsRawIdentityMismatch(
                       directory, binary, mismatch),
                   "raw VisualStyle " + mismatch
                       + " identity mismatch is rejected before publication");
        }
        if (!binary) {
            expect(visualStyleGraphRejectsRawIdentityMismatch(
                       directory, false, "source-spelling"),
                   "conflicting ASCII raw self-handle spelling is rejected");
        }
}

bool extensionGraphLimits() {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-extension-limits-" + std::to_string(nonce));
    if (!std::filesystem::create_directory(directory))
        return fail("could not create isolated extension-limit directory");
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }
    } cleanup{directory};
    bool passed = true;
    const auto expect = [&passed](bool condition, const std::string& message) {
        if (!condition) {
            fail(message);
            passed = false;
        }
    };
    const auto contents = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    using Failure = dx_iface::ExtensionGraphFailure;
    verifyExtensionInventoryLimits(directory, expect);
    for (const bool binary : {false, true}) {
        verifyExtensionVisualStyleLimits(directory, binary, expect);
        for (const bool wide : {false, true}) {
            for (const int resource : {0, 1, 2}) {
                for (std::size_t count : {2u, 3u, 4u}) {
                    dx_data data;
                    populateExtensionChain(data, count, wide);
                    dx_iface interface_;
                    dx_iface::ExtensionGraphLimits limits{100u, 100u, 100u};
                    if (resource == 0)
                        limits.maxNodes = 3u;
                    else if (resource == 1)
                        limits.maxEdges = 6u;
                    else
                        limits.maxStagedHandles = 3u;
                    interface_.setExtensionGraphLimits(limits);
                    const auto path = directory / "boundary.dxf";
                    { std::ofstream original(path); original << "original destination\n"; }
                    const bool accepted = interface_.fileExport(
                        path.string(), DRW::AC1021, binary, &data, false);
                    expect(accepted == (count <= 3u), "extension graph limit boundary disposition");
                    const auto stats = interface_.extensionGraphStats();
                    expect(stats.visitedNodes <= limits.maxNodes
                               && stats.examinedEdges <= limits.maxEdges
                               && stats.stagedHandles <= limits.maxStagedHandles,
                           "extension graph never consumes beyond configured budgets");
                    if (accepted) {
                        expect(stats.visitedNodes == count && stats.examinedEdges == count * 2u
                                   && stats.stagedHandles == count
                                   && interface_.extensionGraphFailure() == Failure::None,
                               "accepted chain/fanout reports exact deterministic work");
                        class OrderedInterface final : public dx_iface {
                        public:
                            std::vector<std::uint32_t> handles;
                            void addDictionary(const DRW_Dictionary& d) override {
                                if (d.handle >= 0x201u && d.handle < 0x300u)
                                    handles.push_back(d.handle);
                            }
                        } reader;
                        dx_data readback;
                        expect(reader.fileImport(path.string(), &readback, false),
                               "bounded graph output is independently framed for the next read");
                        std::vector<std::uint32_t> ordered;
                        for (std::size_t i = 0; i < count; ++i)
                            ordered.push_back(static_cast<std::uint32_t>(0x201u + i));
                        expect(reader.handles == ordered, "iterative graph preserves dictionary emission order");
                    } else {
                        const auto expected = resource == 0 ? Failure::NodeLimit
                            : (resource == 1 ? Failure::EdgeLimit : Failure::StagedHandleLimit);
                        expect(interface_.extensionGraphFailure() == expected,
                               "extension graph reports the exhausted resource");
                        expect(contents(path) == "original destination\n",
                               "budget rejection preserves existing destination bytes");
                        dx_data retry;
                        populateExtensionChain(retry, 2u);
                        expect(interface_.fileExport(path.string(), DRW::AC1021, binary, &retry, false)
                                   && interface_.extensionGraphFailure() == Failure::None
                                   && interface_.extensionGraphStats().visitedNodes == 2u,
                               "failed then valid reuse resets staged graph and diagnostics");
                    }
                }
            }
        }
        dx_data shared;
        populateExtensionChain(shared, 2u, true);
        shared.dictionaries.front().reactorHandles.push_back(0x202u);
        dx_iface interface_;
        interface_.setExtensionGraphLimits({2u, 5u, 2u});
        const auto path = directory / "shared.dxf";
        const bool sharedAccepted = interface_.fileExport(
            path.string(), DRW::AC1021, binary, &shared, false);
        const auto sharedStats = interface_.extensionGraphStats();
        expect(sharedAccepted && sharedStats.visitedNodes == 2u
                   && sharedStats.examinedEdges == 5u,
               "shared dictionary target consumes one node but each reference slot (accepted="
                   + std::to_string(sharedAccepted) + ", nodes="
                   + std::to_string(sharedStats.visitedNodes) + ", edges="
                   + std::to_string(sharedStats.examinedEdges) + ", failure="
                   + interface_.extensionGraphFailureName() + ")");

        dx_data reactors;
        populateExtensionChain(reactors, 1u);
        reactors.dictionaries.front().m_entries.push_back({"RECORD", 0x202u});
        reactors.dictionaries.front().reactorHandles = {0x202u};
        DRW_XRecord record;
        record.handle = 0x202u;
        record.parentHandle = 0x201u;
        record.reactorHandles = {0x201u};
        record.m_dataEntries = {{330, std::string("201")}};
        reactors.xRecords.push_back(record);
        interface_.setExtensionGraphLimits({2u, 7u, 2u});
        expect(interface_.fileExport(path.string(), DRW::AC1021, binary, &reactors, false)
                   && interface_.extensionGraphStats().visitedNodes == 2u
                   && interface_.extensionGraphStats().examinedEdges == 7u,
               "valid non-owning reactor/body pointer cycle remains accepted");
        interface_.setExtensionGraphLimits({2u, 6u, 2u});
        expect(!interface_.fileExport(path.string(), DRW::AC1021, binary, &reactors, false)
                   && interface_.extensionGraphFailure() == Failure::EdgeLimit,
               "XRECORD body reference validation also consumes the edge budget");
        reactors.xRecords.front().m_dataEntries.clear();
        reactors.xRecords.front().m_handleValues.emplace_back(330, 0x201u);
        interface_.setExtensionGraphLimits({2u, 7u, 2u});
        expect(interface_.fileExport(path.string(), DRW::AC1021, binary, &reactors, false)
                   && interface_.extensionGraphStats().examinedEdges == 7u,
               "fallback XRECORD handle vector is counted once and preserves valid pointers");
        expect(interface_.extensionGraphStats()
                   .inspectedXRecordPayloadSlots == 2u,
               "fallback XRECORD handle view is charged for each actual scan");
        auto fallbackHandleLimits = dx_iface::ExtensionGraphLimits{
            2u, 7u, 2u};
        fallbackHandleLimits.maxXRecordPayloadSlots = 1u;
        interface_.setExtensionGraphLimits(fallbackHandleLimits);
        expect(!interface_.fileExport(path.string(), DRW::AC1021, binary,
                                     &reactors, false)
                   && interface_.extensionGraphFailure()
                       == Failure::XRecordPayloadLimit
                   && interface_.extensionGraphStats()
                          .inspectedXRecordPayloadSlots == 1u,
               "fallback XRECORD handle validation has an independent slot limit");
        fallbackHandleLimits.maxXRecordPayloadSlots = 2u;
        interface_.setExtensionGraphLimits(fallbackHandleLimits);
        expect(interface_.fileExport(path.string(), DRW::AC1021, binary,
                                     &reactors, false)
                   && interface_.extensionGraphFailure() == Failure::None
                   && interface_.extensionGraphStats()
                          .inspectedXRecordPayloadSlots == 2u,
               "fallback XRECORD slot-limit failure can be corrected and retried");

        const auto populateXRecordPayload = [](
                dx_data& data, std::size_t slots, bool orderedDataBlock) {
            populateExtensionChain(data, 1u);
            data.dictionaries.front().m_entries.push_back({"PAYLOAD", 0x202u});
            DRW_XRecord record;
            record.handle = 0x202u;
            record.parentHandle = 0x201u;
            for (std::size_t i = 0; i < slots; ++i) {
                DRW_Variant value(1, std::string("slot_")
                    + std::to_string(i));
                if (orderedDataBlock)
                    record.m_dataEntries.push_back(value);
                else
                    record.m_values.push_back(value);
            }
            data.xRecords.push_back(std::move(record));
        };
        for (const bool orderedDataBlock : {false, true}) {
            for (const std::size_t slots : {2u, 3u, 4u}) {
                dx_data payload;
                populateXRecordPayload(payload, slots, orderedDataBlock);
                dx_iface payloadWriter;
                auto payloadLimits = dx_iface::ExtensionGraphLimits{
                    100u, 100u, 100u, 100u, 3u};
                payloadWriter.setExtensionGraphLimits(payloadLimits);
                const auto payloadPath = directory
                    / (std::string(orderedDataBlock ? "ordered" : "fallback")
                       + "-payload-" + std::to_string(slots)
                       + (binary ? "-binary.dxf" : "-ascii.dxf"));
                const std::string sentinel = "payload destination sentinel\n";
                { std::ofstream original(payloadPath, std::ios::binary);
                  original << sentinel; }
                const bool accepted = payloadWriter.fileExport(
                    payloadPath.string(), DRW::AC1021, binary,
                    &payload, false);
                const std::size_t inspected = std::min(slots, std::size_t{3u});
                expect(accepted == (slots <= 3u)
                           && payloadWriter.extensionGraphStats()
                                  .inspectedXRecordPayloadSlots == inspected
                           && payloadWriter.extensionGraphFailure()
                                  == (accepted ? Failure::None
                                      : Failure::XRecordPayloadLimit),
                       "XRECORD "
                           + std::string(orderedDataBlock ? "ordered" : "fallback")
                           + " payload slots obey cap-1/cap/cap+1 work bounds");
                if (slots > 3u) {
                    expect(contents(payloadPath) == sentinel
                               && std::string(payloadWriter.extensionGraphFailureName())
                                   == "xrecord-payload-limit"
                               && payloadWriter.extensionGraphFailureDetail()
                                   == "XRECORD payload-slot inspection limit",
                           "over-limit XRECORD payload scan refuses atomically with a bounded reason");
                    DRW_XRecord& corrected = payload.xRecords.front();
                    auto& values = orderedDataBlock
                        ? corrected.m_dataEntries : corrected.m_values;
                    values.resize(3u);
                    expect(payloadWriter.fileExport(
                               payloadPath.string(), DRW::AC1021, binary,
                               &payload, false)
                               && payloadWriter.extensionGraphFailure()
                                   == Failure::None
                               && payloadWriter.extensionGraphStats()
                                      .inspectedXRecordPayloadSlots == 3u,
                           "corrected XRECORD payload can reuse the adapter and publish at cap");
                }
            }
        }

        dx_data cycle;
        populateExtensionChain(cycle, 2u);
        cycle.dictionaries.back().m_entries.push_back({"CYCLE", 0x201u});
        interface_.setExtensionGraphLimits({100u, 100u, 100u});
        const auto cyclePath = directory
            / (binary ? "owning-dictionary-cycle-binary.dxf"
                      : "owning-dictionary-cycle-ascii.dxf");
        const std::string cycleSentinel =
            "owning dictionary cycle destination sentinel\n";
        {
            std::ofstream original(cyclePath, std::ios::binary | std::ios::trunc);
            if (!original || !(original << cycleSentinel))
                return fail("could not seed owning-dictionary cycle destination");
        }
        const bool cycleRejected = !interface_.fileExport(
            cyclePath.string(), DRW::AC1021, binary, &cycle, false);
        expect(cycleRejected
                   && interface_.extensionGraphFailure() == Failure::InvalidGraph
                   && interface_.extensionGraphStats().visitedNodes <= 100u
                   && interface_.extensionGraphStats().examinedEdges <= 100u,
               "owning dictionary cycle is rejected within configured node and edge bounds");
        expect(contents(cyclePath) == cycleSentinel,
               "owning dictionary cycle refusal preserves destination bytes");
        dx_data correctedCycle;
        populateExtensionChain(correctedCycle, 2u);
        const bool correctedExport = interface_.fileExport(
            cyclePath.string(), DRW::AC1021, binary, &correctedCycle, false);
        expect(correctedExport
                   && interface_.extensionGraphFailure() == Failure::None
                   && interface_.extensionGraphStats().visitedNodes == 2u
                   && contents(cyclePath) != cycleSentinel,
               "corrected acyclic owner graph retries through the same adapter and replaces the sentinel");
        dx_iface cycleReader;
        dx_data cycleReadback;
        const bool correctedReadback = cycleReader.fileImport(
            cyclePath.string(), &cycleReadback, false);
        std::vector<std::uint32_t> retryHandles;
        for (const auto& dictionary : cycleReadback.dictionaries)
            if (dictionary.handle == 0x201u || dictionary.handle == 0x202u)
                retryHandles.push_back(dictionary.handle);
        expect(correctedReadback
                   && retryHandles == std::vector<std::uint32_t>{0x201u, 0x202u},
               "corrected owner-graph retry remains readable in its selected DXF encoding");
        dx_data duplicate;
        populateExtensionChain(duplicate, 1u);
        duplicate.dictionaries.push_back(duplicate.dictionaries.front());
        expect(!interface_.fileExport(path.string(), DRW::AC1021, binary, &duplicate, false)
                   && interface_.extensionGraphFailure() == Failure::InvalidGraph,
               "duplicate source identity remains rejected");

        dx_data mixed;
        populateExtensionChain(mixed, 1u);
        mixed.dictionaries.front().xDictHandle = 0x203u;
        mixed.dictionaries.front().m_entries.push_back({"CHILD", 0x202u});
        DRW_Dictionary extension;
        extension.handle = 0x203u;
        extension.parentHandle = 0x201u;
        extension.m_entries.push_back({"EXT_LEAF", 0x204u});
        mixed.dictionaries.push_back(extension);
        for (const bool extended : {false, true}) {
            DRW_XRecord leaf;
            leaf.handle = extended ? 0x204u : 0x202u;
            leaf.parentHandle = extended ? 0x203u : 0x201u;
            leaf.m_dataEntries = {{1, std::string(extended ? "EXT_LEAF" : "CHILD")}};
            mixed.xRecords.push_back(leaf);
        }
        interface_.setExtensionGraphLimits({4u, 8u, 4u});
        expect(interface_.fileExport(path.string(), DRW::AC1021, binary, &mixed, false)
                   && interface_.extensionGraphStats().examinedEdges == 8u,
               "mixed dictionary/XRECORD graph fits its exact edge boundary");
        class OrderedMixedInterface final : public dx_iface {
        public:
            std::vector<std::uint32_t> dictionaries;
            std::vector<std::uint32_t> records;
            void addDictionary(const DRW_Dictionary& d) override {
                if (d.handle >= 0x201u && d.handle <= 0x204u)
                    dictionaries.push_back(d.handle);
                dx_iface::addDictionary(d);
            }
            void addXRecord(const DRW_XRecord& r) override {
                records.push_back(r.handle);
                dx_iface::addXRecord(r);
            }
        } reader;
        dx_data readback;
        expect(reader.fileImport(path.string(), &readback, false)
                   && reader.dictionaries == std::vector<std::uint32_t>{0x201u, 0x203u}
                   && reader.records == std::vector<std::uint32_t>{0x204u, 0x202u},
               "extension descendants retain precedence over ordinary dictionary entries");
        const std::uint32_t acyclicOwnerDictionary =
            mixed.xRecords.front().xDictHandle;
        mixed.xRecords.front().xDictHandle = 0x201u;
        interface_.setExtensionGraphLimits({100u, 100u, 100u});
        const std::string mixedCycleSentinel =
            "mixed XRECORD cycle destination sentinel\n";
        {
            std::ofstream original(path, std::ios::binary | std::ios::trunc);
            if (!original || !(original << mixedCycleSentinel))
                return fail("could not seed mixed XRECORD cycle destination");
        }
        const bool mixedCycleRejected = !interface_.fileExport(
            path.string(), DRW::AC1021, binary, &mixed, false);
        expect(mixedCycleRejected
                   && interface_.extensionGraphFailure() == Failure::InvalidGraph
                   && interface_.extensionGraphStats().visitedNodes <= 100u
                   && interface_.extensionGraphStats().examinedEdges <= 100u,
               "XRECORD-owned dictionary cycle is rejected within configured graph bounds");
        expect(contents(path) == mixedCycleSentinel,
               "XRECORD-owned dictionary cycle refusal preserves destination bytes");

        mixed.xRecords.front().xDictHandle = acyclicOwnerDictionary;
        const bool mixedRetryExport = interface_.fileExport(
            path.string(), DRW::AC1021, binary, &mixed, false);
        expect(mixedRetryExport
                   && interface_.extensionGraphFailure() == Failure::None
                   && interface_.extensionGraphStats().examinedEdges == 8u
                   && contents(path) != mixedCycleSentinel,
               "corrected mixed graph retries through the same adapter and replaces the sentinel");
        OrderedMixedInterface retryReader;
        dx_data retryReadback;
        const bool mixedRetryReadback = retryReader.fileImport(
            path.string(), &retryReadback, false);
        const auto findDictionary = [&retryReadback](std::uint32_t handle) {
            const auto found = std::find_if(retryReadback.dictionaries.begin(),
                retryReadback.dictionaries.end(), [handle](const auto& value) {
                    return value.handle == handle;
                });
            return found == retryReadback.dictionaries.end()
                ? static_cast<const DRW_Dictionary*>(nullptr) : &*found;
        };
        const auto findXRecord = [&retryReadback](std::uint32_t handle) {
            const auto found = std::find_if(retryReadback.xRecords.begin(),
                retryReadback.xRecords.end(), [handle](const auto& value) {
                    return value.handle == handle;
                });
            return found == retryReadback.xRecords.end()
                ? static_cast<const DRW_XRecord*>(nullptr) : &*found;
        };
        const auto* rootDictionary = findDictionary(0x201u);
        const auto* extensionDictionary = findDictionary(0x203u);
        const auto* ordinaryRecord = findXRecord(0x202u);
        const auto* extensionRecord = findXRecord(0x204u);
        expect(mixedRetryReadback,
               "corrected mixed graph retry remains readable");
        expect(retryReader.dictionaries
                   == std::vector<std::uint32_t>{0x201u, 0x203u}
                   && retryReader.records
                   == std::vector<std::uint32_t>{0x204u, 0x202u},
               "corrected mixed graph retains descendant callback precedence");
        expect(rootDictionary != nullptr
                   && rootDictionary->xDictHandle == 0x203u
                   && extensionDictionary != nullptr
                   && extensionDictionary->parentHandle == 0x201u,
               "corrected mixed graph retains exact dictionary ownership");
        expect(ordinaryRecord != nullptr
                   && ordinaryRecord->parentHandle == 0x201u
                   && ordinaryRecord->xDictHandle == 0u
                   && extensionRecord != nullptr
                   && extensionRecord->parentHandle == 0x203u
                   && extensionRecord->xDictHandle == 0u,
               "corrected mixed graph retains exact XRECORD ownership");
    }
    return passed;
}

bool extensionDictionaryOwnerGraphs() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-extension-owner-graphs-" + std::to_string(nonce));
    if (!std::filesystem::create_directory(directory))
        return fail("could not create isolated extension-owner directory");
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }
    } cleanup{directory};

    const auto populate = [](dx_data& data, dx_iface& writer) {
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xCu;
        data.namedObjectDictionary.m_entries.push_back({"ACAD_LAYOUT", 0x300u});

        DRW_Dictionary layoutDictionary;
        layoutDictionary.handle = 0x300u;
        layoutDictionary.parentHandle = 0xCu;
        layoutDictionary.m_entries = {{"Model", 0x22u}, {"Layout1", 0x59u}};
        data.dictionaries.push_back(layoutDictionary);

        DRW_Layer layer;
        layer.handle = 0x10u;
        layer.name = "0";
        layer.xDictHandle = 0xE6u;
        data.layers.push_back(layer);

        const auto addOwnedDictionary = [&data](std::uint32_t dictionaryHandle,
                std::uint32_t ownerHandle, std::string entryName,
                std::uint32_t childHandle) {
            DRW_Dictionary dictionary;
            dictionary.handle = dictionaryHandle;
            dictionary.parentHandle = ownerHandle;
            dictionary.cloning = 1;
            dictionary.hardOwner = 1;
            if (childHandle != 0u)
                dictionary.m_entries.push_back({std::move(entryName), childHandle});
            data.dictionaries.push_back(std::move(dictionary));
        };
        addOwnedDictionary(0xE6u, layer.handle, {}, 0u);

        const auto addCircle = [&data, &addOwnedDictionary](std::uint32_t handle,
                std::uint32_t dictionaryHandle, std::uint32_t recordHandle,
                std::uint64_t centerX) {
            auto* circle = new DRW_Circle();
            circle->handle = handle;
            circle->parentHandle = 0x500u;
            circle->layer = "0";
            circle->basePoint = DRW_Coord(static_cast<double>(centerX), 2.0, 0.0);
            circle->radious = 3.0;
            circle->xDictHandle = dictionaryHandle;
            data.mBlock->ent.push_back(circle);
            addOwnedDictionary(dictionaryHandle, handle,
                "ASDK_XREC_ANNOTATION_SCALE_INFO", recordHandle);
            DRW_XRecord record;
            record.handle = recordHandle;
            record.parentHandle = dictionaryHandle;
            record.m_dataEntries = {
                DRW_Variant(90, std::int32_t{1}),
                DRW_Variant(340, std::string("0"))};
            if (recordHandle == 0x28Du) {
                record.m_dataEntries.emplace_back(280, std::int32_t{0xA5});
                record.m_dataEntries.emplace_back(281, std::int32_t{0x5A});
            }
            data.xRecords.push_back(std::move(record));
        };
        addCircle(0x28Bu, 0x28Cu, 0x28Du, 1u);
        addCircle(0x290u, 0x291u, 0x292u, 4u);

        const auto addLayout = [&data, &addOwnedDictionary](
                std::uint32_t layoutHandle, std::uint32_t dictionaryHandle,
                std::uint32_t blockRecordHandle, const char* name,
                std::uint32_t extensionHandle, std::uint32_t xrecordHandle,
                std::uint8_t binarySeed) {
            DRW_Layout layout;
            layout.handle = layoutHandle;
            layout.parentHandle = 0x300u;
            layout.name = name;
            layout.paperSpaceBlockRecordHandle.ref = blockRecordHandle;
            layout.xDictHandle = extensionHandle;
            data.layouts.push_back(layout);
            DRW_Block_Record blockRecord;
            blockRecord.handle = blockRecordHandle;
            blockRecord.name = std::string(name) == "Model"
                ? "*Model_Space" : "*Paper_Space";
            blockRecord.layoutHandle = layoutHandle;
            data.blockRecords.push_back(blockRecord);
            addOwnedDictionary(extensionHandle, layoutHandle,
                "ADSK_XREC_LAYOUTTHUMBNAIL", xrecordHandle);
            DRW_XRecord thumbnail;
            thumbnail.handle = xrecordHandle;
            thumbnail.parentHandle = extensionHandle;
            for (std::uint8_t index = 0; index < 5u; ++index) {
                std::vector<std::uint8_t> chunk(127u,
                    static_cast<std::uint8_t>(binarySeed + index));
                thumbnail.m_dataEntries.emplace_back(310, std::move(chunk));
            }
            data.xRecords.push_back(std::move(thumbnail));
            (void)dictionaryHandle;
        };
        addLayout(0x22u, 0x300u, 0x500u, "Model", 0x351u, 0x352u, 0x21u);
        addLayout(0x59u, 0x300u, 0x501u, "Layout1", 0x2A7u, 0x2A8u, 0x31u);
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
    };
    const auto fileContents = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto exactRecord = [](const DRW_XRecord& expected,
                                const DRW_XRecord& actual) {
        if (expected.m_dataEntries.size() != actual.m_dataEntries.size())
            return false;
        for (std::size_t index = 0; index < expected.m_dataEntries.size(); ++index) {
            const DRW_Variant& lhs = expected.m_dataEntries[index];
            const DRW_Variant& rhs = actual.m_dataEntries[index];
            if (lhs.code() != rhs.code())
                return false;
            if (lhs.code() == 340 && lhs.type() == DRW_Variant::STRING
                && rhs.type() == DRW_Variant::INTEGER64) {
                if (lhs.content.s == nullptr)
                    return false;
                std::uint64_t expectedHandle = 0u;
                const std::string& text = *lhs.content.s;
                const auto parsed = std::from_chars(text.data(),
                    text.data() + text.size(), expectedHandle, 16);
                if (parsed.ec != std::errc()
                    || parsed.ptr != text.data() + text.size()
                    || expectedHandle != static_cast<std::uint64_t>(rhs.i64_val()))
                    return false;
                continue;
            }
            if (lhs.type() != rhs.type())
                return false;
            if (lhs.type() == DRW_Variant::INTEGER
                && lhs.i_val() != rhs.i_val())
                return false;
            if (lhs.type() == DRW_Variant::INTEGER64
                && lhs.i64_val() != rhs.i64_val())
                return false;
            if (lhs.type() == DRW_Variant::STRING
                && (!lhs.content.s || !rhs.content.s
                    || *lhs.content.s != *rhs.content.s))
                return false;
            if (lhs.type() == DRW_Variant::BINARY
                && (!lhs.binary() || !rhs.binary()
                    || *lhs.binary() != *rhs.binary()))
                return false;
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "owners-binary.dxf" : "owners-ascii.dxf");
        dx_data source;
        dx_iface writer;
        populate(source, writer);
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &source, true))
            return fail("entity, LAYER and LAYOUT extension dictionary closure failed: "
                + DxIfaceExtensionGraphTestAccess::failureDetail(writer));

        dx_iface reader;
        dx_data readback;
        if (!reader.fileImport(output.string(), &readback, false))
            return fail("extension dictionary owner output did not re-import");
        const auto dictionary = [&readback](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const auto found = std::find_if(readback.dictionaries.begin(),
                readback.dictionaries.end(), [handle](const DRW_Dictionary& item) {
                    return item.handle == handle;
                });
            return found == readback.dictionaries.end() ? nullptr : &*found;
        };
        const auto record = [&readback](std::uint32_t handle)
                -> const DRW_XRecord* {
            const auto found = std::find_if(readback.xRecords.begin(),
                readback.xRecords.end(), [handle](const DRW_XRecord& item) {
                    return item.handle == handle;
                });
            return found == readback.xRecords.end() ? nullptr : &*found;
        };
        const auto layer = std::find_if(readback.layers.begin(),
            readback.layers.end(), [](const DRW_Layer& item) {
                return item.name == "0";
            });
        const auto ownerCircle = [&readback](double centerX)
                -> const DRW_Entity* {
            if (readback.mBlock == nullptr)
                return nullptr;
            const auto found = std::find_if(readback.mBlock->ent.begin(),
                readback.mBlock->ent.end(), [centerX](const DRW_Entity* entity) {
                    const auto* circle = dynamic_cast<const DRW_Circle*>(entity);
                    return circle != nullptr && circle->basePoint.x == centerX;
                });
            return found == readback.mBlock->ent.end() ? nullptr : *found;
        };
        const DRW_Dictionary* layerDictionary = layer == readback.layers.end()
            ? nullptr : dictionary(layer->xDictHandle);
        if (layer == readback.layers.end() || layer->xDictHandle == 0u
            || layerDictionary == nullptr
            || layerDictionary->parentHandle != layer->handle
            || layerDictionary->hardOwner != 1
            || layerDictionary->cloning != 1
            || !layerDictionary->m_entries.empty())
            return fail("LAYER extension dictionary identity or owner changed on readback");
        const DRW_Entity* firstCircle = ownerCircle(1.0);
        const DRW_Entity* secondCircle = ownerCircle(4.0);
        const DRW_Dictionary* firstEntityDictionary = firstCircle == nullptr
            ? nullptr : dictionary(firstCircle->xDictHandle);
        const DRW_Dictionary* secondEntityDictionary = secondCircle == nullptr
            ? nullptr : dictionary(secondCircle->xDictHandle);
        if (firstCircle == nullptr || secondCircle == nullptr
            || firstEntityDictionary == nullptr
            || secondEntityDictionary == nullptr
            || firstEntityDictionary->parentHandle != firstCircle->handle
            || secondEntityDictionary->parentHandle != secondCircle->handle
            || firstEntityDictionary->hardOwner != 1
            || firstEntityDictionary->cloning != 1
            || secondEntityDictionary->hardOwner != 1
            || secondEntityDictionary->cloning != 1
            || firstEntityDictionary->m_entries.size() != 1u
            || firstEntityDictionary->m_entries.front().m_name
                != "ASDK_XREC_ANNOTATION_SCALE_INFO"
            || secondEntityDictionary->m_entries.size() != 1u
            || secondEntityDictionary->m_entries.front().m_name
                != "ASDK_XREC_ANNOTATION_SCALE_INFO")
            return fail("entity extension dictionary entries or owner edges changed");
        const auto checkRecord = [&](std::uint32_t sourceHandle,
                const DRW_Dictionary* ownerDictionary,
                const std::string& entryName) {
            if (ownerDictionary == nullptr || ownerDictionary->m_entries.size() != 1u
                || ownerDictionary->m_entries.front().m_name != entryName)
                return false;
            const auto expected = std::find_if(source.xRecords.begin(),
                source.xRecords.end(), [sourceHandle](const DRW_XRecord& item) {
                    return item.handle == sourceHandle;
                });
            const DRW_XRecord* actual = record(
                ownerDictionary->m_entries.front().m_handle);
            return expected != source.xRecords.end() && actual != nullptr
                && actual->parentHandle == ownerDictionary->handle
                && exactRecord(*expected, *actual);
        };
        if (!checkRecord(0x28Du, firstEntityDictionary,
                         "ASDK_XREC_ANNOTATION_SCALE_INFO")
            || !checkRecord(0x292u, secondEntityDictionary,
                           "ASDK_XREC_ANNOTATION_SCALE_INFO"))
            return fail("typed entity extension XRECORD payload did not survive output and readback");
        for (const std::string& name : {std::string("Model"), std::string("Layout1")}) {
            const std::uint32_t sourceRecordHandle = name == "Model" ? 0x352u : 0x2A8u;
            const auto actual = std::find_if(readback.layouts.begin(),
                readback.layouts.end(), [&name](const DRW_Layout& candidate) {
                    return candidate.name == name;
                });
            if (actual == readback.layouts.end() || actual->xDictHandle == 0u
                || dictionary(actual->xDictHandle) == nullptr
                || dictionary(actual->xDictHandle)->parentHandle
                    != actual->handle)
                return fail("LAYOUT extension dictionary reference changed on readback");
            if (!checkRecord(sourceRecordHandle, dictionary(actual->xDictHandle),
                             "ADSK_XREC_LAYOUTTHUMBNAIL"))
                return fail("typed LAYOUT thumbnail XRECORD changed on output/readback");
        }

        // Invalid ownership must preserve an existing destination and permit
        // a corrected retry on the same adapter.
        const std::string sentinel = "extension owner destination sentinel\n";
        { std::ofstream file(output, std::ios::binary | std::ios::trunc);
          file << sentinel; }
        const auto badDictionary = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [](const DRW_Dictionary& item) {
                return item.handle == 0x28Cu;
            });
        if (badDictionary == source.dictionaries.end())
            return fail("entity extension dictionary fixture disappeared");
        badDictionary->parentHandle = 0xDEADu;
        if (writer.fileExport(output.string(), DRW::AC1027, binary,
                              &source, false)
            || fileContents(output) != sentinel)
            return fail("wrong extension-dictionary owner was accepted or replaced the destination");
        badDictionary->parentHandle = 0x28Bu;
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &source, false))
            return fail("corrected extension-dictionary owner could not retry");

        class LateOwnerMutation final : public dx_iface {
        public:
            bool mutateEntityOwner{false};
            void writeObjects() override {
                if (mutateEntityOwner && cData != nullptr
                    && cData->mBlock != nullptr
                    && !cData->mBlock->ent.empty())
                    cData->mBlock->ent.front()->xDictHandle = 0u;
                dx_iface::writeObjects();
            }
        } lateWriter;
        dx_data lateSource;
        populate(lateSource, lateWriter);
        const auto lateOutput = directory
            / (binary ? "late-owner-binary.dxf" : "late-owner-ascii.dxf");
        { std::ofstream file(lateOutput, std::ios::binary | std::ios::trunc);
          file << sentinel; }
        lateWriter.mutateEntityOwner = true;
        if (lateWriter.fileExport(lateOutput.string(), DRW::AC1027, binary,
                                  &lateSource, false)
            || fileContents(lateOutput) != sentinel)
            return fail("late entity extension-owner mutation did not roll back publication");
        lateSource.mBlock->ent.front()->xDictHandle = 0x28Cu;
        lateWriter.mutateEntityOwner = false;
        if (!lateWriter.fileExport(lateOutput.string(), DRW::AC1027, binary,
                                   &lateSource, false))
            return fail("restored entity extension owner could not retry");
    }
    return true;
}

bool layerTableControlHeaderInventory() {
    for (const bool binary : {false, true}) {
        std::ostringstream stream(std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
        writer->setVersion("AC1027", true);
        writer->writeString(0, "TABLE");
        writer->writeString(2, "LAYER");
        writer->writeString(5, "2");
        writer->writeString(102, "{ACAD_XDICTIONARY");
        writer->writeString(360, "2A2");
        writer->writeString(102, "}");
        writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(70, 1);
        writer->writeString(0, "LAYER");
        writer->writeString(5, "10");
        writer->writeString(330, "2");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbLayerTableRecord");
        writer->writeString(2, "0");
        writer->writeInt16(70, 0);
        writer->writeInt16(62, 7);
        writer->writeString(6, "Continuous");
        writer->writeString(0, "ENDTAB");
        const std::string bytes = stream.str();
        const dxfRW::DxfTablesWriteView view{bytes, DRW::AC1027, binary,
            "UTF-8", dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        unsigned layerRows = 0u;
        if (writer->hasWriteError()
            || !dx_symbol_output::inspect(view, [&](const auto& row) {
                if (row.type != dx_symbol_output::Kind::Layer)
                    return true;
                ++layerRows;
                return row.qualified && row.handle == 0x10u
                    && row.owner == 2u && row.tableHandle == 2u
                    && row.tableDictionaryHandle == 0x2A2u;
            }) || layerRows != 1u)
            return fail("LAYER TABLE header inventory lost its identity or XDICTIONARY target");
    }
    return true;
}

bool layerTableControlDictionaryOwnerOutput() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-layer-table-control-owner-"
           + std::to_string(nonce));
    if (!std::filesystem::create_directory(directory))
        return fail("could not create isolated Layer TABLE control directory");
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }
    } cleanup{directory};

    const auto contents = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto populate = [](dx_data& data, dx_iface& writer) {
        data.sourceFormat = dx_source_format::DXF;
        data.sourceVersion = DRW::AC1027;
        data.importGeneration = 1u;
        DRW_Layer layer;
        layer.handle = 0x10u;
        layer.parentHandle = 2u;
        layer.name = "0";
        data.layers.push_back(layer);

        DRW_Dictionary layerControlDictionary;
        layerControlDictionary.handle = 0x2A2u;
        layerControlDictionary.parentHandle = 2u;
        layerControlDictionary.cloning = 1u;
        layerControlDictionary.hardOwner = 1u;
        layerControlDictionary.m_entries.push_back(
            {"ACAD_LAYERSTATES", 0x2A3u});
        data.dictionaries.push_back(layerControlDictionary);
        DRW_Dictionary layerStates;
        layerStates.handle = 0x2A3u;
        layerStates.parentHandle = 0x2A2u;
        layerStates.cloning = 1u;
        layerStates.hardOwner = 1u;
        data.dictionaries.push_back(layerStates);
        DxIfaceExtensionGraphTestAccess::seedLayerTableControlSource(
            data, 2u, 0x2A2u);
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
    };

    class LateControlMutation final : public dx_iface {
    public:
        bool mutate{false};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (mutate && cData != nullptr)
                DxIfaceExtensionGraphTestAccess::setLayerTableControlDictionary(
                    *cData, 0u);
        }
    };

    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "layer-control-binary.dxf"
                      : "layer-control-ascii.dxf");
        dx_data source;
        dx_iface writer;
        populate(source, writer);
        const std::string sentinel = "Layer TABLE owner sentinel\n";
        { std::ofstream file(output, std::ios::binary | std::ios::trunc);
          file << sentinel; }
        source.dictionaries.front().parentHandle = 0x2A1u;
        if (writer.fileExport(output.string(), DRW::AC1027, binary,
                              &source, false)
            || contents(output) != sentinel)
            return fail("wrong Layer TABLE control dictionary owner was accepted or published");
        source.dictionaries.front().parentHandle = 2u;
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &source, false))
            return fail("corrected Layer TABLE control owner could not retry");

        if (!binary) {
            const std::string wire = contents(output);
            const std::size_t layerTable = wire.find("2\nLAYER\n");
            if (layerTable == std::string::npos
                || wire.find("102\n{ACAD_XDICTIONARY\n360\n",
                             layerTable) == std::string::npos)
                return fail("ASCII LAYER TABLE header omitted its XDICTIONARY hard-owner field");
        }

        dx_iface reader;
        dx_data readback;
        if (!reader.fileImport(output.string(), &readback, false))
            return fail("Layer TABLE control dictionary output did not re-import");
        std::uint32_t controlHandle = 0u;
        std::uint32_t dictionaryHandle = 0u;
        if (!readback.getLayerTableControlExtensionDictionary(
                controlHandle, dictionaryHandle)
            || controlHandle != 2u || dictionaryHandle == 0u
            || dictionaryHandle == DRW::NoHandle)
            return fail("LAYER TABLE header extension-dictionary identity was not captured on readback");
        const auto dictionary = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [dictionaryHandle](
                const DRW_Dictionary& item) {
                    return item.handle == dictionaryHandle;
                });
        if (dictionary == readback.dictionaries.end()
            || dictionary->parentHandle != controlHandle
            || dictionary->m_entries.size() != 1u
            || dictionary->m_entries.front().m_name != "ACAD_LAYERSTATES")
            return fail("Layer TABLE control dictionary owner or entry changed on readback");
        const std::uint32_t childHandle = dictionary->m_entries.front().m_handle;
        const auto child = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [childHandle](
                const DRW_Dictionary& item) {
                    return item.handle == childHandle;
                });
        if (child == readback.dictionaries.end()
            || child->parentHandle != dictionaryHandle
            || !child->m_entries.empty())
            return fail("ACAD_LAYERSTATES child dictionary did not close on readback");

        LateControlMutation lateWriter;
        dx_data lateSource;
        populate(lateSource, lateWriter);
        const auto lateOutput = directory
            / (binary ? "late-layer-control-binary.dxf"
                      : "late-layer-control-ascii.dxf");
        { std::ofstream file(lateOutput, std::ios::binary | std::ios::trunc);
          file << sentinel; }
        lateWriter.mutate = true;
        if (lateWriter.fileExport(lateOutput.string(), DRW::AC1027, binary,
                                  &lateSource, false)
            || contents(lateOutput) != sentinel)
            return fail("late Layer TABLE control mutation did not roll back output");
        DxIfaceExtensionGraphTestAccess::setLayerTableControlDictionary(
            lateSource, 0x2A2u);
        lateWriter.mutate = false;
        if (!lateWriter.fileExport(lateOutput.string(), DRW::AC1027, binary,
                                   &lateSource, false))
            return fail("restored Layer TABLE control owner could not retry");
    }
    return true;
}

bool generateExtensionCycle(const std::string& path, bool binary) {
    // From-scratch invalid ownership control for the real CLI's publication
    // boundary. No large/deep graph or stack-exhaustion experiment is needed.
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return false;
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1021", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1021");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "TABLES");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "LTYPE");
    writer->writeString(5, "2");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbSymbolTable");
    writer->writeInt16(70, 1);
    writer->writeString(0, "LTYPE");
    writer->writeString(5, "101");
    writer->writeString(102, "{ACAD_XDICTIONARY");
    writer->writeString(360, "201");
    writer->writeString(102, "}");
    writer->writeString(330, "2");
    writer->writeString(100, "AcDbSymbolTableRecord");
    writer->writeString(100, "AcDbLinetypeTableRecord");
    writer->writeString(2, "ByLayer");
    writer->writeInt16(70, 0);
    writer->writeString(3, "");
    writer->writeInt16(72, 65);
    writer->writeInt16(73, 0);
    writer->writeDouble(40, 0.0);
    writer->writeString(0, "ENDTAB");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    // The first OBJECTS record must be the ownerless NOD. The remaining
    // owned dictionaries form the intentionally invalid extension cycle which
    // the CLI preflight, rather than the DXF parser, is meant to reject.
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "TEST_EXTENSION");
    writer->writeString(350, "201");
    for (const bool root : {true, false}) {
        writer->writeString(0, "DICTIONARY");
        writer->writeString(5, root ? "201" : "202");
        writer->writeString(330, root ? "C" : "201");
        writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(280, 1);
        writer->writeInt16(281, 1);
        writer->writeString(3, "CYCLE");
        writer->writeString(360, root ? "202" : "201");
    }
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

template<typename MakeRaw>
bool sortEntsNamedBlockProfiles(const std::filesystem::path& prefix,
                                 const MakeRaw& makeRaw) {
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary-block" : "ascii-block";
        const std::filesystem::path output =
            prefix.string() + "-" + encoding + ".dxf";
        dx_data source;
        dx_iface converter;
        converter.cData = &source;
        converter.currentBlock = source.mBlock;

        DRW_Block_Record modelSpace;
        modelSpace.handle = 0x500u;
        modelSpace.name = "*Model_Space";
        source.blockRecords.push_back(modelSpace);
        DRW_Block_Record partRecord;
        partRecord.handle = 0x600u;
        partRecord.name = "Part";
        partRecord.xDictHandle = 0x202u;
        source.blockRecords.push_back(partRecord);

        DRW_Line modelLine;
        modelLine.handle = 0x100u;
        modelLine.parentHandle = 0x500u;
        modelLine.layer = "0";
        converter.addLine(modelLine);
        DRW_Block part;
        part.handle = 0x601u;
        part.parentHandle = 0x600u;
        part.name = "Part";
        converter.addBlock(part);
        DRW_Line partLine;
        partLine.handle = 0x101u;
        partLine.parentHandle = 0x600u;
        partLine.layer = "0";
        converter.addLine(partLine);
        converter.endBlock();
        auto* unknownEntity = new DRW_Point();
        unknownEntity->handle = 0x102u;
        unknownEntity->parentHandle = 0x600u;
        unknownEntity->eType = DRW::UNKNOWN;
        source.blocks.front()->ent.push_back(unknownEntity);

        DRW_Dictionary extension;
        extension.handle = 0x202u;
        extension.parentHandle = 0x600u;
        extension.m_entries.push_back({"ACAD_SORTENTS", 0x300u});
        source.dictionaries.push_back(extension);
        DRW_SortEntsTable table;
        table.handle = 0x300u;
        table.parentHandle = 0x202u;
        table.m_blockOwnerHandle = 0x600u;
        table.m_entityHandles = {0x100u}; // Wrong physical/logical owner.
        table.m_sortHandles = {0u};
        source.sortEntsTables.push_back(table);
        source.rawSortEntsTables.push_back(makeRaw(table));

        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "existing named sort destination";
        }
        if (converter.fileExport(output.string(), DRW::AC1027, binary,
                                 &source, false))
            return fail("nonempty named-block SORTENTSTABLE was silently omitted");
        {
            std::ifstream preserved(output, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(preserved), {}};
            if (bytes != "existing named sort destination"
                || source.sortEntsTables.front().m_entityHandles
                    != std::vector<std::uint32_t>{0x100u}
                || source.sortEntsTables.front().m_sortHandles
                    != std::vector<std::uint32_t>{0u})
                return fail("named-block refusal changed caller or destination");
        }
        // Explicitly clear the unsupported ordering pair before retrying the
        // already-qualified empty named-block projection.
        source.sortEntsTables.front().m_entityHandles.clear();
        source.sortEntsTables.front().m_sortHandles.clear();
        source.rawSortEntsTables.front() = makeRaw(source.sortEntsTables.front());
        if (!converter.fileExport(output.string(), DRW::AC1027, binary,
                                  &source, false))
            return fail("corrected empty named-block SORTENTSTABLE retry failed");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || !readback.sortEntsTables.empty())
            return fail("named-block SORTENTSTABLE was projected into DXF");
        const auto blockRecord = std::find_if(readback.blockRecords.begin(),
            readback.blockRecords.end(), [](const DRW_Block_Record& record) {
                return record.name == "Part";
            });
        const auto block = std::find_if(readback.blocks.begin(),
            readback.blocks.end(), [](const dx_ifaceBlock* item) {
                return item != nullptr && item->name == "Part";
            });
        if (blockRecord == readback.blockRecords.end()
            || block == readback.blocks.end()
            || (*block)->ent.size() != 1u)
            return fail("omitted named-block SORTENTSTABLE damaged its block");
        if (blockRecord->xDictHandle != 0u
            || std::any_of(readback.dictionaries.begin(),
                           readback.dictionaries.end(), [](
                               const DRW_Dictionary& dictionary) {
                               return std::any_of(
                                   dictionary.m_entries.begin(),
                                   dictionary.m_entries.end(), [](
                                       const DRW_Dictionary::Entry& entry) {
                                           return entry.m_name
                                               == "ACAD_SORTENTS";
                                       });
                           }))
            return fail("omitted named-block SORTENTSTABLE retained its extension-dictionary entry");

        // Keep target-closure refusal covered on the admitted owner domain:
        // a Model Space table may not reorder an entity in the Part block.
        source.blockRecords[0].xDictHandle = 0x203u;
        source.blockRecords[1].xDictHandle = 0u;
        source.dictionaries.front().handle = 0x203u;
        source.dictionaries.front().parentHandle = 0x500u;
        source.sortEntsTables.front().parentHandle = 0x203u;
        source.sortEntsTables.front().m_blockOwnerHandle = 0x500u;
        source.sortEntsTables.front().m_entityHandles = {0x101u};
        source.sortEntsTables.front().m_sortHandles = {0u};
        source.rawSortEntsTables.front() = makeRaw(
            source.sortEntsTables.front());
        {
            std::ofstream sentinel(output,
                std::ios::binary | std::ios::trunc);
            sentinel << "existing destination";
        }
        if (converter.fileExport(output.string(), DRW::AC1027, binary,
                                 &source, false))
            return fail("cross-block Model Space SORTENTSTABLE target was admitted");
        {
            std::ifstream preserved(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            if (contents != "existing destination")
                return fail("cross-block SORTENTSTABLE refusal replaced destination");
        }
        source.sortEntsTables.front().m_entityHandles = {0x100u};
        source.rawSortEntsTables.front() = makeRaw(
            source.sortEntsTables.front());
        if (!converter.fileExport(output.string(), DRW::AC1027, binary,
                                  &source, false))
            return fail("corrected Model Space SORTENTSTABLE retry failed");
        dx_data corrected;
        dx_iface correctedReader;
        if (!correctedReader.fileImport(output.string(), &corrected, false)
            || corrected.sortEntsTables.size() != 1u
            || corrected.sortEntsTables.front().m_blockOwnerHandle
                != DRW::DxfModelSpaceBlockRecordHandle
            || corrected.sortEntsTables.front().m_entityHandles.size() != 1u
            || corrected.mBlock == nullptr
            || std::none_of(corrected.mBlock->ent.begin(),
                corrected.mBlock->ent.end(), [&corrected](
                    const DRW_Entity* entity) {
                        return entity != nullptr
                            && entity->handle
                                == corrected.sortEntsTables.front()
                                    .m_entityHandles.front();
                    }))
            return fail("corrected Model Space SORTENTSTABLE retry readback failed");
    }

    return true;
}

bool sortEntsDwgSourceProfiles(const std::filesystem::path& prefix) {
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary-dwg-source" : "ascii-dwg-source";
        const std::filesystem::path output =
            prefix.string() + "-" + encoding + ".dxf";
        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        dx_iface converter;
        converter.cData = &source;
        converter.currentBlock = source.mBlock;

        DRW_Block_Record modelSpace;
        modelSpace.handle = 0x500u;
        modelSpace.name = "*Model_Space";
        modelSpace.xDictHandle = 0x201u;
        source.blockRecords.push_back(modelSpace);

        DRW_Line line;
        line.handle = 0x100u;
        line.parentHandle = 0x500u;
        line.layer = "0";
        line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line.secPoint = DRW_Coord(3.0, 4.0, 0.0);
        converter.addLine(line);

        DRW_Dictionary extension;
        extension.handle = 0x201u;
        extension.parentHandle = 0x500u;
        extension.m_entries.push_back({"ACAD_SORTENTS", 0x300u});
        source.dictionaries.push_back(extension);

        DRW_SortEntsTable table;
        table.handle = 0x300u;
        table.parentHandle = 0x201u;
        table.m_blockOwnerHandle = 0x500u;
        table.m_entityHandles = {0x100u};
        table.m_sortHandles = {DRW::NoHandle};
        table.reactorHandles = {0x201u};
        converter.addSortEntsTable(table);

        DRW_DwgSortEntsMembership receipt;
        receipt.m_version = DRW::AC1024;
        receipt.m_tableHandle = table.handle;
        receipt.m_sourceOffset = 0x4000u;
        receipt.m_sourceMapOrdinal = 2u;
        receipt.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile;
        receipt.m_hasSourceLocation = true;
        receipt.m_complete = true;
        receipt.m_recordName = "SORTENTSTABLE";
        receipt.m_className = "AcDbSortentsTable";
        receipt.m_classStreamOrdinal = 4u;
        receipt.m_blockOwnerHandle = table.m_blockOwnerHandle;
        receipt.m_entries.push_back({
            0x100u, DRW::NoHandle, 0u, true});
        converter.addDwgSortEntsMembership(receipt);
        if (source.sortEntsCaptureFailed
            || source.dwgSortEntsMemberships.size() != 1u
            || source.dwgSortEntsMembershipRetainedRecords != 1u
            || source.dwgSortEntsMembershipRetainedEntries != 1u)
            return fail("DWG SORTENTSTABLE membership receipt was not retained");

        const auto expectRejectedWithoutReplacing = [&]() {
            {
                std::ofstream sentinel(output,
                    std::ios::binary | std::ios::trunc);
                sentinel << "existing DWG-source destination";
            }
            if (converter.fileExport(output.string(), DRW::AC1027, binary,
                                     &source, false))
                return false;
            std::ifstream preserved(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            return contents == "existing DWG-source destination";
        };
        source.sortEntsTables.front().reactorHandles.front() = 0x202u;
        if (!expectRejectedWithoutReplacing())
            return fail("DWG SORTENTSTABLE accepted a reactor outside its owning extension dictionary");
        source.sortEntsTables.front().reactorHandles.front() = 0x201u;
        source.dwgSortEntsMemberships.front().m_entries.front()
            .m_sortFallsBackToEntity = false;
        if (!expectRejectedWithoutReplacing())
            return fail("inconsistent DWG null-sort fallback receipt was accepted");
        source.dwgSortEntsMemberships.front().m_entries.front()
            .m_sortFallsBackToEntity = true;

        source.dictionaries.front().m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x202u});
        DRW_Dictionary associativeSubdictionary;
        associativeSubdictionary.handle = 0x202u;
        associativeSubdictionary.parentHandle = 0x201u;
        associativeSubdictionary.reactorHandles = {0x201u};
        associativeSubdictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x400u});
        source.dictionaries.push_back(associativeSubdictionary);
        DRW_AssociativeObject network("ACDBASSOCNETWORK");
        network.handle = 0x400u;
        network.parentHandle = 0x202u;
        converter.addAssociativeObject(network);
        if (!expectRejectedWithoutReplacing())
            return fail("DWG SORTENTSTABLE exported with an associative-network sibling lacking a DXF replay route");
        source.dictionaries.pop_back();
        source.dictionaries.front().m_entries.pop_back();
        source.dwgAssociativeObjects.clear();
        source.dwgAssociativeTypedRetainedBytes = 0u;
        source.associativeDwgImport = {};

        if (!converter.fileExport(output.string(), DRW::AC1027, binary,
                                  &source, false))
            return fail(std::string(
                "validated DWG SORTENTSTABLE receipt did not retry as DXF: ")
                + converter.extensionGraphFailureName() + ": "
                + converter.extensionGraphFailureDetail());
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.sortEntsTables.size() != 1u
            || readback.mBlock == nullptr || readback.mBlock->ent.size() != 1u)
            return fail("DWG-source SORTENTSTABLE projection did not re-import");
        const DRW_SortEntsTable& written = readback.sortEntsTables.front();
        const DRW_Entity* writtenLine = readback.mBlock->ent.front();
        const auto writtenDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [&written](const DRW_Dictionary& dictionary) {
                return dictionary.handle == written.parentHandle;
            });
        if (written.m_entityHandles != std::vector<std::uint32_t>{writtenLine->handle}
            || written.m_sortHandles != std::vector<std::uint32_t>{0x100u}
            || writtenDictionary == readback.dictionaries.end()
            || written.reactorHandles
                != std::vector<std::uint32_t>{writtenDictionary->handle})
            return fail("DWG null sort did not project to its source entity-handle key");
    }
    return true;
}

bool sortEntsAdapter(const std::filesystem::path& prefix) {
    const auto hexHandle = [](std::uint32_t handle) {
        std::array<char, 9> text{};
        const auto result = std::to_chars(text.data(),
                                          text.data() + text.size(), handle, 16);
        return result.ec == std::errc{}
            ? std::string(text.data(), result.ptr) : std::string{};
    };
    const auto makeRaw = [&hexHandle](const DRW_SortEntsTable& table) {
        DRW_RawDxfObject raw;
        raw.name = "SORTENTSTABLE";
        raw.handle = table.handle;
        raw.parentHandle = table.parentHandle;
        raw.groups = {{5, hexHandle(table.handle)},
            {330, hexHandle(table.parentHandle)},
            {100, std::string("AcDbSortentsTable")},
            {330, hexHandle(table.m_blockOwnerHandle)}};
        for (std::size_t index = 0;
             index < table.m_entityHandles.size(); ++index) {
            raw.groups.emplace_back(331,
                hexHandle(table.m_entityHandles[index]));
            raw.groups.emplace_back(
                5, hexHandle(table.m_sortHandles[index]));
        }
        return raw;
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            prefix.string() + "-" + encoding + ".dxf";
        dx_data source;
        dx_iface converter;
        converter.cData = &source;
        converter.currentBlock = source.mBlock;

        DRW_Block_Record modelSpace;
        modelSpace.handle = 0x500u;
        modelSpace.name = "*Model_Space";
        modelSpace.xDictHandle = 0x201u;
        source.blockRecords.push_back(modelSpace);

        DRW_Line line;
        line.handle = 0x100u;
        line.parentHandle = 0x500u;
        line.layer = "0";
        line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line.secPoint = DRW_Coord(3.0, 4.0, 0.0);
        converter.addLine(line);

        DRW_Dictionary extension;
        extension.handle = 0x201u;
        extension.parentHandle = 0x500u;
        extension.m_entries.push_back({"ACAD_SORTENTS", 0x300u});
        source.dictionaries.push_back(extension);

        DRW_SortEntsTable table;
        table.handle = 0x300u;
        table.parentHandle = 0x201u;
        table.m_blockOwnerHandle = 0x500u;
        table.m_entityHandles = {0x100u, 0x100u};
        table.m_sortHandles = {0u, 1u};
        source.sortEntsTables.push_back(table);
        source.rawSortEntsTables.push_back(makeRaw(table));

        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "existing destination";
        }
        source.sortEntsTables.front().m_sortHandles[1] = 1u;
        if (converter.fileExport(output.string(), DRW::AC1027, binary,
                                 &source, false))
            return fail("conflicting duplicate SORTENTSTABLE target was accepted");
        std::ifstream preserved(output, std::ios::binary);
        const std::string preservedContents{
            std::istreambuf_iterator<char>(preserved),
            std::istreambuf_iterator<char>()};
        if (preservedContents != "existing destination")
            return fail("rejected SORTENTSTABLE graph replaced the destination");
        // The conflicting pair is corrected on the same adapter instance and
        // output path, proving rejected attempts preserve retryability.
        source.sortEntsTables.front().m_sortHandles[1] = 0u;
        source.rawSortEntsTables.front() = makeRaw(source.sortEntsTables.front());
        source.dictionaries.front().m_entries.push_back(
            {"ACAD_SORTENTS_ALIAS", source.sortEntsTables.front().handle});
        {
            std::ofstream sentinel(output,
                                   std::ios::binary | std::ios::trunc);
            sentinel << "existing destination";
            if (!sentinel)
                return fail("could not seed aliased SORTENTSTABLE destination");
        }
        if (converter.fileExport(output.string(), DRW::AC1027, binary,
                                 &source, false))
            return fail("SORTENTSTABLE writer accepted an alias entry in its owner dictionary");
        {
            std::ifstream preserved(output, std::ios::binary);
            const std::string preservedContents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            if (preservedContents != "existing destination")
                return fail("aliased SORTENTSTABLE refusal replaced the destination");
        }
        source.dictionaries.front().m_entries.pop_back();
        source.dictionaries.front().m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x202u});
        DRW_Dictionary associativeSubdictionary;
        associativeSubdictionary.handle = 0x202u;
        associativeSubdictionary.parentHandle = 0x201u;
        associativeSubdictionary.reactorHandles = {0x201u};
        associativeSubdictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x400u});
        source.dictionaries.push_back(associativeSubdictionary);
        {
            std::ofstream sentinel(output,
                                   std::ios::binary | std::ios::trunc);
            sentinel << "existing destination";
            if (!sentinel)
                return fail("could not seed unresolved association destination");
        }
        if (converter.fileExport(output.string(), DRW::AC1027, binary,
                                 &source, false))
            return fail("SORTENTSTABLE exported with an unresolved associative sibling");
        {
            std::ifstream preserved(output, std::ios::binary);
            const std::string preservedContents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            if (preservedContents != "existing destination")
                return fail("unresolved associative refusal replaced the destination");
        }
        source.dictionaries.pop_back();
        source.dictionaries.front().m_entries.pop_back();
        if (!converter.fileExport(output.string(), DRW::AC1027, binary,
                                  &source, false))
            return fail("corrected SORTENTSTABLE graph could not retry after sibling refusal");

        dx_data readback;
        dx_iface reader;
        const bool imported = reader.fileImport(output.string(), &readback, false);
        if (!imported || readback.sortEntsTables.size() != 1u
            || readback.dictionaries.size() < 2u
            || readback.mBlock->ent.size() != 1u) {
            std::cerr << "sort import=" << imported
                      << " error=" << static_cast<int>(readback.dxfReadOutcome.error)
                      << " sort=" << readback.sortEntsTables.size()
                      << " dictionaries=" << readback.dictionaries.size()
                      << " entities=" << (readback.mBlock != nullptr
                          ? readback.mBlock->ent.size() : 0u) << '\n';
            return fail("SORTENTSTABLE output did not re-import as a closed graph");
        }
        const DRW_SortEntsTable& written = readback.sortEntsTables.front();
        const DRW_Entity* writtenLine = readback.mBlock->ent.front();
        const auto owner = std::find_if(readback.blockRecords.begin(),
            readback.blockRecords.end(), [](const DRW_Block_Record& record) {
                return record.name == "*Model_Space";
            });
        const auto dictionary = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [&written](const DRW_Dictionary& item) {
                return item.handle == written.parentHandle;
            });
        if (dictionary == readback.dictionaries.end())
            return fail("SORTENTSTABLE parent dictionary was not re-imported");
        const DRW_Dictionary& writtenDictionary = *dictionary;
        if (written.m_entityHandles != std::vector<std::uint32_t>{writtenLine->handle,
                                                                  writtenLine->handle}
            || written.m_sortHandles != std::vector<std::uint32_t>{0u, 0u}
            || written.m_blockOwnerHandle != 0x1Fu
            || owner == readback.blockRecords.end()
            || owner->xDictHandle != writtenDictionary.handle
            || writtenDictionary.parentHandle != owner->handle
            || writtenDictionary.m_entries.size() != 1u
            || writtenDictionary.m_entries.front().m_name != "ACAD_SORTENTS"
            || writtenDictionary.m_entries.front().m_handle != written.handle)
        {
            std::cerr << "SORT graph emitted: entity=" << writtenLine->handle
                      << " targets=" << written.m_entityHandles.size()
                      << " key-count=" << written.m_sortHandles.size()
                      << " block-owner=" << written.m_blockOwnerHandle
                      << " record=" << (owner == readback.blockRecords.end()
                          ? 0u : owner->handle)
                      << " record-xdict=" << (owner == readback.blockRecords.end()
                          ? 0u : owner->xDictHandle)
                      << " dictionary=" << writtenDictionary.handle
                      << " dictionary-owner=" << writtenDictionary.parentHandle
                      << " dictionary-entries=" << writtenDictionary.m_entries.size()
                      << " table=" << written.handle << '\n';
            return fail("SORTENTSTABLE identities, zero keys, or reciprocal owners changed");
        }
    }

    if (!sortEntsNamedBlockProfiles(prefix, makeRaw)) return false;
    if (!sortEntsDwgSourceProfiles(prefix)) return false;
    return true;
}

} // namespace

bool groupAdapterRoundTrip() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path();
    const auto groupMembersResolve = [](const dx_data& data,
                                        const DRW_Group& group) {
        if (data.mBlock == nullptr || group.m_entityHandles.empty()
            || group.m_entityHandles.size() != data.mBlock->ent.size())
            return false;
        std::set<std::uint32_t> members;
        std::size_t index = 0u;
        for (const DRW_Entity* entity : data.mBlock->ent) {
            if (entity == nullptr || entity->handle == DRW::NoHandle
                || group.m_entityHandles[index] != entity->handle
                || !members.insert(group.m_entityHandles[index]).second)
                return false;
            ++index;
        }
        return true;
    };
    for (const bool binary : {false, true}) {
        const std::string suffix = std::to_string(nonce)
            + (binary ? "-binary" : "-ascii");
        const auto firstPath = directory / ("libdxfrw-group-" + suffix + ".dxf");
        const auto secondPath = directory / ("libdxfrw-group-roundtrip-"
                                              + suffix + ".dxf");
        const auto invalidPath = directory / ("libdxfrw-group-invalid-"
                                               + suffix + ".dxf");
        struct Cleanup {
            std::filesystem::path first;
            std::filesystem::path second;
            std::filesystem::path invalid;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(first, ignored);
                std::filesystem::remove(second, ignored);
                std::filesystem::remove(invalid, ignored);
            }
        } cleanup{firstPath, secondPath, invalidPath};

        dx_data source;
        constexpr std::size_t memberCount = 6u;
        std::vector<std::uint32_t> memberHandles;
        memberHandles.reserve(memberCount);
        for (std::size_t index = 0; index < memberCount; ++index) {
            auto* line = new DRW_Line();
            line->handle = static_cast<std::uint32_t>(0x100u + index);
            line->basePoint = DRW_Coord(static_cast<double>(index), 2.0, 0.0);
            line->secPoint = DRW_Coord(static_cast<double>(index) + 3.0,
                                       6.0, 0.0);
            source.mBlock->ent.push_back(line);
            memberHandles.push_back(line->handle);
        }
        DRW_Group group;
        group.handle = 0x200u;
        group.name = "ROUNDTRIP_GROUP";
        group.m_description = "generated adapter GROUP control";
        group.m_entityHandles = memberHandles;
        source.groups.push_back(group);
        const char* sourceDescriptionStorage =
            source.groups.front().m_description.data();
        const std::uint32_t* sourceMemberStorage =
            source.groups.front().m_entityHandles.data();

        dx_iface writer;
        if (!writer.fileExport(firstPath.string(), DRW::AC1032, binary,
                               &source, false, true))
            return fail("complete typed GROUP graph did not export");
        if (source.groups.size() != 1u
            || source.groups.front().m_description.data()
                != sourceDescriptionStorage
            || source.groups.front().m_entityHandles.data()
                != sourceMemberStorage)
            return fail("GROUP write transfer did not restore adapter-owned nested storage");

        dx_data imported;
        dx_iface reader;
        if (!reader.fileImport(firstPath.string(), &imported, false)
            || imported.groups.size() != 1u
            || imported.groupCaptureFailed
            || imported.groupNameResolutionFailed
            || imported.mBlock == nullptr)
            return fail("GROUP callback or ACAD_GROUP name resolution failed");
        const DRW_Group& importedGroup = imported.groups.front();
        if (importedGroup.name != group.name
            || importedGroup.m_description != group.m_description
            || importedGroup.m_entityHandles.size() != memberCount
            || imported.mBlock->ent.size() != memberCount
            || !groupMembersResolve(imported, importedGroup))
            return fail("GROUP name, description, or ordered 340 member edges changed on import");

        const auto groupRootEntry = std::find_if(
            imported.namedObjectDictionary.m_entries.begin(),
            imported.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_GROUP";
            });
        const std::size_t groupRootEntryCount =
            static_cast<std::size_t>(std::count_if(
                imported.namedObjectDictionary.m_entries.begin(),
                imported.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_GROUP";
                }));
        const auto groupDictionary = groupRootEntry
                == imported.namedObjectDictionary.m_entries.end()
            ? imported.dictionaries.end()
            : std::find_if(imported.dictionaries.begin(),
                imported.dictionaries.end(), [&imported, &groupRootEntry](
                    const DRW_Dictionary& dictionary) {
                    return dictionary.handle == groupRootEntry->m_handle
                        && dictionary.parentHandle
                            == imported.namedObjectDictionary.handle;
                });
        if (groupRootEntryCount != 1u
            || imported.namedObjectDictionary.parentHandle != 0u
            || groupDictionary == imported.dictionaries.end()
            || importedGroup.parentHandle != groupDictionary->handle
            || std::count_if(groupDictionary->m_entries.begin(),
                groupDictionary->m_entries.end(), [&importedGroup](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == importedGroup.name
                        && entry.m_handle == importedGroup.handle;
                }) != 1u)
            return fail("GROUP root/key/owner identity did not resolve through ACAD_GROUP");

        std::vector<std::pair<std::string, std::string>> objectRecordOrder;
        if (!readDxfObjectsRecordOrder(firstPath, binary, objectRecordOrder)
            || objectRecordOrder.empty()
            || objectRecordOrder.front().first != "DICTIONARY"
            || objectRecordOrder.front().second
                != std::to_string(imported.namedObjectDictionary.handle))
            return fail("GROUP output did not emit the actual NOD first");
        std::set<std::string> emittedGroupObjectHandles;
        for (const auto& record : objectRecordOrder) {
            if (record.second.empty()
                || !emittedGroupObjectHandles.insert(record.second).second)
                return fail("GROUP output has a missing or duplicate OBJECTS handle");
        }
        const auto recordIndex = [&objectRecordOrder](
                const char* recordName, std::uint32_t handle) {
            const std::string handleText = std::to_string(handle);
            const auto found = std::find_if(objectRecordOrder.begin(),
                objectRecordOrder.end(), [&recordName, &handleText](
                    const auto& record) {
                    return record.first == recordName
                        && record.second == handleText;
                });
            return found == objectRecordOrder.end()
                ? objectRecordOrder.size()
                : static_cast<std::size_t>(found - objectRecordOrder.begin());
        };
        const std::size_t groupDictionaryIndex = recordIndex(
            "DICTIONARY", groupDictionary->handle);
        const std::size_t groupRecordIndex = recordIndex(
            "GROUP", importedGroup.handle);
        if (groupDictionaryIndex == objectRecordOrder.size()
            || groupRecordIndex == objectRecordOrder.size()
            || groupDictionaryIndex >= groupRecordIndex)
            return fail("GROUP was emitted before its owning ACAD_GROUP dictionary");

        dx_iface roundtripWriter;
        if (!roundtripWriter.fileExport(secondPath.string(), DRW::AC1032,
                                        binary, &imported, false, true))
            return fail("resolved imported GROUP graph did not re-export");
        dx_data roundtrip;
        dx_iface roundtripReader;
        if (!roundtripReader.fileImport(secondPath.string(), &roundtrip, false)
            || roundtrip.groups.size() != 1u
            || roundtrip.mBlock == nullptr
            || roundtrip.groups.front().name != group.name
            || roundtrip.groups.front().m_entityHandles.size() != memberCount
            || roundtrip.mBlock->ent.size() != memberCount
            || !groupMembersResolve(roundtrip, roundtrip.groups.front()))
            return fail("GROUP graph did not remain closed through a second round trip");

        const std::string destinationSentinel =
            "GROUP_DESTINATION_SENTINEL\n";
        const auto rejectWithoutReplacing = [&invalidPath,
                &destinationSentinel, binary](dx_data& candidate,
                                               const std::string& label) {
            {
                std::ofstream output(invalidPath, std::ios::binary
                    | std::ios::trunc);
                if (!output || !(output << destinationSentinel))
                    return fail("could not create GROUP refusal sentinel for "
                                + label);
            }
            dx_iface candidateWriter;
            if (candidateWriter.fileExport(invalidPath.string(),
                    DRW::AC1032, binary, &candidate, false, true))
                return fail("invalid GROUP " + label + " unexpectedly exported");
            std::ifstream input(invalidPath, std::ios::binary);
            const std::string actual{std::istreambuf_iterator<char>(input),
                                     std::istreambuf_iterator<char>()};
            if (input.bad() || actual != destinationSentinel)
                return fail("GROUP refusal replaced destination for " + label);
            return true;
        };

        const auto rejectConflictingGroupRootAndRetry =
            [&firstPath, &group, &groupDictionary, &invalidPath,
             &groupMembersResolve,
             &destinationSentinel, binary](const std::string& rootName,
                                            const std::string& label) {
                dx_data invalidCandidate;
                dx_iface invalidReader;
                if (!invalidReader.fileImport(firstPath.string(),
                        &invalidCandidate, false))
                    return fail("could not reload GROUP source for " + label);
                const std::uint32_t groupDictionaryHandle =
                    groupDictionary->handle;
                invalidCandidate.namedObjectDictionary.m_entries.push_back(
                    {rootName, groupDictionaryHandle});
                {
                    std::ofstream output(invalidPath,
                        std::ios::binary | std::ios::trunc);
                    if (!output || !(output << destinationSentinel))
                        return fail("could not seed GROUP root refusal for "
                                    + label);
                }
                dx_iface retryWriter;
                if (retryWriter.fileExport(invalidPath.string(), DRW::AC1032,
                        binary, &invalidCandidate, false, true))
                    return fail("conflicting ACAD_GROUP root " + label
                                + " unexpectedly exported");
                {
                    std::ifstream input(invalidPath, std::ios::binary);
                    const std::string contents{
                        std::istreambuf_iterator<char>(input),
                        std::istreambuf_iterator<char>()};
                    if (input.bad() || contents != destinationSentinel)
                        return fail("conflicting ACAD_GROUP root " + label
                                    + " replaced the destination");
                }

                dx_data correctedSource;
                dx_iface correctedSourceReader;
                if (!correctedSourceReader.fileImport(firstPath.string(),
                        &correctedSource, false))
                    return fail("could not reload corrected GROUP source after "
                                + label);
                if (!retryWriter.fileExport(invalidPath.string(), DRW::AC1032,
                        binary, &correctedSource, false, true))
                    return fail("corrected ACAD_GROUP root did not retry after "
                                + label + ": "
                                + retryWriter.extensionGraphFailureDetail());
                dx_iface correctedReader;
                const std::size_t correctedRootCount =
                    static_cast<std::size_t>(std::count_if(
                        correctedSource.namedObjectDictionary.m_entries.begin(),
                        correctedSource.namedObjectDictionary.m_entries.end(),
                        [](const DRW_Dictionary::Entry& entry) {
                            return entry.m_name == "ACAD_GROUP";
                        }));
                dx_data correctedOutput;
                if (correctedRootCount != 1u
                    || !correctedReader.fileImport(invalidPath.string(),
                                                   &correctedOutput, false)
                    || correctedOutput.groups.size() != 1u
                    || correctedOutput.mBlock == nullptr
                    || correctedOutput.groups.front().name != group.name
                    || correctedOutput.groups.front().m_entityHandles.size()
                        != memberCount
                    || correctedOutput.mBlock->ent.size() != memberCount
                    || !groupMembersResolve(
                        correctedOutput, correctedOutput.groups.front()))
                {
                    std::cerr << "GROUP retry state: roots="
                              << correctedRootCount << " groups="
                              << correctedOutput.groups.size() << " entities="
                              << (correctedOutput.mBlock != nullptr
                                      ? correctedOutput.mBlock->ent.size() : 0u)
                              << " resolution-failed="
                              << correctedOutput.groupNameResolutionFailed
                              << '\n';
                    return fail("corrected ACAD_GROUP graph did not read back "
                                "after " + label);
                }
                return true;
            };

        if (!rejectConflictingGroupRootAndRetry("acad_group",
                "a case-folded duplicate root key")
            || !rejectConflictingGroupRootAndRetry("ACAD_GROUP_ALIAS",
                "an alias to the same dictionary"))
            return false;

        dx_data duplicateNames;
        DRW_Group duplicateNameA;
        duplicateNameA.handle = 0x500u;
        duplicateNameA.name = "CASE_COLLISION";
        DRW_Group duplicateNameB;
        duplicateNameB.handle = 0x501u;
        duplicateNameB.name = "case_collision";
        duplicateNames.groups.push_back(duplicateNameA);
        duplicateNames.groups.push_back(duplicateNameB);
        if (!rejectWithoutReplacing(duplicateNames,
                                    "case-folded duplicate names"))
            return false;

        dx_data duplicateMembers;
        auto* duplicateMemberLine = new DRW_Line();
        duplicateMemberLine->handle = 0x600u;
        duplicateMembers.mBlock->ent.push_back(duplicateMemberLine);
        DRW_Group duplicateMemberGroup;
        duplicateMemberGroup.handle = 0x601u;
        duplicateMemberGroup.name = "DUPLICATE_MEMBERS";
        duplicateMemberGroup.m_entityHandles = {
            duplicateMemberLine->handle, duplicateMemberLine->handle};
        duplicateMembers.groups.push_back(duplicateMemberGroup);
        if (!rejectWithoutReplacing(duplicateMembers,
                                    "duplicate member handles"))
            return false;

        dx_data unresolved;
        auto* unresolvedLine = new DRW_Line();
        unresolvedLine->handle = 0x300u;
        unresolved.mBlock->ent.push_back(unresolvedLine);
        DRW_Group invalidGroup;
        invalidGroup.handle = 0x400u;
        invalidGroup.name = "UNRESOLVED_GROUP";
        invalidGroup.m_entityHandles = {0xDEADu};
        unresolved.groups.push_back(invalidGroup);
        if (!rejectWithoutReplacing(unresolved,
                                    "missing member entity"))
            return false;

        if (!binary) {
            std::error_code copyError;
            if (!std::filesystem::copy_file(firstPath, invalidPath,
                    std::filesystem::copy_options::overwrite_existing,
                    copyError) || copyError)
                return fail("could not create malformed GROUP dictionary control");
            std::ifstream sourceFile(invalidPath, std::ios::binary);
            std::string malformed{std::istreambuf_iterator<char>(sourceFile),
                                  std::istreambuf_iterator<char>()};
            const std::string entryPrefix =
                "3\nROUNDTRIP_GROUP\n350\n";
            const std::size_t entry = malformed.find(entryPrefix);
            const std::size_t handleBegin = entry == std::string::npos
                ? std::string::npos : entry + entryPrefix.size();
            const std::size_t handleEnd = handleBegin == std::string::npos
                ? std::string::npos : malformed.find('\n', handleBegin);
            if (!sourceFile || sourceFile.bad()
                || handleEnd == std::string::npos)
                return fail("generated GROUP dictionary entry was not found");
            malformed.replace(handleBegin, handleEnd - handleBegin, "DEAD");
            {
                std::ofstream output(invalidPath, std::ios::binary
                    | std::ios::trunc);
                if (!output || !(output << malformed))
                    return fail("could not write malformed GROUP dictionary control");
            }
            dx_data malformedImport;
            dx_iface malformedReader;
            if (!malformedReader.fileImport(invalidPath.string(),
                    &malformedImport, false)
                || malformedImport.groups.size() != 1u
                || !malformedImport.groupNameResolutionFailed)
                return fail("unresolved ACAD_GROUP dictionary target was not recorded");
            if (!rejectWithoutReplacing(malformedImport,
                    "unresolved ACAD_GROUP dictionary target"))
                return false;
        }
    }
    return true;
}

bool generatedAc1021GroupReactorClosure(
        const std::filesystem::path& sourcePath) {
    dx_data source;
    dx_iface sourceReader;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021
        || source.groups.size() != 1u
        || source.groupCaptureFailed || source.groupNameResolutionFailed)
        return fail("generated AC1021 GROUP source did not import completely");
    DRW_Group& group = source.groups.front();
    if (group.parentHandle != DRW::DwgAcadGroupDictionaryHandle
        || group.reactorHandles
            != std::vector<std::uint32_t>{group.parentHandle}
        || group.m_entityHandles.size() != 1u)
        return fail("generated AC1021 GROUP owner/reactor/member profile changed");

    dx_iface planner;
    if (!DxIfaceExtensionGraphTestAccess::prepare(planner, source, true))
        return fail(std::string("valid AC1021 GROUP parent-reactor root was rejected: ")
            + planner.extensionGraphFailureDetail());
    group.reactorHandles.front() = 0xDEADu;
    if (DxIfaceExtensionGraphTestAccess::prepare(planner, source, true)
        || planner.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph)
        return fail("unresolved AC1021 GROUP reactor target was not rejected");
    group.reactorHandles.front() = group.parentHandle;
    if (!DxIfaceExtensionGraphTestAccess::prepare(planner, source, true)
        || planner.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::None)
        return fail(std::string("corrected AC1021 GROUP graph did not retry: ")
            + planner.extensionGraphFailureDetail());
    std::cout << "Generated AC1021 GROUP rooted parent-reactor closure passed; "
                 "unresolved target refused and same-planner retry succeeded.\n";
    return true;
}
