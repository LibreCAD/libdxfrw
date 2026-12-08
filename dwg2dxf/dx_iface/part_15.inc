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
bool dx_iface::hasUnchangedDwgLayoutOutputSources(bool debug) const noexcept {
    const auto fail = [debug](const char* stage) {
        if (debug)
            std::cerr << "LAYOUT DWG source snapshot mismatch: " << stage
                      << '\n';
        return false;
    };
    if (m_dwgLayoutOutputSources.empty())
        return m_dwgLayoutOutputOwner == nullptr
            && m_dwgLayoutOutputGeneration == 0u
            && m_dwgLayoutOutputSourceVersion == DRW::UNKNOWNV
            && !m_dwgLayoutOutputNodComplete
            && m_dwgLayoutOutputNod.handle == 0u
            && m_dwgLayoutOutputNodHandle == 0u
            && m_dwgNodDictionaryOutputSources.empty();
    const auto hasLayoutIdentity = [this](std::uint32_t handle,
                                           const char* name) {
        return cData != nullptr
            && std::count_if(cData->layouts.begin(), cData->layouts.end(),
                [handle, name](const DRW_Layout& layout) {
                    return layout.handle == handle && layout.name == name;
                }) == 1u;
    };
    const bool ac1021LineweightsProfile = cData != nullptr
        && cData->sourceVersion == DRW::AC1021
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x102u, "ISO A4 Size")
        && hasLayoutIdentity(0x108u, "Letter Size");
    const bool ac1021ColorwhProfile = cData != nullptr
        && cData->sourceVersion == DRW::AC1021
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x6E6u, "AutoCAD Color Index")
        && hasLayoutIdentity(0x1DBDu, "True Color");
    const bool ac1021TrueTypeProfile = cData != nullptr
        && cData->sourceVersion == DRW::AC1021
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x18Eu, "ANSI A Plot")
        && hasLayoutIdentity(0x194u, "ISO A4 Plot");
    const bool ac1021PlotScreeningProfile = cData != nullptr
        && cData->sourceVersion == DRW::AC1021
        && cData->layouts.size() == 7u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x2BDu, "Fill Patterns")
        && hasLayoutIdentity(0x2C5u, "Grayscales")
        && hasLayoutIdentity(0x2CDu, "Screening 100%")
        && hasLayoutIdentity(0x2D4u, "Screening 25%")
        && hasLayoutIdentity(0x2DBu, "Screening 50%")
        && hasLayoutIdentity(0x2E2u, "Screening 75%");
    if (cData == nullptr || m_dwgLayoutOutputOwner != cData
        || m_dwgLayoutOutputGeneration != cData->importGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != m_dwgLayoutOutputSourceVersion
        || (m_dwgLayoutOutputSourceVersion != DRW::AC1015
            && m_dwgLayoutOutputSourceVersion != DRW::AC1018
            && m_dwgLayoutOutputSourceVersion != DRW::AC1021
            && m_dwgLayoutOutputSourceVersion != DRW::AC1024)
        || (m_dwgLayoutOutputNodComplete
            && m_dwgLayoutOutputSourceVersion != DRW::AC1015
            && m_dwgLayoutOutputSourceVersion != DRW::AC1018
            && !(m_dwgLayoutOutputSourceVersion == DRW::AC1021
                 && (ac1021LineweightsProfile || ac1021ColorwhProfile
                     || ac1021TrueTypeProfile
                     || ac1021PlotScreeningProfile)))
        || (m_dwgLayoutOutputNodComplete
            != (m_dwgLayoutOutputNod.handle != 0u))
        || (m_dwgLayoutOutputSourceVersion == DRW::AC1024
            && !m_dwgNodDictionaryOutputSources.empty())
        || (m_dwgLayoutOutputSourceVersion == DRW::AC1015
            && !m_dwgNodDictionaryOutputSources.empty()
            && m_dwgNodDictionaryOutputSources.size() != 2u)
        || (m_dwgLayoutOutputSourceVersion == DRW::AC1018
            && !m_dwgNodDictionaryOutputSources.empty()
            && m_dwgNodDictionaryOutputSources.size() != 4u)
        || (m_dwgLayoutOutputSourceVersion == DRW::AC1021
            && !m_dwgNodDictionaryOutputSources.empty()
            && m_dwgNodDictionaryOutputSources.size()
                != ((ac1021LineweightsProfile || ac1021ColorwhProfile
                     || ac1021TrueTypeProfile
                     || ac1021PlotScreeningProfile)
                    ? 3u : 1u))
        || cData->layouts.size() != m_dwgLayoutOutputSources.size()
        || cData->namedObjectDictionary.handle != m_dwgLayoutOutputNodHandle
        || cData->namedObjectDictionary.hardOwner
            != m_dwgLayoutOutputNodHardOwner)
        return fail("owner, generation, layout count, or NOD identity");
    const DRW::Version sourceVersion = m_dwgLayoutOutputSourceVersion;
    const auto sameDictionary = [sourceVersion](
                                   const DRW_Dictionary& expected,
                                   const DRW_Dictionary& actual) {
        if (!standardDwgCommonEqual(expected, actual, sourceVersion)
            || expected.hardOwner != actual.hardOwner
            || expected.cloning != actual.cloning || expected.countCap
            || actual.countCap
            || !expected.hasCompleteDwgEntries()
            || !actual.hasCompleteDwgEntries()
            || expected.m_entries.size() != actual.m_entries.size())
            return false;
        for (std::size_t index = 0u; index < expected.m_entries.size(); ++index) {
            const auto& a = expected.m_entries[index];
            const auto& b = actual.m_entries[index];
            if (a.m_name != b.m_name || a.m_handle != b.m_handle
                || a.m_dxfHandleCode != b.m_dxfHandleCode)
                return false;
        }
        return true;
    };
    const auto sameBlockRecord = [sourceVersion](
                                    const DRW_Block_Record& expected,
                                    const DRW_Block_Record& actual) {
        // BLOCK/ENDBLK pointers and the entity index are parser-only links;
        // the output uses the table record's semantic fields below.
        return standardDwgCommonEqual(expected, actual, sourceVersion)
            && expected.xrefUnloaded == actual.xrefUnloaded
            && expected.insUnits == actual.insUnits
            && retainedDoubleEqual(expected.basePoint.x, actual.basePoint.x)
            && retainedDoubleEqual(expected.basePoint.y, actual.basePoint.y)
            && retainedDoubleEqual(expected.basePoint.z, actual.basePoint.z)
            && expected.xrefIndex == actual.xrefIndex
            && expected.xrefPath == actual.xrefPath
            && expected.description == actual.description
            && expected.previewData == actual.previewData
            && expected.canExplode == actual.canExplode
            && expected.blockScaling == actual.blockScaling
            && expected.layoutHandle == actual.layoutHandle
            && expected.insertCount == actual.insertCount
            && expected.insertHandles == actual.insertHandles
            && expected.xrefBlockHandle.code == actual.xrefBlockHandle.code
            && expected.xrefBlockHandle.size == actual.xrefBlockHandle.size
            && expected.xrefBlockHandle.ref == actual.xrefBlockHandle.ref
            && expected.xrefBlockHandle.ref64 == actual.xrefBlockHandle.ref64;
    };
    const auto sameRootEntry = [this](const DRW_Dictionary::Entry& entry) {
        return entry.m_name == m_dwgLayoutOutputNodEntry.m_name
            && entry.m_handle == m_dwgLayoutOutputNodEntry.m_handle
            && entry.m_dxfHandleCode
                == m_dwgLayoutOutputNodEntry.m_dxfHandleCode;
    };
    try {
        const DRW_Dictionary& nod = cData->namedObjectDictionary;
        if (m_dwgLayoutOutputNodComplete
            && !sameDictionary(m_dwgLayoutOutputNod, nod))
            return fail("complete NOD source snapshot changed");
        const auto rootEntry = std::find_if(nod.m_entries.begin(), nod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT";
            });
        if (rootEntry == nod.m_entries.end()
            || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_LAYOUT";
                }) != 1u
            || !sameRootEntry(*rootEntry))
            return fail("ACAD_LAYOUT NOD entry");
        for (const auto& row : m_dwgNodDictionaryOutputSources) {
            const auto liveEntry = std::find_if(
                nod.m_entries.begin(), nod.m_entries.end(),
                [&row](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == row.second.nodEntry.m_name;
                });
            if (liveEntry == nod.m_entries.end()
                || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                    [&row](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == row.second.nodEntry.m_name;
                    }) != 1u
                || liveEntry->m_handle != row.second.nodEntry.m_handle
                || liveEntry->m_dxfHandleCode
                    != row.second.nodEntry.m_dxfHandleCode)
                return fail("empty NOD child DICTIONARY entry changed");
            const DRW_Dictionary* liveDictionary = nullptr;
            for (const DRW_Dictionary& candidate : cData->dictionaries) {
                if (candidate.handle != row.first)
                    continue;
                if (liveDictionary != nullptr)
                    return fail("duplicate empty NOD child DICTIONARY identity");
                liveDictionary = &candidate;
            }
            if (liveDictionary == nullptr
                || !sameDictionary(row.second.model, *liveDictionary))
                return fail("empty NOD child DICTIONARY source snapshot changed");
        }
        const DRW_Dictionary* liveLayoutDictionary = nullptr;
        std::vector<const DRW_Dictionary*> liveExtensions(
            m_dwgLayoutOutputSources.size(), nullptr);
        std::vector<const DRW_Block_Record*> liveBlockRecords(
            m_dwgLayoutOutputSources.size(), nullptr);
        std::size_t index = 0u;
        for (const auto& row : m_dwgLayoutOutputSources) {
            if (row.first != row.second.model.handle
                || index >= m_dwgLayoutOutputSources.size())
                return fail("snapshot layout index");
            const DRW_Layout* liveLayout = nullptr;
            for (const DRW_Layout& candidate : cData->layouts) {
                if (candidate.handle != row.first)
                    continue;
                if (liveLayout != nullptr)
                    return fail("duplicate live LAYOUT identity");
                liveLayout = &candidate;
            }
            const DRW_Block_Record* liveBlockRecord = nullptr;
            for (const DRW_Block_Record& candidate : cData->blockRecords) {
                if (candidate.handle != row.second.blockRecord.handle)
                    continue;
                if (liveBlockRecord != nullptr)
                    return fail("duplicate live BLOCK_RECORD identity");
                liveBlockRecord = &candidate;
            }
            const bool layoutSame = liveLayout != nullptr
                && dxfLayout::Decoder::sameModel(
                    row.second.model, *liveLayout,
                    [sourceVersion](const DRW_TableEntry& expected,
                       const DRW_TableEntry& actual) {
                        return standardDwgCommonEqual(
                            expected, actual, sourceVersion);
                    });
            const bool blockRecordSame = liveBlockRecord != nullptr
                && sameBlockRecord(row.second.blockRecord,
                                   *liveBlockRecord);
            if (!layoutSame || !blockRecordSame) {
                if (debug)
                    std::cerr << "LAYOUT DWG source snapshot mismatch details: layout="
                              << layoutSame << " block-record="
                              << blockRecordSame << " handle=" << row.first
                              << '\n';
                return fail("LAYOUT or reciprocal BLOCK_RECORD changed");
            }
            liveLayoutDictionary = nullptr;
            liveExtensions[index] = nullptr;
            liveBlockRecords[index] = nullptr;
            for (const DRW_Dictionary& candidate : cData->dictionaries) {
                if (candidate.handle == m_dwgLayoutOutputDictionary.handle) {
                    if (liveLayoutDictionary != nullptr)
                        return fail("duplicate layout dictionary identity");
                    liveLayoutDictionary = &candidate;
                }
                if (candidate.handle
                    == row.second.extensionDictionary.handle) {
                    if (liveExtensions[index] != nullptr)
                        return fail("duplicate extension dictionary identity");
                    liveExtensions[index] = &candidate;
                }
            }
            for (const DRW_Block_Record& candidate : cData->blockRecords)
                if (candidate.handle == row.second.blockRecord.handle)
                    liveBlockRecords[index] = &candidate;
            if (liveBlockRecords[index] == nullptr
                || !sameBlockRecord(row.second.blockRecord,
                                    *liveBlockRecords[index]))
                return fail("LAYOUT BLOCK_RECORD snapshot changed");
            if (row.second.extensionDictionary.handle == 0u) {
                if (row.second.model.xDictHandle != 0u
                    || liveExtensions[index] != nullptr
                    || !row.second.extensionXRecordHandles.empty())
                    return fail("LAYOUT without XDICTIONARY acquired extension data");
            } else {
                if (row.second.model.xDictHandle
                        != row.second.extensionDictionary.handle
                    || liveExtensions[index] == nullptr
                    || !sameDictionary(row.second.extensionDictionary,
                                       *liveExtensions[index])
                    || row.second.extensionXRecordHandles.size()
                        != row.second.extensionDictionary.m_entries.size()
                    || row.second.extensionXRecordModels.size()
                        != row.second.extensionXRecordHandles.size())
                    return fail("LAYOUT extension DICTIONARY snapshot changed");
                for (std::size_t childIndex = 0u;
                     childIndex < row.second.extensionXRecordHandles.size();
                     ++childIndex) {
                    const std::uint32_t handle =
                        row.second.extensionXRecordHandles[childIndex];
                    const DRW_XRecord& expectedRecord =
                        row.second.extensionXRecordModels[childIndex];
                    const DRW_XRecord* liveRecord = nullptr;
                    const DRW_XRecord* frozenRecord = nullptr;
                    std::size_t liveMatches = 0u;
                    std::size_t frozenMatches = 0u;
                    for (const DRW_XRecord& candidate : cData->xRecords) {
                        if (candidate.handle != handle)
                            continue;
                        liveRecord = &candidate;
                        ++liveMatches;
                    }
                    if (m_xrecordWriteSourceOwner != nullptr) {
                        if (m_xrecordWriteSourceOwner != cData)
                            return fail("LAYOUT XRECORD snapshot owner changed");
                        for (const DRW_XRecord& candidate :
                             m_xrecordWriteSources) {
                            if (candidate.handle != handle)
                                continue;
                            frozenRecord = &candidate;
                            ++frozenMatches;
                        }
                    }
                    if (expectedRecord.handle != handle
                        || liveMatches != 1u || liveRecord == nullptr
                        || (m_xrecordWriteSourceOwner != nullptr
                            && (frozenMatches != 1u
                                || frozenRecord == nullptr))
                        || liveRecord->parentHandle
                            != row.second.extensionDictionary.handle
                        || !standardDwgModelsEqual(
                            expectedRecord, *liveRecord, sourceVersion,
                            dwgObjType::XRECORD))
                        return fail("LAYOUT extension XRECORD source role changed");
                    if (frozenRecord != nullptr
                        && !standardDwgModelsEqual(
                            *frozenRecord, *liveRecord, sourceVersion,
                            dwgObjType::XRECORD))
                        return fail("LAYOUT extension XRECORD source snapshot changed");
                }
            }
            ++index;
        }
        if (index != m_dwgLayoutOutputSources.size()
            || liveLayoutDictionary == nullptr
            || !sameDictionary(m_dwgLayoutOutputDictionary,
                               *liveLayoutDictionary))
            return fail("ACAD_LAYOUT dictionary snapshot changed");
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::legacyLayoutOutputLinks(
        std::vector<dxfRW::DxfLayoutOutputLinks>& result) const noexcept {
    if (dxfW == nullptr || cData == nullptr || !hasBoundLegacyLayoutSources())
        return false;
    try {
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return false;
        std::vector<dxfRW::DxfLayoutOutputLinks> links;
        links.reserve(cData->layouts.size());
        for (const DRW_Layout& layout : cData->layouts) {
            const auto source = std::find_if(cData->blockRecords.begin(),
                cData->blockRecords.end(), [&layout](const DRW_Block_Record& record) {
                    return record.handle == layout.paperSpaceBlockRecordHandle.ref;
                });
            if (source == cData->blockRecords.end()
                || context->ambiguousSourceHandles.count(layout.handle) != 0u)
                return false;
            const bool model = asciiIdentifierEquals(source->name, "*MODEL_SPACE");
            const bool paper = asciiIdentifierEquals(source->name, "*PAPER_SPACE");
            const std::string blockName = model ? "*Model_Space"
                : paper ? "*Paper_Space" : source->name;
            const std::uint32_t block = model ? DRW::DxfModelSpaceBlockRecordHandle
                : paper ? DRW::DxfPaperSpaceBlockRecordHandle
                : dxfW->getBlockRecordHandleToWrite(source->name);
            links.push_back({layout.name, blockName,
                             dxfW->remapHandle(layout.handle), block, layout.tabOrder});
        }
        result.swap(links);
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectLegacyLayoutBlockRecords(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    m_legacyLayoutBlocksInspected = false;
    std::vector<dxfRW::DxfLayoutOutputLinks> links;
    if (view.version != DRW::AC1015 || !legacyLayoutOutputLinks(links))
        return false;
    m_legacyLayoutBlocksInspected = dxfW->inspectDxfLayoutBlockRecords(view, links)
        && hasBoundLegacyLayoutSources();
    return m_legacyLayoutBlocksInspected;
}

bool dx_iface::inspectLegacyLayoutObjects(
        const dxfRW::DxfObjectsWriteView& view, bool debug) const noexcept {
    if (view.version != DRW::AC1015 || !m_legacyLayoutBlocksInspected)
        return false;
    try {
        std::vector<dxfRW::DxfLayoutOutputLinks> links;
        if (!legacyLayoutOutputLinks(links))
            return false;
        const DRW_Dictionary& root = cData->namedObjectDictionary;
        const auto entry = std::find_if(root.m_entries.begin(), root.m_entries.end(),
            [](const DRW_Dictionary::Entry& row) { return row.m_name == "ACAD_LAYOUT"; });
        if (entry == root.m_entries.end())
            return false;
        const auto dictionary = std::find_if(cData->dictionaries.begin(), cData->dictionaries.end(),
            [&entry](const DRW_Dictionary& row) { return row.handle == entry->m_handle; });
        if (dictionary == cData->dictionaries.end())
            return false;
        const auto role = [](const DRW_Dictionary::Entry& row, int hardOwner) {
            using Code = DRW_Dictionary::Entry::DxfHandleCode;
            return row.m_dxfHandleCode == Code::HardOwner ? 360
                : row.m_dxfHandleCode == Code::SoftOwner ? 350
                : hardOwner == 1 ? 360 : 350;
        };
        dxfRW::DxfLayoutObjectProfile profile;
        profile.dictionary = dxfW->remapHandle(dictionary->handle);
        profile.owner = dxfW->remapHandle(root.handle);
        profile.rootRole = role(*entry, root.hardOwner);
        profile.hardOwner = dictionary->hardOwner;
        profile.cloning = dictionary->cloning;
        profile.allowApplicationGroups = true;
        for (const auto& member : dictionary->m_entries)
            profile.entries.push_back({member.m_name, dxfW->remapHandle(member.m_handle),
                                       role(member, dictionary->hardOwner)});
        return dxfW->inspectDxfSourceLayoutObjects(view, profile, links)
            && inspectLegacyLayoutBodies(view, links, debug)
            && hasBoundLegacyLayoutSources();
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectLegacyLayoutBodies(
        const dxfRW::DxfObjectsWriteView& view,
        const std::vector<dxfRW::DxfLayoutOutputLinks>& links, bool debug) const noexcept {
    if (dxfW == nullptr || cData == nullptr || links.size() != cData->layouts.size())
        return false;
    try {
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return false;
        const auto mapHandle = [this, context](std::uint32_t source, std::uint32_t& output) {
            output = 0u;
            if (source == 0u)
                return true;
            if (source == DRW::NoHandle
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            output = dxfW->remapHandle(source);
            bool bound = output != source;
            for (const auto* aliases : {&context->sourceHandleToWrittenTableMap,
                                        &context->sourceHandleToWrittenObjectMap,
                                        &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end()) continue;
                if (bound && output != found->second) return false;
                output = found->second;
                bound = true;
            }
            return output != 0u && output != DRW::NoHandle;
        };
        std::map<std::uint32_t, const DRW_Layout*> expectedByHandle;
        std::map<std::uint32_t, std::uint32_t> blocksByLayout;
        std::map<std::uint32_t, const DRW_Dictionary*> expectedExtensions;
        std::map<std::uint32_t, const DRW_XRecord*> expectedXrecords;
        for (std::size_t i = 0u; i < links.size(); ++i) {
            std::uint32_t mapped = 0u;
            const DRW_Layout& source = cData->layouts[i];
            if (source.name != links[i].name || !mapHandle(source.handle, mapped)
                || mapped != links[i].layout
                || !dxfW->dxfWriteRecordHasIdentity(mapped, "LAYOUT", "OBJECTS")
                || !dxfW->dxfWriteRecordHasIdentity(links[i].blockRecord, "BLOCK_RECORD", "TABLES")
                || !blocksByLayout.emplace(mapped, links[i].blockRecord).second
                || !expectedByHandle.emplace(mapped, &source).second)
                return false;
            if (source.xDictHandle != 0u) {
                const auto extension = std::find_if(cData->dictionaries.begin(), cData->dictionaries.end(),
                    [&source](const DRW_Dictionary& row) { return row.handle == source.xDictHandle; });
                std::uint32_t emitted = 0u;
                if (extension == cData->dictionaries.end() || !mapHandle(source.xDictHandle, emitted)
                    || !expectedExtensions.emplace(emitted, &*extension).second)
                    return false;
                for (const auto& entry : extension->m_entries) {
                    const auto record = std::find_if(cData->xRecords.begin(), cData->xRecords.end(),
                        [&entry](const DRW_XRecord& row) { return row.handle == entry.m_handle; });
                    std::uint32_t target = 0u;
                    if (record == cData->xRecords.end() || !mapHandle(entry.m_handle, target)
                        || !dxfW->dxfWriteRecordHasIdentity(target, "XRECORD", "OBJECTS")
                        || !dxfW->dxfWriteRecordHasOwner(target, emitted)
                        || !expectedXrecords.emplace(target, &*record).second) return false;
                }
            }
        }
        std::set<std::uint32_t> seen, seenExtensions, seenXrecords;
        std::string_view selectedName;
        dx_standard_output::Decoder decoder(view);
        const bool inspected = decoder.good() && dx_standard_output::inspectSelected(view,
            [&expectedByHandle, &expectedExtensions, &expectedXrecords, &selectedName](std::string_view name, std::uint32_t handle) {
                selectedName = name;
                return expectedByHandle.count(handle) != 0u || expectedExtensions.count(handle) != 0u
                    || expectedXrecords.count(handle) != 0u;
            }, [&](const auto& shape, std::string_view body) {
                const auto xrecord = expectedXrecords.find(shape.handle);
                if (xrecord != expectedXrecords.end()) {
                    if (selectedName != "XRECORD" || !seenXrecords.insert(shape.handle).second)
                        return false;
                    return decoder.decodeRecord<DRW_XRecord>(body, [&](const DRW_XRecord& actual) {
                        std::vector<std::uint32_t> references;
                        return dx_standard_output::equal(*xrecord->second, actual, mapHandle, references);
                    });
                }
                const auto extension = expectedExtensions.find(shape.handle);
                if (extension != expectedExtensions.end()) {
                    if (selectedName != "DICTIONARY" || !seenExtensions.insert(shape.handle).second)
                        return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        std::vector<std::uint32_t> references;
                        return dx_standard_output::equal(*extension->second, actual, mapHandle, references);
                    });
                }
                const auto found = expectedByHandle.find(shape.handle);
                if (selectedName != "LAYOUT" || found == expectedByHandle.end()
                    || !seen.insert(shape.handle).second)
                    return false;
                return decoder.decodeRecord<DRW_Layout>(body, [&](const DRW_Layout& actual) {
                    const DRW_Layout& source = *found->second;
                    DRW_Layout expected = source;
                    std::uint32_t owner = 0u, dictionary = 0u;
                    if (!mapHandle(static_cast<std::uint32_t>(source.parentHandle), owner)
                        || !mapHandle(source.xDictHandle, dictionary)
                        || actual.handle != shape.handle || actual.parentHandle != owner
                        || actual.xDictHandle != dictionary || !actual.extData.empty()
                        || !dxfW->dxfWriteRecordHasIdentity(owner, "DICTIONARY", "OBJECTS")
                        || !dxfW->dxfWriteRecordHasOwner(shape.handle, owner)
                        || (dictionary != 0u
                            && (!dxfW->dxfWriteRecordHasIdentity(dictionary, "DICTIONARY", "OBJECTS")
                                || !dxfW->dxfWriteRecordHasOwner(dictionary, shape.handle)))
                        || source.viewportCount != 0 || !source.viewportHandles.empty()
                        || actual.viewportCount != 0 || !actual.viewportHandles.empty())
                        return false;
                    std::vector<std::uint32_t> reactors;
                    for (const auto handle : source.reactorHandles) {
                        std::uint32_t mapped = 0u;
                        if (!mapHandle(handle, mapped) || mapped == 0u
                            || dxfW->dxfWriteRecordHandleCount(mapped) != 1u) return false;
                        reactors.push_back(mapped);
                    }
                    if (actual.reactorHandles != reactors) return false;
                    unsigned reactorGroups = 0u, dictionaryGroups = 0u;
                    for (const auto& group : actual.appData) {
                        const auto name = dx_standard_output::appName(group);
                        if (name == "ACAD_REACTORS") {
                            if (++reactorGroups != 1u
                                || !dx_standard_output::reservedGroupExact(group, actual, true)) return false;
                        } else if (name == "ACAD_XDICTIONARY") {
                            if (++dictionaryGroups != 1u
                                || !dx_standard_output::reservedGroupExact(group, actual, false)) return false;
                        } else return false;
                    }
                    if (reactorGroups != (reactors.empty() ? 0u : 1u)
                        || dictionaryGroups != (dictionary == 0u ? 0u : 1u)) return false;
                    const auto normalize = [&mapHandle](const dwgHandle& input,
                                                       const dwgHandle& output,
                                                       dwgHandle& target) {
                        std::uint32_t mapped = 0u;
                        if (input.ref64 != input.ref || !mapHandle(input.ref, mapped)
                            || output.ref != mapped) return false;
                        target = output;
                        return true;
                    };
                    if (!normalize(source.plotViewHandle, actual.plotViewHandle, expected.plotViewHandle)
                        || !normalize(source.shadePlotHandle, actual.shadePlotHandle, expected.shadePlotHandle)
                        || !normalize(source.lastActiveViewportHandle, actual.lastActiveViewportHandle, expected.lastActiveViewportHandle)
                        || !normalize(source.baseUcsHandle, actual.baseUcsHandle, expected.baseUcsHandle)
                        || !normalize(source.namedUcsHandle, actual.namedUcsHandle, expected.namedUcsHandle))
                        return false;
                    const auto checkUcs = [this](std::uint32_t handle) {
                        return handle == 0u || dxfW->dxfWriteRecordHasIdentity(handle, "UCS", "TABLES");
                    };
                    if (!checkUcs(actual.baseUcsHandle.ref) || !checkUcs(actual.namedUcsHandle.ref))
                        return false;
                    const std::uint32_t viewport = actual.lastActiveViewportHandle.ref;
                    if (viewport != 0u) {
                        const bool model = source.name == "Model";
                        if (model ? !dxfW->dxfWriteRecordHasIdentity(viewport, "VPORT", "TABLES")
                                  : ((!dxfW->dxfWriteRecordHasIdentity(viewport, "VIEWPORT", "BLOCKS")
                                      && !dxfW->dxfWriteRecordHasIdentity(viewport, "VIEWPORT", "ENTITIES"))
                                     || !dxfW->dxfWriteRecordHasOwner(viewport, blocksByLayout.at(shape.handle))))
                            return false;
                    }
                    expected.paperSpaceBlockRecordHandle = actual.paperSpaceBlockRecordHandle;
                    expected.viewportCount = actual.viewportCount;
                    expected.viewportHandles = actual.viewportHandles;
                    return dxfLayout::Decoder::sameModel(expected, actual,
                        [](const DRW_TableEntry&, const DRW_TableEntry&) { return true; });
                });
            });
        const bool complete = inspected && seen.size() == expectedByHandle.size()
            && seenExtensions.size() == expectedExtensions.size()
            && seenXrecords.size() == expectedXrecords.size();
        if (!complete && debug)
            std::cerr << "legacy LAYOUT body output proof failed\n";
        return complete;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgLayoutBlockRecords(
        const dxfRW::DxfTablesWriteView& view, bool debug) noexcept {
    m_dwgLayoutBlocksInspected = false;
    if (m_dwgLayoutOutputSources.empty())
        return true;
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "LAYOUT DWG BLOCK_RECORD output proof failed: "
                      << stage << '\n';
        return false;
    };
    const DRW::Version expectedTargetVersion =
        m_dwgLayoutOutputSourceVersion == DRW::AC1015 && view.version == DRW::AC1015
            ? DRW::AC1015 : m_dwgLayoutOutputSourceVersion == DRW::AC1021
            ? DRW::AC1021 : DRW::AC1024;
    if (dxfW == nullptr || cData == nullptr
        || view.version != expectedTargetVersion
        || !hasUnchangedDwgLayoutOutputSources())
        return reject("source snapshot or output version");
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
        const auto blockRecordHandle = [this](const DRW_Block_Record& source) {
            if (asciiIdentifierEquals(source.name, "*MODEL_SPACE"))
                return DRW::DxfModelSpaceBlockRecordHandle;
            if (asciiIdentifierEquals(source.name, "*PAPER_SPACE"))
                return DRW::DxfPaperSpaceBlockRecordHandle;
            return dxfW->getBlockRecordHandleToWrite(source.name);
        };
        std::map<std::uint32_t, const DwgLayoutOutputSource*> expected;
        for (const auto& row : m_dwgLayoutOutputSources) {
            std::uint32_t emittedBlock =
                blockRecordHandle(row.second.blockRecord);
            std::uint32_t emittedLayout = 0u;
            const bool blockMapped = emittedBlock != 0u
                && emittedBlock != DRW::NoHandle;
            const bool layoutMapped = mapHandle(row.first, emittedLayout);
            const bool uniqueBlock = blockMapped
                && expected.emplace(emittedBlock, &row.second).second;
            // TABLES serializers do not publish BLOCK_RECORD rows into the
            // object-record identity ledger. The staged TABLES decoder below
            // supplies the identity proof for this family.
            const bool hasIdentity = uniqueBlock;
            if (row.first != row.second.model.handle
                || row.second.blockRecord.layoutHandle != row.first
                || !blockMapped || !layoutMapped || !uniqueBlock
                || !hasIdentity) {
                if (debug)
                    std::cerr << "LAYOUT BLOCK_RECORD proof detail: source="
                              << row.second.blockRecord.handle << " emitted="
                              << emittedBlock << " layout=" << row.first
                              << " emitted-layout=" << emittedLayout
                              << " map/block/lay/unique="
                              << blockMapped << '/' << layoutMapped << '/'
                              << uniqueBlock << '\n';
                return reject("BLOCK_RECORD identity/backlink preflight");
            }
            (void)emittedLayout;
        }
        std::set<std::uint32_t> seen;
        std::string_view selectedName;
        const char* stagedFailure = "selected TABLES records";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&expected, &selectedName](std::string_view name,
                                      std::uint32_t handle) {
                selectedName = name;
                return expected.count(handle) != 0u;
            },
            [&](const auto& shape, std::string_view body) {
                const auto source = expected.find(shape.handle);
                if (source == expected.end() || selectedName != "BLOCK_RECORD"
                    || !seen.insert(shape.handle).second) {
                    stagedFailure = "duplicate, unexpected, or misnamed BLOCK_RECORD";
                    return false;
                }
                std::uint32_t expectedLayout = 0u;
                if (!mapHandle(source->second->model.handle, expectedLayout))
                    return false;
                bool decodedRecord = false;
                bool matched = false;
                std::uint32_t actualLayout = 0u;
                std::uint32_t actualHandle = 0u;
                std::string actualName;
                const auto sameIdentifier = [](std::string_view lhs,
                                               std::string_view rhs) {
                    const auto upperAscii = [](char character) {
                        return character >= 'a' && character <= 'z'
                            ? static_cast<char>(character - 'a' + 'A')
                            : character;
                    };
                    return lhs.size() == rhs.size()
                        && std::equal(lhs.begin(), lhs.end(), rhs.begin(),
                            [&upperAscii](char left, char right) {
                                return upperAscii(left) == upperAscii(right);
                            });
                };
                dx_standard_output::Decoder decoder(view);
                const bool decoded = decoder.decodeBlockRecord(
                    body, [&](const DRW_Block_Record& actual) {
                        decodedRecord = true;
                        actualHandle = actual.handle;
                        actualName = actual.name;
                        actualLayout = actual.layoutHandle;
                        matched = actual.handle == shape.handle
                            && sameIdentifier(actual.name,
                                source->second->blockRecord.name)
                            && actual.layoutHandle == expectedLayout;
                        return matched;
                    });
                if (!decoded) {
                    if (debug)
                        std::cerr << "LAYOUT BLOCK_RECORD row detail: shape="
                                  << shape.handle << " decoded="
                                  << decodedRecord << " matched=" << matched
                                  << " source-name="
                                  << source->second->blockRecord.name
                                  << " expected-layout=" << expectedLayout
                                  << " actual-handle=" << actualHandle
                                  << " actual-name=" << actualName
                                  << " actual-layout=" << actualLayout
                                  << '\n';
                    stagedFailure = "BLOCK_RECORD typed row or reciprocal LAYOUT backlink";
                }
                return decoded;
            });
        if (!inspected || seen.size() != expected.size())
            return reject(stagedFailure);
        m_dwgLayoutBlocksInspected = true;
        return true;
    } catch (...) {
        return reject("exception during staged TABLES inspection");
    }
}

bool dx_iface::inspectDwgLayouts(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgLayoutsObjectsInspected = false;
    if (m_dwgLayoutOutputSources.empty())
        return true;
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "LAYOUT DWG OBJECTS output proof failed: " << stage
                      << '\n';
        return false;
    };
    const DRW::Version expectedTargetVersion =
        m_dwgLayoutOutputSourceVersion == DRW::AC1015 && view.version == DRW::AC1015
            ? DRW::AC1015 : m_dwgLayoutOutputSourceVersion == DRW::AC1021
            ? DRW::AC1021 : DRW::AC1024;
    if (dxfW == nullptr || cData == nullptr
        || view.version != expectedTargetVersion
        || !hasUnchangedDwgLayoutOutputSources()
        || !m_dwgLayoutBlocksInspected)
        return reject("source snapshot, TABLES proof, or output version");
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
        const auto mapLayoutHandle = [&mapHandle](
                const dwgHandle& source, const dwgHandle& actual,
                dwgHandle& expected) {
            std::uint32_t mapped = 0u;
            if (!mapHandle(source.ref, mapped) || actual.ref != mapped)
                return false;
            expected = actual;
            return true;
        };
        const auto blockRecordHandle = [this](const DRW_Block_Record& source) {
            if (asciiIdentifierEquals(source.name, "*MODEL_SPACE"))
                return DRW::DxfModelSpaceBlockRecordHandle;
            if (asciiIdentifierEquals(source.name, "*PAPER_SPACE"))
                return DRW::DxfPaperSpaceBlockRecordHandle;
            return dxfW->getBlockRecordHandleToWrite(source.name);
        };
        std::uint32_t emittedNod = 0u, emittedLayoutDictionary = 0u;
        if (!mapHandle(m_dwgLayoutOutputNodHandle, emittedNod)
            || !mapHandle(m_dwgLayoutOutputDictionary.handle,
                          emittedLayoutDictionary)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedLayoutDictionary, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(
                emittedLayoutDictionary, emittedNod)
            || !hasUnchangedDwgLayoutOutputSources())
            return reject("NOD/ACAD_LAYOUT dictionary emitted identity and owner");
        std::map<std::uint32_t, std::uint32_t> emittedNodDictionaries;
        std::set<std::uint32_t> uniqueEmittedNodDictionaries;
        for (const auto& row : m_dwgNodDictionaryOutputSources) {
            std::uint32_t emitted = 0u;
            if (!mapHandle(row.first, emitted)
                || emitted == emittedNod
                || !uniqueEmittedNodDictionaries.insert(emitted).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, emittedNod)
                || !emittedNodDictionaries.emplace(row.first, emitted).second)
                return reject("empty NOD child DICTIONARY emitted identity/owner");
        }
        if (m_dwgLayoutOutputNodComplete) {
            std::set<std::uint32_t> emittedTargets;
            for (const DRW_Dictionary::Entry& entry :
                 m_dwgLayoutOutputNod.m_entries) {
                const DRW_Dictionary* dictionary = nullptr;
                const DRW_DictionaryWithDefault* dictionaryWithDefault = nullptr;
                for (const DRW_Dictionary& candidate : cData->dictionaries) {
                    if (candidate.handle != entry.m_handle)
                        continue;
                    if (dictionary != nullptr)
                        return reject("duplicate complete NOD DICTIONARY target");
                    dictionary = &candidate;
                }
                for (const DRW_DictionaryWithDefault& candidate :
                     cData->dictionaryWithDefaults) {
                    if (candidate.handle != entry.m_handle)
                        continue;
                    if (dictionaryWithDefault != nullptr)
                        return reject("duplicate complete NOD DICTIONARYWDFLT target");
                    dictionaryWithDefault = &candidate;
                }
                std::uint32_t emitted = 0u;
                const bool isDictionary = dictionary != nullptr
                    && dictionaryWithDefault == nullptr
                    && dictionary->parentHandle == m_dwgLayoutOutputNodHandle;
                const bool isDictionaryWithDefault =
                    dictionaryWithDefault != nullptr && dictionary == nullptr
                    && dictionaryWithDefault->parentHandle
                        == m_dwgLayoutOutputNodHandle;
                const bool canonicalDefault = cData->sourceVersion == DRW::AC1015
                    && m_dwgDictionaryDefaultOutputSources.count(entry.m_handle) == 1u;
                const char* recordName = isDictionary ? "DICTIONARY"
                    : isDictionaryWithDefault
                        ? (canonicalDefault ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT")
                        : nullptr;
                if (recordName == nullptr || !mapHandle(entry.m_handle, emitted)
                    || emitted == emittedNod
                    || !emittedTargets.insert(emitted).second
                    || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emitted, recordName, "OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(emitted, emittedNod))
                    return reject("complete NOD target output identity/type/owner closure");
            }
        }

        const auto nodEntry = std::find_if(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT";
            });
        if (nodEntry == cData->namedObjectDictionary.m_entries.end()
            || nodEntry->m_name != m_dwgLayoutOutputNodEntry.m_name
            || nodEntry->m_handle
                != m_dwgLayoutOutputNodEntry.m_handle
            || nodEntry->m_dxfHandleCode
                != m_dwgLayoutOutputNodEntry.m_dxfHandleCode)
            return reject("NOD ACAD_LAYOUT source root entry");

        std::set<std::uint32_t> seenNod, seenRoot, seenLayouts;
        std::set<std::uint32_t> seenNodDictionaries;
        std::set<std::uint32_t> seenExtensions;
        std::set<std::uint32_t> seenXrecords;
        std::size_t expectedExtensionCount = 0u;
        std::size_t expectedXrecordCount = 0u;
        for (const auto& row : m_dwgLayoutOutputSources) {
            expectedExtensionCount +=
                row.second.extensionDictionary.handle != 0u ? 1u : 0u;
            expectedXrecordCount +=
                row.second.extensionXRecordHandles.size();
        }
        std::string_view selectedName;
        const char* stagedFailure = "selected OBJECTS records";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                selectedName = name;
                if (handle == emittedNod || handle == emittedLayoutDictionary)
                    return true;
                for (const auto& row : emittedNodDictionaries)
                    if (handle == row.second)
                        return true;
                for (const auto& row : m_dwgLayoutOutputSources) {
                    std::uint32_t emittedLayout = 0u;
                    std::uint32_t emittedExtension = 0u;
                    if (!mapHandle(row.first, emittedLayout)
                        || (row.second.extensionDictionary.handle != 0u
                            && !mapHandle(
                                row.second.extensionDictionary.handle,
                                emittedExtension)))
                        return false;
                    if (handle == emittedLayout
                        || (emittedExtension != 0u
                            && handle == emittedExtension))
                        return true;
                    for (const std::uint32_t sourceXrecord :
                         row.second.extensionXRecordHandles) {
                        std::uint32_t emittedXrecord = 0u;
                        if (!mapHandle(sourceXrecord, emittedXrecord))
                            return false;
                        if (handle == emittedXrecord)
                            return true;
                    }
                }
                return false;
            },
            [&](const auto& shape, std::string_view body) {
                if (shape.handle == emittedNod) {
                    if (selectedName != "DICTIONARY"
                        || !seenNod.insert(shape.handle).second) {
                        stagedFailure = "duplicate or misnamed NOD output";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            if (m_dwgLayoutOutputNodComplete) {
                                std::vector<std::uint32_t> references;
                                return dx_standard_output::equal(
                                    m_dwgLayoutOutputNod, actual, mapHandle,
                                    references);
                            }
                            const auto entry = std::find_if(
                                actual.m_entries.begin(), actual.m_entries.end(),
                                [](const DRW_Dictionary::Entry& item) {
                                    return item.m_name == "ACAD_LAYOUT";
                                });
                            const auto role =
                                m_dwgLayoutOutputNodEntry.m_dxfHandleCode
                                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                                ? (m_dwgLayoutOutputNodHardOwner
                                    ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                                    : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                                : m_dwgLayoutOutputNodEntry.m_dxfHandleCode;
                            if (actual.handle != emittedNod
                                || entry == actual.m_entries.end()
                                || entry->m_handle != emittedLayoutDictionary
                                || entry->m_dxfHandleCode != role
                                || std::count_if(actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [](const DRW_Dictionary::Entry& item) {
                                        return item.m_name == "ACAD_LAYOUT";
                                    }) != 1)
                                return false;
                            for (const auto& row :
                                 m_dwgNodDictionaryOutputSources) {
                                std::uint32_t emitted = 0u;
                                if (!mapHandle(row.first, emitted))
                                    return false;
                                const auto root = std::find_if(
                                    actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [&row](const DRW_Dictionary::Entry& item) {
                                        return item.m_name
                                            == row.second.nodEntry.m_name;
                                    });
                                const auto rootRole =
                                    row.second.nodEntry.m_dxfHandleCode
                                        == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                                    ? (m_dwgLayoutOutputNodHardOwner
                                        ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                                        : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                                    : row.second.nodEntry.m_dxfHandleCode;
                                if (root == actual.m_entries.end()
                                    || root->m_handle != emitted
                                    || root->m_dxfHandleCode != rootRole
                                    || std::count_if(actual.m_entries.begin(),
                                        actual.m_entries.end(),
                                        [&row](const DRW_Dictionary::Entry& item) {
                                            return item.m_name
                                                == row.second.nodEntry.m_name;
                                        }) != 1)
                                    return false;
                            }
                            return true;
                        });
                    if (!decoded)
                        stagedFailure = "NOD ACAD_LAYOUT/empty DICTIONARY keys and reference roles";
                    return decoded;
                }
                for (const auto& row : m_dwgNodDictionaryOutputSources) {
                    const auto emitted = emittedNodDictionaries.find(row.first);
                    if (emitted == emittedNodDictionaries.end()
                        || shape.handle != emitted->second)
                        continue;
                    if (selectedName != "DICTIONARY"
                        || !seenNodDictionaries.insert(shape.handle).second) {
                        stagedFailure = "duplicate or misnamed empty NOD child DICTIONARY";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::vector<std::uint32_t> references;
                            return actual.handle == emitted->second
                                && dx_standard_output::equal(
                                    row.second.model, actual, mapHandle,
                                    references);
                        });
                    if (!decoded)
                        stagedFailure = "empty NOD child DICTIONARY fields/references";
                    return decoded;
                }
                if (shape.handle == emittedLayoutDictionary) {
                    if (selectedName != "DICTIONARY"
                        || !seenRoot.insert(shape.handle).second) {
                        stagedFailure = "duplicate or misnamed ACAD_LAYOUT dictionary";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::vector<std::uint32_t> references;
                            return dx_standard_output::equal(
                                m_dwgLayoutOutputDictionary, actual,
                                mapHandle, references);
                        });
                    if (!decoded)
                        stagedFailure = "ACAD_LAYOUT dictionary fields, entries, or mapped roles";
                    return decoded;
                }
                const DwgLayoutOutputSource* selected = nullptr;
                bool extensionRecord = false;
                const DRW_XRecord* selectedXrecord = nullptr;
                for (const auto& row : m_dwgLayoutOutputSources) {
                    std::uint32_t emittedLayout = 0u;
                    std::uint32_t emittedExtension = 0u;
                    if (!mapHandle(row.first, emittedLayout)
                        || (row.second.extensionDictionary.handle != 0u
                            && !mapHandle(
                                row.second.extensionDictionary.handle,
                                emittedExtension)))
                        return false;
                    if (shape.handle == emittedLayout) {
                        selected = &row.second;
                        break;
                    }
                    if (emittedExtension != 0u
                        && shape.handle == emittedExtension) {
                        selected = &row.second;
                        extensionRecord = true;
                        break;
                    }
                    for (const std::uint32_t sourceXrecord :
                         row.second.extensionXRecordHandles) {
                        std::uint32_t emittedXrecord = 0u;
                        if (!mapHandle(sourceXrecord, emittedXrecord))
                            return false;
                        if (shape.handle != emittedXrecord)
                            continue;
                        for (const DRW_XRecord& frozen :
                             m_xrecordWriteSources) {
                            if (frozen.handle != sourceXrecord)
                                continue;
                            if (selectedXrecord != nullptr) {
                                stagedFailure = "duplicate LAYOUT extension XRECORD snapshot";
                                return false;
                            }
                            selectedXrecord = &frozen;
                        }
                        if (selectedXrecord == nullptr) {
                            stagedFailure = "missing LAYOUT extension XRECORD snapshot";
                            return false;
                        }
                        selected = &row.second;
                        break;
                    }
                    if (selected != nullptr)
                        break;
                }
                if (selected == nullptr) {
                    stagedFailure = "unselected LAYOUT or extension record";
                    return false;
                }
                if (extensionRecord) {
                    if (selectedName != "DICTIONARY"
                        || !seenExtensions.insert(shape.handle).second) {
                        stagedFailure = "duplicate or misnamed LAYOUT extension dictionary";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::vector<std::uint32_t> references;
                            return dx_standard_output::equal(
                                selected->extensionDictionary, actual,
                                mapHandle, references);
                        });
                    if (!decoded)
                        stagedFailure = "LAYOUT extension dictionary entries/roles";
                    return decoded;
                }
                if (selectedXrecord != nullptr) {
                    if (selectedName != "XRECORD"
                        || !seenXrecords.insert(shape.handle).second) {
                        stagedFailure = "duplicate or misnamed LAYOUT extension XRECORD";
                        return false;
                    }
                    if (m_xrecordWriteSourceOwner != cData
                        || !hasUnchangedXrecordWriteSources()) {
                        stagedFailure = "LAYOUT extension XRECORD immutable source snapshot";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_XRecord>(
                        body, [&](const DRW_XRecord& actual) {
                            std::vector<std::uint32_t> references;
                            return dx_standard_output::equal(
                                *selectedXrecord, actual, mapHandle,
                                references);
                        });
                    if (!decoded)
                        stagedFailure = "LAYOUT extension XRECORD body";
                    return decoded;
                }
                if (selectedName != "LAYOUT"
                    || !seenLayouts.insert(shape.handle).second) {
                    stagedFailure = "duplicate or misnamed LAYOUT record";
                    return false;
                }
                std::uint32_t emittedLayout = 0u, emittedParent = 0u;
                std::uint32_t emittedBlockRecord = 0u, emittedExtension = 0u;
                if (!mapHandle(selected->model.handle, emittedLayout)
                    || !mapHandle(static_cast<std::uint32_t>(
                        selected->model.parentHandle), emittedParent)
                    || !mapHandle(selected->extensionDictionary.handle,
                                  emittedExtension)
                    || (emittedBlockRecord =
                        blockRecordHandle(selected->blockRecord)) == 0u
                    || emittedBlockRecord == DRW::NoHandle
                    || emittedLayout != shape.handle
                    || (emittedExtension != 0u
                        && (!dxfW->dxfWriteRecordHasIdentity(
                                emittedExtension, "DICTIONARY", "OBJECTS")
                            || !dxfW->dxfWriteRecordHasOwner(
                                emittedExtension, emittedLayout)))) {
                    stagedFailure = "LAYOUT identity, BLOCK_RECORD backlink, or extension owner role";
                    return false;
                }
                for (const std::uint32_t handle : selected->model.viewportHandles) {
                    std::uint32_t emittedViewport = 0u;
                    if (!mapHandle(handle, emittedViewport)
                        || (!dxfW->dxfWriteRecordHasIdentity(
                                emittedViewport, "VIEWPORT", "BLOCKS")
                            && !dxfW->dxfWriteRecordHasIdentity(
                                emittedViewport, "VIEWPORT", "ENTITIES"))
                        || !dxfW->dxfWriteRecordHasOwner(
                            emittedViewport, emittedBlockRecord)) {
                        stagedFailure = "LAYOUT viewport-list member role";
                        return false;
                    }
                }
                std::uint32_t emittedLastActive = 0u;
                if (!mapHandle(
                        selected->model.lastActiveViewportHandle.ref,
                        emittedLastActive))
                    return false;
                if (emittedLastActive != 0u) {
                    const bool modelLastActive =
                        selected->model.name == "Model";
                    const bool lastActivePresent = modelLastActive
                        ? dxfW->dxfWriteRecordHasIdentity(
                            emittedLastActive, "VPORT", "TABLES")
                        : dxfW->dxfWriteRecordHasIdentity(
                            emittedLastActive, "VIEWPORT", "BLOCKS")
                          || dxfW->dxfWriteRecordHasIdentity(
                            emittedLastActive, "VIEWPORT", "ENTITIES");
                    if (!lastActivePresent) {
                        stagedFailure = "LAYOUT last-active VPORT/VIEWPORT role";
                        return false;
                    }
                }
                dx_standard_output::Decoder decoder(view);
                const bool decoded = decoder.decodeRecord<DRW_Layout>(
                    body, [&](const DRW_Layout& actual) {
                        DRW_Layout expected = selected->model;
                        expected.handle = actual.handle;
                        expected.parentHandle = emittedParent;
                        std::uint32_t emittedXDictionary = 0u;
                        if (!mapHandle(selected->model.xDictHandle,
                                       emittedXDictionary))
                            return false;
                        expected.xDictHandle = emittedXDictionary;
                        std::vector<std::uint32_t> reactors;
                        for (const std::uint32_t reactor :
                             selected->model.reactorHandles) {
                            std::uint32_t emitted = 0u;
                            if (!mapHandle(reactor, emitted))
                                return false;
                            reactors.push_back(emitted);
                        }
                        expected.reactorHandles = std::move(reactors);
                        expected.paperSpaceBlockRecordHandle =
                            actual.paperSpaceBlockRecordHandle;
                        if (actual.handle != emittedLayout
                            || actual.parentHandle != emittedParent
                            || actual.xDictHandle != emittedExtension
                            || actual.paperSpaceBlockRecordHandle.ref
                                != emittedBlockRecord)
                            return false;
                        if (!mapLayoutHandle(
                                selected->model.lastActiveViewportHandle,
                                actual.lastActiveViewportHandle,
                                expected.lastActiveViewportHandle)
                            || !mapLayoutHandle(
                                selected->model.plotViewHandle,
                                actual.plotViewHandle,
                                expected.plotViewHandle)
                            || !mapLayoutHandle(
                                selected->model.shadePlotHandle,
                                actual.shadePlotHandle,
                                expected.shadePlotHandle)
                            || !mapLayoutHandle(
                                selected->model.baseUcsHandle,
                                actual.baseUcsHandle,
                                expected.baseUcsHandle)
                            || !mapLayoutHandle(
                                selected->model.namedUcsHandle,
                                actual.namedUcsHandle,
                                expected.namedUcsHandle))
                            return false;
                        // DXF LAYOUT has no physical viewport-count/list
                        // fields. The same source list is proven above by
                        // unique emitted VIEWPORT identities and owners.
                        expected.viewportCount = actual.viewportCount;
                        expected.viewportHandles = actual.viewportHandles;
                        unsigned reactorGroups = 0u;
                        unsigned dictionaryGroups = 0u;
                        bool reservedGroupsMatch = true;
                        for (const auto& group : actual.appData) {
                            const std::string_view name =
                                dx_standard_output::appName(group);
                            if (name == "ACAD_REACTORS") {
                                ++reactorGroups;
                                reservedGroupsMatch = reservedGroupsMatch
                                    && dx_standard_output::reservedGroupExact(
                                        group, actual, true);
                            } else if (name == "ACAD_XDICTIONARY") {
                                ++dictionaryGroups;
                                reservedGroupsMatch = reservedGroupsMatch
                                    && dx_standard_output::reservedGroupExact(
                                        group, actual, false);
                            } else {
                                reservedGroupsMatch = false;
                            }
                        }
                        bool extendedDataMatches =
                            expected.extData.size() == actual.extData.size();
                        for (std::size_t index = 0u;
                             extendedDataMatches
                                 && index < expected.extData.size(); ++index) {
                            const auto* source = expected.extData[index];
                            const auto* output = actual.extData[index];
                            extendedDataMatches = (source == nullptr)
                                    == (output == nullptr)
                                && (source == nullptr
                                    || standardDwgVariantEqual(
                                        *source, *output, DRW::AC1024));
                        }
                        const bool common = actual.tType == expected.tType
                            && actual.handle == expected.handle
                            && actual.parentHandle == expected.parentHandle
                            && actual.name == expected.name
                            && actual.flags == expected.flags
                            && actual.xDictHandle == expected.xDictHandle
                            && actual.reactorHandles == expected.reactorHandles
                            // This flag belongs to the DWG common-object
                            // handle stream; DXF carries dictionary presence
                            // in ACAD_XDICTIONARY instead. The DXF decoder
                            // leaves this DWG-only field at its default.
                            && actual.extensionDictionaryFlag() == 0u
                            && !actual.hasDataStorageBinaryData()
                            && !actual.hasDwgCommonLinkTail()
                            && actual.pendingAppIdResolutions.empty()
                            && actual.pendingLayerRefResolutions.empty()
                            && reactorGroups
                                == (expected.reactorHandles.empty() ? 0u : 1u)
                            && dictionaryGroups
                                == (expected.xDictHandle == 0u ? 0u : 1u)
                            && reservedGroupsMatch && extendedDataMatches;
                        const bool fields = dxfLayout::Decoder::sameModel(
                            expected, actual,
                            [](const DRW_TableEntry&,
                               const DRW_TableEntry&) { return true; });
                        if (debug && (!common || !fields)) {
                            std::cerr << "LAYOUT body detail: common="
                                      << common << " fields=" << fields
                                      << " source="
                                      << selected->model.handle
                                      << " output=" << actual.handle
                                      << " app/eed=" << actual.appData.size()
                                      << '/' << actual.extData.size()
                                      << " xdict=" << expected.xDictHandle
                                      << '/' << actual.xDictHandle
                                      << " xflag="
                                      << static_cast<unsigned>(
                                             expected.extensionDictionaryFlag())
                                      << '/' << static_cast<unsigned>(
                                             actual.extensionDictionaryFlag())
                                      << " reactors="
                                      << expected.reactorHandles.size() << '/'
                                      << actual.reactorHandles.size()
                                      << " refs="
                                      << actual.paperSpaceBlockRecordHandle.ref
                                      << '/' << emittedBlockRecord
                                      << " core(type/handle/parent/name/flags/xdict/reactors/count/xflag/data/tail/pending/app/eed)="
                                      << (actual.tType == expected.tType) << '/'
                                      << (actual.handle == expected.handle) << '/'
                                      << (actual.parentHandle == expected.parentHandle) << '/'
                                      << (actual.name == expected.name) << '/'
                                      << (actual.flags == expected.flags) << '/'
                                      << (actual.xDictHandle == expected.xDictHandle) << '/'
                                      << (actual.reactorHandles == expected.reactorHandles) << '/'
                                      << (actual.reactorCount()
                                          == expected.reactorCount()) << '/'
                                      << (actual.extensionDictionaryFlag() == 0u) << '/'
                                      << !actual.hasDataStorageBinaryData() << '/'
                                      << !actual.hasDwgCommonLinkTail() << '/'
                                      << (actual.pendingAppIdResolutions.empty() && actual.pendingLayerRefResolutions.empty()) << '/'
                                      << reactorGroups << ':' << dictionaryGroups << ':' << reservedGroupsMatch << '/'
                                      << extendedDataMatches << '\n';
                            for (const auto& group : actual.appData)
                                std::cerr << "LAYOUT app-data group: name='"
                                          << dx_standard_output::appName(group)
                                          << "' fields=" << group.size() << '\n';
                        }
                        return common && fields;
                    });
                if (!decoded)
                    stagedFailure = "LAYOUT complete PlotSettings/Layout fields or mapped references";
                return decoded;
            });
        if (!inspected || seenNod.size() != 1u || seenRoot.size() != 1u
            || seenNodDictionaries.size()
                != m_dwgNodDictionaryOutputSources.size()
            || seenLayouts.size() != m_dwgLayoutOutputSources.size()
            || seenExtensions.size() != expectedExtensionCount
            || seenXrecords.size() != expectedXrecordCount)
            return reject(stagedFailure);
        for (const auto& row : m_dwgLayoutOutputSources) {
            std::uint32_t emittedLayout = 0u;
            std::uint32_t emittedExtension = 0u;
            if (!mapHandle(row.first, emittedLayout)
                || (row.second.extensionDictionary.handle != 0u
                    && !mapHandle(
                        row.second.extensionDictionary.handle,
                        emittedExtension)))
                return reject("LAYOUT output handle binding");
            if (emittedExtension != 0u
                && !dxfW->dxfWriteRecordHasOwner(
                    emittedExtension, emittedLayout))
                return reject("LAYOUT extension DICTIONARY owner closure");
            for (const std::uint32_t sourceXrecord :
                 row.second.extensionXRecordHandles) {
                std::uint32_t emittedXrecord = 0u;
                if (!mapHandle(sourceXrecord, emittedXrecord)
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emittedXrecord, "XRECORD", "OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(
                        emittedXrecord, emittedExtension))
                    return reject("LAYOUT extension XRECORD output identity/owner closure");
            }
        }
        if (!hasUnchangedDwgLayoutOutputSources())
            return reject("source changed during staged OBJECTS inspection");
        for (const auto& row : m_dwgLayoutOutputSources)
            if (!recordOpaqueDwgOutputQualification(row.first))
                return reject("LAYOUT source callback identity qualification staging");
        m_dwgLayoutsObjectsInspected = true;
        return true;
    } catch (...) {
        m_dwgLayoutsObjectsInspected = false;
        return reject("exception during staged OBJECTS inspection");
    }
}

