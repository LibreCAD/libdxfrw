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
bool dx_iface::inspectDwgAssociativeVariables(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "ACDBASSOCVARIABLE output proof rejected: "
                      << reason << '\n';
        return false;
    };
    if (m_dwgAssociativeVariableSourceOwner == nullptr)
        return m_dwgAssociativeVariableSources.empty()
            && m_dwgAssociativeVariableNetworks.empty()
            && m_dwgAssociativeVariableDictionaries.empty()
            && m_dwgAssociativeVariableOutputProofs.empty()
            && m_dwgAssociativeVariableGraphOutputProofs.empty();
    m_dwgAssociativeVariablesInspected = false;
    m_dwgAssociativeVariableOutputProofs.clear();
    m_dwgAssociativeVariableGraphOutputProofs.clear();
    if (dxfW == nullptr
        || view.version != m_dwgAssociativeVariableOutputVersion
        || view.binary != m_dwgAssociativeVariableOutputBinary
        || !hasUnchangedDwgAssociativeVariables())
        return reject("source snapshot or output format changed");
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return reject("writer source-to-output map is missing");

    const auto mapHandle = [this, context](std::uint32_t source,
                                            std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u)
            return true;
        if (source == DRW::NoHandle
            || context->ambiguousSourceHandles.count(source) != 0u)
            return false;
        bool mapped = false;
        const auto merge = [&emitted, &mapped, source](
                const std::map<std::uint32_t, std::uint32_t>& bindings) {
            const auto found = bindings.find(source);
            if (found == bindings.end())
                return true;
            if (found->second == 0u || found->second == DRW::NoHandle
                || (mapped && emitted != found->second))
                return false;
            emitted = found->second;
            mapped = true;
            return true;
        };
        if (!merge(context->sourceHandleToWrittenTableMap)
            || !merge(context->sourceHandleToWrittenObjectMap)
            || !merge(context->sourceHandleToMintedMap))
            return false;
        const std::uint32_t explicitRemap = dxfW->remapHandle(source);
        if (explicitRemap != source) {
            if (mapped && emitted != explicitRemap)
                return false;
            emitted = explicitRemap;
            mapped = true;
        }
        if (!mapped)
            emitted = source;
        return emitted != 0u && emitted != DRW::NoHandle;
    };

    try {
        std::map<std::uint32_t, const DwgAssociativeVariableSource*>
            expectedVariables;
        std::map<std::uint32_t, const DwgAssociativeVariableNetworkSource*>
            expectedNetworks;
        std::map<std::uint32_t, const DRW_Dictionary*>
            expectedDictionaries;
        auto projectedNetworkSources = m_dwgAssociativeVariableNetworks;
        if (m_selectedDwgAssociativeSource == cData) {
            const auto root = projectedNetworkSources.find(
                m_selectedDwgAssociativeRootHandle);
            if (root == projectedNetworkSources.end())
                return reject("selected associative root network snapshot is absent");
            root->second.model = m_selectedDwgAssociativeRootOutput;
        }
        for (const auto& item : m_dwgAssociativeVariableSources) {
            std::uint32_t emitted = 0u;
            if (!mapHandle(item.first, emitted)
                || !expectedVariables.emplace(emitted, &item.second).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "ACDBASSOCVARIABLE", "OBJECTS"))
                return reject("variable output identity is absent or ambiguous");
        }
        for (const auto& item : projectedNetworkSources) {
            std::uint32_t emitted = 0u, dictionary = 0u, owner = 0u;
            const std::uint32_t sourceDictionaryHandle =
                static_cast<std::uint32_t>(item.second.model.parentHandle);
            const auto sourceDictionary =
                m_dwgAssociativeVariableDictionaries.find(
                    sourceDictionaryHandle);
            if (!mapHandle(item.first, emitted)
                || sourceDictionary
                    == m_dwgAssociativeVariableDictionaries.end()
                || !mapHandle(sourceDictionaryHandle, dictionary)
                || sourceDictionary->second.parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)()
                || !mapHandle(static_cast<std::uint32_t>(
                        sourceDictionary->second.parentHandle), owner)
                || !expectedNetworks.emplace(emitted, &item.second).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "ACDBASSOCNETWORK", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, dictionary)
                || !dxfW->dxfWriteRecordHasIdentity(
                    dictionary, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(dictionary, owner))
                return reject("network or owning dictionary output role is absent");
            m_dwgAssociativeVariableGraphOutputProofs.push_back({
                item.first, emitted, sourceDictionaryHandle, dictionary,
                false});
            if (!expectedDictionaries.emplace(
                    dictionary, &sourceDictionary->second).second
                && expectedDictionaries.at(dictionary)
                    != &sourceDictionary->second)
                return reject("network dictionary output identity is aliased");
        }
        for (const auto& item : m_dwgAssociativeVariableDictionaries) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (item.second.parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)()
                || !mapHandle(item.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(
                        item.second.parentHandle), owner)
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
                return reject("network dictionary source/output owner binding is absent");
            m_dwgAssociativeVariableGraphOutputProofs.push_back({
                item.first, emitted,
                static_cast<std::uint32_t>(item.second.parentHandle), owner,
                true});
        }
        if (expectedVariables.size()
                != m_dwgAssociativeVariableSources.size()
            || expectedNetworks.size()
                != m_dwgAssociativeVariableNetworks.size()
            || expectedDictionaries.size()
                != m_dwgAssociativeVariableDictionaries.size()
            || m_dwgAssociativeVariableGraphOutputProofs.size()
                != m_dwgAssociativeVariableNetworks.size()
                    + m_dwgAssociativeVariableDictionaries.size())
            return reject("source identity maps are incomplete");

        m_dwgAssociativeVariableOutputProofs.reserve(
            m_dwgAssociativeVariableSources.size());
        for (const auto& item : m_dwgAssociativeVariableSources) {
            const DRW_AssociativeObject& source = item.second.model;
            std::uint32_t emitted = 0u, emittedNetwork = 0u;
            if (!mapHandle(source.handle, emitted)
                || !mapHandle(source.m_owningNetworkHandle,
                              emittedNetwork)
                || emittedNetwork == 0u
                || !dxfW->dxfWriteRecordHasOwner(emitted, emittedNetwork))
                return reject("variable owner/network role is invalid");
            const auto network = m_dwgAssociativeVariableNetworks.find(
                source.m_owningNetworkHandle);
            if (network == m_dwgAssociativeVariableNetworks.end())
                return reject("variable owning network was not snapshotted");
            const std::uint32_t sourceNetworkDictionary =
                static_cast<std::uint32_t>(network->second.model.parentHandle);
            std::uint32_t emittedNetworkDictionary = 0u;
            const auto dictionary =
                m_dwgAssociativeVariableDictionaries.find(
                    sourceNetworkDictionary);
            if (dictionary == m_dwgAssociativeVariableDictionaries.end()
                || !mapHandle(sourceNetworkDictionary,
                              emittedNetworkDictionary))
                return reject("variable network dictionary mapping is missing");

            for (const std::uint32_t reactor : source.reactorHandles) {
                std::uint32_t emittedReactor = 0u;
                if (!mapHandle(reactor, emittedReactor)
                    || emittedReactor == 0u
                    || dxfW->dxfWriteRecordHandleCount(emittedReactor) != 1u)
                    return reject("variable reactor output reference is unresolved");
            }
            for (const DRW_AssociativeHandleRef& dependencyRef :
                 source.m_variableOwnedDependencies) {
                std::uint32_t emittedDependency = 0u;
                const bool mapped = mapHandle(dependencyRef.m_handle,
                                               emittedDependency);
                const auto binding =
                    context->sourceHandleToWrittenObjectMap.find(
                        dependencyRef.m_handle);
                const bool identity = mapped
                    && binding
                        != context->sourceHandleToWrittenObjectMap.end()
                    && binding->second == emittedDependency
                    && dxfW->dxfWriteRecordHasIdentity(
                        emittedDependency, "ACDBASSOCVALUEDEPENDENCY",
                        "OBJECTS")
                    && dxfW->dxfWriteRecordHasOwner(
                        emittedDependency, emitted);
                if (!dependencyRef.m_isOwned || !identity) {
                    if (debug)
                        std::cerr << "ACDBASSOCVARIABLE child proof: source="
                                  << proxyHandleString(source.handle)
                                  << " child="
                                  << proxyHandleString(
                                         dependencyRef.m_handle)
                                  << " emitted="
                                  << proxyHandleString(emittedDependency)
                                  << " owner="
                                  << proxyHandleString(emitted)
                                  << " mapped=" << mapped
                                  << " identity=" << identity
                                  << " record="
                                  << dxfW->dxfWriteRecordHasIdentity(
                                         emittedDependency,
                                         "ACDBASSOCVALUEDEPENDENCY",
                                         "OBJECTS")
                                  << " owner-match="
                                  << dxfW->dxfWriteRecordHasOwner(
                                         emittedDependency, emitted)
                                  << '\n';
                    return reject("owned value-dependency output identity/owner is unresolved");
                }
            }

            DwgAssociativeVariableOutputProof proof;
            proof.sourceHandle = source.handle;
            proof.emittedHandle = emitted;
            proof.sourceNetwork = source.m_owningNetworkHandle;
            proof.emittedNetwork = emittedNetwork;
            proof.sourceNetworkDictionary = sourceNetworkDictionary;
            proof.emittedNetworkDictionary = emittedNetworkDictionary;
            proof.sourceDictionaryOwner = static_cast<std::uint32_t>(
                dictionary->second.parentHandle);
            if (!mapHandle(proof.sourceDictionaryOwner,
                           proof.emittedDictionaryOwner))
                return reject("network dictionary owner could not be mapped");
            m_dwgAssociativeVariableOutputProofs.push_back(proof);
        }

        const auto appendExtData = [](const DRW_AssociativeObject& source,
                                      std::vector<DRW_Variant>& groups) {
            for (const DRW_Variant* value : source.extData) {
                if (value == nullptr)
                    return false;
                groups.push_back(*value);
            }
            return true;
        };
        const auto rawVariableFields = [&appendExtData](
                const DRW_AssociativeObject& source,
                std::vector<DRW_Variant>& groups) {
            groups.emplace_back(5, proxyHandleString(source.handle));
            if (!source.reactorHandles.empty()) {
                groups.emplace_back(102, std::string("{ACAD_REACTORS"));
                for (const std::uint32_t reactor : source.reactorHandles)
                    groups.emplace_back(330, proxyHandleString(reactor));
                groups.emplace_back(102, std::string("}"));
            }
            groups.emplace_back(330,
                proxyHandleString(static_cast<std::uint32_t>(
                    source.parentHandle)));
            groups.emplace_back(100, std::string("AcDbAssocAction"));
            groups.emplace_back(90, static_cast<std::int32_t>(
                source.m_classVersion));
            groups.emplace_back(90, source.m_geometryStatus);
            groups.emplace_back(330,
                proxyHandleString(source.m_owningNetworkHandle));
            groups.emplace_back(360, std::string("0"));
            groups.emplace_back(90, source.m_actionIndex);
            groups.emplace_back(90, source.m_maxDependencyIndex);
            groups.emplace_back(90, static_cast<std::int32_t>(0));
            groups.emplace_back(100, std::string("AcDbAssocVariable"));
            groups.emplace_back(90,
                static_cast<std::int32_t>(source.m_variableClassVersion));
            groups.emplace_back(1, source.m_variableName);
            groups.emplace_back(1, source.m_variableExpression);
            groups.emplace_back(1, source.m_variableEvaluator);
            groups.emplace_back(1, source.m_variableDescription);
            groups.emplace_back(70, source.m_variableValueCode);
            if (source.m_variableValueCode == 40)
                groups.emplace_back(40, source.m_variableValueReal);
            else
                groups.emplace_back(90, source.m_variableValueInt32);
            groups.emplace_back(290, source.m_variableHasT78 ? 1 : 0);
            groups.emplace_back(1, source.m_variableT78);
            groups.emplace_back(290, source.m_variableB290 ? 1 : 0);
            return appendExtData(source, groups);
        };
        const auto rawNetworkFields = [&appendExtData](
                const DRW_AssociativeObject& source,
                std::vector<DRW_Variant>& groups) {
            groups.emplace_back(5, proxyHandleString(source.handle));
            if (!source.reactorHandles.empty()) {
                groups.emplace_back(102, std::string("{ACAD_REACTORS"));
                for (const std::uint32_t reactor : source.reactorHandles)
                    groups.emplace_back(330, proxyHandleString(reactor));
                groups.emplace_back(102, std::string("}"));
            }
            groups.emplace_back(330,
                source.parentHandle == 0u ? std::string("C")
                : proxyHandleString(static_cast<std::uint32_t>(
                    source.parentHandle)));
            groups.emplace_back(100, std::string("AcDbAssocAction"));
            groups.emplace_back(90, static_cast<std::int32_t>(
                source.m_classVersion));
            groups.emplace_back(90, source.m_geometryStatus);
            groups.emplace_back(330,
                proxyHandleString(source.m_owningNetworkHandle));
            groups.emplace_back(360, std::string("0"));
            groups.emplace_back(90, source.m_actionIndex);
            groups.emplace_back(90, source.m_maxDependencyIndex);
            groups.emplace_back(90, static_cast<std::int32_t>(0));
            groups.emplace_back(100, std::string("AcDbAssocNetwork"));
            groups.emplace_back(90, source.m_networkVersion);
            groups.emplace_back(90, source.m_networkActionIndex);
            groups.emplace_back(90,
                static_cast<std::int32_t>(source.m_actions.size()));
            for (const DRW_AssociativeHandleRef& action : source.m_actions)
                groups.emplace_back(action.m_isOwned ? 360 : 330,
                                    proxyHandleString(action.m_handle));
            groups.emplace_back(90, static_cast<std::int32_t>(0));
            return appendExtData(source, groups);
        };

        std::unordered_set<std::uint32_t> seenVariables;
        std::unordered_set<std::uint32_t> seenNetworks;
        std::unordered_set<std::uint32_t> seenDictionaries;
        seenVariables.reserve(expectedVariables.size());
        seenNetworks.reserve(expectedNetworks.size());
        seenDictionaries.reserve(expectedDictionaries.size());
        bool namesMatch = true;
        const char* failureReason = "selected staged record validation failed";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&expectedVariables, &expectedNetworks, &expectedDictionaries,
             &namesMatch](std::string_view name, std::uint32_t handle) {
                const bool variable = asciiIdentifierEquals(
                    name, "ACDBASSOCVARIABLE");
                const bool network = asciiIdentifierEquals(
                    name, "ACDBASSOCNETWORK");
                const bool dictionary =
                    expectedDictionaries.count(handle) != 0u;
                if ((variable && expectedVariables.count(handle) == 0u)
                    || (network && expectedNetworks.count(handle) == 0u)
                    || (dictionary
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return variable || network || dictionary;
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                const auto dictionary = expectedDictionaries.find(
                    shape.handle);
                if (dictionary != expectedDictionaries.end()) {
                    if (shape.kind != dx_standard_output::Family::Dictionary
                        || !seenDictionaries.insert(shape.handle).second) {
                        failureReason = "network dictionary record shape is duplicated or invalid";
                        return false;
                    }
                    DRW_Dictionary expected = *dictionary->second;
                    const auto mapDictionaryHandle =
                        [&mapHandle](std::uint32_t& handle) {
                            std::uint32_t emitted = 0u;
                            if (!mapHandle(handle, emitted))
                                return false;
                            handle = emitted;
                            return true;
                        };
                    if (expected.parentHandle
                            > (std::numeric_limits<std::uint32_t>::max)()
                        || !mapDictionaryHandle(expected.handle)) {
                        failureReason = "network dictionary identity could not be mapped";
                        return false;
                    }
                    std::uint32_t parent = 0u;
                    if (!mapHandle(static_cast<std::uint32_t>(
                            expected.parentHandle), parent)) {
                        failureReason = "network dictionary owner could not be mapped";
                        return false;
                    }
                    expected.parentHandle = parent;
                    if (expected.xDictHandle != 0u
                        && !mapDictionaryHandle(expected.xDictHandle)) {
                        failureReason = "network dictionary extension reference could not be mapped";
                        return false;
                    }
                    for (std::uint32_t& reactor : expected.reactorHandles)
                        if (!mapDictionaryHandle(reactor)) {
                            failureReason = "network dictionary reactor could not be mapped";
                            return false;
                        }
                    for (DRW_Dictionary::Entry& entry : expected.m_entries) {
                        if (!mapDictionaryHandle(entry.m_handle)) {
                            failureReason = "network dictionary target could not be mapped";
                            return false;
                        }
                        if (entry.m_dxfHandleCode
                            == DRW_Dictionary::Entry::DxfHandleCode::Unspecified)
                            entry.m_dxfHandleCode = expected.hardOwner
                                ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                                : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
                    }
                    expected.setDwgCommonObjectState(0, 0u, false);
                    expected.setDwgCommonLinkTailValidated(false);
                    if (!expected.reactorHandles.empty()) {
                        std::list<DRW_Variant> reactors;
                        reactors.emplace_back(102,
                            UTF8STRING("ACAD_REACTORS"));
                        for (const std::uint32_t handle :
                             expected.reactorHandles)
                            reactors.emplace_back(330,
                                proxyHandleString(handle));
                        reactors.emplace_back(102, UTF8STRING("}"));
                        expected.appData.push_front(std::move(reactors));
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&expected, &failureReason](
                                const DRW_Dictionary& actual) {
                            const bool equal = standardDwgModelsEqual(
                                expected, actual, DRW::AC1024,
                                dwgObjType::DICTIONARY);
                            if (!equal)
                                failureReason = "network dictionary fields or membership differ";
                            return equal;
                        });
                    return decoded;
                }

                const auto network = expectedNetworks.find(shape.handle);
                if (network != expectedNetworks.end()) {
                    if (shape.kind != dx_standard_output::Family::Other
                        || !seenNetworks.insert(shape.handle).second) {
                        failureReason = "network record shape is duplicated or invalid";
                        return false;
                    }
                    const DRW_AssociativeObject& source =
                        network->second->model;
                    std::vector<DRW_Variant> rawGroups;
                    std::size_t mismatch = 0u;
                    if (!rawNetworkFields(source, rawGroups)
                        || !dx_standard_output::rawScalarTransportEqual(
                            rawGroups, body, view, mapHandle, false,
                            DRW::kMaxDxfBinaryPayloadBytes, false,
                            dx_standard_output::RawHandleTransport::ObjectScopes,
                            false, &mismatch)) {
                        if (debug) {
                            std::cerr << "ACDBASSOCVARIABLE network raw mismatch: source="
                                      << proxyHandleString(source.handle)
                                      << " projected-actions="
                                      << source.m_actions.size()
                                      << " field=" << mismatch;
                            if (mismatch < rawGroups.size())
                                std::cerr << " code="
                                          << rawGroups[mismatch].code();
                            std::cerr << '\n';
                        }
                        failureReason = "network raw DXF fields or handle roles differ";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeAssociativeRecord(
                        "ACDBASSOCNETWORK", body,
                        [&source, &mapHandle, &failureReason](
                                const DRW_AssociativeObject& actual) {
                            std::vector<std::uint32_t> references;
                            dx_standard_output::NoLayerReferences noLayerRefs;
                            if (!dx_standard_output::commonEqual(
                                    source, actual,
                                    dx_standard_output::Family::Other,
                                    mapHandle, references, noLayerRefs)) {
                                failureReason = "decoded network common identity, owner or reactor fields differ";
                                return false;
                            }
                            if (actual.m_recordName != source.m_recordName
                                || actual.m_classVersion
                                    != source.m_classVersion
                                || actual.m_geometryStatus
                                    != source.m_geometryStatus
                                || actual.m_actionIndex
                                    != source.m_actionIndex
                                || actual.m_maxDependencyIndex
                                    != source.m_maxDependencyIndex
                                || actual.m_actionBodyHandle != 0u
                                || !actual.m_networkFieldsParsed
                                || actual.m_networkVersion
                                    != source.m_networkVersion
                                || actual.m_networkActionIndex
                                    != source.m_networkActionIndex
                                || actual.m_actions.size()
                                    != source.m_actions.size()) {
                                failureReason = "decoded network action fields or membership count differ";
                                return false;
                            }
                            std::uint32_t expectedNetwork = 0u;
                            if (!mapHandle(source.m_owningNetworkHandle,
                                           expectedNetwork)
                                || actual.m_owningNetworkHandle
                                    != expectedNetwork) {
                                failureReason = "decoded network parent-network reference differs";
                                return false;
                            }
                            for (std::size_t index = 0u;
                                 index < source.m_actions.size(); ++index) {
                                std::uint32_t expectedAction = 0u;
                                if (!mapHandle(
                                        source.m_actions[index].m_handle,
                                        expectedAction)
                                    || actual.m_actions[index].m_handle
                                        != expectedAction
                                    || actual.m_actions[index].m_isOwned
                                        != source.m_actions[index].m_isOwned) {
                                    failureReason = "decoded network action reference or owner role differs";
                                    return false;
                                }
                            }
                            return true;
                        });
                    if (!decoded
                        && std::string_view(failureReason)
                            == "selected staged record validation failed")
                        failureReason = "network record could not be decoded";
                    return decoded;
                }

                const auto variable = expectedVariables.find(shape.handle);
                if (variable == expectedVariables.end()
                    || shape.kind != dx_standard_output::Family::Other
                    || !seenVariables.insert(shape.handle).second) {
                    failureReason = "variable record identity, shape or uniqueness is invalid";
                    return false;
                }
                const DRW_AssociativeObject& source =
                    variable->second->model;
                std::vector<DRW_Variant> rawGroups;
                if (!rawVariableFields(source, rawGroups)
                    || !dx_standard_output::rawScalarTransportEqual(
                        rawGroups, body, view, mapHandle, false,
                        DRW::kMaxDxfBinaryPayloadBytes, false,
                        dx_standard_output::RawHandleTransport::ObjectScopes)) {
                    failureReason = "variable raw DXF fields or handle roles differ";
                    return false;
                }
                dx_standard_output::Decoder decoder(view);
                const bool decoded = decoder.decodeAssociativeRecord(
                    "ACDBASSOCVARIABLE", body,
                    [&source, &mapHandle](
                            const DRW_AssociativeObject& actual) {
                        std::vector<std::uint32_t> references;
                        dx_standard_output::NoLayerReferences noLayerRefs;
                        if (!dx_standard_output::commonEqual(
                                source, actual,
                                dx_standard_output::Family::Other,
                                mapHandle, references, noLayerRefs)
                            || actual.m_recordName != source.m_recordName
                            || actual.m_classVersion != source.m_classVersion
                            || actual.m_geometryStatus
                                != source.m_geometryStatus
                            || actual.m_actionIndex != source.m_actionIndex
                            || actual.m_maxDependencyIndex
                                != source.m_maxDependencyIndex
                            || actual.m_actionBodyHandle != 0u
                            || !actual.m_associativeVariableFieldsParsed
                            || actual.m_variableClassVersion
                                != source.m_variableClassVersion
                            || actual.m_variableName != source.m_variableName
                            || actual.m_variableExpression
                                != source.m_variableExpression
                            || actual.m_variableEvaluator
                                != source.m_variableEvaluator
                            || actual.m_variableDescription
                                != source.m_variableDescription
                            || !actual.m_variableValueParsed
                            || actual.m_variableValueCode
                                != source.m_variableValueCode
                            || actual.m_variableValueKind
                                != source.m_variableValueKind
                            || actual.m_variableValueInt32
                                != source.m_variableValueInt32
                            || actual.m_variableHasT78
                                != source.m_variableHasT78
                            || actual.m_variableT78 != source.m_variableT78
                            || actual.m_variableB290
                                != source.m_variableB290
                            || !retainedDoubleEqual(
                                actual.m_variableValueReal,
                                source.m_variableValueReal)
                            || std::signbit(actual.m_variableValueReal)
                                != std::signbit(source.m_variableValueReal))
                            return false;
                        std::uint32_t expectedNetwork = 0u;
                        return mapHandle(source.m_owningNetworkHandle,
                                         expectedNetwork)
                            && actual.m_owningNetworkHandle
                                == expectedNetwork;
                    });
                if (!decoded)
                    failureReason = "decoded variable fields or owner/reactor links differ";
                return decoded;
            });

        if (!inspected || !namesMatch
            || seenVariables.size() != expectedVariables.size()
            || seenNetworks.size() != expectedNetworks.size()
            || seenDictionaries.size() != expectedDictionaries.size()
            || m_dwgAssociativeVariableOutputProofs.size()
                != m_dwgAssociativeVariableSources.size()) {
            if (!namesMatch)
                failureReason = "staged output contains an unexpected variable, network or dictionary identity";
            else if (inspected
                && seenVariables.size() != expectedVariables.size())
                failureReason = "staged variable count does not match source snapshot";
            else if (inspected
                && seenNetworks.size() != expectedNetworks.size())
                failureReason = "staged network count does not match source snapshot";
            else if (inspected
                && seenDictionaries.size() != expectedDictionaries.size())
                failureReason = "staged network dictionary count does not match source snapshot";
            if (debug)
                std::cerr << "ACDBASSOCVARIABLE output proof diagnostics: scan="
                          << inspected << " names-match=" << namesMatch
                          << " variables=" << seenVariables.size() << "/"
                          << expectedVariables.size() << " networks="
                          << seenNetworks.size() << "/"
                          << expectedNetworks.size() << " dictionaries="
                          << seenDictionaries.size() << "/"
                          << expectedDictionaries.size() << '\n';
            return reject(failureReason);
        }
        m_dwgAssociativeVariablesInspected = true;
        if (debug)
            std::cerr << "ACDBASSOCVARIABLE physical output proof: source-records="
                      << m_dwgAssociativeVariableSources.size()
                      << " staged-readback-records="
                      << seenVariables.size() << " networks="
                      << seenNetworks.size() << " dictionaries="
                      << seenDictionaries.size() << " format="
                      << (view.binary ? "binary" : "ascii")
                      << " version=" << static_cast<int>(view.version)
                      << '\n';
        return true;
    } catch (...) {
        m_dwgAssociativeVariableOutputProofs.clear();
        m_dwgAssociativeVariableGraphOutputProofs.clear();
        return reject("allocation or decoder exception");
    }
}

