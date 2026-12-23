// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dwg_appdata.h"
#include "intern/dwgeedstaging.h"
#include "intern/dwgbufferw.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <new>
#include <type_traits>
#include <string>
#include <vector>

// Compatibility probes: these historically had external linkage despite
// not being declared in an installed header.
bool readDwgRepresentableTableAppDataHandle(const DRW_Variant&, int, std::uint32_t&);
bool hasOnlyRepresentedTableAppData(const DRW_TableEntry&);

namespace {
using Order = DRW::DwgEedLayerByteOrder;
constexpr std::uint32_t lineHandle = 0x130u;

// Force failure after values and app references have been published.
struct TestEedRef {
    std::size_t index;
    std::uint32_t handle;
};
struct TestLayerRef {
    std::size_t itemIndex;
    std::uint32_t handleRef;
};
struct TestEedChunk {
    std::uint32_t appHandle;
    std::vector<int> items;
    std::vector<TestLayerRef> layerRefs;
};
struct TestEedRefs : std::vector<TestEedRef> {
    bool fail{false};
    template <class Iterator>
    iterator insert(const_iterator where, Iterator first, Iterator last) {
        if (fail) throw std::bad_alloc();
        return std::vector<TestEedRef>::insert(where, first, last);
    }
};
struct TestRawEedValues : std::vector<int*> {
    ~TestRawEedValues() { for (auto* value : *this) delete value; }
};

template <class Pointer, class Values>
bool stagedEedControls(Values& values) {
    std::vector<TestEedChunk> chunks{{0x30u, {42, 43}, {{1u, 0x51u}}},
                                     {0x31u, {44}, {}}};
    std::vector<Pointer> staged;
    TestEedRefs appRefs, layerRefs, stagedApps, stagedLayers;
    appRefs.push_back({0u, 1u});
    layerRefs.push_back({0u, 2u});
    const auto make = [](auto&&... args) -> Pointer {
        if constexpr (sizeof...(args) == 2) {
            if constexpr (std::is_same_v<Pointer, std::unique_ptr<int>>)
                return std::make_unique<int>(1001);
            else return std::make_shared<int>(1001);
        } else {
            if constexpr (std::is_same_v<Pointer, std::unique_ptr<int>>)
                return std::make_unique<int>(std::forward<decltype(args)>(args)...);
            else return std::make_shared<int>(std::forward<decltype(args)>(args)...);
        }
    };
    if (!drw_detail::stageDwgEed(chunks, values.size(), staged, stagedApps, stagedLayers, make)
        || staged.size() != 5u || stagedApps.size() != 2u
        || stagedApps[0].index != 1u || stagedApps[1].index != 4u
        || stagedLayers.size() != 1u || stagedLayers[0].index != 3u
        || stagedLayers[0].handle != 0x51u) return false;
    // A failed raw publication transfers ownership, so stage again for retry.
    layerRefs.fail = true;
    if (drw_detail::publishDwgEed(values, staged, 10u, appRefs, stagedApps, layerRefs, stagedLayers)
        || values.size() != 1u || *values[0] != 7
        || appRefs.size() != 1u || layerRefs.size() != 1u) return false;
    staged.clear();
    stagedApps.clear();
    stagedLayers.clear();
    if (!drw_detail::stageDwgEed(chunks, values.size(), staged, stagedApps, stagedLayers, make))
        return false;
    layerRefs.fail = false;
    if (drw_detail::publishDwgEed(values, staged, 5u, appRefs, stagedApps, layerRefs, stagedLayers)
        || values.size() != 1u) return false;
    return drw_detail::publishDwgEed(values, staged, 6u, appRefs, stagedApps, layerRefs, stagedLayers)
        && values.size() == 6u && *values[5] == 44
        && appRefs.size() == 3u && layerRefs.size() == 2u;
}

bool stagedEedOwnershipControls() {
    std::vector<std::shared_ptr<int>> shared{std::make_shared<int>(7)};
    TestRawEedValues raw;
    raw.push_back(new int(7));
    return stagedEedControls<std::shared_ptr<int>>(shared)
        && stagedEedControls<std::unique_ptr<int>>(raw);
}

bool hexChunkControls() {
    const std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
        DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    DRW_Variant app(1001, std::string("LC_TEST_POLYLINE_APP"));
    for (const auto version : versions) {
        for (const std::string& hex : {std::string("007FFF"), std::string("007fFf"),
                                       std::string(), std::string(510, '0')}) {
            const std::vector<std::uint8_t> bytes = hex.size() == 510
                ? std::vector<std::uint8_t>(255, 0)
                : hex.empty() ? std::vector<std::uint8_t>{}
                              : std::vector<std::uint8_t>{0, 0x7f, 0xff};
            DRW_Variant text(1004, hex), binary(1004, bytes);
            dwgBufferW fromText, fromBytes;
            if (!DRW_Entity::encodeDwgEed(version, {&app, &text}, {{0, 0x30}}, {}, 1252, fromText)
                || !DRW_Entity::encodeDwgEed(version, {&app, &binary}, {{0, 0x30}}, {}, 1252, fromBytes)
                || fromText.data() != fromBytes.data()) return false;
        }
        for (const std::string& hex : {std::string("0"), std::string("0G"),
                                       std::string(512, '0')}) {
            DRW_Variant text(1004, hex);
            dwgBufferW output;
            output.putRawChar8(0xa5);
            const auto before = output.data();
            if (DRW_Entity::encodeDwgEed(version, {&app, &text}, {{0, 0x30}}, {}, 1252, output)
                || output.data() != before) return false;
        }
        DRW_Variant wrong(1004, std::int32_t{7});
        dwgBufferW output;
        if (DRW_Entity::encodeDwgEed(version, {&app, &wrong}, {{0, 0x30}}, {}, 1252, output))
            return false;
    }
    return true;
}

class Writer final : public LC3CompatCheck, public DRW_DwgLegacyModelChainProvider,
                     public DRW_DwgDefaultPlotStyleProvider {
public:
    explicit Writer(dwgRW& output) : output_(output) {
        line.handle = lineHandle;
        line.basePoint = {1.0, 2.0, 3.0};
        line.secPoint = {4.0, 5.0, 6.0};
        line.extData.push_back(std::make_shared<DRW_Variant>(1001, std::string("ACAD")));
        line.extData.push_back(std::make_shared<DRW_Variant>(1003, std::string("0")));
        table.name = "EED_TABLE";
        table.extData.push_back(new DRW_Variant(1001, std::string("ACAD")));
        table.extData.push_back(new DRW_Variant(1003, std::string("0")));
    }
    std::vector<DRW_DwgLegacyModelChainEntry> dwgLegacyModelChain() const override {
        return {{lineHandle, DRW::LINE}};
    }
    void dwgDefaultPlotStyleGraphPlanned(std::uint32_t, std::uint32_t placeholder) override {
        table.plotStyleHandle.ref = placeholder;
    }
    void writeHeader(DRW_Header&) override {
        ++headerCalls;
        if (flipAtHeader) output_.setDwgWriteEedLayerByteOrder(Order::LegacyLittleEndian);
    }
    void writeLayers() override {
        tableAdded = output_.addLayer(&table);
        if (!tableAdded) output_.markDwgWriteFailure();
    }
    void writeEntities() override {
        emitted = output_.writeLine(&line);
        if (!emitted) output_.markDwgWriteFailure();
    }
    dwgRW& output_;
    DRW_Line line;
    DRW_Layer table;
    bool emitted{false};
    bool tableAdded{false};
    bool flipAtHeader{false};
    unsigned headerCalls{0};
};

class Reader final : public LC3CompatCheck {
public:
    void addLayer(const DRW_Layer& value) override {
        if (value.name != "EED_TABLE") return;
        ++tableCount;
        tableXrefRole = value.xrefBlockHandle.rawCode;
        for (const auto* item : value.extData) {
            if (item && item->code() == 1003 && item->content.s) {
                tableText = *item->content.s;
                tableRaw = item->rawDwgLayerReference();
                tableUnresolved = item->activeDwgLayerReference().has_value();
            }
        }
    }
    void addLine(const DRW_Line& value) override {
        if (value.handle != lineHandle) return;
        ++count;
        for (const auto& item : value.extData) {
            if (item && item->code() == 1003 && item->content.s) {
                text = *item->content.s;
                raw = item->rawDwgLayerReference();
                unresolved = item->activeDwgLayerReference().has_value();
            }
        }
    }
    std::string text, tableText;
    std::uint64_t raw{0}, tableRaw{0};
    unsigned count{0}, tableCount{0};
    unsigned tableXrefRole{255};
    bool unresolved{false}, tableUnresolved{false};
};

std::string bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool emit(const std::filesystem::path& path, Order order, bool flip = false,
          bool withEed = true, bool rawEed = false, bool named = false,
          bool retainCommon = false, bool representedAppData = false) {
    dwgRW output(path.string().c_str());
    // Force the named target past one-byte handles while leaving the fixed
    // default plot-style graph at 0x30/0x31.
    if (named) for (std::uint32_t h = 0x32u; h < 0x123u; ++h)
        if (!output.reserveHandle(h)) return false;
    if (!output.setDwgWriteEedLayerByteOrder(order)) return false;
    Writer writer(output);
    if (representedAppData) {
        const std::list<DRW_Variant> group{{102, std::string("ACAD_REACTORS")},
            {330, std::string("0")}, {102, std::string("}")}};
        writer.line.appData.push_back(group);
        writer.table.appData.push_back(group);
    }
    writer.flipAtHeader = flip;
    if (retainCommon) writer.table.setDwgCommonLinkTailValidated(true);
    if (named) {
        writer.line.extData[1]->addString(1003, "EED_TABLE");
        writer.table.extData[1]->addString(1003, "EED_TABLE");
    }
    if (!withEed) {
        writer.line.extData.clear();
        for (auto* value : writer.table.extData) delete value;
        writer.table.extData.clear();
    }
    if (rawEed) {
        writer.line.extData[1]->addString(1003, "102030405060708");
        writer.line.extData[1]->setDwgRawLayerReference(UINT64_C(0x0102030405060708), DRW::AC1015);
    }
    return output.write(&writer, DRW::AC1015, true) && writer.emitted && writer.tableAdded
        && writer.table.hasDwgCommonLinkTail() == retainCommon
        && writer.table.xrefBlockHandle.rawCode == 0u;
}

bool read(const std::filesystem::path& path, Order order, std::uint64_t raw,
          bool resolved, const std::string& name = "0", unsigned xrefRole = 255u) {
    dwgR input(path.string().c_str());
    if (!input.setDwgEedLayerByteOrder(order)) return false;
    Reader reader;
    if (!input.read(&reader, false) || reader.count != 1u || reader.raw != raw
        || reader.unresolved == resolved || (resolved && reader.text != name)
        || reader.tableCount != 1u
        || (xrefRole != 255u && reader.tableXrefRole != xrefRole)) return false;
    const bool rawReplay = raw == UINT64_C(0x0102030405060708);
    const auto expectedTable = rawReplay ? UINT64_C(0x1200000000000000) : raw;
    const bool tableResolved = rawReplay ? order == Order::BigEndian : resolved;
    return reader.tableRaw == expectedTable && reader.tableUnresolved != tableResolved
        && (!tableResolved || reader.tableText == name);
}

// The entity and table paths must apply the same 102-group policy without
// losing unsupported application data during conversion to a DWG record.
bool commonAppDataPolicyControls(const std::filesystem::path& path) {
    using Group = std::list<DRW_Variant>;
    using Groups = std::list<Group>;
    const auto text = [](int code, const char* value) {
        return DRW_Variant(code, std::string(value));
    };
    const Group reactors{text(102, "ACAD_REACTORS"), text(330, "abcd"),
                         text(330, "0"), text(102, "}")};
    const Group dictionary{text(102, "ACAD_XDICTIONARY"), text(360, "00000123"),
                           text(102, "}")};
    const auto check = [](const Groups& groups, const std::vector<std::uint32_t>& refs,
                          std::uint32_t xdict, bool expected) {
        DRW_Line line;
        DRW_Layer layer;
        line.appData = groups; line.reactorHandles = refs; line.xDictHandle = xdict;
        layer.appData = groups; layer.reactorHandles = refs; layer.xDictHandle = xdict;
        return dwgAppData::isRepresented(line.appData, line.reactorHandles, line.xDictHandle) == expected
            && dwgAppData::isRepresented(layer.appData, layer.reactorHandles, layer.xDictHandle) == expected;
    };
    if (!check({}, {0xABCDu}, 0u, true)
        || !check({reactors, dictionary}, {0xABCDu}, 0x123u, true)
        || !check({reactors, dictionary}, {0xABCEu}, 0x123u, false)
        || !check({reactors, dictionary}, {0xABCDu}, 0x124u, false)
        || !check({reactors, dictionary, dictionary}, {0xABCDu}, 0x123u, false)
        || !check({Group{text(102,"CUSTOM"), text(102,"}")}}, {}, 0u, false)
        || !check({Group{text(102,"ACAD_REACTORS"), text(330,"100000000"), text(102,"}")}}, {}, 0u, false)
        || !check({Group{text(102,"ACAD_REACTORS"), text(330,"12z"), text(102,"}")}}, {}, 0u, false)
        || !check({Group{text(102,"ACAD_REACTORS"), text(360,"12"), text(102,"}")}}, {}, 0u, false)
        || !check({Group{text(102,"ACAD_REACTORS"), text(330,"12")}}, {}, 0u, false)
        || !check({Group{text(102,"ACAD_REACTORS"), text(330,"12"), text(102,"}"), text(1,"extra")}}, {0x12u}, 0u, false)
        || !check({Group{text(102,"ACAD_REACTORS"), text(330,"000000000000000012"), text(102,"}")}}, {0x12u}, 0u, true))
        return false;

    // Keep the old externally linked helper's historical from_chars result:
    // a partial valid prefix is published even though the call fails.
    std::uint32_t legacy = 99u;
    if (readDwgRepresentableTableAppDataHandle(text(330, "12z"), 330, legacy)
        || legacy != 0x12u)
        return false;
    DRW_Layer legacyLayer;
    legacyLayer.appData = {reactors, dictionary};
    legacyLayer.reactorHandles = {0xABCDu};
    legacyLayer.xDictHandle = 0x123u;
    if (!hasOnlyRepresentedTableAppData(legacyLayer))
        return false;

    for (const bool entity : {true, false}) {
        dwgRW output(path.string().c_str());
        Writer writer(output);
        auto& groups = entity ? writer.line.appData : writer.table.appData;
        groups.push_back({text(102,"ACAD_REACTORS"), text(330,"12z"), text(102,"}")});
        const std::string sentinel = "DWG app-data destination preserved\n";
        { std::ofstream destination(path, std::ios::binary | std::ios::trunc); destination << sentinel; }
        if (output.write(&writer, DRW::AC1015, true) || bytes(path) != sentinel)
            return false;
        auto field = std::next(groups.front().begin());
        field->addString(330, "0");
        if (!output.write(&writer, DRW::AC1015, true) || !writer.emitted || !writer.tableAdded)
            return false;
    }
    return true;
}

bool controls(const std::filesystem::path& path) {
    const std::string sentinel = "DWG EED layer writer destination preserved\n";
    dwgRW output(path.string().c_str());
    Writer writer(output);
    if (output.dwgWriteEedLayerByteOrder() != Order::LegacyLittleEndian
        || output.setDwgWriteEedLayerByteOrder(static_cast<Order>(99))
        || !output.setDwgWriteEedLayerByteOrder(Order::BigEndian)) return false;
    { std::ofstream out(path, std::ios::binary | std::ios::trunc); out << sentinel; }
    if (output.write(&writer, DRW::AC1018, true) || bytes(path) != sentinel
        || writer.headerCalls != 0u) return false;
    writer.line.extData[1]->addString(1003, "MISSING_LAYER");
    if (output.write(&writer, DRW::AC1015, true) || bytes(path) != sentinel
        || writer.emitted || !writer.line.extData[1]->stringEquals("MISSING_LAYER")) return false;
    writer.line.extData[1]->addString(1003, "0");
    writer.flipAtHeader = true;
    if (!output.write(&writer, DRW::AC1015, true) || !writer.emitted
        || output.dwgWriteEedLayerByteOrder() != Order::LegacyLittleEndian
        || !read(path, Order::BigEndian, UINT64_C(0x1200000000000000), true)
        || !read(path, Order::LegacyLittleEndian, UINT64_C(0x1200000000000000), false)) return false;
    if (!emit(path, Order::LegacyLittleEndian)
        || !read(path, Order::LegacyLittleEndian, 0x12u, true)
        || !read(path, Order::BigEndian, 0x12u, false)) return false;
    if (!emit(path, Order::BigEndian, false, true, false, true)
        || !read(path, Order::BigEndian, UINT64_C(0x2501000000000000), true, "EED_TABLE")
        || !read(path, Order::LegacyLittleEndian, UINT64_C(0x2501000000000000), false)) return false;
    if (!emit(path, Order::BigEndian)
        || !read(path, Order::BigEndian, UINT64_C(0x1200000000000000), true, "0", DRW::DwgHardPointer)
        || !emit(path, Order::BigEndian, false, true, false, false, true)
        || !read(path, Order::BigEndian, UINT64_C(0x1200000000000000), true, "0", DRW::DwgHardPointer)) return false;
    // Raw replay carries physical bytes in little-endian integer order and
    // must not be reversed merely because new references select big-endian.
    if (!emit(path, Order::BigEndian, false, true, true)
        || !read(path, Order::LegacyLittleEndian, UINT64_C(0x0102030405060708), false)
        || !read(path, Order::BigEndian, UINT64_C(0x0102030405060708), false)) return false;
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--emit") {
        const std::string mode = argv[3];
        if (mode != "big" && mode != "little" && mode != "none" && mode != "raw" && mode != "named" && mode != "retained" && mode != "appdata") return 2;
        return emit(argv[2], (mode == "big" || mode == "raw" || mode == "named" || mode == "retained") ? Order::BigEndian : Order::LegacyLittleEndian,
                    false, mode != "none", mode == "raw", mode == "named", mode == "retained", mode == "appdata") ? 0 : 1;
    }
    if (argc != 1) return 2;
    const auto path = std::filesystem::temp_directory_path() /
        ("libdxfrw-eed-layer-writer-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dwg");
    struct Cleanup { std::filesystem::path path; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path, error);
    }} cleanup{path};
    if (!stagedEedOwnershipControls()) { std::cerr << "DWG EED staging controls failed\n"; return 1; }
    if (!hexChunkControls()) { std::cerr << "DWG hexadecimal EED controls failed\n"; return 1; }
    if (!commonAppDataPolicyControls(path)) { std::cerr << "DWG app-data policy controls failed\n"; return 1; }
    if (!controls(path)) { std::cerr << "DWG EED layer writer controls failed\n"; return 1; }
    return 0;
}