// Precharge the number of source elements and every byte that the selected
// string comparisons could visit on each pass. Work remains unchanged on
// failure; count admission precedes the sizing traversal itself.
bool dx_iface::chargeMlineComparisonWork(const std::vector<DRW_MLineElement>& elements,
        std::size_t passes,std::size_t& work,std::size_t limit) noexcept {
    if (work>limit) return false;
    if (!passes) return true;
    const std::size_t perPassLimit=(limit-work)/passes;
    std::size_t perPass=elements.size();
    if (perPass>perPassLimit) return false;
    for (const auto& element:elements) {
        for (const auto* text:{&element.colorName,&element.colorBookName,&element.linetype}) {
            if (text->size()>perPassLimit-perPass) return false;
            perPass+=text->size();
        }
    }
    work+=perPass*passes;
    return true;
}

bool dx_iface::prepareDxfMLineStyles(DRW::Version version,bool binary,
        DRW::DxfTextWritePolicy policy) noexcept {
    m_dxfMLineStyles.clear();m_dxfMLineStyleState={};m_dxfMLineStylesInspected=false;
    m_dxfMLineLinetypes.clear();m_dxfMLineAppIds.clear();m_dxfMLineLinetypesInspected=false;m_dxfMLineLinetypeCount=0u;
    m_mlineStyleNamesToWrite.clear();m_dxfMLineConsumers.clear();m_dxfMLineConsumerInspected=0u;
    if (!cData) return false;
    if (cData->sourceFormat!=dx_source_format::DXF || m_extensionMLineStyleHandles.empty()) return true;
    try {
        std::size_t bytes=0u,removalWork=0u;
        if (!prepareDxfNamedResourceState(m_dxfMLineStyleState,version,binary,bytes)) return false;
        const std::unordered_set<std::uint32_t> handles(m_extensionMLineStyleHandles.begin(),m_extensionMLineStyleHandles.end());
        if (handles.size()!=m_extensionMLineStyleHandles.size()) return false;
        std::unordered_map<std::uint32_t,const DRW_RawDxfObject*> raws;
        for (const auto& raw:cData->rawNamedResourceObjects) if (handles.count(raw.handle))
            if (!raws.emplace(raw.handle,&raw).second) return false;
        // The snapshot allowance covers this borrowed-entry index as well as
        // retained dictionaries. Join once; a common style dictionary can
        // contain the entire resource set.
        std::unordered_multimap<std::uint64_t,const DRW_Dictionary::Entry*> names;
        for (const auto& dictionary:m_dxfMLineStyleState.dictionaries)
            for (const auto& entry:dictionary.second.m_entries) if (handles.count(entry.m_handle))
                names.emplace((static_cast<std::uint64_t>(dictionary.first)<<32u)|entry.m_handle,&entry);
        const auto structural=structuralSourceReport(*cData);
        std::unordered_map<std::uint32_t,std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralAudit>> origins;
        const auto rootBound=[&](const DRW_Dictionary& originalOwner,const DRW_Dictionary& requestedOwner) {
            if (!m_dxfMLineStyleState.nodPresent
                || !validateNamedObjectRootForExport(*cData,"ACAD_MLINESTYLE",true)) return false;
            const auto handle=cData->namedObjectDictionary.handle;
            const auto requested=m_dxfMLineStyleState.dictionaries.find(handle);
            const auto found=cData->m_tableDxfSource.structuralAudits.find(handle);
            if (requested==m_dxfMLineStyleState.dictionaries.end() || found==cData->m_tableDxfSource.structuralAudits.end()
                || !found->second || !found->second->originBound || !found->second->bodyMatched || !found->second->stateComplete
                || !found->second->input || found->second->input->kind!=dxfRW::DxfStructuralSourceView::Kind::RootDictionary) return false;
            const auto* original=dynamic_cast<const DRW_Dictionary*>(found->second->input->model.get());
            if (!original || original->handle!=handle || original->parentHandle || requested->second.parentHandle
                || originalOwner.parentHandle!=handle || requestedOwner.parentHandle!=handle
                || !original->hasCompleteDxfEntries() || !requested->second.hasCompleteDxfEntries()) return false;
            const auto entry=[&](const DRW_Dictionary& root)->const DRW_Dictionary::Entry* {
                const DRW_Dictionary::Entry* selected=nullptr;unsigned targets=0u;
                for (const auto& item:root.m_entries) {
                    if (item.m_handle==originalOwner.handle) ++targets;
                    if (layoutSymbolKey(item.m_name)=="ACAD_MLINESTYLE") {
                        if (selected) return nullptr;
                        selected=&item;
                    }
                }
                return selected && targets==1u && selected->m_handle==originalOwner.handle?selected:nullptr;
            };
            const auto* before=entry(*original);const auto* after=entry(requested->second);
            return before && after && before->m_name==after->m_name && before->m_handle==after->m_handle
                && before->m_dxfHandleCode==after->m_dxfHandleCode;
        };
        for (const auto& value:cData->mLineStyles) {
            if (!handles.count(value.handle)) continue;
            const auto found=raws.find(value.handle);const auto baseline=cData->m_mlineStyleBodyBaselines.find(value.handle);
            if (found==raws.end() || baseline==cData->m_mlineStyleBodyBaselines.end() || !baseline->second) return false;
            const auto& raw=*found->second;const auto& context=*baseline->second;
            std::size_t retained=0u,typed=0u,items=0u,originalBytes=0u;
            if (!estimateRawDxfObjectBytes(raw,retained) || !estimateMLineStyleTypedBytes(value,typed,items)
                || !estimateRawDxfObjectBytes(context,originalBytes)
                || !chargeNamedResourceBytes(bytes,retained) || !chargeNamedResourceBytes(bytes,typed)
                || !chargeNamedResourceBytes(bytes,originalBytes)) return false;
            if (!asciiIdentifierEquals(raw.name,"MLINESTYLE") || raw.m_version!=version
                || context.handle!=raw.handle || context.m_version!=raw.m_version
                || context.hasRawValues!=raw.hasRawValues
                || (raw.hasRawValues && raw.rawValues.size()!=raw.groups.size())) return false;
            DRW_TextCodec sourceCodec;sourceCodec.setVersion(version,true);
            if (sourceCodec.getVersion()!=static_cast<int>(context.codecVersion)) return false;
            DRW_MLineStyle original,parsed;MlineSlots oldSlots,slots;std::size_t oldInsertion=0u,insertion=0u;
            std::vector<std::size_t> textSlots;
            if (!decodeMlineBody(context,context,original,oldSlots,oldInsertion)
                || !decodeMlineBody(raw,context,parsed,slots,insertion,&textSlots)
                || !standardDwgCommonEqual(value,parsed,version,false)
                || parsed.name!=original.name) return false;
            const bool append=version>=DRW::AC1021 && context.m_version==version
                && !original.elements.empty() && original.elements.size()<UINT8_MAX
                && value.elements.size()>original.elements.size()
                && value.elements.size()<=UINT8_MAX;
            const bool remove=version>=DRW::AC1021 && context.m_version==version
                && original.elements.size()>=2u && original.elements.size()<=UINT8_MAX
                && !value.elements.empty() && value.elements.size()<original.elements.size();
            std::array<std::size_t,UINT8_MAX> survivorIndices{};
            if (append) {
                // Charge the prefix snapshot, expanded projection and all
                // generated fields and spellings before allocating them.
                const std::size_t addedCount=value.elements.size()-original.elements.size();
                std::size_t extra=0u;
                if (!addAssociativeSlotBytes(addedCount,12u*sizeof(DRW_Variant)
                        +6u*sizeof(UTF8STRING)+256u,extra)) return false;
                for (std::size_t i=original.elements.size();i<value.elements.size();++i)
                    for (unsigned copy=0u;copy<4u;++copy)
                        if (!addStringPayloadBytes(value.elements[i].linetype,extra)) return false;
                if (!chargeNamedResourceBytes(bytes,typed)
                    || !chargeNamedResourceBytes(bytes,typed)
                    || !chargeNamedResourceBytes(bytes,extra)) return false;
                DRW_MLineStyle prefix=value;
                prefix.elements.resize(original.elements.size());
                bool originalReactor=false,rawReactor=false;
                if (!mlineFieldsEqual(prefix,original,false,false,false,false,false,false)
                    || parsed.elements.size()!=original.elements.size()
                    || !mlineRetargetCoreBody(context,originalReactor)
                    || !mlineRetargetCoreBody(raw,rawReactor) || originalReactor!=rawReactor) return false;
                for (std::size_t i=original.elements.size();i<value.elements.size();++i) {
                    const auto& added=value.elements[i];
                    if (!std::isfinite(added.offset) || added.color<0 || added.color>256
                        || added.color24!=-1 || added.colorMethod || added.colorFlags
                        || !added.colorName.empty() || !added.colorBookName.empty() || added.colorDwgIndex
                        || added.linetypeIndex!=-1 || added.linetypeHandle
                        || added.linetype.empty() || !DRW_TextCodec::isUtf8ScalarText(added.linetype)) return false;
                }
            } else if (remove) {
                // Reuse exact matching first. A changed survivor must retain
                // at least two of offset, ACI and LTYPE, plus every other
                // field, with exactly one original across the anchor union.
                std::size_t originalTyped=0u,originalItems=0u;
                if (!chargeMlineComparisonWork(original.elements,2u,removalWork,kMaxAdapterBasicTableItems)
                    || !estimateMLineStyleTypedBytes(original,originalTyped,originalItems)
                    || !chargeNamedResourceBytes(bytes,originalBytes)
                    || !chargeNamedResourceBytes(bytes,retained)
                    || !chargeNamedResourceBytes(bytes,retained)
                    || !chargeNamedResourceBytes(bytes,originalTyped)
                    || !chargeNamedResourceBytes(bytes,originalTyped)) return false;
                // Compare the non-element carrier exactly as before; element
                // identity is established by the unique ordered embedding.
                DRW_MLineStyle shape=original;shape.elements=value.elements;
                if (!mlineFieldsEqual(value,shape,false,false,false,true,true,true)) return false;
                const auto sameNonEditable=[](const DRW_MLineElement& a,const DRW_MLineElement& b) {
                    return a.color24==b.color24 && a.colorMethod==b.colorMethod && a.colorFlags==b.colorFlags
                        && a.colorName==b.colorName && a.colorBookName==b.colorBookName
                        && a.colorDwgIndex==b.colorDwgIndex
                        && a.linetypeIndex==b.linetypeIndex && a.linetypeHandle==b.linetypeHandle;
                };
                const auto sameAnchor=[&](const DRW_MLineElement& a,const DRW_MLineElement& b) {
                    return retainedDoubleEqual(a.offset,b.offset) && a.linetype==b.linetype && sameNonEditable(a,b);
                };
                const auto sameElement=[&](const DRW_MLineElement& a,const DRW_MLineElement& b) {
                    return a.color==b.color && sameAnchor(a,b);
                };
                const auto exactSubsequence=[&]() {
                    std::size_t cursor=0u;
                    for (std::size_t i=0u;i<value.elements.size();++i) {
                        while (cursor<original.elements.size() && !sameElement(original.elements[cursor],value.elements[i])) ++cursor;
                        if (cursor==original.elements.size()) return false;
                        survivorIndices[i]=cursor++;
                    }
                    cursor=original.elements.size();
                    for (std::size_t i=value.elements.size();i>0u;--i) {
                        while (cursor>0u && !sameElement(original.elements[cursor-1u],value.elements[i-1u])) --cursor;
                        if (!cursor || cursor-1u!=survivorIndices[i-1u]) return false;
                        --cursor;
                    }
                    return true;
                };
                if (!exactSubsequence()) {
                    // The fallback compares each survivor to every original;
                    // bound its complete byte-sensitive cross-product first.
                    if (!chargeMlineComparisonWork(original.elements,value.elements.size(),
                            removalWork,kMaxAdapterBasicTableItems)) return false;
                    // Prefer candidates with at least two unchanged anchors.
                    // Only when no such candidate exists may one unchanged
                    // LTYPE identify the source tuple, and that single-anchor
                    // candidate must be unique. This admits the selected
                    // unique retained-LTYPE profile without expanding
                    // offset-only or ACI-only authority.
                    std::size_t previous=0u;
                    for (std::size_t i=0u;i<value.elements.size();++i) {
                        const auto& survivor=value.elements[i];
                        std::size_t strongMatches=0u,strongIndex=0u,weakMatches=0u,weakIndex=0u;
                        for (std::size_t j=0u;j<original.elements.size();++j) {
                            const auto& source=original.elements[j];
                            const bool sameOffset=retainedDoubleEqual(source.offset,survivor.offset);
                            const bool sameColor=source.color==survivor.color;
                            const bool sameLinetype=source.linetype==survivor.linetype;
                            const unsigned anchors=static_cast<unsigned>(sameOffset)
                                +static_cast<unsigned>(sameColor)+static_cast<unsigned>(sameLinetype);
                            if (!anchors||!sameNonEditable(source,survivor)) continue;
                            if (anchors>=2u) {++strongMatches;strongIndex=j;}
                            else if (sameLinetype) {++weakMatches;weakIndex=j;}
                        }
                        const std::size_t matched=strongMatches?strongMatches:weakMatches;
                        const std::size_t index=strongMatches?strongIndex:weakIndex;
                        if (matched!=1u || (i && index<=previous) || !std::isfinite(survivor.offset)) return false;
                        if ((survivor.color!=original.elements[index].color
                                || !retainedDoubleEqual(survivor.offset,original.elements[index].offset))
                            && (survivor.color<0 || survivor.color>256)) return false;
                        survivorIndices[i]=index;previous=index;
                    }
                }
                // The source-name comparisons and validation of requested
                // names each need a byte-sensitive linear precharge in
                // addition to the anchor matching work. Stage both charges
                // so failure leaves the accumulated counter unchanged.
                std::size_t referenceWork=removalWork;
                if (!chargeMlineComparisonWork(original.elements,1u,referenceWork,kMaxAdapterBasicTableItems)
                    || !chargeMlineComparisonWork(value.elements,1u,referenceWork,kMaxAdapterBasicTableItems)) return false;
                removalWork=referenceWork;
                // A changed reference is copied to the semantic projection,
                // the encoded field, and the staged output (including ASCII
                // spelling). Charge those copies before allocating them.
                std::size_t changedReferences=0u,referenceBytes=0u;
                for (std::size_t i=0u;i<value.elements.size();++i) {
                    const auto& next=value.elements[i].linetype;
                    const auto& old=original.elements[survivorIndices[i]].linetype;
                    if (next==old) continue;
                    if (next.empty() || !DRW_TextCodec::isUtf8ScalarText(next)) return false;
                    ++changedReferences;
                    // A modern strict DXF spelling may expand one input byte
                    // to seven (for example CIF quoting). Account for encoded
                    // temporaries, writer/group copies, output and spelling,
                    // projection and decode staging before allocating them.
                    for (unsigned copy=0u;copy<8u;++copy)
                        if (!addAssociativeSlotBytes(next.size(),7u,referenceBytes)
                            || !addAssociativeRetainedBytes(1u,referenceBytes)) return false;
                }
                if (!addAssociativeSlotBytes(changedReferences,3u*sizeof(DRW_Variant)+2u*sizeof(UTF8STRING),referenceBytes)
                    || !chargeNamedResourceBytes(bytes,referenceBytes)) return false;
                bool originalReactor=false,rawReactor=false;
                std::array<std::array<std::size_t,3>,UINT8_MAX> before{},current{};
                std::size_t beforeCount=0u,currentCount=0u;
                if (parsed.elements.size()!=original.elements.size()
                    || !mlineRetargetCoreBody(context,originalReactor)
                    || !mlineRetargetCoreBody(raw,rawReactor) || originalReactor!=rawReactor
                    || !mlineRemovalTuples(context,original.elements.size(),before,beforeCount)
                    || !mlineRemovalTuples(raw,original.elements.size(),current,currentCount)
                    || (context.hasRawValues && context.rawValues.size()!=context.groups.size())) return false;
                for (std::size_t i=0u;i<original.elements.size();++i) for (std::size_t j=0u;j<before[i].size();++j) {
                    if (!retainedVariantEqual(context.groups[before[i][j]],raw.groups[current[i][j]])
                        || (raw.hasRawValues && context.rawValues[before[i][j]]!=raw.rawValues[current[i][j]])) return false;
                }
            } else if (!mlineFieldsEqual(value,original,false,false,false,false,false,false)) return false;
            // Reconcile DXF names below; DWG index/handle mirrors retain their
            // original meaning and cannot authorize a DXF reference edit.
            if (parsed.elements.size()==original.elements.size()) {
                for (std::size_t i=0u;i<parsed.elements.size();++i)
                    if (parsed.elements[i].linetypeIndex!=original.elements[i].linetypeIndex
                        || parsed.elements[i].linetypeHandle!=original.elements[i].linetypeHandle) return false;
            } else return false;
            const auto owner=m_dxfMLineStyleState.dictionaries.find(raw.parentHandle);
            if (owner==m_dxfMLineStyleState.dictionaries.end()) return false;
            const auto key=(static_cast<std::uint64_t>(raw.parentHandle)<<32u)|value.handle;
            const auto range=names.equal_range(key);
            if (range.first==range.second) return false;
            const auto audit=cData->m_tableDxfSource.structuralAudits.find(raw.parentHandle);
            std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralAudit> dictionaryOrigin;
            if (structural.namespaceReady && audit!=cData->m_tableDxfSource.structuralAudits.end()
                && structural.state!=StructuralSourceState::ContextMismatch && structural.state!=StructuralSourceState::CaptureFailed) {
                dictionaryOrigin=audit->second;
                if (!dictionaryOrigin || !dictionaryOrigin->originBound || !dictionaryOrigin->bodyMatched
                    || !dictionaryOrigin->stateComplete || !dictionaryOrigin->input || !dictionaryOrigin->input->model) return false;
                const auto* originalDictionary=dynamic_cast<const DRW_Dictionary*>(dictionaryOrigin->input->model.get());
                if (!originalDictionary || std::next(range.first)!=range.second) return false;
                if (!origins.count(raw.parentHandle)) {
                    if (!rootBound(*originalDictionary,owner->second)
                        || !mlineDictionaryKeysEqual(*originalDictionary,owner->second,handles,version)) return false;
                    origins.emplace(raw.parentHandle,dictionaryOrigin);
                }
            } else {
                // Preserve the established transport route for profiles whose
                // original dictionary origin is not yet qualified. It cannot
                // authorize a renamed key or a stale redundant body name.
                const auto name=layoutSymbolKey(original.name);
                for (auto entry=range.first;entry!=range.second;++entry)
                    if (layoutSymbolKey(entry->second->m_name)!=name) return false;
            }
            if ((append || remove) && !dictionaryOrigin) return false;
            const auto effective=range.first->second->m_name;
            if (!m_mlineStyleNamesToWrite.emplace(value.handle,effective).second) return false;
            UTF8STRING text;
            if (value.description!=original.description && parsed.description!=original.description
                && value.description!=parsed.description) return false;
            text=value.description!=original.description ? value.description : parsed.description;
            // Count Unicode scalar starts; BodyWriter below validates UTF-8.
            // This is the documented255-character description boundary, not
            // a limit on encoded CIF/codepage byte length or a memory claim.
            if (std::count_if(text.begin(),text.end(),[](unsigned char c){return (c&0xC0u)!=0x80u;})>255) return false;
            DxfMLineStyleSource source;source.model=value;source.projection=parsed;source.dictionaryOrigin=std::move(dictionaryOrigin);
            source.countChanged=append || remove;
            auto& target=source.projection;
            target.description=text;
            const auto choose=[](const auto& old,const auto& typed,const auto& rawValue,auto& result,const auto& equal) {
                const bool typedEdit=!equal(old,typed),rawEdit=!equal(old,rawValue);
                if (typedEdit && rawEdit && !equal(typed,rawValue)) return false;
                result=typedEdit ? typed : rawValue;return true;
            };
            if (!mlineFlagInRange(value.flags)
                || !choose(original.flags,value.flags,parsed.flags,target.flags,mlineFlagBitsEqual)
                || !choose(original.fillColor,value.fillColor,parsed.fillColor,target.fillColor,[](int a,int b){return a==b;})
                || !choose(original.startAngle,value.startAngle,parsed.startAngle,target.startAngle,retainedDoubleEqual)
                || !choose(original.endAngle,value.endAngle,parsed.endAngle,target.endAngle,retainedDoubleEqual)
                || target.fillColor<0 || target.fillColor>256
                || !std::isfinite(target.startAngle) || !std::isfinite(target.endAngle)) return false;
            // Removal already proves both raw tuples and the surviving typed
            // tuple unchanged; neither original element needs reconciliation.
            const std::size_t reconciledElements=remove?0u:target.elements.size();
            for (std::size_t i=0u;i<reconciledElements;++i) {
                // Earlier source/target routes retain their existing raw-only
                // behavior until typed offset authority is qualified there.
                if ((version<DRW::AC1021 || context.m_version<DRW::AC1021)
                    && !retainedDoubleEqual(value.elements[i].offset,original.elements[i].offset)) return false;
                if (!std::isfinite(value.elements[i].offset)
                    || !choose(original.elements[i].offset,value.elements[i].offset,parsed.elements[i].offset,
                        target.elements[i].offset,retainedDoubleEqual)
                    || !std::isfinite(target.elements[i].offset)) return false;
                const int old=original.elements[i].color,typedColor=value.elements[i].color,rawColor=parsed.elements[i].color;
                const bool edited=typedColor!=old || rawColor!=old;
                if (!choose(old,typedColor,rawColor,target.elements[i].color,[](int a,int b){return a==b;})
                    || (edited && (target.elements[i].color<0 || target.elements[i].color>256))) return false;
                if (!choose(original.elements[i].linetype,value.elements[i].linetype,parsed.elements[i].linetype,
                        target.elements[i].linetype,[](const auto& a,const auto& b){return a==b;})) return false;
                const bool referenceEdit=target.elements[i].linetype!=original.elements[i].linetype;
                if (referenceEdit && (target.elements[i].linetype.empty()
                    || !DRW_TextCodec::isUtf8ScalarText(target.elements[i].linetype))) return false;
                source.referencesChanged=source.referencesChanged || referenceEdit;
            }
            source.raw=raw;source.output=raw;source.baseline=baseline->second;
            // Consumer safety follows the value that will be emitted, even
            // when the change came only from the typed model.
            for (std::size_t i=0u;i<target.elements.size();++i)
                source.geometryChanged=source.geometryChanged || !retainedDoubleEqual(target.elements[i].offset,original.elements[i].offset);
            source.geometryChanged=source.geometryChanged
                || !retainedDoubleEqual(target.startAngle,original.startAngle)
                || !retainedDoubleEqual(target.endAngle,original.endAngle);
            if (append || remove) {source.geometryChanged=true;source.referencesChanged=true;}
            const auto sourcePage=version>=DRW::AC1021 ? std::string_view("UTF-8") : std::string_view(context.codePage);
            const bool pageChanged=sourcePage!=m_dxfMLineStyleState.codePage;
            if (pageChanged) for (std::size_t i=0u;i<raw.groups.size();++i) {
                const auto& field=raw.groups[i];
                if (i!=slots[1] && !std::binary_search(textSlots.begin(),textSlots.end(),i)
                    && field.type()==DRW_Variant::STRING && field.content.s)
                    for (unsigned char c:*field.content.s) if (c>=128u) return false;
            }
            dx_material_body::BodyWriter encoded(binary,version,m_dxfMLineStyleState.codePage);
            const auto bits=static_cast<std::uint16_t>(target.flags);
            const int wireFlags=binary && bits>INT16_MAX ? static_cast<int>(bits)-65536 : target.flags;
            if (!encoded.writeInt16(70,wireFlags) || !encoded.writeUtf8String(3,text)
                || !encoded.writeInt16(62,target.fillColor) || !encoded.writeDouble(51,target.startAngle)
                || !encoded.writeDouble(52,target.endAngle) || encoded.groups.size()!=slots.size()) return false;
            const bool sourceBinary=!context.hasRawValues;
            const std::array<bool,5> edits{{!mlineFlagBitsEqual(target.flags,parsed.flags)
                    || (binary && slots[0]!=noScaleSlot && raw.groups[slots[0]].i_val()>INT16_MAX),
                text!=parsed.description || ((sourceBinary!=binary || pageChanged) && slots[1]!=noScaleSlot),
                target.fillColor!=parsed.fillColor,
                !retainedDoubleEqual(target.startAngle,parsed.startAngle),
                !retainedDoubleEqual(target.endAngle,parsed.endAngle)}};
            const auto replace=[&](std::size_t index,const DRW_Variant& field) {
                source.output.groups[index]=field;
                if (source.output.hasRawValues && !binary) {
                    std::string spelling;if (!dx_material_body::spelling(field,spelling)) return false;
                    source.output.rawValues.at(index)=std::move(spelling);
                }
                return true;
            };
            std::vector<DRW_Variant> added;
            for (std::size_t role=0u;role<slots.size();++role) if (edits[role]) {
                if (slots[role]!=noScaleSlot) {
                    if (!replace(slots[role],encoded.groups[role])) return false;
                } else {
                    added.push_back(encoded.groups[role]);
                }
            }
            if (!added.empty()) {
                source.output.groups.insert(source.output.groups.begin()+insertion,added.begin(),added.end());
                if (source.output.hasRawValues && !binary) {
                    std::vector<std::string> spellings;
                    for (const auto& field:added) {
                        std::string spelling;if (!dx_material_body::spelling(field,spelling)) return false;
                        spellings.push_back(std::move(spelling));
                    }
                    source.output.rawValues.insert(source.output.rawValues.begin()+insertion,spellings.begin(),spellings.end());
                }
            }
            // Scalar insertion can move a late header or every element. Bind
            // semantic edits to the final owning indices, never all groups
            // with the same code in application/extension payloads.
            DRW_RawDxfObject selected;MlineSlots finalSlots;MlineElementSlots elementColors,elementOffsets;std::size_t finalInsertion=0u;
            if (!mlineBodyFields(source.output,selected,finalSlots,finalInsertion,&textSlots,&elementColors,&elementOffsets)) return false;
            for (std::size_t i=0u;i<target.elements.size();++i) {
                if (elementColors[i]==noScaleSlot || elementOffsets[i]==noScaleSlot) return false;
                if (!retainedDoubleEqual(target.elements[i].offset,parsed.elements[i].offset)
                    && (!encoded.writeDouble(49,target.elements[i].offset)
                        || !replace(elementOffsets[i],encoded.groups.back()))) return false;
                if (target.elements[i].color!=parsed.elements[i].color
                    && (!encoded.writeInt16(62,target.elements[i].color)
                        || !replace(elementColors[i],encoded.groups.back()))) return false;
            }
            const auto transcode=[&](std::size_t index,const UTF8STRING& semantic,bool changed) {
                const auto& field=source.output.groups[index];
                if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
                const bool strictLegacy=policy==DRW::DxfTextWritePolicy::RequireLossless && version<DRW::AC1021;
                const auto highBytes=[](const DRW_Variant& value) {
                    return std::any_of(value.content.s->begin(),value.content.s->end(),[](unsigned char c){return c>=128u;});
                };
                if (changed || (strictLegacy && highBytes(field))) {
                    if (!encoded.writeUtf8String(field.code(),semantic)
                        || !replace(index,encoded.groups.back())) return false;
                }
                if (strictLegacy && highBytes(source.output.groups[index]))
                    source.stringOverrides.emplace_back(index,semantic);
                return true;
            };
            if (finalSlots[1]!=noScaleSlot && !transcode(finalSlots[1],text,false)) return false;
            std::size_t element=0u;
            for (const auto index:textSlots) {
                const bool nameField=source.output.groups[index].code()==2;
                if (!nameField && element>=target.elements.size()) return false;
                const auto& semantic=nameField ? target.name : target.elements[element].linetype;
                const bool referenceEdit=!nameField && semantic!=parsed.elements[element].linetype;
                if (!transcode(index,semantic,referenceEdit || sourceBinary!=binary || pageChanged)) return false;
                if (!nameField) ++element;
            }
            if (element!=target.elements.size()) return false;
            if (append) {
                // Core-body admission above excludes ambiguous application or
                // extension payloads. Insert complete tuples immediately
                // after the final element's owning group 6, keeping raw ASCII
                // spellings aligned with their semantic fields.
                std::size_t countIndex=noScaleSlot,lastType=noScaleSlot;
                for (std::size_t i=0u;i<source.output.groups.size();++i) {
                    if (source.output.groups[i].code()==71) {
                        if (countIndex!=noScaleSlot) return false;
                        countIndex=i;
                    }
                    if (source.output.groups[i].code()==6) lastType=i;
                }
                if (countIndex==noScaleSlot || lastType==noScaleSlot
                    || !encoded.writeInt16(71,static_cast<int>(value.elements.size()))
                    || !replace(countIndex,encoded.groups.back())) return false;
                const auto first=encoded.groups.size();
                for (std::size_t i=original.elements.size();i<value.elements.size();++i) {
                    const auto& added=value.elements[i];
                    if (!encoded.writeDouble(49,added.offset)
                        || !encoded.writeInt16(62,added.color)
                        || !encoded.writeUtf8String(6,added.linetype)) return false;
                }
                std::vector<DRW_Variant> tuple(encoded.groups.begin()+static_cast<std::ptrdiff_t>(first),encoded.groups.end());
                if (tuple.size()!=3u*(value.elements.size()-original.elements.size())) return false;
                source.output.groups.insert(source.output.groups.begin()+static_cast<std::ptrdiff_t>(lastType+1u),tuple.begin(),tuple.end());
                if (source.output.hasRawValues && !binary) {
                    std::vector<std::string> spellings;
                    for (const auto& field:tuple) {
                        std::string spelling;if (!dx_material_body::spelling(field,spelling)) return false;
                        spellings.push_back(std::move(spelling));
                    }
                    source.output.rawValues.insert(source.output.rawValues.begin()+static_cast<std::ptrdiff_t>(lastType+1u),spellings.begin(),spellings.end());
                }
                target.elements.insert(target.elements.end(),
                    value.elements.begin()+static_cast<std::ptrdiff_t>(original.elements.size()),value.elements.end());
            }
            if (remove) {
                std::array<std::array<std::size_t,3>,UINT8_MAX> tuples{};
                std::size_t countIndex=0u;
                if (!mlineRemovalTuples(source.output,original.elements.size(),tuples,countIndex)
                    || !source.stringOverrides.empty()
                    || !encoded.writeInt16(71,static_cast<int>(value.elements.size()))
                    || !replace(countIndex,encoded.groups.back())) return false;
                // Compact the contiguous tuple span forward in one pass.
                // Each chosen original index is at or after its destination,
                // so no later source is overwritten and no extra snapshot or
                // quadratic vector shifts are needed. The raw ASCII values
                // travel with their owning fields.
                std::size_t destination=tuples[0u][0];
                for (std::size_t i=0u;i<value.elements.size();++i) {
                    const auto index=survivorIndices[i];
                    if (index<i || index>=original.elements.size()) return false;
                    if (index!=i) target.elements[i]=std::move(target.elements[index]);
                    for (std::size_t part=0u;part<3u;++part) {
                        const auto field=tuples[index][part];
                        if (field<destination) return false;
                        if (field!=destination) {
                            source.output.groups[destination]=std::move(source.output.groups[field]);
                            if (source.output.hasRawValues && !binary)
                                source.output.rawValues.at(destination)=std::move(source.output.rawValues.at(field));
                        }
                        ++destination;
                    }
                    if (!retainedDoubleEqual(target.elements[i].offset,value.elements[i].offset)) {
                        if (!encoded.writeDouble(49,value.elements[i].offset)
                            || !replace(destination-3u,encoded.groups.back())) return false;
                        target.elements[i].offset=value.elements[i].offset;
                    }
                    if (target.elements[i].color!=value.elements[i].color) {
                        if (!encoded.writeInt16(62,value.elements[i].color)
                            || !replace(destination-2u,encoded.groups.back())) return false;
                        target.elements[i].color=value.elements[i].color;
                    }
                    if (target.elements[i].linetype!=value.elements[i].linetype) {
                        if (!encoded.writeUtf8String(6,value.elements[i].linetype)
                            || !replace(destination-1u,encoded.groups.back())) return false;
                        target.elements[i].linetype=value.elements[i].linetype;
                    }
                }
                source.output.groups.resize(destination);
                if (source.output.hasRawValues && !binary) source.output.rawValues.resize(destination);
                target.elements.resize(value.elements.size());
            }
            std::sort(source.stringOverrides.begin(),source.stringOverrides.end(),
                [](const auto& a,const auto& b){return a.first<b.first;});
            if (binary) { source.output.hasRawValues=false;source.output.rawValues.clear(); }
            DRW_MLineStyle projected;
            if (!dx_material_body::decodeRecord(source.output,projected,binary,m_dxfMLineStyleState.codePage)
                || !projected.validateDxfRecord() || !mlineFieldsEqual(projected,source.projection,true,true,true)
                || !m_dxfMLineStyles.emplace(value.handle,std::move(source)).second) return false;
        }
        if (m_dxfMLineStyles.size()!=handles.size()
            || !hasUnchangedDxfMLineStyles(true)
            || !prepareDxfMLineLinetypes(bytes)) return false;
        // Unsupported original profiles may keep their unchanged advisory
        // transport, but cannot authorize a newly selected reference.
        return std::all_of(m_dxfMLineStyles.begin(),m_dxfMLineStyles.end(),[](const auto& style) {
            return !style.second.referencesChanged || style.second.linetypesBound;
        });
    } catch (...) { return false; }
}