bool dx_iface::finalizeDwgAssociativeVariables() const noexcept {
    if (m_dwgAssociativeVariableSourceOwner == nullptr)
        return m_dwgAssociativeVariableSources.empty()
            && m_dwgAssociativeVariableNetworks.empty()
            && m_dwgAssociativeVariableDictionaries.empty()
            && m_dwgAssociativeVariableOutputProofs.empty()
            && m_dwgAssociativeVariableGraphOutputProofs.empty();
    if (dxfW == nullptr || !m_dwgAssociativeVariablesInspected
        || !hasUnchangedDwgAssociativeVariables()
        || m_dwgAssociativeVariableOutputProofs.size()
            != m_dwgAssociativeVariableSources.size()
        || m_dwgAssociativeVariableGraphOutputProofs.size()
            != m_dwgAssociativeVariableNetworks.size()
                + m_dwgAssociativeVariableDictionaries.size())
        return false;
    const auto outputNetworkModel = [this](std::uint32_t sourceHandle)
            -> const DRW_AssociativeObject* {
        if (m_selectedDwgAssociativeSource == m_dwgAssociativeVariableSourceOwner
            && sourceHandle == m_selectedDwgAssociativeRootHandle)
            return &m_selectedDwgAssociativeRootOutput;
        const auto found = m_dwgAssociativeVariableNetworks.find(sourceHandle);
        return found == m_dwgAssociativeVariableNetworks.end()
            ? nullptr : &found->second.model;
    };
    for (const DwgAssociativeVariableGraphOutputProof& proof :
         m_dwgAssociativeVariableGraphOutputProofs) {
        const char* recordName = proof.dictionary
            ? "DICTIONARY" : "ACDBASSOCNETWORK";
        if (proof.sourceHandle == 0u || proof.emittedHandle == 0u
            || proof.emittedHandle == DRW::NoHandle
            || proof.sourceOwner == 0u || proof.emittedOwner == 0u
            || proof.emittedOwner == DRW::NoHandle
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceHandle, proof.emittedHandle, recordName,
                "OBJECTS", proof.emittedOwner)
            || !dxfW->dxfWriteRecordHasOwner(
                proof.emittedHandle, proof.emittedOwner)
            || dxfW->dxfWriteRecordHandleCount(proof.emittedHandle) != 1u)
            return false;
        if (proof.dictionary) {
            const auto dictionary =
                m_dwgAssociativeVariableDictionaries.find(
                    proof.sourceHandle);
            if (dictionary == m_dwgAssociativeVariableDictionaries.end())
                return false;
            const auto verifyReference = [this](std::uint32_t source) {
                const std::uint32_t emitted = dxfW->remapHandle(source);
                return source != 0u && source != DRW::NoHandle
                    && emitted != 0u && emitted != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(emitted) == 1u;
            };
            for (const DRW_Dictionary::Entry& entry :
                 dictionary->second.m_entries)
                if (!verifyReference(entry.m_handle))
                    return false;
            for (const std::uint32_t reactor :
                 dictionary->second.reactorHandles)
                if (!verifyReference(reactor))
                    return false;
            if (dictionary->second.xDictHandle != 0u
                && !verifyReference(dictionary->second.xDictHandle))
                return false;
        } else {
            const DRW_AssociativeObject* network = outputNetworkModel(
                proof.sourceHandle);
            if (network == nullptr)
                return false;
            const auto verifyReference = [this](std::uint32_t source) {
                const std::uint32_t emitted = dxfW->remapHandle(source);
                return source != 0u && source != DRW::NoHandle
                    && emitted != 0u && emitted != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(emitted) == 1u;
            };
            if (network->m_owningNetworkHandle != 0u
                && !verifyReference(
                    network->m_owningNetworkHandle))
                return false;
            for (const DRW_AssociativeHandleRef& action : network->m_actions)
                if (!verifyReference(action.m_handle))
                    return false;
            for (const std::uint32_t reactor : network->reactorHandles)
                if (!verifyReference(reactor))
                    return false;
        }
    }
    for (const DwgAssociativeVariableOutputProof& proof :
         m_dwgAssociativeVariableOutputProofs) {
        const auto source = m_dwgAssociativeVariableSources.find(
            proof.sourceHandle);
        const DRW_AssociativeObject* network = outputNetworkModel(
            proof.sourceNetwork);
        const auto dictionary = m_dwgAssociativeVariableDictionaries.find(
            proof.sourceNetworkDictionary);
        if (source == m_dwgAssociativeVariableSources.end()
            || network == nullptr
            || dictionary == m_dwgAssociativeVariableDictionaries.end()
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceHandle, proof.emittedHandle,
                "ACDBASSOCVARIABLE", "OBJECTS", proof.emittedNetwork)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceNetwork, proof.emittedNetwork,
                "ACDBASSOCNETWORK", "OBJECTS",
                proof.emittedNetworkDictionary)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceNetworkDictionary,
                proof.emittedNetworkDictionary, "DICTIONARY", "OBJECTS",
                proof.emittedDictionaryOwner)
            || !dxfW->dxfWriteRecordHasOwner(
                proof.emittedNetworkDictionary,
                proof.emittedDictionaryOwner))
            return false;
        for (const std::uint32_t reactor :
             source->second.model.reactorHandles) {
            const std::uint32_t emitted = dxfW->remapHandle(reactor);
            if (reactor == 0u || emitted == 0u || emitted == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u)
                return false;
        }
        for (const DRW_AssociativeHandleRef& dependencyRef :
             source->second.model.m_variableOwnedDependencies) {
            const std::uint32_t emitted = dxfW->remapHandle(
                dependencyRef.m_handle);
            if (!dependencyRef.m_isOwned
                || !dxfW->dxfWriteSourceObjectHasIdentity(
                    dependencyRef.m_handle, emitted,
                    "ACDBASSOCVALUEDEPENDENCY", "OBJECTS",
                    proof.emittedHandle))
                return false;
        }
        for (const DRW_AssociativeHandleRef& action : network->m_actions) {
            const std::uint32_t emitted = dxfW->remapHandle(action.m_handle);
            if (action.m_handle == 0u || emitted == 0u
                || emitted == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u)
                return false;
        }
        for (const DRW_Dictionary::Entry& entry :
             dictionary->second.m_entries) {
            const std::uint32_t emitted = dxfW->remapHandle(entry.m_handle);
            if (entry.m_handle == 0u || emitted == 0u
                || emitted == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u)
                return false;
        }
    }
    return true;
}

