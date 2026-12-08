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
bool dx_iface::inspectDwgDictionaryVars(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DICTIONARYVAR DWG output proof rejected: "
                      << reason << '\n';
        return false;
    };
    if (m_dwgDictionaryVarOutputSources.empty())
        return true;
    if (m_dwgDictionaryVarsInspected || dxfW == nullptr
        || view.version != m_dwgDictionaryVarTargetVersion
        || view.binary != m_dwgDictionaryVarOutputBinary
        || !hasUnchangedDwgDictionaryVars())
        return reject("source snapshot or output format changed");
    try {
        const auto map = [this](std::uint32_t source,
                                std::uint32_t& output) {
            const auto* context = dxfW->getWritingContext();
            if (context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            output = dxfW->remapHandle(source);
            return source == 0u
                || (output != 0u && output != DRW::NoHandle);
        };
        const auto nodSnapshot = m_dwgDictionaryVarOutputDictionaries.find(
            cData->namedObjectDictionary.handle);
        std::uint32_t emittedNod = 0u;
        if (nodSnapshot == m_dwgDictionaryVarOutputDictionaries.end()
            || !map(cData->namedObjectDictionary.handle, emittedNod)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS"))
            return reject("root dictionary snapshot or output is missing");

        std::map<std::uint32_t, DRW_Dictionary> expectedOwners;
        std::map<UTF8STRING, std::uint32_t> expectedRootEdges;
        for (const auto& item : m_dwgDictionaryVarOutputDictionaries) {
            if (item.first == cData->namedObjectDictionary.handle)
                continue;
            const DRW_Dictionary& sourceOwner = item.second;
            std::uint32_t emittedOwner = 0u;
            if (sourceOwner.parentHandle != cData->namedObjectDictionary.handle
                || !map(sourceOwner.handle, emittedOwner)
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedOwner, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emittedOwner, emittedNod))
                return reject("variable owner dictionary role did not emit");
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry : nodSnapshot->second.m_entries) {
                if (entry.m_handle != sourceOwner.handle)
                    continue;
                ++rootMatches;
                if (!expectedRootEdges.emplace(entry.m_name, emittedOwner).second)
                    return reject("variable owner NOD key is ambiguous");
            }
            if (rootMatches != 1u)
                return reject("variable owner NOD edge is missing or aliased");
            DRW_Dictionary expectedOwner = sourceOwner;
            if (!map(expectedOwner.handle, expectedOwner.handle)
                || !map(expectedOwner.parentHandle, expectedOwner.parentHandle))
                return reject("owner dictionary handles are unmapped");
            if (expectedOwner.xDictHandle != 0u
                && !map(expectedOwner.xDictHandle, expectedOwner.xDictHandle))
                return reject("owner dictionary extension handle is unmapped");
            for (std::uint32_t& reactor : expectedOwner.reactorHandles)
                if (!map(reactor, reactor))
                    return reject("owner dictionary reactor handle is unmapped");
            for (DRW_Dictionary::Entry& entry : expectedOwner.m_entries) {
                if (!map(entry.m_handle, entry.m_handle))
                    return reject("owner dictionary child handle is unmapped");
                if (entry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified)
                    entry.m_dxfHandleCode = expectedOwner.hardOwner
                        ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                        : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
            }
            if (!expectedOwners.emplace(emittedOwner, std::move(expectedOwner)).second)
                return reject("variable owner output handle is ambiguous");
        }
        if (expectedOwners.empty() || expectedRootEdges.size() != expectedOwners.size())
            return reject("variable owner output graph is incomplete");
        std::map<std::uint32_t, const DwgDictionaryVarOutputSource*> expected;
        for (const auto& item : m_dwgDictionaryVarOutputSources) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (!map(item.first, emitted)
                || !map(item.second.model.parentHandle, owner)
                || expectedOwners.count(owner) != 1u
                || !expected.emplace(emitted, &item.second).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARYVAR", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
                return reject("DICTIONARYVAR source identity or owner mapping is ambiguous");
        }
        if (expected.size() != m_dwgDictionaryVarOutputSources.size())
            return reject("DICTIONARYVAR output handle map is incomplete");

        const auto normalizeDxfCommon = [](
                DRW_TableEntry& expectedModel) {
            expectedModel.setDwgCommonObjectState(0, 0u, false);
            expectedModel.setDwgCommonLinkTailValidated(false);
            if (!expectedModel.reactorHandles.empty()) {
                std::list<DRW_Variant> reactors;
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const std::uint32_t handle :
                     expectedModel.reactorHandles)
                    reactors.emplace_back(330, proxyHandleString(handle));
                reactors.emplace_back(102, UTF8STRING("}"));
                expectedModel.appData.push_front(std::move(reactors));
            }
        };
        for (auto& owner : expectedOwners)
            normalizeDxfCommon(owner.second);

        std::unordered_set<std::uint32_t> seenVariables, seenOwners;
        bool rootSeen = false, namesMatch = true;
        const auto inspect = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool variable = expected.count(handle) != 0u;
                const bool dictionary = expectedOwners.count(handle) != 0u
                    || handle == emittedNod;
                if (variable && !asciiIdentifierEquals(name, "DICTIONARYVAR"))
                    namesMatch = false;
                if (dictionary && !asciiIdentifierEquals(name, "DICTIONARY"))
                    namesMatch = false;
                return variable || dictionary;
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                const auto ownerEntry = expectedOwners.find(shape.handle);
                if (shape.handle == emittedNod || ownerEntry != expectedOwners.end()) {
                    if (shape.kind != dx_standard_output::Family::Dictionary)
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    if (ownerEntry != expectedOwners.end()) {
                        if (!seenOwners.insert(shape.handle).second)
                            return false;
                        return decoder.decodeRecord<DRW_Dictionary>(
                            body, [&](const DRW_Dictionary& actual) {
                                return standardDwgModelsEqual(ownerEntry->second,
                                    actual, view.version,
                                    dwgObjType::DICTIONARY);
                            });
                    }
                    if (rootSeen)
                        return false;
                    rootSeen = true;
                    return decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            if (actual.handle != emittedNod || actual.parentHandle != 0u)
                                return false;
                            for (const auto& root : expectedRootEdges) {
                                const auto count = std::count_if(
                                    actual.m_entries.begin(), actual.m_entries.end(),
                                    [&root](const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name == root.first
                                            && entry.m_handle == root.second;
                                    });
                                const auto aliases = std::count_if(
                                    actual.m_entries.begin(), actual.m_entries.end(),
                                    [&root](const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name == root.first
                                            || entry.m_handle == root.second;
                                    });
                                if (count != 1 || aliases != 1)
                                    return false;
                            }
                            return true;
                        });
                }
                const auto source = expected.find(shape.handle);
                if (source == expected.end()
                    || shape.kind != dx_standard_output::Family::Other
                    || !seenVariables.insert(shape.handle).second)
                    return false;
                const DRW_DictionaryVar& model =
                    source->second->model;
                std::uint32_t owner = 0u;
                if (!map(model.parentHandle, owner))
                    return false;
                DRW_RawDxfObject expectedRaw;
                expectedRaw.name = "DICTIONARYVAR";
                expectedRaw.handle = model.handle;
                expectedRaw.parentHandle = model.parentHandle;
                expectedRaw.m_version = view.version;
                expectedRaw.groups.emplace_back(
                    5, proxyHandleString(model.handle));
                if (!model.reactorHandles.empty()) {
                    expectedRaw.groups.emplace_back(102,
                                                    "{ACAD_REACTORS");
                    for (const std::uint32_t reactor : model.reactorHandles)
                        expectedRaw.groups.emplace_back(
                            330, proxyHandleString(reactor));
                    expectedRaw.groups.emplace_back(102, "}");
                }
                expectedRaw.groups.emplace_back(
                    330, proxyHandleString(model.parentHandle));
                expectedRaw.groups.emplace_back(
                    100, "DictionaryVariables");
                expectedRaw.groups.emplace_back(280, model.m_schema);
                expectedRaw.groups.emplace_back(1, model.m_value);
                if (!dx_standard_output::rawScalarTransportEqual(
                        expectedRaw.groups, body, view, map, false,
                        DRW::kMaxDxfBinaryPayloadBytes, false,
                        dx_standard_output::RawHandleTransport::ObjectScopes))
                    return false;

                DRW_DictionaryVar expectedModel = model;
                expectedModel.handle = shape.handle;
                expectedModel.parentHandle = owner;
                if (expectedModel.xDictHandle != 0u
                    && !map(expectedModel.xDictHandle,
                            expectedModel.xDictHandle))
                    return false;
                for (std::uint32_t& reactor :
                     expectedModel.reactorHandles)
                    if (!map(reactor, reactor))
                        return false;
                normalizeDxfCommon(expectedModel);
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_DictionaryVar>(
                    body, [&](const DRW_DictionaryVar& actual) {
                        return standardDwgCommonEqual(
                                   expectedModel, actual, view.version)
                            && actual.m_schema == model.m_schema
                            && actual.m_value == model.m_value;
                    });
            });
        const bool outputMatches = inspect && namesMatch && rootSeen
            && seenOwners.size() == expectedOwners.size()
            && seenVariables.size() == expected.size();
        if (!outputMatches)
            return reject("staged identities, owner dictionary or raw fields differ");

        const auto qualifySource = [this](std::uint32_t handle) {
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, handle};
            return cData->m_opaqueDwgSourceFrameIdentities.count(key) == 0u
                || recordOpaqueDwgOutputQualification(handle);
        };
        for (const auto& item : m_dwgDictionaryVarOutputSources)
            if (!qualifySource(item.first))
                return reject("DICTIONARYVAR source identity could not be qualified");
        for (const auto& dictionary : m_dwgDictionaryVarOutputDictionaries)
            if (dictionary.first != cData->namedObjectDictionary.handle
                && !qualifySource(dictionary.first))
                return reject("variable owner identity could not be qualified");
        m_dwgDictionaryVarsInspected = true;
        return true;
    } catch (...) {
        return reject("allocation or decoder exception");
    }
}

