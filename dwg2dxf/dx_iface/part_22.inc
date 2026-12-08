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
bool dx_iface::finalizeDwgBlockRepresentationDataOutput() const noexcept {
    const auto reject = [this](const char* reason) {
        if (m_extensionBlockRepresentationDataOutputDebug)
            std::cerr << "BLOCKREPRESENTATIONDATA final binding rejected: "
                      << reason << '\n';
        return false;
    };
    if (m_extensionBlockRepresentationDataHandles.empty())
        return m_extensionBlockRepresentationDataSources.empty();
    if (!m_extensionBlockRepresentationDataOutputInspected || dxfW == nullptr
        || cData == nullptr
        || (cData->sourceFormat != dx_source_format::DWG
            && cData->sourceFormat != dx_source_format::DXF)
        || cData->sourceVersion != DRW::AC1024
        || m_extensionBlockRepresentationDataHandles.size()
            != m_extensionBlockRepresentationDataSources.size())
        return reject("missing staged proof or invalid input state");
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return reject("source-object output registry is unavailable");
    const auto outputHandle = [context](std::uint32_t source,
                                        std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u || source == DRW::NoHandle
            || context->ambiguousSourceHandles.count(source) != 0u
            || context->writtenSourceEntityHandles.count(source) != 0u
            || context->sourceHandleToWrittenTableMap.count(source) != 0u
            || context->sourceHandleToMintedMap.count(source) != 0u)
            return false;
        const auto found = context->sourceHandleToWrittenObjectMap.find(source);
        if (found == context->sourceHandleToWrittenObjectMap.end()
            || found->second == 0u || found->second == DRW::NoHandle)
            return false;
        emitted = found->second;
        return true;
    };
    for (std::size_t index = 0u;
         index < m_extensionBlockRepresentationDataSources.size(); ++index) {
        const DRW_BlockRepresentationData& source =
            m_extensionBlockRepresentationDataSources[index];
        if (source.handle != m_extensionBlockRepresentationDataHandles[index])
            return reject("source handle differs from selected handle");
        const DRW_BlockRepresentationData* current = nullptr;
        for (const DRW_BlockRepresentationData& candidate :
             cData->blockRepresentationData) {
            if (candidate.handle != source.handle)
                continue;
            if (current != nullptr)
                return reject("duplicate typed source handle");
            current = &candidate;
        }
        if (current == nullptr
            || !standardDwgCommonEqual(source, *current, DRW::AC1024)
            || source.m_flag != current->m_flag
            || source.m_blockHandle != current->m_blockHandle
            || !current->bodyFullyDecoded()
            || current->parentHandle <= 0
            || static_cast<std::uint64_t>(current->parentHandle)
                > std::numeric_limits<std::uint32_t>::max())
            return reject("typed source changed after staged inspection");

        std::uint32_t emitted = 0u;
        std::uint32_t emittedOwner = 0u;
        if (!outputHandle(source.handle, emitted)
            || !outputHandle(static_cast<std::uint32_t>(current->parentHandle),
                             emittedOwner))
            return reject("source object or owner mapping is absent or ambiguous");
        const bool objectIdentity = dxfW->dxfWriteSourceObjectHasIdentity(
            source.handle, emitted, "ACDB_BLOCKREPRESENTATION_DATA",
            "OBJECTS", emittedOwner);
        const bool ownerIdentity = dxfW->dxfWriteSourceObjectHasIdentity(
            static_cast<std::uint32_t>(current->parentHandle), emittedOwner,
            "DICTIONARY", "OBJECTS");
        if (!objectIdentity || !ownerIdentity) {
            if (m_extensionBlockRepresentationDataOutputDebug)
                std::cerr << "BLOCKREPRESENTATIONDATA final identity detail: source="
                          << source.handle << " emitted=" << emitted
                          << " owner-source=" << current->parentHandle
                          << " owner=" << emittedOwner
                          << " object=" << objectIdentity
                          << " owner-object=" << ownerIdentity
                          << " record-count="
                          << dxfW->dxfWriteRecordHandleCount(emitted)
                          << " owner-match="
                          << dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner)
                          << '\n';
            return reject("source-object identity or owner role is not finalizable");
        }

        const DRW_Block_Record* blockSource = nullptr;
        for (const DRW_Block_Record& candidate : cData->blockRecords) {
            if (candidate.handle != current->m_blockHandle)
                continue;
            if (blockSource != nullptr)
                return reject("source block target is ambiguous");
            blockSource = &candidate;
        }
        if (blockSource == nullptr || blockSource->name.empty())
            return reject("source block target is missing");
        const std::uint32_t emittedBlock =
            dxfW->getBlockRecordHandleToWrite(blockSource->name);
        if (emittedBlock == 0u || emittedBlock == DRW::NoHandle
            || dxfW->dxfWriteRecordHandleCount(emittedBlock) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedBlock, "BLOCK_RECORD", "TABLES")
            || !dxfW->dxfWriteRecordHasOwner(emittedBlock, 1u))
            return reject("emitted BLOCK_RECORD identity is missing");
    }
    return true;
}

bool dx_iface::inspectDwgDictionaryDefaultOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgDictionaryDefaultOutputInspected = false;
    if (m_dwgDictionaryDefaultOutputSources.empty())
        return true;
    const bool selectedAc1021LayoutProfile = cData != nullptr
        && cData->sourceVersion == DRW::AC1021
        && m_dwgLayoutOutputSourceVersion == DRW::AC1021
        && !m_dwgLayoutOutputSources.empty();
    const bool canonicalSource = m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1015
        || m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1024;
    const DRW::Version expectedTargetVersion =
        m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1015
            && view.version == DRW::AC1015
            ? DRW::AC1015
            : m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1018
            && view.version == DRW::AC1018
            ? DRW::AC1018
            : m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027
            ? DRW::AC1027
            : (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1021
                && (selectedAc1021LayoutProfile
                    || view.version == DRW::AC1021))
                ? DRW::AC1021 : DRW::AC1024;
    if (dxfW == nullptr || cData == nullptr
        || view.version != expectedTargetVersion
        || !hasUnchangedDwgDictionaryDefaultOutputSources())
        return false;
    try {
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u)
                return true;
            const DRW_WritingContext* context =
                dxfW->getWritingContext();
            if (source == DRW::NoHandle || context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapHandle(source);
            bool bound = emitted != source;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end())
                    continue;
                if (bound && emitted != found->second)
                    return false;
                emitted = found->second;
                bound = true;
            }
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        const auto& source =
            *m_dwgDictionaryDefaultOutputSources.begin();
        const DwgDictionaryDefaultOutputSource& proof = source.second;
        std::uint32_t emittedDictionary = 0u;
        std::uint32_t emittedPlaceholder = 0u;
        std::uint32_t emittedNod = 0u;
        if (!mapHandle(proof.dictionary.handle, emittedDictionary)
            || !mapHandle(proof.placeholder.handle, emittedPlaceholder)
            || !mapHandle(proof.namedObjectDictionary.handle, emittedNod)
            || emittedDictionary == emittedPlaceholder
            || emittedDictionary == emittedNod
            || emittedPlaceholder == emittedNod
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedDictionary, (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027 || canonicalSource)
                    ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(
                emittedDictionary, emittedNod)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedPlaceholder, "ACDBPLACEHOLDER", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(
                emittedPlaceholder, emittedDictionary)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS")
            || dxfW->dxfWriteRecordHandleCount(emittedDictionary) != 1u
            || dxfW->dxfWriteRecordHandleCount(emittedPlaceholder) != 1u
            || dxfW->dxfWriteRecordHandleCount(emittedNod) != 1u) {
            return false;
        }

        DRW_DictionaryWithDefault expected = proof.dictionary;
        if (!mapHandle(expected.handle, expected.handle)
            || !mapHandle(static_cast<std::uint32_t>(expected.parentHandle),
                          expected.parentHandle)
            || !mapHandle(expected.m_defaultEntryHandle,
                          expected.m_defaultEntryHandle)
            || expected.m_defaultEntryHandle != emittedPlaceholder)
            return false;
        if (expected.xDictHandle != 0u
            && !mapHandle(expected.xDictHandle, expected.xDictHandle))
            return false;
        for (std::uint32_t& reactor : expected.reactorHandles)
            if (!mapHandle(reactor, reactor))
                return false;
        for (DRW_Dictionary::Entry& entry : expected.m_entries) {
            if (!mapHandle(entry.m_handle, entry.m_handle))
                return false;
            entry.m_dxfHandleCode =
                DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
        }
        expected.setDwgCommonObjectState(0, 0u, false);
        expected.setDwgCommonLinkTailValidated(false);
        if (!expected.reactorHandles.empty()) {
            std::list<DRW_Variant> reactors;
            reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
            for (const std::uint32_t handle : expected.reactorHandles)
                reactors.emplace_back(330,
                    UTF8STRING(proxyHandleString(handle)));
            reactors.emplace_back(102, UTF8STRING("}"));
            expected.appData.push_front(std::move(reactors));
        }

        const auto parseHandle = [](std::string_view text,
                                    std::uint32_t& handle) {
            std::uint64_t parsed = 0u;
            const auto conversion = std::from_chars(
                text.data(), text.data() + text.size(), parsed, 16);
            if (text.empty() || conversion.ec != std::errc{}
                || conversion.ptr != text.data() + text.size()
                || parsed == 0u
                || parsed > std::numeric_limits<std::uint32_t>::max())
                return false;
            handle = static_cast<std::uint32_t>(parsed);
            return true;
        };
        dx_standard_output::Decoder decoder(view);
        std::size_t dictionarySeen = 0u;
        std::size_t placeholderSeen = 0u;
        std::size_t nodSeen = 0u;
        bool rootMatched = false;
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                if ((handle == emittedDictionary
                        && !asciiIdentifierEquals(
                            name, (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027 || canonicalSource)
                                ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT"))
                    || (handle == emittedPlaceholder
                        && !asciiIdentifierEquals(
                            name, "ACDBPLACEHOLDER"))
                    || (handle == emittedNod
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return handle == emittedDictionary
                    || handle == emittedPlaceholder
                    || handle == emittedNod;
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                if (shape.handle == emittedDictionary) {
                    if (++dictionarySeen != 1u
                        || shape.kind != dx_standard_output::Family::Other)
                        return false;
                    return decoder.decodeRecord<DRW_DictionaryWithDefault>(
                        body, [&](const DRW_DictionaryWithDefault& actual) {
                            if (!actual.hasCompleteDxfPayload()
                                || actual.handle != expected.handle
                                || actual.parentHandle
                                    != expected.parentHandle
                                || actual.m_defaultEntryHandle
                                    != expected.m_defaultEntryHandle
                                || actual.cloning != expected.cloning
                                || actual.hardOwner != expected.hardOwner
                                || actual.m_entries.size()
                                    != expected.m_entries.size()
                                || !standardDwgCommonEqual(
                                    expected, actual, DRW::AC1024))
                                return false;
                            for (std::size_t index = 0u;
                                 index < expected.m_entries.size(); ++index) {
                                const DRW_Dictionary::Entry& left =
                                    expected.m_entries[index];
                                const DRW_Dictionary::Entry& right =
                                    actual.m_entries[index];
                                if (left.m_name != right.m_name
                                    || left.m_handle != right.m_handle
                                    || left.m_dxfHandleCode
                                        != right.m_dxfHandleCode)
                                    return false;
                            }
                            return true;
                        });
                }
                if (shape.handle == emittedNod) {
                    if (++nodSeen != 1u
                        || shape.kind
                            != dx_standard_output::Family::Dictionary)
                        return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body,
                        [&](const DRW_Dictionary& actual) {
                            std::size_t matches = 0u;
                            for (const DRW_Dictionary::Entry& entry :
                                 actual.m_entries) {
                                if (layoutSymbolKey(entry.m_name)
                                    != "ACAD_PLOTSTYLENAME")
                                    continue;
                                if (entry.m_handle != emittedDictionary)
                                    return false;
                                ++matches;
                            }
                            rootMatched = matches == 1u
                                && actual.handle == emittedNod
                                && actual.parentHandle == 0u;
                            return rootMatched;
                        });
                }
                if (shape.handle != emittedPlaceholder
                    || ++placeholderSeen != 1u
                    || shape.kind != dx_standard_output::Family::Other)
                    return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                if (proof.placeholder.reactorHandles.empty()) {
                    dx_standard_output::RecordCursor::Token self, owner;
                    std::uint32_t selfHandle = 0u, ownerHandle = 0u;
                    return cursor.next(self) && self.code == 5
                        && parseHandle(self.text, selfHandle)
                        && selfHandle == emittedPlaceholder
                        && cursor.next(owner) && owner.code == 330
                        && parseHandle(owner.text, ownerHandle)
                        && ownerHandle == emittedDictionary && cursor.done();
                }
                const std::array<int, 5> expectedCodes{{
                    5, 102, 330, 102, 330}};
                const std::array<std::string_view, 5> expectedMarkers{{
                    {}, "{ACAD_REACTORS", {}, "}", {}}};
                for (std::size_t index = 0u;
                     index < expectedCodes.size(); ++index) {
                    dx_standard_output::RecordCursor::Token token;
                    if (!cursor.next(token)
                        || token.code != expectedCodes[index])
                        return false;
                    if (token.code == 102) {
                        if (token.text != expectedMarkers[index])
                            return false;
                        continue;
                    }
                    std::uint32_t handle = 0u;
                    if (!parseHandle(token.text, handle)
                        || handle != (index == 0u
                            ? emittedPlaceholder : emittedDictionary))
                        return false;
                }
                return cursor.done();
            });
        if (!inspected || !namesMatch || !rootMatched
            || dictionarySeen != 1u || placeholderSeen != 1u
            || nodSeen != 1u) {
            return false;
        }
        m_dwgDictionaryDefaultOutputInspected = true;
        return true;
    } catch (...) {
        m_dwgDictionaryDefaultOutputInspected = false;
        return false;
    }
}