// Geometry/count edits must not infer "unused" from the live container alone:
// a source MLINE can have been dropped, moved or duplicated, or an entire
// source scope can be unavailable. The selected geometry profile also checks
// common handle carriers on admitted LINE/MLINE entities and block headers;
// opaque entity bodies and proxy semantics remain outside this census.
bool dx_iface::hasCompleteDxfMLineConsumerCensus(bool requireUnchangedModels) const noexcept {
    if (!cData || !cData->hasSingleSuccessfulNamedResourceImport()) return false;
    try {
        using Identity=DRW_DxfIdentitySource;
        const auto& s=cData->m_tableDxfSource;
        if (identitySourceReport(*cData).state!=IdentitySourceState::NamespaceReady
            || !s.identityInput || !s.identityInput->source || !s.identityAudit) return false;
        const auto& source=*s.identityInput->source;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get() && !a.owner_before(b) && !b.owner_before(a);
        };
        const auto span=[](const DRW_DxfPhysicalRecordSpan& a,const DRW_DxfPhysicalRecordSpan& b) noexcept {
            return a.ordinal==b.ordinal && a.beginOffset==b.beginOffset
                && a.endOffset==b.endOffset && a.ignoredComment==b.ignoredComment;
        };
        struct Live {const DRW_MLine* value;const dx_ifaceBlock* block;};
        std::unordered_map<std::uint32_t,Live> live;
        std::unordered_map<std::uint32_t,const dx_ifaceBlock*> liveBlocks;
        std::unordered_set<std::uint32_t> visited;
        std::size_t work=0u,bytes=0u;
        const auto visit=[&](std::size_t count) noexcept {
            if (work>kMaxAdapterBasicTableItems || count>kMaxAdapterBasicTableItems-work) return false;
            work+=count;return true;
        };
        std::unordered_set<std::uint32_t> affectedStyles;
        for (const auto& row:m_dxfMLineStyles)
            if (row.second.geometryChanged||row.second.countChanged) {
                if (!row.first || row.first==DRW::NoHandle || affectedStyles.size()>=kMaxAdapterBasicTableRecords
                    || !visit(1u) || !chargeNamedResourceBytes(bytes,sizeof(std::uint32_t)+16u*sizeof(void*))
                    || !affectedStyles.insert(row.first).second) return false;
            }
        if (affectedStyles.empty()) return false;
        const auto safeHandleCarrier=[&](const DRW_Variant& field) noexcept {
            const auto role=dxfHandleRoleForCode(field.code());
            if(role==DxfHandleRole::None||role==DxfHandleRole::Self
                ||role==DxfHandleRole::Arbitrary)return true;
            std::uint64_t handle=0u;
            return dx_standard_output::handleValue(field,handle)&&handle<=UINT32_MAX
                &&!affectedStyles.count(static_cast<std::uint32_t>(handle));
        };
        const auto scanCommonHandleCarriers=[&](const auto& value) {
            if(value.appData.size()>kMaxAdapterBasicTableItems||!visit(value.appData.size()))return false;
            for(const auto& group:value.appData) {
                if(group.size()>kMaxAdapterBasicTableItems||!visit(group.size()))return false;
                for(const auto& field:group) {
                    std::size_t fieldBytes=0u;
                    if(!estimateAssociativeVariantBytes(&field,fieldBytes)
                        ||!chargeNamedResourceBytes(bytes,fieldBytes)
                        ||!safeHandleCarrier(field))return false;
                }
            }
            if(value.extData.size()>kMaxAdapterBasicTableItems||!visit(value.extData.size()))return false;
            for(const auto& field:value.extData) {
                std::size_t fieldBytes=0u;
                if(!field||!estimateAssociativeVariantBytes(field.get(),fieldBytes)
                    ||!chargeNamedResourceBytes(bytes,fieldBytes)
                    ||!safeHandleCarrier(*field))return false;
            }
            if(value.reactorHandles.size()>kMaxAdapterBasicTableItems
                ||!visit(value.reactorHandles.size()))return false;
            std::size_t handleBytes=0u;
            if(!WholeSourceV2::product(value.reactorHandles.size(),sizeof(std::uint32_t),handleBytes)
                ||!chargeNamedResourceBytes(bytes,handleBytes)
                ||!visit(1u))return false;
            if(affectedStyles.count(value.xDictHandle))return false;
            for(const auto handle:value.reactorHandles)if(affectedStyles.count(handle))return false;
            return true;
        };
        const auto addLive=[&](const dx_ifaceBlock* block) {
            if (!block) return true;
            std::size_t blockBytes=0u;
            if(!visit(1u)||!estimateTypedBlockRetainedBytes(*block,true,blockBytes)
                ||!chargeNamedResourceBytes(bytes,blockBytes)
                ||!scanCommonHandleCarriers(*block))return false;
            if(block->hasEndBlockData) {
                std::size_t endBlockBytes=sizeof(DRW_Block)+4u*sizeof(void*),dynamicBytes=0u;
                if(!visit(1u)||!estimateTypedBlockRetainedBytes(block->endBlockData,false,dynamicBytes)
                    ||!addAssociativeRetainedBytes(dynamicBytes,endBlockBytes)
                    ||!chargeNamedResourceBytes(bytes,endBlockBytes)
                    ||!scanCommonHandleCarriers(block->endBlockData))return false;
            }
            if(block->rawEntities.size()>kMaxAdapterBasicTableItems
                ||!visit(block->rawEntities.size()))return false;
            std::size_t rawEventBytes=0u;
            if(!WholeSourceV2::product(block->rawEntities.size(),sizeof(dx_ifaceRawEntityEvent),rawEventBytes)
                ||!chargeNamedResourceBytes(bytes,rawEventBytes)||!block->rawEntities.empty())return false;
            for(const auto* entity:block->ent) {
                if(!visit(1u)||!chargeNamedResourceBytes(bytes,sizeof(DRW_Entity*)+2u*sizeof(void*)))return false;
                if(!entity)continue;
                if(!scanCommonHandleCarriers(*entity))return false;
                if(entity->eType==DRW::MLINE) {
                    const auto* value=dynamic_cast<const DRW_MLine*>(entity);
                    std::size_t entityBytes=0u;
                    if(!value||typeid(*value)!=typeid(DRW_MLine)||!value->handle
                        ||value->handle==DRW::NoHandle||live.size()>=100000u||!visit(1u)
                        ||!estimateTypedEntityRetainedBytes(*value,sizeof(DRW_MLine),entityBytes)
                        ||!chargeNamedResourceBytes(bytes,entityBytes)
                        ||!chargeNamedResourceBytes(bytes,sizeof(Live)+sizeof(std::uint32_t)+16u*sizeof(void*))
                        ||!live.emplace(value->handle,Live{value,block}).second)return false;
                } else if(entity->eType==DRW::LINE) {
                    const auto* line=dynamic_cast<const DRW_Line*>(entity);
                    std::size_t entityBytes=0u;
                    if(!line||typeid(*line)!=typeid(DRW_Line)
                        ||!estimateTypedEntityRetainedBytes(*line,sizeof(DRW_Line),entityBytes)
                        ||!chargeNamedResourceBytes(bytes,entityBytes)
                        ||line->numProxyGraph!=0||!line->proxyGraphics.empty())return false;
                } else return false;
            }
            return true;
        };
        if (!addLive(cData->mBlock)) return false;
        for (const auto* block:cData->blocks) if (block) {
            if (liveBlocks.size()>=100000u || !visit(1u)
                || !chargeNamedResourceBytes(bytes,sizeof(std::uint32_t)+17u*sizeof(void*))
                || !liveBlocks.emplace(block->handle,block).second || !addLive(block)) return false;
        }
        const auto accept=[&](const DRW_DxfPhysicalEntitySource& physical,
                const DRW_MLine* original,const dx_ifaceBlock* expected) {
            if (!original || typeid(*original)!=typeid(DRW_MLine)
                || physical.groups.size()!=physical.rawValues.size()
                || physical.groups.size()!=physical.spans.size() || !visit(physical.groups.size()+1u)) return false;
            const auto identity=dx_block_membership::identity(physical);
            MlineAuthorityShape shape;
            for (const auto& field:physical.groups) {
                const bool isText=MlineAuthorityShape::textCode(field.code());
                if (isText && (field.type()!=DRW_Variant::STRING || !field.content.s)) return false;
                if (!shape.accept(field.code(),isText?std::string_view(*field.content.s):std::string_view{})) return false;
            }
            if (identity.reason!=dx_block_membership::Reason::Matched || !shape.complete()
                || original->handle!=identity.self || original->parentHandle!=identity.owner
                || original->styleHandle!=shape.target) return false;
            const auto found=live.find(identity.self);
            // Geometry edits need source/live presence for every consumer of
            // the edited style, and for every original consumer live-retargeted
            // to a style whose geometry changed. This remains provisional here;
            // the dedicated source-bound consumer planner validates any handle
            // change and the final proof requires its projected output model.
            // Preserve the existing unused-style route for deleted consumers
            // unrelated to every edited geometry style.
            if (!requireUnchangedModels && !affectedStyles.count(shape.target)
                && (found==live.end() || !affectedStyles.count(found->second.value->styleHandle))) return true;
            if (found==live.end() || found->second.block!=expected) return false;
            if (!chargeNamedResourceBytes(bytes,sizeof(std::uint32_t)+16u*sizeof(void*))
                || !visited.insert(identity.self).second) return false;
            // Count changes retain exact source geometry and entity data. A
            // changed style handle is allowed only when it names another
            // source-bound style whose geometry/count is in this transaction;
            // the dedicated planner validates that retarget and its projected
            // output later in the same export.
            if (!requireUnchangedModels) return true;
            const auto& value=*found->second.value;
            const auto variant=[&](const DRW_Variant& a,const DRW_Variant& b) noexcept {
                return standardDwgVariantEqual(a,b,cData->sourceVersion);
            };
            return value.parentHandle==original->parentHandle
                && (value.styleHandle==original->styleHandle || affectedStyles.count(value.styleHandle)!=0u)
                && value.styleName==original->styleName && mlineGeometryEqual(value,*original)
                && dxfAttdef::Decoder::sameEntityModel(value,*original,variant);
        };

        std::size_t entitySections=0u,identityRecord=0u;
        for (std::size_t section=0u;section<source.sections.size();++section) {
            if (!visit(1u)) return false;
            const auto& idSection=source.sections[section];
            if (idSection.kind!=Identity::Section::Entities) continue;
            if (entitySections>=s.entitiesDeliveries.size() || entitySections>=s.entitiesSources.size()) return false;
            const auto& row=s.entitiesDeliveries[entitySections];
            if (!row.physical || !row.delivery || !row.observed || !row.certificate
                || !span(idSection.endMarker,row.physical->endMarker)) return false;
            std::size_t record=0u;
            while (identityRecord<source.records.size() && source.records[identityRecord].section<section) {
                if (!visit(1u)) return false;
                ++identityRecord;
            }
            while (identityRecord<source.records.size() && source.records[identityRecord].section==section) {
                const auto& id=source.records[identityRecord++];
                if (!visit(1u) || record>=row.physical->records.size()) return false;
                const auto& physical=row.physical->records[record++];
                if (id.kind!=Identity::Kind::Entity || !asciiIdentifierEquals(id.name,physical.name)
                    || !span(id.marker,physical.marker) || id.endMarker.ordinal!=physical.endOrdinal
                    || id.endMarker.beginOffset!=physical.endOffset) return false;
                if (!asciiIdentifierEquals(physical.name,"MLINE")) continue;
                const auto& dispatches=row.delivery->dispatches;
                const auto it=std::lower_bound(dispatches.begin(),dispatches.end(),physical.marker.ordinal,
                    [](const DRW_DxfEntitiesDispatch& d,std::size_t ordinal){return d.begin.ordinal<ordinal;});
                if (it==dispatches.end() || !span(it->begin,physical.marker)
                    || it->end.ordinal!=physical.endOrdinal || it->end.beginOffset!=physical.endOffset
                    || it->events!=1u || it->firstEvent>=row.observed->size()
                    || it->firstEvent>=row.delivery->events.size()) return false;
                const auto index=static_cast<std::size_t>(it-dispatches.begin());
                const auto& event=row.delivery->events[it->firstEvent];
                const auto& observed=(*row.observed)[it->firstEvent];
                const auto* original=dynamic_cast<const DRW_MLine*>(observed.model.get());
                if (event.dispatch!=index || event.callback!=DRW_DxfEntitiesCallback::addMLine
                    || event.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser || !event.hasValue
                    || event.entityType!=static_cast<std::int32_t>(DRW::MLINE)
                    || !observed.valueObserved || observed.modelUnavailable || !original
                    || event.handle!=original->handle || event.owner!=original->parentHandle
                    || !accept(physical,original,cData->mBlock)) return false;
            }
            if (record!=row.physical->records.size()) return false;
            ++entitySections;
        }
        if (entitySections!=s.entitiesSources.size() || entitySections!=s.entitiesDeliveries.size()) return false;
        if (entitySections && entitiesDeliveryReport(*cData).state!=EntitiesDeliveryState::ObservedTransportComplete) return false;
        if (!entitySections && (s.entitiesCaptureFailed || s.entitiesDeliveryCaptureFailed)) return false;

        const auto report=blockRoleReport(*cData);
        if (!report.physicalCensusComplete || !s.blockRoleAudit
            || report.state==BlockRoleState::ContextMismatch || report.state==BlockRoleState::CaptureFailed
            || report.state==BlockRoleState::SourceNotReady) return false;
        const auto& scopes=s.blockRoleAudit->scopes;
        if (scopes.size()!=s.blockSources.size() || scopes.size()!=s.blockOriginAudits.size()) return false;
        if (!scopes.empty() && blockOriginReport(*cData).state!=BlockOriginState::OriginsBound) return false;
        for (const auto& scope:scopes) {
            if (!visit(1u)) return false;
            const auto entry=s.blockSources.find(scope.handle);
            const auto origin=s.blockOriginAudits.find(scope.handle);
            if (!scope.boundary || entry==s.blockSources.end() || origin==s.blockOriginAudits.end()
                || !scope.origin || !same(scope.origin,origin->second) || !scope.origin->bound
                || scope.origin->first!=scope.first || scope.origin->last!=scope.last
                || !hasMatchedBlockMembership(*cData,scope.handle)) return false;
            const auto& block=entry->second;
            if (!block.children || !block.delivery || !block.membership
                || !same(scope.membership,block.membership)) return false;
            const auto liveBlock=liveBlocks.find(scope.handle);
            const dx_ifaceBlock* expected=liveBlock==liveBlocks.end()?nullptr:liveBlock->second;
            for (std::size_t d=0u;d<block.membership->ranges.size();++d) {
                if (!visit(1u)) return false;
                const auto range=block.membership->ranges[d];
                if (range.first>=range.next || range.next>block.children->records.size()
                    || range.next>block.membership->members.size()) return false;
                const auto& physical=block.children->records[range.first];
                if (!asciiIdentifierEquals(physical.name,"MLINE")) continue;
                if (range.next!=range.first+1u
                    || range.reason!=dx_block_membership::Reason::Matched || d>=block.delivery->dispatches.size()) return false;
                const auto& dispatch=block.delivery->dispatches[d];
                if (!span(dispatch.begin,physical.marker) || dispatch.end.ordinal!=physical.endOrdinal
                    || dispatch.end.beginOffset!=physical.endOffset || dispatch.events!=1u
                    || dispatch.firstEvent>=block.delivery->events.size()) return false;
                const auto& event=block.delivery->events[dispatch.firstEvent];
                const auto model=block.mlineModels.find(d),owner=block.mlineModelOwners.find(d);
                const auto& member=block.membership->members[range.first];
                if (model==block.mlineModels.end() || owner==block.mlineModelOwners.end() || !model->second
                    || !same(model->second,owner->second) || event.dispatch!=d || !event.hasValue
                    || event.callback!=DRW_DxfBlockCallback::addMLine
                    || event.entityType!=static_cast<std::int32_t>(DRW::MLINE)
                    || event.handle!=model->second->handle || event.owner!=model->second->parentHandle
                    || member.reason!=dx_block_membership::Reason::Matched
                    || member.role!=dx_block_membership::Role::Primary
                    || member.ownerRole!=dx_block_membership::Owner::BlockRecord || member.dispatch!=d
                    || member.self!=event.handle || member.owner!=event.owner
                    || !accept(physical,model->second.get(),expected)) return false;
            }
        }
        if(!requireUnchangedModels) {
            for(const auto& row:live)
                if(affectedStyles.count(row.second.value->styleHandle)&&!visited.count(row.first))return false;
        }
        return requireUnchangedModels ? visited.size()==live.size() : true;
    } catch (...) {return false;}
}

