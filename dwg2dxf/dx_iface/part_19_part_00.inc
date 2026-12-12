/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
bool dx_iface::inspectGeneratedRootOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    const auto profile = rasterOutputProfile(view.compatibilityProfile);
    if (!cData || !dxfW || !dx_raster_output::valid(profile) || m_generatedRootOutputInspected) return false;
    std::string diagnosticStage;
    bool diagnosticSuccess = false;
    struct GeneratedRootDiagnostic {
        const dx_iface& owner;
        const std::string& stage;
        bool& success;
        ~GeneratedRootDiagnostic() {
            if (!success && owner.m_debugDwgOutputQualification)
                std::cerr << "Generated NOD root proof failed during: "
                          << stage << '\n';
        }
    } generatedRootDiagnostic{*this, diagnosticStage, diagnosticSuccess};
    m_generatedRootOutputInspected = true;
    try {
        diagnosticStage = "generated root output setup";
        const auto* context = dxfW->getWritingContext();
        const auto* roots = dxfW->dxfWriteRootEntries();
        if (!context || !roots) return false;
        const auto map = [this, context](std::uint32_t source, std::uint32_t& output) {
            output = 0u; if (!source) return true;
            if (context->ambiguousSourceHandles.count(source)) return false;
            for (const auto* bindings : {&context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToWrittenTableMap, &context->sourceHandleToMintedMap}) {
                const auto found = bindings->find(source);
                if (found != bindings->end()) { output = found->second; return output != 0u; }
            }
            output = dxfW->remapHandle(source); return output != 0u;
        };
        const auto charge = [this](std::size_t bytes) {
            if (m_generatedRootOutputBytes > m_generatedRootOutputByteLimit
                || bytes > m_generatedRootOutputByteLimit - m_generatedRootOutputBytes) return false;
            m_generatedRootOutputBytes += bytes; return true;
        };
        struct Entry { std::string_view name; std::uint32_t target; int role; };
        if (!charge(2u * sizeof(GeneratedRootOutputProof))) return false;
        m_generatedRootOutputProofs.reserve(2u);
        for (const bool groups : {false, true}) {
            diagnosticStage = groups ? "GROUPS dictionary source setup"
                                     : "NOD dictionary source setup";
            const auto* frozen = dxfW->dxfWriteGeneratedRootSource(groups);
            if (!frozen) continue;
            if (cData->sourceFormat == dx_source_format::DWG
                && (cData->sourceVersion == DRW::AC1012 || cData->sourceVersion == DRW::AC1014)) {
                dx_dwgDictionaryCloningSource sourceCloning;
                const bool bound = cData->getDwgDictionaryCloningSource(frozen->handle, sourceCloning);
                if ((bound && (!sourceCloning.currentValueMatchesBaseline
                               || sourceCloning.presence != dx_dwgDictionaryCloningPresence::Absent
                               || !frozen->legacyDwgCloningAbsent()))
                    || (!bound && frozen->legacyDwgCloningAbsent())) return false;
            }
            std::size_t bytes = 0u, items = 0u, extra = 0u;
            if (!estimateDictionaryTypedBytes(*frozen, bytes, items)
                || !generatedDictionaryXdataProjectionBytes(*frozen,extra)
                || !charge(bytes) || !charge(bytes) || !charge(bytes) || !charge(extra)) return false;
            std::vector<Entry> selected, expected;
            std::map<std::string, std::size_t> keys;
            const auto select = [&](std::string_view name, std::uint32_t target) {
                if (selected.size() >= DRW_Dictionary::kMaxEntries || !target
                    || !charge(sizeof(Entry) + sizeof(std::pair<const std::string, std::size_t>) + 6u * sizeof(void*) + name.size())
                    || !keys.emplace(layoutSymbolKey(std::string(name)), selected.size()).second) return false;
                selected.push_back({name, target, 350}); return true;
            };
            if (!groups) {
                diagnosticStage = "NOD expected-entry census";
                if (!select("ACAD_GROUP", 0xDu)) return false;
                const auto plotStyleDictionary =
                    dxfW->dxfWriteDefaultPlotStyleDictionaryHandle();
                if (plotStyleDictionary
                    && !select("ACAD_PLOTSTYLENAME",
                               plotStyleDictionary))
                    return false;
                const auto image = dxfW->dxfWriteImageDictionaryHandle();
                if (image && !select("ACAD_IMAGE_DICT", image)) return false;
                for (const auto& root : *roots) {
                    std::uint32_t target = 0u;
                    if (!dx_raster_output::integer(root.second, target, 16) || !select(root.first, target)) return false;
                }
                if (view.version == DRW::AC1024 && cData->sourceFormat == dx_source_format::DWG
                    && cData->sourceVersion == DRW::AC1024 && frozen->handle == 0xCu) {
                    const auto source = cData->m_standardDwgObjectFrames.find(
                        {cData->importGeneration, frozen->handle});
                    const auto* original = source == cData->m_standardDwgObjectFrames.end()
                        ? nullptr : dynamic_cast<const DRW_Dictionary*>(
                            source->second.typedBaseline.get());
                    // The witness can be recognized from the frozen writer
                    // request even when the independently captured baseline
                    // is missing. The source check must then refuse it.
                    if ((hasAc1024EmptyNodPair(*frozen) || (original && hasAc1024EmptyNodPair(*original)))
                        && (keys.count(ac1024EmptyNodChildren[0].first)
                            || keys.count(ac1024EmptyNodChildren[1].first))) {
                        diagnosticStage = "AC1024 selected empty NOD child sources";
                        if (!keys.count(ac1024EmptyNodChildren[0].first)
                            || !keys.count(ac1024EmptyNodChildren[1].first))
                            return false;
                        m_ac1024EmptyNodChildrenSelected = true;
                    }
                }
            }
            const auto count = groups ? frozen->m_entries.size() : selected.size();
            diagnosticStage = groups ? "GROUPS expected-entry census"
                                     : "NOD expected-entry census";
            if (count > DRW_Dictionary::kMaxEntries || !charge(count * (sizeof(Entry) + sizeof(bool)))) return false;
            expected.reserve(count); std::vector<bool> used(selected.size(), false);
            for (const auto& entry : frozen->m_entries) {
                std::uint32_t target = 0u;
                if (groups) {
                    if (!map(entry.m_handle, target)) return false;
                } else {
                    const auto found = keys.find(layoutSymbolKey(entry.m_name));
                    if (found == keys.end()) continue; // Explicit existing NOD export projection.
                    if (used[found->second]) return false;
                    used[found->second] = true; target = selected[found->second].target;
                    std::uint32_t actual = 0u, image = 0u;
                    const auto* imageSource = dxfW->dxfWriteImageDictionarySource(image);
                    if ((found->first != "ACAD_IMAGE_DICT" || imageSource || !dxfW->dxfWriteImageDictionaryHandle())
                        && (!map(entry.m_handle, actual) || actual != target)) return false;
                }
                using Role = DRW_Dictionary::Entry::DxfHandleCode;
                const int role = entry.m_dxfHandleCode == Role::Unspecified
                    ? (frozen->hardOwner == 1 ? 360 : 350) : static_cast<int>(entry.m_dxfHandleCode);
                expected.push_back({entry.m_name, target, role});
            }
            for (std::size_t index = 0u; index < selected.size(); ++index) if (!used[index]) expected.push_back(selected[index]);
            GeneratedRootOutputProof proof;
            proof.groups = groups; proof.source = frozen->handle; proof.emitted = groups ? 0xDu : 0xCu; proof.owner = groups ? 0xCu : 0u;
            if (!map(frozen->xDictHandle, proof.extension)) return false;
            if (frozen->reactorHandles.size() > 500000u || frozen->extData.size() > 1000000u) return false;
            const auto slots = 2u * frozen->reactorHandles.size() + expected.size() + frozen->extData.size() + 4u;
            if (slots > 1000000u || !charge(slots * sizeof(std::uint32_t))) return false;
            proof.references.reserve(slots);
            const auto sourceFrame = cData->m_standardDwgObjectFrames.find(
                {cData->importGeneration, frozen->handle});
            const bool legacyEedText = view.version == DRW::AC1014
                && cData->sourceFormat == dx_source_format::DWG
                && sourceFrame != cData->m_standardDwgObjectFrames.end()
                && sourceFrame->second.legacyEedWireAtImport;
            const bool nonAsciiEed = legacyEedText && legacyEedHasNonAscii(*frozen);
            bool seen = false;
            std::string_view matchedBody;
            diagnosticStage = groups ? "GROUPS output field inspection"
                                     : "NOD output field inspection";
            if (!dx_raster_output::inspect(view.bytes, view.binary, [&](std::string_view name, std::uint32_t self, std::string_view body) {
                    if (name == "DICTIONARY" && !self) return false;
                    if (self != proof.emitted) return true;
                    if (name != "DICTIONARY" || seen) return false;
                    seen = true;
                    matchedBody = body;
                    dx_raster_output::Cursor input(body,view.binary,profile); dx_raster_output::Token token;
                    input.setRecordContext("DICTIONARY");
                    unsigned depth = 0u, selves = 0u, owners = 0u, classes = 0u, hard = 0u, cloning = 0u, reactors = 0u, extensions = 0u;
                    std::string_view app; std::size_t reactor = 0u, entry = 0u; bool pending = false, xdata = false;
                    const auto reference = [&](std::uint32_t source, std::uint32_t actual) {
                        std::uint32_t output = 0u;
                        if (!map(source, output) || output != actual) return false;
                        if (output) proof.references.push_back(output);
                        return true;
                    };
                    while (!input.done()) {
                        diagnosticStage = groups ? "GROUPS staged physical fields"
                                                 : "NOD staged physical fields";
                        if (!input.next(token)) {
                            diagnosticStage = groups ? "GROUPS malformed staged token"
                                                     : "NOD malformed staged token";
                            return false;
                        }
                        if (token.code == 102) {
                            diagnosticStage = groups ? "GROUPS staged application group"
                                                     : "NOD staged application group";
                            if (classes || xdata) return false;
                            if (!token.text.empty() && token.text.front() == '{') {
                                if (++depth > DRW::kMaxDxfApplicationGroupNesting) return false;
                                if (depth == 1u) {
                                    app = token.text.substr(1); reactor = 0u;
                                    if (app == "ACAD_REACTORS" && ++reactors != 1u) return false;
                                    if (app == "ACAD_XDICTIONARY" && ++extensions != 1u) return false;
                                } else if (app == "ACAD_REACTORS" || app == "ACAD_XDICTIONARY") return false;
                            } else if (token.text == "}" && depth) {
                                if (--depth == 0u && ((app == "ACAD_REACTORS" && reactor != frozen->reactorHandles.size())
                                    || (app == "ACAD_XDICTIONARY" && reactor != 1u))) return false;
                            } else return false;
                            continue;
                        }
                        std::uint32_t value = 0u;
                        if (depth) {
                            diagnosticStage = groups ? "GROUPS staged handle group"
                                                     : "NOD staged handle group";
                            if (app == "ACAD_REACTORS") {
                                if (depth != 1u || token.code != 330 || reactor >= frozen->reactorHandles.size()
                                    || !dx_raster_output::integer(token.text, value, 16) || !reference(frozen->reactorHandles[reactor++], value)) return false;
                            } else if (app == "ACAD_XDICTIONARY") {
                                if (depth != 1u || token.code != 360 || reactor++ || !frozen->xDictHandle
                                    || !dx_raster_output::integer(token.text, value, 16) || !reference(frozen->xDictHandle, value)) return false;
                            }
                            continue;
                        }
                        if (token.code >= 1000) {
                            diagnosticStage = groups ? "GROUPS staged XDATA"
                                                     : "NOD staged XDATA";
                            if (!classes || pending || (!xdata && token.code != 1001)
                                || !legacyEedOutputTokenSafe(token, nonAsciiEed)) return false;
                            xdata = true;
                            continue;
                        }
                        if (xdata) {
                            diagnosticStage = groups ? "GROUPS unexpected field after XDATA"
                                                     : "NOD unexpected field after XDATA";
                            return false;
                        }
                        if (!classes && token.code == 5) {
                            diagnosticStage = groups ? "GROUPS staged self handle"
                                                     : "NOD staged self handle";
                            if (++selves != 1u || !dx_raster_output::integer(token.text, value, 16) || value != proof.emitted) return false;
                        } else if (!classes && token.code == 330) {
                            diagnosticStage = groups ? "GROUPS staged owner handle"
                                                     : "NOD staged owner handle";
                            if (++owners != 1u || !dx_raster_output::integer(token.text, value, 16) || value != proof.owner) return false;
                        } else if (token.code == 100) {
                            diagnosticStage = groups ? "GROUPS staged class marker"
                                                     : "NOD staged class marker";
                            if (++classes != 1u || token.text != "AcDbDictionary") return false;
                        } else if (classes && token.code == 280 && !pending) {
                            diagnosticStage = groups ? "GROUPS staged hard-owner flag"
                                                     : "NOD staged hard-owner flag";
                            if (++hard != 1u || token.number != frozen->hardOwner) return false;
                        } else if (classes && token.code == 281 && !pending) {
                            diagnosticStage = groups ? "GROUPS staged cloning flag"
                                                     : "NOD staged cloning flag";
                            if (++cloning != 1u || token.number != frozen->cloning) return false;
                        } else if (classes && token.code == 3 && !pending && entry < expected.size()) {
                            diagnosticStage = groups ? "GROUPS staged entry key"
                                                     : "NOD staged entry key";
                            pending = true;
                        }
                        else if (pending && entry < expected.size() && token.code == expected[entry].role) {
                            diagnosticStage = groups ? "GROUPS staged entry reference"
                                                     : "NOD staged entry reference";
                            if (!dx_raster_output::integer(token.text, value, 16) || value != expected[entry].target) return false;
                            proof.references.push_back(value); ++entry; pending = false;
                        } else {
                            diagnosticStage = std::string(groups
                                ? "GROUPS unexpected staged code "
                                : "NOD unexpected staged code ")
                                + std::to_string(token.code) + " at entry "
                                + std::to_string(entry) + " pending="
                                + std::to_string(pending) + " text="
                                + std::string(token.text);
                            return false;
                        }
                    }
                    const auto expectedCloning = frozen->omitLegacyDxfCloning(view.version) ? 0u : 1u;
                    return !depth && !pending && selves == 1u && owners == 1u && classes == 1u && hard == 1u && cloning == expectedCloning
                        && entry == expected.size() && reactors == (frozen->reactorHandles.empty() ? 0u : 1u) && extensions == (frozen->xDictHandle ? 1u : 0u);
                },profile) || !seen) return false;
            // Decode only the independently selected root. Reading unrelated
            // records here would impose this dictionary observer's classifier
            // on other supported profiles (e.g. MATERIAL unsigned colors).
            diagnosticStage = groups ? "GROUPS typed staged-body comparison"
                                     : "NOD typed staged-body comparison";
            dx_standard_output::Decoder decoder(view);
            if (!decoder.good() || !decoder.decodeRecord<DRW_Dictionary>(matchedBody, [&](const auto& actual) {
                        if (actual.m_entries.size() != expected.size()) {
                            diagnosticStage = groups
                                ? "GROUPS staged entry count comparison"
                                : "NOD staged entry count comparison";
                            return false;
                        }
                        const auto textProfile = [&](std::string_view value) {
                            return value.find('\\') == std::string_view::npos && value.find('\0') == std::string_view::npos
                                && (view.version >= DRW::AC1021 || std::all_of(value.begin(), value.end(), [](unsigned char c) { return c < 128u; }));
                        };
                        for (std::size_t index = 0u; index < expected.size(); ++index) {
                            const auto& a = actual.m_entries[index]; const auto& e = expected[index];
                            if ((textProfile(e.name) && a.m_name != e.name)
                                || a.m_handle != e.target
                                || static_cast<int>(a.m_dxfHandleCode) != e.role) {
                                diagnosticStage = (groups
                                    ? "GROUPS staged entry mismatch at index "
                                    : "NOD staged entry mismatch at index ")
                                    + std::to_string(index);
                                return false;
                            }
                            if (!dxfW->dxfWriteRecordHasOwner(
                                    e.target, proof.emitted)) {
                                diagnosticStage = std::string(groups
                                    ? "GROUPS staged entry owner check at index "
                                    : "NOD staged entry owner check at index ")
                                    + std::to_string(index) + " key="
                                    + std::string(e.name) + " target="
                                    + std::to_string(e.target);
                                return false;
                            }
                            if (groups && !dxfW->dxfWriteRecordHasIdentity(e.target, "GROUP", "OBJECTS")) return false;
                            if (!groups && (layoutSymbolKey(std::string(e.name)) == "ACAD_GROUP" || layoutSymbolKey(std::string(e.name)) == "ACAD_IMAGE_DICT")
                                && !dxfW->dxfWriteRecordHasIdentity(e.target, "DICTIONARY", "OBJECTS")) return false;
                        }
                        bool qualified = frozen->flags == 0 && frozen->name.empty() && !frozen->hasDataStorageBinaryData();
                        for (const auto& app : frozen->appData) for (const auto& value : app)
                            if (value.dwgCmColorValue() || (value.type() == DRW_Variant::STRING && (!value.c_str() || !textProfile(value.c_str())))) qualified = false;
                        for (const auto* value : frozen->extData) {
                            if (!value || value->dwgCmColorValue()) { qualified = false; continue; }
                            if (value->type() != DRW_Variant::STRING) continue;
                            const char* text = value->c_str();
                            if (!text || (!textProfile(text)
                                && !(legacyEedText && value->code() == 1000 && value->content.s
                                    && value->content.s->find('\0') == std::string::npos
                                    && value->content.s->find('\\') == std::string::npos
                                    && DRW_TextCodec::isUtf8ScalarText(*value->content.s)))) qualified = false;
                        }
                        // Compatible/unqualified text retains its established
                        // route without earning a common/text certificate.
                        if (!qualified) return true;
                        proof.commonCompared = generatedDictionaryCommonEqual(*frozen, actual, map, proof.references, view.binary);
                        if (!proof.commonCompared)
                            diagnosticStage = groups
                                ? "GROUPS staged common-metadata comparison"
                                : "NOD staged common-metadata comparison";
                        return proof.commonCompared;
                    })) {
                if (!decoder.good())
                    diagnosticStage = groups
                        ? "GROUPS standard decoder setup"
                        : "NOD standard decoder setup";
                return false;
            }
            if (proof.references.size() > slots) return false;
            m_generatedRootOutputProofs.push_back(std::move(proof));
        }
        diagnosticStage = "generated root source snapshot comparison";
        diagnosticSuccess = hasUnchangedGeneratedRootSources(false);
        return diagnosticSuccess;
    } catch (...) { return false; }
}