bool dx_iface::hasUnchangedDwgTableStyleOutputSources() const noexcept {
    if (m_dwgTableStyleOutputSources.empty())
        return m_dwgTableStyleOutputSourceOwner == nullptr
            && m_dwgTableStyleOutputSourceVersion == DRW::UNKNOWNV
            && m_dwgTableStyleDictionarySources.empty()
            && m_dwgTableStyleCellMapDictionarySources.empty()
            && m_dwgTableStyleCellMapSources.empty()
            && !m_dwgTableStyleRootSourceCaptured;
    if (cData == nullptr || cData != m_dwgTableStyleOutputSourceOwner
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != m_dwgTableStyleOutputSourceVersion
        || (m_dwgTableStyleOutputSourceVersion != DRW::AC1018
            && m_dwgTableStyleOutputSourceVersion != DRW::AC1021
            && m_dwgTableStyleOutputSourceVersion != DRW::AC1024)
        || cData->importGeneration
            != m_dwgTableStyleOutputSourceGeneration
        || !m_dwgTableStyleRootSourceCaptured
        || m_dwgTableStyleDictionarySources.size() != 1u
        || !cData->hasNamedObjectDictionary
        || !cData->namedObjectDictionary.hasCompleteDwgEntries()
        || !m_dwgTableStyleNamedObjectDictionarySource
                .hasCompleteDwgEntries()
        || !standardDwgModelsEqual(
            m_dwgTableStyleNamedObjectDictionarySource,
            cData->namedObjectDictionary,
            m_dwgTableStyleOutputSourceVersion,
            dwgObjType::DICTIONARY))
        return false;
    try {
        std::size_t currentStyles = 0u;
        if (requiresAc1024AerialDwgTableStyleProof(*cData)
            && (m_dwgTableStyleOutputSources.size() != 1u
                || m_dwgTableStyleOutputSources.count(0x87u) != 1u
                || !hasQualifiedAc1024AerialDwgTableStyle(*cData)))
            return false;
        for (const DRW_TableStyle& style : cData->tableStyles) {
            const auto source = m_dwgTableStyleOutputSources.find(
                style.handle);
            if (source == m_dwgTableStyleOutputSources.end())
                continue;
            if (!tableStyleSourceEqual(source->second, style,
                    m_dwgTableStyleOutputSourceVersion))
                return false;
            ++currentStyles;
        }
        if (currentStyles != m_dwgTableStyleOutputSources.size())
            return false;
        for (const auto& source : m_dwgTableStyleOutputSources) {
            const std::size_t matches = static_cast<std::size_t>(
                std::count_if(cData->tableStyles.begin(),
                    cData->tableStyles.end(), [&source](
                        const DRW_TableStyle& style) {
                        return style.handle == source.first;
                    }));
            if (matches != 1u)
                return false;
        }
        for (const auto& source : m_dwgTableStyleDictionarySources) {
            const DRW_Dictionary* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != source.first)
                    continue;
                current = &dictionary;
                ++matches;
            }
            if (matches != 1u || current == nullptr
                || !current->hasCompleteDwgEntries()
                || !standardDwgModelsEqual(
                    source.second, *current,
                    m_dwgTableStyleOutputSourceVersion,
                    dwgObjType::DICTIONARY))
                return false;
        }
        if (m_dwgTableStyleCellMapSources.empty()
            != m_dwgTableStyleCellMapDictionarySources.empty()
            || (!m_dwgTableStyleCellMapSources.empty()
                && m_dwgTableStyleOutputSourceVersion != DRW::AC1021))
            return false;
        for (const auto& source :
             m_dwgTableStyleCellMapDictionarySources) {
            const DRW_Dictionary* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != source.first)
                    continue;
                current = &dictionary;
                ++matches;
            }
            if (matches != 1u || current == nullptr
                || !current->hasCompleteDwgEntries()
                || !standardDwgModelsEqual(
                    source.second, *current,
                    m_dwgTableStyleOutputSourceVersion,
                    dwgObjType::DICTIONARY))
                return false;
        }
        for (const auto& source : m_dwgTableStyleCellMapSources) {
            const DRW_CellStyleMap* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_CellStyleMap& cellMap : cData->cellStyleMaps) {
                if (cellMap.handle != source.first)
                    continue;
                current = &cellMap;
                ++matches;
            }
            if (matches != 1u || current == nullptr
                || !retainedCellStyleMapsEqual(
                    source.second, *current))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