bool dx_iface::prepareDwgAssociativeDimensionDependencies(
        DRW::Version version, bool binary, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "ACDBASSOCDEPENDENCY source snapshot rejected: "
                      << reason << '\n';
        return false;
    };
    m_dwgAssociativeDimensionDependencies.clear();
    m_dwgAssociativeDimensionDependencyOutputProofs.clear();
    m_dwgAssociativeDimensionDependencySourceOwner = nullptr;
    m_dwgAssociativeDimensionDependencySourceGeneration = 0u;
    m_dwgAssociativeDimensionDependencySourceBytes = 0u;
    m_dwgAssociativeDimensionDependencyOutputVersion = DRW::UNKNOWNV;
    m_dwgAssociativeDimensionDependencyOutputBinary = false;
    m_dwgAssociativeDimensionDependenciesInspected = false;
    if (cData == nullptr)
        return reject("no source container");
    if (cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024)
        return true;

    constexpr std::size_t maxRecords = 100000u;
    try {
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associativeByHandle;
        associativeByHandle.reserve(cData->dwgAssociativeObjects.size());
        std::size_t dependencyCount = 0u;
        std::size_t bodyCount = 0u;
        const auto isDimensionBodyName = [](const std::string& name) {
            return asciiIdentifierEquals(name,
                       "ACDBASSOCDIMDEPENDENCYBODY")
                || asciiIdentifierEquals(name,
                       "ASSOCDIMDEPENDENCYBODY");
        };
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects) {
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !associativeByHandle.emplace(
                    object.handle, &object).second)
                return reject("associative source handles are ambiguous");
            if (isDimensionBodyName(object.m_recordName))
                ++bodyCount;
        }
        const bool selectedGraph = m_selectedDwgAssociativeSource == cData;
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionAssociativeHandles.size());
        for (const std::uint32_t handle : m_extensionAssociativeHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second
                || associativeByHandle.count(handle) != 1u)
                return reject("selected associative handles are invalid or duplicated");
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(object.m_recordName,
                                       "ACDBASSOCDEPENDENCY"))
                continue;
            const auto body = associativeByHandle.find(
                object.m_dependencyBodyHandle);
            if (body != associativeByHandle.end()
                && isDimensionBodyName(body->second->m_recordName)
                && (!selectedGraph
                    || selected.count(object.handle) != 0u))
                ++dependencyCount;
        }
        if (selectedGraph) {
            bodyCount = static_cast<std::size_t>(std::count_if(
                m_extensionAssociativeHandles.begin(),
                m_extensionAssociativeHandles.end(),
                [&associativeByHandle, &isDimensionBodyName](
                        std::uint32_t handle) {
                    const auto object = associativeByHandle.find(handle);
                    return object != associativeByHandle.end()
                        && isDimensionBodyName(
                            object->second->m_recordName);
                }));
        }
        if (dependencyCount == 0u && bodyCount == 0u)
            return true;
        if (version != DRW::AC1024 || dependencyCount == 0u
            || bodyCount != dependencyCount
            || cData->dwgAssociativeObjects.size() > maxRecords
            || m_extensionAssociativeHandles.size() > maxRecords
            || (!selectedGraph
                && m_extensionAssociativeHandles.size()
                    != cData->dwgAssociativeObjects.size())) {
            if (debug)
                std::cerr << "ACDBASSOCDEPENDENCY profile counts: version="
                          << static_cast<unsigned>(version)
                          << " dimension-dependencies=" << dependencyCount
                          << " dimension-bodies=" << bodyCount
                          << " selected-associative="
                          << m_extensionAssociativeHandles.size()
                          << " source-associative="
                          << cData->dwgAssociativeObjects.size() << '\n';
            return reject("target version, complete selection, or matched dimension dependency/body profile differs");
        }

        std::unordered_map<std::uint32_t, const DRW_Entity*> entitiesByHandle;
        std::unordered_map<std::uint32_t, std::string> entitySections;
        const auto indexEntities = [&entitiesByHandle, &entitySections](
                const dx_ifaceBlock* block, const char* section) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->handle == 0u
                    || entity->handle == DRW::NoHandle)
                    continue;
                if (!entitiesByHandle.emplace(entity->handle, entity).second)
                    return false;
                entitySections.emplace(entity->handle, section);
            }
            return true;
        };
        if (!indexEntities(cData->mBlock, "ENTITIES"))
            return reject("dimension entity handles are ambiguous");
        for (const dx_ifaceBlock* block : cData->blocks)
            if (!indexEntities(block,
                    isFixedSpaceBlock(block) ? "ENTITIES" : "BLOCKS"))
                return reject("dimension entity handles are ambiguous");

        const auto completePrefix = [](const DRW_AssociativeObject& object,
                DRW_AssociativePrefixStatus::Kind kind,
                std::uint16_t classVersion, std::size_t handles,
                std::size_t values, std::int32_t count) {
            return std::count_if(object.m_prefixStatuses.begin(),
                object.m_prefixStatuses.end(),
                [kind, classVersion, handles, values, count](
                        const DRW_AssociativePrefixStatus& status) {
                    return status.m_kind == kind
                        && status.m_status
                            == DRW_AssociativePrefixStatus::ParseStatus::Complete
                        && status.m_classVersion == classVersion
                        && status.m_decodedHandleCount == handles
                        && status.m_decodedValueCount == values
                        && status.m_decodedCountValue == count;
                }) == 1;
        };
        const auto isDimensionDependency = [&associativeByHandle,
                &isDimensionBodyName](
                const DRW_AssociativeObject& dependency) {
            const auto body = associativeByHandle.find(
                dependency.m_dependencyBodyHandle);
            return body != associativeByHandle.end()
                && isDimensionBodyName(body->second->m_recordName);
        };
        std::size_t dynamicDependencyCount = 0u;
        std::unordered_set<std::uint32_t> dynamicDependencyBodies;
        for (const DRW_AssociativeObject& dependency :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(dependency.m_recordName,
                                       "ACDBASSOCDEPENDENCY")
                || isDimensionDependency(dependency)
                || (selectedGraph
                    && selected.count(dependency.handle) == 0u))
                continue;
            const auto body = std::find_if(
                cData->dynamicBlockObjects.begin(),
                cData->dynamicBlockObjects.end(),
                [&dependency](const DRW_DynamicBlockObject& candidate) {
                    return candidate.handle
                            == dependency.m_dependencyBodyHandle;
                });
            const auto parameter = std::find_if(
                cData->dynamicBlockObjects.begin(),
                cData->dynamicBlockObjects.end(),
                [&dependency](const DRW_DynamicBlockObject& candidate) {
                    return candidate.handle == dependency.m_dependencyHandle;
                });
            const auto owner = associativeByHandle.find(
                static_cast<std::uint32_t>(dependency.parentHandle));
            const bool parameterProfile =
                parameter != cData->dynamicBlockObjects.end()
                && parameter->m_bodyFullyDecoded
                && parameter->m_evalExprParsed
                && parameter->m_elementParsed
                && (parameter->m_kind
                        == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                    || parameter->m_kind
                        == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter);
            const bool bodyProfile =
                body != cData->dynamicBlockObjects.end()
                && body->m_kind
                    == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                && body->m_recordName == "BLOCKPARAMDEPENDENCYBODY"
                && body->m_bodyFullyDecoded
                && body->parentHandle == dependency.handle
                && body->m_adbVersion == 1
                && body->m_dimensionBaseVersion == 1
                && body->m_classVersion == 0
                && !body->m_dependencyName.empty()
                && body->xDictHandle == 0u
                && body->appData.empty()
                && body->extData.empty()
                && body->reactorHandles.empty();
            const std::size_t bodyOwners = static_cast<std::size_t>(
                std::count_if(cData->dwgAssociativeObjects.begin(),
                    cData->dwgAssociativeObjects.end(), [&dependency](
                        const DRW_AssociativeObject& candidate) {
                        return candidate.m_dependencyBodyHandle
                            == dependency.m_dependencyBodyHandle;
                    }));
            const bool ownerProfile = dependency.parentHandle
                    <= (std::numeric_limits<std::uint32_t>::max)()
                && owner != associativeByHandle.end()
                && asciiIdentifierEquals(owner->second->m_recordName,
                    "ACDBASSOC2DCONSTRAINTGROUP")
                && owner->second->m_constraintActionsParsed
                && std::count(owner->second->m_constraintActions.begin(),
                    owner->second->m_constraintActions.end(),
                    dependency.handle) == 1;
            const std::array<std::uint32_t, 3> links{{
                dependency.m_readDependencyHandle,
                dependency.m_writeDependencyHandle,
                dependency.m_dependencyNodeHandle}};
            const bool linksProfile = std::all_of(links.begin(), links.end(),
                [&associativeByHandle, &dependency](std::uint32_t handle) {
                    if (handle == 0u)
                        return true;
                    const auto peer = associativeByHandle.find(handle);
                    return peer != associativeByHandle.end()
                        && asciiIdentifierEquals(
                            peer->second->m_recordName,
                            "ACDBASSOCDEPENDENCY")
                        && peer->second->m_dependencyHandle
                            == dependency.m_dependencyHandle;
                });
            if (dependency.tType != DRW::ASSOCIATIVEOBJECT
                || !dependency.m_dependencyFieldsParsed
                || !dependency.m_dependencyWireComplete
                || dependency.m_classVersion != 1u
                || dependency.m_status != 0
                || dependency.m_dependencyOrder != 0
                || dependency.m_dependencyIsRead
                || !dependency.m_dependencyIsWrite
                || dependency.m_dependencyIsAttachedToObject
                || !dependency.m_dependencyIsDelegatingToOwningAction
                || dependency.m_dependencyHandle == 0u
                || dependency.m_dependencyHandle == DRW::NoHandle
                || dependency.m_dependencyBodyHandle == 0u
                || dependency.m_dependencyBodyHandle == DRW::NoHandle
                || dependency.m_dependencyNamePresent
                || !dependency.m_dependencyName.empty()
                || dependency.xDictHandle != 0u
                || !dependency.appData.empty()
                || !dependency.extData.empty()
                || !dependency.reactorHandles.empty()
                || dependency.m_prefixStatuses.size() != 1u
                || !completePrefix(dependency,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                    1u, 4u, 0u, 0)
                || !parameterProfile || !bodyProfile || bodyOwners != 1u
                || !ownerProfile || !linksProfile
                || !dynamicDependencyBodies.insert(
                    dependency.m_dependencyBodyHandle).second)
                return reject("non-dimension dependency is outside the decoded AC1024 dynamic-parameter profile");
            ++dynamicDependencyCount;
        }
        if (dynamicDependencyCount != dynamicDependencyBodies.size())
            return reject("dynamic parameter dependency bodies are not uniquely owned");
        std::size_t retainedBytes = 0u;
        for (const DRW_AssociativeObject& dependency :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(dependency.m_recordName,
                                       "ACDBASSOCDEPENDENCY")
                || !isDimensionDependency(dependency))
                continue;
            if (selectedGraph && selected.count(dependency.handle) == 0u)
                continue;
            if (selected.count(dependency.handle) != 1u
                || dependency.tType != DRW::ASSOCIATIVEOBJECT
                || !dependency.m_dependencyFieldsParsed
                || !dependency.m_dependencyWireComplete
                || dependency.m_classVersion != 1u
                || dependency.m_dependencyOrder != 0
                || dependency.m_dependencyIsRead
                || !dependency.m_dependencyIsWrite
                || !dependency.m_dependencyIsAttachedToObject
                || !dependency.m_dependencyIsDelegatingToOwningAction
                || dependency.m_dependencyHandle == 0u
                || dependency.m_dependencyHandle == DRW::NoHandle
                || dependency.m_dependencyBodyHandle == 0u
                || dependency.m_dependencyBodyHandle == DRW::NoHandle
                || dependency.m_dependencyNamePresent
                || !dependency.m_dependencyName.empty()
                || dependency.m_readDependencyHandle != 0u
                || dependency.m_dependencyNodeHandle != 0u
                || dependency.m_writeDependencyHandle != 0u
                || dependency.xDictHandle != 0u
                || !dependency.appData.empty()
                || !dependency.extData.empty()
                || !dependency.reactorHandles.empty()
                || !completePrefix(dependency,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                    1u, 4u, 0u, 0))
                return reject("dependency is outside the consumed AC1024 dimension profile");

            const auto owner = associativeByHandle.find(
                static_cast<std::uint32_t>(dependency.parentHandle));
            const auto body = associativeByHandle.find(
                dependency.m_dependencyBodyHandle);
            const auto dimension = entitiesByHandle.find(
                dependency.m_dependencyHandle);
            if (dependency.parentHandle == 0u
                || dependency.parentHandle >
                    (std::numeric_limits<std::uint32_t>::max)()
                || owner == associativeByHandle.end()
                || !asciiIdentifierEquals(owner->second->m_recordName,
                    "ACDBASSOC2DCONSTRAINTGROUP")
                || !owner->second->m_constraintGroupBodyParsed
                || !owner->second->m_constraintActionsParsed
                || std::count(owner->second->m_constraintActions.begin(),
                    owner->second->m_constraintActions.end(),
                    dependency.handle) != 1
                || body == associativeByHandle.end()
                || (!asciiIdentifierEquals(body->second->m_recordName,
                        "ACDBASSOCDIMDEPENDENCYBODY")
                    && !asciiIdentifierEquals(body->second->m_recordName,
                        "ASSOCDIMDEPENDENCYBODY"))
                || body->second->parentHandle != dependency.handle
                || !body->second->m_dimensionDependencyBodyParsed
                || body->second->m_dependencyBodyVersion != 1u
                || body->second->m_dimBaseVersion != 1u
                || body->second->m_classVersion != 1u
                || body->second->xDictHandle != 0u
                || !body->second->appData.empty()
                || !body->second->extData.empty()
                || !body->second->reactorHandles.empty()
                || !completePrefix(*body->second,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocDependencyBody,
                    1u, 0u, 4u, 0)
                || dimension == entitiesByHandle.end())
                return reject("dependency owner, target, or body edge is missing or ambiguous");

            const DRW_Entity* target = dimension->second;
            const bool dimensionType =
                (target->eType == DRW::DIMLINEAR
                    && dynamic_cast<const DRW_DimLinear*>(target) != nullptr)
                || (target->eType == DRW::DIMDIAMETRIC
                    && dynamic_cast<const DRW_DimDiametric*>(target) != nullptr);
            if (!dimensionType
                || std::count(target->reactorHandles.begin(),
                    target->reactorHandles.end(), dependency.handle) != 1)
                return reject("dependency target is not one source-bound dimension with its reactor backlink");
            if (selected.count(body->second->handle) != 1u
                || selected.count(owner->second->handle) != 1u)
                return reject("dependency, body, or owning group is not selected exactly once");

            DwgAssociativeDimensionDependencySource source;
            source.dependency = dependency;
            source.body = *body->second;
            source.constraintGroup = *owner->second;
            source.constraintGroupHandle = owner->second->handle;
            if (owner->second->parentHandle
                > (std::numeric_limits<std::uint32_t>::max)())
                return reject("owning constraint group has an unsupported owner handle");
            source.constraintGroupOwnerHandle = static_cast<std::uint32_t>(
                owner->second->parentHandle);
            source.constraintGroupRecordName = owner->second->m_recordName;
            source.constraintGroupClassVersion =
                owner->second->m_classVersion;
            source.constraintGroupVersion =
                owner->second->m_constraintGroupVersion;
            source.constraintGroupActions =
                owner->second->m_constraintActions;
            source.constraintGroupPrefixStatuses =
                owner->second->m_prefixStatuses;
            source.dimensionHandle = target->handle;
            const auto dimensionSection = entitySections.find(target->handle);
            if (dimensionSection == entitySections.end())
                return reject("dimension target has no owning output section");
            source.dimensionSection = dimensionSection->second;
            std::size_t groupSnapshotBytes = 0u;
            if (!estimateAssociativeTypedBytes(
                    source.constraintGroup, groupSnapshotBytes)
                || !addAssociativeSlotBytes(
                    source.constraintGroup.m_constraintNodes.size(),
                    sizeof(DRW_AssociativeConstraintNode),
                    groupSnapshotBytes))
                return reject("constraint-group snapshot exceeds its byte bound");
            for (const DRW_AssociativeConstraintNode& node :
                 source.constraintGroup.m_constraintNodes) {
                if (!addAssociativeRetainedBytes(
                        node.m_className.size() + 1u,
                        groupSnapshotBytes)
                    || !addAssociativeSlotBytes(
                        node.m_connections.size(), sizeof(std::int32_t),
                        groupSnapshotBytes)
                    || !addAssociativeSlotBytes(
                        node.m_rigidSetGeometryIds.size(),
                        sizeof(std::int32_t), groupSnapshotBytes))
                    return reject("constraint-node snapshot exceeds its byte bound");
            }
            std::size_t addition = groupSnapshotBytes;
            if (!addAssociativeRetainedBytes(
                    source.dependency.m_dependencyName.size()
                        + source.body.name.size()
                        + source.constraintGroupRecordName.size(), addition)
                || !addAssociativeSlotBytes(
                    source.constraintGroupActions.size(),
                    sizeof(std::uint32_t), addition)
                || !addAssociativeSlotBytes(
                    source.dependency.m_prefixStatuses.size()
                        + source.body.m_prefixStatuses.size()
                        + source.constraintGroupPrefixStatuses.size(),
                    sizeof(DRW_AssociativePrefixStatus), addition)
                || addition > kMaxAssociativeDxfRetainedBytes
                    - std::min(retainedBytes,
                               kMaxAssociativeDxfRetainedBytes))
                return reject("retained dependency/body/group snapshot exceeds its byte bound");
            retainedBytes += addition;
            if (!m_dwgAssociativeDimensionDependencies.emplace(
                    dependency.handle, std::move(source)).second)
                return reject("dependency identity is duplicated");
        }
        if (m_dwgAssociativeDimensionDependencies.size() != dependencyCount)
            return reject("complete associative selection did not close every dimension dependency/body pair");

        m_dwgAssociativeDimensionDependencySourceOwner = cData;
        m_dwgAssociativeDimensionDependencySourceGeneration =
            cData->importGeneration;
        m_dwgAssociativeDimensionDependencySourceBytes = retainedBytes;
        m_dwgAssociativeDimensionDependencyOutputVersion = version;
        m_dwgAssociativeDimensionDependencyOutputBinary = binary;
        const bool unchanged =
            hasUnchangedDwgAssociativeDimensionDependencies();
        return unchanged
            || reject("source changed while the output snapshot was prepared");
    } catch (...) {
        m_dwgAssociativeDimensionDependencies.clear();
        m_dwgAssociativeDimensionDependencyOutputProofs.clear();
        m_dwgAssociativeDimensionDependencySourceOwner = nullptr;
        m_dwgAssociativeDimensionDependencySourceBytes = 0u;
        return reject("allocation or source validation exception");
    }
}