bool dx_iface::needsDxfMLineNoRawSectionsGuard() const noexcept {
    return cData && cData->sourceFormat==dx_source_format::DXF
        && cData->sourceVersion>=DRW::AC1021
        && m_dxfMLineStyleState.version>=DRW::AC1021
        && std::any_of(m_dxfMLineStyles.begin(),m_dxfMLineStyles.end(),
            [](const auto& row){return row.second.geometryChanged;});
}

bool dx_iface::hasUnchangedDxfMLineStyles(bool deferConsumedGeometry) const noexcept {
    if (m_dxfMLineStyles.empty()) return true;
    if (!hasUnchangedDxfNamedResourceState(m_dxfMLineStyleState)) return false;
    try {
        const bool countChanged=std::any_of(m_dxfMLineStyles.begin(),m_dxfMLineStyles.end(),
            [](const auto& row){return row.second.countChanged;});
        // Source/live consumer association for geometry edits is qualified on
        // the AC1021+ route. Preserve the earlier-version raw-only transport.
        const bool geometryChanged=cData->sourceVersion>=DRW::AC1021
            && std::any_of(m_dxfMLineStyles.begin(),m_dxfMLineStyles.end(),
            [](const auto& row){return row.second.geometryChanged;});
        if ((countChanged||geometryChanged)
            && !hasCompleteDxfMLineConsumerCensus(countChanged)) return false;
        // LAYER data, dictionaries and named-resource providers can affect
        // MLINESTYLE meaning. A selected modern geometry edit is admitted only
        // when each selected source/live proof remains intact. This is a narrow
        // fail-closed profile; unqualified dependencies refuse export.
        const bool sourceLiveProfileSelected=m_wholeEnabled||m_legacyIdentityObservationEnabled;
        if (geometryChanged && sourceLiveProfileSelected
            && !m_dxfMLineDependencySourceLivePreflightPassed) {
            if (!mlineLayerSourceLiveProof(*cData,
                    kMaxAdapterMLineDependencyProofWork,nullptr)
                || !mlineStyleDictionarySourceLiveProof(*cData,
                    kMaxAdapterMLineDependencyProofWork,nullptr)
                || !mlineLtypeSourceLiveProof(*cData,
                    kMaxAdapterMLineDependencyProofWork,nullptr)
                || !mlineStyleBodiesSourceLiveProof(*cData,
                    kMaxAdapterMLineDependencyProofWork,nullptr)) return false;
            m_dxfMLineDependencySourceLivePreflightPassed=true;
        }
        if (std::any_of(m_dxfMLineStyles.begin(),m_dxfMLineStyles.end(),[](const auto& source){return source.second.dictionaryOrigin!=nullptr;})) {
            const auto structural=structuralSourceReport(*cData);
            if (!structural.namespaceReady || structural.state==StructuralSourceState::ContextMismatch
                || structural.state==StructuralSourceState::CaptureFailed) return false;
        }
        std::unordered_set<std::uint32_t> typed,raws;
        for (const auto& value:cData->mLineStyles) {
            const auto found=m_dxfMLineStyles.find(value.handle);if (found==m_dxfMLineStyles.end()) continue;
            const auto baseline=cData->m_mlineStyleBodyBaselines.find(value.handle);
            if (baseline==cData->m_mlineStyleBodyBaselines.end() || baseline->second!=found->second.baseline
                || !typed.insert(value.handle).second || !mlineFieldsEqual(value,found->second.model)
                || !standardDwgCommonEqual(value,found->second.model,cData->sourceVersion)) return false;
            if (found->second.dictionaryOrigin) {
                const auto origin=cData->m_tableDxfSource.structuralAudits.find(value.parentHandle);
                if (origin==cData->m_tableDxfSource.structuralAudits.end()
                    || origin->second!=found->second.dictionaryOrigin
                    || origin->second.owner_before(found->second.dictionaryOrigin)
                    || found->second.dictionaryOrigin.owner_before(origin->second)) return false;
            }
        }
        for (const auto& raw:cData->rawNamedResourceObjects) {
            const auto found=m_dxfMLineStyles.find(raw.handle);if (found==m_dxfMLineStyles.end()) continue;
            const auto& old=found->second.raw;
            if (!raws.insert(raw.handle).second || old.name!=raw.name || old.handle!=raw.handle || old.parentHandle!=raw.parentHandle
                || old.m_version!=raw.m_version || old.hasRawValues!=raw.hasRawValues || old.rawValues!=raw.rawValues
                || old.groups.size()!=raw.groups.size()) return false;
            for (std::size_t i=0u;i<raw.groups.size();++i) if (!retainedVariantEqual(old.groups[i],raw.groups[i])) return false;
        }
        const auto consumersUnchanged=[&](const dx_ifaceBlock* block) {
            if (!block) return true;
            for (const auto* entity:block->ent) if (entity && entity->eType==DRW::MLINE) {
                const auto* mline=dynamic_cast<const DRW_MLine*>(entity);if (!mline) return false;
                const auto source=m_dxfMLineStyles.find(mline->styleHandle);
                if (source!=m_dxfMLineStyles.end()
                    && (source->second.geometryChanged || source->second.countChanged)) {
                    if (!deferConsumedGeometry) {
                        const auto planned=m_dxfMLineConsumers.find(mline->handle);
                        if (planned==m_dxfMLineConsumers.end() || planned->second.live!=mline
                            || planned->second.block!=block || !planned->second.geometryProjected) return false;
                    }
                }
            }
            return true;
        };
        if (!consumersUnchanged(cData->mBlock)) return false;
        for (const auto* block:cData->blocks) if (!consumersUnchanged(block)) return false;
        return typed.size()==m_dxfMLineStyles.size() && raws.size()==typed.size();
    } catch (...) { return false; }
}