namespace {

bool modelDocViewStyleCommonPayloadEqual(
        const DRW_ModelDocViewStyle& lhs,
        const DRW_ModelDocViewStyle& rhs) noexcept {
    return lhs.m_modelDocClassVersion == rhs.m_modelDocClassVersion
        && lhs.m_description == rhs.m_description
        && lhs.m_modifiedForRecompute == rhs.m_modifiedForRecompute
        && lhs.m_displayName == rhs.m_displayName
        && lhs.m_viewStyleFlags == rhs.m_viewStyleFlags;
}

bool dwgCmcMetadataEqual(const DRW_DwgCmcColorMetadata& lhs,
                         const DRW_DwgCmcColorMetadata& rhs) noexcept {
    return lhs.present == rhs.present && lhs.method == rhs.method
        && lhs.flags == rhs.flags && lhs.rawIndex == rhs.rawIndex
        && lhs.rgb24 == rhs.rgb24 && lhs.hasRgb == rhs.hasRgb
        && lhs.colorName == rhs.colorName && lhs.bookName == rhs.bookName;
}

template<std::size_t N>
bool dwgCmcMetadataArrayEqual(
        const std::array<DRW_DwgCmcColorMetadata, N>& lhs,
        const std::array<DRW_DwgCmcColorMetadata, N>& rhs) noexcept {
    for (std::size_t index = 0u; index < N; ++index)
        if (!dwgCmcMetadataEqual(lhs[index], rhs[index]))
            return false;
    return true;
}

bool detailViewStylePayloadEqual(const DRW_DetailViewStyle& lhs,
                                 const DRW_DetailViewStyle& rhs) noexcept {
#define DX_DETAIL_EQUAL(field) (lhs.field == rhs.field)
    return modelDocViewStyleCommonPayloadEqual(lhs.m_modelDoc, rhs.m_modelDoc)
        && DX_DETAIL_EQUAL(m_classVersion) && DX_DETAIL_EQUAL(m_flags)
        && DX_DETAIL_EQUAL(m_identifierStyleHandle)
        && DX_DETAIL_EQUAL(m_identifierColor)
        && DX_DETAIL_EQUAL(m_identifierHeight)
        && DX_DETAIL_EQUAL(m_identifierExcludeCharacters)
        && DX_DETAIL_EQUAL(m_identifierOffset)
        && DX_DETAIL_EQUAL(m_identifierPlacement)
        && DX_DETAIL_EQUAL(m_arrowSymbolHandle)
        && DX_DETAIL_EQUAL(m_arrowSymbolColor)
        && DX_DETAIL_EQUAL(m_arrowSymbolSize)
        && DX_DETAIL_EQUAL(m_boundaryLineTypeHandle)
        && DX_DETAIL_EQUAL(m_boundaryLineWeight)
        && DX_DETAIL_EQUAL(m_boundaryLineColor)
        && DX_DETAIL_EQUAL(m_viewLabelTextStyleHandle)
        && DX_DETAIL_EQUAL(m_viewLabelTextColor)
        && DX_DETAIL_EQUAL(m_viewLabelTextHeight)
        && DX_DETAIL_EQUAL(m_viewLabelAttachment)
        && DX_DETAIL_EQUAL(m_viewLabelOffset)
        && DX_DETAIL_EQUAL(m_viewLabelAlignment)
        && DX_DETAIL_EQUAL(m_viewLabelPattern)
        && DX_DETAIL_EQUAL(m_connectionLineTypeHandle)
        && DX_DETAIL_EQUAL(m_connectionLineWeight)
        && DX_DETAIL_EQUAL(m_connectionLineColor)
        && DX_DETAIL_EQUAL(m_borderLineTypeHandle)
        && DX_DETAIL_EQUAL(m_borderLineWeight)
        && DX_DETAIL_EQUAL(m_borderLineColor)
        && DX_DETAIL_EQUAL(m_modelEdge)
        && dwgCmcMetadataArrayEqual(lhs.m_colorCmc, rhs.m_colorCmc);
#undef DX_DETAIL_EQUAL
}

bool sectionViewStylePayloadEqual(const DRW_SectionViewStyle& lhs,
                                  const DRW_SectionViewStyle& rhs) noexcept {
    bool equal = modelDocViewStyleCommonPayloadEqual(
        lhs.m_modelDoc, rhs.m_modelDoc);
#define DX_SECTION_EQUAL(field) \
    do { \
        if (lhs.field != rhs.field) { \
            DRW_DBG("ModelDocViewStyle section field mismatch: " #field "\n"); \
            equal = false; \
        } \
    } while (false)
    DX_SECTION_EQUAL(m_classVersion); DX_SECTION_EQUAL(m_flags);
    DX_SECTION_EQUAL(m_identifierStyleHandle);
    DX_SECTION_EQUAL(m_identifierColor); DX_SECTION_EQUAL(m_identifierHeight);
    DX_SECTION_EQUAL(m_arrowStartSymbolHandle);
    DX_SECTION_EQUAL(m_arrowEndSymbolHandle);
    DX_SECTION_EQUAL(m_arrowSymbolColor); DX_SECTION_EQUAL(m_arrowSymbolSize);
    DX_SECTION_EQUAL(m_identifierExcludeCharacters);
    DX_SECTION_EQUAL(m_identifierPosition); DX_SECTION_EQUAL(m_identifierOffset);
    DX_SECTION_EQUAL(m_arrowPosition); DX_SECTION_EQUAL(m_arrowSymbolExtensionLength);
    DX_SECTION_EQUAL(m_planeLineTypeHandle); DX_SECTION_EQUAL(m_planeLineWeight);
    DX_SECTION_EQUAL(m_planeLineColor); DX_SECTION_EQUAL(m_bendLineTypeHandle);
    DX_SECTION_EQUAL(m_bendLineWeight); DX_SECTION_EQUAL(m_bendLineColor);
    DX_SECTION_EQUAL(m_bendLineLength); DX_SECTION_EQUAL(m_endLineOvershoot);
    DX_SECTION_EQUAL(m_endLineLength); DX_SECTION_EQUAL(m_viewLabelTextStyleHandle);
    DX_SECTION_EQUAL(m_viewLabelTextColor); DX_SECTION_EQUAL(m_viewLabelTextHeight);
    DX_SECTION_EQUAL(m_viewLabelAttachment); DX_SECTION_EQUAL(m_viewLabelOffset);
    DX_SECTION_EQUAL(m_viewLabelAlignment); DX_SECTION_EQUAL(m_viewLabelPattern);
    DX_SECTION_EQUAL(m_hatchColor); DX_SECTION_EQUAL(m_hatchBackgroundColor);
    DX_SECTION_EQUAL(m_hatchPattern); DX_SECTION_EQUAL(m_hatchScale);
    DX_SECTION_EQUAL(m_hatchTransparency); DX_SECTION_EQUAL(m_unknownB1);
    DX_SECTION_EQUAL(m_unknownB2); DX_SECTION_EQUAL(m_hatchAngles);
#undef DX_SECTION_EQUAL
    if (!dwgCmcMetadataArrayEqual(lhs.m_colorCmc, rhs.m_colorCmc)) {
        DRW_DBG("ModelDocViewStyle section color metadata mismatch\n");
        equal = false;
    }
    if (!modelDocViewStyleCommonPayloadEqual(lhs.m_modelDoc, rhs.m_modelDoc)) {
        DRW_DBG("ModelDocViewStyle common payload mismatch\n");
        equal = false;
    }
    return equal;
}

} // namespace

bool dx_iface::hasUnchangedDwgModelDocViewStyleOutputSources() const noexcept {
    if (!m_dwgModelDocViewStyleRootCaptured)
        return m_dwgDetailViewStyleOutputSources.empty()
            && m_dwgSectionViewStyleOutputSources.empty()
            && m_dwgModelDocViewStyleDictionarySources.empty()
            && m_dwgModelDocViewStyleXRecordSources.empty()
            && m_dwgModelDocViewStyleOutputOwner == nullptr
            && m_dwgModelDocViewStyleOutputGeneration == 0u;
    if (cData == nullptr || cData != m_dwgModelDocViewStyleOutputOwner
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1021
        || cData->importGeneration != m_dwgModelDocViewStyleOutputGeneration
        || !cData->hasSingleSuccessfulModelDocViewStyleImport()
        || !cData->hasClosedModelDocViewStyleResourceReferences()
        || !cData->hasNamedObjectDictionary
        || !m_dwgModelDocViewStyleNamedObjectDictionarySource
                .hasCompleteDwgEntries()
        || !standardDwgModelsEqual(
            m_dwgModelDocViewStyleNamedObjectDictionarySource,
            cData->namedObjectDictionary, DRW::AC1021,
            dwgObjType::DICTIONARY)
        || m_dwgDetailViewStyleOutputSources.size() != 2u
        || m_dwgSectionViewStyleOutputSources.size() != 2u
        || m_dwgModelDocViewStyleDictionarySources.size() != 6u
        || m_dwgModelDocViewStyleXRecordSources.size() != 4u)
        return false;
    try {
        for (const auto& row : m_dwgDetailViewStyleOutputSources) {
            const DRW_DetailViewStyle* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_DetailViewStyle& value : cData->detailViewStyles)
                if (value.handle == row.first) {
                    current = &value;
                    ++matches;
                }
            if (matches != 1u || current == nullptr
                || !standardDwgCommonEqual(row.second, *current,
                                            DRW::AC1021)
                || !detailViewStylePayloadEqual(row.second, *current))
                return false;
        }
        for (const auto& row : m_dwgSectionViewStyleOutputSources) {
            const DRW_SectionViewStyle* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_SectionViewStyle& value : cData->sectionViewStyles)
                if (value.handle == row.first) {
                    current = &value;
                    ++matches;
                }
            if (matches != 1u || current == nullptr
                || !standardDwgCommonEqual(row.second, *current,
                                            DRW::AC1021)
                || !sectionViewStylePayloadEqual(row.second, *current))
                return false;
        }
        for (const auto& row : m_dwgModelDocViewStyleDictionarySources) {
            const DRW_Dictionary* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_Dictionary& value : cData->dictionaries)
                if (value.handle == row.first) {
                    current = &value;
                    ++matches;
                }
            if (matches != 1u || current == nullptr
                || !standardDwgModelsEqual(row.second, *current,
                    DRW::AC1021, dwgObjType::DICTIONARY))
                return false;
        }
        for (const auto& row : m_dwgModelDocViewStyleXRecordSources) {
            const DRW_XRecord* current = nullptr;
            std::size_t matches = 0u;
            for (const DRW_XRecord& value : cData->xRecords)
                if (value.handle == row.first) {
                    current = &value;
                    ++matches;
                }
            if (matches != 1u || current == nullptr
                || !standardDwgModelsEqual(row.second, *current,
                    DRW::AC1021, dwgObjType::XRECORD))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgModelDocViewStylesOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgModelDocViewStylesInspected = false;
    if (!m_dwgModelDocViewStyleRootCaptured)
        return hasUnchangedDwgModelDocViewStyleOutputSources();
    if (dxfW == nullptr || cData == nullptr
        || view.version != DRW::AC1021
        || !hasUnchangedDwgModelDocViewStyleOutputSources())
        return false;
    try {
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u)
                return true;
            const DRW_WritingContext* context = dxfW->getWritingContext();
            if (source == DRW::NoHandle || context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapHandle(source);
            bool bound = emitted != source;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end())
                    continue;
                if (bound && emitted != found->second)
                    return false;
                emitted = found->second;
                bound = true;
            }
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        std::map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::map<std::uint32_t, std::uint32_t> dictionaryOwners;
        std::map<std::uint32_t, const DRW_XRecord*> xrecords;
        std::map<std::uint32_t, std::uint32_t> xrecordOwners;
        std::map<std::uint32_t, const DRW_DetailViewStyle*> detailStyles;
        std::map<std::uint32_t, std::uint32_t> detailOwners;
        std::map<std::uint32_t, const DRW_SectionViewStyle*> sectionStyles;
        std::map<std::uint32_t, std::uint32_t> sectionOwners;
        std::uint32_t emittedNod = 0u;
        if (!mapHandle(cData->namedObjectDictionary.handle, emittedNod)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS"))
            return false;
        for (const auto& row : m_dwgModelDocViewStyleDictionarySources) {
            std::uint32_t emitted = 0u, owner = 0u;
            const bool mapped = mapHandle(row.first, emitted)
                && mapHandle(static_cast<std::uint32_t>(
                    row.second.parentHandle), owner);
            const bool hasIdentity = mapped
                && dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARY", "OBJECTS");
            const bool hasOwner = hasIdentity
                && dxfW->dxfWriteRecordHasOwner(emitted, owner);
            if (!mapped || !hasIdentity || !hasOwner
                || !dictionaries.emplace(emitted, &row.second).second
                || !dictionaryOwners.emplace(emitted, owner).second
                ) {
                DRW_DBG("ModelDocViewStyle staged dictionary identity/owner failure handle=");
                DRW_DBGH(row.first); DRW_DBG(" emitted=");
                DRW_DBGH(emitted); DRW_DBG(" owner="); DRW_DBGH(owner);
                DRW_DBG(" mapped/identity/owner="); DRW_DBG(mapped ? 1 : 0);
                DRW_DBG("/"); DRW_DBG(hasIdentity ? 1 : 0); DRW_DBG("/");
                DRW_DBG(hasOwner ? 1 : 0); DRW_DBG(" owner-record-count=");
                DRW_DBG(dxfW->dxfWriteRecordHandleCount(owner));
                DRW_DBG("\n");
                return false;
            }
        }
        for (const auto& row : m_dwgModelDocViewStyleXRecordSources) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (!mapHandle(row.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(
                    row.second.parentHandle), owner)
                || !xrecords.emplace(emitted, &row.second).second
                || !xrecordOwners.emplace(emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "XRECORD", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)) {
                DRW_DBG("ModelDocViewStyle staged XRECORD identity/owner failure handle=");
                DRW_DBGH(row.first); DRW_DBG(" emitted=");
                DRW_DBGH(emitted); DRW_DBG(" owner="); DRW_DBGH(owner);
                DRW_DBG("\n");
                return false;
            }
        }
        const auto checkResource = [this, &mapHandle](
                std::uint32_t source, const char* name) {
            std::uint32_t emitted = 0u;
            if (source == 0u)
                return true;
            if (!mapHandle(source, emitted)
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u)
                return false;
            if (std::string_view(name) == "STYLE")
                return dxfW->dxfWriteRecordHasIdentity(
                    emitted, "STYLE", "TABLES");
            return dxfW->dxfWriteRecordHasIdentity(
                emitted, "LTYPE", "TABLES");
        };
        const auto reactorsMatch = [&mapHandle](
                const std::vector<std::uint32_t>& source,
                const std::vector<std::uint32_t>& actual) {
            if (source.size() != actual.size())
                return false;
            for (std::size_t index = 0u; index < source.size(); ++index) {
                std::uint32_t mapped = 0u;
                if (!mapHandle(source[index], mapped)
                    || actual[index] != mapped)
                    return false;
            }
            return true;
        };
        for (const auto& row : m_dwgDetailViewStyleOutputSources) {
            std::uint32_t emitted = 0u, owner = 0u;
            const auto& source = row.second;
            if (!mapHandle(row.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(source.parentHandle),
                              owner)
                || dictionaries.count(owner) != 1u
                || !detailStyles.emplace(emitted, &source).second
                || !detailOwners.emplace(emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "ACDBDETAILVIEWSTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)
                || !checkResource(source.m_identifierStyleHandle, "STYLE")
                || !checkResource(source.m_viewLabelTextStyleHandle, "STYLE")
                || !checkResource(source.m_boundaryLineTypeHandle, "LTYPE")
                || !checkResource(source.m_connectionLineTypeHandle, "LTYPE")
                || !checkResource(source.m_borderLineTypeHandle, "LTYPE")) {
                DRW_DBG("ModelDocViewStyle staged DETAILVIEWSTYLE identity/dependency failure source=");
                DRW_DBGH(row.first); DRW_DBG(" emitted=");
                DRW_DBGH(emitted); DRW_DBG(" owner="); DRW_DBGH(owner);
                DRW_DBG("\n");
                return false;
            }
        }
        for (const auto& row : m_dwgSectionViewStyleOutputSources) {
            std::uint32_t emitted = 0u, owner = 0u;
            const auto& source = row.second;
            if (!mapHandle(row.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(source.parentHandle),
                              owner)
                || dictionaries.count(owner) != 1u
                || !sectionStyles.emplace(emitted, &source).second
                || !sectionOwners.emplace(emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "ACDBSECTIONVIEWSTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)
                || !checkResource(source.m_identifierStyleHandle, "STYLE")
                || !checkResource(source.m_viewLabelTextStyleHandle, "STYLE")
                || !checkResource(source.m_planeLineTypeHandle, "LTYPE")
                || !checkResource(source.m_bendLineTypeHandle, "LTYPE")) {
                DRW_DBG("ModelDocViewStyle staged SECTIONVIEWSTYLE identity/dependency failure source=");
                DRW_DBGH(row.first); DRW_DBG(" emitted=");
                DRW_DBGH(emitted); DRW_DBG(" owner="); DRW_DBGH(owner);
                DRW_DBG("\n");
                return false;
            }
        }
        std::unordered_set<std::uint32_t> seenDictionaries;
        std::unordered_set<std::uint32_t> seenXrecords;
        std::unordered_set<std::uint32_t> seenDetails;
        std::unordered_set<std::uint32_t> seenSections;
        bool namesMatch = true;
        bool rootEdgesMatch = false;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool nod = handle == emittedNod;
                const bool dictionary = dictionaries.count(handle) != 0u;
                const bool xrecord = xrecords.count(handle) != 0u;
                const bool detail = detailStyles.count(handle) != 0u;
                const bool section = sectionStyles.count(handle) != 0u;
                if ((nod || dictionary)
                    && !asciiIdentifierEquals(name, "DICTIONARY"))
                    namesMatch = false;
                if (xrecord && !asciiIdentifierEquals(name, "XRECORD"))
                    namesMatch = false;
                if (detail
                    && !asciiIdentifierEquals(name, "ACDBDETAILVIEWSTYLE"))
                    namesMatch = false;
                if (section
                    && !asciiIdentifierEquals(name, "ACDBSECTIONVIEWSTYLE"))
                    namesMatch = false;
                return nod || dictionary || xrecord || detail || section;
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (shape.handle == emittedNod) {
                    bool matched = false;
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::uint32_t detailDictionary = 0u;
                            std::uint32_t sectionDictionary = 0u;
                            if (!mapHandle(0x21Bu, detailDictionary)
                                || !mapHandle(0x219u, sectionDictionary))
                                return false;
                            const auto count = [&actual](
                                    const char* key, std::uint32_t target) {
                                return std::count_if(
                                    actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [key, target](
                                        const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name == key
                                            && entry.m_handle == target;
                                    });
                            };
                            matched = actual.handle == emittedNod
                                && count("ACAD_DETAILVIEWSTYLE",
                                         detailDictionary) == 1
                                && count("ACAD_SECTIONVIEWSTYLE",
                                         sectionDictionary) == 1;
                            return matched;
                        });
                    rootEdgesMatch = decoded && matched;
                    return rootEdgesMatch;
                }
                const auto dictionary = dictionaries.find(shape.handle);
                if (dictionary != dictionaries.end()) {
                    if (!seenDictionaries.insert(shape.handle).second)
                        return false;
                    const DRW_Dictionary& source = *dictionary->second;
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::uint32_t expectedOwner = 0u;
                            if (!mapHandle(static_cast<std::uint32_t>(
                                    source.parentHandle), expectedOwner)
                                || actual.handle != shape.handle
                                || actual.parentHandle != expectedOwner
                                || actual.hardOwner != source.hardOwner
                                || actual.cloning != source.cloning
                                || actual.m_entries.size()
                                    != source.m_entries.size())
                                return false;
                            for (std::size_t index = 0u;
                                 index < source.m_entries.size(); ++index) {
                                std::uint32_t target = 0u;
                                if (!mapHandle(
                                        source.m_entries[index].m_handle,
                                        target)
                                    || actual.m_entries[index].m_name
                                        != source.m_entries[index].m_name
                                    || actual.m_entries[index].m_handle
                                        != target)
                                    return false;
                                using Role =
                                    DRW_Dictionary::Entry::DxfHandleCode;
                                const Role expectedRole =
                                    source.m_entries[index].m_dxfHandleCode
                                        == Role::Unspecified
                                    ? (source.hardOwner ? Role::HardOwner
                                                        : Role::SoftOwner)
                                    : source.m_entries[index].m_dxfHandleCode;
                                if (actual.m_entries[index].m_dxfHandleCode
                                    != expectedRole)
                                    return false;
                            }
                            return true;
                        });
                    return decoded;
                }
                const auto xrecord = xrecords.find(shape.handle);
                if (xrecord != xrecords.end()) {
                    if (!seenXrecords.insert(shape.handle).second)
                        return false;
                    const DRW_XRecord& source = *xrecord->second;
                    return decoder.decodeRecord<DRW_XRecord>(body,
                        [&](const DRW_XRecord& actual) {
                            std::uint32_t expectedOwner = 0u;
                            if (!mapHandle(static_cast<std::uint32_t>(
                                    source.parentHandle), expectedOwner)
                                || actual.handle != shape.handle
                                || actual.parentHandle != expectedOwner
                                || actual.m_cloning != source.m_cloning
                                || actual.m_values.size()
                                    != source.m_values.size()
                                || actual.m_dataEntries.size()
                                    != source.m_dataEntries.size()
                                || actual.m_handleValues.size()
                                    != source.m_handleValues.size())
                                return false;
                            for (std::size_t index = 0u;
                                 index < source.m_values.size(); ++index)
                                if (!retainedVariantEqual(
                                        actual.m_values[index],
                                        source.m_values[index]))
                                    return false;
                            for (std::size_t index = 0u;
                                 index < source.m_dataEntries.size(); ++index)
                                if (!retainedVariantEqual(
                                        actual.m_dataEntries[index],
                                        source.m_dataEntries[index]))
                                    return false;
                            return actual.m_handleValues
                                == source.m_handleValues;
                        });
                }
                const auto detail = detailStyles.find(shape.handle);
                if (detail != detailStyles.end()) {
                    if (!seenDetails.insert(shape.handle).second)
                        return false;
                    const DRW_DetailViewStyle& source = *detail->second;
                    const bool decoded = decoder.decodeRecord<DRW_DetailViewStyle>(
                        body, [&](const DRW_DetailViewStyle& actual) {
                            DRW_DetailViewStyle expected = source;
                            std::uint32_t owner = 0u, xdict = 0u;
                            if (!mapHandle(detailOwners.at(shape.handle), owner)
                                || !mapHandle(source.xDictHandle, xdict)
                                || !mapHandle(expected.m_identifierStyleHandle,
                                              expected.m_identifierStyleHandle)
                                || !mapHandle(expected.m_viewLabelTextStyleHandle,
                                              expected.m_viewLabelTextStyleHandle)
                                || !mapHandle(expected.m_boundaryLineTypeHandle,
                                              expected.m_boundaryLineTypeHandle)
                                || !mapHandle(expected.m_connectionLineTypeHandle,
                                              expected.m_connectionLineTypeHandle)
                                || !mapHandle(expected.m_borderLineTypeHandle,
                                              expected.m_borderLineTypeHandle))
                                return false;
                            expected.handle = shape.handle;
                            expected.parentHandle = owner;
                            expected.xDictHandle = xdict;
                            expected.m_colorCmc = {};
                            const std::array<int*, 6> colors{{
                                &expected.m_identifierColor,
                                &expected.m_arrowSymbolColor,
                                &expected.m_boundaryLineColor,
                                &expected.m_viewLabelTextColor,
                                &expected.m_connectionLineColor,
                                &expected.m_borderLineColor}};
                            const std::array<int, 6> sourceColors{{
                                source.m_identifierColor,
                                source.m_arrowSymbolColor,
                                source.m_boundaryLineColor,
                                source.m_viewLabelTextColor,
                                source.m_connectionLineColor,
                                source.m_borderLineColor}};
                            for (std::size_t index = 0u;
                                 index < colors.size(); ++index)
                                if (!viewStyleCmcProjectsToDxfAci(
                                        source.m_colorCmc[index],
                                        sourceColors[index]))
                                    return false;
                                else
                                    *colors[index] = viewStyleDxfAciValue(
                                        source.m_colorCmc[index],
                                        sourceColors[index]);
                            const bool payload = detailViewStylePayloadEqual(
                                expected, actual);
                            const bool identity = actual.handle == expected.handle
                                && actual.parentHandle == expected.parentHandle
                                && actual.xDictHandle == expected.xDictHandle
                                && reactorsMatch(source.reactorHandles,
                                                 actual.reactorHandles);
                            if (!payload || !identity) {
                                DRW_DBG("ModelDocViewStyle detail body fields mismatch handle=");
                                DRW_DBGH(shape.handle); DRW_DBG(" payload/identity=");
                                DRW_DBG(payload ? 1 : 0); DRW_DBG("/");
                                DRW_DBG(identity ? 1 : 0); DRW_DBG("\n");
                            }
                            return payload && identity;
                        });
                    if (!decoded) {
                        DRW_DBG("ModelDocViewStyle detail body decode failed handle=");
                        DRW_DBGH(shape.handle); DRW_DBG("\n");
                    }
                    return decoded;
                }
                const auto section = sectionStyles.find(shape.handle);
                if (section != sectionStyles.end()) {
                    if (!seenSections.insert(shape.handle).second)
                        return false;
                    const DRW_SectionViewStyle& source = *section->second;
                    const bool decoded = decoder.decodeRecord<DRW_SectionViewStyle>(
                        body, [&](const DRW_SectionViewStyle& actual) {
                            DRW_SectionViewStyle expected = source;
                            std::uint32_t owner = 0u, xdict = 0u;
                            if (!mapHandle(sectionOwners.at(shape.handle), owner)
                                || !mapHandle(source.xDictHandle, xdict)
                                || !mapHandle(expected.m_identifierStyleHandle,
                                              expected.m_identifierStyleHandle)
                                || !mapHandle(expected.m_viewLabelTextStyleHandle,
                                              expected.m_viewLabelTextStyleHandle)
                                || !mapHandle(expected.m_planeLineTypeHandle,
                                              expected.m_planeLineTypeHandle)
                                || !mapHandle(expected.m_bendLineTypeHandle,
                                              expected.m_bendLineTypeHandle))
                                return false;
                            expected.handle = shape.handle;
                            expected.parentHandle = owner;
                            expected.xDictHandle = xdict;
                            expected.m_colorCmc = {};
                            std::array<int*, 7> colors{{
                                &expected.m_identifierColor,
                                &expected.m_arrowSymbolColor,
                                &expected.m_planeLineColor,
                                &expected.m_bendLineColor,
                                &expected.m_viewLabelTextColor,
                                &expected.m_hatchColor,
                                &expected.m_hatchBackgroundColor}};
                            const std::array<int, 7> sourceColors{{
                                source.m_identifierColor,
                                source.m_arrowSymbolColor,
                                source.m_planeLineColor,
                                source.m_bendLineColor,
                                source.m_viewLabelTextColor,
                                source.m_hatchColor,
                                source.m_hatchBackgroundColor}};
                            for (std::size_t index = 0u;
                                 index < colors.size(); ++index)
                                if (!viewStyleCmcProjectsToDxfAci(
                                        source.m_colorCmc[index],
                                        sourceColors[index]))
                                    return false;
                                else
                                    *colors[index] = viewStyleDxfAciValue(
                                        source.m_colorCmc[index],
                                        sourceColors[index]);
                            const bool payload = sectionViewStylePayloadEqual(
                                expected, actual);
                            const bool identity = actual.handle == expected.handle
                                && actual.parentHandle == expected.parentHandle
                                && actual.xDictHandle == expected.xDictHandle
                                && reactorsMatch(source.reactorHandles,
                                                 actual.reactorHandles);
                            if (!payload || !identity) {
                                DRW_DBG("ModelDocViewStyle section body fields mismatch handle=");
                                DRW_DBGH(shape.handle); DRW_DBG(" payload/identity=");
                                DRW_DBG(payload ? 1 : 0); DRW_DBG("/");
                                DRW_DBG(identity ? 1 : 0); DRW_DBG("\n");
                            }
                            return payload && identity;
                        });
                    if (!decoded) {
                        DRW_DBG("ModelDocViewStyle section body decode failed handle=");
                        DRW_DBGH(shape.handle); DRW_DBG("\n");
                    }
                    return decoded;
                }
                return false;
            });
        if (!inspected || !namesMatch || !rootEdgesMatch
            || seenDictionaries.size() != dictionaries.size()
            || seenXrecords.size() != xrecords.size()
            || seenDetails.size() != detailStyles.size()
            || seenSections.size() != sectionStyles.size()) {
            DRW_DBG("ModelDocViewStyle staged body failure inspected/names/root=");
            DRW_DBG(inspected ? 1 : 0); DRW_DBG("/");
            DRW_DBG(namesMatch ? 1 : 0); DRW_DBG("/");
            DRW_DBG(rootEdgesMatch ? 1 : 0); DRW_DBG(" seen d/x/detail/section=");
            DRW_DBG(seenDictionaries.size()); DRW_DBG("/");
            DRW_DBG(seenXrecords.size()); DRW_DBG("/");
            DRW_DBG(seenDetails.size()); DRW_DBG("/");
            DRW_DBG(seenSections.size()); DRW_DBG(" expected=");
            DRW_DBG(dictionaries.size()); DRW_DBG("/");
            DRW_DBG(xrecords.size()); DRW_DBG("/");
            DRW_DBG(detailStyles.size()); DRW_DBG("/");
            DRW_DBG(sectionStyles.size()); DRW_DBG("\n");
            return false;
        }
        m_dwgModelDocViewStylesInspected = true;
        return true;
    } catch (...) {
        m_dwgModelDocViewStylesInspected = false;
        return false;
    }
}

