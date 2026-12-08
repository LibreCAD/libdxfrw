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
