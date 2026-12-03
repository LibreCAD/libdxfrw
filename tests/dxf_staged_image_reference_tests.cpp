// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_staged_output.h"
#include <array>
#include <chrono>
#include <cstring>
#include <limits>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using References = dxfRW::DxfImageOutputReferences;
struct Exporter : LC3CompatCheck {
    Exporter(dxfRW& output, DRW::Version version, unsigned polygonVertices)
        : output(output), version(version), polygonVertices(polygonVertices) {}
    dxfRW& output;
    DRW::Version version;
    unsigned polygonVertices;
    std::vector<References> references;
    std::vector<DRW_Image> imageFields;
    std::vector<DRW_ImageDef> definitionFields;
    std::vector<DRW_RawDxfObject> rawPlot;
    bool ok = false;
    void writeEntities() override {
        references.clear();
        imageFields.clear();
        definitionFields.clear();
        ok = true;
        for (unsigned i = 0; i != 2; ++i) {
            DRW_Image image;
            image.sizeu = 16;
            image.sizev = 12;
            image.secPoint = {1, 0, 0};
            image.vVector = {0, 1, 0};
            image.m_clipBoundaryType = i ? 1 : 2;
            image.clipPath = i ? std::vector<DRW_Coord>{{-0.5, -0.5, 0}, {15.5, 11.5, 0}}
                               : std::vector<DRW_Coord>{{1, 1, 0}, {12, 2, 0}, {7, 9, 0}};
            if (!i)
                for (unsigned j = 3; j < polygonVertices; ++j)
                    image.clipPath.push_back({static_cast<double>(j), static_cast<double>(j + 1), 0});
            auto* definition = output.writeImage(&image, i ? "second.png" : "first.png");
            if (!definition || definition->reactors.empty()) { ok = false; return; }
            const auto& pair = *definition->reactors.begin();
            definitionFields.push_back(*definition);
            imageFields.push_back(image);
            references.push_back({static_cast<std::uint32_t>(std::stoul(pair.second, nullptr, 16)),
                                  version == DRW::AC1014 ? 0u : DRW::DxfModelSpaceBlockRecordHandle, definition->handle,
                                  static_cast<std::uint32_t>(std::stoul(pair.first, nullptr, 16))});
        }
    }
    void writeObjects() override {
        for (auto& object : rawPlot) ok = output.writeRawDxfObject(&object) && ok;
    }
    bool finalizeDxfWrite() override { return ok; }
};
struct Reader : LC3CompatCheck {
    std::vector<DRW_Image> images;
    void addImage(const DRW_Image* image) override { if (image) images.push_back(*image); }
};
std::string read(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), {}};
}
bool run(const std::filesystem::path& path, DRW::Version version, bool binary,
         dxfRW::DxfCompatibilityProfile profile, unsigned polygonVertices = 3) {
    dxfRW writer(path.string().c_str());
    writer.setDxfCompatibilityProfile(profile);
    Exporter adapter(writer, version, polygonVertices);
    if (version >= DRW::AC1015) {
        DRW_RawDxfObject dictionary, placeholder;
        dictionary.name = "ACDBDICTIONARYWDFLT"; dictionary.handle = 0xA0u;
        dictionary.parentHandle = 0xCu; dictionary.m_version = version;
        dictionary.groups.emplace_back(5, std::string("A0"));
        dictionary.groups.emplace_back(330, std::string("C"));
        dictionary.groups.emplace_back(100, std::string("AcDbDictionary"));
        dictionary.groups.emplace_back(281, 1);
        dictionary.groups.emplace_back(3, std::string("Normal"));
        dictionary.groups.emplace_back(350, std::string("A1"));
        dictionary.groups.emplace_back(100, std::string("AcDbDictionaryWithDefault"));
        dictionary.groups.emplace_back(340, std::string("A1"));
        placeholder.name = "ACDBPLACEHOLDER"; placeholder.handle = 0xA1u;
        placeholder.parentHandle = 0xA0u; placeholder.m_version = version;
        placeholder.groups.emplace_back(5, std::string("A1"));
        placeholder.groups.emplace_back(330, std::string("A0"));
        adapter.rawPlot = {dictionary, placeholder};
        writer.setRootDictEntries({{"ACAD_PLOTSTYLENAME", "A0"}});
    }
    unsigned mode = 0;
    if (!writer.setDxfEntitySectionsWriteInspector([&](const auto& view, std::string_view section) {
        auto expected = section == "ENTITIES" ? adapter.references : std::vector<References>{};
        if (section == "ENTITIES")
            for (std::size_t i = 0; i < expected.size(); ++i) {
                expected[i].scalarFields = &adapter.imageFields[i];
                expected[i].canonicalCommon = version >= DRW::AC1015;
            }
        auto changedImage = section == "ENTITIES" ? adapter.imageFields.front() : DRW_Image{};
        if (section == "ENTITIES" && ((mode >= 26 && mode <= 34) || (mode >= 52 && mode <= 55))) {
            if (mode == 26) ++changedImage.m_classVersion;
            if (mode == 27) ++changedImage.basePoint.z;
            if (mode == 28) ++changedImage.secPoint.x;
            if (mode == 29) ++changedImage.vVector.y;
            if (mode == 30) ++changedImage.sizeu;
            if (mode == 31) ++changedImage.brightness;
            if (mode == 32) ++changedImage.clipPath.front().x;
            if (mode == 33) changedImage.clipMode = !changedImage.clipMode;
            if (mode == 34) changedImage.clipPath.pop_back();
            if (mode == 52) ++changedImage.clipPath.back().y;
            if (mode == 53) changedImage.clipPath.resize(LIBDXFRW_DXF_STAGED_IMAGE_MAX_CLIP_VERTICES + 1u);
            if (mode == 54) changedImage.m_clipBoundaryType = 1;
            if (mode == 55) changedImage.clipPath.push_back({2, 3, 0});
            expected.front().scalarFields = &changedImage;
        }
        if (section == "ENTITIES" && mode == 1) ++expected.front().owner;
        if (section == "ENTITIES" && mode == 2) ++expected.front().definition;
        if (section == "ENTITIES" && mode == 3) ++expected.front().reactor;
        if (section == "ENTITIES" && mode == 4) expected.pop_back();
        if (section == "ENTITIES" && mode == 5) expected.push_back(expected.front());
        if (section == "ENTITIES" && mode == 7) {
            auto extra = expected.front(); extra.image = 0xFEEDu;
            expected.push_back(extra);
        }
        if (section == "ENTITIES" && (mode == 6 || mode == 8 || (mode >= 46 && mode <= 51))) {
            std::string changed(view.bytes);
            const auto profile = view.compatibilityProfile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
            dx_raster_output::Cursor cursor(changed, binary, profile);
            dx_raster_output::Token token;
            bool mutated = false;
            std::string firstHandle;
            while (!cursor.done()) {
                const auto start = cursor.position();
                if (!cursor.next(token)) return false;
                if (mode == 8 && token.code == 5 && firstHandle.empty()) {
                    firstHandle = token.text;
                    continue;
                }
                if (mode >= 46) {
                    if (mode == 51) {
                        if (token.code != 100 || token.text != "AcDbEntity") continue;
                        const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                        changed[offset] = 'X';
                        mutated = true;
                        break;
                    }
                    if (mode == 50) {
                        if (token.code != 370) continue;
                        if (binary) changed[start] ^= 1;
                        else {
                            const auto end = changed.find('\n', start);
                            const auto digit = changed.find('0', start);
                            if (end == std::string::npos || digit == std::string::npos || digit >= end) return false;
                            changed[digit] = '1';
                        }
                        mutated = true;
                        break;
                    }
                    const int target = mode == 46 ? 8 : mode == 47 ? 6 : mode == 48 ? 62 : 370;
                    if (token.code != target) continue;
                    if (token.type == dx_raster_output::Kind::Text && !token.text.empty()) {
                        const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                        changed[offset] = 'X';
                    } else if (binary) {
                        const auto offset = cursor.position() - 2u;
                        changed[offset] ^= 1;
                    } else {
                        const auto end = cursor.position();
                        auto pos = changed.rfind('\n', end - 2u);
                        if (pos == std::string::npos) return false;
                        while (++pos < end && (changed[pos] == ' ' || changed[pos] == '-')) {}
                        if (pos >= end) return false;
                        changed[pos] = changed[pos] == '1' ? '2' : '1';
                    }
                    mutated = true;
                    break;
                }
                if (token.text.empty()) continue;
                if ((mode == 6 && token.code != 340) ||
                    (mode == 8 && (token.code != 5 || token.text.size() != firstHandle.size()))) continue;
                const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                if (mode == 6) changed[offset] = changed[offset] == 'A' ? 'B' : 'A';
                else changed.replace(offset, token.text.size(), firstHandle);
                mutated = true;
                break;
            }
            if (!mutated) return false;
            auto altered = view;
            altered.bytes = changed;
            return writer.inspectDxfImageOutputReferences(altered, expected);
        }
        const bool valid = writer.inspectDxfImageOutputReferences(view, expected);
        if (!valid && mode == 0) {
            std::cerr << "inspection failed in " << section << " count=" << expected.size() << '\n';
        }
        return valid;
    })) return false;
    if (!writer.setDxfObjectsWriteInspector([&](const auto& view) {
        const auto dictionary = writer.dxfWriteImageDictionaryHandle();
        std::vector<dxfRW::DxfImageDefinitionOutputLinks> definitions;
        std::vector<dxfRW::DxfImageReactorOutputLinks> reactors;
        for (std::size_t i = 0; i < adapter.references.size(); ++i) {
            const auto& reference = adapter.references[i];
            definitions.push_back({reference.definition, version == DRW::AC1014 ? 0u : dictionary,
                                   {reference.reactor}, &adapter.definitionFields[i]});
            reactors.push_back({reference.reactor, reference.image});
        }
        auto changedFields = adapter.definitionFields.front();
        if (mode == 16) { changedFields.u += 1; definitions.front().scalarFields = &changedFields; }
        if (mode == 18) { changedFields.name = "unsafe\\path"; definitions.front().scalarFields = &changedFields; }
        if (mode >= 19 && mode <= 24) {
            if (mode == 19) ++changedFields.imgVersion;
            if (mode == 20) ++changedFields.v;
            if (mode == 21) ++changedFields.up;
            if (mode == 22) ++changedFields.vp;
            if (mode == 23) changedFields.loaded = 1 - changedFields.loaded;
            if (mode == 24) ++changedFields.resolution;
            definitions.front().scalarFields = &changedFields;
        }
        if (mode == 9) ++definitions.front().owner;
        if (mode == 10) ++reactors.front().image;
        if (mode == 11) definitions.pop_back();
        if (mode == 12) definitions.front().reactors.clear();
        if (mode == 13) reactors.push_back(reactors.front());
        if (mode == 14 || mode == 15 || mode == 17 || mode == 25) {
            std::string changed(view.bytes);
            const auto profile = view.compatibilityProfile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
            dx_raster_output::Cursor cursor(changed, binary, profile);
            dx_raster_output::Token token;
            std::string name;
            bool inReactors = false, mutated = false;
            while (!cursor.done()) {
                const auto start = cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code == 0) { name = token.text; inReactors = false; }
                else if (token.code == 102 && name == "IMAGEDEF") {
                    if (token.text == "{ACAD_REACTORS") inReactors = true;
                    else if (token.text == "}") inReactors = false;
                } else if (mode == 14 && name == "IMAGEDEF_REACTOR" && token.code == 90) {
                    if (binary) changed[start + 2] = 3;
                    else {
                        auto pos = changed.find('\n', start);
                        if (pos == std::string::npos) return false;
                        ++pos;
                        while (pos < changed.size() && changed[pos] == ' ') ++pos;
                        if (pos == changed.size()) return false;
                        changed[pos] = '3';
                    }
                    mutated = true;
                    break;
                } else if (mode == 15 && name == "IMAGEDEF" && inReactors && token.code == 330 && !token.text.empty()) {
                    const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                    changed[offset] = changed[offset] == 'A' ? 'B' : 'A';
                    mutated = true;
                    break;
                } else if (mode == 17 && name == "IMAGEDEF" && token.code == 1 && !token.text.empty()) {
                    const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                    changed[offset] = changed[offset] == 'x' ? 'y' : 'x';
                    mutated = true;
                    break;
                } else if (mode == 25 && name == "IMAGEDEF" && token.code == 20) {
                    if (binary) changed[start] = 10;
                    else {
                        const auto end = changed.find('\n', start);
                        const auto digit = changed.find('2', start);
                        if (end == std::string::npos || digit == std::string::npos || digit >= end) return false;
                        changed[digit] = '1';
                    }
                    mutated = true;
                    break;
                }
            }
            if (!mutated) return false;
            auto altered = view;
            altered.bytes = changed;
            return writer.inspectDxfImageOutputObjects(altered, definitions, reactors);
        }
        bool valid = writer.inspectDxfImageOutputObjects(view, definitions, reactors);
        if (valid && version >= DRW::AC1015) {
            std::vector<dxfRW::DxfDictionaryOutputExpectation> root{{"ACAD_GROUP", 0xDu, 350}};
            const auto plot = writer.dxfWriteDefaultPlotStyleDictionaryHandle();
            if (plot) root.push_back({"ACAD_PLOTSTYLENAME", plot, 350});
            root.push_back({"ACAD_IMAGE_DICT", dictionary, 350});
            if (!adapter.rawPlot.empty()) root.push_back({"ACAD_PLOTSTYLENAME", 0xA0u, 350});
            std::vector<dxfRW::DxfDictionaryOutputExpectation> images{
                {"first", adapter.references[0].definition, 350},
                {"second", adapter.references[1].definition, 350}};
            if (mode == 35) ++root.back().target;
            if (mode == 36) ++images.front().target;
            if (mode == 37) images.pop_back();
            if (mode == 38) images.front().role = 360;
            if (mode == 41) images.front().name.assign(1025u, 'x');
            if (mode == 42) images.back().name = "FIRST";
            const int cloning = mode == 39 ? 2 : 1;
            if (mode == 56) {
                auto altered = view;
                altered.compatibilityProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                    ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy
                    : dxfRW::DxfCompatibilityProfile::StandaloneSafe;
                return writer.inspectDxfDictionaryOutput(altered, dictionary, 0xCu, 0, cloning, images);
            }
            const std::array<dx_standard_output::DictionaryOutputView, 2> dictionaries{{
                {0xCu, 0u, 0, 1, root}, {mode == 57 ? 0xCu : dictionary, 0xCu, 0, cloning, images}}};
            if (mode == 40) {
                std::string changed(view.bytes);
                const auto position = changed.find("first");
                if (position == std::string::npos) return false;
                changed[position] = 'x';
                auto altered = view;
                altered.bytes = changed;
                return dx_standard_output::inspectDictionaries(altered, dictionaries.data(), dictionaries.size());
            }
            valid = dx_standard_output::inspectDictionaries(view, dictionaries.data(), dictionaries.size());
            if (valid && mode == 0)
                valid = writer.inspectDxfDictionaryOutput(view, dictionary, 0xCu, 0, cloning, images);
            if (valid && !adapter.rawPlot.empty()) {
                auto changedPlot = adapter.rawPlot;
                if (mode == 43) changedPlot.front().groups[3] = DRW_Variant(281, 2);
                std::vector<const DRW_RawDxfObject*> expectedPlot{&changedPlot[0], &changedPlot[1]};
                if (mode == 44 || mode == 45) {
                    std::string changed(view.bytes);
                    const auto position = changed.find(mode == 44 ? "Normal" : "ACDBDICTIONARYWDFLT");
                    if (position == std::string::npos) return false;
                    changed[position] = 'X';
                    auto altered = view;
                    altered.bytes = changed;
                    return writer.inspectDxfRawObjectRecords(altered, expectedPlot);
                }
                valid = writer.inspectDxfRawObjectRecords(view, expectedPlot);
            }
        }
        if (!valid && mode == 0) std::cerr << "IMAGE object inspection failed\n";
        return valid;
    })) return false;
    if (!writer.write(&adapter, version, binary) || !adapter.ok || adapter.references.size() != 2u) {
        std::cerr << "baseline write failed, ok=" << adapter.ok << " references=" << adapter.references.size() << '\n';
        return false;
    }
    for (mode = 1; mode <= 57; ++mode) {
        if (mode == 33 && version < DRW::AC1024) continue;
        if (((mode >= 35 && mode <= 51) || mode >= 56) && version < DRW::AC1015) continue;
        { std::ofstream destination(path, std::ios::binary | std::ios::trunc); destination << "sentinel"; }
        if (writer.write(&adapter, version, binary) || read(path) != "sentinel") {
            std::cerr << "refusal failed, mode=" << mode << '\n'; return false;
        }
    }
    mode = 0;
    if (!writer.write(&adapter, version, binary) || !adapter.ok) { std::cerr << "retry failed\n"; return false; }
    Reader reader;
    dxfRW input(path.string().c_str());
    input.setDxfCompatibilityProfile(profile);
    if (!input.read(&reader, false) || reader.images.size() != 2u) { std::cerr << "readback failed: " << reader.images.size() << '\n'; return false; }
    for (std::size_t i = 0; i < reader.images.size(); ++i)
        if (reader.images[i].handle != adapter.references[i].image ||
            reader.images[i].ref != adapter.references[i].definition ||
            reader.images[i].m_imageDefReactorHandle != adapter.references[i].reactor ||
            reader.images[i].m_clipBoundaryType != adapter.imageFields[i].m_clipBoundaryType ||
            reader.images[i].clipPath.size() != adapter.imageFields[i].clipPath.size()) return false;
    for (std::size_t i = 0; i < reader.images.size(); ++i)
        for (std::size_t j = 0; j < reader.images[i].clipPath.size(); ++j)
            if (reader.images[i].clipPath[j].x != adapter.imageFields[i].clipPath[j].x ||
                reader.images[i].clipPath[j].y != adapter.imageFields[i].clipPath[j].y) return false;
    return true;
}