bool dx_iface::inspectDwgTableStylesOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgTableStylesInspected = false;
    if (m_dwgTableStyleOutputSources.empty())
        return true;
    if (dxfW == nullptr || cData == nullptr
        || (view.version != DRW::AC1021
            && view.version != DRW::AC1024)
        || !hasUnchangedDwgTableStyleOutputSources())
        return false;
    try {
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u)
                return true;
            const DRW_WritingContext* context = dxfW->getWritingContext();
            if (source == DRW::NoHandle || context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapHandle(source);
            bool bound = emitted != source;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end())
                    continue;
                if (bound && emitted != found->second)
                    return false;
                emitted = found->second;
                bound = true;
            }
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        std::uint32_t emittedNod = 0u;
        if (!mapHandle(cData->namedObjectDictionary.handle, emittedNod)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS"))
            return false;

        std::map<std::uint32_t, std::uint32_t> expectedStyles;
        std::map<std::uint32_t, const DRW_TableStyle*>
            emittedStyleSources;
        std::map<std::uint32_t, std::uint32_t> expectedDictionaries;
        std::map<std::uint32_t, const DRW_Dictionary*>
            emittedDictionarySources;
        std::map<std::uint32_t, std::uint32_t>
            expectedCellMapDictionaries;
        std::map<std::uint32_t, const DRW_Dictionary*>
            emittedCellMapDictionarySources;
        std::map<std::uint32_t, std::uint32_t> expectedCellMaps;
        std::map<std::uint32_t, const DRW_CellStyleMap*>
            emittedCellMapSources;
        for (const auto& source : m_dwgTableStyleDictionarySources) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (!mapHandle(source.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(
                    source.second.parentHandle), owner)
                || !expectedDictionaries.emplace(emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
                return false;
            emittedDictionarySources.emplace(emitted, &source.second);
        }
        for (const auto& source :
             m_dwgTableStyleCellMapDictionarySources) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (!mapHandle(source.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(
                    source.second.parentHandle), owner)
                || !expectedCellMapDictionaries.emplace(
                    emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)) {
                DRW_DBG("TABLESTYLE CELLSTYLEMAP extension dictionary staged identity/owner mismatch handle=");
                DRW_DBGH(emitted); DRW_DBG(" owner="); DRW_DBGH(owner);
                DRW_DBG("\n");
                return false;
            }
            emittedCellMapDictionarySources.emplace(
                emitted, &source.second);
        }
        for (const auto& source : m_dwgTableStyleCellMapSources) {
            std::uint32_t emitted = 0u, owner = 0u;
            if (!mapHandle(source.first, emitted)
                || !mapHandle(source.second.parentHandle, owner)
                || expectedCellMapDictionaries.count(owner) != 1u
                || !expectedCellMaps.emplace(emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "CELLSTYLEMAP", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)) {
                DRW_DBG("TABLESTYLE CELLSTYLEMAP staged identity/owner mismatch handle=");
                DRW_DBGH(emitted); DRW_DBG(" owner="); DRW_DBGH(owner);
                DRW_DBG("\n");
                return false;
            }
            for (const DRW_TableStyleCellStyle& cell :
                 source.second.m_cellStyles) {
                if (!cell.m_hasData)
                    continue;
                std::uint32_t textStyle = 0u;
                if (!mapHandle(
                        cell.m_contentFormat.m_textStyleHandle,
                        textStyle)
                    || (textStyle != 0u
                        && dxfW->dxfWriteRecordHandleCount(textStyle) != 1u)
                    || !dxfW->dxfWriteRecordHasIdentity(
                        textStyle, "STYLE", "TABLES"))
                    return false;
                for (const DRW_TableStyleBorder& border : cell.m_borders) {
                    std::uint32_t lineType = 0u;
                    if (!mapHandle(border.m_lineTypeHandle, lineType)
                        || (lineType != 0u
                            && (dxfW->dxfWriteRecordHandleCount(lineType)
                                    != 1u
                                || !dxfW->dxfWriteRecordHasIdentity(
                                    lineType, "LTYPE", "TABLES"))))
                        return false;
                }
            }
            emittedCellMapSources.emplace(emitted, &source.second);
        }
        for (const auto& source : m_dwgTableStyleOutputSources) {
            const DRW_TableStyle& style = source.second;
            std::uint32_t emitted = 0u, owner = 0u;
            if (!mapHandle(source.first, emitted)
                || !mapHandle(static_cast<std::uint32_t>(
                    style.parentHandle), owner)
                || expectedDictionaries.count(owner) != 1u
                || !expectedStyles.emplace(emitted, owner).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "TABLESTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
                return false;
            emittedStyleSources.emplace(emitted, &style);
            const auto checkTextStyle = [&](std::uint32_t handle) {
                if (handle == 0u)
                    return true;
                std::uint32_t emittedTextStyle = 0u;
                return mapHandle(handle, emittedTextStyle)
                    && dxfW->dxfWriteRecordHandleCount(
                        emittedTextStyle) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(
                        emittedTextStyle, "STYLE", "TABLES");
            };
            if (!checkTextStyle(
                    style.m_tableCellStyle.m_contentFormat
                        .m_textStyleHandle))
                return false;
            for (const DRW_TableStyleCellStyle& cell : style.m_cellStyles)
                if (!checkTextStyle(
                        cell.m_contentFormat.m_textStyleHandle))
                    return false;
            for (const DRW_TableStyleRowStyle& row : style.m_rowStyles)
                if (!checkTextStyle(row.m_textStyleHandle))
                    return false;
        }
        const std::uint32_t tableStyleDictionary =
            expectedDictionaries.begin()->first;
        const std::uint32_t emittedNodOwner =
            expectedDictionaries.begin()->second;
        if (tableStyleDictionary == emittedNod
            || emittedNodOwner != emittedNod
            || expectedStyles.empty())
            return false;

        std::uint32_t aerialExtension = 0u, aerialStyle = 0u;
        if (requiresAc1024AerialDwgTableStyleProof(*cData)) {
            DRW_Class row;
            if (view.version != DRW::AC1024 || !m_dwgAerialTableStyleTablesInspected
                || !hasQualifiedAc1024AerialDwgTableStyle(*cData, &row)
                || !dxfW->dxfWriteClassMatches(row)
                || !mapHandle(0x238u, aerialExtension) || !mapHandle(0x87u, aerialStyle)
                || expectedStyles.count(aerialStyle) != 1u
                || dxfW->dxfWriteRecordHandleCount(aerialExtension) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(aerialExtension, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(aerialExtension, aerialStyle))
                return false;
        }
        std::unordered_set<std::uint32_t> seenStyles;
        std::unordered_set<std::uint32_t> seenDictionaries;
        std::unordered_set<std::uint32_t> seenCellMaps;
        bool rootKeyMatched = false;
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool style = expectedStyles.count(handle) != 0u;
                const bool dictionary =
                    expectedDictionaries.count(handle) != 0u;
                const bool cellMapDictionary =
                    expectedCellMapDictionaries.count(handle) != 0u;
                const bool cellMap = expectedCellMaps.count(handle) != 0u;
                const bool nod = handle == emittedNod;
                const bool emptyExtension = aerialExtension != 0u && handle == aerialExtension;
                if ((style
                        && !asciiIdentifierEquals(name, "TABLESTYLE"))
                    || ((dictionary || cellMapDictionary || nod || emptyExtension)
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                if (cellMap && !asciiIdentifierEquals(name, "CELLSTYLEMAP"))
                    namesMatch = false;
                return style || dictionary || cellMapDictionary
                    || cellMap || nod || emptyExtension;
            },
            [&](const auto& shape, std::string_view body) {
                if (aerialExtension != 0u && shape.handle == aerialExtension) {
                    if (shape.kind != dx_standard_output::Family::Dictionary
                        || !seenDictionaries.insert(shape.handle).second)
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        return actual.handle == aerialExtension && actual.parentHandle == aerialStyle
                            && actual.xDictHandle == 0u && actual.cloning == 1 && actual.hardOwner == 1
                            && actual.m_entries.empty() && actual.appData.empty() && actual.extData.empty();
                    });
                }
                if (shape.handle == emittedNod) {
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            const std::size_t matches = static_cast<std::size_t>(
                                std::count_if(actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [tableStyleDictionary](
                                        const DRW_Dictionary::Entry& entry) {
                                        return layoutSymbolKey(entry.m_name)
                                                == "ACAD_TABLESTYLE"
                                            && entry.m_handle
                                                == tableStyleDictionary;
                                    }));
                            rootKeyMatched = matches == 1u;
                            return actual.handle == emittedNod
                                && rootKeyMatched;
                        });
                    if (!decoded)
                        DRW_DBG("TABLESTYLE staged NOD body mismatch\n");
                    return decoded;
                }
                const auto dictionary =
                    expectedDictionaries.find(shape.handle);
                if (dictionary != expectedDictionaries.end()) {
                    if (!seenDictionaries.insert(shape.handle).second)
                        return false;
                    const auto source =
                        emittedDictionarySources.find(dictionary->first);
                    if (source == emittedDictionarySources.end())
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            const DRW_Dictionary& expected =
                                *source->second;
                            std::uint32_t expectedParent = 0u;
                            if (!mapHandle(
                                    static_cast<std::uint32_t>(
                                        expected.parentHandle),
                                    expectedParent)
                                || actual.handle != dictionary->first
                                || actual.parentHandle != expectedParent
                                || actual.hardOwner != expected.hardOwner
                                || actual.cloning != expected.cloning
                                || actual.m_entries.size()
                                    != expected.m_entries.size())
                                return false;
                            std::unordered_map<UTF8STRING,
                                const DRW_Dictionary::Entry*> entries;
                            for (const auto& entry : actual.m_entries)
                                if (!entries.emplace(entry.m_name,
                                                     &entry).second)
                                    return false;
                            for (const auto& entry : expected.m_entries) {
                                const auto found = entries.find(entry.m_name);
                                std::uint32_t target = 0u;
                                if (found == entries.end()
                                    || !mapHandle(entry.m_handle, target)
                                    || found->second->m_handle != target)
                                    return false;
                                using Role =
                                    DRW_Dictionary::Entry::DxfHandleCode;
                                const Role role =
                                    entry.m_dxfHandleCode == Role::Unspecified
                                    ? (expected.hardOwner
                                        ? Role::HardOwner : Role::SoftOwner)
                                    : entry.m_dxfHandleCode;
                                if (found->second->m_dxfHandleCode != role)
                                    return false;
                            }
                            return true;
                        });
                    if (!decoded)
                        DRW_DBG("TABLESTYLE staged owner dictionary body mismatch\n");
                    return decoded;
                }
                const auto cellMapDictionary =
                    expectedCellMapDictionaries.find(shape.handle);
                if (cellMapDictionary
                    != expectedCellMapDictionaries.end()) {
                    if (!seenDictionaries.insert(shape.handle).second)
                        return false;
                    const auto source =
                        emittedCellMapDictionarySources.find(
                            cellMapDictionary->first);
                    if (source == emittedCellMapDictionarySources.end())
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            const DRW_Dictionary& expected =
                                *source->second;
                            std::uint32_t expectedParent = 0u;
                            if (!mapHandle(
                                    static_cast<std::uint32_t>(
                                        expected.parentHandle),
                                    expectedParent)
                                || actual.handle != cellMapDictionary->first
                                || actual.parentHandle != expectedParent
                                || actual.hardOwner != expected.hardOwner
                                || actual.cloning != expected.cloning
                                || actual.m_entries.size()
                                    != expected.m_entries.size())
                                return false;
                            std::unordered_map<UTF8STRING,
                                const DRW_Dictionary::Entry*> entries;
                            for (const auto& entry : actual.m_entries)
                                if (!entries.emplace(entry.m_name,
                                                     &entry).second)
                                    return false;
                            for (const auto& entry : expected.m_entries) {
                                const auto found = entries.find(entry.m_name);
                                std::uint32_t target = 0u;
                                if (found == entries.end()
                                    || !mapHandle(entry.m_handle, target)
                                    || found->second->m_handle != target)
                                    return false;
                                using Role =
                                    DRW_Dictionary::Entry::DxfHandleCode;
                                const Role role =
                                    entry.m_dxfHandleCode == Role::Unspecified
                                    ? (expected.hardOwner
                                        ? Role::HardOwner : Role::SoftOwner)
                                    : entry.m_dxfHandleCode;
                                if (found->second->m_dxfHandleCode != role)
                                    return false;
                            }
                            return true;
                        });
                    if (!decoded)
                        DRW_DBG("TABLESTYLE staged extension dictionary body mismatch\n");
                    return decoded;
                }
                const auto cellMap = expectedCellMaps.find(shape.handle);
                if (cellMap != expectedCellMaps.end()) {
                    if (!seenCellMaps.insert(shape.handle).second)
                        return false;
                    const auto source = emittedCellMapSources.find(
                        cellMap->first);
                    if (source == emittedCellMapSources.end())
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_CellStyleMap>(
                        body, [&](const DRW_CellStyleMap& actual) {
                            DRW_CellStyleMap expected = *source->second;
                            expected.handle = cellMap->first;
                            expected.parentHandle = cellMap->second;
                            expected.xDictHandle = 0u;
                            expected.reactorHandles.clear();
                            expected.reactorHandles.push_back(
                                cellMap->second);
                            expected.m_subrecordRanges.clear();
                            std::size_t reactorGroups = 0u;
                            for (const auto& group : actual.appData) {
                                if (dx_standard_output::appName(group)
                                        != "ACAD_REACTORS"
                                    || !dx_standard_output::reservedGroupExact(
                                        group, actual, true))
                                    return false;
                                ++reactorGroups;
                            }
                            if (reactorGroups != 1u)
                                return false;
                            expected.appData = actual.appData;
                            const auto remapColor = [](
                                    int& index,
                                    DRW_TableStyleCmcColor& cmc) {
                                if (index == 256 && cmc.m_method == 0xC8u)
                                    index = 257;
                                cmc = DRW_TableStyleCmcColor{};
                            };
                            const auto remapStyle = [&](
                                    DRW_TableStyleCellStyle& cell) {
                                std::uint32_t textStyle = 0u;
                                if (!mapHandle(
                                        cell.m_contentFormat
                                            .m_textStyleHandle,
                                        textStyle))
                                    return false;
                                cell.m_contentFormat.m_textStyleHandle =
                                    textStyle;
                                remapColor(cell.m_backgroundColor,
                                    cell.m_backgroundColorCmc);
                                remapColor(
                                    cell.m_contentFormat.m_contentColor,
                                    cell.m_contentFormat.m_contentColorCmc);
                                for (DRW_TableStyleBorder& border :
                                     cell.m_borders) {
                                    std::uint32_t lineType = 0u;
                                    if (!mapHandle(border.m_lineTypeHandle,
                                                   lineType))
                                        return false;
                                    border.m_lineTypeHandle = lineType;
                                    remapColor(border.m_color,
                                               border.m_colorCmc);
                                }
                                return true;
                            };
                            for (DRW_TableStyleCellStyle& cell :
                                 expected.m_cellStyles)
                                if (!remapStyle(cell))
                                    return false;
                            // The reactor group above proves the serialized
                            // DXF link. DWG-only count/extension flags are not
                            // carried by the DXF record body.
                            return retainedCellStyleMapsEqual(
                                expected, actual, true, true, true);
                        });
                    if (!decoded)
                        DRW_DBG("TABLESTYLE staged CELLSTYLEMAP body mismatch\n");
                    return decoded;
                }
                const auto style = expectedStyles.find(shape.handle);
                if (style == expectedStyles.end()
                    || !seenStyles.insert(shape.handle).second
                    || shape.kind != dx_standard_output::Family::Other)
                    return false;
                const auto source = emittedStyleSources.find(style->first);
                if (source == emittedStyleSources.end())
                    return false;
                if (m_dwgTableStyleOutputSourceVersion == DRW::AC1024
                    && view.version == DRW::AC1024) {
                    const DRW_TableStyle& original = *source->second;
                    // The selected source profile has only the common DWG
                    // reactor and extension-dictionary scopes. Arbitrary
                    // application data needs a separate transport proof.
                    if (!original.m_r24PrefixPresent
                        || !original.appData.empty()
                        || !original.extData.empty())
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    return decoder.decodeR24TableStyle(body,
                        [&](const DRW_TableStyle& actual) {
                            std::uint32_t extension = 0u;
                            if (!mapHandle(original.xDictHandle, extension)
                                || actual.handle != style->first
                                || actual.parentHandle != style->second
                                || actual.xDictHandle != extension
                                || actual.m_name != original.m_name
                                || actual.m_flowDirection
                                    != original.m_flowDirection
                                || !actual.extData.empty()
                                || actual.m_cellStyles.size()
                                    != original.m_cellStyles.size())
                                return false;
                            std::vector<std::uint32_t> reactors;
                            for (const auto handle : original.reactorHandles) {
                                std::uint32_t emitted = 0u;
                                if (!mapHandle(handle, emitted) || !emitted)
                                    return false;
                                reactors.push_back(emitted);
                            }
                            if (actual.reactorHandles != reactors)
                                return false;
                            std::size_t reactorGroups = 0u, dictionaryGroups = 0u;
                            for (const auto& group : actual.appData) {
                                const auto name = dx_standard_output::appName(group);
                                if (name == "ACAD_REACTORS") {
                                    if (++reactorGroups != 1u
                                        || !dx_standard_output::reservedGroupExact(
                                            group, actual, true)) return false;
                                } else if (name == "ACAD_XDICTIONARY") {
                                    if (++dictionaryGroups != 1u
                                        || !dx_standard_output::reservedGroupExact(
                                            group, actual, false)) return false;
                                } else return false;
                            }
                            if (reactorGroups != (reactors.empty() ? 0u : 1u)
                                || dictionaryGroups != (extension ? 1u : 0u))
                                return false;

                            const auto normalizeColor = [](int index,
                                    DRW_TableStyleCmcColor& color) {
                                // The DXF color tuple does not carry the DWG
                                // packed CMC method or its opaque C8 payload.
                                if (color.m_method == 0xC8u) {
                                    color.m_rgb = -1;
                                    color.m_method = 0xC0u;
                                } else if (color.m_rgb >= 0) {
                                    color.m_method = 0xC2u;
                                } else {
                                    color.m_method = index == 0 ? 0xC1u
                                        : index == 256 ? 0xC0u : 0xC3u;
                                }
                                color.m_flags = static_cast<std::uint8_t>(
                                    (color.m_name.empty() ? 0u : 1u)
                                    | (color.m_bookName.empty() ? 0u : 2u));
                                color.m_reservedIndex = 0u;
                            };
                            const auto projectCell = [&](DRW_TableStyleCellStyle& cell) {
                                auto& format = cell.m_contentFormat;
                                std::uint32_t text = 0u;
                                if (!mapHandle(format.m_textStyleHandle, text)
                                    || (text && (dxfW->dxfWriteRecordHandleCount(text) != 1u
                                        || !dxfW->dxfWriteRecordHasIdentity(text, "STYLE", "TABLES"))))
                                    return false;
                                format.m_textStyleHandle = text;
                                normalizeColor(cell.m_backgroundColor, cell.m_backgroundColorCmc);
                                normalizeColor(format.m_contentColor, format.m_contentColorCmc);
                                for (auto& border : cell.m_borders) {
                                    if (border.m_lineTypeHandle) {
                                        const auto line = dxfW->dxfWriteSourceLinetypeTargetHandle(border.m_lineTypeHandle);
                                        if (!line || line == DRW::NoHandle
                                            || dxfW->dxfWriteRecordHandleCount(line) != 1u
                                            || !dxfW->dxfWriteRecordHasIdentity(line, "LTYPE", "TABLES"))
                                            return false;
                                        border.m_lineTypeHandle = line;
                                    }
                                    normalizeColor(border.m_color, border.m_colorCmc);
                                }
                                return true;
                            };
                            DRW_TableStyleCellStyle table = original.m_tableCellStyle;
                            if (!projectCell(table)
                                || !retainedCellStyleEqual(table, actual.m_tableCellStyle))
                                return false;
                            for (std::size_t i = 0u; i < original.m_cellStyles.size(); ++i) {
                                DRW_TableStyleCellStyle cell = original.m_cellStyles[i];
                                if (!projectCell(cell)
                                    || !retainedCellStyleEqual(cell, actual.m_cellStyles[i]))
                                    return false;
                            }
                            return true;
                        });
                }
                if (view.version != DRW::AC1021)
                    return !body.empty();
                dx_standard_output::Decoder decoder(view);
                const bool styleDecoded = decoder.decodeRecord<DRW_TableStyle>(
                    body, [&](const DRW_TableStyle& actual) {
                        const DRW_TableStyle& expected = *source->second;
                        if (actual.handle != style->first
                            || actual.parentHandle != style->second
                            || actual.m_name != expected.m_name
                            || actual.m_flowDirection
                                != expected.m_flowDirection
                            || actual.m_flags != expected.m_flags
                            || actual.m_horizontalCellMargin
                                != expected.m_horizontalCellMargin
                            || actual.m_verticalCellMargin
                                != expected.m_verticalCellMargin
                            || actual.m_titleSuppressed
                                != expected.m_titleSuppressed
                            || actual.m_headerSuppressed
                                != expected.m_headerSuppressed
                            || actual.m_r24PrefixPresent
                                != expected.m_r24PrefixPresent
                            || actual.m_tableCellStyle.m_hasData
                                != expected.m_tableCellStyle.m_hasData
                            || actual.m_tableCellStyle.m_id
                                != expected.m_tableCellStyle.m_id
                            || actual.m_tableCellStyle.m_styleClass
                                != expected.m_tableCellStyle.m_styleClass
                            || actual.m_tableCellStyle.m_name
                                != expected.m_tableCellStyle.m_name
                            || actual.m_tableCellStyle.m_borders.size()
                                != expected.m_tableCellStyle.m_borders.size()
                            || actual.m_rowStyles.size()
                                != expected.m_rowStyles.size()
                            || actual.m_cellStyles.size()
                                != expected.m_cellStyles.size())
                            return false;
                        for (std::size_t rowIndex = 0u;
                             rowIndex < expected.m_rowStyles.size();
                             ++rowIndex) {
                            const DRW_TableStyleRowStyle& expectedRow =
                                expected.m_rowStyles[rowIndex];
                            const DRW_TableStyleRowStyle& actualRow =
                                actual.m_rowStyles[rowIndex];
                            std::string expectedTextStyleName =
                                expectedRow.m_textStyleName;
                            if (expectedTextStyleName.empty()) {
                                const auto textStyle = std::find_if(
                                    cData->textStyles.begin(),
                                    cData->textStyles.end(),
                                    [&expectedRow](
                                        const DRW_Textstyle& candidate) {
                                            return candidate.handle
                                                == expectedRow
                                                    .m_textStyleHandle;
                                    });
                                if (textStyle == cData->textStyles.end())
                                    return false;
                                expectedTextStyleName = textStyle->name;
                            }
                            const auto outputTextStyle = std::find_if(
                                cData->textStyles.begin(),
                                cData->textStyles.end(),
                                [&expectedTextStyleName](
                                    const DRW_Textstyle& candidate) {
                                        return candidate.name
                                            == expectedTextStyleName;
                                    });
                            const std::size_t outputTextStyleCount =
                                static_cast<std::size_t>(std::count_if(
                                    cData->textStyles.begin(),
                                    cData->textStyles.end(),
                                    [&expectedTextStyleName](
                                        const DRW_Textstyle& candidate) {
                                        return candidate.name
                                            == expectedTextStyleName;
                                    }));
                            if (outputTextStyle == cData->textStyles.end()
                                || outputTextStyleCount != 1u
                                || actualRow.m_textStyleName
                                    != expectedTextStyleName
                                || actualRow.m_textHeight
                                    != expectedRow.m_textHeight
                                || actualRow.m_textAlignment
                                    != expectedRow.m_textAlignment
                                || actualRow.m_textColor
                                    != (expectedRow.m_textColorCmc.m_method
                                            == 0xC8u
                                        ? 257 : expectedRow.m_textColor)
                                || actualRow.m_fillColor
                                    != (expectedRow.m_fillColorCmc.m_method
                                            == 0xC8u
                                        ? 257 : expectedRow.m_fillColor)
                                || actualRow.m_hasBackgroundColor
                                    != expectedRow.m_hasBackgroundColor
                                || actualRow.m_valueDataType
                                    != expectedRow.m_valueDataType
                                || actualRow.m_valueUnitType
                                    != expectedRow.m_valueUnitType
                                || actualRow.m_valueFormatString
                                    != expectedRow.m_valueFormatString
                                || actualRow.m_borders.size()
                                    != expectedRow.m_borders.size())
                                return false;
                            for (std::size_t borderIndex = 0u;
                                 borderIndex < expectedRow.m_borders.size();
                                 ++borderIndex) {
                                const DRW_TableStyleBorder& expectedBorder =
                                    expectedRow.m_borders[borderIndex];
                                const DRW_TableStyleBorder& actualBorder =
                                    actualRow.m_borders[borderIndex];
                                std::uint32_t expectedLineType = 0u;
                                if (!mapHandle(
                                        expectedBorder.m_lineTypeHandle,
                                        expectedLineType))
                                    return false;
                                if (actualBorder.m_edgeFlags
                                        != expectedBorder.m_edgeFlags
                                    || actualBorder.m_propertyOverrideFlags
                                        != expectedBorder
                                            .m_propertyOverrideFlags
                                    || actualBorder.m_borderType
                                        != expectedBorder.m_borderType
                                    || actualBorder.m_color
                                        != (expectedBorder.m_colorCmc
                                                    .m_method == 0xC8u
                                            ? 257 : expectedBorder.m_color)
                                    || actualBorder.m_lineWeight
                                        != expectedBorder.m_lineWeight
                                    || actualBorder.m_visible
                                        != expectedBorder.m_visible
                                    || actualBorder.m_doubleLineSpacing
                                        != expectedBorder
                                            .m_doubleLineSpacing
                                    || actualBorder.m_lineTypeHandle
                                        != expectedLineType)
                                    return false;
                            }
                        }
                        return true;
                    });
                if (!styleDecoded)
                    DRW_DBG("TABLESTYLE staged TABLESTYLE field/body decode mismatch\n");
                return styleDecoded;
            });
        if (!inspected || !namesMatch || !rootKeyMatched
            || seenDictionaries.size() != expectedDictionaries.size()
                    + expectedCellMapDictionaries.size()
                    + (aerialExtension != 0u ? 1u : 0u)
            || seenStyles.size() != expectedStyles.size()
            || seenCellMaps.size() != expectedCellMaps.size()) {
            DRW_DBG("TABLESTYLE staged body proof failed inspected=");
            DRW_DBG(inspected); DRW_DBG(" names="); DRW_DBG(namesMatch);
            DRW_DBG(" nod-edge="); DRW_DBG(rootKeyMatched);
            DRW_DBG(" dictionaries=");
            DRW_DBG(seenDictionaries.size()); DRW_DBG("/");
            DRW_DBG(expectedDictionaries.size()
                + expectedCellMapDictionaries.size() + (aerialExtension != 0u ? 1u : 0u));
            DRW_DBG(" styles="); DRW_DBG(seenStyles.size()); DRW_DBG("/");
            DRW_DBG(expectedStyles.size()); DRW_DBG(" cellmaps=");
            DRW_DBG(seenCellMaps.size()); DRW_DBG("/");
            DRW_DBG(expectedCellMaps.size()); DRW_DBG("\n");
            return false;
        }
        m_dwgTableStylesInspected = true;
        return true;
    } catch (...) {
        m_dwgTableStylesInspected = false;
        return false;
    }
}