bool dx_iface::hasUnchangedDwgAssociativeDimensionDependencies() const noexcept {
    if (m_dwgAssociativeDimensionDependencySourceOwner == nullptr)
        return m_dwgAssociativeDimensionDependencies.empty()
            && m_dwgAssociativeDimensionDependencyOutputProofs.empty()
            && m_dwgAssociativeDimensionDependencySourceBytes == 0u;
    if (cData == nullptr
        || cData != m_dwgAssociativeDimensionDependencySourceOwner
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || cData->importGeneration
            != m_dwgAssociativeDimensionDependencySourceGeneration
        || m_dwgAssociativeDimensionDependencyOutputVersion
            != DRW::AC1024
        || m_dwgAssociativeDimensionDependencySourceBytes
            > kMaxAssociativeDxfRetainedBytes
        || m_dwgAssociativeDimensionDependencies.empty()
        || cData->dwgAssociativeObjects.size() > 100000u
        || (m_selectedDwgAssociativeSource != cData
            && m_extensionAssociativeHandles.size()
                != cData->dwgAssociativeObjects.size()))
        return false;
    try {
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associativeByHandle;
        associativeByHandle.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects)
            if (!associativeByHandle.emplace(object.handle, &object).second)
                return false;
        const auto isDimensionBodyName = [](const std::string& name) {
            return asciiIdentifierEquals(name,
                       "ACDBASSOCDIMDEPENDENCYBODY")
                || asciiIdentifierEquals(name,
                       "ASSOCDIMDEPENDENCYBODY");
        };
        const bool selectedGraph = m_selectedDwgAssociativeSource == cData;
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionAssociativeHandles.size());
        for (const std::uint32_t handle : m_extensionAssociativeHandles)
            if (!selected.insert(handle).second
                || associativeByHandle.count(handle) != 1u)
                return false;
        std::size_t dimensionDependencyCount = 0u;
        std::size_t dimensionBodyCount = 0u;
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects) {
            if (isDimensionBodyName(object.m_recordName)
                && (!selectedGraph || selected.count(object.handle) != 0u))
                ++dimensionBodyCount;
            if (!asciiIdentifierEquals(object.m_recordName,
                                       "ACDBASSOCDEPENDENCY"))
                continue;
            if (selectedGraph && selected.count(object.handle) == 0u)
                continue;
            const auto body = associativeByHandle.find(
                object.m_dependencyBodyHandle);
            if (body != associativeByHandle.end()
                && isDimensionBodyName(body->second->m_recordName)) {
                ++dimensionDependencyCount;
                continue;
            }
            const auto dynamicBody = std::find_if(
                cData->dynamicBlockObjects.begin(),
                cData->dynamicBlockObjects.end(),
                [&object](const DRW_DynamicBlockObject& candidate) {
                    return candidate.handle == object.m_dependencyBodyHandle
                        && candidate.m_kind
                            == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                        && candidate.m_recordName
                            == "BLOCKPARAMDEPENDENCYBODY"
                        && candidate.m_bodyFullyDecoded
                        && candidate.parentHandle == object.handle;
                });
            if (dynamicBody == cData->dynamicBlockObjects.end())
                return false;
        }
        if (dimensionDependencyCount
                != m_dwgAssociativeDimensionDependencies.size()
            || dimensionBodyCount != dimensionDependencyCount)
            return false;
        std::unordered_map<std::uint32_t, const DRW_Entity*> entities;
        std::unordered_map<std::uint32_t, std::string> sections;
        const auto indexEntities = [&entities, &sections](
                const dx_ifaceBlock* block, const char* section) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->handle == 0u
                    || entity->handle == DRW::NoHandle)
                    continue;
                if (!entities.emplace(entity->handle, entity).second)
                    return false;
                sections.emplace(entity->handle, section);
            }
            return true;
        };
        if (!indexEntities(cData->mBlock, "ENTITIES"))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks)
            if (!indexEntities(block,
                    isFixedSpaceBlock(block) ? "ENTITIES" : "BLOCKS"))
                return false;
        for (const auto& entry : m_dwgAssociativeDimensionDependencies) {
            const DwgAssociativeDimensionDependencySource& source =
                entry.second;
            const auto dependency = associativeByHandle.find(entry.first);
            const auto body = associativeByHandle.find(
                source.body.handle);
            const auto group = associativeByHandle.find(
                source.constraintGroupHandle);
            if (dependency == associativeByHandle.end()
                || body == associativeByHandle.end()
                || group == associativeByHandle.end()
                || selected.count(entry.first) != 1u
                || selected.count(source.body.handle) != 1u
                || selected.count(source.constraintGroupHandle) != 1u
                || !associativeDimensionDependencySourceModelEqual(
                    source.dependency, *dependency->second)
                || !associativeDimensionDependencyBodySourceModelEqual(
                    source.body, *body->second)
                || group->second->parentHandle
                    != source.constraintGroupOwnerHandle
                || source.constraintGroupRecordName
                    != group->second->m_recordName
                || source.constraintGroupClassVersion
                    != group->second->m_classVersion
                || source.constraintGroupVersion
                    != group->second->m_constraintGroupVersion
                || !associativeConstraintGroupSourceModelEqual(
                    source.constraintGroup, *group->second)
                || !group->second->m_constraintGroupBodyParsed
                || !group->second->m_constraintActionsParsed
                || group->second->m_constraintActions
                    != source.constraintGroupActions
                || !retainedAssociativePrefixStatusesEqual(
                    source.constraintGroupPrefixStatuses,
                    group->second->m_prefixStatuses))
                return false;
            const auto dimension = entities.find(source.dimensionHandle);
            const auto section = sections.find(source.dimensionHandle);
            if (dimension == entities.end() || section == sections.end()
                || section->second != source.dimensionSection
                || (dimension->second->eType != DRW::DIMLINEAR
                    && dimension->second->eType != DRW::DIMDIAMETRIC)
                || std::count(dimension->second->reactorHandles.begin(),
                    dimension->second->reactorHandles.end(), entry.first)
                    != 1)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgAssociativeDimensionDependencies(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "ACDBASSOCDEPENDENCY output proof rejected: "
                      << reason << '\n';
        return false;
    };
    if (m_dwgAssociativeDimensionDependencySourceOwner == nullptr)
        return m_dwgAssociativeDimensionDependencies.empty()
            && m_dwgAssociativeDimensionDependencyOutputProofs.empty();
    m_dwgAssociativeDimensionDependenciesInspected = false;
    m_dwgAssociativeDimensionDependencyOutputProofs.clear();
    if (dxfW == nullptr
        || view.version != m_dwgAssociativeDimensionDependencyOutputVersion
        || view.binary != m_dwgAssociativeDimensionDependencyOutputBinary
        || !hasUnchangedDwgAssociativeDimensionDependencies())
        return reject("source snapshot or staged output profile changed");

    try {
        struct Expected {
            const DwgAssociativeDimensionDependencySource* source{nullptr};
            bool body{false};
        };
        std::unordered_map<std::uint32_t, Expected> expected;
        expected.reserve(m_dwgAssociativeDimensionDependencies.size() * 2u);
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> expectedGroups;
        expectedGroups.reserve(m_dwgAssociativeDimensionDependencies.size());
        for (const auto& entry : m_dwgAssociativeDimensionDependencies) {
            const std::uint32_t dependency =
                dxfW->remapHandle(entry.second.dependency.handle);
            const std::uint32_t body =
                dxfW->remapHandle(entry.second.body.handle);
            const std::uint32_t group =
                dxfW->remapHandle(entry.second.constraintGroup.handle);
            if (dependency == 0u || dependency == DRW::NoHandle
                || body == 0u || body == DRW::NoHandle
                || group == 0u || group == DRW::NoHandle
                || !expected.emplace(dependency,
                    Expected{&entry.second, false}).second
                || !expected.emplace(body,
                    Expected{&entry.second, true}).second)
                return reject("staged dependency/body handles are missing or aliased");
            const auto insertedGroup = expectedGroups.emplace(
                group, &entry.second.constraintGroup);
            if (!insertedGroup.second
                && !associativeConstraintGroupSourceModelEqual(
                    *insertedGroup.first->second,
                    entry.second.constraintGroup))
                return reject("staged constraint-group source bindings disagree");
        }
        for (const auto& group : expectedGroups)
            if (expected.count(group.first) != 0u)
                return reject("constraint-group handle aliases a dependency or body");
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = source == 0u ? 0u : dxfW->remapHandle(source);
            return source == 0u
                || (emitted != 0u && emitted != DRW::NoHandle);
        };
        std::unordered_set<std::uint32_t> seenDependencies;
        std::unordered_set<std::uint32_t> seenBodies;
        std::unordered_set<std::uint32_t> seenGroups;
        seenDependencies.reserve(m_dwgAssociativeDimensionDependencies.size());
        seenBodies.reserve(m_dwgAssociativeDimensionDependencies.size());
        seenGroups.reserve(expectedGroups.size());
        std::unordered_map<std::uint32_t, std::string_view> recordNames;
        recordNames.reserve(expected.size() + expectedGroups.size());
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&expected, &expectedGroups, &recordNames, &namesMatch](
                    std::string_view name, std::uint32_t handle) {
                const bool isDependency = asciiIdentifierEquals(
                    name, "ACDBASSOCDEPENDENCY");
                const bool isBody = asciiIdentifierEquals(
                    name, "ASSOCDIMDEPENDENCYBODY");
                const bool isGroup = asciiIdentifierEquals(
                    name, "ACDBASSOC2DCONSTRAINTGROUP");
                const auto found = expected.find(handle);
                const bool expectedIdentity = found != expected.end();
                const bool expectedGroup =
                    expectedGroups.find(handle) != expectedGroups.end();
                if (expectedGroup) {
                    if (!isGroup)
                        namesMatch = false;
                    recordNames.emplace(handle, name);
                    return true;
                }
                if (expectedIdentity) {
                    const bool expectedBody = found->second.body;
                    if ((isBody != expectedBody)
                        || (!isBody && !isDependency))
                        namesMatch = false;
                    recordNames.emplace(handle, name);
                    return true;
                }
                return false;
            },
            [this, &expected, &recordNames, &seenDependencies,
             &seenBodies, &expectedGroups, &seenGroups, &mapHandle,
             &view, &debug](const auto& shape,
                                      std::string_view body) {
                const auto name = recordNames.find(shape.handle);
                if (name == recordNames.end()) {
                    if (debug)
                        std::cerr << "ACDBASSOCDEPENDENCY staged record has no source binding: handle="
                                  << shape.handle << '\n';
                    return false;
                }
                const auto expectedGroup = expectedGroups.find(shape.handle);
                if (expectedGroup != expectedGroups.end()
                    || asciiIdentifierEquals(name->second,
                        "ACDBASSOC2DCONSTRAINTGROUP")) {
                    if (expectedGroup == expectedGroups.end()
                        || !asciiIdentifierEquals(name->second,
                            "ACDBASSOC2DCONSTRAINTGROUP")
                        || !seenGroups.insert(
                            expectedGroup->second->handle).second)
                        return false;
                    const DRW_AssociativeObject& sourceGroup =
                        *expectedGroup->second;
                    dx_standard_output::Decoder decoder(view);
                    if (!decoder.good())
                        return false;
                    return decoder.decodeAssociativeRecord(
                        "ACDBASSOC2DCONSTRAINTGROUP", body,
                        [&sourceGroup, &mapHandle, &debug](
                                const DRW_AssociativeObject& actual) {
                            // The AC1024 DWG source field is zero; the DXF
                            // writer emits the fixed group-body version 2.
                            DRW_AssociativeObject expectedGroup = sourceGroup;
                            expectedGroup.m_constraintGroupVersion = 2;
                            std::vector<std::uint32_t> references;
                            dx_standard_output::NoLayerReferences noLayerRefs;
                            const bool common = dx_standard_output::commonEqual(
                                    expectedGroup, actual,
                                    dx_standard_output::Family::Other,
                                    mapHandle, references, noLayerRefs);
                            const bool typed =
                                associativeConstraintGroupTypedEqual(
                                    expectedGroup, actual, mapHandle, false);
                            if (debug && (!common || !typed)) {
                                std::cerr << "constraint-group output mismatch: common="
                                          << common << " typed=" << typed
                                          << " handle=" << actual.handle << '\n';
                                for (std::size_t index = 0u;
                                     index < std::min(
                                         expectedGroup.m_constraintNodes.size(),
                                         actual.m_constraintNodes.size());
                                     ++index) {
                                    int failure = 0;
                                    if (!associativeConstraintNodeModelEqual(
                                            expectedGroup.m_constraintNodes[index],
                                            actual.m_constraintNodes[index],
                                            mapHandle, &failure)) {
                                        std::cerr << "constraint node mismatch: index="
                                                  << index << " field=" << failure
                                                  << " class="
                                                  << expectedGroup.m_constraintNodes[index].m_className
                                                  << "/"
                                                  << actual.m_constraintNodes[index].m_className
                                                  << '\n';
                                        break;
                                    }
                                }
                            }
                            return common && typed;
                        }, debug);
                }
                const auto expectedRecord = expected.find(shape.handle);
                if (expectedRecord == expected.end()
                    || expectedRecord->second.source == nullptr)
                    return false;
                const DwgAssociativeDimensionDependencySource& source =
                    *expectedRecord->second.source;
                dx_standard_output::Decoder decoder(view);
                if (!decoder.good())
                    return false;
                if (expectedRecord->second.body) {
                    if (!asciiIdentifierEquals(name->second,
                            "ASSOCDIMDEPENDENCYBODY")
                        || !seenBodies.insert(
                            source.body.handle).second)
                        return false;
                    DRW_AssociativeObject commonSource = source.body;
                    commonSource.name.clear();
                    const bool decoded = decoder.decodeAssociativeRecord(
                        "ASSOCDIMDEPENDENCYBODY", body,
                        [&commonSource, &source, &mapHandle](
                                const DRW_AssociativeObject& actual) {
                            std::vector<std::uint32_t> references;
                            dx_standard_output::NoLayerReferences noLayerRefs;
                            return dx_standard_output::commonEqual(
                                    commonSource, actual,
                                    dx_standard_output::Family::Other,
                                    mapHandle, references, noLayerRefs)
                                && actual.m_recordName
                                    == "ASSOCDIMDEPENDENCYBODY"
                                && actual.name == source.body.name
                                && actual.m_dimensionDependencyBodyParsed
                                && actual.m_dependencyBodyVersion
                                    == source.body.m_dependencyBodyVersion
                                && actual.m_dimBaseVersion
                                    == source.body.m_dimBaseVersion
                                && actual.m_classVersion
                                    == source.body.m_classVersion;
                        }, debug);
                    if (!decoded && debug)
                        std::cerr << "ASSOCDIMDEPENDENCYBODY staged decode mismatch: handle="
                                  << shape.handle << " typed="
                                  << source.body.m_dimensionDependencyBodyParsed
                                  << " versions="
                                  << source.body.m_dependencyBodyVersion << "/"
                                  << source.body.m_dimBaseVersion << "/"
                                  << source.body.m_classVersion << '\n';
                    return decoded;
                }
                if (!asciiIdentifierEquals(name->second,
                        "ACDBASSOCDEPENDENCY")
                    || !seenDependencies.insert(
                        source.dependency.handle).second)
                    return false;
                const bool decoded = decoder.decodeAssociativeRecord(
                    "ACDBASSOCDEPENDENCY", body,
                    [this, &source, &mapHandle, &debug](
                            const DRW_AssociativeObject& actual) {
                        std::vector<std::uint32_t> references;
                        dx_standard_output::NoLayerReferences noLayerRefs;
                        const bool common = dx_standard_output::commonEqual(
                            source.dependency, actual,
                            dx_standard_output::Family::Other,
                            mapHandle, references, noLayerRefs);
                        std::uint32_t target = 0u;
                        std::uint32_t readDependency = 0u;
                        std::uint32_t node = 0u;
                        std::uint32_t bodyHandle = 0u;
                        target = dxfW->remapEntityHandle(
                            source.dependency.m_dependencyHandle);
                        if (target == 0u || target == DRW::NoHandle
                            || !mapHandle(
                                source.dependency.m_readDependencyHandle,
                                readDependency)
                            || !mapHandle(
                                source.dependency.m_dependencyNodeHandle,
                                node)
                            || !mapHandle(
                                source.dependency.m_dependencyBodyHandle,
                                bodyHandle))
                            return false;
                        const bool fields = actual.m_recordName
                                == "ACDBASSOCDEPENDENCY"
                            && actual.m_dependencyFieldsParsed
                            && actual.m_dependencyWireComplete
                            && actual.m_classVersion
                                == source.dependency.m_classVersion
                            && actual.m_status == source.dependency.m_status
                            && actual.m_dependencyIsRead
                                == source.dependency.m_dependencyIsRead
                            && actual.m_dependencyIsWrite
                                == source.dependency.m_dependencyIsWrite
                            && actual.m_dependencyIsAttachedToObject
                                == source.dependency.m_dependencyIsAttachedToObject
                            && actual.m_dependencyIsDelegatingToOwningAction
                                == source.dependency.m_dependencyIsDelegatingToOwningAction
                            && actual.m_dependencyOrder
                                == source.dependency.m_dependencyOrder
                            && actual.m_dependencyNamePresent
                                == source.dependency.m_dependencyNamePresent
                            && actual.m_dependencyName
                                == source.dependency.m_dependencyName
                            && actual.m_dependencyHandle == target
                            && actual.m_readDependencyHandle
                                == readDependency
                            && actual.m_dependencyNodeHandle == node
                            && actual.m_writeDependencyHandle == node
                            && actual.m_dependencyBodyHandle == bodyHandle
                            && actual.m_dependencyBodyId
                                == source.dependency.m_dependencyBodyId;
                        if (debug && (!common || !fields))
                            std::cerr << "ACDBASSOCDEPENDENCY typed fields: common="
                                      << common << " fields=" << fields
                                      << " identity=" << actual.handle << "/"
                                      << actual.parentHandle << " owner="
                                      << source.dependency.parentHandle
                                      << " parsed="
                                      << actual.m_dependencyFieldsParsed << "/"
                                      << actual.m_dependencyWireComplete
                                      << " target=" << actual.m_dependencyHandle
                                      << "/" << target << " body="
                                      << actual.m_dependencyBodyHandle << "/"
                                      << bodyHandle << " id="
                                      << actual.m_dependencyBodyId << "/"
                                      << source.dependency.m_dependencyBodyId
                                      << " flags=" << actual.m_dependencyIsRead
                                      << actual.m_dependencyIsWrite
                                      << actual.m_dependencyIsAttachedToObject
                                      << actual.m_dependencyIsDelegatingToOwningAction
                                      << "/"
                                      << source.dependency.m_dependencyIsRead
                                      << source.dependency.m_dependencyIsWrite
                                      << source.dependency.m_dependencyIsAttachedToObject
                                      << source.dependency.m_dependencyIsDelegatingToOwningAction
                                      << '\n';
                        return common
                            && fields;
                    }, debug);
                if (!decoded && debug)
                    std::cerr << "ACDBASSOCDEPENDENCY staged decode mismatch: handle="
                              << shape.handle << " source="
                              << source.dependency.handle << " class="
                              << source.dependency.m_classVersion << "/"
                              << source.dependency.m_dependencyFieldsParsed << "/"
                              << source.dependency.m_dependencyWireComplete << " target="
                              << source.dependency.m_dependencyHandle << " body="
                              << source.dependency.m_dependencyBodyHandle << '\n';
                if (!decoded)
                    return false;
                std::uint32_t emittedGroup = 0u;
                const std::uint32_t emittedDimension =
                    dxfW->remapEntityHandle(source.dimensionHandle);
                if (!mapHandle(source.constraintGroupHandle,
                               emittedGroup)
                    || emittedDimension == 0u
                    || emittedDimension == DRW::NoHandle)
                    return false;
                m_dwgAssociativeDimensionDependencyOutputProofs.push_back({
                    source.dependency.handle, shape.handle,
                    source.body.handle,
                    dxfW->remapHandle(source.body.handle),
                    source.constraintGroupHandle, emittedGroup,
                    source.dimensionHandle, emittedDimension});
                return true;
            });
        if (!inspected || !namesMatch
            || seenDependencies.size()
                != m_dwgAssociativeDimensionDependencies.size()
            || seenBodies.size()
                != m_dwgAssociativeDimensionDependencies.size()
            || seenGroups.size() != expectedGroups.size()
            || m_dwgAssociativeDimensionDependencyOutputProofs.size()
                != m_dwgAssociativeDimensionDependencies.size()) {
            if (debug)
                std::cerr << "ACDBASSOCDEPENDENCY output proof diagnostics: scan="
                          << inspected << " names-match=" << namesMatch
                          << " dependencies=" << seenDependencies.size()
                          << "/" << m_dwgAssociativeDimensionDependencies.size()
                          << " bodies=" << seenBodies.size() << "/"
                          << m_dwgAssociativeDimensionDependencies.size()
                          << " groups=" << seenGroups.size() << "/"
                          << expectedGroups.size()
                          << " pairs="
                          << m_dwgAssociativeDimensionDependencyOutputProofs.size()
                          << '\n';
            return reject("staged OBJECTS output does not contain exact dependency/body/group bindings");
        }
        m_dwgAssociativeDimensionDependenciesInspected = true;
        if (debug)
            std::cerr << "ACDBASSOCDEPENDENCY physical output proof: source-pairs="
                      << m_dwgAssociativeDimensionDependencies.size()
                      << " staged-dependencies=" << seenDependencies.size()
                      << " staged-bodies=" << seenBodies.size()
                      << " format=" << (view.binary ? "binary" : "ascii")
                      << " version=" << static_cast<int>(view.version)
                      << '\n';
        return true;
    } catch (...) {
        m_dwgAssociativeDimensionDependencyOutputProofs.clear();
        return reject("allocation or decoder exception");
    }
}