bool runLayoutReferences(const std::filesystem::path& path, DRW::Version version,
                         bool binary, bool sourceProfile = false) {
    struct LayoutAdapter : LC3CompatCheck, DRW_DxfFixedPaperSpaceWriter {
        dxfRW& writer;
        bool ok = true;
        unsigned failure = 0;
        bool sourceProfile;
        LayoutAdapter(dxfRW& writer, bool sourceProfile) : writer(writer), sourceProfile(sourceProfile) {}
        bool writeDxfFixedPaperSpaceContents() override {
            DRW_Line line; line.basePoint = {2, 3, 0}; line.secPoint = {7, 11, 0};
            if (!writer.writeLine(&line)) return false;
            if (failure == 1) return false;
            if (failure == 2) { DRW_Block nested; nested.name = "BAD"; writer.writeBlock(&nested); }
            if (failure == 3) writer.writeBlockEnd();
            if (failure == 4) writer.writeBlockRecord("BAD");
            if (failure == 5) throw std::runtime_error("paper callback failure");
            return true;
        }
        void writeBlockRecords() override { ok = writer.writeBlockRecord("*Paper_Space0") && ok; }
        void writeBlocks() override {
            DRW_Block block; block.name = "*Paper_Space0";
            ok = writer.writeBlock(&block) && ok;
        }
        void writeObjects() override {
            for (unsigned i = 0; i < 3; ++i) {
                DRW_Layout layout; layout.handle = 0x901u + i; layout.parentHandle = 0x900u;
                layout.name = i == 0 ? "Model" : i == 1 ? "Layout1" : "Layout2";
                layout.tabOrder = static_cast<int>(i);
                layout.paperSpaceBlockRecordHandle.ref = 0xA01u + i;
                if (sourceProfile) layout.reactorHandles.push_back(0x900u);
                ok = writer.writeLayout(&layout) && ok;
            }
        }
        bool finalizeDxfWrite() override {
            const auto extra = writer.getBlockRecordHandleToWrite("*Paper_Space0");
            return ok && writer.dxfWriteRecordHasIdentity(0x900u, "DICTIONARY", "OBJECTS") &&
                writer.dxfWriteRecordHasOwner(0x900u, 0xCu) &&
                writer.dxfWriteRecordHasIdentity(0x903u, "LAYOUT", "OBJECTS") &&
                writer.dxfWriteRecordHasOwner(0x903u, 0x900u) &&
                writer.dxfWriteRecordHasIdentity(extra, "BLOCK_RECORD", "TABLES");
        }
    };
    dxfRW writer(path.string().c_str());
    LayoutAdapter adapter(writer, sourceProfile);
    writer.setDxfWriteRecordInventoryEnabled(true);
    for (std::uint32_t handle = 0x900u; handle <= 0x903u; ++handle)
        if (!writer.reserveHandle(handle)) return false;
    DRW_Dictionary dictionary;
    dictionary.handle = 0x900u; dictionary.parentHandle = 0xCu;
    dictionary.hardOwner = sourceProfile ? 0 : 1;
    dictionary.cloning = sourceProfile ? 0 : 1;
    dictionary.m_entries = {{"Model", 0x901u}, {"Layout1", 0x902u}, {"Layout2", 0x903u}};
    writer.setRootDictEntries({{"ACAD_LAYOUT", "900"}});
    writer.setNamedDictObjects({dictionary});
    std::vector<DRW_Block_Record> records;
    for (unsigned i = 0; i < 3; ++i) {
        DRW_Block_Record block; block.handle = 0xA01u + i; block.layoutHandle = 0x901u + i;
        block.name = i == 0 ? "*Model_Space" : i == 1 ? "*Paper_Space" : "*Paper_Space0";
        records.push_back(block);
    }
    writer.setSourceBlockRecords(records);
    unsigned mode = 0;
    const auto links = [&] {
        return std::vector<dxfRW::DxfLayoutOutputLinks>{
            {"Model", "*Model_Space", 0x901u, 0x1Fu, 0},
            {"Layout1", "*Paper_Space", 0x902u, 0x1Eu, 1},
            {"Layout2", "*Paper_Space0", 0x903u,
             writer.getBlockRecordHandleToWrite("*Paper_Space0"), 2}};
    };
    if (!writer.setDxfTablesWriteInspector([&](const auto& view) {
        auto expected = links();
        if (mode == 1) ++expected.front().layout;
        if (mode == 2) ++expected.back().blockRecord;
        if (mode == 3) expected.back().blockName = "OTHER";
        if (mode == 6) expected.pop_back();
        if (mode == 7) expected.push_back(expected.front());
        if (mode == 10) {
            std::string changed(view.bytes);
            dx_raster_output::Cursor cursor(changed, binary, dx_raster_output::Profile::StandaloneSafe);
            dx_raster_output::Token token;
            bool block = false, altered = false;
            while (!cursor.done()) {
                if (!cursor.next(token)) return false;
                if (token.code == 0) block = token.text == "BLOCK_RECORD";
                else if (block && token.code == 340 && !token.text.empty()) {
                    const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                    changed[offset] = changed[offset] == '9' ? '8' : '9'; altered = true; break;
                }
            }
            if (!altered) return false;
            auto alteredView = view; alteredView.bytes = changed;
            return writer.inspectDxfLayoutBlockRecords(alteredView, expected);
        }
        return writer.inspectDxfLayoutBlockRecords(view, expected);
    })) return false;
    if (!writer.setDxfObjectsWriteInspector([&](const auto& view) {
        auto expected = links();
        if (mode == 4) ++expected.front().tabOrder;
        if (mode == 5) expected.front().name = "Other";
        const auto inspect = [&](const auto& current, std::uint32_t handle) {
            if (!sourceProfile) return writer.inspectDxfLayoutObjects(current, handle, expected);
            dxfRW::DxfLayoutObjectProfile selected;
            selected.dictionary = handle;
            selected.owner = 0xCu;
            selected.rootRole = mode == 17 ? 360 : 350;
            selected.hardOwner = mode == 18 ? 1 : 0;
            selected.cloning = mode == 19 ? 1 : 0;
            selected.allowApplicationGroups = mode != 16;
            for (const auto& link : expected)
                selected.entries.push_back({link.name, link.layout, mode == 20 ? 360 : 350});
            if (mode == 21) selected.entries.pop_back();
            return writer.inspectDxfSourceLayoutObjects(current, selected, expected);
        };
        if (mode == 8) return inspect(view, 0x999u);
        if (mode == 9) {
            std::string changed(view.bytes);
            dx_raster_output::Cursor cursor(changed, binary, dx_raster_output::Profile::StandaloneSafe);
            dx_raster_output::Token token;
            bool inLayout = false, body = false, altered = false;
            while (!cursor.done()) {
                if (!cursor.next(token)) return false;
                if (token.code == 0) { inLayout = token.text == "LAYOUT"; body = false; }
                else if (inLayout && token.code == 100 && token.text == "AcDbLayout") body = true;
                else if (inLayout && body && token.code == 330 && !token.text.empty()) {
                    const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                    changed[offset] = changed[offset] == '1' ? '2' : '1'; altered = true; break;
                }
            }
            if (!altered) return false;
            auto alteredView = view; alteredView.bytes = changed;
            return inspect(alteredView, 0x900u);
        }
        return inspect(view, 0x900u);
    })) return false;
    if (!writer.write(&adapter, version, binary)) return false;
    for (mode = 1; mode <= (sourceProfile ? 21u : 15u); ++mode) {
        adapter.failure = mode > 10 && mode <= 15 ? mode - 10 : 0;
        { std::ofstream output(path, std::ios::binary | std::ios::trunc); output << "layout sentinel"; }
        if (writer.write(&adapter, version, binary) || read(path) != "layout sentinel") {
            std::cerr << "layout refusal failed, mode=" << mode << '\n'; return false;
        }
    }
    mode = 0;
    adapter.failure = 0;
    if (!writer.write(&adapter, version, binary) || !adapter.ok) return false;
    struct LineReader : LC3CompatCheck {
        std::vector<DRW_Line> lines;
        void addLine(const DRW_Line& line) override { lines.push_back(line); }
    } reader;
    dxfRW input(path.string().c_str());
    return input.read(&reader, false) && reader.lines.size() == 1 &&
           reader.lines[0].parentHandle == DRW::DxfPaperSpaceBlockRecordHandle &&
           reader.lines[0].basePoint.x == 2 && reader.lines[0].basePoint.y == 3 &&
           reader.lines[0].secPoint.x == 7 && reader.lines[0].secPoint.y == 11;
}