bool dx_iface::inspectDwgScales(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "SCALE DWG output proof rejected: " << reason
                      << '\n';
        return false;
    };
    if (m_dwgScaleOutputSources.empty())
        return true;
    if (m_dwgScalesInspected)
        return reject("OBJECTS proof was already consumed");
    if (dxfW == nullptr)
        return reject("DXF writer is unavailable");
    if (view.version != m_dwgScaleTargetVersion)
        return reject("OBJECTS view version differs from prepared target");
    if (view.binary != m_dwgScaleOutputBinary)
        return reject("OBJECTS view encoding differs from prepared target");
    if (!hasUnchangedDwgScales())
        return reject("source snapshot changed after preparation");
    try {
        const auto map = [this](std::uint32_t source,
                                std::uint32_t& output) {
            const auto* context = dxfW->getWritingContext();
            if (context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            output = dxfW->remapHandle(source);
            return source == 0u
                || (output != 0u && output != DRW::NoHandle);
        };
        const DRW_Scale& first =
            m_dwgScaleOutputSources.begin()->second.model;
        const auto scaleDictionary =
            m_dwgScaleOutputDictionaries.find(first.parentHandle);
        const auto nod = m_dwgScaleOutputDictionaries.find(
            cData->namedObjectDictionary.handle);
        if (scaleDictionary == m_dwgScaleOutputDictionaries.end()
            || nod == m_dwgScaleOutputDictionaries.end())
            return reject("rooted scale dictionary snapshot is missing");
        std::uint32_t emittedOwner = 0u, emittedNod = 0u;
        if (!map(first.parentHandle, emittedOwner)
            || !map(cData->namedObjectDictionary.handle, emittedNod)
            || scaleDictionary->second.parentHandle
                != cData->namedObjectDictionary.handle
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedOwner, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedOwner, emittedNod)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS"))
            return reject("ACAD_SCALELIST dictionary owner role did not emit");

        std::map<std::uint32_t, const DwgScaleOutputSource*> expected;
        for (const auto& item : m_dwgScaleOutputSources) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (!map(item.first, emitted)
                || !map(item.second.model.parentHandle, owner)
                || owner != emittedOwner
                || !expected.emplace(emitted, &item.second).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "SCALE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner))
                return reject("SCALE identity or owner mapping is ambiguous");
        }
        if (expected.size() != m_dwgScaleOutputSources.size())
            return reject("SCALE output handle map is incomplete");

        DRW_Dictionary expectedDictionary = scaleDictionary->second;
        if (!map(expectedDictionary.handle, expectedDictionary.handle)
            || !map(expectedDictionary.parentHandle,
                    expectedDictionary.parentHandle))
            return reject("ACAD_SCALELIST dictionary handles are unmapped");
        if (expectedDictionary.xDictHandle != 0u
            && !map(expectedDictionary.xDictHandle,
                    expectedDictionary.xDictHandle))
            return reject("ACAD_SCALELIST extension dictionary is unmapped");
        for (std::uint32_t& reactor : expectedDictionary.reactorHandles)
            if (!map(reactor, reactor))
                return reject("ACAD_SCALELIST reactor handle is unmapped");
        for (DRW_Dictionary::Entry& entry : expectedDictionary.m_entries) {
            if (!map(entry.m_handle, entry.m_handle))
                return reject("ACAD_SCALELIST target handle is unmapped");
            if (entry.m_dxfHandleCode
                == DRW_Dictionary::Entry::DxfHandleCode::Unspecified) {
                entry.m_dxfHandleCode = expectedDictionary.hardOwner
                    ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                    : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
            }
        }
        const auto normalizeDxfCommon = [](
                DRW_TableEntry& expectedModel) {
            expectedModel.setDwgCommonObjectState(0, 0u, false);
            expectedModel.setDwgCommonLinkTailValidated(false);
            if (!expectedModel.reactorHandles.empty()) {
                std::list<DRW_Variant> reactors;
                // DRW_TableEntry::parseCode stores the application name
                // without the framing brace in the typed appData view.
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const std::uint32_t handle :
                     expectedModel.reactorHandles)
                    reactors.emplace_back(330, proxyHandleString(handle));
                reactors.emplace_back(102, UTF8STRING("}"));
                expectedModel.appData.push_front(std::move(reactors));
            }
        };
        normalizeDxfCommon(expectedDictionary);

        std::unordered_set<std::uint32_t> seenScales;
        bool namesMatch = true, dictionarySeen = false;
        const char* failureReason = "selected staged record validation failed";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool isScale = asciiIdentifierEquals(name, "SCALE");
                const bool isOwner = handle == emittedOwner;
                if (isScale && expected.count(handle) == 0u)
                    namesMatch = false;
                if (isOwner
                    && !asciiIdentifierEquals(name, "DICTIONARY"))
                    namesMatch = false;
                return isScale || isOwner;
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                if (shape.handle == emittedOwner) {
                    if (dictionarySeen
                        || shape.kind
                            != dx_standard_output::Family::Dictionary) {
                        failureReason = "root dictionary record shape is duplicated or invalid";
                        return false;
                    }
                    dictionarySeen = true;
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            const bool equal = standardDwgModelsEqual(
                                expectedDictionary, actual, view.version,
                                dwgObjType::DICTIONARY);
                            if (!equal)
                                failureReason = "ACAD_SCALELIST dictionary fields or membership differ";
                            return equal;
                        });
                    if (!decoded
                        && std::string_view(failureReason)
                            == "selected staged record validation failed")
                        failureReason = "ACAD_SCALELIST dictionary could not be decoded";
                    return decoded;
                }
                const auto source = expected.find(shape.handle);
                if (source == expected.end()
                    || shape.kind != dx_standard_output::Family::Other
                    || !seenScales.insert(shape.handle).second) {
                    failureReason = "SCALE record identity, shape, or uniqueness is invalid";
                    return false;
                }
                const DRW_Scale& model = source->second->model;
                std::uint32_t owner = 0u;
                if (!map(model.parentHandle, owner)) {
                    failureReason = "SCALE owner handle could not be mapped";
                    return false;
                }
                if (!scaleRawTransportEqual(model, body, view, map)) {
                    failureReason = "SCALE raw DXF fields or handle roles differ";
                    return false;
                }

                DRW_Scale expectedModel = model;
                expectedModel.handle = shape.handle;
                expectedModel.parentHandle = owner;
                for (std::uint32_t& reactor :
                     expectedModel.reactorHandles) {
                    if (!map(reactor, reactor)) {
                        failureReason = "SCALE reactor handle could not be mapped";
                        return false;
                    }
                }
                normalizeDxfCommon(expectedModel);
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_Scale>(
                    body, [&](const DRW_Scale& actual) {
                        const bool equal = standardDwgCommonEqual(
                                   expectedModel, actual, view.version)
                            && scaleFieldsEqual(model, actual);
                        if (!equal)
                            failureReason = "decoded SCALE model fields or common links differ";
                        return equal;
                    });
            });
        m_dwgScalesInspected = inspected && namesMatch && dictionarySeen
            && seenScales.size() == expected.size();
        if (!m_dwgScalesInspected) {
            if (!namesMatch)
                failureReason = "staged output contains an unexpected SCALE or owner record";
            else if (!dictionarySeen)
                failureReason = "rooted ACAD_SCALELIST dictionary was not inspected";
            else if (inspected && seenScales.size() != expected.size())
                failureReason = "staged SCALE output count does not match source snapshot";
            if (debug)
                std::cerr << "SCALE DWG output proof diagnostics: selected-scan="
                          << inspected << " names-match=" << namesMatch
                          << " dictionary-seen=" << dictionarySeen
                          << " observed-scales=" << seenScales.size()
                          << " expected-scales=" << expected.size()
                          << '\n';
            return reject(failureReason);
        }
        if (debug) {
            std::cerr << "SCALE DWG output proof: source-records="
                      << m_dwgScaleOutputSources.size()
                      << " staged-readback-records=" << seenScales.size()
                      << " format=" << (view.binary ? "binary" : "ascii")
                      << " version=" << static_cast<int>(view.version)
                      << '\n';
            for (const auto& item : expected)
                std::cerr << "SCALE DWG source-to-output: source="
                          << proxyHandleString(
                                 item.second->model.handle)
                          << " emitted="
                          << proxyHandleString(item.first)
                          << " owner="
                          << proxyHandleString(emittedOwner) << '\n';
        }
        return true;
    } catch (...) {
        return reject("allocation or decoder exception");
    }
}

bool dx_iface::prepareDxfNamedResourceState(DxfNamedResourceState& state,
        DRW::Version version,bool binary,std::size_t& bytes) {
    state={};
    if (!cData->hasSingleSuccessfulNamedResourceImport()
        || version!=cData->sourceVersion || version<DRW::AC1014) return false;
    std::string_view declaration="ANSI_1252";
    auto page=cData->headerC.vars.find("$DWGCODEPAGE");
    if (page==cData->headerC.vars.end()) page=cData->headerC.vars.find("DWGCODEPAGE");
    if (page!=cData->headerC.vars.end()) {
        if (!page->second || page->second->type()!=DRW_Variant::STRING || !page->second->content.s) return false;
        declaration=*page->second->content.s;
    }
    if (declaration.size()>128u) return false;
    state.declarationPresent=page!=cData->headerC.vars.end();
    state.declaration=declaration;
    DRW_TextCodec outputCodec; outputCodec.setVersion(version,true);
    outputCodec.setCodePage(std::string(declaration),true);
    state.codePage=version>=DRW::AC1021 ? "UTF-8" : outputCodec.getCodePage();
    state.version=version; state.binary=binary;
    const auto charge=[&](std::size_t amount) { return chargeNamedResourceBytes(bytes,amount); };
    // Freeze already admitted dictionary providers before any callbacks.
    // Reuse graph selection and the existing dictionary equality contract.
    const auto captureDictionary=[&](const DRW_Dictionary& dictionary) {
        std::size_t retained=0u,items=0u;
        return estimateDictionaryTypedBytes(dictionary,retained,items) && charge(retained)
            && state.dictionaries.emplace(dictionary.handle,dictionary).second;
    };
    state.nodPresent=cData->hasNamedObjectDictionary;
    if (state.nodPresent && !captureDictionary(cData->namedObjectDictionary)) return false;
    const std::unordered_set<std::uint32_t> dictionaries(
        m_extensionDictionaryHandles.begin(),m_extensionDictionaryHandles.end());
    for (const auto& dictionary:cData->dictionaries)
        if (dictionaries.count(dictionary.handle) && !captureDictionary(dictionary)) return false;
    state.owner=cData; state.generation=cData->importGeneration;
    return true;
}