bool dx_iface::finalizeDwgAssociativeDimensionDependencies() const noexcept {
    if (m_dwgAssociativeDimensionDependencySourceOwner == nullptr)
        return m_dwgAssociativeDimensionDependencies.empty()
            && m_dwgAssociativeDimensionDependencyOutputProofs.empty();
    if (dxfW == nullptr
        || !m_dwgAssociativeDimensionDependenciesInspected
        || !hasUnchangedDwgAssociativeDimensionDependencies()
        || m_dwgAssociativeDimensionDependencyOutputProofs.size()
            != m_dwgAssociativeDimensionDependencies.size())
        return false;
    for (const DwgAssociativeDimensionDependencyOutputProof& proof :
         m_dwgAssociativeDimensionDependencyOutputProofs) {
        const auto source = m_dwgAssociativeDimensionDependencies.find(
            proof.sourceDependency);
        if (source == m_dwgAssociativeDimensionDependencies.end()
            || proof.sourceBody != source->second.body.handle
            || proof.sourceGroup != source->second.constraintGroupHandle
            || proof.sourceDimension != source->second.dimensionHandle
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceDependency, proof.emittedDependency,
                "ACDBASSOCDEPENDENCY", "OBJECTS", proof.emittedGroup)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceBody, proof.emittedBody,
                "ASSOCDIMDEPENDENCYBODY", "OBJECTS",
                proof.emittedDependency)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceGroup, proof.emittedGroup,
                "ACDBASSOC2DCONSTRAINTGROUP", "OBJECTS")
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                proof.sourceDimension, proof.emittedDimension,
                "DIMENSION", source->second.dimensionSection)
            || !dxfW->dxfWriteRecordHasOwner(
                proof.emittedDependency, proof.emittedGroup)
            || !dxfW->dxfWriteRecordHasOwner(
                proof.emittedBody, proof.emittedDependency)
            || dxfW->dxfWriteRecordHandleCount(proof.emittedDependency)
                != 1u
            || dxfW->dxfWriteRecordHandleCount(proof.emittedBody) != 1u
            || dxfW->dxfWriteRecordHandleCount(proof.emittedGroup) != 1u
            || dxfW->dxfWriteRecordHandleCount(proof.emittedDimension)
                != 1u)
            return false;
        const DRW_AssociativeObject& dependency =
            source->second.dependency;
        const std::uint32_t target =
            dxfW->remapEntityHandle(dependency.m_dependencyHandle);
        const std::uint32_t body =
            dxfW->remapHandle(dependency.m_dependencyBodyHandle);
        if (target != proof.emittedDimension
            || body != proof.emittedBody
            || (dependency.m_readDependencyHandle != 0u
                && dxfW->dxfWriteRecordHandleCount(
                    dxfW->remapHandle(
                        dependency.m_readDependencyHandle)) != 1u)
            || (dependency.m_dependencyNodeHandle != 0u
                && dxfW->dxfWriteRecordHandleCount(
                    dxfW->remapHandle(
                        dependency.m_dependencyNodeHandle)) != 1u))
            return false;
    }
    return true;
}