bool runMaterialReferences(const std::filesystem::path& path, DRW::Version version,
                           bool binary, dxfRW::DxfCompatibilityProfile profile) {
    struct Lines : LC3CompatCheck {
        dxfRW& writer;
        bool ok = false;
        explicit Lines(dxfRW& output) : writer(output) {}
        void writeEntities() override {
            DRW_Line line;
            line.handle = 0x600u;
            line.material = 0xA1u;
            line.basePoint = {1, 2, 3};
            line.secPoint = {4, 5, 6};
            ok = writer.writeLine(&line);
            DRW_Line ordinary;
            ordinary.handle = 0x601u;
            ok = writer.writeLine(&ordinary) && ok;
        }
        bool finalizeDxfWrite() override { return ok; }
    };
    struct LineReader : LC3CompatCheck {
        std::vector<std::uint32_t> materials;
        void addLine(const DRW_Line& line) override { materials.push_back(line.material); }
    };
    dxfRW writer(path.string().c_str());
    writer.setDxfCompatibilityProfile(profile);
    writer.setHandleRemap({{0xA1u, 0xB1u}});
    Lines adapter(writer);
    unsigned mode = 0;
    bool mismatchedViewSeen = false;
    if (!writer.setDxfEntitySectionsWriteInspector([&](const auto& view, std::string_view section) {
        std::vector<dxfRW::DxfEntityMaterialReference> expected;
        if (section == "ENTITIES") {
            const auto* context = writer.getWritingContext();
            if (!context) return false;
            const auto entity = context->sourceHandleToMintedMap.find(0x600u);
            if (entity == context->sourceHandleToMintedMap.end()) return false;
            expected.push_back({entity->second, 0xB1u});
            if (mode == 1) ++expected.front().material;
            if (mode == 2) expected.clear();
            if (mode == 3) expected.push_back(expected.front());
            if (mode == 4) ++expected.front().entity;
            if (mode == 5 || mode >= 7) {
                std::string changed(view.bytes);
                const auto outputProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                    ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
                dx_raster_output::Cursor cursor(changed, binary, outputProfile);
                dx_raster_output::Token token;
                std::size_t commonAt = 0u, commonEnd = 0u, layerAt = 0u, referenceAt = 0u, referenceEnd = 0u;
                std::size_t entityEnd = changed.size();
                while (!cursor.done()) {
                    const auto at = cursor.position();
                    if (!cursor.next(token)) return false;
                    if (token.code == 0 && referenceEnd != 0u) { entityEnd = at; break; }
                    if (token.code == 100 && token.text == "AcDbEntity") {
                        commonAt = at;
                        commonEnd = cursor.position();
                    }
                    if (token.code == 8 && referenceEnd == 0u) layerAt = at;
                    if (token.code == 347 && referenceEnd == 0u) {
                        if (token.text.empty()) return false;
                        referenceAt = at;
                        referenceEnd = cursor.position();
                        if (mode == 5) {
                            const auto value = static_cast<std::size_t>(token.text.data() - changed.data());
                            changed[value] = changed[value] == 'B' ? 'C' : 'B';
                            break;
                        }
                    }
                }
                if (commonAt == 0u || layerAt <= commonAt || referenceAt <= layerAt || !referenceEnd) return false;
                const auto tag = [binary](int code, std::string_view value) {
                    if (!binary) return std::to_string(code) + "\n" + std::string(value) + "\n";
                    const std::string prefix{static_cast<char>(code & 0xFF), static_cast<char>(code >> 8)};
                    return prefix + std::string(value) + std::string(1u, '\0');
                };
                const auto material = changed.substr(referenceAt, referenceEnd - referenceAt);
                const auto xdata = tag(1001, "ACAD") + tag(1000, "tail");
                if (mode == 7) changed.insert(referenceAt, tag(100, "AcDbEntity"));
                if (mode == 8) changed.insert(referenceAt, xdata);
                if (mode == 9)
                    changed.replace(referenceAt, material.size(), tag(102, "{C3_SCOPE") + material + tag(102, "}"));
                if (mode == 10)
                    changed.insert(commonAt, tag(102, "{C3_SCOPE") + tag(330, "E1")
                                   + tag(347, "E2") + tag(100, "AcDbEntity") + tag(102, "}"));
                if (mode == 11 || mode == 13)
                    changed.insert(entityEnd, xdata + (!binary || mode == 13 ? tag(999, "comment") : ""));
                if (mode == 12) {
                    changed.erase(referenceAt, material.size());
                    changed.insert(layerAt, material);
                }
                if (mode == 14)
                    changed.insert(commonAt, tag(102, "{OUTER") + tag(330, "E1")
                                   + tag(102, "{INNER") + tag(1001, "application data")
                                   + tag(100, "AcDbEntity") + tag(347, "E2") + tag(102, "}")
                                   + tag(330, "E3") + tag(102, "}"));
                if (mode == 15) changed.erase(commonAt, commonEnd - commonAt);
                if (mode == 16) changed.insert(commonAt, tag(102, "{UNCLOSED"));
                if (mode == 17) changed.insert(entityEnd, tag(100, "AcDbEntity"));
                if (mode == 18)
                    changed.insert(entityEnd, xdata + tag(102, "{APP_AFTER_XDATA") + tag(102, "}"));
                auto altered = view;
                altered.bytes = changed;
                return writer.inspectDxfEntityMaterialReferences(altered, expected);
            }
            if (mode == 6) {
                mismatchedViewSeen = true;
                auto altered = view;
                altered.compatibilityProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                    ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy
                    : dxfRW::DxfCompatibilityProfile::StandaloneSafe;
                return writer.inspectDxfEntityMaterialReferences(altered, expected);
            }
        } else if (section != "BLOCKS") return false;
        return writer.inspectDxfEntityMaterialReferences(view, expected);
    })) return false;
    if (!writer.write(&adapter, version, binary)) return false;
    for (mode = 1; mode <= 18; ++mode) {
        { std::ofstream destination(path, std::ios::binary | std::ios::trunc); destination << "sentinel"; }
        const bool accepted = writer.write(&adapter, version, binary);
        const bool legal = (mode >= 10 && mode <= 12) || (mode == 13 && !binary) || mode == 14;
        if (accepted != legal || (!legal && read(path) != "sentinel")
            || (mode == 6 && !mismatchedViewSeen)) {
            std::cerr << "staged entity material scope check failed, mode=" << mode
                      << " binary=" << binary << " accepted=" << accepted << '\n';
            return false;
        }
    }
    mode = 0;
    if (!writer.write(&adapter, version, binary)) return false;
    LineReader reader;
    dxfRW input(path.string().c_str());
    input.setDxfCompatibilityProfile(profile);
    return input.read(&reader, false) && reader.materials.size() == 2u &&
           reader.materials[0] == 0xB1u && reader.materials[1] == DRW::MaterialByLayer;
}