bool dx_iface::hasUnchangedDxfNamedResourceState(const DxfNamedResourceState& state) const noexcept {
    if (!cData || cData!=state.owner || cData->sourceFormat!=dx_source_format::DXF
        || cData->importGeneration!=state.generation || cData->sourceVersion!=state.version) return false;
    try {
        auto page=cData->headerC.vars.find("$DWGCODEPAGE");
        if (page==cData->headerC.vars.end()) page=cData->headerC.vars.find("DWGCODEPAGE");
        if ((page!=cData->headerC.vars.end())!=state.declarationPresent) return false;
        if (page!=cData->headerC.vars.end() && (!page->second
            || page->second->type()!=DRW_Variant::STRING || !page->second->content.s
            || *page->second->content.s!=state.declaration)) return false;
        if (!cData->hasSingleSuccessfulNamedResourceImport()) return false;
        if (cData->hasNamedObjectDictionary!=state.nodPresent) return false;
        std::unordered_set<std::uint32_t> dictionaryIds;
        const auto dictionaryUnchanged=[&](const DRW_Dictionary& dictionary) {
            const auto source=state.dictionaries.find(dictionary.handle);
            return source!=state.dictionaries.end() && dictionaryIds.insert(dictionary.handle).second
                && standardDwgModelsEqual(source->second,dictionary,cData->sourceVersion,dwgObjType::DICTIONARY);
        };
        if (state.nodPresent && !dictionaryUnchanged(cData->namedObjectDictionary)) return false;
        for (const auto& dictionary:cData->dictionaries)
            if (state.dictionaries.count(dictionary.handle) && !dictionaryUnchanged(dictionary)) return false;
        if (dictionaryIds.size()!=state.dictionaries.size()) return false;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfScales(DRW::Version version, bool binary,
        DRW::DxfTextWritePolicy policy) noexcept {
    m_dxfScales.clear(); m_dxfScaleState.dictionaries.clear(); m_dxfScaleState.owner=nullptr; m_dxfScalesInspected=false;
    if (!cData) return false;
    if (cData->sourceFormat!=dx_source_format::DXF || m_extensionScaleHandles.empty()) return true;
    try {
        std::size_t bytes=0u;
        if (!prepareDxfNamedResourceState(m_dxfScaleState,version,binary,bytes)) return false;
        const std::unordered_set<std::uint32_t> handles(m_extensionScaleHandles.begin(),m_extensionScaleHandles.end());
        if (handles.size()!=m_extensionScaleHandles.size()) return false;
        std::unordered_map<std::uint32_t,const DRW_RawDxfObject*> raws;
        for (const auto& raw:cData->rawNamedResourceObjects) if (handles.count(raw.handle))
            if (!raws.emplace(raw.handle,&raw).second) return false;
        const auto charge=[&](std::size_t amount) { return chargeNamedResourceBytes(bytes,amount); };
        for (const auto& value:cData->scales) {
            if (!handles.count(value.handle)) continue;
            const auto found=raws.find(value.handle);
            const auto baseline=cData->m_scaleBodyBaselines.find(value.handle);
            if (found==raws.end() || baseline==cData->m_scaleBodyBaselines.end() || !baseline->second) return false;
            const auto& raw=*found->second; const auto& context=*baseline->second;
            std::size_t retained=0u,typed=0u,originalBytes=0u;
            if (!estimateRawDxfObjectBytes(raw,retained) || !estimateNamedResourceTypedBytes(value,typed)
                || !estimateRawDxfObjectBytes(context,originalBytes)
                || !charge(retained) || !charge(typed) || !charge(originalBytes)) return false;
            if (!asciiIdentifierEquals(raw.name,"SCALE") || raw.m_version!=version
                || context.handle!=raw.handle || context.m_version!=raw.m_version
                || context.hasRawValues!=raw.hasRawValues
                || (raw.hasRawValues && raw.rawValues.size()!=raw.groups.size())) return false;
            DRW_TextCodec sourceCodec; sourceCodec.setVersion(version,true);
            if (sourceCodec.getVersion()!=static_cast<int>(context.codecVersion)) return false;
            DRW_Scale original,parsed;
            std::array<std::size_t,5> originalSlots,slots; std::size_t originalEnd=0u,bodyEnd=0u;
            if (!decodeScaleBody(context,context,original,originalSlots,originalEnd)
                || !decodeScaleBody(raw,context,parsed,slots,bodyEnd)
                || !standardDwgCommonEqual(value,parsed,version,false)) return false;
            const auto choose=[](const auto& old,const auto& typedValue,const auto& rawValue,auto& output) {
                if (typedValue!=old && rawValue!=old && typedValue!=rawValue) return false;
                output=typedValue!=old ? typedValue : rawValue; return true;
            };
            DxfScaleSource source;
            source.model=value; source.raw=raw; source.output=raw; source.baseline=baseline->second;
            auto& target=source.projection;
            if (!choose(original.flag,value.flag,parsed.flag,target.flag)
                || !choose(original.name,value.name,parsed.name,target.name)
                || !choose(original.paperUnits,value.paperUnits,parsed.paperUnits,target.paperUnits)
                || !choose(original.drawingUnits,value.drawingUnits,parsed.drawingUnits,target.drawingUnits)
                || !choose(original.isUnitScale,value.isUnitScale,parsed.isUnitScale,target.isUnitScale)
                || !std::isfinite(target.paperUnits) || target.paperUnits<=0.0
                || !std::isfinite(target.drawingUnits) || target.drawingUnits<=0.0) return false;
            dx_material_body::BodyWriter encoded(binary,version,m_dxfScaleState.codePage);
            const int flag=binary && target.flag>INT16_MAX ? static_cast<int>(target.flag)-65536 : target.flag;
            if (!encoded.writeInt16(70,flag) || !encoded.writeUtf8String(300,target.name)
                || !encoded.writeDouble(140,target.paperUnits) || !encoded.writeDouble(141,target.drawingUnits)
                || !encoded.writeBool(290,target.isUnitScale) || encoded.groups.size()!=5u) return false;
            const bool sourceBinary=!context.hasRawValues;
            const auto sourcePage=version>=DRW::AC1021 ? std::string_view("UTF-8") : std::string_view(context.codePage);
            const bool pageChanged=sourcePage!=m_dxfScaleState.codePage;
            if (pageChanged) for (std::size_t i=0u;i<raw.groups.size();++i) {
                const auto& field=raw.groups[i];
                if (i!=slots[1] && field.type()==DRW_Variant::STRING && field.content.s)
                    for (unsigned char c:*field.content.s) if (c>=128u) return false;
            }
            const std::array<bool,5> edits{{target.flag!=parsed.flag
                    || (binary && slots[0]!=noScaleSlot && raw.groups[slots[0]].i_val()>INT16_MAX),
                target.name!=parsed.name || ((sourceBinary!=binary || pageChanged) && slots[1]!=noScaleSlot),
                target.paperUnits!=parsed.paperUnits,target.drawingUnits!=parsed.drawingUnits,
                target.isUnitScale!=parsed.isUnitScale}};
            const auto replace=[&](std::size_t index,const DRW_Variant& field) {
                source.output.groups[index]=field;
                if (source.output.hasRawValues && !binary) {
                    std::string spelling;
                    if (!dx_material_body::spelling(field,spelling)) return false;
                    source.output.rawValues.at(index)=std::move(spelling);
                }
                return true;
            };
            std::size_t nameSlot=slots[1];
            std::vector<DRW_Variant> added;
            for (std::size_t role=0u;role<slots.size();++role) if (edits[role]) {
                if (slots[role]!=noScaleSlot) {
                    if (!replace(slots[role],encoded.groups[role])) return false;
                } else {
                    if (role==1u) nameSlot=bodyEnd+added.size();
                    added.push_back(encoded.groups[role]);
                }
            }
            if (!added.empty()) {
                // Existing name slots after the body end cannot be legal; a
                // true sentinel remains absent if another field is inserted.
                source.output.groups.insert(source.output.groups.begin()+bodyEnd,added.begin(),added.end());
                if (source.output.hasRawValues && !binary) {
                    std::vector<std::string> spellings;
                    for (const auto& field:added) {
                        std::string spelling; if (!dx_material_body::spelling(field,spelling)) return false;
                        spellings.push_back(std::move(spelling));
                    }
                    source.output.rawValues.insert(source.output.rawValues.begin()+bodyEnd,spellings.begin(),spellings.end());
                }
            }
            if (policy==DRW::DxfTextWritePolicy::RequireLossless && version<DRW::AC1021
                && nameSlot<source.output.groups.size()) {
                const auto& field=source.output.groups[nameSlot];
                if (field.type()==DRW_Variant::STRING && field.content.s
                    && std::any_of(field.content.s->begin(),field.content.s->end(),[](unsigned char c){return c>=128u;})) {
                    if (!replace(nameSlot,encoded.groups[1])) return false;
                    source.stringOverrides.emplace_back(nameSlot,target.name);
                }
            }
            if (binary) { source.output.hasRawValues=false; source.output.rawValues.clear(); }
            DRW_Scale projected;
            if (!dx_material_body::decodeRecord(source.output,projected,binary,m_dxfScaleState.codePage)
                || !scaleFieldsEqual(projected,target)
                || !m_dxfScales.emplace(value.handle,std::move(source)).second) return false;
        }
        if (m_dxfScales.size()!=handles.size()) return false;
        m_dxfScaleState.owner=cData; m_dxfScaleState.generation=cData->importGeneration;
        return hasUnchangedDxfScales();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfScales() const noexcept {
    if (m_dxfScales.empty()) return true;
    if (!hasUnchangedDxfNamedResourceState(m_dxfScaleState)) return false;
    try {
        std::unordered_set<std::uint32_t> typed,raws;
        for (const auto& value:cData->scales) {
            const auto found=m_dxfScales.find(value.handle); if (found==m_dxfScales.end()) continue;
            const auto baseline=cData->m_scaleBodyBaselines.find(value.handle);
            if (baseline==cData->m_scaleBodyBaselines.end() || baseline->second!=found->second.baseline
                || !typed.insert(value.handle).second || !scaleFieldsEqual(value,found->second.model)
                || !standardDwgCommonEqual(value,found->second.model,cData->sourceVersion)) return false;
        }
        for (const auto& raw:cData->rawNamedResourceObjects) {
            const auto found=m_dxfScales.find(raw.handle); if (found==m_dxfScales.end()) continue;
            const auto& old=found->second.raw;
            if (!raws.insert(raw.handle).second || old.name!=raw.name || old.handle!=raw.handle
                || old.parentHandle!=raw.parentHandle || old.m_version!=raw.m_version
                || old.hasRawValues!=raw.hasRawValues || old.rawValues!=raw.rawValues
                || old.groups.size()!=raw.groups.size()) return false;
            for (std::size_t i=0u;i<raw.groups.size();++i)
                if (!retainedVariantEqual(old.groups[i],raw.groups[i])) return false;
        }
        return typed.size()==m_dxfScales.size() && raws.size()==typed.size();
    } catch (...) { return false; }
}

bool dx_iface::inspectDxfScales(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfScales.empty()) return true;
    if (!dxfW || m_dxfScalesInspected || !hasUnchangedDxfScales()) return false;
    try {
        m_dxfScalesInspected=inspectNamedResourceOutput(*dxfW,view,m_dxfScaleState,m_dxfScales,"SCALE",
            [&](const auto& source,std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_Scale>(body,[&](const auto& value) {
                    return scaleFieldsEqual(value,source.projection);
                });
            });
        return m_dxfScalesInspected;
    } catch (...) { return false; }
}

namespace {
constexpr std::size_t noMLeaderFieldSlot =
    (std::numeric_limits<std::size_t>::max)();
constexpr std::array<int, 13> mleaderDoubleCodes{{
    40, 41, 42, 43, 44, 45, 46, 47, 49, 140, 141, 142, 143
}};
// DXF Boolean values are retained in DRW_Variant as INTEGER, so they share
// integer-value change detection while their writer path remains Boolean.
constexpr std::array<int, 26> mleaderInt32Codes{{
    90, 91, 92, 93, 94, 170, 171, 172, 173, 174, 175, 176, 177, 178,
    271, 272, 273, 290, 291, 292, 293, 294, 295, 296, 297, 298
}};
constexpr std::array<int, 9> mleaderBoolCodes{{
    290, 291, 292, 293, 294, 295, 296, 297, 298
}};
constexpr std::array<int, 2> mleaderStringCodes{{3, 300}};
constexpr std::array<int, 4> mleaderHandleCodes{{340, 341, 342, 343}};
// MLEADERSTYLE's group 340 stores leaderLineTypeHandle.
constexpr int mleaderLeaderLineTypeHandleCode = 340;
// MLEADERSTYLE's group 341 stores arrowHeadBlockHandle.
constexpr int mleaderArrowHeadBlockHandleCode = 341;
// MLEADERSTYLE's group 342 stores textStyleHandle.
constexpr int mleaderTextStyleHandleCode = 342;
// MLEADERSTYLE's group 343 stores blockHandle.
constexpr int mleaderBlockHandleCode = 343;

bool isMLeaderDoubleCode(int code) noexcept {
    return std::find(mleaderDoubleCodes.begin(), mleaderDoubleCodes.end(),
                     code) != mleaderDoubleCodes.end();
}

bool isMLeaderInt32Code(int code) noexcept {
    return std::find(mleaderInt32Codes.begin(), mleaderInt32Codes.end(),
                     code) != mleaderInt32Codes.end();
}

bool isMLeaderBoolCode(int code) noexcept {
    return std::find(mleaderBoolCodes.begin(), mleaderBoolCodes.end(),
                     code) != mleaderBoolCodes.end();
}

bool isMLeaderStringCode(int code) noexcept {
    return std::find(mleaderStringCodes.begin(), mleaderStringCodes.end(),
                     code) != mleaderStringCodes.end();
}

bool isMLeaderHandleCode(int code) noexcept {
    return code == mleaderLeaderLineTypeHandleCode
        || code == mleaderArrowHeadBlockHandleCode
        || code == mleaderTextStyleHandleCode
        || code == mleaderBlockHandleCode;
}

std::uint32_t mleaderHandleValue(const DRW_MLeaderStyle& style,
                                 int code) noexcept {
    switch (code) {
    case mleaderLeaderLineTypeHandleCode:
        return style.leaderLineTypeHandle.ref;
    case mleaderArrowHeadBlockHandleCode:
        return style.arrowHeadBlockHandle.ref;
    case mleaderTextStyleHandleCode:
        return style.textStyleHandle.ref;
    case mleaderBlockHandleCode:
        return style.blockHandle.ref;
    default:
        return 0u;
    }
}

void setMLeaderHandleValue(DRW_MLeaderStyle& style, int code,
                           std::uint32_t value) noexcept {
    switch (code) {
    case mleaderLeaderLineTypeHandleCode:
        style.leaderLineTypeHandle.ref = value;
        break;
    case mleaderArrowHeadBlockHandleCode:
        style.arrowHeadBlockHandle.ref = value;
        break;
    case mleaderTextStyleHandleCode:
        style.textStyleHandle.ref = value;
        break;
    case mleaderBlockHandleCode:
        style.blockHandle.ref = value;
        break;
    default:
        break;
    }
}

bool parseMLeaderHandleText(std::string_view text,
                            std::uint32_t& value) noexcept {
    if (text.empty())
        return false;
    std::uint64_t parsed = 0u;
    for (const unsigned char character : text) {
        unsigned digit = 0u;
        if (character >= '0' && character <= '9')
            digit = character - '0';
        else if (character >= 'A' && character <= 'F')
            digit = character - 'A' + 10u;
        else if (character >= 'a' && character <= 'f')
            digit = character - 'a' + 10u;
        else
            return false;
        parsed = parsed * 16u + digit;
        if (parsed > (std::numeric_limits<std::uint32_t>::max)())
            return false;
    }
    value = static_cast<std::uint32_t>(parsed);
    return true;
}

bool isMLeaderUtf8Text(std::string_view value) noexcept {
    if (!DRW_TextCodec::isUtf8ScalarText(value))
        return false;
    for (std::size_t offset = 0u; offset < value.size();) {
        const auto first = static_cast<unsigned char>(value[offset]);
        if (first < 0x80u) {
            if (first < 0x20u || first == 0x7Fu)
                return false;
            ++offset;
            continue;
        }
        // DXF string records must not contain C1 control characters either.
        if (first == 0xC2u && offset + 1u < value.size()) {
            const auto second = static_cast<unsigned char>(value[offset + 1u]);
            if (second >= 0x80u && second <= 0x9Fu)
                return false;
        }
        const std::size_t width = first < 0xE0u ? 2u
            : first < 0xF0u ? 3u : 4u;
        offset += width;
    }
    return true;
}

bool isMLeaderColorCode(int code) noexcept {
    return code == 91 || code == 93 || code == 94;
}

int mleaderEnumMaximum(int code) noexcept {
    switch (code) {
    case 170: return 3;
    case 171:
    case 172:
    case 271:
    case 177: return 1;
    case 173:
    case 175:
    case 176: return 2;
    case 174:
    case 178: return 8;
    case 272:
    case 273: return 10;
    case 290:
    case 291:
    case 292:
    case 293:
    case 294:
    case 295:
    case 296:
    case 297:
    case 298: return 1;
    default: return -1;
    }
}

int mleaderEnumMinimum(int code) noexcept {
    return code == 272 || code == 273 ? 9 : 0;
}

std::int32_t mleaderInt32Value(const DRW_MLeaderStyle& style,
                               int code) noexcept {
    switch (code) {
    case 90: return style.maxLeaderPoints;
    case 91: return style.leaderColor;
    case 92: return style.leaderLineWeight;
    case 93: return style.textColor;
    case 94: return style.blockColor;
    case 170: return style.contentType;
    case 171: return style.drawMLeaderOrder;
    case 172: return style.drawLeaderOrder;
    case 173: return style.leaderType;
    case 174: return style.leftAttachment;
    case 175: return style.textAngleType;
    case 176: return style.textAlignmentType;
    case 177: return style.blockConnectionType;
    case 178: return style.rightAttachment;
    case 271: return style.attachmentDirection;
    case 272: return style.bottomAttachment;
    case 273: return style.topAttachment;
    case 290: return style.landingEnabled ? 1 : 0;
    case 291: return style.autoIncludeLanding ? 1 : 0;
    case 292: return style.textFrameEnabled ? 1 : 0;
    case 293: return style.blockScaleEnabled ? 1 : 0;
    case 294: return style.blockRotationEnabled ? 1 : 0;
    case 295: return style.propertyChanged ? 1 : 0;
    case 296: return style.isAnnotative ? 1 : 0;
    case 297: return style.alwaysAlignTextLeft ? 1 : 0;
    case 298: return style.textExtended ? 1 : 0;
    default: return 0;
    }
}

const std::string& mleaderStringValue(const DRW_MLeaderStyle& style,
                                      int code) noexcept {
    return code == 300 ? style.textDefault : style.description;
}

void setMLeaderInt32Value(DRW_MLeaderStyle& style, int code,
                          std::int32_t value) noexcept {
    switch (code) {
    case 90: style.maxLeaderPoints = value; break;
    case 91: style.leaderColor = value; break;
    case 92: style.leaderLineWeight = value; break;
    case 93: style.textColor = value; break;
    case 94: style.blockColor = value; break;
    case 170: style.contentType = static_cast<std::uint16_t>(value); break;
    case 171: style.drawMLeaderOrder = static_cast<std::uint16_t>(value); break;
    case 172: style.drawLeaderOrder = static_cast<std::uint16_t>(value); break;
    case 173: style.leaderType = static_cast<std::uint16_t>(value); break;
    case 174: style.leftAttachment = static_cast<std::uint16_t>(value); break;
    case 175: style.textAngleType = static_cast<std::uint16_t>(value); break;
    case 176: style.textAlignmentType = static_cast<std::uint16_t>(value); break;
    case 177: style.blockConnectionType = static_cast<std::uint16_t>(value); break;
    case 178: style.rightAttachment = static_cast<std::uint16_t>(value); break;
    case 271: style.attachmentDirection = static_cast<std::uint16_t>(value); break;
    case 272: style.bottomAttachment = static_cast<std::uint16_t>(value); break;
    case 273: style.topAttachment = static_cast<std::uint16_t>(value); break;
    case 290: style.landingEnabled = value != 0; break;
    case 291: style.autoIncludeLanding = value != 0; break;
    case 292: style.textFrameEnabled = value != 0; break;
    case 293: style.blockScaleEnabled = value != 0; break;
    case 294: style.blockRotationEnabled = value != 0; break;
    case 295: style.propertyChanged = value != 0; break;
    case 296: style.isAnnotative = value != 0; break;
    case 297: style.alwaysAlignTextLeft = value != 0; break;
    case 298: style.textExtended = value != 0; break;
    default: break;
    }
}

void setMLeaderStringValue(DRW_MLeaderStyle& style, int code,
                           const std::string& value) {
    if (code == 3)
        style.description = value;
    else if (code == 300)
        style.textDefault = value;
}

bool mleaderColorFieldsEqual(const DRW_MLeaderStyle& style, int code,
                             const dxfMLeaderColor::Value& value) noexcept {
    switch (code) {
    case 91:
        return style.leaderColor == value.index
            && style.leaderColorRgb == value.rgb24
            && style.leaderColorDwgMethod == value.method
            && style.leaderColorDwgFlags == 0u
            && style.leaderColorDwgIndex == 0u
            && !style.leaderColorDwgMetadataPresent
            && style.leaderColorName.empty()
            && style.leaderColorBookName.empty();
    case 93:
        return style.textColor == value.index
            && style.textColorRgb == value.rgb24
            && style.textColorDwgMethod == value.method
            && style.textColorDwgFlags == 0u
            && style.textColorDwgIndex == 0u
            && !style.textColorDwgMetadataPresent
            && style.textColorName.empty()
            && style.textColorBookName.empty();
    case 94:
        return style.blockColor == value.index
            && style.blockColorRgb == value.rgb24
            && style.blockColorDwgMethod == value.method
            && style.blockColorDwgFlags == 0u
            && style.blockColorDwgIndex == 0u
            && !style.blockColorDwgMetadataPresent
            && style.blockColorName.empty()
            && style.blockColorBookName.empty();
    default:
        return false;
    }
}

bool mleaderColorValuesEqual(const DRW_MLeaderStyle& left,
                             const DRW_MLeaderStyle& right,
                             int code) noexcept {
    switch (code) {
    case 91:
        return left.leaderColor == right.leaderColor
            && left.leaderColorRgb == right.leaderColorRgb
            && left.leaderColorDwgMethod == right.leaderColorDwgMethod
            && left.leaderColorDwgFlags == right.leaderColorDwgFlags
            && left.leaderColorDwgIndex == right.leaderColorDwgIndex
            && left.leaderColorDwgMetadataPresent
                == right.leaderColorDwgMetadataPresent
            && left.leaderColorName == right.leaderColorName
            && left.leaderColorBookName == right.leaderColorBookName;
    case 93:
        return left.textColor == right.textColor
            && left.textColorRgb == right.textColorRgb
            && left.textColorDwgMethod == right.textColorDwgMethod
            && left.textColorDwgFlags == right.textColorDwgFlags
            && left.textColorDwgIndex == right.textColorDwgIndex
            && left.textColorDwgMetadataPresent
                == right.textColorDwgMetadataPresent
            && left.textColorName == right.textColorName
            && left.textColorBookName == right.textColorBookName;
    case 94:
        return left.blockColor == right.blockColor
            && left.blockColorRgb == right.blockColorRgb
            && left.blockColorDwgMethod == right.blockColorDwgMethod
            && left.blockColorDwgFlags == right.blockColorDwgFlags
            && left.blockColorDwgIndex == right.blockColorDwgIndex
            && left.blockColorDwgMetadataPresent
                == right.blockColorDwgMetadataPresent
            && left.blockColorName == right.blockColorName
            && left.blockColorBookName == right.blockColorBookName;
    default:
        return false;
    }
}

bool copyMLeaderColorField(DRW_MLeaderStyle& destination,
                           const DRW_MLeaderStyle& source, int code) {
    dxfMLeaderColor::Value color{
        mleaderInt32Value(source, code), -1, 0u};
    std::uint8_t sourceMethod = 0u;
    std::uint8_t flags = 0u;
    std::uint16_t index = 0u;
    bool metadataPresent = false;
    const UTF8STRING* name = nullptr;
    const UTF8STRING* bookName = nullptr;
    const bool valid = [&]() {
        switch (code) {
        case 91:
            color.rgb24 = source.leaderColorRgb;
            sourceMethod = color.method = source.leaderColorDwgMethod;
            flags = source.leaderColorDwgFlags;
            index = source.leaderColorDwgIndex;
            metadataPresent = source.leaderColorDwgMetadataPresent;
            name = &source.leaderColorName;
            bookName = &source.leaderColorBookName;
            break;
        case 93:
            color.rgb24 = source.textColorRgb;
            sourceMethod = color.method = source.textColorDwgMethod;
            flags = source.textColorDwgFlags;
            index = source.textColorDwgIndex;
            metadataPresent = source.textColorDwgMetadataPresent;
            name = &source.textColorName;
            bookName = &source.textColorBookName;
            break;
        case 94:
            color.rgb24 = source.blockColorRgb;
            sourceMethod = color.method = source.blockColorDwgMethod;
            flags = source.blockColorDwgFlags;
            index = source.blockColorDwgIndex;
            metadataPresent = source.blockColorDwgMetadataPresent;
            name = &source.blockColorName;
            bookName = &source.blockColorBookName;
            break;
        default:
            return false;
        }
        return dxfMLeaderColor::isValid(color);
    }();
    const bool hasUnrepresentedMetadata = color.rgb24 >= 0 || flags != 0u
        || index != 0u || metadataPresent
        || (name != nullptr && !name->empty())
        || (bookName != nullptr && !bookName->empty());
    const bool staleScalarMethod = !valid && !hasUnrepresentedMetadata
        && (sourceMethod == 0xC0u || sourceMethod == 0xC1u
            || sourceMethod == 0xC3u);
    if (!valid && !staleScalarMethod)
        return false;
    if (staleScalarMethod)
        color = {mleaderInt32Value(source, code), -1, 0u};

    setMLeaderInt32Value(destination, code, color.index);
    switch (code) {
    case 91:
        destination.leaderColorRgb = color.rgb24;
        destination.leaderColorDwgMethod = color.method;
        destination.leaderColorDwgFlags = valid
            ? source.leaderColorDwgFlags : 0u;
        destination.leaderColorDwgIndex = valid
            ? source.leaderColorDwgIndex : 0u;
        destination.leaderColorDwgMetadataPresent = valid
            && source.leaderColorDwgMetadataPresent;
        destination.leaderColorName = valid ? source.leaderColorName : "";
        destination.leaderColorBookName = valid
            ? source.leaderColorBookName : "";
        break;
    case 93:
        destination.textColorRgb = color.rgb24;
        destination.textColorDwgMethod = color.method;
        destination.textColorDwgFlags = valid ? source.textColorDwgFlags : 0u;
        destination.textColorDwgIndex = valid ? source.textColorDwgIndex : 0u;
        destination.textColorDwgMetadataPresent = valid
            && source.textColorDwgMetadataPresent;
        destination.textColorName = valid ? source.textColorName : "";
        destination.textColorBookName = valid ? source.textColorBookName : "";
        break;
    case 94:
        destination.blockColorRgb = color.rgb24;
        destination.blockColorDwgMethod = color.method;
        destination.blockColorDwgFlags = valid ? source.blockColorDwgFlags : 0u;
        destination.blockColorDwgIndex = valid ? source.blockColorDwgIndex : 0u;
        destination.blockColorDwgMetadataPresent = valid
            && source.blockColorDwgMetadataPresent;
        destination.blockColorName = valid ? source.blockColorName : "";
        destination.blockColorBookName = valid ? source.blockColorBookName : "";
        break;
    default:
        return false;
    }
    return true;
}

bool encodeMLeaderColorField(const DRW_MLeaderStyle& style, int code,
                             std::int32_t& raw) noexcept {
    dxfMLeaderColor::Value color{mleaderInt32Value(style, code), -1, 0u};
    const UTF8STRING* name = nullptr;
    const UTF8STRING* bookName = nullptr;
    std::uint8_t flags = 0u;
    std::uint16_t index = 0u;
    bool metadataPresent = false;
    switch (code) {
    case 91:
        color.rgb24 = style.leaderColorRgb;
        color.method = style.leaderColorDwgMethod;
        name = &style.leaderColorName;
        bookName = &style.leaderColorBookName;
        flags = style.leaderColorDwgFlags;
        index = style.leaderColorDwgIndex;
        metadataPresent = style.leaderColorDwgMetadataPresent;
        break;
    case 93:
        color.rgb24 = style.textColorRgb;
        color.method = style.textColorDwgMethod;
        name = &style.textColorName;
        bookName = &style.textColorBookName;
        flags = style.textColorDwgFlags;
        index = style.textColorDwgIndex;
        metadataPresent = style.textColorDwgMetadataPresent;
        break;
    case 94:
        color.rgb24 = style.blockColorRgb;
        color.method = style.blockColorDwgMethod;
        name = &style.blockColorName;
        bookName = &style.blockColorBookName;
        flags = style.blockColorDwgFlags;
        index = style.blockColorDwgIndex;
        metadataPresent = style.blockColorDwgMetadataPresent;
        break;
    default:
        return false;
    }
    return name != nullptr && bookName != nullptr && name->empty()
        && bookName->empty() && flags == 0u && index == 0u
        && (!metadataPresent || color.method != 0u)
        && dxfMLeaderColor::encodeDxf(color, raw);
}

double mleaderDoubleValue(const DRW_MLeaderStyle& style, int code) noexcept {
    switch (code) {
    case 40: return style.firstSegmentAngle;
    case 41: return style.secondSegmentAngle;
    case 42: return style.landingGap;
    case 43: return style.landingDistance;
    case 44: return style.arrowHeadSize;
    case 45: return style.textHeight;
    case 46: return style.alignSpace;
    case 47: return style.blockScale.x;
    case 49: return style.blockScale.y;
    case 140: return style.blockScale.z;
    case 141: return style.blockRotation;
    case 142: return style.scaleFactor;
    case 143: return style.breakSize;
    default: return std::numeric_limits<double>::quiet_NaN();
    }
}

void setMLeaderDoubleValue(DRW_MLeaderStyle& style, int code,
                           double value) noexcept;
void setMLeaderHandleValue(DRW_MLeaderStyle& style, int code,
                           std::uint32_t value) noexcept;
void setMLeaderInt32Value(DRW_MLeaderStyle& style, int code,
                          std::int32_t value) noexcept;
void setMLeaderStringValue(DRW_MLeaderStyle& style, int code,
                           const std::string& value);
bool mleaderColorValuesEqual(const DRW_MLeaderStyle& left,
                             const DRW_MLeaderStyle& right,
                             int code) noexcept;

std::vector<int> changedMLeaderFieldCodes(
        const DRW_MLeaderStyle& value,
        const DRW_MLeaderStyle& original) {
    std::vector<int> changedCodes;
    changedCodes.reserve(mleaderDoubleCodes.size()
        + mleaderInt32Codes.size() + mleaderStringCodes.size()
        + mleaderHandleCodes.size());
    for (int code : mleaderDoubleCodes) {
        if (mleaderDoubleValue(value, code)
            == mleaderDoubleValue(original, code))
            continue;
        changedCodes.push_back(code);
    }
    for (int code : mleaderInt32Codes) {
        const bool equal = isMLeaderColorCode(code)
            ? mleaderColorValuesEqual(value, original, code)
            : mleaderInt32Value(value, code)
                == mleaderInt32Value(original, code);
        if (equal)
            continue;
        changedCodes.push_back(code);
    }
    for (int code : mleaderStringCodes) {
        if (mleaderStringValue(value, code)
            == mleaderStringValue(original, code))
            continue;
        changedCodes.push_back(code);
    }
    for (int code : mleaderHandleCodes) {
        if (mleaderHandleValue(value, code)
            == mleaderHandleValue(original, code))
            continue;
        changedCodes.push_back(code);
    }
    return changedCodes;
}

bool supportedMLeaderEditSet(const std::vector<int>& codes) noexcept {
    if (codes.size() <= 1u)
        return true;
    if (std::all_of(codes.begin(), codes.end(), isMLeaderDoubleCode))
        return true;
    // The three packed CMC values are independent when each source field is a
    // unique INTEGER and its containing CMC has no unmodeled extensions.
    if (std::all_of(codes.begin(), codes.end(), isMLeaderColorCode))
        return true;
    // Description and default text are separately modeled UTF-8 strings.
    if (std::all_of(codes.begin(), codes.end(), isMLeaderStringCode))
        return true;

    // Selected AC1027 profiles admit either or both independent group-90 and
    // group-92 INT32 scalars alongside mapped DOUBLE fields. Other mixed
    // field families remain on their existing single-field routes.
    const std::size_t int32Count = static_cast<std::size_t>(std::count_if(
        codes.begin(), codes.end(), [](int code) {
            return !isMLeaderDoubleCode(code);
        }));
    const bool hasGroup90 = std::find(codes.begin(), codes.end(), 90)
        != codes.end();
    const bool hasGroup92 = std::find(codes.begin(), codes.end(), 92)
        != codes.end();
    const std::size_t expectedInt32Count =
        static_cast<std::size_t>(hasGroup90)
        + static_cast<std::size_t>(hasGroup92);
    return expectedInt32Count != 0u && int32Count == expectedInt32Count
        && std::all_of(codes.begin(), codes.end(), [](int code) {
            return code == 90 || code == 92 || isMLeaderDoubleCode(code);
        });
}

bool copyMLeaderField(DRW_MLeaderStyle& destination,
                      const DRW_MLeaderStyle& source, int code) {
    if (isMLeaderDoubleCode(code))
        setMLeaderDoubleValue(destination, code,
                              mleaderDoubleValue(source, code));
    else if (isMLeaderHandleCode(code))
        setMLeaderHandleValue(destination, code,
                              mleaderHandleValue(source, code));
    else if (isMLeaderColorCode(code))
        return copyMLeaderColorField(destination, source, code);
    else if (isMLeaderInt32Code(code))
        setMLeaderInt32Value(destination, code,
                             mleaderInt32Value(source, code));
    else if (isMLeaderStringCode(code))
        setMLeaderStringValue(destination, code,
                              mleaderStringValue(source, code));
    else
        return false;
    return true;
}

bool mleaderRawFieldMatches(const DRW_Variant& field,
                            const DRW_MLeaderStyle& original,
                            int code) noexcept {
    if (isMLeaderColorCode(code)) {
        if (field.type() != DRW_Variant::INTEGER)
            return false;
        dxfMLeaderColor::Value parsed;
        return dxfMLeaderColor::decodeDxf(field.i_val(), parsed)
            && mleaderColorFieldsEqual(original, code, parsed);
    }
    if (isMLeaderInt32Code(code))
        return field.i_val() == mleaderInt32Value(original, code);
    if (isMLeaderHandleCode(code)) {
        if (field.content.s == nullptr)
            return false;
        std::uint32_t parsed = 0u;
        return parseMLeaderHandleText(*field.content.s, parsed)
            && parsed == mleaderHandleValue(original, code);
    }
    if (isMLeaderStringCode(code))
        return field.content.s != nullptr
            && *field.content.s == mleaderStringValue(original, code);
    return isMLeaderDoubleCode(code)
        && field.d_val() == mleaderDoubleValue(original, code);
}

void setMLeaderDoubleValue(DRW_MLeaderStyle& style, int code,
                           double value) noexcept {
    switch (code) {
    case 40: style.firstSegmentAngle = value; break;
    case 41: style.secondSegmentAngle = value; break;
    case 42: style.landingGap = value; break;
    case 43: style.landingDistance = value; break;
    case 44: style.arrowHeadSize = value; break;
    case 45: style.textHeight = value; break;
    case 46: style.alignSpace = value; break;
    case 47: style.blockScale.x = value; break;
    case 49: style.blockScale.y = value; break;
    case 140: style.blockScale.z = value; break;
    case 141: style.blockRotation = value; break;
    case 142: style.scaleFactor = value; break;
    case 143: style.breakSize = value; break;
    default: break;
    }
}

bool mleaderFieldSlot(const DRW_RawDxfObject& raw, int code,
        std::size_t& slot) noexcept {
    if (!isMLeaderDoubleCode(code) && !isMLeaderInt32Code(code)
        && !isMLeaderStringCode(code) && !isMLeaderHandleCode(code))
        return false;
    slot = noMLeaderFieldSlot;
    const DRW_Variant::TYPE expectedType = isMLeaderDoubleCode(code)
        ? DRW_Variant::DOUBLE
        : (isMLeaderStringCode(code) || isMLeaderHandleCode(code))
            ? DRW_Variant::STRING : DRW_Variant::INTEGER;
    unsigned applicationDepth = 0u;
    unsigned styleMarkers = 0u;
    unsigned matchingFields = 0u;
    bool inStyleBody = false;
    for (std::size_t i = 0u; i < raw.groups.size(); ++i) {
        const auto& field = raw.groups[i];
        const int fieldCode = field.code();
        if (fieldCode == 102) {
            if (field.type() != DRW_Variant::STRING || !field.content.s)
                return false;
            const std::string& value = *field.content.s;
            if (value == "}") {
                if (applicationDepth == 0u)
                    return false;
                --applicationDepth;
            } else if (!value.empty() && value.front() == '{') {
                if (++applicationDepth > DRW::kMaxDxfApplicationGroupNesting)
                    return false;
            } else {
                return false;
            }
            continue;
        }
        if (applicationDepth != 0u)
            continue;
        if (fieldCode >= 1000) {
            inStyleBody = false;
            continue;
        }
        if (fieldCode == 100) {
            if (field.type() != DRW_Variant::STRING || !field.content.s)
                return false;
            inStyleBody = *field.content.s == "AcDbMLeaderStyle";
            if (inStyleBody && ++styleMarkers != 1u)
                return false;
            continue;
        }
        // Groups 91, 93 and 94 are CMC fields. This transaction supports only
        // their source-bound packed color groups; do not rewrite if a separate
        // truecolor, name/book, transparency or another CMC extension is also
        // present.
        if (isMLeaderColorCode(code) && inStyleBody
            && fieldCode >= 420 && fieldCode <= 449)
            return false;
        if (!inStyleBody || fieldCode != code)
            continue;
        if (field.type() != expectedType
            || (expectedType == DRW_Variant::DOUBLE
                && !std::isfinite(field.d_val()))
            || (expectedType == DRW_Variant::STRING && !field.content.s)
            || ++matchingFields != 1u)
            return false;
        slot = i;
    }
    return applicationDepth == 0u && styleMarkers == 1u
        && matchingFields <= 1u;
}

bool mleaderPayloadEqual(const DRW_MLeaderStyle& left,
        const DRW_MLeaderStyle& right, DRW::Version version) {
    dwgBufferW leftBody, leftStrings, leftHandles;
    dwgBufferW rightBody, rightStrings, rightHandles;
    return left.encodeDwg(version, &leftBody, &leftStrings, &leftHandles)
        && right.encodeDwg(version, &rightBody, &rightStrings, &rightHandles)
        && leftBody.data() == rightBody.data()
        && leftBody.bitPos() == rightBody.bitPos()
        && leftStrings.data() == rightStrings.data()
        && leftStrings.bitPos() == rightStrings.bitPos()
        && leftHandles.data() == rightHandles.data()
        && leftHandles.bitPos() == rightHandles.bitPos();
}

// Compare retained typed state directly. Encoding as DWG is a stronger and
// different question: a DXF CMC can retain an ACI-zero/method combination
// that this DWG encoder deliberately rejects as noncanonical. Source snapshot
// checks must still detect edits without turning that encoding limitation into
// a refusal to write the typed state to DXF.
bool mleaderTypedPayloadEqual(const DRW_MLeaderStyle& left,
        const DRW_MLeaderStyle& right) noexcept {
    if (left.styleVersion != right.styleVersion)
        return false;
    for (const int code : mleaderDoubleCodes)
        if (mleaderDoubleValue(left, code) != mleaderDoubleValue(right, code))
            return false;
    for (const int code : mleaderInt32Codes) {
        if (isMLeaderColorCode(code)) {
            if (!mleaderColorValuesEqual(left, right, code))
                return false;
        } else if (mleaderInt32Value(left, code)
                   != mleaderInt32Value(right, code)) {
            return false;
        }
    }
    for (const int code : mleaderStringCodes)
        if (mleaderStringValue(left, code) != mleaderStringValue(right, code))
            return false;
    for (const int code : mleaderHandleCodes)
        if (mleaderHandleValue(left, code) != mleaderHandleValue(right, code))
            return false;
    return true;
}

bool mleaderPayloadBodyAndStringsEqual(const DRW_MLeaderStyle& left,
        const DRW_MLeaderStyle& right, DRW::Version version) {
    dwgBufferW leftBody, leftStrings, leftHandles;
    dwgBufferW rightBody, rightStrings, rightHandles;
    return left.encodeDwg(version, &leftBody, &leftStrings, &leftHandles)
        && right.encodeDwg(version, &rightBody, &rightStrings, &rightHandles)
        && leftBody.data() == rightBody.data()
        && leftBody.bitPos() == rightBody.bitPos()
        && leftStrings.data() == rightStrings.data()
        && leftStrings.bitPos() == rightStrings.bitPos();
}

bool sameNamedResourceRaw(const DRW_RawDxfObject& left,
        const DRW_RawDxfObject& right) noexcept {
    if (left.name != right.name || left.handle != right.handle
        || left.parentHandle != right.parentHandle
        || left.m_version != right.m_version
        || left.hasRawValues != right.hasRawValues
        || left.rawValues != right.rawValues
        || left.groups.size() != right.groups.size())
        return false;
    for (std::size_t i = 0u; i < left.groups.size(); ++i)
        if (!retainedVariantEqual(left.groups[i], right.groups[i]))
            return false;
    return true;
}
} // namespace

void dx_iface::retainAerialDwgMLeaderPublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || cData == nullptr || typeid(*this) != typeid(dx_iface)
        || m_classEvidenceReadData != cData || m_classEvidenceReadAttempt == 0u
        || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    const auto style = std::find(ac1024AerialMLeaderHandles.begin(),
        ac1024AerialMLeaderHandles.end(), event.m_handle);
    if (style != ac1024AerialMLeaderHandles.end()
        && (event.m_recordName == "MLEADERSTYLE" || event.m_className == "AcDbMLeaderStyle")) {
        auto& receipt = m_dwgAerialMLeaderPublications[static_cast<std::size_t>(
            style - ac1024AerialMLeaderHandles.begin())];
        const bool first = receipt.generation == 0u;
        receipt = {};
        receipt.generation = cData->importGeneration;
        if (first && event.m_recordName == "MLEADERSTYLE" && event.m_className == "AcDbMLeaderStyle"
            && event.m_reactorHandles.size() == 1u && event.m_controlHandles.empty()) {
            try {
                receipt.publication = event;
                receipt.attempt = m_classEvidenceReadAttempt;
            } catch (...) { receipt.attempt = 0u; }
        }
        return;
    }
    if ((event.m_handle != 0x14u && event.m_handle != 0x11u)
        || m_dwgAerialMLeaderTableCaptureFailed)
        return;
    const auto record = event.m_handle == 0x14u ? 57 : 53;
    const char* name = event.m_handle == 0x14u ? "linetype" : "text style";
    if (event.m_recordName != name || event.m_encodedType != record || event.m_resolvedType != record
        || !event.m_hasSourceLocation || event.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
        || event.m_isEntity || event.m_isCustomClass
        || event.m_carrier != DRW_DwgFramePublication::Carrier::Typed) {
        m_dwgAerialMLeaderTableCaptureFailed = true;
        return;
    }
    // The typed callback occurs before publication. Copy only the bounded
    // simple symbol rows used by this physical resource graph.
    try {
        if (event.m_handle == 0x14u) {
            const auto* row = uniqueDwgSourceRecord(cData->lineTypes, event.m_handle);
            if (m_dwgAerialMLeaderLType || !row || row->name != "ByBlock" || row->parentHandle != 5u
                || !row->path.empty() || !row->segments.empty() || !row->shapeHandles.empty()
                || row->desc.size() > 256u || !row->appData.empty() || !row->extData.empty()
                || !row->reactorHandles.empty() || !row->pendingAppIdResolutions.empty()
                || !row->pendingLayerRefResolutions.empty() || row->xDictHandle != 0u)
                m_dwgAerialMLeaderTableCaptureFailed = true;
            else
                m_dwgAerialMLeaderLType = *row;
        } else {
            const auto* row = uniqueDwgSourceRecord(cData->textStyles, event.m_handle);
            if (m_dwgAc1024StandardTextStyle || !row || row->name != "Standard" || row->parentHandle != 3u
                || row->font != "txt" || !row->bigFont.empty() || !row->appData.empty() || !row->extData.empty()
                || !row->reactorHandles.empty() || !row->pendingAppIdResolutions.empty()
                || !row->pendingLayerRefResolutions.empty() || row->xDictHandle != 0u)
            {
                m_dwgAerialMLeaderTableCaptureFailed = true;
                m_dwgAc1024StandardTextStyle.reset();
            } else {
                m_dwgAc1024StandardTextStyle = *row;
            }
        }
    } catch (...) { m_dwgAerialMLeaderTableCaptureFailed = true; }
}

void dx_iface::finishAerialDwgMLeaderSource() noexcept {
    if (cData == nullptr || cData->sourceVersion != DRW::AC1024
        || typeid(*this) != typeid(dx_iface)
        || !cData->hasNamedObjectDictionary || cData->namedObjectDictionary.handle != 0xCu)
        return;
    try {
        const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, 0x147u);
        if (!dictionary || dictionary->parentHandle != 0xCu || dictionary->m_entries.size() != 2u)
            return;
        const auto& root = cData->namedObjectDictionary.m_entries;
        if (std::none_of(root.begin(), root.end(), [](const auto& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE" && entry.m_handle == 0x147u;
            }) || std::none_of(dictionary->m_entries.begin(), dictionary->m_entries.end(), [](const auto& entry) {
                return entry.m_name == "Standard" && entry.m_handle == 0x148u;
            }) || std::none_of(dictionary->m_entries.begin(), dictionary->m_entries.end(), [](const auto& entry) {
                return entry.m_name == "Annotative" && entry.m_handle == 0x157u;
            }))
            return;
        // Recognize the candidate from its imported graph before checking its
        // physical evidence. A missing or damaged frame must fail the guard.
        m_dwgAerialMLeaderSourceRecognized = true;
        m_dwgAerialMLeaderReadOwner = cData;
        if (!hasAc1024DwgRootMember(*cData, "ACAD_MLEADERSTYLE", 0x147u))
            return;
        const auto* rawDictionary = boundAc1024DwgStandardObject(*cData, *dictionary, dwgObjType::DICTIONARY);
        if (!rawDictionary || !dx_ac1024_mleaderstyle_wire::observeDictionary(*rawDictionary, *dictionary))
            return;
        std::array<const DRW_UnsupportedObject*, 2> frames{};
        for (std::size_t index = 0; index < frames.size(); ++index) {
            const auto handle = ac1024AerialMLeaderHandles[index];
            const auto* model = uniqueDwgSourceRecord(cData->mLeaderStyles, handle);
            const auto raw = cData->m_opaqueDwgSourceFrames.find({cData->importGeneration, handle});
            if (!model || raw == cData->m_opaqueDwgSourceFrames.end()
                || !dx_ac1024_mleaderstyle_wire::observeStyle(raw->second, *model))
                return;
            frames[index] = &raw->second;
        }
        for (std::size_t index = 0; index < frames.size(); ++index)
            m_dwgAerialMLeaderBodies[index] = frames[index]->m_rawBytes;
    } catch (...) { m_dwgAerialMLeaderBodies = {}; }
}

bool dx_iface::hasQualifiedAc1024DwgAerialMLeaderStyles(DRW_Class* outputClass) const noexcept {
    if (cData == nullptr || m_dwgAerialMLeaderReadOwner != cData || !m_dwgAerialMLeaderSourceRecognized
        || !m_dwgAerialMLeaderLType || !m_dwgAc1024StandardTextStyle || m_dwgAerialMLeaderTableCaptureFailed
        || !hasAc1024DwgRootMember(*cData, "ACAD_MLEADERSTYLE", 0x147u)
        || !cData->hasCompleteDwgDictionaryEntry(0x147u, "Standard", 0x148u)
        || !cData->hasCompleteDwgDictionaryEntry(0x147u, "Annotative", 0x157u))
        return false;
    try {
        const auto* lineType = uniqueDwgSourceRecord(cData->lineTypes, 0x14u);
        const auto* textStyle = uniqueDwgSourceRecord(cData->textStyles, 0x11u);
        const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, 0x147u);
        if (!lineType || !textStyle || !dictionary
            || !lineTypeSourceEqual(*m_dwgAerialMLeaderLType, *lineType, DRW::AC1024)
            || !verifiedStyleSourceModelMatches(*m_dwgAc1024StandardTextStyle, *textStyle, *cData))
            return false;
        const auto* owner = boundAc1024DwgStandardObject(*cData, *dictionary, dwgObjType::DICTIONARY);
        if (!owner || !dx_ac1024_mleaderstyle_wire::observeDictionary(*owner, *dictionary))
            return false;
        const auto& ownerEvent = cData->m_standardDwgObjectFrames.at({cData->importGeneration, 0x147u}).publication;
        const auto sameLocation = [](const auto& a, const auto& b) {
            return a.m_sourceMapOrdinal == b.m_sourceMapOrdinal
                || (a.m_sourceOffsetSpace == b.m_sourceOffsetSpace && a.m_sourceOffset == b.m_sourceOffset);
        };
        const auto& first = m_dwgAerialMLeaderPublications[0].publication;
        const auto& second = m_dwgAerialMLeaderPublications[1].publication;
        if (first.m_classStreamOrdinal != second.m_classStreamOrdinal || sameLocation(first, second)
            || sameLocation(first, ownerEvent) || sameLocation(second, ownerEvent))
            return false;
        DRW_Class sourceClass;
        for (std::size_t index = 0; index < ac1024AerialMLeaderHandles.size(); ++index) {
            const auto handle = ac1024AerialMLeaderHandles[index];
            const auto* model = uniqueDwgSourceRecord(cData->mLeaderStyles, handle);
            const auto* raw = boundAc1024DwgClassObject(*cData, handle, m_dwgAerialMLeaderPublications[index],
                index == 0u && outputClass ? &sourceClass : nullptr);
            if (!model || !raw || m_dwgAerialMLeaderBodies[index] != raw->m_rawBytes
                || !dx_ac1024_mleaderstyle_wire::observeStyle(*raw, *model))
                return false;
        }
        if (outputClass != nullptr) {
            sourceClass.instanceCount = 2;
            *outputClass = std::move(sourceClass);
        }
        return true;
    } catch (...) { return false; }
}

void dx_iface::retainAerialDwgTableStylePublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || event.m_handle != 0x87u
        || (event.m_recordName != "TABLESTYLE" && event.m_className != "AcDbTableStyle")
        || typeid(*this) != typeid(dx_iface) || m_classEvidenceReadData != cData
        || m_classEvidenceReadAttempt == 0u || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    auto& receipt = m_dwgAerialTableStylePublication;
    const bool first = receipt.generation == 0u;
    receipt.generation = cData->importGeneration;
    receipt.attempt = 0u;
    if (!first || event.m_recordName != "TABLESTYLE" || event.m_className != "AcDbTableStyle"
        || !event.m_controlHandles.empty())
        return;
    try {
        receipt.publication = event;
        receipt.attempt = m_classEvidenceReadAttempt;
    } catch (...) { receipt.attempt = 0u; }
}

bool dx_iface::requiresAc1024AerialDwgTableStyleProof(const dx_data& data) const noexcept {
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024)
        return false;
    if (m_dwgAerialTableStyleReadOwner == &data)
        return true;
    const auto& nod = data.namedObjectDictionary;
    return data.hasNamedObjectDictionary && nod.handle == 0xCu
        && std::any_of(nod.m_entries.begin(), nod.m_entries.end(), [](const auto& entry) {
            return entry.m_name == "ACAD_TABLESTYLE" && entry.m_handle == 0x86u;
        })
        && std::any_of(data.tableStyles.begin(), data.tableStyles.end(), [](const auto& style) {
            return style.handle == 0x87u && style.parentHandle == 0x86u
                && style.xDictHandle == 0x238u && style.m_name == "Standard";
        });
}