bool dx_iface::finalizeGeneratedRootOutput() noexcept {
    if (!m_generatedRootOutputInspected) return true;
    if (m_generatedRootOutputFinalized) return false;
    try {
        if (!hasUnchangedGeneratedRootSources(true)) return false;
        m_generatedRootOutputFinalized = true; return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedRasterDictionaryOutputSource(bool final) const {
    std::uint32_t output = 0u;
    const auto* frozen = dxfW->dxfWriteImageDictionarySource(output);
    if (!frozen) return m_rasterDictionaryEmitted == 0u;
    const DRW_Dictionary* current = nullptr;
    std::map<dx_data::ImageDefinitionKey, const DRW_ImageDef*> definitions;
    const auto accept = []() { return true; };
    if (!output || output != m_rasterDictionaryEmitted
        || !collectRootedImageDefinitions(*cData, current, definitions, accept, accept) || !current
        || !standardDwgModelsEqual(*frozen, *current, cData->sourceVersion, dwgObjType::DICTIONARY)) return false;
    std::map<dx_data::ImageDefinitionKey, std::uint32_t> emitted;
    if (final) {
        const auto scratch = m_rasterOutputProofs.size() * (sizeof(decltype(emitted)::value_type) + 6u * sizeof(void*));
        if (m_rasterOutputBytes > m_rasterOutputByteLimit || scratch > m_rasterOutputByteLimit - m_rasterOutputBytes) return false;
        for (const auto& proof : m_rasterOutputProofs)
            if (!proof.reactor && !emitted.emplace(proof.definition, proof.emitted).second) return false;
    }
    for (const auto& entry : definitions) {
        const auto* plan = dxfW->dxfWriteImageSource(entry.first);
        const auto* generated = dxfW->dxfWriteGeneratedImageDefinition(entry.first);
        if (!plan || !generated || !rasterDwgModelEqual(plan->definition, *entry.second, cData->sourceVersion, true)) return false;
        if (final) {
            const auto* context = dxfW->getWritingContext();
            if (!context) return false;
            const auto binding = context->sourceHandleToWrittenObjectMap.find(entry.first.second);
            if (binding != context->sourceHandleToWrittenObjectMap.end()
                && dxfW->dxfWriteSourceObjectHasIdentity(entry.first.second, binding->second, "IMAGEDEF", "OBJECTS", output)) continue;
            // Only the pre-existing explicitly authored cross-key route can
            // lack a global source binding. Its per-key field proof remains
            // required; native/decoded imports cannot borrow that exception.
            if (cData->sourceFormat != dx_source_format::Unknown) return false;
            const auto actual = emitted.find(entry.first);
            if (actual == emitted.end()
                || !dxfW->dxfWriteRecordHasIdentity(actual->second, "IMAGEDEF", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(actual->second, output)) return false;
        }
    }
    return !final || dxfW->dxfWriteSourceObjectHasIdentity(frozen->handle, output, "DICTIONARY", "OBJECTS", 0xCu);
}

bool dx_iface::inspectRasterDictionaryOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    const auto profile = rasterOutputProfile(view.compatibilityProfile);
    if (!cData || !dxfW || !dx_raster_output::valid(profile)) return false;
    try {
        std::uint32_t output = 0u;
        const auto* frozen = dxfW->dxfWriteImageDictionarySource(output);
        if (!frozen) return true;
        std::size_t bytes = 0u, items = 0u, extra = 0u;
        const auto charge = [this](std::size_t amount) {
            if (m_rasterOutputBytes > m_rasterOutputByteLimit || amount > m_rasterOutputByteLimit - m_rasterOutputBytes) return false;
            m_rasterOutputBytes += amount; return true;
        };
        if (!output || !estimateDictionaryTypedBytes(*frozen, bytes, items)
            || !generatedDictionaryXdataProjectionBytes(*frozen,extra)
            || !charge(bytes) || !charge(bytes) || !charge(bytes) || !charge(extra)) return false;
        // Charge a decoded comparison model and its reference slots before
        // inspection. This is a bounded modeled-output check, not independent
        // source/text qualification. Shape checks refuse duplicate framing.
        const auto* context = dxfW->getWritingContext();
        if (!context) return false;
        const auto map = [this, context](std::uint32_t source, std::uint32_t& target) {
            target = 0u;
            if (!source) return true;
            if (context->ambiguousSourceHandles.count(source)) return false;
            for (const auto* table : {&context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToWrittenTableMap, &context->sourceHandleToMintedMap}) {
                const auto found = table->find(source);
                if (found != table->end()) { target = found->second; return target != 0u; }
            }
            target = dxfW->remapHandle(source); return target != 0u;
        };
        if (frozen->reactorHandles.size() > 500000u || frozen->extData.size() > 1000000u) return false;
        const auto commonSlots = 2u * frozen->reactorHandles.size() + frozen->extData.size() + 4u;
        if (commonSlots > 1000000u || !charge(commonSlots * sizeof(std::uint32_t))) return false;
        m_rasterDictionaryReferences.reserve(commonSlots);
        const auto reference = [&](std::uint32_t source, std::uint32_t actual) {
            std::uint32_t target = 0u;
            if (!map(source, target) || target != actual) return false;
            if (target) m_rasterDictionaryReferences.push_back(target);
            return true;
        };
        // Independent physical framing/roles, including empty-record refusal.
        // Text decoding/common payload semantics are checked separately below
        // and remain modeled, not independent source/text qualification.
        bool physical = false;
        std::string_view matchedBody;
        std::size_t physicalEntries = 0u;
        if (!dx_raster_output::inspect(view.bytes, view.binary, [&](std::string_view name, std::uint32_t self, std::string_view body) {
                if (name == "DICTIONARY" && !self) return false;
                if (self != output) return true;
                if (name != "DICTIONARY" || physical) return false;
                physical = true;
                matchedBody = body;
                dx_raster_output::Cursor input(body,view.binary,profile); dx_raster_output::Token token;
                input.setRecordContext(name);
                unsigned depth = 0u, selves = 0u, owners = 0u, classes = 0u, hard = 0u, cloning = 0u, reactors = 0u, extensions = 0u;
                std::string_view app; std::size_t reactor = 0u;
                std::size_t entries = 0u; bool pending = false, xdata = false;
                while (!input.done()) {
                    if (!input.next(token)) return false;
                    if (token.code == 102) {
                        if (classes || xdata) return false;
                        if (!token.text.empty() && token.text.front() == '{') {
                            if (++depth > DRW::kMaxDxfApplicationGroupNesting) return false;
                            if (depth == 1u) {
                                app = token.text.substr(1); reactor = 0u;
                                if (app == "ACAD_REACTORS" && ++reactors != 1u) return false;
                                if (app == "ACAD_XDICTIONARY" && ++extensions != 1u) return false;
                            } else if (app == "ACAD_REACTORS" || app == "ACAD_XDICTIONARY") return false;
                        } else if (token.text == "}" && depth) {
                            if (--depth == 0u && ((app == "ACAD_REACTORS" && reactor != frozen->reactorHandles.size())
                                || (app == "ACAD_XDICTIONARY" && reactor != 1u))) return false;
                        } else return false;
                        continue;
                    }
                    std::uint32_t value = 0u;
                    if (depth) {
                        if (app == "ACAD_REACTORS") {
                            if (depth != 1u || token.code != 330 || reactor >= frozen->reactorHandles.size()
                                || !dx_raster_output::integer(token.text, value, 16) || !reference(frozen->reactorHandles[reactor++], value)) return false;
                        } else if (app == "ACAD_XDICTIONARY") {
                            if (depth != 1u || token.code != 360 || reactor++ || !frozen->xDictHandle
                                || !dx_raster_output::integer(token.text, value, 16) || !reference(frozen->xDictHandle, value)) return false;
                        }
                        continue;
                    }
                    if (token.code >= 1000) { if (!classes || pending || (!xdata && token.code != 1001)) return false; xdata = true; continue; }
                    if (xdata) return false;
                    if (!classes && token.code == 5) {
                        if (++selves != 1u || !dx_raster_output::integer(token.text, value, 16) || value != output) return false;
                    } else if (!classes && token.code == 330) {
                        if (++owners != 1u || !dx_raster_output::integer(token.text, value, 16) || value != 0xCu) return false;
                    } else if (token.code == 100) {
                        if (++classes != 1u || token.text != "AcDbDictionary") return false;
                    } else if (classes && token.code == 280 && !pending) {
                        if (++hard != 1u || token.number != frozen->hardOwner) return false;
                    } else if (classes && token.code == 281 && !pending) {
                        if (++cloning != 1u || token.number != frozen->cloning) return false;
                    } else if (classes && token.code == 3 && !pending && !token.text.empty()) pending = true;
                    else if (pending && (token.code == 350 || token.code == 360)) {
                        if (!dx_raster_output::integer(token.text, value, 16) || !value || entries >= DRW_Dictionary::kMaxEntries) return false;
                        if (entries < frozen->m_entries.size()) {
                            const auto& source = frozen->m_entries[entries];
                            const auto role = source.m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                                ? (frozen->hardOwner ? 360 : 350) : static_cast<int>(source.m_dxfHandleCode);
                            if (token.code != role || value != dxfW->dxfWriteImageDefinitionHandle({cData->importGeneration, source.m_handle})) return false;
                        } else if (token.code != 350) return false;
                        ++entries; pending = false;
                    } else return false;
                }
                physicalEntries = entries;
                return !depth && !pending && selves == 1u && owners == 1u && classes == 1u
                    && hard == 1u && cloning == 1u && entries >= frozen->m_entries.size()
                    && reactors == (frozen->reactorHandles.empty() ? 0u : 1u) && extensions == (frozen->xDictHandle ? 1u : 0u);
            },profile) || !physical) return false;
        if (physicalEntries > 1000000u - commonSlots
            || !charge(physicalEntries * (2u * sizeof(std::uint32_t) + 6u * sizeof(void*)))) return false;
        m_rasterDictionaryReferences.reserve(commonSlots + physicalEntries);
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good() || !decoder.decodeRecord<DRW_Dictionary>(matchedBody, [&](const DRW_Dictionary& actual) {
                    if (actual.cloning != frozen->cloning || actual.hardOwner != frozen->hardOwner
                        || actual.m_entries.size() < frozen->m_entries.size()) return false;
                    const auto textProfile = [&](std::string_view value) {
                        return value.find('\\') == std::string_view::npos && value.find('\0') == std::string_view::npos
                            && (view.version >= DRW::AC1021 || std::all_of(value.begin(), value.end(), [](unsigned char c) { return c < 128u; }));
                    };
                    std::set<std::uint32_t> targets;
                    for (std::size_t n = 0u; n < actual.m_entries.size(); ++n) {
                        const auto& entry = actual.m_entries[n];
                        if (!entry.m_handle || !targets.insert(entry.m_handle).second) return false;
                        if (n < frozen->m_entries.size()) {
                            const auto& source = frozen->m_entries[n];
                            using Role = DRW_Dictionary::Entry::DxfHandleCode;
                            const auto role = source.m_dxfHandleCode == Role::Unspecified
                                ? (frozen->hardOwner ? Role::HardOwner : Role::SoftOwner) : source.m_dxfHandleCode;
                            if ((textProfile(source.m_name) && entry.m_name != source.m_name) || entry.m_dxfHandleCode != role
                                || entry.m_handle != dxfW->dxfWriteImageDefinitionHandle({cData->importGeneration, source.m_handle})) return false;
                        } else if (entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner) return false;
                        if (!dxfW->dxfWriteRecordHasIdentity(entry.m_handle, "IMAGEDEF", "OBJECTS")
                            || !dxfW->dxfWriteRecordHasOwner(entry.m_handle, output)) return false;
                        m_rasterDictionaryReferences.push_back(entry.m_handle);
                    }
                    bool qualified = frozen->flags == 0 && frozen->name.empty() && !frozen->hasDataStorageBinaryData();
                    for (const auto& app : frozen->appData) for (const auto& value : app)
                        if (value.dwgCmColorValue() || (value.type() == DRW_Variant::STRING && (!value.c_str() || !textProfile(value.c_str())))) qualified = false;
                    for (const auto* value : frozen->extData)
                        if (!value || value->dwgCmColorValue() || (value->type() == DRW_Variant::STRING && (!value->c_str() || !textProfile(value->c_str())))) qualified = false;
                    if (qualified) {
                        m_rasterDictionaryCommonCompared = generatedDictionaryCommonEqual(*frozen, actual, map, m_rasterDictionaryReferences, view.binary);
                        if (!m_rasterDictionaryCommonCompared) return false;
                    }
                    return true;
                })) return false;
        if (m_rasterDictionaryReferences.size() > commonSlots + physicalEntries) return false;
        m_rasterDictionaryEmitted = output;
        return hasUnchangedRasterDictionaryOutputSource();
    } catch (...) { return false; }
}

bool dx_iface::inspectRasterOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    const auto profile = rasterOutputProfile(view.compatibilityProfile);
    if (!cData || !dxfW || !dx_raster_output::valid(profile) || m_rasterOutputInspected) return false;
    m_rasterOutputInspected = true;
    if (!inspectRasterDictionaryOutput(view)) return false;
    try {
        struct Expected { dxfRW::ImageDefinitionKey key; const DRW_TableEntry* source;
            const DRW_ImageDef* generated; bool reactor; std::uint32_t owner; };
        DRW_ImageDefinitionReactor defaultReactor;
        defaultReactor.m_classVersion = 2;
        std::map<std::uint32_t, Expected> expected;
        const auto canIndex = [&]() {
            const auto slot = sizeof(std::pair<const std::uint32_t, Expected>) + 6u * sizeof(void*) + sizeof(RasterOutputProof);
            return expected.size() < 2u * ImageDefinitionCaptureMaxRecords
                && m_rasterOutputBytes <= m_rasterOutputByteLimit
                && expected.size() + 1u <= (m_rasterOutputByteLimit - m_rasterOutputBytes) / slot;
        };
        for (const auto& definition : cData->imageDefinitions) {
            const auto* source = dxfW->dxfWriteImageSource(definition.first);
            const auto* generated = dxfW->dxfWriteGeneratedImageDefinition(definition.first);
            if (!source || !generated) continue; // unselected records are not roots
            if (!canIndex() || !expected.emplace(generated->handle, Expected{definition.first,
                    &source->definition, generated, false, generated->parentHandle}).second) return false;
            std::map<std::uint32_t, const DRW_ImageDefinitionReactor*> selected;
            for (const auto& reactor : source->selectedReactors)
                selected.emplace(dxfW->dxfWriteImageReactorHandle(definition.first, reactor.handle), &reactor);
            for (const auto& generatedReactor : generated->reactors) {
                std::uint32_t output = 0u, owner = 0u;
                if (!dx_raster_output::integer(generatedReactor.first, output, 16)
                    || !dx_raster_output::integer(generatedReactor.second, owner, 16)) return false;
                const DRW_ImageDefinitionReactor* typed = &defaultReactor;
                const auto match = selected.find(output);
                if (match != selected.end()) typed = match->second;
                if (!canIndex() || !expected.emplace(output, Expected{definition.first, typed, generated, true, owner}).second) return false;
            }
        }
        if (expected.empty()) return true;
        if (expected.size() > 2u * ImageDefinitionCaptureMaxRecords) return false;
        const auto scratch = expected.size() * (sizeof(Expected) + 14u * sizeof(void*) + sizeof(RasterOutputProof));
        if (m_rasterOutputBytes > m_rasterOutputByteLimit || scratch > m_rasterOutputByteLimit - m_rasterOutputBytes) return false;
        m_rasterOutputProofs.reserve(expected.size());
        m_rasterOutputBytes += m_rasterOutputProofs.capacity() * sizeof(RasterOutputProof);
        const auto* context = dxfW->getWritingContext();
        if (!context) return false;
        const auto map = [this, context](std::uint32_t source) {
            if (!source) return 0u;
            if (context->ambiguousSourceHandles.count(source)) return 0u;
            for (const auto* table : {&context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToWrittenTableMap, &context->sourceHandleToMintedMap}) {
                const auto found = table->find(source);
                if (found != table->end()) return found->second;
            }
            return dxfW->remapHandle(source); // preserved identity, finalized below
        };
        std::set<std::uint32_t> seen;
        const auto scratchNodes = expected.size() * (sizeof(Expected) + 14u * sizeof(void*));
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
            const auto found = expected.find(handle);
            if (found == expected.end()) return true;
            if (!seen.insert(handle).second) return false;
            const auto& e = found->second;
            const auto& source = *e.source;
            if (name != (e.reactor ? "IMAGEDEF_REACTOR" : "IMAGEDEF")) return false;
            // Explicit projection profile. Other semantic strings remain on
            // the compatible encoder route, not falsely independently decoded.
            const auto textProfile = [&](std::string_view value) {
                if (value.find('\\') != std::string_view::npos || value.find('\0') != std::string_view::npos) return false;
                return view.version >= DRW::AC1021 || std::all_of(value.begin(), value.end(),
                    [](unsigned char c) { return c < 128u; });
            };
            const auto variantProfile = [&](const DRW_Variant& v) {
                return !v.dwgCmColorValue()
                    && (v.type() != DRW_Variant::STRING || (v.content.s && textProfile(*v.content.s)));
            };
            if (source.flags != 0 || source.hasDataStorageBinaryData()) return true;
            if (!e.reactor && !textProfile(static_cast<const DRW_ImageDef&>(source).name)) return true;
            for (const auto& group : source.appData) for (const auto& v : group) if (!variantProfile(v)) return true;
            for (const auto& v : source.extData) if (!v || !variantProfile(*v)) return true;
            RasterOutputProof proof;
            proof.definition = e.key; proof.sourceReactor = e.reactor ? source.handle : 0u;
            proof.reactor = e.reactor;
            proof.emitted = handle;
            proof.owner = e.owner;
            if (e.reactor && source.handle && map(source.parentHandle) != proof.owner) return false;
            proof.extension = map(source.xDictHandle);
            std::size_t slots = 4u + source.reactorHandles.size() + source.extData.size()
                + (e.reactor ? 0u : e.generated->reactors.size());
            for (const auto& app : source.appData) {
                if (app.size() > 1000000u || slots > 1000000u - app.size()) return false;
                slots += app.size();
            }
            if (slots > 1000000u || m_rasterOutputBytes > m_rasterOutputByteLimit
                || scratchNodes > m_rasterOutputByteLimit - m_rasterOutputBytes
                || slots > (m_rasterOutputByteLimit - m_rasterOutputBytes - scratchNodes) / sizeof(std::uint32_t)) return false;
            proof.references.reserve(slots);
            dx_raster_output::Match match(body,view.binary,profile);
            const auto reference = [&](int code, std::uint32_t target, bool outputId = false) {
                const auto output = outputId ? target : map(target);
                if (target && !output) return false;
                if (proof.references.size() >= 1000000u) return false;
                if (output) proof.references.push_back(output);
                return match.handle(code, output);
            };
            const auto value = [&](const DRW_Variant& v) {
                const int code = v.code();
                if (isDxfTranslatedHandleCode(code)) {
                    std::uint64_t target = 0;
                    if (!dx_standard_output::handleValue(v, target) || target > UINT32_MAX) return false;
                    return reference(code, static_cast<std::uint32_t>(target));
                }
                switch (v.type()) {
                case DRW_Variant::STRING:
                    if (!v.content.s) return false;
                    if (dx_raster_output::kind(code,profile) == dx_raster_output::Kind::Bytes) {
                        const auto& hex = *v.content.s;
                        if (hex.size() % 2u) return false;
                        const std::size_t chunk = code == 1004 ? 127u : 255u;
                        for (std::size_t offset = 0; offset < hex.size() || (offset == 0 && hex.empty()); offset += 2u * chunk) {
                            std::array<char, 255> bytes{};
                            const auto count = std::min(chunk, (hex.size() - offset) / 2u);
                            for (std::size_t i = 0; i < count; ++i) {
                                unsigned byte = 0;
                                if (!dx_raster_output::integer(std::string_view(hex).substr(offset + 2u * i, 2u), byte, 16)) return false;
                                bytes[i] = static_cast<char>(byte);
                            }
                            if (!match.bytes(code, {bytes.data(), count})) return false;
                        }
                        return true;
                    }
                    if (code == 102 && !v.content.s->empty() && v.content.s->front() != '{' && *v.content.s != "}")
                        return match.text(code, "{" + *v.content.s);
                    return match.text(code, *v.content.s);
                case DRW_Variant::INTEGER: {
                    // Signed 16-bit binary transport preserves unsigned flag
                    // bits. ASCII spells the public integer value instead.
                    const auto expected = view.binary && ((code >= 60 && code <= 79)
                        || (code >= 170 && code <= 179) || (code >= 270 && code <= 289)
                        || (code >= 370 && code <= 389) || (code >= 400 && code <= 409)
                        || code == 1070) ? static_cast<std::int16_t>(v.i_val()) : v.i_val();
                    return match.number(code, expected);
                }
                case DRW_Variant::INTEGER64: return match.number(code, v.i64_val());
                case DRW_Variant::DOUBLE: return match.real(code, v.d_val());
                case DRW_Variant::COORD: return v.coord() && match.real(code, v.coord()->x)
                    && match.real(code + 10, v.coord()->y) && match.real(code + 20, v.coord()->z);
                case DRW_Variant::BINARY: {
                    if (!v.binary()) return false;
                    const auto& bytes = *v.binary();
                    for (std::size_t offset = 0; offset < bytes.size() || (offset == 0 && bytes.empty()); offset += 127u) {
                        const auto count = std::min<std::size_t>(127u, bytes.size() - offset);
                        const auto* ptr = count ? reinterpret_cast<const char*>(bytes.data() + offset) : "";
                        if (!match.bytes(code, {ptr, count})) return false;
                    }
                    return true;
                }
                default: return false;
                }
            };
            const auto group = [&](const char* marker, const auto& targets, int code) {
                if (!match.text(102, marker)) return false;
                for (const auto target : targets) if (!reference(code, target)) return false;
                return match.text(102, "}");
            };
            bool hasReactors = false, hasDictionary = false;
            for (const auto& app : source.appData) {
                hasReactors = hasReactors || dx_standard_output::appName(app) == "ACAD_REACTORS";
                hasDictionary = hasDictionary || dx_standard_output::appName(app) == "ACAD_XDICTIONARY";
            }
            if (!match.handle(5, handle) || !reference(330, proof.owner, true)) return false;
            if (e.reactor && !source.reactorHandles.empty() && !hasReactors
                && !group("{ACAD_REACTORS", source.reactorHandles, 330)) return false;
            if (source.xDictHandle && (!e.reactor || !hasDictionary)
                && !group("{ACAD_XDICTIONARY", std::array<std::uint32_t, 1>{{source.xDictHandle}}, 360)) return false;
            for (const auto& app : source.appData) {
                const auto marker = dx_standard_output::appName(app);
                if (!e.reactor && (marker == "ACAD_REACTORS" || marker == "ACAD_XDICTIONARY")) continue;
                for (const auto& v : app) if (!value(v)) return false;
            }
            if (e.reactor) {
                if (!match.text(100, "AcDbRasterImageDefReactor") || !match.number(90, 2)
                    || !reference(330, proof.owner, true)) return false;
            } else {
                if (!match.text(102, "{ACAD_REACTORS")) return false;
                for (const auto target : source.reactorHandles) {
                    const bool replaced = dxfW->dxfWriteImageReactorHandle(e.key, target) != 0u;
                    if (!replaced && !reference(330, target)) return false;
                }
                for (const auto& reactor : e.generated->reactors) {
                    std::uint32_t target = 0;
                    if (!dx_raster_output::integer(reactor.first, target, 16) || !reference(330, target, true)) return false;
                }
                const auto& definition = static_cast<const DRW_ImageDef&>(source);
                if (!match.text(102, "}") || !match.text(100, "AcDbRasterImageDef")
                    || !match.number(90, definition.imgVersion) || !match.text(1, definition.name)
                    || !match.real(10, definition.u) || !match.real(20, definition.v)
                    || !match.real(11, definition.up) || !match.real(21, definition.vp)
                    || !match.number(280, definition.loaded) || !match.number(281, definition.resolution)) return false;
            }
            for (const auto& v : source.extData) if (!value(*v)) return false;
            if (!match.done()) return false;
            const auto cost = proof.references.capacity() * sizeof(std::uint32_t);
            if (m_rasterOutputBytes > m_rasterOutputByteLimit || cost > m_rasterOutputByteLimit - m_rasterOutputBytes)
                return false;
            m_rasterOutputBytes += cost;
            m_rasterOutputProofs.push_back(std::move(proof));
            return true;
        },profile) && seen.size() == expected.size();
    } catch (...) { return false; }
}