bool dx_iface::inspectAc1024AerialDwgByBlockMaterial(const dxfRW::DxfObjectsWriteView& view) noexcept {
    const auto selectedHandle = m_extensionMaterialHandles.size() == 1u
        ? m_extensionMaterialHandles.front() : 0x97u;
    const bool globalEed = selectedHandle == 0x98u;
    const auto extensionHandle = globalEed ? 0x290u
        : selectedHandle == 0x96u ? 0x297u : 0x295u;
    const auto recordHandle = globalEed ? 0x291u
        : selectedHandle == 0x96u ? 0x298u : 0x296u;
    if (!cData || view.version != DRW::AC1024
        || (globalEed
            ? !hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
            : !requiresAc1024AerialDwgByBlockMaterialProof(
                *cData, selectedHandle)))
        return true;
    if (!dxfW || m_dwgAerialByBlockMaterialInspected)
        return false;
    try {
        const auto* source = uniqueDwgSourceRecord(cData->dictionaries, 0x72u);
        const auto* record = uniqueDwgSourceRecord(cData->xRecords, recordHandle);
        const bool projected = m_extensionMaterialHandles.size() == 1u;
        const auto* context = dxfW->getWritingContext();
        DRW_Class row;
        const auto* materialSource = globalEed
            ? uniqueDwgSourceRecord(cData->materials, selectedHandle)
            : nullptr;
        const bool classQualified = globalEed
            ? materialSource != nullptr
                && boundAc1024DwgClassObject(
                    *cData, selectedHandle,
                    m_dwgAerialGlobalMaterialEed.frame, &row) != nullptr
            : hasQualifiedAc1024AerialDwgByBlockMaterial(
                *cData, &row, selectedHandle);
        if (!source || !record || !context || !classQualified
            || (!projected && m_extensionMaterialHandles.size() != source->m_entries.size())
            || std::count(m_extensionMaterialHandles.begin(), m_extensionMaterialHandles.end(), selectedHandle) != 1)
            return false;
        row.instanceCount = static_cast<int>(m_extensionMaterialHandles.size());
        if (!dxfW->dxfWriteClassMatches(row))
            return false;
        const auto map = [this, context](std::uint32_t input, std::uint32_t& output) {
            output = dxfW->remapHandle(input);
            return context->ambiguousSourceHandles.count(input) == 0u
                && (input == 0u || (output != 0u && output != DRW::NoHandle));
        };
        std::uint32_t nod = 0u, root = 0u, material = 0u, extension = 0u, xrecord = 0u;
        if (!map(0xCu, nod) || !map(0x72u, root) || !map(selectedHandle, material)
            || !map(extensionHandle, extension) || !map(recordHandle, xrecord)
            || !dxfW->dxfWriteRecordHasIdentity(nod, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(root, nod)
            || !dxfW->dxfWriteRecordHasIdentity(material, "MATERIAL", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(material, root)
            || !dxfW->dxfWriteRecordHasIdentity(extension, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(extension, material)
            || !dxfW->dxfWriteRecordHasOwner(xrecord, extension))
            return false;

        bool nodSeen = false, rootSeen = false, recordSeen = false, namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                if (handle != nod && handle != root && handle != xrecord)
                    return false;
                namesMatch = namesMatch && name == (handle == xrecord ? "XRECORD" : "DICTIONARY");
                return true;
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (shape.handle == xrecord) {
                    if (recordSeen || shape.kind != dx_standard_output::Family::Xrecord)
                        return false;
                    recordSeen = true;
                    return decoder.decodeRecord<DRW_XRecord>(body, [&](const DRW_XRecord& actual) {
                        return actual.handle == xrecord && actual.parentHandle == extension
                            && actual.xDictHandle == 0u && actual.m_cloning == record->m_cloning
                            && actual.reactorHandles.size() == 1u && actual.reactorHandles.front() == extension
                            && actual.appData.size() == 1u
                            && dx_standard_output::reservedGroupExact(actual.appData.front(), actual, true)
                            && actual.extData.empty() && actual.m_handleValues.empty()
                            && actual.hasExactDxfCoordinateTuples()
                            && standardDwgValuesEqual(record->m_dataEntries, actual.m_dataEntries, DRW::AC1024)
                            && standardDwgValuesEqual(record->m_values, actual.m_values, DRW::AC1024);
                    });
                }
                if (shape.kind != dx_standard_output::Family::Dictionary)
                    return false;
                return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                    using Role = DRW_Dictionary::Entry::DxfHandleCode;
                    if (!actual.hasCompleteDxfEntries() || actual.hardOwner != 0 || actual.handle != shape.handle)
                        return false;
                    if (shape.handle == nod) {
                        if (nodSeen || actual.parentHandle != 0u)
                            return false;
                        nodSeen = true;
                        std::size_t matches = 0u;
                        for (const auto& entry : actual.m_entries) {
                            if (entry.m_handle != root && !asciiIdentifierEquals(entry.m_name, "ACAD_MATERIAL"))
                                continue;
                            if (entry.m_name != "ACAD_MATERIAL" || entry.m_handle != root
                                || entry.m_dxfHandleCode != Role::SoftOwner)
                                return false;
                            ++matches;
                        }
                        return matches == 1u;
                    }
                    std::vector<std::uint32_t> references;
                    if (rootSeen || actual.cloning != source->cloning
                        || actual.m_entries.size() != (projected ? 1u : source->m_entries.size())
                        || !generatedDictionaryCommonEqual(*source, actual, map, references, view.binary))
                        return false;
                    rootSeen = true;
                    auto emitted = actual.m_entries.cbegin();
                    for (const auto& entry : source->m_entries) {
                        if (projected && entry.m_handle != selectedHandle)
                            continue;
                        std::uint32_t target = 0u;
                        if (emitted == actual.m_entries.cend() || !map(entry.m_handle, target)
                            || emitted->m_name != entry.m_name || emitted->m_handle != target
                            || emitted->m_dxfHandleCode != Role::SoftOwner)
                            return false;
                        ++emitted;
                    }
                    return emitted == actual.m_entries.cend();
                });
            });
        m_dwgAerialByBlockMaterialInspected = inspected && namesMatch && nodSeen && rootSeen && recordSeen;
        return m_dwgAerialByBlockMaterialInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAc1024AerialDwgByBlockMaterial() const noexcept {
    const auto selectedHandle = m_extensionMaterialHandles.size() == 1u
        ? m_extensionMaterialHandles.front() : 0x97u;
    const bool globalEed = selectedHandle == 0x98u;
    const auto extensionHandle = globalEed ? 0x290u
        : selectedHandle == 0x96u ? 0x297u : 0x295u;
    const auto recordHandle = globalEed ? 0x291u
        : selectedHandle == 0x96u ? 0x298u : 0x296u;
    if (!cData || !dxfW || dxfW->getVersion() != DRW::AC1024 || m_extensionMaterialHandles.empty()
        || (globalEed
            ? !hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
            : !requiresAc1024AerialDwgByBlockMaterialProof(
                *cData, selectedHandle)))
        return true;
    const bool classQualified = globalEed
        ? m_dwgAerialGlobalMaterialEed.material.has_value()
            && boundAc1024DwgClassObject(
                *cData, selectedHandle,
                m_dwgAerialGlobalMaterialEed.frame, nullptr) != nullptr
        : hasQualifiedAc1024AerialDwgByBlockMaterial(
            *cData, nullptr, selectedHandle);
    if (!m_dwgAerialByBlockMaterialInspected || !classQualified)
        return false;
    try {
        const auto nod = dxfW->remapHandle(0xCu);
        const auto root = dxfW->remapHandle(0x72u);
        const auto material = dxfW->remapHandle(selectedHandle);
        const auto extension = dxfW->remapHandle(extensionHandle);
        const auto record = dxfW->remapHandle(recordHandle);
        return dxfW->dxfWriteSourceObjectHasIdentity(0x72u, root, "DICTIONARY", "OBJECTS", nod)
            && dxfW->dxfWriteSourceObjectHasIdentity(selectedHandle, material, "MATERIAL", "OBJECTS", root)
            && dxfW->dxfWriteSourceObjectHasIdentity(extensionHandle, extension, "DICTIONARY", "OBJECTS", material)
            && dxfW->dxfWriteSourceObjectHasIdentity(recordHandle, record, "XRECORD", "OBJECTS", extension);
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1024MechanicalMaterial(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (!cData || !dxfW || view.version != DRW::AC1024
        || m_dwgAerialByBlockMaterialInspected
        || !hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)
        || m_extensionMaterialHandles.size() != 3u) return false;
    try {
        const auto* context = dxfW->getWritingContext();
        if (!context) return false;
        for (const auto handle : {0x96u, 0x97u, 0x98u})
            if (std::count(m_extensionMaterialHandles.begin(), m_extensionMaterialHandles.end(), handle) != 1)
                return false;
        DRW_Class row;
        if (!boundAc1024DwgClassObject(*cData, 0x98u, m_dwgAerialGlobalMaterialEed.frame, &row)) return false;
        row.instanceCount = 3;
        if (!dxfW->dxfWriteClassMatches(row)) return false;
        const auto map = [this, context](std::uint32_t source, std::uint32_t& emitted) {
            emitted = dxfW->remapHandle(source);
            return source != 0u && emitted != 0u && emitted != DRW::NoHandle
                && context->ambiguousSourceHandles.count(source) == 0u;
        };
        std::uint32_t nod = 0u, root = 0u, global = 0u, extension = 0u;
        if (!map(0xcu, nod) || !map(0x72u, root) || !map(0x98u, global) || !map(0x110u, extension)
            || !dxfW->dxfWriteRecordHasIdentity(nod, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(root, nod)
            || !dxfW->dxfWriteRecordHasOwner(global, root)
            || !dxfW->dxfWriteRecordHasOwner(extension, global)) return false;
        for (const auto source : {0x96u, 0x97u, 0x98u}) {
            std::uint32_t emitted = 0u;
            if (!map(source, emitted) || !dxfW->dxfWriteRecordHasIdentity(emitted, "MATERIAL", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, root)) return false;
        }
        std::array<std::uint32_t, 4> records{};
        for (std::size_t i = 0u; i < records.size(); ++i) {
            if (!map(dx_ac1024_mechanical_tile_wire::handles[i], records[i])
                || !dxfW->dxfWriteRecordHasIdentity(records[i], "XRECORD", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(records[i], extension)) return false;
        }
        bool nodSeen = false;
        std::array<bool, 4> recordSeen{};
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view, std::uint32_t handle) {
                return handle == nod || std::find(records.begin(), records.end(), handle) != records.end();
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (shape.handle == nod) {
                    if (nodSeen || shape.kind != dx_standard_output::Family::Dictionary) return false;
                    nodSeen = true;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        using Role = DRW_Dictionary::Entry::DxfHandleCode;
                        if (!actual.hasCompleteDxfEntries() || actual.parentHandle != 0u) return false;
                        return std::count_if(actual.m_entries.begin(), actual.m_entries.end(), [&](const auto& entry) {
                            return entry.m_name == "ACAD_MATERIAL" && entry.m_handle == root
                                && entry.m_dxfHandleCode == Role::SoftOwner;
                        }) == 1 && std::count_if(actual.m_entries.begin(), actual.m_entries.end(), [&](const auto& entry) {
                            return entry.m_handle == root || asciiIdentifierEquals(entry.m_name, "ACAD_MATERIAL");
                        }) == 1;
                    });
                }
                const auto at = std::find(records.begin(), records.end(), shape.handle);
                if (at == records.end() || shape.kind != dx_standard_output::Family::Xrecord) return false;
                const auto index = static_cast<std::size_t>(at - records.begin());
                if (recordSeen[index]) return false;
                recordSeen[index] = true;
                const auto* source = uniqueDwgSourceRecord(cData->xRecords,
                    dx_ac1024_mechanical_tile_wire::handles[index]);
                return source && decoder.decodeRecord<DRW_XRecord>(body, [&](const DRW_XRecord& actual) {
                    return actual.handle == records[index] && actual.parentHandle == extension
                        && actual.xDictHandle == 0u && actual.m_cloning == source->m_cloning
                        && actual.reactorHandles == std::vector<std::uint32_t>{extension}
                        && actual.appData.size() == 1u
                        && dx_standard_output::reservedGroupExact(actual.appData.front(), actual, true)
                        && actual.extData.empty() && actual.m_handleValues.empty()
                        && actual.hasExactDxfCoordinateTuples()
                        && standardDwgValuesEqual(source->m_dataEntries, actual.m_dataEntries, DRW::AC1024)
                        && standardDwgValuesEqual(source->m_values, actual.m_values, DRW::AC1024);
                });
            });
        m_dwgAerialByBlockMaterialInspected = inspected && nodSeen
            && std::all_of(recordSeen.begin(), recordSeen.end(), [](bool seen) { return seen; });
        return m_dwgAerialByBlockMaterialInspected;
    } catch (...) { return false; }
}