bool runPlainLineOutput(const std::filesystem::path& path, bool binary,
                        dxfRW::DxfCompatibilityProfile profile, bool visible, double scale, int color,
                        const std::string& lineType) {
    struct Lines : LC3CompatCheck {
        dxfRW& writer;
        DRW_Line expected;
        bool ok = false;
        explicit Lines(dxfRW& output) : writer(output) {
            expected.handle = 0x600u;
            expected.lineType = "ByLayer";
            expected.basePoint = {1.25, -2.5, 0};
            expected.secPoint = {7.0, 11.0, 0};
        }
        void writeEntities() override {
            DRW_Line copy(expected);
            ok = writer.writeLine(&copy);
        }
        bool finalizeDxfWrite() override { return ok; }
    };
    struct LineReader : LC3CompatCheck {
        unsigned count = 0u;
        bool visible = false;
        double scale = 0.0;
        int color = 0;
        void addLine(const DRW_Line& line) override { ++count; visible = line.visible; scale = line.ltypeScale; color = line.color; }
    };
    dxfRW writer(path.string().c_str());
    writer.setDxfCompatibilityProfile(profile);
    Lines adapter(writer);
    adapter.expected.visible = visible;
    adapter.expected.ltypeScale = scale;
    adapter.expected.color = color;
    adapter.expected.lineType = lineType;
    unsigned mode = 0;
    if (!writer.setDxfEntitySectionsWriteInspector([&](const auto& view, std::string_view section) {
        if (section == "BLOCKS") return true;
        if (section != "ENTITIES") return false;
        const auto* context = writer.getWritingContext();
        if (!context) return false;
        const auto it = context->sourceHandleToMintedMap.find(0x600u);
        if (it == context->sourceHandleToMintedMap.end()) return false;
        auto expected = adapter.expected;
        auto owner = static_cast<std::uint32_t>(DRW::DxfModelSpaceBlockRecordHandle);
        if (mode == 1) expected.basePoint.x += 1;
        if (mode == 2) ++owner;
        if (mode == 3) expected.color = color == 1 ? 7 : 1;
        if (mode == 9) expected.basePoint.z = 1;
        if (mode == 10) expected.dataStorageHandle = 1;
        if (mode == 11) expected.setHasDataStorageBinaryData(true);
        if (mode == 12) expected.pendingAppIdResolutions.emplace_back();
        if (mode == 13) expected.setDwgAcDbColorHandle(true, 1);
        if (mode == 14) expected.dataStorageData.push_back(1);
        if (mode == 15) expected.lineType = lineType == "ByLayer" ? "ByBlock" : "ByLayer";
        if (mode == 18) expected.visible = !expected.visible;
        if (mode == 31) expected.ltypeScale = 0.0;
        if (mode == 32) expected.ltypeScale = -1.0;
        if (mode == 33) expected.ltypeScale = std::numeric_limits<double>::infinity();
        if (mode == 34) expected.ltypeScale = std::numeric_limits<double>::quiet_NaN();
        if (mode == 43) expected.color = -2;
        if (mode == 44) expected.color = -1;
        if (mode == 45) expected.color = 257;
        if (mode == 46) expected.color24 = 0;
        if (mode == 47) expected.colorName = "RED";
        if (mode == 52) expected.lineType = "DASHED";
        if (mode == 17) {
            auto altered = view;
            altered.compatibilityProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy
                : dxfRW::DxfCompatibilityProfile::StandaloneSafe;
            return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
        }
        if (mode < 4 || (mode >= 9 && mode <= 18 && mode != 16)
            || (mode >= 31 && mode <= 34) || (mode >= 43 && mode <= 47) || mode == 52)
            return writer.inspectDxfPlainLineOutput(view, it->second, owner, expected);
        std::string changed(view.bytes);
        const auto outputProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
        dx_raster_output::Cursor cursor(changed, binary, outputProfile);
        dx_raster_output::Token token;
        if (mode >= 48) {
            std::size_t field = 0u, fieldEnd = 0u, layer = 0u, geometry = 0u;
            while (!cursor.done()) {
                const auto at = cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code == 8) layer = at;
                if (token.code == 6) { field = at; fieldEnd = cursor.position(); }
                if (token.code == 100 && token.text == "AcDbLine") { geometry = cursor.position(); break; }
            }
            if (!layer || !field || field <= layer || fieldEnd >= geometry) return false;
            changed.erase(field, fieldEnd - field);
            geometry -= fieldEnd - field;
            const auto group = [binary](const std::string& value) {
                if (!binary) return "  6\n" + value + "\n";
                return std::string("\x06\x00", 2) + value + std::string(1, '\0');
            };
            const auto canonical = group(lineType);
            switch (mode) {
            case 48: changed.insert(layer, canonical + canonical); break;
            case 49: changed.insert(geometry, canonical); break;
            case 50: changed.insert(layer, group(lineType == "ByLayer" ? "bylayer"
                : lineType == "ByBlock" ? "byblock" : "continuous")); break;
            case 51: changed.insert(layer, group("DASHED")); break;
            default: return false;
            }
            auto altered = view;
            altered.bytes = changed;
            return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
        }
        if (mode >= 35) {
            std::size_t field = 0u, fieldEnd = 0u, layer = 0u, geometry = 0u;
            while (!cursor.done()) {
                const auto at = cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code == 8) layer = at;
                if (token.code == 62) { field = at; fieldEnd = cursor.position(); }
                if (token.code == 100 && token.text == "AcDbLine") {
                    geometry = cursor.position();
                    break;
                }
            }
            if (!layer || !field || field <= layer || fieldEnd >= geometry) return false;
            changed.erase(field, fieldEnd - field);
            geometry -= fieldEnd - field;
            const auto group = [binary](int value) {
                if (!binary) return " 62\n" + std::to_string(value) + "\n";
                return std::string{char(62), char(0), static_cast<char>(static_cast<unsigned>(value) & 0xffu),
                                   static_cast<char>((static_cast<unsigned>(value) >> 8) & 0xffu)};
            };
            const auto canonical = group(color);
            switch (mode) {
            case 35: changed.insert(layer, group(color == 1 ? 7 : 1)); break;
            case 36: break;
            case 37: changed.insert(layer, canonical + canonical); break;
            case 38: changed.insert(geometry, canonical); break;
            case 39: changed.insert(layer, canonical); break;
            case 40: changed.insert(layer, group(0)); break;
            case 41: changed.insert(layer, group(-1)); break;
            case 42: changed.insert(layer, group(257)); break;
            default: return false;
            }
            auto altered = view;
            altered.bytes = changed;
            return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
        }
        if (mode >= 25) {
            std::size_t field = 0u, fieldEnd = 0u, layer = 0u, geometry = 0u;
            while (!cursor.done()) {
                const auto at = cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code == 8) layer = at;
                if (token.code == 48) { field = at; fieldEnd = cursor.position(); }
                if (token.code == 100 && token.text == "AcDbLine") {
                    geometry = cursor.position();
                    break;
                }
            }
            if (!layer || !geometry || (fieldEnd == 0u) != (scale == 1.0)
                || (fieldEnd && (field <= layer || fieldEnd >= geometry))) return false;
            if (fieldEnd) {
                changed.erase(field, fieldEnd - field);
                geometry -= fieldEnd - field;
            }
            const auto group = [binary](double value) {
                if (!binary) return " 48\n" + std::to_string(value) + "\n";
                std::uint64_t bits = 0u;
                std::memcpy(&bits, &value, sizeof(bits));
                std::string result{char(48), char(0)};
                for (unsigned shift = 0; shift < 64; shift += 8)
                    result.push_back(static_cast<char>((bits >> shift) & 0xffu));
                return result;
            };
            const auto canonical = group(scale);
            switch (mode) {
            case 25: changed.insert(layer, group(scale + 1.0)); break;
            case 26: break;
            case 27: changed.insert(layer, canonical + canonical); break;
            case 28: changed.insert(geometry, canonical); break;
            case 29: changed.insert(layer, canonical); break;
            case 30: changed.insert(layer, group(0.0)); break;
            default: return false;
            }
            auto altered = view;
            altered.bytes = changed;
            return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
        }
        if (mode >= 19) {
            std::size_t field = 0u, fieldEnd = 0u, layer = 0u, geometry = 0u;
            while (!cursor.done()) {
                const auto at = cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code == 8) layer = at;
                if (token.code == 60) { field = at; fieldEnd = cursor.position(); }
                if (token.code == 100 && token.text == "AcDbLine") {
                    geometry = cursor.position();
                    break;
                }
            }
            if (!layer || !geometry || (fieldEnd == 0u) != visible
                || (fieldEnd && (field <= layer || fieldEnd >= geometry))) return false;
            if (fieldEnd) {
                changed.erase(field, fieldEnd - field);
                geometry -= fieldEnd - field;
            }
            const auto group = [binary](int value) {
                return binary ? std::string{char(60), char(0), static_cast<char>(value), char(0)}
                              : " 60\n" + std::to_string(value) + "\n";
            };
            const auto canonical = group(visible ? 0 : 1);
            switch (mode) {
            case 19: changed.insert(layer, group(visible ? 1 : 0)); break;
            case 20: if (visible) changed.insert(layer, canonical); break;
            case 21: changed.insert(layer, canonical + canonical); break;
            case 22: changed.insert(geometry, canonical); break;
            case 23: changed.insert(layer, group(2)); break;
            case 24: changed.insert(layer, canonical); break;
            default: return false;
            }
            auto altered = view;
            altered.bytes = changed;
            return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
        }
        std::size_t xBegin = 0, xEnd = 0, yBegin = 0, yEnd = 0;
        while (!cursor.done()) {
            const auto start = cursor.position();
            if (!cursor.next(token)) return false;
            if (token.code == 10 && xEnd == 0u) { xBegin = start; xEnd = cursor.position(); }
            if (token.code == 20 && xEnd != 0u && yEnd == 0u) { yBegin = start; yEnd = cursor.position(); }
            if (token.code == 6 && (mode == 7 || mode == 16)) {
                if (mode == 7) changed.erase(start, cursor.position() - start);
                else {
                    const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                    if (token.text.size() != lineType.size()) return false;
                    changed.replace(offset, token.text.size(), lineType == "ByLayer" ? "ByBlock" : "ByLayer");
                }
                auto altered = view; altered.bytes = changed;
                return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
            }
            if (xEnd && yEnd) break;
        }
        if (!xEnd || !yEnd || xEnd != yBegin) return false;
        if (mode == 4) {
            if (binary) changed[xBegin + 2u] ^= 1;
            else {
                dx_raster_output::Cursor field(std::string_view(changed).substr(xBegin, xEnd - xBegin), false, outputProfile);
                if (!field.next(token) || token.text.empty()) return false;
                const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                changed[offset] = changed[offset] == '1' ? '2' : '1';
            }
        } else if (mode == 5) {
            changed.insert(xEnd, changed.substr(xBegin, xEnd - xBegin));
        } else if (mode == 6) {
            changed.replace(xBegin, yEnd - xBegin,
                            changed.substr(yBegin, yEnd - yBegin) + changed.substr(xBegin, xEnd - xBegin));
        } else if (mode == 8) {
            changed.insert(xEnd, binary ? std::string("\x1e\x00\x00\x00\x00\x00\x00\x00\xf0\x3f", 10)
                                        : std::string(" 30\n1.0\n"));
        } else return false;
        auto altered = view; altered.bytes = changed;
        return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
    })) return false;
    if (!writer.write(&adapter, DRW::AC1024, binary)) return false;
    for (mode = 1; mode <= 52; ++mode) {
        if (mode == 24 && visible) continue;
        { std::ofstream destination(path, std::ios::binary | std::ios::trunc); destination << "sentinel"; }
        const bool accepted = writer.write(&adapter, DRW::AC1024, binary);
        const bool legal = mode == 6 || (mode == 7 && lineType == "ByLayer")
            || mode == 24 || mode == 29 || mode == 50
            || mode == 39 || (mode == 40 && color == 0)
            || (mode == 36 && color == DRW::ColorByLayer)
            || (mode == 20 && visible) || (mode == 26 && scale == 1.0);
        if (accepted != legal || (!legal && read(path) != "sentinel")) {
            std::cerr << "staged LINE check failed, mode=" << mode << " visible=" << visible << '\n';
            return false;
        }
    }
    mode = 0;
    if (!writer.write(&adapter, DRW::AC1024, binary)) return false;
    LineReader reader;
    dxfRW reopened(path.string().c_str());
    reopened.setDxfCompatibilityProfile(profile);
    return reopened.read(&reader, false) && reader.count == 1u && reader.visible == visible && reader.scale == scale && reader.color == color;
}