bool dx_iface::finalizeRasterOutputProofs() noexcept {
    if (!m_rasterOutputInspected) return true; // no inspector/record, no certificate
    if (!cData || !dxfW || m_rasterOutputFinalized) return false;
    try {
        if (!hasUnchangedRasterDictionaryOutputSource(true)) return false;
        for (const auto reference : m_rasterDictionaryReferences)
            if (dxfW->dxfWriteRecordHandleCount(reference) != 1u) return false;
        if (m_rasterEntitySectionsInspected != 3u) return false;
        struct ImageSource { const dx_ifaceImg* image; std::uint32_t owner; bool blocks; };
        std::map<std::uint32_t, ImageSource> sourceImages;
        if (!visitRasterSourceImages(*cData, *dxfW, [](bool) { return true; },
            [&](const dx_ifaceBlock& block, const std::string& key, bool blocks,
                const dx_ifaceImg& image, const DRW_ImageDef&) {
                const auto owner = rasterSourceOwner(*dxfW, block, key, image);
                if (sourceImages.size() >= ImageDefinitionCaptureMaxRecords
                    || m_rasterOutputBytes > m_rasterOutputByteLimit
                    || sourceImages.size() + 1u > (m_rasterOutputByteLimit - m_rasterOutputBytes) / (sizeof(ImageSource) + 6u * sizeof(void*))
                    || !sourceImages.emplace(image.handle, ImageSource{&image, owner, blocks}).second) return false;
            return true;
        })) return false;
        // Check each source once, not once per generated child in a shared
        // definition. Compatible/unqualified text does not waive this guard.
        for (const auto& source : cData->imageDefinitions) {
            const auto* plan = dxfW->dxfWriteImageSource(source.first);
            if (!plan) continue;
            const auto version = cData->dwgReadOutcome.sourceVersion;
            if (!rasterDwgModelEqual(plan->definition, source.second, version, true)) return false;
            for (const auto& reactor : plan->selectedReactors) {
                const auto actual = cData->imageDefinitionReactors.find({source.first.first, reactor.handle});
                if (actual == cData->imageDefinitionReactors.end()
                    || !rasterDwgModelEqual(reactor, actual->second, version, false)) return false;
            }
        }
        for (const auto& image : m_rasterImageEdges) {
            const auto& proof = image.second;
            const auto source = sourceImages.find(proof.source);
            if (source == sourceImages.end()
                || source->second.image->eType != DRW::IMAGE
                || source->second.image->sourceImportGeneration != proof.sourceDefinition.first
                || source->second.image->ref != proof.sourceDefinition.second
                || source->second.image->m_imageDefReactorHandle != proof.sourceReactor
                || source->second.owner != proof.owner || source->second.blocks != proof.blocks
                || cData->imageDefinitions.count(proof.sourceDefinition) != 1u) return false;
            if (!dxfW->dxfWriteSourceEntityHasIdentity(proof.source, proof.emitted, "IMAGE",
                    proof.blocks ? "BLOCKS" : "ENTITIES", proof.owner)
                || !dxfW->dxfWriteRecordHasIdentity(proof.definition, "IMAGEDEF", "OBJECTS")
                || !dxfW->dxfWriteRecordHasIdentity(proof.reactor, "IMAGEDEF_REACTOR", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(proof.reactor, proof.emitted)) return false;
        }
        for (const auto& proof : m_rasterOutputProofs) {
            if (cData->imageDefinitions.count(proof.definition) != 1u) return false;
            if (!dxfW->dxfWriteRecordHasIdentity(proof.emitted,
                    proof.reactor ? "IMAGEDEF_REACTOR" : "IMAGEDEF", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(proof.emitted, proof.owner)) return false;
            if (proof.extension && (!dxfW->dxfWriteRecordHasIdentity(proof.extension, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(proof.extension, proof.emitted))) return false;
            if (proof.reactor && !dxfW->dxfWriteRecordHasIdentity(proof.owner, "IMAGE", "ENTITIES")
                && !dxfW->dxfWriteRecordHasIdentity(proof.owner, "IMAGE", "BLOCKS")) return false;
            if (!proof.reactor && !dxfW->dxfWriteRecordHasIdentity(proof.owner, "DICTIONARY", "OBJECTS")) return false;
            for (const auto target : proof.references) if (dxfW->dxfWriteRecordHandleCount(target) != 1u) return false;
        }
        m_rasterOutputFinalized = true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectDxfSunStudyOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (!cData || !dxfW || m_sunStudyOutputInspected || !hasUnchangedSunStudyOutputGraph()
        || m_extensionSunStudyHandles.size() != 1u) return false;
    try {
        const auto& source = cData->sunStudies.front();
        const auto emitted = dxfW->remapHandle(source.handle);
        const auto owner = dxfW->remapHandle(source.parentHandle);
        const auto root = dxfW->remapHandle(cData->namedObjectDictionary.handle);
        static constexpr std::uint32_t group = 0xDu;
        if (emitted == 0u || emitted == DRW::NoHandle || owner == 0u || owner == DRW::NoHandle
            || root == 0u || root == DRW::NoHandle || emitted == owner || owner == root || emitted == root
            || group == emitted || group == owner || group == root)
            return false;
        const auto rootEntry = std::find_if(m_sunStudyRootSnapshot->m_entries.begin(),
            m_sunStudyRootSnapshot->m_entries.end(), [&](const auto& entry) { return entry.m_handle == source.parentHandle; });
        if (rootEntry == m_sunStudyRootSnapshot->m_entries.end() || m_sunStudyOwnerSnapshot->m_entries.size() != 1u)
            return false;
        const auto sourceGroupEntry = std::find_if(m_sunStudyRootSnapshot->m_entries.begin(),
            m_sunStudyRootSnapshot->m_entries.end(), [](const auto& entry) {
                return asciiIdentifierEquals(entry.m_name, "ACAD_GROUP");
            });
        const auto sourcePlotStyleEntry = std::find_if(m_sunStudyRootSnapshot->m_entries.begin(),
            m_sunStudyRootSnapshot->m_entries.end(), [](const auto& entry) {
                return asciiIdentifierEquals(entry.m_name, "ACAD_PLOTSTYLENAME");
            });
        // The R2000+ writer synthesizes its standard ACAD_PLOTSTYLENAME
        // dictionary edge when the source NOD does not carry one. Include that
        // writer-owned edge in the exact root shape while keeping the
        // SUNSTUDY owner and ACAD_GROUP checks tied to their expected handles.
        const auto expectedRootEntries = m_sunStudyRootSnapshot->m_entries.size()
            + (sourceGroupEntry == m_sunStudyRootSnapshot->m_entries.end() ? 1u : 0u)
            + (sourcePlotStyleEntry == m_sunStudyRootSnapshot->m_entries.end() ? 1u : 0u);
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good()) return false;
        std::size_t seen = 0u, rootSeen = 0u, ownerSeen = 0u, groupSeen = 0u;
        bool recordNameMatches = false;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [emitted, owner, root, &recordNameMatches](std::string_view name, std::uint32_t handle) {
                if (handle != emitted && handle != owner && handle != root && handle != group) return false;
                recordNameMatches = handle == emitted ? name == "SUNSTUDY" : name == "DICTIONARY";
                return true;
            },
            [&](const dx_standard_output::Shape& shape, std::string_view body) {
                if (!recordNameMatches) return false;
                if (shape.handle == owner || shape.handle == root || shape.handle == group) {
                    if (shape.kind != dx_standard_output::Family::Dictionary) return false;
                    if (shape.handle == group) {
                        if (++groupSeen != 1u || !shape.valid || shape.self != 1u || shape.owner != 1u
                            || shape.subclass != 1u || shape.hardOwner > 1u || shape.cloning != 1u
                            || shape.depth != 0u || shape.pointNext != 0 || shape.entryPending || shape.xdata) return false;
                        return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                            return actual.handle == group && actual.parentHandle == root
                                && actual.hardOwner == 0 && actual.cloning == 1
                                && actual.m_entries.empty() && actual.xDictHandle == 0u
                                && actual.reactorHandles.empty() && actual.appData.empty() && actual.extData.empty();
                        });
                    }
                    if (!shape.complete()) return false;
                    const bool isRoot = shape.handle == root;
                    if ((isRoot ? ++rootSeen : ++ownerSeen) != 1u) return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        const auto& expectedName = isRoot ? rootEntry->m_name : m_sunStudyOwnerSnapshot->m_entries.front().m_name;
                        const auto expectedTarget = isRoot ? owner : emitted;
                        const auto plotStyleCount = std::count_if(actual.m_entries.begin(), actual.m_entries.end(),
                            [](const auto& entry) { return asciiIdentifierEquals(entry.m_name, "ACAD_PLOTSTYLENAME"); });
                        const bool plotStyleMatches = plotStyleCount == 1u
                            && std::all_of(actual.m_entries.begin(), actual.m_entries.end(), [&](const auto& entry) {
                                if (!asciiIdentifierEquals(entry.m_name, "ACAD_PLOTSTYLENAME")) return true;
                                if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                                    || entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                                    return false;
                                return sourcePlotStyleEntry == m_sunStudyRootSnapshot->m_entries.end()
                                    || entry.m_handle == dxfW->remapHandle(sourcePlotStyleEntry->m_handle);
                            });
                        return actual.handle == shape.handle && actual.parentHandle == (isRoot ? 0u : root)
                            && actual.hardOwner == 0 && actual.cloning == 1
                            && actual.xDictHandle == 0u && actual.reactorHandles.empty()
                            && actual.appData.empty() && actual.extData.empty()
                            && actual.m_entries.size() == (isRoot ? expectedRootEntries : 1u)
                            && (!isRoot || plotStyleMatches)
                            && (!isRoot || std::count_if(actual.m_entries.begin(), actual.m_entries.end(),
                                [&](const auto& entry) { return entry.m_name == "ACAD_GROUP" && entry.m_handle == group
                                    && entry.m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner; }) == 1)
                            && std::count_if(actual.m_entries.begin(), actual.m_entries.end(),
                                [&](const auto& entry) { return entry.m_name == expectedName && entry.m_handle == expectedTarget
                                    && entry.m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner; }) == 1;
                    });
                }
                if (++seen != 1u || shape.kind != dx_standard_output::Family::Other) return false;
                return decoder.decodeRecord<DRW_SunStudy>(body, [&](const DRW_SunStudy& actual) {
                    return actual.handle == emitted && actual.parentHandle == owner
                        && actual.reactorHandles.size() == 1u && actual.reactorHandles.front() == owner
                        && actual.hasCompleteDxfArrays()
                        && dx_sunstudy_dxf_profile::samePayload(source, actual);
                });
            });
        m_sunStudyOutputInspected = inspected && seen == 1u && rootSeen == 1u && ownerSeen == 1u && groupSeen == 1u;
        return m_sunStudyOutputInspected;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedSunStudyOutputGraph() const noexcept {
    if (!cData || !m_sunStudyRootSnapshot || !m_sunStudyOwnerSnapshot
        || !cData->hasBoundDxfSunStudyGraph()
        || !standardDwgModelsEqual(cData->namedObjectDictionary, *m_sunStudyRootSnapshot,
                                   cData->sourceVersion, dwgObjType::DICTIONARY)) return false;
    const auto& study = cData->sunStudies.front();
    const DRW_Dictionary* owner = nullptr;
    for (const auto& dictionary : cData->dictionaries)
        if (dictionary.handle == study.parentHandle) {
            if (owner) return false;
            owner = &dictionary;
        }
    return owner && standardDwgModelsEqual(*owner, *m_sunStudyOwnerSnapshot,
                                            cData->sourceVersion, dwgObjType::DICTIONARY);
}