bool dx_iface::inspectDxfMaterialOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if ((!m_dxfMaterialWriteRequired || m_dxfMaterialWriteSources.empty())
        && m_extensionMaterialHandles.empty())
        return true;
    const char* diagnosticPhase = "MATERIAL source snapshot admission";
    const char* activeFamily = "none";
    std::uint32_t activeHandle = 0u;
    bool inspectionComplete = false;
    struct InspectionTrace {
        const char*& phase;
        const char*& family;
        std::uint32_t& handle;
        bool& complete;
        ~InspectionTrace() {
            if (complete)
                return;
            DRW_DBG("DXF MATERIAL output inspection failed: ");
            DRW_DBG(phase); DRW_DBG(" family="); DRW_DBG(family);
            DRW_DBG(" handle="); DRW_DBG(handle); DRW_DBG("\n");
        }
    } trace{diagnosticPhase, activeFamily, activeHandle,
            inspectionComplete};
    if (m_dxfMaterialWriteInspected
        || !hasUnchangedDxfMaterialSources()
        || !hasUnchangedExtensionMaterialSources())
        return false;
    if (requiresAc1024AerialGlobalMaterialEedOutput()
        && (!(hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
              || hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true))
            || std::count(m_extensionMaterialHandles.begin(),
                          m_extensionMaterialHandles.end(), 0x98u) != 1))
        return false;
    m_dxfMaterialWriteInspected = true;
    try {
        diagnosticPhase = "build expected MATERIAL/DICTIONARY identities";
        std::map<std::uint32_t, const DRW_RawDxfObject*> expected;
        for (const auto& frozen : m_dxfMaterialWriteSources)
            if (!expected.emplace(dxfW->remapHandle(frozen.raw.handle), &frozen.output).second) return false;
        std::map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        for (const auto& source : m_dxfMaterialWriteDictionaries)
            if (expected.count(dxfW->remapHandle(source.handle)) != 0u
                || !dictionaries.emplace(dxfW->remapHandle(source.handle), &source).second) return false;
        std::map<std::uint32_t, const DRW_Material*> typedExpected;
        for (std::size_t index = 0u;
             index < m_extensionMaterialSources.size(); ++index) {
            const DRW_Material& source = m_extensionMaterialSources[index];
            const std::uint32_t emitted = dxfW->remapHandle(source.handle);
            if (emitted == 0u || emitted == DRW::NoHandle
                || expected.count(emitted) != 0u
                || !typedExpected.emplace(emitted, &source).second)
                return false;
        }
        std::map<std::uint32_t, const DRW_Dictionary*> typedDictionaries;
        for (const DRW_Dictionary& source :
             m_extensionMaterialDictionaries) {
            const std::uint32_t emitted = dxfW->remapHandle(source.handle);
            if (emitted == 0u || emitted == DRW::NoHandle
                || expected.count(emitted) != 0u
                || typedExpected.count(emitted) != 0u
                || dictionaries.count(emitted) != 0u
                || !typedDictionaries.emplace(emitted, &source).second)
                return false;
        }
        const auto map = [this](std::uint32_t key, std::uint32_t& actual) {
            actual = dxfW->remapHandle(key); return key == 0u || (actual != 0u && actual != DRW::NoHandle);
        };
        const auto readHandle = [](const DRW_Variant& value,
                                   std::uint32_t& handle) {
            handle = 0u;
            if (value.type() == DRW_Variant::INTEGER) {
                if (value.i_val() < 0)
                    return false;
                handle = static_cast<std::uint32_t>(value.i_val());
                return true;
            }
            if (value.type() != DRW_Variant::STRING
                || value.content.s == nullptr
                || value.content.s->empty())
                return false;
            std::uint64_t parsedHandle = 0u;
            const std::string& text = *value.content.s;
            const auto parsed = std::from_chars(
                text.data(), text.data() + text.size(), parsedHandle, 16);
            if (parsed.ec != std::errc{}
                || parsed.ptr != text.data() + text.size()
                || parsedHandle > (std::numeric_limits<std::uint32_t>::max)())
                return false;
            handle = static_cast<std::uint32_t>(parsedHandle);
            return true;
        };
        const auto mappedAppDataEqual = [&](const DRW_Material& source,
                                             const DRW_Material& actual) {
            const auto appName = [](const std::list<DRW_Variant>& group) {
                if (group.empty() || group.front().code() != 102
                    || group.front().type() != DRW_Variant::STRING
                    || group.front().content.s == nullptr)
                    return std::string_view{};
                const std::string& marker = *group.front().content.s;
                if (marker.empty() || marker == "}")
                    return std::string_view{};
                return marker.front() == '{'
                    ? std::string_view(marker).substr(1u)
                    : std::string_view(marker);
            };
            const auto hasSourceApp = [&source, &appName](
                    std::string_view name) {
                return std::any_of(source.appData.begin(), source.appData.end(),
                    [&appName, name](const auto& group) {
                        return appName(group) == name;
                    });
            };
            const bool sourceHasReactors = hasSourceApp("ACAD_REACTORS");
            const bool sourceHasXDictionary = hasSourceApp("ACAD_XDICTIONARY");
            std::vector<const std::list<DRW_Variant>*> comparableGroups;
            comparableGroups.reserve(actual.appData.size());
            std::size_t generatedReactorGroups = 0u;
            std::size_t generatedXDictionaryGroups = 0u;
            for (const auto& group : actual.appData) {
                const std::string_view name = appName(group);
                if (name == "ACAD_REACTORS" && !sourceHasReactors) {
                    ++generatedReactorGroups;
                    continue;
                }
                if (name == "ACAD_XDICTIONARY" && !sourceHasXDictionary) {
                    ++generatedXDictionaryGroups;
                    continue;
                }
                comparableGroups.push_back(&group);
            }
            if (generatedReactorGroups
                    != (!sourceHasReactors && !source.reactorHandles.empty()
                            ? 1u : 0u)
                || generatedXDictionaryGroups
                    != (!sourceHasXDictionary && source.xDictHandle != 0u
                            ? 1u : 0u)
                || source.appData.size() != comparableGroups.size())
                return false;
            auto sourceGroup = source.appData.begin();
            auto actualGroup = comparableGroups.begin();
            for (; sourceGroup != source.appData.end();
                 ++sourceGroup, ++actualGroup) {
                if (sourceGroup->size() != (*actualGroup)->size())
                    return false;
                std::string_view application;
                std::size_t depth = 0u;
                auto sourceValue = sourceGroup->begin();
                auto actualValue = (*actualGroup)->begin();
                for (; sourceValue != sourceGroup->end();
                     ++sourceValue, ++actualValue) {
                    if (sourceValue->code() != actualValue->code())
                        return false;
                    if (sourceValue->code() == 102) {
                        if (sourceValue->type() != DRW_Variant::STRING
                            || actualValue->type() != DRW_Variant::STRING
                            || sourceValue->content.s == nullptr
                            || actualValue->content.s == nullptr
                            || *sourceValue->content.s
                                != *actualValue->content.s)
                            return false;
                        const std::string& marker = *sourceValue->content.s;
                        if (!marker.empty() && marker != "}") {
                            application = marker.front() == '{'
                                ? std::string_view(marker).substr(1u)
                                : std::string_view(marker);
                            if (++depth
                                > DRW::kMaxDxfApplicationGroupNesting)
                                return false;
                        } else if (marker == "}" && depth != 0u) {
                            --depth;
                            if (depth == 0u)
                                application = {};
                        } else {
                            return false;
                        }
                        continue;
                    }
                    const bool applicationHandle = depth == 1u
                        && ((application == "ACAD_REACTORS"
                             && sourceValue->code() == 330)
                            || (application == "ACAD_XDICTIONARY"
                                && sourceValue->code() == 360));
                    if (applicationHandle) {
                        std::uint32_t sourceHandle = 0u;
                        std::uint32_t actualHandle = 0u;
                        std::uint32_t expectedHandle = 0u;
                        if (!readHandle(*sourceValue, sourceHandle)
                            || !readHandle(*actualValue, actualHandle)
                            || !map(sourceHandle, expectedHandle)
                            || expectedHandle != actualHandle)
                            return false;
                    } else if (sourceValue->code() == 1003
                               && sourceValue->isLayerRef()) {
                        if (sourceValue->type() != DRW_Variant::STRING
                            || actualValue->type() != DRW_Variant::STRING
                            || sourceValue->content.s == nullptr
                            || actualValue->content.s == nullptr
                            || *sourceValue->content.s
                                != *actualValue->content.s
                            || sourceValue->rawDwgLayerReference() == 0u)
                            return false;
                    } else if (!retainedVariantEqual(*sourceValue,
                                                    *actualValue)) {
                        return false;
                    }
                }
                if (depth != 0u)
                    return false;
            }
            return true;
        };
        const auto mappedExtDataEqual = [&](const DRW_Material& source,
                                             const DRW_Material& actual) {
            if (source.extData.size() != actual.extData.size())
                return false;
            for (std::size_t index = 0u; index < source.extData.size();
                 ++index) {
                const auto& sourceValue = source.extData[index];
                const auto& actualValue = actual.extData[index];
                if ((sourceValue == nullptr) != (actualValue == nullptr))
                    return false;
                if (sourceValue == nullptr)
                    continue;
                if (sourceValue->code() == 1005) {
                    std::uint32_t sourceHandle = 0u;
                    std::uint32_t actualHandle = 0u;
                    std::uint32_t expectedHandle = 0u;
                    if (!readHandle(*sourceValue, sourceHandle)
                        || !readHandle(*actualValue, actualHandle)
                        || !map(sourceHandle, expectedHandle)
                        || expectedHandle != actualHandle)
                        return false;
                } else if (!retainedVariantEqual(*sourceValue,
                                                 *actualValue)) {
                    return false;
                }
            }
            return true;
        };
        const auto mappedCommonEqual = [&](const DRW_Material& source,
                                            const DRW_Material& actual) {
            std::uint32_t expectedHandle = 0u;
            if (actual.tType != source.tType
                || actual.handle != dxfW->remapHandle(source.handle)
                || actual.name != source.name || actual.flags != source.flags) {
                diagnosticPhase = "typed MATERIAL identity/name/flags";
                return false;
            }
            if (!map(source.parentHandle, expectedHandle)
                || actual.parentHandle != expectedHandle) {
                diagnosticPhase = "typed MATERIAL owner mapping";
                return false;
            }
            if (!map(source.xDictHandle, expectedHandle)
                || actual.xDictHandle != expectedHandle) {
                diagnosticPhase = "typed MATERIAL extension-dictionary mapping";
                return false;
            }
            if (actual.reactorHandles.size() != source.reactorHandles.size()) {
                diagnosticPhase = "typed MATERIAL reactor count";
                return false;
            }
            // xDictFlag is a DWG common-header framing bit: in this reader,
            // 1 means the xdictionary handle slot is omitted and 0 means a
            // handle follows. DXF carries the link through ACAD_XDICTIONARY,
            // not that original bit. The mapped xDictHandle and app-data
            // comparisons above/below prove the portable relationship.
            if (source.hasDataStorageBinaryData()
                != actual.hasDataStorageBinaryData()) {
                diagnosticPhase = "typed MATERIAL data-storage presence";
                return false;
            }
            if (!source.pendingAppIdResolutions.empty()
                || !source.pendingLayerRefResolutions.empty()) {
                diagnosticPhase = "typed MATERIAL pending EED resolution";
                return false;
            }
            if (source.reactorCount() < 0
                || static_cast<std::size_t>(source.reactorCount())
                    != source.reactorHandles.size()) {
                diagnosticPhase = "typed MATERIAL retained reactor count";
                return false;
            }
            for (std::size_t index = 0u;
                 index < source.reactorHandles.size(); ++index) {
                if (!map(source.reactorHandles[index], expectedHandle)
                    || actual.reactorHandles[index] != expectedHandle) {
                    diagnosticPhase = "typed MATERIAL reactor mapping";
                    return false;
                }
            }
            const bool appDataEqual = mappedAppDataEqual(source, actual);
            if (!appDataEqual) {
                diagnosticPhase = "typed MATERIAL application-data mapping";
                return false;
            }
            const bool extDataEqual = mappedExtDataEqual(source, actual);
            if (!extDataEqual) {
                diagnosticPhase = "typed MATERIAL extended-data mapping";
                return false;
            }
            return true;
        };
        std::unordered_set<std::uint32_t> seen;
        diagnosticPhase = "inspect completed OBJECTS records";
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view, std::uint32_t handle) {
                return expected.count(handle) != 0u
                    || dictionaries.count(handle) != 0u
                    || typedExpected.count(handle) != 0u
                    || typedDictionaries.count(handle) != 0u;
            },
            [&](const auto& shape, std::string_view body) {
                activeHandle = shape.handle;
                activeFamily = "MATERIAL output record";
                if (!seen.insert(shape.handle).second) return false;
                const auto dictionary = dictionaries.find(shape.handle);
                if (dictionary != dictionaries.end()) {
                    activeFamily = "raw-source MATERIAL dictionary";
                    const auto& source = *dictionary->second;
                    dx_standard_output::Decoder decoder(view);
                    return shape.kind == dx_standard_output::Family::Dictionary
                        && decoder.decodeRecord<DRW_Dictionary>(body, [&](const auto& actual) {
                            std::vector<std::uint32_t> references;
                            if (!actual.hasCompleteDxfEntries() || source.hardOwner != actual.hardOwner
                                || source.cloning != actual.cloning || source.m_entries.size() != actual.m_entries.size()
                                || !generatedDictionaryCommonEqual(source, actual, map, references, view.binary)) return false;
                            for (std::size_t i = 0u; i != source.m_entries.size(); ++i) {
                                const auto& a = source.m_entries[i]; const auto& b = actual.m_entries[i];
                                const auto role = a.m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                                    ? (source.hardOwner ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                                                       : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner) : a.m_dxfHandleCode;
                                if (a.m_name != b.m_name || b.m_handle != dxfW->remapHandle(a.m_handle)
                                    || role != b.m_dxfHandleCode) return false;
                            }
                            return true;
                        });
                }
                const auto typedDictionary =
                    typedDictionaries.find(shape.handle);
                if (typedDictionary != typedDictionaries.end()) {
                    activeFamily = "typed DWG MATERIAL dictionary";
                    const auto& source = *typedDictionary->second;
                    dx_standard_output::Decoder decoder(view);
                    return shape.kind
                            == dx_standard_output::Family::Dictionary
                        && decoder.decodeRecord<DRW_Dictionary>(
                            body, [&](const DRW_Dictionary& actual) {
                                std::vector<std::uint32_t> references;
                                if (!actual.hasCompleteDxfEntries()
                                    || source.hardOwner != actual.hardOwner
                                    || source.cloning != actual.cloning
                                    || source.m_entries.size()
                                        != actual.m_entries.size()
                                    || !generatedDictionaryCommonEqual(
                                        source, actual, map, references,
                                        view.binary))
                                    return false;
                                for (std::size_t index = 0u;
                                     index < source.m_entries.size();
                                     ++index) {
                                    const auto& expectedEntry =
                                        source.m_entries[index];
                                    const auto& actualEntry =
                                        actual.m_entries[index];
                                    const auto role =
                                        expectedEntry.m_dxfHandleCode
                                            == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                                        ? (source.hardOwner
                                            ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                                            : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                                        : expectedEntry.m_dxfHandleCode;
                                    if (expectedEntry.m_name
                                            != actualEntry.m_name
                                        || actualEntry.m_handle
                                            != dxfW->remapHandle(
                                                expectedEntry.m_handle)
                                        || role
                                            != actualEntry.m_dxfHandleCode)
                                        return false;
                                }
                                return true;
                            });
                }
                const auto typed = typedExpected.find(shape.handle);
                if (typed != typedExpected.end()) {
                    activeFamily = "typed DWG MATERIAL";
                    dx_standard_output::Decoder decoder(view, true);
                    if (shape.kind != dx_standard_output::Family::Other) {
                        diagnosticPhase = "typed DWG MATERIAL record classification";
                        return false;
                    }
                    bool callbackCalled = false;
                    bool bodyMatches = false;
                    bool commonMatches = false;
                    const char* phaseBeforeDecode = diagnosticPhase;
                    const bool decoded = decoder.decodeRecord<DRW_Material>(
                        body, [&](const DRW_Material& actual) {
                            callbackCalled = true;
                            bodyMatches = dxfMaterial::sameBodyState(
                                *typed->second, actual);
                            if (!bodyMatches)
                                return false;
                            commonMatches = mappedCommonEqual(
                                *typed->second, actual);
                            return commonMatches;
                        });
                    if (!decoded && diagnosticPhase == phaseBeforeDecode) {
                        diagnosticPhase = !callbackCalled
                            ? "typed DWG MATERIAL DXF decode"
                            : !bodyMatches
                                ? "typed DWG MATERIAL body projection"
                                : !commonMatches
                                    ? "typed DWG MATERIAL common references"
                                    : "typed DWG MATERIAL output decode";
                    }
                    return decoded;
                }
                activeFamily = "raw MATERIAL scalar replay";
                const auto& source = *expected.at(shape.handle);
                const bool equal = dx_standard_output::rawScalarTransportEqual(
                    source.groups, body, view, map, true);
                if (!equal)
                    diagnosticPhase = "raw MATERIAL scalar output";
                return equal;
            });
        if (!inspected)
            return false;
        diagnosticPhase = "MATERIAL selected-record count";
        const std::size_t expectedCount = expected.size()
            + dictionaries.size() + typedExpected.size()
            + typedDictionaries.size();
        if (seen.size() != expectedCount)
            return false;
        diagnosticPhase = "aerial selected MATERIAL source and FBXASSET output";
        const bool mechanical = requiresAc1024AerialGlobalMaterialEedOutput()
            && hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true);
        if (mechanical ? !inspectAc1024MechanicalMaterial(view)
                       : !inspectAc1024AerialDwgByBlockMaterial(view))
            return false;
        if (requiresAc1024AerialGlobalMaterialEedOutput()) {
            const auto emitted = dxfW->remapHandle(0x98u);
            if (std::count(m_extensionMaterialHandles.begin(),
                           m_extensionMaterialHandles.end(), 0x98u) != 1
                || !(hasQualifiedAc1024AerialGlobalMaterialEed(*cData) || mechanical)
                || !m_dwgAerialByBlockMaterialInspected
                || typedExpected.count(emitted) != 1u
                || seen.count(emitted) != 1u)
                return false;
            m_dwgAerialGlobalMaterialEedObjectsInspected = true;
        }
        inspectionComplete = true;
        return true;
    } catch (...) { return false; }
}