bool dx_iface::needsDxfMLineConsumerInspection() const noexcept {
    return !m_dxfMLineConsumers.empty()
        || std::any_of(m_dxfMLineStyles.begin(),m_dxfMLineStyles.end(),
            [](const auto& source){return source.second.countChanged;});
}

bool dx_iface::inspectDxfMLineStyles(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfMLineStyles.empty()) return true;
    if (!dxfW || m_dxfMLineStylesInspected || !hasUnchangedDxfMLineStyles() || !hasUnchangedDxfMLineConsumers()
        || !hasUnchangedDxfMLineLinetypes() || (!m_dxfMLineLinetypes.empty() && !m_dxfMLineLinetypesInspected)
        || (needsDxfMLineConsumerInspection() && m_dxfMLineConsumerInspected!=3u)) return false;
    try {
        m_dxfMLineStylesInspected=inspectNamedResourceOutput(*dxfW,view,m_dxfMLineStyleState,m_dxfMLineStyles,"MLINESTYLE",
            [&](const auto& source,std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_MLineStyle>(body,[&](const auto& value) {
                    return value.validateDxfRecord() && mlineFieldsEqual(value,source.projection,true,true,true);
                });
            });
        return m_dxfMLineStylesInspected;
    } catch (...) { return false; }
}