bool runPlainLineWeight(const std::filesystem::path& path, bool binary,
                        dxfRW::DxfCompatibilityProfile profile) {
    struct Lines : LC3CompatCheck {
        dxfRW& writer;
        DRW_Line expected;
        bool ok = false;
        explicit Lines(dxfRW& output) : writer(output) {
            expected.handle = 0x600u;
            expected.basePoint = {1.25, -2.5, 0};
            expected.secPoint = {7.0, 11.0, 0};
        }
        void writeEntities() override { DRW_Line copy(expected); ok = writer.writeLine(&copy); }
        bool finalizeDxfWrite() override { return ok; }
    };
    struct Reader : LC3CompatCheck {
        unsigned count = 0u;
        DRW_LW_Conv::lineWidth weight = DRW_LW_Conv::widthDefault;
        void addLine(const DRW_Line& line) override { ++count; weight = line.lWeight; }
    };
    static constexpr int values[] = {0,5,9,13,15,18,20,25,30,35,40,50,
                                     53,60,70,80,90,100,106,120,140,158,200,211};
    dxfRW writer(path.string().c_str());
    writer.setDxfCompatibilityProfile(profile);
    Lines adapter(writer);
    unsigned mode = 0;
    if (!writer.setDxfEntitySectionsWriteInspector([&](const auto& view, std::string_view section) {
        if (section == "BLOCKS") return true;
        if (section != "ENTITIES") return false;
        const auto* context = writer.getWritingContext();
        if (!context) return false;
        const auto it = context->sourceHandleToMintedMap.find(0x600u);
        if (it == context->sourceHandleToMintedMap.end()) return false;
        auto expected = adapter.expected;
        const auto owner = static_cast<std::uint32_t>(DRW::DxfModelSpaceBlockRecordHandle);
        if (mode == 9) expected.lWeight = static_cast<DRW_LW_Conv::lineWidth>(24);
        if (mode == 10) expected.lWeight = expected.lWeight == DRW_LW_Conv::widthByBlock
            ? DRW_LW_Conv::width00 : DRW_LW_Conv::widthByBlock;
        if (mode == 11) expected.lWeight = DRW_LW_Conv::widthDefault;
        if (mode == 0 || mode >= 9)
            return writer.inspectDxfPlainLineOutput(view, it->second, owner, expected);
        std::string changed(view.bytes);
        const auto outputProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
        dx_raster_output::Cursor cursor(changed, binary, outputProfile);
        dx_raster_output::Token token;
        std::size_t field = 0u, fieldEnd = 0u, layer = 0u, geometry = 0u;
        while (!cursor.done()) {
            const auto at = cursor.position();
            if (!cursor.next(token)) return false;
            if (token.code == 8) layer = at;
            if (token.code == 370) { field = at; fieldEnd = cursor.position(); }
            if (token.code == 100 && token.text == "AcDbLine") { geometry = cursor.position(); break; }
        }
        if (!layer || !field || field <= layer || fieldEnd >= geometry) return false;
        changed.erase(field, fieldEnd - field);
        geometry -= fieldEnd - field;
        const auto group = [binary](int value) {
            if (!binary) return "370\n" + std::to_string(value) + "\n";
            return std::string{char(0x72), char(0x01), static_cast<char>(static_cast<unsigned>(value) & 0xffu),
                               static_cast<char>((static_cast<unsigned>(value) >> 8) & 0xffu)};
        };
        const int value = DRW_LW_Conv::lineWidth2dxfInt(expected.lWeight);
        const auto canonical = group(value);
        switch (mode) {
        case 1: changed.insert(layer, group(value == 25 ? 5 : 25)); break;
        case 2: break;
        case 3: changed.insert(layer, canonical + canonical); break;
        case 4: changed.insert(geometry, canonical); break;
        case 5: changed.insert(layer, canonical); break;
        case 6: changed.insert(layer, group(-2)); break;
        case 7: changed.insert(layer, group(-3)); break;
        case 8: changed.insert(layer, group(1)); break;
        default: return false;
        }
        auto altered = view;
        altered.bytes = changed;
        return writer.inspectDxfPlainLineOutput(altered, it->second, owner, expected);
    })) return false;
    const auto readWeight = [&]() {
        Reader reader;
        dxfRW reopened(path.string().c_str());
        reopened.setDxfCompatibilityProfile(profile);
        return reopened.read(&reader, false) && reader.count == 1u && reader.weight == adapter.expected.lWeight;
    };
    for (unsigned i = 0; i <= std::size(values) + 1u; ++i) {
        const auto weight = i == std::size(values) ? DRW_LW_Conv::widthByLayer
            : i == std::size(values) + 1u ? DRW_LW_Conv::widthByBlock
            : static_cast<DRW_LW_Conv::lineWidth>(i);
        adapter.expected.lWeight = weight;
        const int dxfWeight = i == std::size(values) ? -1
            : i == std::size(values) + 1u ? -2 : values[i];
        if (DRW_LW_Conv::lineWidth2dxfInt(weight) != dxfWeight) return false;
        mode = 0;
        if (!writer.write(&adapter, DRW::AC1024, binary) || !readWeight()) return false;
    }
    for (const auto weight : {DRW_LW_Conv::widthByLayer, DRW_LW_Conv::widthByBlock, DRW_LW_Conv::width00,
                              DRW_LW_Conv::width07, DRW_LW_Conv::width23}) {
        adapter.expected.lWeight = weight;
        for (mode = 1; mode <= 11; ++mode) {
            { std::ofstream destination(path, std::ios::binary | std::ios::trunc); destination << "sentinel"; }
            const bool accepted = writer.write(&adapter, DRW::AC1024, binary);
            const bool legal = mode == 5 || (mode == 2 && weight == DRW_LW_Conv::widthByLayer)
                || (mode == 6 && weight == DRW_LW_Conv::widthByBlock);
            if (accepted != legal || (!legal && read(path) != "sentinel")) return false;
            const unsigned mutation = mode;
            mode = 0;
            if (!writer.write(&adapter, DRW::AC1024, binary) || !readWeight()) return false;
            mode = mutation;
        }
    }
    return true;
}