namespace {
constexpr std::array<std::pair<const char*, std::uint32_t>, 2> ac1024EmptyNodChildren{{
    {"ACAD_COLOR", 0x73u},
    {"ACAD_PLOTSETTINGS", 0x19u}
}};

bool hasAc1024EmptyNodPair(const DRW_Dictionary& root) {
    return root.m_entries.size() == 16u
        && std::all_of(ac1024EmptyNodChildren.begin(), ac1024EmptyNodChildren.end(),
            [&root](const auto& child) {
                return std::any_of(root.m_entries.begin(), root.m_entries.end(),
                    [&child](const auto& entry) {
                        return entry.m_name == child.first && entry.m_handle == child.second;
                    });
            });
}
}

bool dx_iface::hasUnchangedAc1024EmptyNodChildren(bool final) const {
    const auto& data = *cData;
    const auto& nod = data.namedObjectDictionary;
    const auto generation = data.importGeneration;
    const auto rootFrame = data.m_standardDwgObjectFrames.find({generation, nod.handle});
    const auto* original = rootFrame == data.m_standardDwgObjectFrames.end()
        ? nullptr : dynamic_cast<const DRW_Dictionary*>(rootFrame->second.typedBaseline.get());
    if (!hasCurrentDwgLayerControlSourceProof(data)
        || !original || !hasAc1024EmptyNodPair(*original)
        || !standardDwgModelsEqual(*original, nod,
                                   DRW::AC1024, dwgObjType::DICTIONARY))
        return false;
    for (const auto& child : ac1024EmptyNodChildren) {
        const auto handle = child.second;
        if (!data.hasCompleteDwgDictionaryEntry(nod.handle, child.first, handle)
            || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                [&child](const auto& entry) {
                    return entry.m_handle == child.second
                        || asciiIdentifierEquals(entry.m_name, child.first);
                }) != 1)
            return false;
        dx_dwgDictionaryCloningSource cloning;
        if (!data.getDwgDictionaryCloningSource(handle, cloning)
            || !cloning.currentValueMatchesBaseline || cloning.sourceValue != 1)
            return false;
        const auto key = dx_data::StandardDwgFrameKey{generation, handle};
        const auto& frame = data.m_standardDwgObjectFrames.at(key);
        const auto& publication = frame.publication;
        const auto ordinal = data.m_standardDwgObjectOrdinals.find(
            {generation, publication.m_sourceMapOrdinal});
        const auto location = data.m_standardDwgObjectLocations.find(
            {generation, {publication.m_sourceOffsetSpace, publication.m_sourceOffset}});
        const auto current = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [handle](const DRW_Dictionary& dictionary) { return dictionary.handle == handle; });
        if (!frame.dictionaryMembership.m_entries.empty()
            || !frame.hasNoObservedTextDecodeIssues()
            || data.m_opaqueDwgSourceFrameIdentities.count(key) != 1u
            || ordinal == data.m_standardDwgObjectOrdinals.end() || ordinal->second != handle
            || location == data.m_standardDwgObjectLocations.end() || location->second != handle
            || current == data.dictionaries.end()
            || !standardDwgModelsEqual(*frame.typedBaseline, *current,
                                       DRW::AC1024, dwgObjType::DICTIONARY)
            || !dx_layerstates_dwg_wire::observeAc1024EmptyNodDictionary(
                frame.raw, *current, nod.handle))
            return false;
        if (!final) continue;
        const auto proof = m_standardDwgOutputProofs.find(handle);
        if (!m_standardDwgOutputFinalized || proof == m_standardDwgOutputProofs.end()
            || proof->second.generation != generation
            || proof->second.objectType != dwgObjType::DICTIONARY
            || proof->second.owner != 0xCu || proof->second.identityOnlyDictionary
            || !dxfW->dxfWriteSourceObjectHasIdentity(handle, proof->second.emitted,
                                                "DICTIONARY", "OBJECTS", 0xCu))
            return false;
    }
    return true;
}

bool dx_iface::hasUnchangedGeneratedRootSources(bool final) const {
    if (!cData || !dxfW) return false;
    if (m_ac1024EmptyNodChildrenSelected && !hasUnchangedAc1024EmptyNodChildren(final))
        return false;
    if (!validateNamedObjectRootForExport(*cData, "ACAD_GROUP")) return false;
    const auto header = cData->headerC.dwgNamedObjectDictionaryReference();
    if (header && (!DRW_Header::isUsableDwgNamedObjectDictionaryReference(*header)
        || (header->ref64 && (!cData->hasNamedObjectDictionary || header->ref64 != cData->namedObjectDictionary.handle)))) return false;
    for (const auto& proof : m_generatedRootOutputProofs) {
        const auto* frozen = dxfW->dxfWriteGeneratedRootSource(proof.groups);
        const DRW_Dictionary* current = nullptr;
        if (!proof.groups) {
            if (cData->hasNamedObjectDictionary) current = &cData->namedObjectDictionary;
        } else {
            for (const auto& dictionary : cData->dictionaries) if (dictionary.handle == proof.source) {
                if (current) return false;
                current = &dictionary;
            }
        }
        if (!frozen || !current || !current->hasCompleteDxfEntries()
            || !standardDwgModelsEqual(*frozen, *current, cData->sourceVersion, dwgObjType::DICTIONARY)) return false;
        if (!final) continue;
        if (!dxfW->dxfWriteSourceObjectHasIdentity(proof.source, proof.emitted, "DICTIONARY", "OBJECTS", proof.owner)) return false;
        if (proof.extension && (!dxfW->dxfWriteRecordHasIdentity(proof.extension, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(proof.extension, proof.emitted))) return false;
        for (const auto reference : proof.references) if (dxfW->dxfWriteRecordHandleCount(reference) != 1u) return false;
    }
    return true;
}
