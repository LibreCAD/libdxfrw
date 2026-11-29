// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "intern/dxf_raster_output.h"
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {
using Link = dxfRW::DxfUnderlayOutputLink;
struct Exporter : LC3CompatCheck {
    Exporter(dxfRW& writer, int firstKind) : writer(writer), firstKind(firstKind) {}
    dxfRW& writer;
    int firstKind;
    bool ok = false;
    std::vector<Link> references;
    std::array<DRW_UnderlayDefinition, 3> definitions;
    void writeEntities() override {
        references.clear();
        ok = true;
        for (int i = firstKind; i < 3; ++i) {
            DRW_Underlay entity;
            entity.handle = static_cast<std::uint32_t>(0xA10 + i);
            entity.kind = static_cast<DRW_Underlay::Kind>(i);
            entity.definitionHandle = static_cast<std::uint32_t>(0xA00 + i);
            entity.position = {10.0 + i, 20.0, 3.0};
            if (!writer.writeUnderlay(&entity)) { ok = false; return; }
            const auto* context = writer.getWritingContext();
            const auto found = context->sourceHandleToMintedMap.find(entity.handle);
            if (found == context->sourceHandleToMintedMap.end()) { ok = false; return; }
            references.push_back({found->second, entity.definitionHandle, i, nullptr});
        }
    }
    void writeObjects() override {
        for (int i = firstKind; i < 3; ++i) {
            auto& d = definitions[static_cast<std::size_t>(i)];
            d.handle = static_cast<std::uint32_t>(0xA00 + i);
            d.parentHandle = static_cast<std::uint32_t>(0xB00 + i);
            d.kind = static_cast<DRW_UnderlayDefinition::Kind>(i);
            d.filename = "sample" + std::to_string(i) + ".pdf";
            d.sheetName = "sheet" + std::to_string(i);
            d.reactorHandles = {static_cast<std::uint32_t>(d.parentHandle),
                                static_cast<std::uint32_t>(0xA10 + i)};
            if (d.extData.empty() &&
                (!d.addExtData(std::make_unique<DRW_Variant>(1001, std::string("ACAD"))) ||
                 !d.addExtData(std::make_unique<DRW_Variant>(1000, std::string("opaque"))))) {
                ok = false; return;
            }
            ok = writer.writeUnderlayDefinition(&d) && ok;
        }
    }
    bool finalizeDxfWrite() override { return ok; }
};
std::string read(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
bool run(const std::filesystem::path& path, DRW::Version version, bool binary,
         dxfRW::DxfCompatibilityProfile profile) {
    dxfRW writer(path.string().c_str());
    writer.setDxfCompatibilityProfile(profile);
    const int firstKind = version < DRW::AC1024 ? 2 : 0;
    Exporter adapter(writer, firstKind);
    std::vector<DRW_Dictionary> dicts;
    std::vector<std::pair<std::string, std::string>> roots;
    const std::array<const char*, 3> names{{"ACAD_PDFDEFINITIONS", "ACAD_DGNDEFINITIONS", "ACAD_DWFDEFINITIONS"}};
    for (int i = firstKind; i < 3; ++i) {
        DRW_Dictionary d;
        d.handle = static_cast<std::uint32_t>(0xB00 + i);
        d.parentHandle = 0xC;
        d.m_entries.push_back({"SOURCE", static_cast<std::uint32_t>(0xA00 + i)});
        dicts.push_back(d);
        roots.emplace_back(names[static_cast<std::size_t>(i)], writer.toHexStrHandle(d.handle));
    }
    writer.setNamedDictObjects(dicts);
    writer.setRootDictEntries(roots);
    int mode = 0;
    if (!writer.setDxfEntitySectionsWriteInspector([&](const auto& view, std::string_view section) {
        auto links = section == "ENTITIES" ? adapter.references : std::vector<Link>{};
        if (section == "ENTITIES") {
            if (mode == 1) ++links.front().handle;
            if (mode == 2) ++links.front().target;
            if (mode == 3) links.front().kind = 1;
            if (mode == 4) links.pop_back();
            if (mode == 5) links.push_back(links.front());
            if (mode == 13) links.front().target = DRW::NoHandle;
            if (mode == 14) {
                auto altered = view;
                altered.compatibilityProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                    ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy
                    : dxfRW::DxfCompatibilityProfile::StandaloneSafe;
                return writer.inspectDxfUnderlayOutputReferences(altered, links);
            }
            if (mode == 9 || mode == 15 || mode == 18 || mode == 19) {
                std::string changed(view.bytes);
                const auto observerProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                    ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
                dx_raster_output::Cursor cursor(changed, binary, observerProfile);
                dx_raster_output::Token token;
                bool mutated = false;
                std::string identity;
                while (!cursor.done()) {
                    const auto start = cursor.position();
                    if (!cursor.next(token)) return false;
                    if (mode == 18 && token.code == 5 && identity.empty())
                        identity = changed.substr(start, cursor.position() - start);
                    if (mode == 18 && token.code == 100 && token.text == "AcDbUnderlayReference") {
                        if (identity.empty()) return false;
                        changed.insert(cursor.position(), identity);
                        mutated = true;
                        break;
                    }
                    if (mode == 19 && token.code == 330) {
                        if (binary) changed[start] ^= 1;
                        else {
                            const auto end = changed.find('\n', start);
                            const auto digit = changed.find("330", start);
                            if (end == std::string::npos || digit == std::string::npos || digit >= end) return false;
                            changed[digit + 2] = '1';
                        }
                        mutated = true;
                        break;
                    }
                    if (token.code == 340 && !token.text.empty()) {
                        if (mode != 9 && mode != 15) continue;
                        if (mode == 15) {
                            const auto copy = changed.substr(start, cursor.position() - start);
                            changed.insert(cursor.position(), copy);
                        } else {
                            const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                            changed[offset] = changed[offset] == 'A' ? 'B' : 'A';
                        }
                        mutated = true;
                        break;
                    }
                }
                if (!mutated) return false;
                auto altered = view; altered.bytes = changed;
                return writer.inspectDxfUnderlayOutputReferences(altered, links);
            }
        }
        return writer.inspectDxfUnderlayOutputReferences(view, links);
    })) return false;
    if (!writer.setDxfObjectsWriteInspector([&](const auto& view) {
        std::vector<Link> links;
        for (int i = firstKind; i < 3; ++i) {
            const auto& d = adapter.definitions[static_cast<std::size_t>(i)];
            links.push_back({d.handle, static_cast<std::uint32_t>(d.parentHandle), i, &d});
        }
        auto changedDefinition = adapter.definitions[static_cast<std::size_t>(firstKind)];
        if (mode == 6) ++links.front().target;
        if (mode == 7) { changedDefinition.filename = "wrong.pdf"; links.front().scalarFields = &changedDefinition; }
        if (mode == 10) links.front().kind = 1;
        if (mode == 11) links.clear();
        if (mode == 12) links.push_back(links.front());
        if (mode == 16) { changedDefinition.filename = "nonascii-\xC3\xA9.pdf"; links.front().scalarFields = &changedDefinition; }
        if (mode == 8 || mode == 17) {
            std::string changed(view.bytes);
            const auto offset = changed.find(mode == 8 ? "sample" + std::to_string(firstKind) + ".pdf" : "AcDbUnderlayDefinition");
            if (offset == std::string::npos) return false;
            changed[offset] = 'x';
            auto altered = view; altered.bytes = changed;
            return writer.inspectDxfUnderlayOutputDefinitions(altered, links);
        }
        if (!writer.inspectDxfUnderlayOutputDefinitions(view, links)) return false;
        std::vector<dxfRW::DxfUnderlayDefinitionOutputReactors> reactors;
        for (int i = firstKind; i < 3; ++i) {
            const auto& d = adapter.definitions[static_cast<std::size_t>(i)];
            reactors.push_back({d.handle, {writer.remapHandle(static_cast<std::uint32_t>(d.parentHandle)),
                                          adapter.references[static_cast<std::size_t>(i - firstKind)].handle}});
        }
        if (mode == 20) ++reactors.front().reactors.back();
        if (mode == 21) reactors.front().reactors.pop_back();
        if (mode == 22) reactors.front().reactors.push_back(reactors.front().reactors.back());
        if (mode == 23) reactors.front().reactors.front() = 0;
        if (mode == 24) reactors.push_back(reactors.front());
        if (mode == 27) std::swap(reactors.front().reactors[0], reactors.front().reactors[1]);
        if (mode == 25) {
            std::string changed(view.bytes);
            const auto offset = changed.find("{ACAD_REACTORS");
            if (offset == std::string::npos) return false;
            changed[offset + 1] = 'X';
            auto altered = view; altered.bytes = changed;
            return writer.inspectDxfUnderlayOutputDefinitionReactors(altered, reactors);
        }
        if (mode == 26 || mode == 28) {
            std::string changed(view.bytes);
            const auto observerProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
            dx_raster_output::Cursor cursor(changed, binary, observerProfile);
            dx_raster_output::Token token;
            bool inReactors = false, mutated = false;
            while (!cursor.done()) {
                const auto start = cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code == 102 && token.text == "{ACAD_REACTORS") inReactors = true;
                else if (inReactors && token.code == 330 && !token.text.empty()) {
                    if (mode == 28) changed.insert(cursor.position(), changed.substr(start, cursor.position() - start));
                    else {
                        const auto offset = static_cast<std::size_t>(token.text.data() - changed.data());
                        changed[offset] = changed[offset] == 'A' ? 'B' : 'A';
                    }
                    mutated = true;
                    break;
                }
            }
            if (!mutated) return false;
            auto altered = view; altered.bytes = changed;
            return writer.inspectDxfUnderlayOutputDefinitionReactors(altered, reactors);
        }
        if (mode == 29) {
            std::string changed(view.bytes);
            const auto observerProfile = profile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
            dx_raster_output::Cursor cursor(changed, binary, observerProfile);
            dx_raster_output::Token token;
            std::size_t begin = 0;
            std::string group;
            bool inReactors = false, mutated = false;
            while (!cursor.done()) {
                const auto start = cursor.position();
                if (!cursor.next(token)) return false;
                if (!inReactors && token.code == 102 && token.text == "{ACAD_REACTORS") {
                    begin = start; inReactors = true;
                } else if (inReactors && token.code == 102 && token.text == "}") {
                    group = changed.substr(begin, cursor.position() - begin); inReactors = false;
                } else if (!group.empty() && token.code == 1001) {
                    changed.insert(cursor.position(), group); mutated = true; break;
                }
            }
            if (!mutated) return false;
            auto altered = view; altered.bytes = changed;
            return writer.inspectDxfUnderlayOutputDefinitionReactors(altered, reactors);
        }
        return writer.inspectDxfUnderlayOutputDefinitionReactors(view, reactors);
    })) return false;
    if (!writer.write(&adapter, version, binary) || !adapter.ok) {
        std::cerr << "baseline failed, binary=" << binary << '\n'; return false;
    }
    for (mode = 1; mode <= 29; ++mode) {
        { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << "sentinel"; }
        if (writer.write(&adapter, version, binary) || read(path) != "sentinel") {
            std::cerr << "refusal failed, binary=" << binary << " mode=" << mode << '\n'; return false;
        }
    }
    mode = 0;
    return writer.write(&adapter, version, binary) && adapter.ok;
}
}
int main() {
    const auto path = std::filesystem::temp_directory_path() /
        ("libdxfrw-staged-underlay-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    bool ok = true;
    for (const auto profile : {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                               dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy})
        for (const auto version : {DRW::AC1021, DRW::AC1024, DRW::AC1032})
            for (const bool binary : {false, true})
                ok = run(path, version, binary, profile) && ok;
    std::error_code ec;
    std::filesystem::remove(path, ec);
    return ok ? 0 : 1;
}