void dx_iface::finishAerialDwgTableStyleSource() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)
        || !requiresAc1024AerialDwgTableStyleProof(*cData))
        return;
    // Keep the candidate bound to the importer even when physical proof fails.
    m_dwgAerialTableStyleReadOwner = cData;
    try {
        const auto* style = uniqueDwgSourceRecord(cData->tableStyles, 0x87u);
        const auto* raw = boundAc1024DwgClassObject(*cData, 0x87u, m_dwgAerialTableStylePublication, nullptr);
        if (style && raw && dx_ac1024_tablestyle_wire::observeStyle(*raw, *style))
            m_dwgAerialTableStyleBody = raw->m_rawBytes;
    } catch (...) { m_dwgAerialTableStyleBody.clear(); }
}

bool dx_iface::hasQualifiedAc1024AerialDwgTableStyle(const dx_data& data,
                                                     DRW_Class* outputClass) const noexcept {
    if (m_dwgAerialTableStyleReadOwner != &data || m_dwgAerialTableStyleBody.empty()
        || !m_dwgAc1024StandardTextStyle)
        return false;
    try {
        if (!hasAc1024DwgRootMember(data, "ACAD_TABLESTYLE", 0x86u)
            || !data.hasCompleteDwgDictionaryEntry(0x86u, "Standard", 0x87u))
            return false;
        const auto* style = uniqueDwgSourceRecord(data.tableStyles, 0x87u);
        const auto* dictionary = uniqueDwgSourceRecord(data.dictionaries, 0x86u);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x238u);
        const auto* textStyle = uniqueDwgSourceRecord(data.textStyles, 0x11u);
        if (!style || !dictionary || !extension || !textStyle
            || !verifiedStyleSourceModelMatches(*m_dwgAc1024StandardTextStyle, *textStyle, data))
            return false;
        DRW_Class row;
        const auto* rawStyle = boundAc1024DwgClassObject(data, 0x87u, m_dwgAerialTableStylePublication, &row);
        const auto* rawDictionary = boundAc1024DwgStandardObject(data, *dictionary, dwgObjType::DICTIONARY);
        const auto* rawExtension = boundAc1024DwgStandardObject(data, *extension, dwgObjType::DICTIONARY);
        if (!rawStyle || !rawDictionary || !rawExtension || row.proxyFlag != 4095
            || m_dwgAerialTableStyleBody != rawStyle->m_rawBytes
            || !dx_ac1024_tablestyle_wire::observeStyle(*rawStyle, *style)
            || !dx_ac1024_tablestyle_wire::observeDictionary(*rawDictionary, *dictionary)
            || !dx_ac1024_tablestyle_wire::observeDictionary(*rawExtension, *extension))
            return false;
        const auto& styleEvent = m_dwgAerialTableStylePublication.publication;
        for (const auto handle : {0x86u, 0x238u}) {
            const auto& event = data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).publication;
            if (event.m_sourceMapOrdinal == styleEvent.m_sourceMapOrdinal
                || (event.m_sourceOffsetSpace == styleEvent.m_sourceOffsetSpace
                    && event.m_sourceOffset == styleEvent.m_sourceOffset))
                return false;
        }
        if (outputClass) {
            row.instanceCount = 1;
            *outputClass = std::move(row);
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectAerialDwgTableStyleTables(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (m_dwgTableStyleOutputSources.count(0x87u) == 0u || cData == nullptr
        || !requiresAc1024AerialDwgTableStyleProof(*cData))
        return true;
    if (!dxfW || view.version != DRW::AC1024 || m_dwgAerialTableStyleTablesInspected
        || !hasQualifiedAc1024AerialDwgTableStyle(*cData))
        return false;
    try {
        const auto emitted = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        if (emitted == 0u || emitted == DRW::NoHandle)
            return false;
        const auto& source = *m_dwgAc1024StandardTextStyle;
        std::size_t seen = 0u;
        bool nameMatches = true;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                if (handle != emitted) return false;
                nameMatches = nameMatches && name == "STYLE";
                return true;
            },
            [&](const auto&, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                return ++seen == 1u && decoder.decodeRecord<DRW_Textstyle>(body,
                    [&](const DRW_Textstyle& actual) {
                        return actual.handle == emitted && actual.parentHandle == 3u
                            && asciiIdentifierEquals(actual.name, "STANDARD")
                            && actual.flags == source.flags && actual.height == source.height
                            && actual.width == source.width && actual.oblique == source.oblique
                            && actual.genFlag == source.genFlag && actual.lastHeight == source.lastHeight
                            && actual.font == source.font && actual.bigFont == source.bigFont
                            && actual.fontFamily == source.fontFamily;
                    });
            });
        m_dwgAerialTableStyleTablesInspected = inspected && nameMatches && seen == 1u;
        return m_dwgAerialTableStyleTablesInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAerialDwgTableStyleOutput() const noexcept {
    if (m_dwgTableStyleOutputSources.count(0x87u) == 0u || cData == nullptr
        || !requiresAc1024AerialDwgTableStyleProof(*cData))
        return true;
    if (!dxfW || !m_dwgAerialTableStyleTablesInspected || !m_dwgTableStylesInspected)
        return false;
    try {
        DRW_Class row;
        const auto text = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        return hasQualifiedAc1024AerialDwgTableStyle(*cData, &row)
            && dxfW->dxfWriteClassMatches(row)
            && dxfW->dxfWriteSourceTableHasIdentity(0x11u, text, "STYLE", 3u);
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfMLeaderStyles(DRW::Version version, bool binary,
        DRW::DxfTextWritePolicy policy) noexcept {
    (void)policy; // Selected scalar fields are codec-independent.
    m_dxfMLeaderStyles.clear();
    m_dwgMLeaderStyleOutputSources.clear();
    m_dwgMLeaderStyleOutputOwner = nullptr;
    m_dwgMLeaderStyleOutputGeneration = 0u;
    m_dwgMLeaderStylesInspected = false;
    m_dwgAerialMLeaderProofRequired = false;
    m_dwgAerialMLeaderTablesInspected = false;
    m_dxfMLeaderStyleState = {};
    m_dxfMLeaderStylesInspected = false;
    if (!cData)
        return false;
    if (cData->sourceFormat == dx_source_format::DWG
        && !m_extensionMLeaderStyleHandles.empty()) {
        try {
            m_dwgAerialMLeaderProofRequired = version == DRW::AC1024
                && m_dwgAerialMLeaderSourceRecognized && m_dwgAerialMLeaderReadOwner == cData;
            const std::unordered_set<std::uint32_t> handles(
                m_extensionMLeaderStyleHandles.begin(),
                m_extensionMLeaderStyleHandles.end());
            if (handles.size() != m_extensionMLeaderStyleHandles.size()
                || handles.size() != cData->mLeaderStyles.size())
                return false;
            for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
                if (handles.count(style.handle) != 1u)
                    return false;
                DwgMLeaderStyleOutputSource source;
                source.model = style;
                source.eed.reserve(style.extData.size());
                for (const DRW_Variant* value : style.extData) {
                    if (value == nullptr)
                        return false;
                    source.eed.emplace_back(*value);
                }
                if (!m_dwgMLeaderStyleOutputSources.emplace(
                        style.handle, std::move(source)).second)
                    return false;
            }
            if (m_dwgMLeaderStyleOutputSources.size() != handles.size())
                return false;
            m_dwgMLeaderStyleOutputOwner = cData;
            m_dwgMLeaderStyleOutputGeneration = cData->importGeneration;
            if (!hasUnchangedDwgMLeaderStyleOutputSources())
                return false;
        } catch (...) {
            m_dwgMLeaderStyleOutputSources.clear();
            m_dwgMLeaderStyleOutputOwner = nullptr;
            m_dwgMLeaderStyleOutputGeneration = 0u;
            return false;
        }
    }
    if (cData->sourceFormat != dx_source_format::DXF
        || m_extensionMLeaderStyleHandles.empty())
        return true;
    // Keep every pre-existing raw-replay route unchanged. This packet admits
    // only source- and target-AC1027 typed field edits.
    if (cData->sourceVersion != DRW::AC1027 || version != DRW::AC1027)
        return true;
    try {
        const std::unordered_set<std::uint32_t> handles(
            m_extensionMLeaderStyleHandles.begin(),
            m_extensionMLeaderStyleHandles.end());
        if (handles.size() != m_extensionMLeaderStyleHandles.size())
            return false;
        std::vector<std::uint32_t> changedHandles;
        changedHandles.reserve(handles.size());
        for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
            if (handles.count(value.handle) == 0u)
                continue;
            const auto baseline =
                cData->m_mleaderStyleBodyBaselines.find(value.handle);
            if (baseline == cData->m_mleaderStyleBodyBaselines.end()
                || !baseline->second)
                return false;
            DRW_MLeaderStyle original;
            const bool sourceBinary = !baseline->second->hasRawValues;
            if (!dx_material_body::decodeRecord(*baseline->second, original,
                    sourceBinary, baseline->second->codePage,
                    baseline->second->encoding, baseline->second->policy,
                    baseline->second->compatibility))
                return false;
            const std::vector<int> editedCodes =
                changedMLeaderFieldCodes(value, original);
            if (editedCodes.empty()) {
                if (!standardDwgCommonEqual(value, original, version, false)
                    || value.name != original.name
                    || !mleaderPayloadEqual(value, original, version))
                    return false;
                continue;
            }
            // Multiple fields compose only for mapped DOUBLE fields with the
            // selected group-90/group-92 scalar family, the bounded packed
            // color-only family, or the description/default-text pair. Other
            // mixed types can carry coupled semantics or references; keep
            // those on their existing one-field transaction until separately
            // qualified.
            if (!supportedMLeaderEditSet(editedCodes))
                return false;
            for (const int editedCode : editedCodes) {
                std::size_t baselineSlot = noMLeaderFieldSlot;
                const int enumMaximum = mleaderEnumMaximum(editedCode);
                const bool validValue = isMLeaderColorCode(editedCode)
                    ? [&]() {
                        DRW_MLeaderStyle normalized = value;
                        std::int32_t rawColor = 0;
                        return copyMLeaderColorField(normalized, value,
                                   editedCode)
                            && encodeMLeaderColorField(normalized, editedCode,
                                                       rawColor);
                    }()
                    : enumMaximum >= 0
                        ? mleaderInt32Value(value, editedCode)
                                >= mleaderEnumMinimum(editedCode)
                            && mleaderInt32Value(value, editedCode)
                                <= enumMaximum
                    : isMLeaderHandleCode(editedCode)
                        ? mleaderHandleValue(value, editedCode) != 0u
                            && mleaderHandleValue(value, editedCode)
                                != (std::numeric_limits<std::uint32_t>::max)()
                    : isMLeaderInt32Code(editedCode)
                        ? true
                    : isMLeaderStringCode(editedCode)
                        ? isMLeaderUtf8Text(
                            mleaderStringValue(value, editedCode))
                    : std::isfinite(mleaderDoubleValue(value, editedCode));
                if (!validValue
                    || !mleaderFieldSlot(*baseline->second, editedCode,
                                         baselineSlot)
                    || baselineSlot == noMLeaderFieldSlot)
                    return false;
            }
            changedHandles.push_back(value.handle);
        }
        if (changedHandles.empty())
            return true;

        std::size_t bytes = 0u;
        if (!prepareDxfNamedResourceState(m_dxfMLeaderStyleState,
                                          version, binary, bytes))
            return false;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> raws;
        for (const auto& raw : cData->rawNamedResourceObjects) {
            if (handles.count(raw.handle) != 0u
                && !raws.emplace(raw.handle, &raw).second)
                return false;
        }
        const auto charge = [&bytes](std::size_t amount) {
            return chargeNamedResourceBytes(bytes, amount);
        };
        for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
            if (std::find(changedHandles.begin(), changedHandles.end(),
                          value.handle) == changedHandles.end())
                continue;
            const auto rawIt = raws.find(value.handle);
            const auto baselineIt =
                cData->m_mleaderStyleBodyBaselines.find(value.handle);
            if (rawIt == raws.end()
                || baselineIt == cData->m_mleaderStyleBodyBaselines.end()
                || !baselineIt->second)
                return false;
            const DRW_RawDxfObject& raw = *rawIt->second;
            const dx_data::NamedResourceBodyBaseline& baseline =
                *baselineIt->second;
            std::size_t rawBytes = 0u, typedBytes = 0u, baselineBytes = 0u;
            if (!estimateRawDxfObjectBytes(raw, rawBytes)
                || !estimateNamedResourceTypedBytes(value, typedBytes)
                || !estimateRawDxfObjectBytes(baseline, baselineBytes)
                || !charge(rawBytes) || !charge(typedBytes)
                || !charge(baselineBytes))
                return false;
            if (!asciiIdentifierEquals(raw.name, "MLEADERSTYLE")
                || raw.m_version != version || baseline.handle != raw.handle
                || baseline.m_version != raw.m_version
                || baseline.hasRawValues != raw.hasRawValues
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size())
                || !sameNamedResourceRaw(raw, baseline))
                return false;
            DRW_TextCodec sourceCodec;
            sourceCodec.setVersion(version, true);
            if (sourceCodec.getVersion()
                != static_cast<int>(baseline.codecVersion))
                return false;

            DRW_MLeaderStyle original, parsed;
            const bool sourceBinary = !baseline.hasRawValues;
            if (!dx_material_body::decodeRecord(baseline, original,
                    sourceBinary, baseline.codePage, baseline.encoding,
                    baseline.policy, baseline.compatibility)
                || !dx_material_body::decodeRecord(raw, parsed, sourceBinary,
                    baseline.codePage, baseline.encoding, baseline.policy,
                    baseline.compatibility)
                || !standardDwgCommonEqual(value, parsed, version, false)
                || value.name != original.name
                || parsed.name != original.name
                || !mleaderPayloadEqual(parsed, original, version))
                return false;

            DRW_MLeaderStyle projection = original;
            const std::vector<int> editedCodes =
                changedMLeaderFieldCodes(value, original);
            if (!editedCodes.empty()) {
                // Multiple-field composition is limited to mapped AC1027
                // DOUBLE groups with selected group-90/group-92 INT32 scalars,
                // the bounded packed-color-only family, or the description and
                // default-text string pair. Other edit sets keep their
                // single-field contract until separately qualified.
                if (version != DRW::AC1027
                    || !supportedMLeaderEditSet(editedCodes)
                    || !standardDwgCommonEqual(value, original, version,
                                               false)
                    || value.name != original.name)
                    return false;
                DRW_MLeaderStyle normalized = value;
                for (const int editedCode : editedCodes) {
                    if (isMLeaderDoubleCode(editedCode)
                        && !std::isfinite(
                            mleaderDoubleValue(value, editedCode)))
                        return false;
                    if (!copyMLeaderField(normalized, original, editedCode))
                        return false;
                    std::size_t slot = noMLeaderFieldSlot;
                    if (!mleaderFieldSlot(raw, editedCode, slot)
                        || slot == noMLeaderFieldSlot
                        || !mleaderRawFieldMatches(raw.groups[slot],
                                                   original, editedCode))
                        return false;
                    if (!copyMLeaderField(projection, value, editedCode))
                        return false;
                }
                if (!mleaderPayloadEqual(normalized, original, version))
                    return false;
            }

            DxfMLeaderStyleSource source;
            source.model = value;
            for (const int editedCode : editedCodes) {
                if (isMLeaderColorCode(editedCode)
                    && !copyMLeaderColorField(source.model, value,
                                              editedCode))
                    return false;
            }
            source.projection = projection;
            source.editedFieldCodes = editedCodes;
            source.raw = raw;
            source.output = raw;
            source.baseline = baselineIt->second;
            if (!charge(source.editedFieldCodes.size() * sizeof(int)))
                return false;
            for (const int editedCode : source.editedFieldCodes) {
                std::size_t slot = noMLeaderFieldSlot;
                if (!mleaderFieldSlot(raw, editedCode, slot)
                    || slot == noMLeaderFieldSlot)
                    return false;
                if (isMLeaderDoubleCode(editedCode)) {
                    dx_material_body::BodyWriter encoded(
                        binary, version, m_dxfMLeaderStyleState.codePage);
                    if (!encoded.writeDouble(editedCode,
                            mleaderDoubleValue(projection, editedCode))
                        || encoded.groups.size() != 1u
                        || encoded.groups.front().code() != editedCode
                        || encoded.groups.front().type()
                            != DRW_Variant::DOUBLE)
                        return false;
                    source.output.groups[slot] = encoded.groups.front();
                } else if (isMLeaderBoolCode(editedCode)) {
                    dx_material_body::BodyWriter encoded(
                        binary, version, m_dxfMLeaderStyleState.codePage);
                    if (!encoded.writeBool(editedCode,
                            mleaderInt32Value(projection, editedCode) != 0)
                        || encoded.groups.size() != 1u
                        || encoded.groups.front().code() != editedCode
                        || encoded.groups.front().type()
                            != DRW_Variant::INTEGER)
                        return false;
                    source.output.groups[slot] = encoded.groups.front();
                } else if (isMLeaderStringCode(editedCode)) {
                    dx_material_body::BodyWriter encoded(
                        binary, version, m_dxfMLeaderStyleState.codePage);
                    const std::string& editedString =
                        mleaderStringValue(projection, editedCode);
                    if (!encoded.writeString(editedCode, editedString)
                        || encoded.groups.size() != 1u
                        || encoded.groups.front().code() != editedCode
                        || encoded.groups.front().type()
                            != DRW_Variant::STRING
                        || encoded.groups.front().content.s == nullptr
                        || *encoded.groups.front().content.s != editedString)
                        return false;
                    source.output.groups[slot] = encoded.groups.front();
                } else if (isMLeaderHandleCode(editedCode)) {
                    source.output.groups[slot] = DRW_Variant(editedCode,
                        dxfW->toHexStrHandle(
                            mleaderHandleValue(projection, editedCode)));
                } else if (isMLeaderColorCode(editedCode)) {
                    std::int32_t rawColor = 0;
                    if (!encodeMLeaderColorField(projection, editedCode,
                                                 rawColor))
                        return false;
                    source.output.groups[slot] =
                        DRW_Variant(editedCode, rawColor);
                } else if (isMLeaderInt32Code(editedCode)) {
                    // BodyWriter stores generic 90-92 values as INTEGER64 for
                    // MATERIAL's unsigned color case. Other MLEADERSTYLE
                    // numeric fields are signed INT32 values.
                    source.output.groups[slot] = DRW_Variant(
                        editedCode, mleaderInt32Value(projection,
                                                      editedCode));
                } else {
                    return false;
                }
                if (source.output.hasRawValues && !binary) {
                    std::string spelling;
                    if (!dx_material_body::spelling(
                            source.output.groups[slot], spelling))
                        return false;
                    source.output.rawValues[slot] = std::move(spelling);
                }
            }
            if (binary && !source.editedFieldCodes.empty()) {
                source.output.hasRawValues = false;
                source.output.rawValues.clear();
            }
            DRW_MLeaderStyle emitted;
            if (!dx_material_body::decodeRecord(source.output, emitted,
                    binary, m_dxfMLeaderStyleState.codePage,
                    baseline.encoding, baseline.policy,
                    baseline.compatibility)
                || !standardDwgCommonEqual(projection, emitted, version,
                                           false)
                || value.name != emitted.name
                || !mleaderPayloadEqual(projection, emitted, version)
                || !m_dxfMLeaderStyles.emplace(
                    value.handle, std::move(source)).second)
                return false;
        }
        if (m_dxfMLeaderStyles.size() != changedHandles.size())
            return false;
        m_dxfMLeaderStyleState.owner = cData;
        m_dxfMLeaderStyleState.generation = cData->importGeneration;
        return hasUnchangedDxfMLeaderStyles();
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDxfMLeaderStyles() const noexcept {
    if (m_dxfMLeaderStyles.empty())
        return true;
    if (!hasUnchangedDxfNamedResourceState(m_dxfMLeaderStyleState))
        return false;
    try {
        std::unordered_set<std::uint32_t> typed, raws;
        for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
            const auto source = m_dxfMLeaderStyles.find(value.handle);
            if (source == m_dxfMLeaderStyles.end())
                continue;
            const auto baseline =
                cData->m_mleaderStyleBodyBaselines.find(value.handle);
            DRW_MLeaderStyle normalized = value;
            for (const int editedCode : source->second.editedFieldCodes) {
                if (isMLeaderColorCode(editedCode)
                    && !copyMLeaderColorField(normalized, value,
                                              editedCode))
                    return false;
            }
            if (baseline == cData->m_mleaderStyleBodyBaselines.end()
                || baseline->second != source->second.baseline
                || !typed.insert(value.handle).second
                || !standardDwgCommonEqual(normalized, source->second.model,
                                            cData->sourceVersion)
                || !mleaderPayloadEqual(normalized, source->second.model,
                                        cData->sourceVersion))
                return false;
        }
        for (const DRW_RawDxfObject& raw : cData->rawNamedResourceObjects) {
            const auto source = m_dxfMLeaderStyles.find(raw.handle);
            if (source == m_dxfMLeaderStyles.end())
                continue;
            if (!raws.insert(raw.handle).second
                || !sameNamedResourceRaw(raw, source->second.raw))
                return false;
        }
        return typed.size() == m_dxfMLeaderStyles.size()
            && raws.size() == typed.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDwgMLeaderStyleOutputSources() const noexcept {
    if (m_dwgMLeaderStyleOutputSources.empty())
        return m_dwgMLeaderStyleOutputOwner == nullptr
            && m_dwgMLeaderStyleOutputGeneration == 0u;
    if (cData == nullptr || m_dwgMLeaderStyleOutputOwner != cData
        || m_dwgMLeaderStyleOutputGeneration != cData->importGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || cData->mLeaderStyles.size()
            != m_dwgMLeaderStyleOutputSources.size()
        || m_extensionMLeaderStyleHandles.size()
            != m_dwgMLeaderStyleOutputSources.size())
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionMLeaderStyleHandles.size());
        for (const std::uint32_t handle : m_extensionMLeaderStyleHandles)
            if (!selected.insert(handle).second
                || m_dwgMLeaderStyleOutputSources.count(handle) != 1u)
                return false;
        std::unordered_set<std::uint32_t> currentHandles;
        currentHandles.reserve(cData->mLeaderStyles.size());
        for (const DRW_MLeaderStyle& current : cData->mLeaderStyles) {
            const auto source =
                m_dwgMLeaderStyleOutputSources.find(current.handle);
            if (source == m_dwgMLeaderStyleOutputSources.end()
                || !currentHandles.insert(current.handle).second
                || !standardDwgCommonEqual(source->second.model, current,
                    cData->sourceVersion)
                || !mleaderTypedPayloadEqual(source->second.model, current)
                || source->second.eed.size() != current.extData.size())
                return false;
            for (std::size_t index = 0u;
                 index < source->second.eed.size(); ++index) {
                if (current.extData[index] == nullptr
                    || !retainedVariantEqual(source->second.eed[index],
                                             *current.extData[index]))
                    return false;
            }
        }
        return currentHandles.size() == m_dwgMLeaderStyleOutputSources.size()
            && (!m_dwgAerialMLeaderProofRequired || hasQualifiedAc1024DwgAerialMLeaderStyles());
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDxfMLeaderStyles(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfMLeaderStyles.empty())
        return true;
    if (!dxfW || m_dxfMLeaderStylesInspected
        || !hasUnchangedDxfMLeaderStyles())
        return false;
    try {
        m_dxfMLeaderStylesInspected = inspectNamedResourceOutput(
            *dxfW, view, m_dxfMLeaderStyleState, m_dxfMLeaderStyles,
            "MLEADERSTYLE", [this, &view](const auto& source,
                                   std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_MLeaderStyle>(
                    body, [this, &source](const auto& value) {
                        // inspectNamedResourceOutput already proves every raw
                        // source group and mapped handle survived. Decode the
                        // selected typed role here without requiring source
                        // handles to equal their remapped output identities.
                        const auto matchesField =
                            [this, &source, &value](int code) {
                            if (isMLeaderInt32Code(code))
                                return mleaderInt32Value(value, code)
                                    == mleaderInt32Value(
                                        source.projection, code);
                            if (isMLeaderStringCode(code))
                                return mleaderStringValue(value, code)
                                    == mleaderStringValue(
                                        source.projection, code);
                            if (isMLeaderHandleCode(code)) {
                                if (dxfW == nullptr)
                                    return false;
                                const std::uint32_t sourceHandle =
                                    mleaderHandleValue(source.projection,
                                                       code);
                                std::uint32_t expected =
                                    dxfW->remapHandle(sourceHandle);
                                const auto* context =
                                    dxfW->getWritingContext();
                                if (context == nullptr
                                    || context->ambiguousSourceHandles.count(
                                        sourceHandle) != 0u)
                                        return false;
                                bool bound = expected != sourceHandle;
                                if (code == mleaderArrowHeadBlockHandleCode
                                    || code == mleaderBlockHandleCode) {
                                    if (cData == nullptr)
                                        return false;
                                    const DRW_Block_Record* sourceBlockRecord =
                                        nullptr;
                                    for (const DRW_Block_Record& record :
                                         cData->blockRecords) {
                                        if (record.handle != sourceHandle)
                                            continue;
                                        if (sourceBlockRecord != nullptr)
                                            return false;
                                        sourceBlockRecord = &record;
                                    }
                                    if (sourceBlockRecord == nullptr
                                        || sourceBlockRecord->name.empty())
                                        return false;
                                    const std::string blockNameKey =
                                        layoutSymbolKey(
                                            sourceBlockRecord->name);
                                    if (blockNameKey == "*MODEL_SPACE")
                                        expected =
                                            DRW::DxfModelSpaceBlockRecordHandle;
                                    else if (blockNameKey == "*PAPER_SPACE")
                                        expected =
                                            DRW::DxfPaperSpaceBlockRecordHandle;
                                    else
                                        expected =
                                            dxfW->getBlockRecordHandleToWrite(
                                                sourceBlockRecord->name);
                                    if (expected == 0u
                                        || expected == DRW::NoHandle)
                                        return false;
                                    bound = true;
                                }
                                for (const auto* aliases : {
                                        &context->sourceHandleToWrittenTableMap,
                                        &context->sourceHandleToWrittenObjectMap,
                                        &context->sourceHandleToMintedMap}) {
                                    const auto found = aliases->find(
                                        sourceHandle);
                                    if (found == aliases->end())
                                        continue;
                                    if (bound && expected != found->second)
                                        return false;
                                    expected = found->second;
                                    bound = true;
                                }
                                return bound && expected != 0u
                                    && expected != DRW::NoHandle
                                    && mleaderHandleValue(value, code)
                                        == expected;
                            }
                            return isMLeaderDoubleCode(code)
                                && std::isfinite(
                                    mleaderDoubleValue(value, code))
                                && mleaderDoubleValue(value, code)
                                    == mleaderDoubleValue(
                                        source.projection, code);
                        };
                        return !source.editedFieldCodes.empty()
                            && std::all_of(
                                source.editedFieldCodes.begin(),
                                source.editedFieldCodes.end(),
                                matchesField);
                    });
            });
        return m_dxfMLeaderStylesInspected;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectAerialDwgMLeaderStyleTables(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!m_dwgAerialMLeaderProofRequired)
        return true;
    if (!dxfW || view.version != DRW::AC1024 || m_dwgAerialMLeaderTablesInspected
        || !hasQualifiedAc1024DwgAerialMLeaderStyles())
        return false;
    try {
        const auto line = dxfW->dxfWriteSourceLinetypeTargetHandle(0x14u);
        const auto text = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        if (line != 0x14u || text == 0u || text == DRW::NoHandle || text == line)
            return false;
        const auto& sourceLine = *m_dwgAerialMLeaderLType;
        const auto& sourceText = *m_dwgAc1024StandardTextStyle;
        std::string_view currentName;
        std::size_t lines = 0u, texts = 0u;
        const bool tables = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                currentName = name;
                return handle == line || handle == text;
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (shape.handle == line)
                    return ++lines == 1u && currentName == "LTYPE"
                        && decoder.decodeRecord<DRW_LType>(body, [&](const DRW_LType& actual) {
                            return asciiIdentifierEquals(actual.name, "BYBLOCK")
                                && actual.parentHandle == 5u && actual.flags == sourceLine.flags
                                && actual.desc == sourceLine.desc && actual.alignment == 'A'
                                && actual.size == 0 && actual.length == 0.0
                                && actual.path.empty() && actual.segments.empty();
                        });
                return ++texts == 1u && currentName == "STYLE"
                    && decoder.decodeRecord<DRW_Textstyle>(body, [&](const DRW_Textstyle& actual) {
                        return asciiIdentifierEquals(actual.name, "STANDARD")
                            && actual.parentHandle == 3u && actual.flags == sourceText.flags
                            && actual.height == sourceText.height && actual.width == sourceText.width
                            && actual.oblique == sourceText.oblique && actual.genFlag == sourceText.genFlag
                            && actual.lastHeight == sourceText.lastHeight && actual.font == sourceText.font
                            && actual.bigFont == sourceText.bigFont && actual.fontFamily == sourceText.fontFamily;
                    });
            });
        m_dwgAerialMLeaderTablesInspected = tables && lines == 1u && texts == 1u;
        return m_dwgAerialMLeaderTablesInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAerialDwgMLeaderStyleOutput() noexcept {
    if (!m_dwgAerialMLeaderProofRequired)
        return true;
    if (!dxfW || !m_dwgAerialMLeaderTablesInspected || !m_dwgMLeaderStylesInspected)
        return false;
    try {
        DRW_Class row;
        if (!hasQualifiedAc1024DwgAerialMLeaderStyles(&row) || !dxfW->dxfWriteClassMatches(row))
            return false;
        const auto text = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        return dxfW->dxfWriteSourceLinetypeTargetHandle(0x14u) == 0x14u
            && dxfW->dxfWriteRecordHasIdentity(0x14u, "LTYPE", "TABLES")
            && dxfW->dxfWriteRecordHasOwner(0x14u, 5u)
            && dxfW->dxfWriteSourceTableHasIdentity(0x11u, text, "STYLE", 3u);
    } catch (...) { return false; }
}