bool runContinuousProvider(const std::filesystem::path& path, bool binary,
                           dxfRW::DxfCompatibilityProfile profile, bool sourceBound = false) {
    struct Lines : LC3CompatCheck {
        dxfRW& writer; DRW_Line line; bool ok = false;
        explicit Lines(dxfRW& output) : writer(output) {
            line.handle = 0x600u; line.lineType = "Continuous";
            line.basePoint = {1.25, -2.5, 0}; line.secPoint = {7, 11, 0};
        }
        void writeEntities() override { DRW_Line copy(line); ok = writer.writeLine(&copy); }
        bool finalizeDxfWrite() override { return ok; }
    };
    struct Reader : LC3CompatCheck {
        bool sourceBound; unsigned lines = 0, providers = 0;
        explicit Reader(bool source) : sourceBound(source) {}
        void addLine(const DRW_Line& line) override { if (line.lineType == "Continuous") ++lines; }
        void addLType(const DRW_LType& line) override {
            if (line.name == "Continuous" && line.size == 0 && line.length == 0.0
                && (!sourceBound || (line.flags == 0x40 && line.desc.empty()))) ++providers;
        }
    };
    dxfRW writer(path.string().c_str()); writer.setDxfCompatibilityProfile(profile);
    if (sourceBound) {
        DRW_LType source; source.name = "Continuous"; source.handle = 0x26u; source.flags = 0x40;
        writer.setCanonicalLineTypeMetadata(std::vector<DRW_LType>{source});
    }
    Lines adapter(writer); unsigned mode = 0u; bool tablesAccepted = false;
    const auto transport = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
        ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
    if (!writer.setDxfTablesWriteInspector([&](const auto& view) {
        const auto inspect = [&](const auto& active, std::uint32_t table, std::uint32_t provider) {
            const dx_ltype_output::ContinuousSourceProjection projection{
                mode == 33u ? 0 : 0x40, mode == 34u ? "wrong" : ""};
            if (sourceBound) {
                const auto* context = writer.getWritingContext();
                if (!context) return false;
                const auto binding = context->sourceHandleToMintedMap.find(mode == 35u ? 0x6ffffu : 0x26u);
                if (binding == context->sourceHandleToMintedMap.end() || binding->second != provider) return false;
            }
            return active.version == DRW::AC1024 && active.binary == binary && active.compatibilityProfile == profile
                && dx_ltype_output::inspectContinuous(active.bytes, active.binary, transport, table, provider,
                                                      sourceBound ? &projection : nullptr);
        };
        if (mode == 1u) return tablesAccepted = inspect(view, 5u, 0x17u);
        if (mode == 2u) return tablesAccepted = inspect(view, 6u, 0x16u);
        if (mode >= 33u) return tablesAccepted = inspect(view, 5u, 0x16u);
        if (mode == 17u) { auto altered = view; altered.binary = !binary; return tablesAccepted = inspect(altered, 5u, 0x16u); }
        if (mode == 18u) { auto altered = view; altered.compatibilityProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
            ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy : dxfRW::DxfCompatibilityProfile::StandaloneSafe;
            return tablesAccepted = inspect(altered, 5u, 0x16u); }
        if (mode == 19u) { auto altered = view; altered.version = DRW::AC1027; return tablesAccepted = inspect(altered, 5u, 0x16u); }
        if (!mode) {
            if (!sourceBound) {
                const dx_ltype_output::ContinuousSourceProjection source{0x40, ""};
                if (dx_ltype_output::inspectContinuous(view.bytes, binary, transport, 5u, 0x16u, &source))
                    return false;
            }
            return tablesAccepted = inspect(view, 5u, 0x16u);
        }
        struct Field { int code; std::size_t start, end; std::string value; };
        struct Record { std::string name; std::size_t start, markerEnd, end; std::vector<Field> fields; };
        std::string bytes(view.bytes); std::vector<Record> records;
        dx_raster_output::Cursor cursor(bytes, binary, transport); dx_raster_output::Token token;
        while (!cursor.done()) {
            const auto at = cursor.position(); if (!cursor.next(token)) return false;
            if (token.code == 0) {
                if (!records.empty()) records.back().end = at;
                records.push_back({std::string(token.text), at, cursor.position(), bytes.size(), {}});
            } else {
                if (records.empty()) return false;
                records.back().fields.push_back({token.code, at, cursor.position(), std::string(token.text)});
            }
        }
        const auto field = [](const Record& record, int code) -> const Field* {
            for (const auto& value : record.fields) if (value.code == code) return &value;
            return nullptr;
        };
        const auto find = [&](const char* kind, const char* name) -> const Record* {
            for (const auto& record : records) {
                const auto* text = field(record, 2);
                if (record.name == kind && text && text->value == name) return &record;
            }
            return nullptr;
        };
        const auto* table = find("TABLE", "LTYPE"); const auto* row = find("LTYPE", "Continuous");
        if (!table || !row) return false;
        const auto str = [binary](int code, const std::string& value) {
            if (!binary) return std::to_string(code) + "\n" + value + "\n";
            return std::string{static_cast<char>(code & 0xff), static_cast<char>((code >> 8) & 0xff)}
                + value + std::string(1, '\0');
        };
        const auto integer = [binary](int code, int value) {
            if (!binary) return std::to_string(code) + "\n" + std::to_string(value) + "\n";
            return std::string{static_cast<char>(code & 0xff), static_cast<char>((code >> 8) & 0xff),
                static_cast<char>(static_cast<unsigned>(value) & 0xffu),
                static_cast<char>((static_cast<unsigned>(value) >> 8) & 0xffu)};
        };
        const auto replace = [&](const Record& record, int code, const std::string& value) {
            const auto* item = field(record, code); if (!item) return false;
            bytes.replace(item->start, item->end - item->start, value); return true;
        };
        switch (mode) {
        case 3: bytes.erase(row->start, row->end - row->start); break;
        case 4: if (!replace(*row, 330, str(330, "6"))) return false; break;
        case 5: if (!replace(*row, 5, str(5, "17"))) return false; break;
        case 6: if (!replace(*row, 2, str(2, "DASHED"))) return false; break;
        case 7: bytes.replace(row->start, row->markerEnd - row->start, str(0, "STYLE")); break;
        case 8: bytes.insert(row->end, bytes.substr(row->start, row->end - row->start)); break;
        case 9: {
            auto duplicate = bytes.substr(row->start, row->end - row->start); const auto* item = field(*row, 5);
            if (!item) return false;
            duplicate.replace(item->start - row->start, item->end - item->start, str(5, "17"));
            bytes.insert(row->end, duplicate); break;
        }
        case 10: if (!replace(*row, 73, integer(73, 1))) return false; break;
        case 11: if (!replace(*table, 330, str(330, "6"))) return false; break;
        case 12: if (!replace(*table, 2, str(2, "LAYER"))) return false; break;
        case 13: {
            const auto* a = field(*row, 2); const auto* b = field(*row, 70);
            if (!a || !b || a->end != b->start) return false;
            bytes.replace(a->start, b->end - a->start, bytes.substr(b->start, b->end - b->start)
                + bytes.substr(a->start, a->end - a->start)); break;
        }
        case 14: bytes.insert(row->markerEnd, str(102, "{UNSUPPORTED") + str(102, "}")); break;
        case 15: if (!replace(*row, 2, str(2, "continuous"))) return false; break;
        case 16: { const auto* owner = field(*row, 330); if (!owner) return false; bytes.erase(owner->start, owner->end - owner->start); break; }
        case 20: { const auto* other = find("LTYPE", "ByBlock"); if (!other || !replace(*other, 2, str(2, "continuou\xc5\xbf"))) return false; break; }
        case 21: { const auto* other = find("LTYPE", "ByBlock"); if (!other || !replace(*other, 2, str(2, "continuou\\U+0073"))) return false; break; }
        case 22: if (!replace(*row, 100, str(100, "AcDbEntity"))) return false; break;
        case 23: { const auto* owner = field(*row, 330); if (!owner) return false; bytes.insert(owner->end, str(330, "5")); break; }
        case 24: if (!replace(*row, 5, str(5, "5"))) return false; break;
        case 25: if (!replace(*table, 70, integer(70, 2))) return false; break;
        case 26: if (!replace(*table, 70, integer(70, 4))) return false; break;
        case 27: if (!replace(*table, 70, integer(70, -1))) return false; break;
        case 28: {
            const auto* other = find("TABLE", "LAYER");
            if (!other || other->end <= row->end) return false;
            const auto moved = bytes.substr(row->start, row->end - row->start);
            const auto destination = other->end - (row->end - row->start);
            bytes.erase(row->start, row->end - row->start);
            bytes.insert(destination, moved); break;
        }
        case 29: {
            const Record* end = nullptr;
            for (const auto& record : records) if (record.start > table->start && record.name == "ENDTAB") { end = &record; break; }
            if (!end) return false;
            bytes.insert(end->end, bytes.substr(table->start, end->end - table->start)); break;
        }
        case 31: if (!replace(*row, 3, str(3, "Solid line"))) return false; break;
        case 32: if (!replace(*row, 70, integer(70, 0))) return false; break;
        case 30: {
            const auto* owner = field(*row, 330); const auto* name = field(*row, 2);
            if (!owner || !name || owner->start >= name->start) return false;
            const auto moved = bytes.substr(owner->start, owner->end - owner->start);
            const auto destination = name->end - (owner->end - owner->start);
            bytes.erase(owner->start, owner->end - owner->start);
            bytes.insert(destination, moved); break;
        }
        default: return false;
        }
        auto altered = view; altered.bytes = bytes;
        return tablesAccepted = inspect(altered, 5u, 0x16u);
    })) return false;
    if (!writer.setDxfEntitySectionsWriteInspector([&](const auto& view, std::string_view section) {
        if (section == "BLOCKS") return tablesAccepted;
        if (section != "ENTITIES" || !tablesAccepted) return false;
        const auto* context = writer.getWritingContext(); if (!context) return false;
        const auto it = context->sourceHandleToMintedMap.find(adapter.line.handle);
        return it != context->sourceHandleToMintedMap.end()
            && writer.inspectDxfPlainLineOutput(view, it->second, DRW::DxfModelSpaceBlockRecordHandle, adapter.line);
    })) return false;
    const auto write = [&]() { tablesAccepted = false; return writer.write(&adapter, DRW::AC1024, binary); };
    const auto verify = [&]() { Reader reader(sourceBound); dxfRW input(path.string().c_str()); input.setDxfCompatibilityProfile(profile);
        return input.read(&reader, false) && reader.lines == 1u && reader.providers == 1u; };
    if (!write() || !verify()) return false;
    for (mode = 1u; mode <= (sourceBound ? 35u : 30u); ++mode) {
        { std::ofstream output(path, std::ios::binary | std::ios::trunc); output << "sentinel"; }
        const bool accepted = write(); const bool legal = mode == 13u || mode == 15u || mode == 26u;
        if (accepted != legal || (!legal && read(path) != "sentinel")) {
            std::cerr << "continuous provider failed mode=" << mode << " binary=" << binary << '\n'; return false;
        }
        const auto mutation = mode; mode = 0u;
        if (!write() || !verify()) return false;
        mode = mutation;
    }
    return true;
}
// Hand-encoded physical vectors compare framing without using the writer or
// production classifier to construct the expected bytes. The raster cursor
// remains a separate implementation and is not made dependent on the auditor.
bool compareStagedRasterCursorContracts() {
    using Compat = dxfRW::DxfCompatibilityProfile;
    using Profile = dx_raster_output::Profile;
    using Kind = dx_raster_output::Kind;
    struct Field { int code; const char* ascii; std::string binary; Kind kind; };
    const std::vector<Field> fields{
        {0,"LINE",std::string("LINE\0",5),Kind::Text},
        {100,"AcDbEntity",std::string("AcDbEntity\0",11),Kind::Text},
        {102,"{APP",std::string("{APP\0",5),Kind::Text},
        {1005,"AB",std::string("AB\0",3),Kind::Text},
        {102,"}",std::string("}\0",2),Kind::Text},
        {40,"1.5",std::string("\0\0\0\0\0\0\370\77",8),Kind::Double},
        {70,"7",std::string("\7\0",2),Kind::Integer},
        {310,"ABCD",std::string("\2\253\315",3),Kind::Bytes},
        {1001,"APP",std::string("APP\0",4),Kind::Text},
        {1005,"CD",std::string("CD\0",3),Kind::Text}
    };
    for (bool binary : {false,true}) for (bool legacy : {false,true}) {
        const auto compatibility=legacy?Compat::LibreCadMasterLegacy:Compat::StandaloneSafe;
        const auto profile=legacy?Profile::LibreCadMasterLegacy:Profile::StandaloneSafe;
        const dxfRW::DxfObjectsWriteView view{{},DRW::AC1032,binary,"",compatibility};
        for (const auto& field : fields) {
            std::string bytes;
            if (binary) {bytes.push_back(static_cast<char>(field.code & 255));bytes.push_back(static_cast<char>((field.code >> 8)&255));bytes+=field.binary;}
            else bytes=std::to_string(field.code)+"\n"+field.ascii+"\n";
            dx_standard_output::RecordCursor staged(bytes,view);dx_standard_output::RecordCursor::Token first;
            dx_raster_output::Cursor raster(bytes,binary,profile);dx_raster_output::Token second;
            if (!staged.next(first) || !raster.next(second) || first.code!=field.code || second.code!=field.code
                || second.type!=field.kind || staged.position()!=bytes.size() || raster.position()!=bytes.size()
                || !staged.done() || !raster.done()) return false;
            if (field.kind==Kind::Text && (first.text!=field.ascii || second.text!=field.ascii))return false;
            if (field.kind==Kind::Double && second.real!=1.5)return false;
            if (field.kind==Kind::Integer && second.number!=7)return false;
            if (field.kind==Kind::Bytes && (binary ? first.text!=std::string_view("\253\315",2) || second.text!=std::string_view("\253\315",2)
                                                 : first.text!="ABCD" || second.text!="ABCD"))return false;
            for (std::size_t size=0;size<bytes.size();++size) {
                const auto truncated=std::string_view(bytes).substr(0,size);
                dx_standard_output::RecordCursor badStaged(truncated,view);dx_raster_output::Cursor badRaster(truncated,binary,profile);
                if (badStaged.next(first) || badRaster.next(second))return false;
            }
            // Neither cursor offers reset; a newly constructed cursor can
            // re-read the corrected token after each independent refusal.
            dx_standard_output::RecordCursor retryStaged(bytes,view);dx_raster_output::Cursor retryRaster(bytes,binary,profile);
            if (!retryStaged.next(first) || !retryRaster.next(second))return false;
        }
        dx_standard_output::CommonEntityScope scope(binary);
        if (!scope.observe(100,"AcDbEntity") || !scope.inCommon()
            || !scope.observe(102,"{APP") || scope.inCommon() || scope.complete()
            || !scope.observe(1005,"AB") || scope.inCommon()
            || !scope.observe(102,"}") || !scope.inCommon() || !scope.complete()
            || !scope.observe(1001,"APP") || scope.inCommon()
            || !scope.observe(1005,"CD") || scope.inCommon())return false;
    }
    // The staged cursor frames ASCII values without interpreting them; the
    // independent raster cursor rejects an invalid numeric value.
    const std::string invalid="40\nnot-a-number\n";
    const dxfRW::DxfObjectsWriteView asciiView{{},DRW::AC1032,false,"",Compat::StandaloneSafe};
    dx_standard_output::RecordCursor staged(invalid,asciiView);dx_standard_output::RecordCursor::Token first;
    dx_raster_output::Cursor raster(invalid,false);dx_raster_output::Token second;
    if (!staged.next(first) || first.code!=40 || raster.next(second)
        || second.code!=40 || raster.position()!=invalid.size())return false;
    // Failed next() is not transactional: after a complete binary code and
    // one byte of a two-byte payload, both have consumed the code and leave
    // it visible in the reset token. Callers must ignore that partial token.
    const std::string partialInteger("\106\0\7",3);
    const dxfRW::DxfObjectsWriteView partialView{{},DRW::AC1032,true,"",Compat::StandaloneSafe};
    dx_standard_output::RecordCursor partialStaged(partialInteger,partialView);
    dx_raster_output::Cursor partialRaster(partialInteger,true);
    if(partialStaged.next(first) || partialRaster.next(second) || first.code!=70 || second.code!=70
       || partialStaged.position()!=2u || partialRaster.position()!=2u)return false;
    // 80 is an explicitly legacy text transport; standalone binary cannot
    // infer its width. These bytes are authored directly, not by the writer.
    const std::string legacy80("\120\0x\0",4);
    const dxfRW::DxfObjectsWriteView safeView{{},DRW::AC1032,true,"",Compat::StandaloneSafe};
    const dxfRW::DxfObjectsWriteView legacyView{{},DRW::AC1032,true,"",Compat::LibreCadMasterLegacy};
    dx_standard_output::RecordCursor safe(legacy80,safeView),compat(legacy80,legacyView);
    dx_raster_output::Cursor safeRaster(legacy80,true),compatRaster(legacy80,true,Profile::LibreCadMasterLegacy);
    if (safe.next(first) || safeRaster.next(second) || !compat.next(first) || !compatRaster.next(second)
        || first.code!=80 || first.text!="x" || second.text!="x")return false;
    // Each record is a hand-authored binary code-0 plus empty NUL string.
    // Check each observer's distinct work ceiling, and that the first
    // over-limit call leaves its byte position at the completed boundary.
    constexpr std::size_t rasterLimit=4000000u, stagedLimit=4u*1024u*1024u;
    const std::string repeated(3u*(stagedLimit+1u), '\0');
    dx_standard_output::RecordCursor countStaged(repeated,safeView);
    dx_raster_output::Cursor countRaster(repeated,true);
    for(std::size_t n=0;n<rasterLimit;++n)
        if(!countStaged.next(first) || !countRaster.next(second))return false;
    if(countRaster.position()!=3u*rasterLimit || countRaster.next(second)
        || countRaster.position()!=3u*rasterLimit || second.code!=-1)return false;
    for(std::size_t n=rasterLimit;n<stagedLimit;++n)if(!countStaged.next(first))return false;
    if(countStaged.position()!=3u*stagedLimit || countStaged.next(first)
        || countStaged.position()!=3u*stagedLimit || first.code!=-1)return false;
    return true;
}
}
int main() {
    if (!compareStagedRasterCursorContracts()) { std::cerr << "staged/raster cursor comparison failed\n"; return 1; }
    const auto directory = std::filesystem::temp_directory_path() /
        ("staged-image-refs-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); } } cleanup{directory};
    for (const auto version : {DRW::AC1014, DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032})
        for (const bool binary : {false, true})
          for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                                     dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
            if (!run(directory / "output.dxf", version, binary, profile)) {
                std::cerr << "staged IMAGE references failed for version " << static_cast<int>(version)
                          << " binary=" << binary << " profile=" << static_cast<int>(profile) << '\n';
                return 1;
            }
    for (const bool binary : {false, true})
        if (!run(directory / "polygon-limit.dxf", DRW::AC1024, binary,
                 dxfRW::DxfCompatibilityProfile::StandaloneSafe, LIBDXFRW_DXF_STAGED_IMAGE_MAX_CLIP_VERTICES)) {
            std::cerr << "staged IMAGE polygon limit failed, binary=" << binary << '\n';
            return 1;
        }
    for (const bool binary : {false, true})
        for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                                   dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
            for (const bool visible : {true, false})
                for (const double scale : {1.0, 0.5, 2.5})
                    for (const int color : {0, 1, 7, 255, 256})
                        for (const std::string& lineType : {std::string("ByLayer"), std::string("ByBlock"), std::string("Continuous")}) {
                            if (lineType != "ByLayer" && (!visible || scale != 1.0 || (color != 0 && color != 256)))
                                continue;
                            if (!runPlainLineOutput(directory / "plain-line.dxf", binary, profile, visible, scale, color, lineType)) {
                                std::cerr << "staged plain LINE failed, binary=" << binary
                                          << " profile=" << static_cast<int>(profile) << " visible=" << visible
                                          << " scale=" << scale << " color=" << color << " ltype=" << lineType << '\n';
                                return 1;
                            }
                        }
    for (const bool binary : {false, true})
        for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                                   dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
            if (!runPlainLineWeight(directory / "plain-line-weight.dxf", binary, profile)) {
                std::cerr << "staged plain LINE weight failed, binary=" << binary
                          << " profile=" << static_cast<int>(profile) << '\n';
                return 1;
            }
    for (const bool binary : {false, true})
        for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                                   dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
            if (!runContinuousProvider(directory / "continuous-provider.dxf", binary, profile)) {
                std::cerr << "continuous provider failed binary=" << binary << " profile=" << static_cast<int>(profile) << '\n';
                return 1;
            }
    for (const bool binary : {false, true})
        for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                                   dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
            if (!runContinuousProvider(directory / "continuous-source-provider.dxf", binary, profile, true)) {
                std::cerr << "source continuous provider failed binary=" << binary << " profile=" << static_cast<int>(profile) << '\n';
                return 1;
            }
    for (const auto version : {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032})
        for (const bool binary : {false, true})
          for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                                     dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
            if (!runMaterialReferences(directory / "material.dxf", version, binary, profile)) {
                std::cerr << "staged entity MATERIAL references failed for version " << static_cast<int>(version)
                          << " binary=" << binary << " profile=" << static_cast<int>(profile) << '\n';
                return 1;
            }
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032})
        for (const bool binary : {false, true})
            if (!runLayoutReferences(directory / "layouts.dxf", version, binary)) {
                std::cerr << "staged layout references failed, version=" << static_cast<int>(version)
                          << " binary=" << binary << '\n'; return 1;
            }
    for (const bool binary : {false, true})
        if (!runLayoutReferences(directory / "source-layouts.dxf", DRW::AC1015, binary, true)) {
            std::cerr << "staged source layout references failed, binary=" << binary << '\n'; return 1;
        }
}