namespace {
bool fieldSourceEqual(const DRW_Field& a,const DRW_Field& b,DRW::Version version) {
    if(!standardDwgCommonEqual(a,b,version) || a.hasCompleteDwgPayload()!=b.hasCompleteDwgPayload()
        || std::tie(a.m_evaluatorId,a.m_fieldCode,a.m_formatString,a.m_evaluationOptionFlags,a.m_filingOptionFlags,
            a.m_fieldStateFlags,a.m_evaluationStatusFlags,a.m_evaluationErrorCode,a.m_evaluationErrorMessage,
            a.m_valueString,a.m_valueStringLength,a.m_childHandles,a.m_objectHandles)
        !=std::tie(b.m_evaluatorId,b.m_fieldCode,b.m_formatString,b.m_evaluationOptionFlags,b.m_filingOptionFlags,
            b.m_fieldStateFlags,b.m_evaluationStatusFlags,b.m_evaluationErrorCode,b.m_evaluationErrorMessage,
            b.m_valueString,b.m_valueStringLength,b.m_childHandles,b.m_objectHandles)
        || !tableSourceCadValueEqual(a.m_value,b.m_value) || a.m_childValues.size()!=b.m_childValues.size())return false;
    for(std::size_t i=0;i<a.m_childValues.size();++i)
        if(a.m_childValues[i].m_key!=b.m_childValues[i].m_key
            || !tableSourceCadValueEqual(a.m_childValues[i].m_value,b.m_childValues[i].m_value))return false;
    return true;
}

bool fieldSourceMatchesRawDxf(const DRW_RawDxfObject& raw,
                             const DRW_Field& field,
                             DRW::Version version) {
    if (!asciiIdentifierEquals(raw.name, "FIELD")
        || raw.m_version != version || raw.handle != field.handle
        || raw.parentHandle != field.parentHandle
        || raw.groups.size() > DRW::kMaxDxfRawRecordGroups
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;

    std::string body;
    if (!tableResourceSourceBody(
            raw, kMaxAdapterFieldCarrierRawRetainedBytes, body))
        return false;
    dxfRW::DxfObjectsWriteView view{};
    view.bytes = body;
    view.version = version;
    view.binary = !raw.hasRawValues;
    view.codePage = "UTF-8";
    dx_standard_output::InputBuffer buffer(body);
    std::istream input(&buffer);
    auto budget = std::make_shared<DxfReadRetainedBudget>(
        kMaxAdapterFieldCarrierRawRetainedBytes);
    auto reader = dx_standard_output::readerFor(input, view, budget);
    if (!reader)
        return false;
    reader->setTypedVariantNodeBudget(kMaxAdapterFieldTypedItems);

    struct Replay : DRW_Field {
        using DRW_Field::parseCode;
    } parsed;
    dxfField::Decoder decoder(parsed, version);
    int code = 0;
    while (buffer.position() < body.size()) {
        if (!reader->readRec(&code) || code == 0
            || !decoder.beforeRecord(code,reader))
            return false;
        if (code == 102 || (code >= 1000 && code <= 1071)) {
            if (!parsed.parseCode(code, reader))
                return false;
        } else {
            dxfField::ReferenceKind reference;
            if (!decoder.parseCode(code, reader, reference))
                return false;
        }
    }
    return !budget->exceeded()
        && !reader->typedVariantNodeBudgetExceeded()
        && reader->recordCount() == raw.groups.size()
        && decoder.finish(reader) && decoder.sourceCorePresent()
        && parsed.handle == raw.handle
        && parsed.parentHandle == raw.parentHandle
        && fieldSourceEqual(parsed, field, version);
}

bool fieldListSourceMatchesRawDxf(const DRW_RawDxfObject& raw,
                                  const DRW_FieldList& fieldList,
                                  DRW::Version version) {
    if (raw.name != "FIELDLIST" || raw.m_version != version
        || raw.handle != fieldList.handle
        || raw.parentHandle != fieldList.parentHandle
        || fieldList.m_unknown < 0 || fieldList.m_unknown > 1
        || fieldList.m_fieldHandles.size() > DRW_Field::kMaxItems
        || raw.groups.size() > DRW::kMaxDxfRawRecordGroups
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;
    std::string sourceBody;
    if (!tableResourceSourceBody(
            raw, kMaxAdapterFieldCarrierRawRetainedBytes, sourceBody))
        return false;

    std::size_t index = 0u;
    const auto hasString = [&raw, &index](int code,
                                         std::string_view expected) {
        if (index >= raw.groups.size())
            return false;
        const DRW_Variant& group = raw.groups[index++];
        return group.code() == code
            && group.type() == DRW_Variant::STRING
            && group.c_str() != nullptr
            && std::string_view(group.c_str()) == expected;
    };
    const auto hasInteger = [&raw, &index](int code, int expected) {
        if (index >= raw.groups.size())
            return false;
        const DRW_Variant& group = raw.groups[index++];
        return group.code() == code
            && group.type() == DRW_Variant::INTEGER
            && group.i_val() == expected;
    };
    const auto hasHandle = [&raw, &index](int code, std::uint32_t expected) {
        if (index >= raw.groups.size())
            return false;
        const DRW_Variant& group = raw.groups[index++];
        std::uint64_t handle = 0u;
        return group.code() == code
            && dx_standard_output::handleValue(group, handle)
            && handle == expected;
    };

    if (!hasHandle(5, fieldList.handle)
        || !hasHandle(330, fieldList.parentHandle))
        return false;
    if (index < raw.groups.size()
        && raw.groups[index].code() == 100
        && raw.groups[index].type() == DRW_Variant::STRING
        && raw.groups[index].c_str() != nullptr
        && std::string_view(raw.groups[index].c_str()) == "AcDbObject"
        && !hasString(100, "AcDbObject"))
        return false;
    if (!hasString(100, "AcDbIdSet")
        || !hasInteger(90,
            static_cast<int>(fieldList.m_fieldHandles.size())))
        return false;
    if (index < raw.groups.size() && raw.groups[index].code() == 290
        && !hasInteger(290, fieldList.m_unknown))
        return false;
    for (const std::uint32_t member : fieldList.m_fieldHandles)
        if (!hasHandle(330, member))
            return false;
    return hasString(100, "AcDbFieldList")
        && index == raw.groups.size();
}

bool blockRecordSourceEqual(const DRW_Block_Record& a,const DRW_Block_Record& b,DRW::Version version) {
    return standardDwgCommonEqual(a,b,version)&&DRW::internal::DxfBlockRecordDecoder::hasNoNativeLinks(a)
        &&DRW::internal::DxfBlockRecordDecoder::hasNoNativeLinks(b)&&a.xrefUnloaded==b.xrefUnloaded&&a.insUnits==b.insUnits
        &&tableSourcePointEqual(a.basePoint,b.basePoint)&&a.xrefIndex==b.xrefIndex&&a.xrefPath==b.xrefPath
        &&a.description==b.description&&a.previewData==b.previewData&&a.canExplode==b.canExplode
        &&a.blockScaling==b.blockScaling&&a.layoutHandle==b.layoutHandle&&a.insertCount==b.insertCount
        &&a.insertHandles==b.insertHandles&&a.xrefBlockHandle.code==b.xrefBlockHandle.code
        &&a.xrefBlockHandle.size==b.xrefBlockHandle.size&&a.xrefBlockHandle.ref==b.xrefBlockHandle.ref
        &&a.xrefBlockHandle.ref64==b.xrefBlockHandle.ref64;
}

bool blockRecordSourceReferences(const DRW_RawDxfObject& raw,std::vector<dx_tableResourceReference>& refs) {
    using R=dx_tableResourceRole;
    std::array<std::string_view,DRW::kMaxDxfApplicationGroupNesting> applications{};
    std::size_t depth=0u;bool xdata=false;unsigned self=0u,owner=0u,base=0u,body=0u,name=0u;
    std::array<bool,4> scalars{};
    for(std::size_t i=0;i<raw.groups.size();++i) {
        const auto& value=raw.groups[i];const int code=value.code();
        const auto text=value.type()==DRW_Variant::STRING&&value.content.s?std::string_view(*value.content.s):std::string_view{};
        if(code==102) {
            if(text=="}"){if(!depth)return false;--depth;}
            else if(!text.empty()&&text.front()=='{'&&depth<applications.size())applications[depth++]=text;
            else return false;
            continue;
        }
        if(!depth) {
            if(xdata&&code<1000)return false;
            if(code==100) {
                if(text=="AcDbSymbolTableRecord"){if(++base!=1u)return false;}
                else if(text=="AcDbBlockTableRecord"){if(++body!=1u)return false;}
                else return false;
            }
            if(code==2&&++name!=1u)return false;
            const int scalar=code==70?0:code==280?1:code==281?2:code==340?3:-1;
            if(scalar>=0){if(scalars[static_cast<std::size_t>(scalar)])return false;scalars[static_cast<std::size_t>(scalar)]=true;}
            if(code==1001){xdata=true;refs.push_back({R::AppIdName,i,code,0u});}
            if(code==1003)refs.push_back({R::LayerName,i,code,0u});
        }
        if(!isDxfHandleCode(code))continue;
        std::uint64_t handle=0u;if(!dx_standard_output::handleValue(value,handle)||handle>UINT32_MAX)return false;
        R kind=R::Unknown;
        if(depth==1u) {
            if(applications[0]=="{BLKREFS"&&code==331)kind=R::BlockInsert;
            else if(applications[0]=="{ACAD_XDICTIONARY"&&code==360)kind=R::ExtensionDictionary;
            else if(applications[0]=="{ACAD_REACTORS"&&code==330)kind=R::Reactor;
        } else if(!depth) {
            if(code==5&&!xdata){kind=R::Self;if(++self!=1u||!handle||handle!=raw.handle)return false;}
            else if(code==330&&!xdata){kind=R::Owner;if(++owner!=1u||handle!=raw.parentHandle)return false;}
            else if(code==340&&!xdata)kind=R::BlockLayout;
            else if(code==1005&&xdata)kind=R::XdataObjectId;
        }
        refs.push_back({kind,i,code,static_cast<std::uint32_t>(handle)});
    }
    return !depth&&self==1u&&owner==1u&&base==1u&&body==1u&&name==1u;
}

// The normal production parsers own payload decoding. This pass records only
// physical scalar roles and strict identity/class/entry boundaries. In XRECORD
// the body, including code 102 and later code 100, is application data, not
// another common application group or subclass header.
bool spineSourceReferences(const DRW_RawDxfObject& raw,bool dictionary,
                           std::vector<dx_tableResourceReference>& refs) {
    using R=dx_tableResourceRole;
    bool body=false,xdata=false,pendingKey=false;
    std::string_view application;
    unsigned self=0u,owner=0u,objects=0u,hardOwner=0u,cloning=0u;
    for(std::size_t i=0;i<raw.groups.size();++i) {
        const auto& value=raw.groups[i];const int code=value.code();
        const auto text=value.type()==DRW_Variant::STRING&&value.content.s
            ?std::string_view(*value.content.s):std::string_view{};
        if(code==102 && (dictionary||!body)) {
            if(text=="}"){if(application.empty())return false;application={};}
            else if(!text.empty()&&text.front()=='{'&&application.empty())application=text;
            else return false;
            continue;
        }
        if(application.empty()) {
            if(xdata&&code<1000)return false;
            if(code==100 && (!body||dictionary)) {
                if(text=="AcDbObject"){if(body||++objects!=1u)return false;}
                else if(text==(dictionary?"AcDbDictionary":"AcDbXrecord")){if(body)return false;body=true;}
                else return false;
            }
            if(code==1001){xdata=true;refs.push_back({R::AppIdName,i,code,0u});}
            if(code==1003)refs.push_back({R::LayerName,i,code,0u});
            if(dictionary && body && !xdata) {
                if(code==280){if(++hardOwner!=1u||pendingKey)return false;}
                else if(code==281){if(++cloning!=1u||value.type()!=DRW_Variant::INTEGER||value.i_val()<0||value.i_val()>5)return false;}
                else if(code==3){if(pendingKey||text.empty())return false;pendingKey=true;}
                else if(code==350||code==360){if(!pendingKey)return false;pendingKey=false;}
            }
        }
        if(!isDxfHandleCode(code))continue;
        std::uint64_t handle=0u;if(!dx_standard_output::handleValue(value,handle)||handle>UINT32_MAX)return false;
        R kind=R::Unknown;
        if(application=="{ACAD_REACTORS"&&code==330)kind=R::Reactor;
        else if(application=="{ACAD_XDICTIONARY"&&code==360)kind=R::ExtensionDictionary;
        else if(application.empty()) {
            if(code==5&&!body){kind=R::Self;if(++self!=1u||!handle||handle!=raw.handle)return false;}
            else if(code==330&&!body){kind=R::Owner;if(++owner!=1u||handle!=raw.parentHandle)return false;}
            else if(code==1005&&xdata)kind=R::XdataObjectId;
            else if(body&&!xdata) {
                if(dictionary) {
                    if(code==350)kind=R::DictionarySoftOwner;
                    else if(code==360)kind=R::DictionaryHardOwner;
                } else if(code>=320&&code<=369) {
                    kind=code<330?R::XRecordHandle:code<340?R::XRecordSoftPointer:
                        code<350?R::XRecordHardPointer:code<360?R::XRecordSoftOwner:R::XRecordHardOwner;
                }
            }
        }
        refs.push_back({kind,i,code,static_cast<std::uint32_t>(handle)});
    }
    return body&&application.empty()&&!pendingKey&&self==1u&&owner==1u;
}

bool dataLinkSourceEqual(const DRW_DataLink& a,const DRW_DataLink& b,DRW::Version version) {
    if(!standardDwgCommonEqual(a,b,version)
        || std::tie(a.m_dataAdapter,a.m_description,a.m_tooltip,a.m_connectionString,a.m_option,a.m_updateOption,
            a.m_value92,a.m_year,a.m_month,a.m_day,a.m_hour,a.m_minute,a.m_seconds,a.m_milliseconds,a.m_pathOption,
            a.m_value93,a.m_updateStatus,a.m_customDataCount,a.m_hardOwnerHandle)
        !=std::tie(b.m_dataAdapter,b.m_description,b.m_tooltip,b.m_connectionString,b.m_option,b.m_updateOption,
            b.m_value92,b.m_year,b.m_month,b.m_day,b.m_hour,b.m_minute,b.m_seconds,b.m_milliseconds,b.m_pathOption,
            b.m_value93,b.m_updateStatus,b.m_customDataCount,b.m_hardOwnerHandle)
        || a.m_customData.size()!=b.m_customData.size() || a.m_customDataCount<0
        || static_cast<std::size_t>(a.m_customDataCount)!=a.m_customData.size())return false;
    for(std::size_t i=0;i<a.m_customData.size();++i)
        if(a.m_customData[i].m_targetHandle!=b.m_customData[i].m_targetHandle
            || a.m_customData[i].m_text!=b.m_customData[i].m_text
            || a.m_customData[i].m_dxfRetainedTextBytes!=b.m_customData[i].m_dxfRetainedTextBytes)return false;
    return true;
}

// FIELD body roles come directly from the shared production decoder. This
// pass only merges those slots with common application/XDATA/header roles.
// DATALINK's existing marker protocol disambiguates custom target group 330
// from the owner and update-status text; it does not qualify external data IO.
bool auxiliarySourceReferences(const DRW_RawDxfObject& raw,bool field,std::vector<dx_tableResourceReference>& refs) {
    using R=dx_tableResourceRole;
    if(refs.size()!=raw.groups.size())return false;
    std::string_view application;bool body=false,xdata=false,custom=false,pending=false;
    unsigned selves=0u,owners=0u,classes=0u,objects=0u,adapters=0u,counts=0u;
    std::size_t output=0u;
    for(std::size_t i=0;i<raw.groups.size();++i) {
        const auto& value=raw.groups[i];const int code=value.code();
        const auto text=value.type()==DRW_Variant::STRING&&value.content.s?std::string_view(*value.content.s):std::string_view{};
        auto kind=refs[i].kind;
        if(code==102) {
            if(text=="}"){if(application.empty())return false;application={};}
            else if(!text.empty()&&text.front()=='{'&&application.empty())application=text;
            else return false;
            continue;
        }
        if(application.empty()) {
            if(xdata&&code<1000)return false; // no body fields hidden after trailing XDATA
            if(code==100) {
                if(text=="AcDbObject"){if(body||++objects!=1u)return false;}
                else if(text==(field?"AcDbField":"AcDbDataLink")){if(++classes!=1u)return false;body=true;}
                else return false;
            }
            if(code==1001){xdata=true;refs[output++]={R::AppIdName,i,code,0u};}
            if(code==1003)refs[output++]={R::LayerName,i,code,0u};
            if(!field && body && !xdata) {
                if(code==1) {
                    if(text=="CUSTOMDATA"||text=="DATAMAP_BEGIN"){if(pending)return false;custom=true;}
                    else if(text=="DATAMAP_END"){if(pending)return false;custom=false;}
                    else if(++adapters!=1u)return false;
                } else if(code==94) {if(++counts!=1u)return false;}
                else if(code==305){if(pending)return false;custom=true;}
                else if(code==309){if(pending)return false;custom=false;}
                else if(code==330 && custom) {
                    if(pending)return false;
                    pending=true;kind=R::DataLinkCustomTarget;
                } else if(code==304 && custom) {
                    if(!pending)return false;
                    pending=false;
                } else if(code==360)kind=R::DataLinkHardOwner;
            }
        }
        if(!isDxfHandleCode(code))continue;
        std::uint64_t handle=0u;if(!dx_standard_output::handleValue(value,handle)||handle>UINT32_MAX)return false;
        if(application=="{ACAD_REACTORS"&&code==330)kind=R::Reactor;
        else if(application=="{ACAD_XDICTIONARY"&&code==360)kind=R::ExtensionDictionary;
        else if(application.empty()) {
            if(code==5&&!body){kind=R::Self;if(++selves!=1u||!handle||handle!=raw.handle)return false;}
            else if(code==330&&!body){kind=R::Owner;if(++owners!=1u||handle!=raw.parentHandle)return false;}
            else if(code==1005&&xdata)kind=R::XdataObjectId;
        }
        refs[output++]={kind,i,code,static_cast<std::uint32_t>(handle)};
    }
    refs.resize(output);
    return application.empty()&&selves==1u&&owners==1u&&classes==1u
        && (field || (!custom&&!pending&&adapters==1u&&counts==1u));
}

bool symbolHandleEqual(const dwgHandle& a,const dwgHandle& b) noexcept {
    return a.code==b.code && a.size==b.size && a.rawCode==b.rawCode
        && a.ref==b.ref && a.ref64==b.ref64;
}

bool textStyleSourceEqual(const DRW_Textstyle& a,const DRW_Textstyle& b,DRW::Version version) {
    return standardDwgCommonEqual(a,b,version) && a.font==b.font && a.bigFont==b.bigFont
        && a.genFlag==b.genFlag && a.fontFamily==b.fontFamily && symbolHandleEqual(a.xrefBlockHandle,b.xrefBlockHandle)
        && retainedDoubleEqual(a.height,b.height) && retainedDoubleEqual(a.width,b.width)
        && retainedDoubleEqual(a.oblique,b.oblique) && retainedDoubleEqual(a.lastHeight,b.lastHeight);
}

bool lineTypeSourceEqual(const DRW_LType& a,const DRW_LType& b,DRW::Version version) {
    if(!standardDwgCommonEqual(a,b,version) || a.desc!=b.desc || a.size!=b.size || a.alignment!=b.alignment
        || !retainedDoubleEqual(a.length,b.length) || !symbolHandleEqual(a.xrefBlockHandle,b.xrefBlockHandle)
        || a.path.size()!=b.path.size() || a.segments.size()!=b.segments.size() || a.shapeHandles!=b.shapeHandles
        || a.synchronizedLengthCount()!=b.synchronizedLengthCount() || a.retainedSegmentTextCount()!=b.retainedSegmentTextCount())return false;
    for(std::size_t i=0;i<a.path.size();++i)if(!retainedDoubleEqual(a.path[i],b.path[i]))return false;
    for(std::size_t i=0;i<a.segments.size();++i) {
        const auto& x=a.segments[i];const auto& y=b.segments[i];
        if(x.complexShapeCode!=y.complexShapeCode || x.shapeFlags!=y.shapeFlags || x.text!=y.text
            || !symbolHandleEqual(x.styleHandle,y.styleHandle) || !retainedDoubleEqual(x.length,y.length)
            || !retainedDoubleEqual(x.xOffset,y.xOffset) || !retainedDoubleEqual(x.yOffset,y.yOffset)
            || !retainedDoubleEqual(x.scale,y.scale) || !retainedDoubleEqual(x.rotation,y.rotation))return false;
    }
    return true;
}

bool appIdSourceEqual(const DRW_AppId& a,const DRW_AppId& b,DRW::Version version) {
    return standardDwgCommonEqual(a,b,version) && a.unknown71==b.unknown71
        && a.sameDwgNameSource(b);
}

struct MlineLinetypeShape {
    explicit MlineLinetypeShape(bool sourceDefaults=false):allowOmittedDashFlags(sourceDefaults) {}
    unsigned classes{0u},selves{0u},owners{0u},dashes{0u};
    std::array<bool,6> headers{};
    bool pending{false};
    bool allowOmittedDashFlags{false};
    bool xdata{false};
    std::size_t xdataFields{0u};
    std::size_t xdataDepth{0u};
    std::size_t xdataHandleReferences{0u};
    bool xdataHasPayload{false};
    int xdataCoordinateCode{0};
    unsigned xdataCoordinateComponent{0u};
    bool field(int code,std::string_view text={}) {
        if (code==999) return true;
        if (code==1001) {
            if (classes!=2u || pending || xdataCoordinateCode!=0 || text.empty()
                || (xdata && (xdataDepth!=0u || !xdataHasPayload))) return false;
            xdata=true;xdataHasPayload=false;++xdataFields;return true;
        }
        if (code>=1010 && code<=1013) {
            if (!xdata || xdataCoordinateCode!=0) return false;
            xdataCoordinateCode=code;xdataCoordinateComponent=1u;
            xdataHasPayload=true;++xdataFields;return true;
        }
        if (code>=1020 && code<=1023) {
            if (!xdata || xdataCoordinateCode==0
                || code!=xdataCoordinateCode+10 || xdataCoordinateComponent!=1u) return false;
            xdataCoordinateComponent=2u;return true;
        }
        if (code>=1030 && code<=1033) {
            if (!xdata || xdataCoordinateCode==0
                || code!=xdataCoordinateCode+20 || xdataCoordinateComponent!=2u) return false;
            xdataCoordinateCode=0;xdataCoordinateComponent=0u;return true;
        }
        if (xdataCoordinateCode!=0) return false;
        if (code==1000) {
            if (!xdata || text.size()>255u) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (code==1003) {
            if (!xdata || text.empty() || text.size()>255u) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (code==1005) {
            if (!xdata || text.empty()
                || ++xdataHandleReferences>kMaxAdapterBasicTableItems)
                return false;
            std::uint64_t handle=0u;
            const auto parsed=std::from_chars(
                text.data(),text.data()+text.size(),handle,16);
            if (parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size()
                || handle==0u || handle>UINT32_MAX) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (code==1002) {
            if (!xdata) return false;
            if (text=="{") {
                if (xdataDepth>=DRW::kMaxDxfApplicationGroupNesting) return false;
                ++xdataDepth;
            } else if (text=="}") {
                if (xdataDepth==0u) return false;
                --xdataDepth;
            } else return false;
            ++xdataFields;return true;
        }
        if (code==1070) {
            if (!xdata) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (code==1071) {
            if (!xdata) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (code==1040 || code==1041 || code==1042) {
            if (!xdata) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (code==1004) {
            if (!xdata) return false;
            xdataHasPayload=true;
            ++xdataFields;return true;
        }
        if (xdata) return false;
        if (code==5) return classes==0u && ++selves==1u;
        if (code==330) return classes==0u && ++owners==1u;
        if (code==100) {
            ++classes;
            return (classes==1u && text=="AcDbSymbolTableRecord")
                || (classes==2u && text=="AcDbLinetypeTableRecord");
        }
        if (classes!=2u) return false;
        constexpr std::array<int,6> codes{{2,70,3,72,73,40}};
        const auto at=std::find(codes.begin(),codes.end(),code);
        if (at!=codes.end()) {
            auto& seen=headers[static_cast<std::size_t>(at-codes.begin())];
            if (seen) return false;
            seen=true;return true;
        }
        if (code==49) {if (pending && !allowOmittedDashFlags) return false;pending=true;++dashes;return true;}
        if (code==74 && pending) {pending=false;return true;}
        return false;
    }
    bool complete(std::size_t count,std::size_t expectedXdataFields=0u) const {
        return classes==2u && selves==1u && owners==1u && (!pending || allowOmittedDashFlags) && dashes==count
            && expectedXdataFields<=kMaxAdapterBasicTableItems
            && xdataFields==expectedXdataFields && xdataDepth==0u
            && xdataCoordinateCode==0 && xdataCoordinateComponent==0u
            && (xdataFields==0u || xdataHasPayload)
            && std::all_of(headers.begin(),headers.end(),[](bool v){return v;});
    }
};

bool simpleMlineAppId(const DRW_AppId& value) {
    // Group 70 bit 64 records that an APPID was referenced by the last edit.
    // This route proves that reference through the source-bound LTYPE XDATA.
    // Other nonzero bits need their own dependency proof before admission.
    return (value.flags==0 || value.flags==64) && value.unknown71==0 && value.appData.empty()
        && value.extData.empty() && value.reactorHandles.empty()
        && value.xDictHandle==0u;
}

bool simpleMlineLinetypeXdata(const DRW_LType& value,
                              std::vector<std::string_view>& appIdNames,
                              std::vector<std::string_view>& layerNames,
                              std::vector<std::uint32_t>& entityHandles) {
    appIdNames.clear();layerNames.clear();entityHandles.clear();
    if (value.extData.size()>kMaxAdapterBasicTableItems) return false;
    std::size_t depth=0u;bool application=false,hasPayload=false;
    for (const DRW_Variant* field:value.extData) {
        if (!field) return false;
        if (field->code()==1001) {
            if (field->type()!=DRW_Variant::STRING || !field->content.s
                || field->content.s->empty() || field->content.s->size()>255u
                || field->content.s->find('\0')!=std::string::npos
                || (application && (depth!=0u || !hasPayload))) return false;
            appIdNames.emplace_back(*field->content.s);
            if (appIdNames.size()>kMaxAdapterBasicTableItems) return false;
            application=true;hasPayload=false;continue;
        }
        if (!application) return false;
        switch (field->code()) {
        case 1000:
            if (field->type()!=DRW_Variant::STRING || !field->content.s
                || field->content.s->size()>255u
                || field->content.s->find('\0')!=std::string::npos) return false;
            hasPayload=true;break;
        case 1003:
            if (field->type()!=DRW_Variant::STRING || !field->content.s
                || field->content.s->empty() || field->content.s->size()>255u
                || field->content.s->find('\0')!=std::string::npos
                || layerNames.size()>=2u) return false;
            layerNames.emplace_back(*field->content.s);
            hasPayload=true;break;
        case 1005: {
            if (field->type()!=DRW_Variant::STRING || !field->content.s
                || field->content.s->empty()
                || entityHandles.size()>=kMaxAdapterBasicTableItems)
                return false;
            std::uint64_t handle=0u;
            const auto& text=*field->content.s;
            const auto parsed=std::from_chars(
                text.data(),text.data()+text.size(),handle,16);
            if (parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size()
                || handle==0u || handle>UINT32_MAX) return false;
            entityHandles.push_back(static_cast<std::uint32_t>(handle));
            hasPayload=true;break;
        }
        case 1002:
            if (field->type()!=DRW_Variant::STRING || !field->content.s) return false;
            if (*field->content.s=="{") {
                if (depth>=DRW::kMaxDxfApplicationGroupNesting) return false;
                ++depth;
            } else if (*field->content.s=="}") {
                if (depth==0u) return false;
                --depth;
            } else return false;
            break;
        case 1004: {
            if (field->type()!=DRW_Variant::STRING || !field->content.s
                || (field->content.s->size()%2u)!=0u
                || field->content.s->size()/2u>127u)
                return false;
            const auto isHex=[](unsigned char value) {
                return (value>='0'&&value<='9') || (value>='A'&&value<='F')
                    || (value>='a'&&value<='f');
            };
            if (!std::all_of(field->content.s->begin(),field->content.s->end(),
                    [&](char value){return isHex(static_cast<unsigned char>(value));}))
                return false;
            hasPayload=true;break;
        }
        case 1010:
        case 1011:
        case 1012:
        case 1013:
            if (field->type()!=DRW_Variant::COORD || !field->content.v
                || !std::isfinite(field->content.v->x)
                || !std::isfinite(field->content.v->y)
                || !std::isfinite(field->content.v->z)) return false;
            hasPayload=true;break;
        case 1040:
        case 1041:
        case 1042:
            if (field->type()!=DRW_Variant::DOUBLE
                || !std::isfinite(field->content.d)) return false;
            hasPayload=true;break;
        case 1070:
            if (field->type()!=DRW_Variant::INTEGER
                || field->i_val()<-32768 || field->i_val()>32767) return false;
            hasPayload=true;break;
        case 1071:
            if (field->type()!=DRW_Variant::INTEGER
                || field->i_val()<std::numeric_limits<std::int32_t>::min()
                || field->i_val()>std::numeric_limits<std::int32_t>::max()) return false;
            hasPayload=true;break;
        default:return false;
        }
    }
    return !application || (depth==0u && hasPayload);
}

template <typename Left,typename Right>
bool retainedMlineXdataEqual(const Left& lhs,const Right& rhs) noexcept {
    if (lhs.size()!=rhs.size()) return false;
    for (std::size_t i=0u;i<lhs.size();++i) {
        if (!lhs[i] || !rhs[i]
            || !retainedVariantEqual(*lhs[i],*rhs[i])) return false;
    }
    return true;
}

bool simpleMlineLinetype(const DRW_LType& value,const DRW_RawDxfObject& raw,
                         std::vector<std::string_view>& appIdNames,
                         std::vector<std::string_view>& layerNames,
                         std::vector<std::uint32_t>& entityHandles) {
    if ((value.flags!=0 && value.flags!=64) || value.alignment!=65 || value.size<0
        || static_cast<std::size_t>(value.size)!=value.path.size()
        || value.path.size()!=value.segments.size() || !value.shapeHandles.empty()
        || value.synchronizedLengthCount()!=value.path.size()
        || value.retainedSegmentTextCount()!=value.path.size()
        || !value.appData.empty() || !simpleMlineLinetypeXdata(
            value,appIdNames,layerNames,entityHandles)
        || !value.reactorHandles.empty()
        || value.xDictHandle!=0u || value.xrefBlockHandle.ref!=0u || value.xrefBlockHandle.ref64!=0u) return false;
    for (std::size_t i=0u;i<value.path.size();++i) {
        const auto& segment=value.segments[i];
        if (!retainedDoubleEqual(segment.length,value.path[i]) || segment.shapeFlags!=0
            || segment.complexShapeCode!=0 || !segment.text.empty()
            || segment.styleHandle.ref!=0u || segment.styleHandle.ref64!=0u
            || segment.xOffset!=0.0 || segment.yOffset!=0.0 || segment.rotation!=0.0 || segment.scale!=1.0) return false;
    }
    const auto key=layoutSymbolKey(value.name);
    // Autodesk defines group-70 bit 64 as an advisory referenced marker and
    // permits writers to omit it. Normalize it for all three canonical rows;
    // other canonical metadata remains outside this profile.
    if ((key=="BYBLOCK" || key=="BYLAYER" || key=="CONTINUOUS")
        && (!value.path.empty()
            || (value.desc!="" && !(key=="CONTINUOUS" && value.desc=="Solid line")))) return false;
    // Omitted source flags mean zero. Actual output uses the strict default
    // policy so this writer's explicit fields remain independently checked.
    MlineLinetypeShape shape(true);
    std::vector<std::uint32_t> rawEntityHandles;
    for (const auto& field:raw.groups) {
        const auto text=field.type()==DRW_Variant::STRING && field.content.s
            ? std::string_view(*field.content.s) : std::string_view{};
        if (!shape.field(field.code(),text)) return false;
        if (field.code()==1005) {
            std::uint64_t handle=0u;
            if (!dx_standard_output::handleValue(field,handle)
                || handle==0u || handle>UINT32_MAX) return false;
            rawEntityHandles.push_back(static_cast<std::uint32_t>(handle));
        }
        // Both source readers synchronize/recompute these fields. Compare the
        // actual original declarations before accepting their model mirrors.
        if (field.code()==40 && (field.type()!=DRW_Variant::DOUBLE || !retainedDoubleEqual(field.d_val(),value.length))) return false;
        if (field.code()==73 && (field.type()!=DRW_Variant::INTEGER || field.i_val()!=value.size)) return false;
    }
    return shape.complete(value.path.size(),value.extData.size())
        && rawEntityHandles==entityHandles;
}

} // namespace

namespace {

const char* dxfMLineXdataEntityRecordName(DRW::ETYPE type) noexcept {
    switch (type) {
    case DRW::POLYLINE:return "POLYLINE";
    case DRW::MPOLYGON:return "MPOLYGON";
    case DRW::HATCH:return "HATCH";
    case DRW::TOLERANCE:return "TOLERANCE";
    case DRW::LEADER:return "LEADER";
    case DRW::MTEXT:return "MTEXT";
    case DRW::TEXT:return "TEXT";
    case DRW::POINT:return "POINT";
    case DRW::LWPOLYLINE:return "LWPOLYLINE";
    case DRW::E3DFACE:return "3DFACE";
    case DRW::LINE:return "LINE";
    case DRW::THREEDLINE:return "3DLINE";
    case DRW::MESH:return "MESH";
    case DRW::CIRCLE:return "CIRCLE";
    case DRW::ARC:return "ARC";
    case DRW::ELLIPSE:return "ELLIPSE";
    case DRW::SPLINE:return "SPLINE";
    case DRW::HELIX:return "HELIX";
    case DRW::INSERT:return "INSERT";
    case DRW::VIEWPORT:return "VIEWPORT";
    case DRW::ATTDEF:return "ATTDEF";
    case DRW::WIPEOUT:return "WIPEOUT";
    case DRW::RAY:return "RAY";
    case DRW::XLINE:return "XLINE";
    case DRW::DXF_TRACE:return "TRACE";
    case DRW::SOLID:return "SOLID";
    default:return nullptr;
    }
}

DRW_DxfEntitiesCallback dxfMLineXdataEntityCallback(
        DRW::ETYPE type) noexcept {
    switch (type) {
    case DRW::POLYLINE:return DRW_DxfEntitiesCallback::addPolyline;
    case DRW::MPOLYGON:return DRW_DxfEntitiesCallback::addMPolygon;
    case DRW::HATCH:return DRW_DxfEntitiesCallback::addHatch;
    case DRW::TOLERANCE:return DRW_DxfEntitiesCallback::addTolerance;
    case DRW::LEADER:return DRW_DxfEntitiesCallback::addLeader;
    case DRW::MTEXT:return DRW_DxfEntitiesCallback::addMText;
    case DRW::TEXT:return DRW_DxfEntitiesCallback::addText;
    case DRW::POINT:return DRW_DxfEntitiesCallback::addPoint;
    case DRW::LWPOLYLINE:return DRW_DxfEntitiesCallback::addLWPolyline;
    case DRW::E3DFACE:return DRW_DxfEntitiesCallback::add3dFace;
    case DRW::LINE:return DRW_DxfEntitiesCallback::addLine;
    case DRW::THREEDLINE:return DRW_DxfEntitiesCallback::add3DLine;
    case DRW::MESH:return DRW_DxfEntitiesCallback::addMesh;
    case DRW::CIRCLE:return DRW_DxfEntitiesCallback::addCircle;
    case DRW::ARC:return DRW_DxfEntitiesCallback::addArc;
    case DRW::ELLIPSE:return DRW_DxfEntitiesCallback::addEllipse;
    case DRW::SPLINE:return DRW_DxfEntitiesCallback::addSpline;
    case DRW::HELIX:return DRW_DxfEntitiesCallback::addHelix;
    case DRW::INSERT:return DRW_DxfEntitiesCallback::addInsert;
    case DRW::VIEWPORT:return DRW_DxfEntitiesCallback::addViewport;
    case DRW::ATTDEF:return DRW_DxfEntitiesCallback::addAttDef;
    case DRW::WIPEOUT:return DRW_DxfEntitiesCallback::addWipeout;
    case DRW::RAY:return DRW_DxfEntitiesCallback::addRay;
    case DRW::XLINE:return DRW_DxfEntitiesCallback::addXline;
    case DRW::DXF_TRACE:return DRW_DxfEntitiesCallback::addTrace;
    case DRW::SOLID:return DRW_DxfEntitiesCallback::addSolid;
    default:return DRW_DxfEntitiesCallback::Count;
    }
}

DRW_DxfBlockCallback dxfMLineXdataBlockEntityCallback(
        DRW::ETYPE type) noexcept {
    switch (type) {
    case DRW::POLYLINE:return DRW_DxfBlockCallback::addPolyline;
    case DRW::MPOLYGON:return DRW_DxfBlockCallback::addMPolygon;
    case DRW::HATCH:return DRW_DxfBlockCallback::addHatch;
    case DRW::TOLERANCE:return DRW_DxfBlockCallback::addTolerance;
    case DRW::LEADER:return DRW_DxfBlockCallback::addLeader;
    case DRW::MTEXT:return DRW_DxfBlockCallback::addMText;
    case DRW::TEXT:return DRW_DxfBlockCallback::addText;
    case DRW::POINT:return DRW_DxfBlockCallback::addPoint;
    case DRW::LWPOLYLINE:return DRW_DxfBlockCallback::addLWPolyline;
    case DRW::E3DFACE:return DRW_DxfBlockCallback::add3dFace;
    case DRW::LINE:return DRW_DxfBlockCallback::addLine;
    case DRW::THREEDLINE:return DRW_DxfBlockCallback::add3DLine;
    case DRW::MESH:return DRW_DxfBlockCallback::addMesh;
    case DRW::CIRCLE:return DRW_DxfBlockCallback::addCircle;
    case DRW::ARC:return DRW_DxfBlockCallback::addArc;
    case DRW::ELLIPSE:return DRW_DxfBlockCallback::addEllipse;
    case DRW::SPLINE:return DRW_DxfBlockCallback::addSpline;
    case DRW::HELIX:return DRW_DxfBlockCallback::addHelix;
    case DRW::INSERT:return DRW_DxfBlockCallback::addInsert;
    case DRW::VIEWPORT:return DRW_DxfBlockCallback::addViewport;
    case DRW::ATTDEF:return DRW_DxfBlockCallback::addAttDef;
    case DRW::WIPEOUT:return DRW_DxfBlockCallback::addWipeout;
    case DRW::RAY:return DRW_DxfBlockCallback::addRay;
    case DRW::XLINE:return DRW_DxfBlockCallback::addXline;
    case DRW::DXF_TRACE:return DRW_DxfBlockCallback::addTrace;
    case DRW::SOLID:return DRW_DxfBlockCallback::addSolid;
    default:return DRW_DxfBlockCallback::Count;
    }
}
}
