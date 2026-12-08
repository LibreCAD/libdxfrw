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
bool dx_iface::inspectDwgMLeaderStyles(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgMLeaderStylesInspected = false;
    if (m_dwgMLeaderStyleOutputSources.empty())
        return true;
    if (dxfW == nullptr || cData == nullptr
        || (m_dwgAerialMLeaderProofRequired && !m_dwgAerialMLeaderTablesInspected)
        || !hasUnchangedDwgMLeaderStyleOutputSources())
        return false;

    // This physical identity/field proof covers AC1021 same-version and
    // AC1021-to-AC1024 output, plus the witnessed AC1024 same-version route.
    // Other source/target profiles retain typed writing without opaque-output
    // qualification.
    const bool admittedSourceTarget =
        (cData->sourceVersion == DRW::AC1021
            && (view.version == DRW::AC1021
                || view.version == DRW::AC1024))
        || (cData->sourceVersion == DRW::AC1024
            && view.version == DRW::AC1024);
    if (!admittedSourceTarget)
        return true;
    if (!cData->hasNamedObjectDictionary)
        return false;

    // The physical packet admits only styles with no common appData or
    // DataStorage/common-link tail. EED is admitted below only for the
    // source-witnessed ACAD_MLEADERVER tuple.
    for (const auto& row : m_dwgMLeaderStyleOutputSources) {
        const DRW_MLeaderStyle& source = row.second.model;
        if (!source.appData.empty() || source.hasDataStorageBinaryData()
            || source.hasDwgCommonLinkTail()
            || !source.pendingAppIdResolutions.empty()
            || !source.pendingLayerRefResolutions.empty())
            return true;
        const std::vector<DRW_Variant>& eed = row.second.eed;
        if (!eed.empty()) {
            if (cData->sourceVersion != DRW::AC1021
                || eed.size() != 2u
                || eed[0].code() != 1001
                || eed[0].type() != DRW_Variant::STRING
                || eed[0].c_str() == nullptr
                || *eed[0].content.s != "ACAD_MLEADERVER"
                || eed[1].code() != 1070
                || eed[1].type() != DRW_Variant::INTEGER
                || eed[1].i_val() != 2)
                return true;
            const std::size_t appIdMatches = static_cast<std::size_t>(
                std::count_if(cData->appIds.begin(), cData->appIds.end(),
                    [&eed](const DRW_AppId& appId) {
                        return appId.name == *eed[0].content.s;
                    }));
            if (appIdMatches != 1u)
                return false;
        }
    }

    try {
        if (m_dwgAerialMLeaderProofRequired) {
            DRW_Class row;
            if (!hasQualifiedAc1024DwgAerialMLeaderStyles(&row) || !dxfW->dxfWriteClassMatches(row))
                return false;
        }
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
            const DRW_Block_Record* blockRecord = nullptr;
            for (const DRW_Block_Record& candidate : cData->blockRecords) {
                if (candidate.handle != source)
                    continue;
                if (blockRecord != nullptr)
                    return false;
                blockRecord = &candidate;
            }
            if (blockRecord != nullptr) {
                const std::string key = layoutSymbolKey(blockRecord->name);
                if (key == "*MODEL_SPACE")
                    emitted = DRW::DxfModelSpaceBlockRecordHandle;
                else if (key == "*PAPER_SPACE")
                    emitted = DRW::DxfPaperSpaceBlockRecordHandle;
                else
                    emitted = dxfW->getBlockRecordHandleToWrite(
                        blockRecord->name);
                if (emitted == 0u || emitted == DRW::NoHandle)
                    return false;
                bound = true;
            }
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
        const auto findDictionary = [this](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const DRW_Dictionary* result = nullptr;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                if (result != nullptr)
                    return nullptr;
                result = &dictionary;
            }
            return result;
        };
        for (const auto& row : m_dwgMLeaderStyleOutputSources) {
            for (const DRW_Variant& value : row.second.eed) {
                if (value.code() != 1001)
                    continue;
                if (value.type() != DRW_Variant::STRING
                    || value.c_str() == nullptr)
                    return false;
                const DRW_AppId* appId = nullptr;
                for (const DRW_AppId& candidate : cData->appIds) {
                    if (candidate.name != *value.content.s)
                        continue;
                    if (appId != nullptr)
                        return false;
                    appId = &candidate;
                }
                const std::uint32_t emitted = appId == nullptr ? 0u
                    : dxfW->dxfWriteEmittedSourceTableHandle(appId->handle);
                if (emitted == 0u || emitted == DRW::NoHandle
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emitted, "APPID", "TABLES"))
                    return false;
            }
        }
        const auto rootEntry = std::find_if(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE";
            });
        if (rootEntry == cData->namedObjectDictionary.m_entries.end()
            || std::count_if(
                cData->namedObjectDictionary.m_entries.begin(),
                cData->namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLEADERSTYLE";
                }) != 1)
            return false;
        const DRW_Dictionary* rootOwner =
            findDictionary(rootEntry->m_handle);
        if (rootOwner == nullptr
            || rootOwner->parentHandle
                != cData->namedObjectDictionary.handle
            || rootOwner->m_entries.size()
                != m_dwgMLeaderStyleOutputSources.size())
            return false;

        std::uint32_t emittedNod = 0u, emittedRootOwner = 0u;
        if (!mapHandle(cData->namedObjectDictionary.handle, emittedNod)
            || !mapHandle(rootOwner->handle, emittedRootOwner))
            return false;

        std::map<std::uint32_t, const DRW_MLeaderStyle*> expectedStyles;
        for (const auto& row : m_dwgMLeaderStyleOutputSources) {
            const DRW_MLeaderStyle& source = row.second.model;
            std::uint32_t emitted = 0u, owner = 0u;
            if (row.first != source.handle
                || source.parentHandle > UINT32_MAX
                || static_cast<std::uint32_t>(source.parentHandle)
                    != rootOwner->handle
                || !mapHandle(source.handle, emitted)
                || !mapHandle(rootOwner->handle, owner)
                || owner != emittedRootOwner
                || !expectedStyles.emplace(emitted, &source).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "MLEADERSTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner))
                return false;
            const auto ownerKey = std::find_if(
                rootOwner->m_entries.begin(), rootOwner->m_entries.end(),
                [&source](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == source.handle;
                });
            if (ownerKey == rootOwner->m_entries.end()
                || ownerKey->m_name.empty()
                || std::count_if(rootOwner->m_entries.begin(),
                    rootOwner->m_entries.end(), [&ownerKey](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == ownerKey->m_name;
                    }) != 1)
                return false;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                const std::size_t aliases = static_cast<std::size_t>(
                    std::count_if(dictionary.m_entries.begin(),
                        dictionary.m_entries.end(), [&source](
                            const DRW_Dictionary::Entry& entry) {
                            return entry.m_handle == source.handle;
                        }));
                if ((dictionary.handle == rootOwner->handle && aliases != 1u)
                    || (dictionary.handle != rootOwner->handle && aliases != 0u))
                    return false;
            }
        }
        for (const auto& row : m_dwgMLeaderStyleOutputSources) {
            const DRW_MLeaderStyle& source = row.second.model;
            for (const auto& reference : {
                    std::pair<std::uint32_t, const char*>{
                        source.leaderLineTypeHandle.ref, "LTYPE"},
                    {source.arrowHeadBlockHandle.ref, "BLOCK_RECORD"},
                    {source.textStyleHandle.ref, "STYLE"},
                    {source.blockHandle.ref, "BLOCK_RECORD"}}) {
                if (reference.first == 0u)
                    continue;
                std::uint32_t emitted = 0u;
                if (!mapHandle(reference.first, emitted)
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emitted, reference.second, "TABLES"))
                    return false;
            }
            for (const std::uint32_t reactor : source.reactorHandles) {
                std::uint32_t emitted = 0u;
                if (!mapHandle(reactor, emitted)
                    || emitted != emittedRootOwner)
                    return false;
            }
        }

        std::unordered_set<std::uint32_t> seenStyles, seenOwners;
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool style = expectedStyles.count(handle) != 0u;
                const bool owner = handle == emittedRootOwner;
                const bool nod = handle == emittedNod;
                if ((style && !asciiIdentifierEquals(name, "MLEADERSTYLE"))
                    || ((owner || nod)
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return style || owner || nod;
            },
            [&](const auto& shape, std::string_view body) {
                if (shape.handle == emittedNod) {
                    dx_standard_output::Decoder decoder(view);
                    return decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            return actual.handle == emittedNod
                                && std::count_if(
                                    actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [emittedRootOwner](
                                        const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name
                                                == "ACAD_MLEADERSTYLE"
                                            && entry.m_handle
                                                == emittedRootOwner;
                                    }) == 1;
                        });
                }
                if (shape.handle == emittedRootOwner) {
                    if (!seenOwners.insert(shape.handle).second)
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    return decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::uint32_t expectedParent = 0u;
                            if (!mapHandle(rootOwner->parentHandle,
                                           expectedParent)
                                || actual.handle != emittedRootOwner
                                || actual.parentHandle != expectedParent
                                || actual.hardOwner != rootOwner->hardOwner
                                || actual.cloning != rootOwner->cloning
                                || actual.m_entries.size()
                                    != rootOwner->m_entries.size())
                                return false;
                            std::unordered_map<UTF8STRING,
                                const DRW_Dictionary::Entry*> entries;
                            for (const auto& entry : actual.m_entries)
                                if (!entries.emplace(entry.m_name,
                                                     &entry).second)
                                    return false;
                            for (const auto& entry : rootOwner->m_entries) {
                                const auto found = entries.find(entry.m_name);
                                std::uint32_t target = 0u;
                                if (found == entries.end()
                                    || !mapHandle(entry.m_handle, target)
                                    || found->second->m_handle != target)
                                    return false;
                                using Role = DRW_Dictionary::Entry::DxfHandleCode;
                                const Role role = entry.m_dxfHandleCode
                                        == Role::Unspecified
                                    ? (rootOwner->hardOwner
                                        ? Role::HardOwner : Role::SoftOwner)
                                    : entry.m_dxfHandleCode;
                                if (found->second->m_dxfHandleCode != role)
                                    return false;
                            }
                            return true;
                        });
                }
                const auto source = expectedStyles.find(shape.handle);
                if (source == expectedStyles.end()
                    || !seenStyles.insert(shape.handle).second)
                    return false;
                const DRW_MLeaderStyle& model = *source->second;
                std::uint32_t owner = 0u, xdict = 0u;
                if (model.parentHandle > UINT32_MAX
                    || !mapHandle(static_cast<std::uint32_t>(
                        model.parentHandle), owner)
                    || !mapHandle(model.xDictHandle, xdict))
                    return false;
                std::vector<std::uint32_t> reactors;
                reactors.reserve(model.reactorHandles.size());
                for (const std::uint32_t handle : model.reactorHandles) {
                    std::uint32_t emitted = 0u;
                    if (!mapHandle(handle, emitted))
                        return false;
                    reactors.push_back(emitted);
                }
                const auto reactorAppDataMatches = [&reactors](
                        const DRW_MLeaderStyle& actual) {
                    if (reactors.empty())
                        return actual.appData.empty();
                    if (actual.appData.size() != 1u
                        || actual.appData.front().size()
                            != reactors.size() + 2u)
                        return false;
                    const auto& group = actual.appData.front();
                    if (group.front().code() != 102
                        || group.front().type() != DRW_Variant::STRING
                        || group.front().content.s == nullptr
                        || *group.front().content.s != "ACAD_REACTORS")
                        return false;
                    auto field = group.begin();
                    ++field;
                    for (std::size_t i = 0u; i < reactors.size(); ++i) {
                        if (field == group.end() || field->code() != 330
                            || field->type() != DRW_Variant::STRING
                            || field->content.s == nullptr)
                            return false;
                        const std::string& value = *field->content.s;
                        std::uint32_t handle = 0u;
                        const auto parsed = std::from_chars(
                            value.data(), value.data() + value.size(), handle, 16);
                        if (value.empty() || parsed.ec != std::errc{}
                            || parsed.ptr != value.data() + value.size()
                            || handle != reactors[i])
                            return false;
                        ++field;
                    }
                    const DRW_Variant& close = group.back();
                    return close.code() == 102
                        && close.type() == DRW_Variant::STRING
                        && close.content.s != nullptr
                        && *close.content.s == "}";
                };
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_MLeaderStyle>(
                    body, [&](const DRW_MLeaderStyle& actual) {
                        std::uint32_t lineType = 0u, arrow = 0u,
                            textStyle = 0u, block = 0u;
                        if (!mapHandle(model.leaderLineTypeHandle.ref,
                                       lineType)
                            || !mapHandle(model.arrowHeadBlockHandle.ref,
                                          arrow)
                            || !mapHandle(model.textStyleHandle.ref,
                                          textStyle)
                            || !mapHandle(model.blockHandle.ref, block))
                            return false;
                        const bool payloadEqual =
                            mleaderPayloadBodyAndStringsEqual(
                                model, actual, view.version);
                        const auto sourceRow =
                            m_dwgMLeaderStyleOutputSources.find(model.handle);
                        bool eedEqual = sourceRow
                                != m_dwgMLeaderStyleOutputSources.end()
                            && sourceRow->second.eed.size()
                                == actual.extData.size();
                        if (eedEqual) {
                            for (std::size_t index = 0u;
                                 index < sourceRow->second.eed.size();
                                 ++index) {
                                const DRW_Variant* actualValue =
                                    actual.extData[index];
                                if (actualValue == nullptr
                                    || !retainedVariantEqual(
                                        sourceRow->second.eed[index],
                                        *actualValue)) {
                                    eedEqual = false;
                                    break;
                                }
                            }
                        }
                        const bool reactorAppEqual =
                            reactorAppDataMatches(actual);
                        const bool sameReactors =
                            actual.reactorHandles == reactors;
                        return actual.handle == shape.handle
                            && actual.tType == model.tType
                            && actual.name == model.name
                            && actual.flags == model.flags
                            && actual.parentHandle == owner
                            && actual.xDictHandle == xdict
                            && sameReactors
                            && eedEqual
                            && !actual.hasDataStorageBinaryData()
                            && !actual.hasDwgCommonLinkTail()
                            && actual.pendingAppIdResolutions.empty()
                            && actual.pendingLayerRefResolutions.empty()
                            && actual.leaderLineTypeHandle.ref == lineType
                            && actual.arrowHeadBlockHandle.ref == arrow
                            && actual.textStyleHandle.ref == textStyle
                            && actual.blockHandle.ref == block
                            && reactorAppEqual
                            && payloadEqual;
                    });
            });
        if (!inspected || !namesMatch
            || seenStyles.size() != expectedStyles.size()
            || seenOwners.size() != 1u)
            return false;
        m_dwgMLeaderStylesInspected = true;
        return true;
    } catch (...) {
        m_dwgMLeaderStylesInspected = false;
        return false;
    }
}

namespace {
bool mlineFlagInRange(int value) noexcept { return value>=INT16_MIN && value<=UINT16_MAX; }
bool mlineFlagBitsEqual(int a,int b) noexcept {
    return mlineFlagInRange(a) && mlineFlagInRange(b)
        && static_cast<std::uint16_t>(a)==static_cast<std::uint16_t>(b);
}
using MlineSlots=std::array<std::size_t,5>;
using MlineElementSlots=std::array<std::size_t,UINT8_MAX>;
constexpr std::array<int,5> mlineScalarCodes{{70,3,62,51,52}};
bool mlineFieldsEqual(const DRW_MLineStyle& a,const DRW_MLineStyle& b,
        bool description=true,bool scalars=true,bool flagBits=false,bool elementAci=true,
        bool elementLinetype=true,bool elementOffset=true) noexcept {
    if (a.name!=b.name || (description && a.description!=b.description)
        || (scalars && (!(flagBits ? mlineFlagBitsEqual(a.flags,b.flags) : a.flags==b.flags)
            || !retainedDoubleEqual(a.startAngle,b.startAngle) || !retainedDoubleEqual(a.endAngle,b.endAngle)
            || a.fillColor!=b.fillColor)) || a.fillColor24!=b.fillColor24
        || a.fillColorMethod!=b.fillColorMethod || a.fillColorFlags!=b.fillColorFlags
        || a.fillColorName!=b.fillColorName || a.fillColorBookName!=b.fillColorBookName
        || a.fillColorDwgIndex!=b.fillColorDwgIndex || a.elements.size()!=b.elements.size()) return false;
    for (std::size_t i=0u;i<a.elements.size();++i) {
        const auto& x=a.elements[i];const auto& y=b.elements[i];
        if ((elementOffset && !retainedDoubleEqual(x.offset,y.offset)) || (elementAci && x.color!=y.color) || x.color24!=y.color24
            || x.colorMethod!=y.colorMethod || x.colorFlags!=y.colorFlags
            || x.colorName!=y.colorName || x.colorBookName!=y.colorBookName
            || x.colorDwgIndex!=y.colorDwgIndex || (elementLinetype && x.linetype!=y.linetype)
            || x.linetypeIndex!=y.linetypeIndex || x.linetypeHandle!=y.linetypeHandle) return false;
    }
    return true;
}

bool mlineElementsRemoved(const DRW_MLineStyle& before,const DRW_MLineStyle& after,
        std::array<std::size_t,UINT8_MAX>& survivorIndices) noexcept {
    if (before.elements.size()<=after.elements.size()
        || after.elements.empty() || after.elements.size()>UINT8_MAX
        || before.name!=after.name || before.description!=after.description
        || !mlineFlagBitsEqual(before.flags,after.flags)
        || !retainedDoubleEqual(before.startAngle,after.startAngle)
        || !retainedDoubleEqual(before.endAngle,after.endAngle)
        || before.fillColor!=after.fillColor || before.fillColor24!=after.fillColor24
        || before.fillColorMethod!=after.fillColorMethod || before.fillColorFlags!=after.fillColorFlags
        || before.fillColorName!=after.fillColorName || before.fillColorBookName!=after.fillColorBookName
        || before.fillColorDwgIndex!=after.fillColorDwgIndex) return false;
    const auto sameElement=[](const DRW_MLineElement& a,const DRW_MLineElement& b) {
        return retainedDoubleEqual(a.offset,b.offset) && a.color==b.color && a.color24==b.color24
            && a.colorMethod==b.colorMethod && a.colorFlags==b.colorFlags
            && a.colorName==b.colorName && a.colorBookName==b.colorBookName
            && a.colorDwgIndex==b.colorDwgIndex && a.linetype==b.linetype
            && a.linetypeIndex==b.linetypeIndex && a.linetypeHandle==b.linetypeHandle;
    };
    std::size_t cursor=0u;
    for (std::size_t i=0u;i<after.elements.size();++i) {
        while (cursor<before.elements.size() && !sameElement(before.elements[cursor],after.elements[i])) ++cursor;
        if (cursor==before.elements.size()) return false;
        survivorIndices[i]=cursor++;
    }
    cursor=before.elements.size();
    for (std::size_t i=after.elements.size();i>0u;--i) {
        while (cursor && !sameElement(before.elements[cursor-1u],after.elements[i-1u])) --cursor;
        if (!cursor || cursor-1u!=survivorIndices[i-1u]) return false;
        --cursor;
    }
    return true;
}

// Validate owning physical roles before decoding. Header angles may legally
// follow elements; repeated62 belongs to fill before49, then to each element.
bool mlineBodyFields(const DRW_RawDxfObject& raw,DRW_RawDxfObject& selected,
        MlineSlots& slots,std::size_t& insertion,
        std::vector<std::size_t>* textSlots=nullptr,MlineElementSlots* elementColors=nullptr,
        MlineElementSlots* elementOffsets=nullptr) {
    slots.fill(noScaleSlot);insertion=raw.groups.size();
    if (textSlots) textSlots->clear();
    if (elementColors) elementColors->fill(noScaleSlot);
    if (elementOffsets) elementOffsets->fill(noScaleSlot);
    selected.m_version=raw.m_version; selected.hasRawValues=raw.hasRawValues;
    unsigned depth=0u,markers=0u,elements=0u;
    bool body=false,xdata=false,elementTextSeen=false;std::set<int> headers;
    for (std::size_t i=0u;i<raw.groups.size();++i) {
        const auto& field=raw.groups[i];const int code=field.code();
        if (code==102) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (*field.content.s=="}") { if (!depth) return false;--depth; }
            else if (!field.content.s->empty() && field.content.s->front()=='{') {
                if (++depth>DRW::kMaxDxfApplicationGroupNesting) return false;
            } else return false;
            continue;
        }
        if (depth) continue;
        if (code>=1000) { insertion=(std::min)(insertion,i);xdata=true;body=false;continue; }
        if (xdata) return false;
        if (code==100) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (body) insertion=(std::min)(insertion,i);
            body=*field.content.s=="AcDbMlineStyle";
            if (body && ++markers!=1u) return false;
            continue;
        }
        const bool text=code==2 || code==3 || code==6;
        const bool number=code==49 || code==51 || code==52;
        const bool integer=code==70 || code==71 || code==62;
        if (!text && !number && !integer) continue;
        if (!body) return false;
        if (code==2 || code==3 || code==70 || code==71 || code==51 || code==52
            || (code==62 && elements==0u)) if (!headers.insert(code).second) return false;
        if (text && (field.type()!=DRW_Variant::STRING || !field.content.s)) return false;
        if (number && (field.type()!=DRW_Variant::DOUBLE || !std::isfinite(field.d_val()))) return false;
        if (integer && (field.type()!=DRW_Variant::INTEGER
            || field.i_val()<INT16_MIN || field.i_val()>UINT16_MAX)) return false;
        const auto scalar=std::find(mlineScalarCodes.begin(),mlineScalarCodes.end(),code);
        if (scalar!=mlineScalarCodes.end() && (code!=62 || elements==0u))
            slots[static_cast<std::size_t>(scalar-mlineScalarCodes.begin())]=i;
        if (code==49 || code==71) insertion=(std::min)(insertion,i);
        if (code==49) {
            if (++elements>UINT8_MAX) return false;
            if (elementOffsets) (*elementOffsets)[elements-1u]=i;
            elementTextSeen=false;
        }
        if (code==6) {
            if (elements==0u || elementTextSeen) return false;
            elementTextSeen=true;
        }
        if (elementColors && code==62 && elements!=0u) {
            auto& slot=(*elementColors)[elements-1u];
            if (slot!=noScaleSlot) return false;
            slot=i;
        }
        if (textSlots && (code==2 || code==6)) textSlots->push_back(i);
        selected.groups.push_back(field);
    }
    return depth==0u && markers==1u;
}

// Selected count edits require contiguous 49/62/6 tuples and the final
// tuple ending the core body. No suffix is guessed away.
bool mlineRemovalTuples(const DRW_RawDxfObject& raw,std::size_t expected,
        std::array<std::array<std::size_t,3>,UINT8_MAX>& tuples,std::size_t& countIndex) {
    if (expected<2u || expected>UINT8_MAX) return false;
    DRW_RawDxfObject selected;MlineSlots slots;MlineElementSlots colors,offsets;
    std::size_t insertion=0u;std::vector<std::size_t> texts;
    if (!mlineBodyFields(raw,selected,slots,insertion,&texts,&colors,&offsets)) return false;
    std::array<std::size_t,UINT8_MAX> types{};std::size_t n=0u;
    for (const auto index:texts) if (raw.groups[index].code()==6) {
        if (n >= expected)
          return false;
        types[n++] = index;
    }
    if (n!=expected) return false;
    for (std::size_t i=0u;i<expected;++i) {
        if (offsets[i]==noScaleSlot || colors[i]!=offsets[i]+1u || types[i]!=offsets[i]+2u) return false;
        tuples[i]={{offsets[i],colors[i],types[i]}};
        if (i && tuples[i-1u][2]+1u!=tuples[i][0]) return false;
    }
    if (tuples[expected-1u][2]+1u!=raw.groups.size()) return false;
    countIndex=noScaleSlot;
    for (std::size_t i=0u;i<raw.groups.size();++i) if (raw.groups[i].code()==71) {
        if (countIndex != noScaleSlot)
          return false;
        countIndex = i;
    }
    return countIndex!=noScaleSlot;
}

template<class Context> bool decodeMlineBody(const DRW_RawDxfObject& raw,
        const Context& context,DRW_MLineStyle& result,MlineSlots& slots,std::size_t& insertion,
        std::vector<std::size_t>* textSlots=nullptr) {
    DRW_RawDxfObject selected;
    if (!mlineBodyFields(raw,selected,slots,insertion,textSlots)
        || !dx_material_body::decodeRecord(raw,result,!raw.hasRawValues,
            context.codePage,context.encoding,context.policy,context.compatibility)
        || !result.validateDxfRecord()) return false;
    DRW_MLineStyle payload;
    return dx_material_body::decodeRecord(selected,payload,!raw.hasRawValues,
            context.codePage,context.encoding,context.policy,context.compatibility)
        && payload.validateDxfRecord() && mlineFieldsEqual(result,payload);
}

// Exact physical-row binding for selected TABLES and OBJECTS source profiles.
// TABLES currently exposes no per-scalar physical-span callback, so this joins
// the identity census record to the same-read raw callback by comparing every
// retained scalar against the whole-source fields and record boundaries.
bool wholeDxfSourceRecordMatchesRaw(const WholeSourceV2::Source& whole,
        const DRW_DxfIdentitySource::Record& record,DRW::Version version,
        const DRW_RawDxfObject& raw,std::size_t selectedGroup=DRW_DxfIdentitySource::NoIndex,
        WholeSourceV2::Field* selectedField=nullptr) noexcept {
    if(whole.state()!=WholeSourceV2::State::ThroughEof||whole.version()!=version
        ||record.name.empty()||raw.name!=record.name||raw.m_version!=version
        ||raw.hasRawValues==whole.binary()||raw.groups.size()!=raw.rawValues.size()
        ||!record.marker.ordinal||record.endMarker.ordinal<=record.marker.ordinal
        ||record.endMarker.ordinal>whole.fieldCount())return false;
    const auto sameSpan=[](const DRW_DxfPhysicalRecordSpan& span,
            const WholeSourceV2::Field& field) noexcept {
        return span.ordinal==field.ordinal&&span.beginOffset==field.begin
            &&span.endOffset==field.end;
    };
    const auto opening=whole.field(record.marker.ordinal-1u);
    if(!whole.bounds(opening)||opening.code!=0||opening.kind!=DxfReadRecordView::Text
        ||whole.value(opening)!=record.name||!sameSpan(record.marker,opening))return false;
    std::size_t group=0u,priorEnd=record.marker.endOffset;
    for(std::size_t ordinal=record.marker.ordinal+1u;ordinal<record.endMarker.ordinal;++ordinal) {
        if(ordinal==0u||ordinal>whole.fieldCount())return false;
        const auto field=whole.field(ordinal-1u);
        if(!whole.bounds(field)||field.ordinal!=ordinal||field.begin!=priorEnd
            ||field.end<=field.begin||field.end>record.endMarker.beginOffset||field.code==0)return false;
        priorEnd=field.end;
        if(field.ignored||field.code==999) {
            if(field.code!=999)return false;
            continue;
        }
        if(group>=raw.groups.size())return false;
        const auto& value=raw.groups[group];
        if(value.code()!=field.code)return false;
        if(!whole.binary()) {
            if(raw.rawValues[group].size()>whole.peakBytes()
                ||whole.raw(field)!=raw.rawValues[group])return false;
        } else if(!raw.rawValues[group].empty())return false;
        switch(field.kind) {
        case DxfReadRecordView::Integer:
            if(value.type()!=DRW_Variant::INTEGER||value.i_val()!=field.integer)return false;
            break;
        case DxfReadRecordView::WideInteger:
            if(value.type()!=DRW_Variant::INTEGER64||value.i64_val()!=field.wide)return false;
            break;
        case DxfReadRecordView::Real:
            if(value.type()!=DRW_Variant::DOUBLE
                ||std::memcmp(&value.content.d,&field.real,sizeof(double))!=0)return false;
            break;
        case DxfReadRecordView::Text:
            if(value.type()!=DRW_Variant::STRING||!value.content.s
                ||value.content.s->size()>whole.peakBytes()
                ||*value.content.s!=whole.value(field))return false;
            break;
        case DxfReadRecordView::Binary: {
            const bool binaryCode=field.code==1004||(field.code>=310&&field.code<=319);
            if(!binaryCode||value.type()!=DRW_Variant::STRING||!value.content.s
                ||value.content.s->size()>whole.peakBytes()
                ||*value.content.s!=whole.value(field))return false;
            break;
        }
        default:return false;
        }
        if(group==selectedGroup&&selectedField)*selectedField=field;
        ++group;
    }
    if(priorEnd!=record.endMarker.beginOffset||group!=raw.groups.size())return false;
    if(selectedGroup!=DRW_DxfIdentitySource::NoIndex&&selectedGroup>=group)return false;
    const auto closing=whole.field(record.endMarker.ordinal-1u);
    return whole.bounds(closing)&&closing.code==0&&closing.kind==DxfReadRecordView::Text
        &&sameSpan(record.endMarker,closing);
}

bool mlineSourceRecordMatchesRaw(const WholeSourceV2::Source& whole,
        const DRW_DxfIdentitySource::Record& record,
        const DRW_RawDxfObject& raw) noexcept {
    using Identity=DRW_DxfIdentitySource;
    if(whole.state()!=WholeSourceV2::State::ThroughEof||whole.version()!=DRW::AC1027
        ||record.kind!=Identity::Kind::Object||record.name!="MLINESTYLE"
        ||raw.name!="MLINESTYLE"||raw.m_version!=whole.version()
        ||raw.hasRawValues==whole.binary()||raw.groups.size()!=raw.rawValues.size()
        ||!record.marker.ordinal
        ||record.endMarker.ordinal<=record.marker.ordinal
        ||record.endMarker.ordinal>whole.fieldCount())return false;
    const auto sameSpan=[](const DRW_DxfPhysicalRecordSpan& a,
            const WholeSourceV2::Field& b) noexcept {
        return a.ordinal==b.ordinal&&a.beginOffset==b.begin&&a.endOffset==b.end;
    };
    const auto opening=whole.field(record.marker.ordinal-1u);
    if(!whole.bounds(opening)||opening.code!=0||opening.kind!=DxfReadRecordView::Text
        ||whole.value(opening)!="MLINESTYLE"||!sameSpan(record.marker,opening))return false;
    std::size_t group=0u,priorEnd=record.marker.endOffset;
    for(std::size_t ordinal=record.marker.ordinal+1u;ordinal<record.endMarker.ordinal;++ordinal) {
        if(ordinal==0u||ordinal>whole.fieldCount())return false;
        const auto field=whole.field(ordinal-1u);
        if(!whole.bounds(field)||field.ordinal!=ordinal||field.begin!=priorEnd
            ||field.end<=field.begin||field.end>record.endMarker.beginOffset||field.code==0)return false;
        priorEnd=field.end;
        if(field.ignored||field.code==999) {
            if(field.code!=999)return false;
            continue;
        }
        if(group>=raw.groups.size())return false;
        const auto& value=raw.groups[group];
        if(value.code()!=field.code)return false;
        if(!whole.binary()) {
            if(raw.rawValues[group].size()>whole.peakBytes()
                ||whole.raw(field)!=raw.rawValues[group])return false;
        } else if(!raw.rawValues[group].empty())return false;
        switch(field.kind) {
        case DxfReadRecordView::Integer:
            if(value.type()!=DRW_Variant::INTEGER||value.i_val()!=field.integer)return false;
            break;
        case DxfReadRecordView::WideInteger:
            if(value.type()!=DRW_Variant::INTEGER64||value.i64_val()!=field.wide)return false;
            break;
        case DxfReadRecordView::Real:
            if(value.type()!=DRW_Variant::DOUBLE
                ||std::memcmp(&value.content.d,&field.real,sizeof(double))!=0)return false;
            break;
        case DxfReadRecordView::Text:
            if(value.type()!=DRW_Variant::STRING||!value.content.s
                ||value.content.s->size()>whole.peakBytes()
                ||*value.content.s!=whole.value(field))return false;
            break;
        default:return false;
        }
        ++group;
    }
    if(priorEnd!=record.endMarker.beginOffset||group!=raw.groups.size())return false;
    const auto closing=whole.field(record.endMarker.ordinal-1u);
    return whole.bounds(closing)&&closing.code==0&&closing.kind==DxfReadRecordView::Text
        &&sameSpan(record.endMarker,closing);
}

// Geometry equivalence needs a known schema, not just equal modeled fields.
// The ordinary transport path still retains unqualified extensions.
bool mlineRetargetCoreBody(const DRW_RawDxfObject& raw,bool& ownerReactor) noexcept {
    ownerReactor=false;
    unsigned selves=0u,owners=0u,markers=0u,groups=0u,links=0u;
    bool application=false;
    if (!raw.handle || !raw.parentHandle || !asciiIdentifierEquals(raw.name,"MLINESTYLE")) return false;
    for (const auto& field:raw.groups) {
        const int code=field.code();
        if (code==999) continue;
        if (code==102) {
            if (markers || field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (*field.content.s=="{ACAD_REACTORS" && !application && ++groups==1u) application=true;
            else if (*field.content.s=="}" && application && links==1u) {application=false;ownerReactor=true;}
            else return false;
            continue;
        }
        if (application) {
            std::uint64_t handle=0u;
            if (code!=330 || ++links!=1u || !dx_standard_output::handleValue(field,handle)
                || handle!=raw.parentHandle) return false;
            continue;
        }
        if (code==5 || code==330) {
            std::uint64_t handle=0u;
            if (markers || !dx_standard_output::handleValue(field,handle)) return false;
            if (code==5) {if (++selves!=1u || handle!=raw.handle) return false;}
            else if (++owners!=1u || handle!=raw.parentHandle) return false;
            continue;
        }
        if (code==100) {
            if (++markers!=1u || field.type()!=DRW_Variant::STRING || !field.content.s
                || *field.content.s!="AcDbMlineStyle") return false;
            continue;
        }
        if (!markers || (code!=2 && code!=3 && code!=70 && code!=62 && code!=51
            && code!=52 && code!=71 && code!=49 && code!=6)) return false;
    }
    return !application && selves==1u && owners==1u && markers==1u;
}

bool mlineRetargetGeometryKnown(const DRW_MLineStyle& value) noexcept {
    // Only documented geometry flag meanings participate in this profile.
    return mlineFlagInRange(value.flags)
        && (static_cast<std::uint16_t>(value.flags)&~0x0773u)==0u;
}

bool mlineRetargetGeometryEqual(const DRW_MLineStyle& original,const DRW_MLineStyle& target) noexcept {
    if (!mlineRetargetGeometryKnown(original) || !mlineRetargetGeometryKnown(target)
        || !mlineFlagBitsEqual(original.flags,target.flags)
        || !retainedDoubleEqual(original.startAngle,target.startAngle)
        || !retainedDoubleEqual(original.endAngle,target.endAngle)
        || original.elements.size()!=target.elements.size()) return false;
    for (std::size_t i=0u;i<original.elements.size();++i)
        if (!retainedDoubleEqual(original.elements[i].offset,target.elements[i].offset)) return false;
    return true;
}

bool mlineRetargetGeometryOffsetsCompatible(const DRW_MLineStyle& original,
        const DRW_MLineStyle& target) noexcept {
    return mlineRetargetGeometryKnown(original) && mlineRetargetGeometryKnown(target)
        && mlineFlagBitsEqual(original.flags,target.flags)
        && retainedDoubleEqual(original.startAngle,target.startAngle)
        && retainedDoubleEqual(original.endAngle,target.endAngle)
        && original.elements.size()==target.elements.size();
}

bool mlineRetargetGeometryProjectionCompatible(const DRW_MLineStyle& original,
        const DRW_MLineStyle& target) noexcept {
    if (!mlineRetargetGeometryKnown(original) || !mlineRetargetGeometryKnown(target)
        || !mlineFlagBitsEqual(original.flags,target.flags)
        || original.elements.size()!=target.elements.size()
        || !std::isfinite(original.startAngle) || !std::isfinite(original.endAngle)
        || !std::isfinite(target.startAngle) || !std::isfinite(target.endAngle)) return false;
    return true;
}

bool mlineRetargetGeometryAppendCompatible(const DRW_MLineStyle& original,
        const DRW_MLineStyle& target) noexcept {
    if (!mlineRetargetGeometryKnown(original) || !mlineRetargetGeometryKnown(target)
        || original.flags!=2 || target.flags!=2 || !mlineFlagBitsEqual(original.flags,target.flags)
        || !retainedDoubleEqual(original.startAngle,target.startAngle)
        || !retainedDoubleEqual(original.endAngle,target.endAngle)
        || original.elements.size()<2u || original.elements.size()>=UINT8_MAX
        || target.elements.size()<=original.elements.size() || target.elements.size()>UINT8_MAX) return false;
    for (std::size_t i=0u;i<original.elements.size();++i)
        if (!retainedDoubleEqual(original.elements[i].offset,target.elements[i].offset)) return false;
    return true;
}

bool mlineRetargetGeometryRemovalCompatible(const DRW_MLineStyle& original,
        const DRW_MLineStyle& target) noexcept {
    // Retargeting may select an ordered subset of a separately named style.
    // Keep the first profile narrow: open, unfilled MLINEs with unchanged
    // miter geometry and at least one retained element.
    return mlineRetargetGeometryKnown(original) && mlineRetargetGeometryKnown(target)
        && original.flags==2 && target.flags==2 && mlineFlagBitsEqual(original.flags,target.flags)
        && retainedDoubleEqual(original.startAngle,target.startAngle)
        && retainedDoubleEqual(original.endAngle,target.endAngle)
        && original.elements.size()>=2u && original.elements.size()<=UINT8_MAX
        && !target.elements.empty() && target.elements.size()<original.elements.size()
        && target.elements.size()<=UINT8_MAX;
}

bool mlineRetargetElementsRemoved(const DRW_MLineStyle& before,const DRW_MLineStyle& after,
        std::array<std::size_t,UINT8_MAX>& survivorIndices) noexcept {
    if (!mlineRetargetGeometryRemovalCompatible(before,after)) return false;
    std::size_t cursor=0u;
    for (std::size_t i=0u;i<after.elements.size();++i) {
        while (cursor<before.elements.size()
            && (!std::isfinite(before.elements[cursor].offset)
                || !std::isfinite(after.elements[i].offset)
                || !retainedDoubleEqual(before.elements[cursor].offset,after.elements[i].offset))) ++cursor;
        if (cursor==before.elements.size()) return false;
        survivorIndices[i]=cursor++;
    }
    return true;
}

bool mlineProjectionOpenAndUncut(const DRW_MLine& value) noexcept {
    // DXF group 71 bit 1 says vertices exist, bit 2 closes the polyline, and
    // bits 4/8 suppress the start/end caps. Cap suppression does not add cuts
    // to the per-vertex element parameter arrays projected below.
    if (value.openClosed < 0 || value.openClosed > 0x0F) return false;
    const auto flags = static_cast<unsigned>(value.openClosed);
    return (flags & 0x01u) != 0u && (flags & 0x02u) == 0u;
}

bool mlineRetargetCommonOutputEqual(const DRW_MLine& model,const DRW_MLine& actual,
        dxfRW& writer,std::uint32_t handle,std::uint32_t owner,DRW::Version version) {
    // These temporaries are covered by the precharged consumer allowance.
    DRW_MLine projected=model;projected.handle=handle;projected.parentHandle=owner;
    const auto* context=writer.getWritingContext();
    if (!context) return false;
    const auto map=[&](std::uint32_t source,std::uint32_t& output) noexcept {
        output=0u;if (!source) return true;
        if (context->ambiguousSourceHandles.count(source)) return false;
        output=writer.remapHandle(source);bool bound=output!=source;
        for (const auto* aliases:{&context->sourceHandleToWrittenTableMap,
                &context->sourceHandleToWrittenObjectMap,&context->sourceHandleToMintedMap}) {
            const auto found=aliases->find(source);if (found==aliases->end()) continue;
            if (bound && output!=found->second) return false;
            output=found->second;bound=true;
        }
        return output!=0u && output!=DRW::NoHandle;
    };
    if ((model.material!=DRW::MaterialByLayer && !map(model.material,projected.material))
        || !map(model.fullVisualStyleHandle,projected.fullVisualStyleHandle)) return false;
    // The core physical schema excludes app/XDATA/proxy carriers. Keep their
    // state and un-emitted/private fields strict; plotStyle is emitted literally.
    return dxfAttdef::Decoder::sameEntityModel(projected,actual,[&](const auto& a,const auto& b) noexcept {
        return standardDwgVariantEqual(a,b,version);
    });
}

bool mlineDictionaryKeysEqual(const DRW_Dictionary& original,const DRW_Dictionary& requested,
        const std::unordered_set<std::uint32_t>& styles,DRW::Version version) {
    if (!standardDwgCommonEqual(original,requested,version) || original.countCap || requested.countCap
        || !original.hasCompleteDxfEntries() || !requested.hasCompleteDxfEntries()
        || original.hardOwner!=requested.hardOwner || original.cloning!=requested.cloning
        || original.m_entries.size()!=requested.m_entries.size()) return false;
    std::unordered_set<UTF8STRING> keys;std::unordered_set<std::uint32_t> targets;
    for (std::size_t i=0u;i<original.m_entries.size();++i) {
        const auto& a=original.m_entries[i];const auto& b=requested.m_entries[i];
        if (a.m_handle!=b.m_handle || a.m_dxfHandleCode!=b.m_dxfHandleCode
            || b.m_name.empty() || !DRW_TextCodec::isUtf8ScalarText(b.m_name)
            || std::any_of(b.m_name.begin(),b.m_name.end(),[](unsigned char c){return c<32u || c==127u;})
            || !keys.insert(layoutSymbolKey(b.m_name)).second) return false;
        if (styles.count(a.m_handle)) { if (!targets.insert(a.m_handle).second) return false; }
        else if (a.m_name!=b.m_name) return false;
    }
    return true;
}

struct MlineAuthorityShape {
    unsigned depth{0u},selves{0u},owners{0u},names{0u},targets{0u},markers{0u};
    std::uint32_t target{0u};
    bool body{false},xdata{false};
    static bool textCode(int code) noexcept {
        return code==102 || code==100 || code==2 || code==5 || code==330 || code==340;
    }
    bool accept(int code,std::string_view text) {
        if (code==999) return true;
        if (code==102) {
            if (text=="}") {if (!depth) return false;--depth;}
            else if (!text.empty() && text.front()=='{') {
                if (++depth>DRW::kMaxDxfApplicationGroupNesting) return false;
            } else return false;
            return true;
        }
        if (depth) return true;
        if (code>=1000) {xdata=true;body=false;return true;}
        if (xdata) return false;
        if (code==100) {
            body=text=="AcDbMline";
            if (body && ++markers!=1u) return false;
        } else if (code==2) {
            if (!body || ++names!=1u) return false;
        } else if (code==5 || code==330 || code==340) {
            std::uint64_t handle=0u;
            const auto parsed=std::from_chars(text.data(),text.data()+text.size(),handle,16);
            if (text.empty() || parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size()
                || !handle || handle>UINT32_MAX) return false;
            if (code==5) {if (body || ++selves!=1u) return false;}
            if (code==330) {if (body || ++owners!=1u) return false;}
            if (code==340) {if (!body || ++targets!=1u) return false;target=static_cast<std::uint32_t>(handle);}
        }
        return true;
    }
    bool complete() const noexcept {
        return !depth && selves==1u && owners==1u && names==1u && targets==1u && markers==1u;
    }
};
bool mlineAuthorityFields(const std::vector<DRW_Variant>& groups) {
    MlineAuthorityShape shape;
    for (const auto& field:groups) {
        const bool text=MlineAuthorityShape::textCode(field.code());
        if (text && (field.type()!=DRW_Variant::STRING || !field.content.s)) return false;
        if (!shape.accept(field.code(),text?std::string_view(*field.content.s):std::string_view{})) return false;
    }
    return shape.complete();
}
struct MlineRetargetConsumerCore {
    unsigned stage{0u};
    bool accept(int code,std::string_view text={}) noexcept {
        if (code==999) return true;
        if (code==100) {
            if (stage==0u && text=="AcDbEntity") {stage=1u;return true;}
            if (stage==1u && text=="AcDbMline") {stage=2u;return true;}
            return false;
        }
        if (stage==0u) return code==5 || code==330;
        if (stage==1u) return code==67 || code==8 || code==6 || code==62 || code==48
            || code==60 || code==370 || code==420 || code==430 || code==440
            || code==284 || code==347 || code==348 || code==390;
        return code==2 || code==340 || code==40 || code==70 || code==71 || code==72 || code==73
            || code==10 || code==20 || code==30 || code==210 || code==220 || code==230
            || code==11 || code==21 || code==31 || code==12 || code==22 || code==32
            || code==13 || code==23 || code==33 || code==74 || code==41 || code==75 || code==42;
    }
};
bool mlineRetargetConsumerFields(const std::vector<DRW_Variant>& groups) noexcept {
    MlineRetargetConsumerCore core;
    for (const auto& field:groups) {
        const auto text=field.type()==DRW_Variant::STRING && field.content.s
            ? std::string_view(*field.content.s) : std::string_view{};
        if (!core.accept(field.code(),text)) return false;
    }
    return core.stage==2u;
}
bool mlineAuthorityBody(const dxfRW::DxfObjectsWriteView& view,std::string_view body,bool retarget=false) {
    dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
    auto budget=std::make_shared<DxfReadRetainedBudget>(DRW::kMaxDxfBinaryPayloadBytes);
    auto reader=dx_standard_output::readerFor(input,view,budget);
    if (!reader) return false;
    MlineAuthorityShape shape;MlineRetargetConsumerCore core;
    while (buffer.position()<body.size()) {
        int code=0;
        if (!reader->readRec(&code) || code==0
            || (retarget && !core.accept(code,code==100?reader->getStringView():std::string_view{}))
            || !shape.accept(code,MlineAuthorityShape::textCode(code)?reader->getStringView():std::string_view{})) return false;
    }
    return !budget->exceeded() && shape.complete() && (!retarget || core.stage==2u);
}

bool mlineGeometryEqual(const DRW_MLine& a,const DRW_MLine& b,bool output=false) noexcept {
    const auto coord=[](const DRW_Coord& x,const DRW_Coord& y) {
        return retainedDoubleEqual(x.x,y.x)&&retainedDoubleEqual(x.y,y.y)&&retainedDoubleEqual(x.z,y.z);
    };
    if (!retainedDoubleEqual(a.scale,b.scale) || a.justification!=b.justification || a.openClosed!=b.openClosed
        || a.numLines!=b.numLines || (output?a.vertlist.size()!=b.numVerts:a.numVerts!=b.numVerts)
        || !coord(a.basePoint,b.basePoint) || !coord(a.extPoint,b.extPoint) || a.vertlist.size()!=b.vertlist.size()) return false;
    const auto parameters=[](const auto& x,const auto& y) {
        if (x.size()!=y.size()) return false;
        for (std::size_t i=0u;i<x.size();++i) {
            if (x[i].size()!=y[i].size()) return false;
            for (std::size_t j=0u;j<x[i].size();++j) if (!retainedDoubleEqual(x[i][j],y[i][j])) return false;
        }
        return true;
    };
    for (std::size_t i=0u;i<a.vertlist.size();++i) {
        const auto& x=a.vertlist[i];const auto& y=b.vertlist[i];
        if (!coord(x.position,y.position)||!coord(x.vertexDir,y.vertexDir)||!coord(x.miterDir,y.miterDir)
            || !parameters(x.segParms,y.segParms)||!parameters(x.areaFillParms,y.areaFillParms)) return false;
    }
    return true;
}

// Recompute the first, miter-distance parameter for an admitted open and
// uncut MLINE. A selected AC1027 two-element/three-vertex fill profile may
// carry the same simple miter/zero-start pair in group 42; the DXF reference
// defines those values with the same parameterization as group 41. Keep cut
// intervals and all other fill profiles refused. Preserve documented
// start/end-cap suppression flags on selected AC1027 angle/offset retarget and
// consumed-style edit paths. This is not a general MLINE regeneration
// algorithm.
bool mlineReprojectUncut(const DRW_MLine& original,const DRW_MLineStyle& before,
        const DRW_MLineStyle& after,DRW_MLine& output,bool appendElement=false,bool removeElements=false,
        bool retargetAngles=false,bool retargetStyleRemoval=false,bool retargetOffsets=false,
        bool appendCapFlags=false,bool removeCapFlags=false,bool consumedOffsetCapFlags=false,
        bool simpleFillOffsetEdit=false) {
    const bool appended=appendElement && after.elements.size()>before.elements.size();
    const bool removed=removeElements && before.elements.size()>after.elements.size() && !after.elements.empty();
    std::array<std::size_t,UINT8_MAX> survivorIndices{};
    if (!mlineProjectionOpenAndUncut(original)
        || (original.openClosed!=1 && !retargetAngles && !retargetOffsets
            && !appendCapFlags && !removeCapFlags && !consumedOffsetCapFlags
            && !simpleFillOffsetEdit)
        || (original.justification!=1u && original.justification!=2u)
        || !std::isfinite(original.scale) || original.scale<=0.0
        || original.numLines<2u || original.numLines!=before.elements.size()
        || (appendElement && (!appended || removeElements)) || (removeElements && !removed)
        || (retargetAngles && (appended || removed))
        || (retargetOffsets && (retargetAngles || appended || removed))
        || (appendCapFlags && (!appended || removed || retargetAngles || retargetOffsets))
        || (removeCapFlags && (!removed || appended || retargetAngles || retargetOffsets || appendCapFlags))
        || (consumedOffsetCapFlags && (appended || removed || retargetAngles || retargetOffsets
            || before.elements.size()<2u || before.elements.size()>UINT8_MAX
            || after.elements.size()!=before.elements.size()
            || (original.openClosed!=5 && original.openClosed!=9 && original.openClosed!=13)))
        || (simpleFillOffsetEdit && (appended || removed || retargetAngles || retargetStyleRemoval
            || retargetOffsets || before.elements.size()<2u || before.elements.size()>UINT8_MAX
            || after.elements.size()!=before.elements.size()
            || (original.openClosed!=1 && original.openClosed!=5
                && original.openClosed!=9 && original.openClosed!=13)
            || original.vertlist.size()<2u || original.vertlist.size()>4u))
        || (appended && after.elements.size()>std::numeric_limits<std::uint16_t>::max())
        || (!appended && !removed && before.elements.size()!=after.elements.size())
        || original.vertlist.size()<2u
        || original.vertlist.size()!=original.numVerts || before.flags!=2 || after.flags!=2
        || !mlineRetargetGeometryKnown(before) || !mlineRetargetGeometryKnown(after)
        || !mlineFlagBitsEqual(before.flags,after.flags)
        || (!retargetAngles && (!retainedDoubleEqual(before.startAngle,after.startAngle)
            || !retainedDoubleEqual(before.endAngle,after.endAngle)))) return false;
    if (!appended && !removed) {
        if (retargetAngles) {
            if (!mlineRetargetGeometryProjectionCompatible(before,after)) return false;
        } else if (!mlineRetargetGeometryOffsetsCompatible(before,after)) return false;
    } else if (appended) {
        for (std::size_t i=0u;i<before.elements.size();++i)
            if (!retainedDoubleEqual(before.elements[i].offset,after.elements[i].offset)) return false;
    } else if (!(retargetStyleRemoval
            ?mlineRetargetElementsRemoved(before,after,survivorIndices)
            :mlineElementsRemoved(before,after,survivorIndices))) {
        return false;
    }
    const auto norm=[](const DRW_Coord& v) {return std::hypot(std::hypot(v.x,v.y),v.z);};
    const auto dot=[](const DRW_Coord& a,const DRW_Coord& b) {return a.x*b.x+a.y*b.y+a.z*b.z;};
    const auto close=[](double a,double b) {return std::isfinite(a)&&std::isfinite(b)
        && std::fabs(a-b)<=1e-10*(1.0+(std::max)(std::fabs(a),std::fabs(b)));};
    const auto unit=[&](const DRW_Coord& v) {return close(norm(v),1.0);};
    if (!unit(original.extPoint)) return false;
    const auto vectorClose=[&](const DRW_Coord& a,const DRW_Coord& b) {
        return close(a.x,b.x)&&close(a.y,b.y)&&close(a.z,b.z);
    };
    const auto cross=[](const DRW_Coord& a,const DRW_Coord& b) {
        return DRW_Coord(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);
    };
    if (!vectorClose(original.basePoint,original.vertlist.front().position)
        || !std::isfinite(before.startAngle) || !std::isfinite(before.endAngle)) return false;
    constexpr double pi=3.141592653589793238462643383279502884;
    for (std::size_t i=0u;i<original.vertlist.size();++i) {
        const auto& vertex=original.vertlist[i];
        if (i+1u<original.vertlist.size()) {
            const auto& next=original.vertlist[i+1u].position;
            const DRW_Coord delta(next.x-vertex.position.x,next.y-vertex.position.y,next.z-vertex.position.z);
            const double length=norm(delta);
            if (!std::isfinite(length)||length<=1e-9
                || !vectorClose(vertex.vertexDir,DRW_Coord(delta.x/length,delta.y/length,delta.z/length))) return false;
        } else if (!vectorClose(vertex.vertexDir,original.vertlist[i-1u].vertexDir)) return false;
        DRW_Coord expected;
        if (i==0u || i+1u==original.vertlist.size()) {
            const double angle=(i==0u?before.startAngle:before.endAngle)*pi/180.0;
            const auto perpendicular=cross(original.extPoint,vertex.vertexDir);
            expected=DRW_Coord(std::cos(angle)*vertex.vertexDir.x+std::sin(angle)*perpendicular.x,
                std::cos(angle)*vertex.vertexDir.y+std::sin(angle)*perpendicular.y,
                std::cos(angle)*vertex.vertexDir.z+std::sin(angle)*perpendicular.z);
        } else {
            const auto& previous=original.vertlist[i-1u].vertexDir;
            const DRW_Coord sum(previous.x+vertex.vertexDir.x,previous.y+vertex.vertexDir.y,
                previous.z+vertex.vertexDir.z);
            const double length=norm(sum);
            if (!std::isfinite(length)||length<=1e-9) return false;
            expected=cross(original.extPoint,DRW_Coord(sum.x/length,sum.y/length,sum.z/length));
        }
        if (!vectorClose(vertex.miterDir,expected)) return false;
    }
    double beforeShift=0.0,afterShift=0.0;
    if (original.justification==2u) {
        double beforeMin=before.elements.front().offset,afterMin=after.elements.front().offset;
        for (const auto& element:before.elements) beforeMin=(std::min)(beforeMin,element.offset);
        for (const auto& element:after.elements) afterMin=(std::min)(afterMin,element.offset);
        beforeShift=-beforeMin;afterShift=-afterMin;
    }
    for (const auto& element:before.elements) if (!std::isfinite(element.offset)) return false;
    for (const auto& element:after.elements) if (!std::isfinite(element.offset)) return false;
    output=original;
    if (appended || removed) output.numLines=static_cast<std::uint16_t>(after.elements.size());
    for (std::size_t v=0u;v<original.vertlist.size();++v) {
        const auto& input=original.vertlist[v];auto& projected=output.vertlist[v];
        const auto& normal=original.extPoint;const auto& direction=input.vertexDir;const auto& sourceMiter=input.miterDir;
        if (!unit(direction)||!unit(sourceMiter)||!close(dot(normal,direction),0.0)
            ||!close(dot(normal,sourceMiter),0.0)
            ||input.segParms.size()!=before.elements.size()
            ||input.areaFillParms.size()!=before.elements.size()) return false;
        const auto signedMiterFor=[&](const DRW_Coord& miter) {
            return (normal.y*direction.z-normal.z*direction.y)*miter.x
                +(normal.z*direction.x-normal.x*direction.z)*miter.y
                +(normal.x*direction.y-normal.y*direction.x)*miter.z;
        };
        const double sourceSignedMiter=signedMiterFor(sourceMiter);
        if (!std::isfinite(sourceSignedMiter)||sourceSignedMiter<=1e-9) return false;
        DRW_Coord targetMiter=sourceMiter;
        if (retargetAngles && (v==0u || v+1u==original.vertlist.size())) {
            const double angle=(v==0u?after.startAngle:after.endAngle)*pi/180.0;
            const auto perpendicular=cross(normal,direction);
            targetMiter=DRW_Coord(std::cos(angle)*direction.x+std::sin(angle)*perpendicular.x,
                std::cos(angle)*direction.y+std::sin(angle)*perpendicular.y,
                std::cos(angle)*direction.z+std::sin(angle)*perpendicular.z);
        }
        const double targetSignedMiter=signedMiterFor(targetMiter);
        if (!unit(targetMiter)||!close(dot(normal,targetMiter),0.0)
            ||!std::isfinite(targetSignedMiter)||targetSignedMiter<=1e-9) return false;
        if (retargetAngles) projected.miterDir=targetMiter;
        for (std::size_t i=0u;i<before.elements.size();++i) {
            const auto& segment=input.segParms[i];
            const auto& fill=input.areaFillParms[i];
            if (segment.size()!=2u || !retainedDoubleEqual(segment[1],0.0)) return false;
            if (simpleFillOffsetEdit) {
                if (fill.size()!=2u || !retainedDoubleEqual(fill[1],0.0)) return false;
            } else if (!fill.empty()) return false;
            const double expected=(before.elements[i].offset+beforeShift)*original.scale/sourceSignedMiter;
            if (!close(segment[0],expected)
                || (simpleFillOffsetEdit && !close(fill[0],expected))) return false;
            if (!removed && i<after.elements.size()) {
                const double replacement=(after.elements[i].offset+afterShift)*original.scale/targetSignedMiter;
                if (!std::isfinite(replacement)) return false;
                projected.segParms[i][0]=replacement;
                if (simpleFillOffsetEdit) projected.areaFillParms[i][0]=replacement;
            }
        }
        if (appended) {
            for (std::size_t i=before.elements.size();i<after.elements.size();++i) {
                const double replacement=(after.elements[i].offset+afterShift)*original.scale/targetSignedMiter;
                if (!std::isfinite(replacement)) return false;
                projected.segParms.emplace_back(2u,0.0);
                projected.segParms.back()[0]=replacement;
                projected.areaFillParms.emplace_back();
            }
        }
        if (removed) {
            for (std::size_t i=0u;i<after.elements.size();++i) {
                const double replacement=(after.elements[i].offset+afterShift)*original.scale/targetSignedMiter;
                if (!std::isfinite(replacement)) return false;
                projected.segParms[i][0]=replacement;
                projected.segParms[i][1]=input.segParms[survivorIndices[i]][1];
            }
            projected.segParms.resize(after.elements.size());
            projected.areaFillParms.resize(after.elements.size());
        }
    }
    return true;
}
} // namespace

bool dx_iface::prepareDwgMLineStyles(DRW::Version version) noexcept {
    m_dwgMLineStyleOutputSources.clear();
    m_dwgMLineStyleOutputOwner = nullptr;
    m_dwgMLineStyleOutputGeneration = 0u;
    m_dwgMLineStylesInspected = false;
    const auto skipProfile = [this](const char* reason) {
        if (m_debugDwgOutputQualification)
            std::cerr << "MLINESTYLE DWG output profile skipped: "
                      << reason << '\n';
        return true;
    };
    if (cData == nullptr)
        return false;
    // R13 has no dictionary cloning field. Require a source-presence-aware
    // target projection and independent duplicate-merge semantics before
    // qualifying its opaque MLINESTYLE callback for complete output.
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1012)
        return skipProfile("R13 dictionary cloning semantics remain unqualified");
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1014
            && cData->sourceVersion != DRW::AC1015
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024
            && cData->sourceVersion != DRW::AC1027
            && cData->sourceVersion != DRW::AC1032)
        || (cData->sourceVersion == DRW::AC1014 && version != DRW::AC1014)
        || (version != DRW::AC1024
            && !(cData->sourceVersion == DRW::AC1014
                && version == DRW::AC1014)
            && !(cData->sourceVersion == DRW::AC1015
                && version == DRW::AC1015)
            && !(cData->sourceVersion == DRW::AC1021
                && version == DRW::AC1021)
            && !(cData->sourceVersion == DRW::AC1027
                && version == DRW::AC1027)
            && !(cData->sourceVersion == DRW::AC1032
                && version == DRW::AC1032))
        || m_extensionMLineStyleHandles.empty())
        return skipProfile("version or no selected source style");

    // Admit only the source-backed STANDARD profiles in the tracked
    // witnesses. AC1032 additionally binds every element handle to a unique
    // ByLayer LTYPE source record; other MLINESTYLE bodies continue through
    // the existing writer without qualifying their opaque callbacks.
    if (m_extensionMLineStyleHandles.size() != 1u
        || cData->mLineStyles.size() != 1u
        || !cData->hasNamedObjectDictionary
        || !cData->hasSingleSuccessfulNamedResourceImport())
        return skipProfile("selected style census or import receipt");
    const DRW_MLineStyle& style = cData->mLineStyles.front();
    const bool expectedStyleName =
        (cData->sourceVersion == DRW::AC1014
         || cData->sourceVersion == DRW::AC1015
         || cData->sourceVersion == DRW::AC1027)
            ? (style.name == "Standard" || (cData->sourceVersion == DRW::AC1014 && style.name == "STANDARD"))
            : style.name == "STANDARD";
    if (!expectedStyleName || style.elements.size() != 2u
        || style.flags != 0 || !style.description.empty()
        || style.handle != m_extensionMLineStyleHandles.front()
        || style.handle == 0u || style.handle == DRW::NoHandle
        || style.parentHandle > UINT32_MAX
        || style.xDictHandle != 0u || !style.reactorHandles.size()
        || style.hasDataStorageBinaryData() || style.hasDwgCommonLinkTail()
        || !style.appData.empty() || !style.extData.empty()
        || !style.pendingAppIdResolutions.empty()
        || !style.pendingLayerRefResolutions.empty()
        || style.fillColor != 256 || style.fillColor24 != -1
        || style.fillColorMethod != 192u || style.fillColorFlags != 0u
        || !style.fillColorName.empty() || !style.fillColorBookName.empty()
        || style.fillColorDwgIndex != 0u
        || !std::isfinite(style.startAngle)
        || !std::isfinite(style.endAngle))
        return skipProfile("STANDARD style typed fields");
    // AC1027 output qualification is bounded to the peer-differenced Cover
    // MLINESTYLE profile: handle 0x18, owner 0x17, two BYLAYER elements.
    if (cData->sourceVersion == DRW::AC1027
        && (style.handle != 0x18u || style.parentHandle != 0x17u
            || style.name != "Standard" || style.flags != 0
            || !style.description.empty()
            || style.startAngle != 90.0 || style.endAngle != 90.0
            || style.elements[0].offset != 0.5
            || style.elements[1].offset != -0.5))
        return skipProfile("AC1027 peer-differenced body");
    std::vector<std::pair<std::uint32_t, std::string>> linetypeDependencies;
    for (const DRW_MLineElement& element : style.elements) {
        if (!std::isfinite(element.offset) || element.color != 256
            || element.color24 != -1 || element.colorMethod != 192u
            || element.colorFlags != 0u || !element.colorName.empty()
            || !element.colorBookName.empty() || element.colorDwgIndex != 0u
            || !element.linetype.empty())
            return skipProfile("element typed fields");
        if (cData->sourceVersion == DRW::AC1032) {
            if (element.linetypeHandle == 0u
                || element.linetypeHandle == DRW::NoHandle)
                return skipProfile("AC1032 element LTYPE handle");
            const auto lineType = std::find_if(
                cData->lineTypes.begin(), cData->lineTypes.end(),
                [&element](const DRW_LType& candidate) {
                    return candidate.handle == element.linetypeHandle;
                });
            if (lineType == cData->lineTypes.end()
                || lineType->name != "ByLayer"
                || std::count_if(cData->lineTypes.begin(),
                    cData->lineTypes.end(), [&element](
                        const DRW_LType& candidate) {
                            return candidate.handle
                                == element.linetypeHandle;
                        }) != 1u)
                return skipProfile("AC1032 element ByLayer LTYPE source");
            const auto existing = std::find_if(
                linetypeDependencies.begin(), linetypeDependencies.end(),
                [&element](const auto& dependency) {
                    return dependency.first == element.linetypeHandle;
                });
            if (existing == linetypeDependencies.end())
                linetypeDependencies.emplace_back(
                    element.linetypeHandle, lineType->name);
            else if (existing->second != lineType->name)
                return skipProfile("duplicate AC1032 element LTYPE identity");
        } else if (element.linetypeIndex != 32767
                   || element.linetypeHandle != 0u) {
            return skipProfile("legacy element ByLayer sentinel");
        }
    }

    const dx_data::StandardDwgFrameKey frameKey{
        cData->importGeneration, style.handle};
    const auto frame = cData->m_opaqueDwgSourceFrames.find(frameKey);
    // The AC1015 and AC1018 opaque callback frames have no common-link
    // projection even though the typed MLINESTYLE parsers captured owner and
    // reactor links. For this bounded single-style profile, require the exact
    // empty frame projection and bind links through the typed dictionary graph.
    const bool legacyFrameLinksMatch = frame
        != cData->m_opaqueDwgSourceFrames.end()
        && frame->second.m_parentHandle == 0u
        && frame->second.m_commonLinkEvidence
            == DRW_DwgCommonLinkEvidence::Unknown
        && frame->second.m_reactorHandles.empty()
        && frame->second.m_numReactors == 0
        && frame->second.m_xDictFlag == 0u
        && (frame->second.m_xDictHandle == 0u
            || frame->second.m_xDictHandle == DRW::NoHandle);
    const bool frameLinksMatch = (cData->sourceVersion == DRW::AC1014
                                  || cData->sourceVersion == DRW::AC1015
                                  || cData->sourceVersion == DRW::AC1018)
        ? legacyFrameLinksMatch
        : frame != cData->m_opaqueDwgSourceFrames.end()
            && frame->second.m_parentHandle == style.parentHandle
            && drwDwgCommonLinkEvidenceValidated(
                frame->second.m_commonLinkEvidence);
    if (frame == cData->m_opaqueDwgSourceFrames.end()
        || frame->second.m_objectType != 73
        || frame->second.m_handle != style.handle
        || frame->second.m_isEntity
        || frame->second.m_version != cData->sourceVersion
        || frame->second.m_hasDataStorage
        || !frameLinksMatch)
        return skipProfile("opaque MLINESTYLE source frame or common links");
    const bool ac1015WireProof = cData->sourceVersion == DRW::AC1015
        && version == DRW::AC1015;
    if (ac1015WireProof && !dx_legacy_mlinestyle_wire::style(frame->second, style))
        return skipProfile("AC1015 MLINESTYLE source wire");

    const DRW_Dictionary& nod = cData->namedObjectDictionary;
    if (nod.handle == 0u || nod.handle == DRW::NoHandle
        || nod.countCap || !nod.hasCompleteDwgEntries())
        return skipProfile("NOD source shape");
    const auto rootEntry = std::find_if(
        nod.m_entries.begin(), nod.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLINESTYLE";
        });
    if (rootEntry == nod.m_entries.end()
        || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            }) != 1)
        return skipProfile("NOD ACAD_MLINESTYLE root entry");
    const DRW_Dictionary* rootOwner = nullptr;
    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
        if (dictionary.handle != rootEntry->m_handle)
            continue;
        if (rootOwner != nullptr)
            return skipProfile("ambiguous ACAD_MLINESTYLE root owner");
        rootOwner = &dictionary;
    }
    const bool expectedCommonLinkTail = cData->sourceVersion == DRW::AC1014
        || cData->sourceVersion > DRW::AC1018;
    if (rootOwner == nullptr || rootOwner->handle == 0u
        || rootOwner->handle == DRW::NoHandle
        || rootOwner->parentHandle != nod.handle || rootOwner->countCap
        || !rootOwner->hasCompleteDwgEntries()
        || rootOwner->hardOwner != 0 || rootOwner->cloning
            != (cData->sourceVersion == DRW::AC1014 ? 0 : 1)
        || rootOwner->m_entries.size() != 1u
        || !rootOwner->appData.empty()
        || (!rootOwner->extData.empty() && cData->sourceVersion != DRW::AC1014)
        || rootOwner->hasDataStorageBinaryData()
        || rootOwner->hasDwgCommonLinkTail() != expectedCommonLinkTail
        || !rootOwner->pendingAppIdResolutions.empty()
        || !rootOwner->pendingLayerRefResolutions.empty()
        || rootOwner->m_entries.front().m_name
            != (cData->sourceVersion == DRW::AC1014 ? style.name : "Standard")
        || rootOwner->m_entries.front().m_handle != style.handle
        || style.parentHandle != rootOwner->handle
        || nod.m_entries.end() == std::find_if(
            nod.m_entries.begin(), nod.m_entries.end(),
            [rootOwner](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE"
                    && entry.m_handle == rootOwner->handle;
            })
        || rootOwner->reactorHandles != std::vector<std::uint32_t>{nod.handle}
        || style.reactorHandles
            != std::vector<std::uint32_t>{rootOwner->handle}) {
        return skipProfile("root owner DICTIONARY graph");
    }

    const auto rootFrame = cData->m_standardDwgObjectFrames.find(
        {cData->importGeneration, rootOwner->handle});
    const DRW_Dictionary* rootFrameBaseline =
        rootFrame != cData->m_standardDwgObjectFrames.end()
            && rootFrame->second.typedBaseline
        ? dynamic_cast<const DRW_Dictionary*>(
            rootFrame->second.typedBaseline.get())
        : nullptr;
    if (rootFrame == cData->m_standardDwgObjectFrames.end()
        || rootFrame->second.generation != cData->importGeneration
        || !rootFrame->second.payloadMatched
        || rootFrameBaseline == nullptr
        || rootFrame->second.raw.m_handle != rootOwner->handle
        || rootFrame->second.raw.m_objectType != dwgObjType::DICTIONARY
        || rootFrame->second.raw.m_version != cData->sourceVersion
        || rootFrame->second.raw.m_isEntity
        || rootFrame->second.raw.m_isCustomClass
        || !rootFrame->second.raw.m_recordName.empty()
        || !rootFrame->second.raw.m_className.empty()
        || !standardDwgModelsEqual(*rootFrameBaseline, *rootOwner,
                                   cData->sourceVersion,
                                   dwgObjType::DICTIONARY)
        || (!rootOwner->extData.empty() && !rootFrame->second.legacyEedWireAtImport))
        return skipProfile("root owner DICTIONARY source frame");

    try {
        const bool ac1024WireProof = cData->sourceVersion == DRW::AC1024
            && nod.handle == 0xCu && rootOwner->handle == 0x17u && style.handle == 0x18u
            && frame->second.m_objectSize == 83u && rootFrame->second.raw.m_objectSize == 34u
            && style.startAngle == 90.0 && style.endAngle == 90.0
            && style.elements[0].offset == 0.5 && style.elements[1].offset == -0.5;
        m_dwgMLineStyleOutputSources.emplace(
            style.handle,
            DwgMLineStyleOutputSource{
                style, *rootOwner, nod.handle, nod.hardOwner, *rootEntry,
                std::move(linetypeDependencies), ac1024WireProof, ac1015WireProof});
        m_dwgMLineStyleOutputOwner = cData;
        m_dwgMLineStyleOutputGeneration = cData->importGeneration;
        return hasUnchangedDwgMLineStyleOutputSources();
    } catch (...) {
        m_dwgMLineStyleOutputSources.clear();
        m_dwgMLineStyleOutputOwner = nullptr;
        m_dwgMLineStyleOutputGeneration = 0u;
        return false;
    }
}

bool dx_iface::hasUnchangedDwgMLineStyleOutputSources() const noexcept {
    if (m_dwgMLineStyleOutputSources.empty())
        return m_dwgMLineStyleOutputOwner == nullptr
            && m_dwgMLineStyleOutputGeneration == 0u;
    if (cData == nullptr || m_dwgMLineStyleOutputOwner != cData
        || m_dwgMLineStyleOutputGeneration != cData->importGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1014
            && cData->sourceVersion != DRW::AC1015
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024
            && cData->sourceVersion != DRW::AC1027
            && cData->sourceVersion != DRW::AC1032)
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || cData->mLineStyles.size() != m_dwgMLineStyleOutputSources.size()
        || m_extensionMLineStyleHandles.size()
            != m_dwgMLineStyleOutputSources.size())
        return false;
    const auto sameDictionary = [this](const DRW_Dictionary& source,
                                       const DRW_Dictionary& current) {
        if (!standardDwgCommonEqual(source, current,
                                    cData->sourceVersion)
            || source.hardOwner != current.hardOwner
            || source.cloning != current.cloning || source.countCap
            || current.countCap
            || source.m_entries.size() != current.m_entries.size())
            return false;
        for (std::size_t index = 0u; index < source.m_entries.size(); ++index) {
            const auto& expected = source.m_entries[index];
            const auto& actual = current.m_entries[index];
            if (expected.m_name != actual.m_name
                || expected.m_handle != actual.m_handle
                || expected.m_dxfHandleCode != actual.m_dxfHandleCode)
                return false;
        }
        return true;
    };
    try {
        std::unordered_set<std::uint32_t> selected;
        for (const std::uint32_t handle : m_extensionMLineStyleHandles) {
            if (!selected.insert(handle).second
                || m_dwgMLineStyleOutputSources.count(handle) != 1u)
                return false;
        }
        std::unordered_set<std::uint32_t> currentStyles;
        for (const DRW_MLineStyle& current : cData->mLineStyles) {
            const auto frozen = m_dwgMLineStyleOutputSources.find(
                current.handle);
            if (frozen == m_dwgMLineStyleOutputSources.end()
                || !currentStyles.insert(current.handle).second
                || !standardDwgCommonEqual(frozen->second.model, current,
                                           cData->sourceVersion)
                || !mlineFieldsEqual(frozen->second.model, current))
                return false;
            if (cData->sourceVersion == DRW::AC1032) {
                std::unordered_set<std::uint32_t> currentDependencies;
                for (const DRW_MLineElement& element : current.elements) {
                    const auto expected = std::find_if(
                        frozen->second.linetypeDependencies.begin(),
                        frozen->second.linetypeDependencies.end(),
                        [&element](const auto& dependency) {
                            return dependency.first
                                == element.linetypeHandle;
                        });
                    const auto live = std::find_if(
                        cData->lineTypes.begin(), cData->lineTypes.end(),
                        [&element](const DRW_LType& candidate) {
                            return candidate.handle
                                == element.linetypeHandle;
                        });
                    if (element.linetypeHandle == 0u
                        || element.linetypeHandle == DRW::NoHandle
                        || expected
                            == frozen->second.linetypeDependencies.end()
                        || live == cData->lineTypes.end()
                        || live->name != expected->second
                        || std::count_if(cData->lineTypes.begin(),
                            cData->lineTypes.end(), [&element](
                                const DRW_LType& candidate) {
                                    return candidate.handle
                                        == element.linetypeHandle;
                            }) != 1u)
                        return false;
                    currentDependencies.insert(element.linetypeHandle);
                }
                if (currentDependencies.size()
                    != frozen->second.linetypeDependencies.size())
                    return false;
            }
            const auto frame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, current.handle});
            // Keep the AC1018 exception identical to admission: its source
            // links are frozen in the typed record and verified in the
            // staged MLINESTYLE/root-dictionary output proof.
            const bool legacyFrameLinksMatch =
                frame != cData->m_opaqueDwgSourceFrames.end()
                && frame->second.m_parentHandle == 0u
                && frame->second.m_commonLinkEvidence
                    == DRW_DwgCommonLinkEvidence::Unknown
                && frame->second.m_reactorHandles.empty()
                && frame->second.m_numReactors == 0
                && frame->second.m_xDictFlag == 0u
                && (frame->second.m_xDictHandle == 0u
                    || frame->second.m_xDictHandle == DRW::NoHandle);
            const bool frameLinksMatch =
                (cData->sourceVersion == DRW::AC1014
                 || cData->sourceVersion == DRW::AC1015
                 || cData->sourceVersion == DRW::AC1018)
                    ? legacyFrameLinksMatch
                    : frame != cData->m_opaqueDwgSourceFrames.end()
                        && frame->second.m_parentHandle
                            == current.parentHandle
                        && drwDwgCommonLinkEvidenceValidated(
                            frame->second.m_commonLinkEvidence);
            if (frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_objectType != 73
                || !frameLinksMatch)
                return false;
            if (frozen->second.ac1015WireProof
                && !dx_legacy_mlinestyle_wire::style(frame->second, current))
                return false;
            const DRW_Dictionary& nod = cData->namedObjectDictionary;
            const auto rootEntry = std::find_if(
                nod.m_entries.begin(), nod.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLINESTYLE";
                });
            if (nod.handle != frozen->second.nodHandle
                || nod.hardOwner != frozen->second.nodHardOwner
                || rootEntry == nod.m_entries.end()
                || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_MLINESTYLE";
                    }) != 1
                || rootEntry->m_name
                    != frozen->second.nodRootEntry.m_name
                || rootEntry->m_handle
                    != frozen->second.nodRootEntry.m_handle
                || rootEntry->m_dxfHandleCode
                    != frozen->second.nodRootEntry.m_dxfHandleCode)
                return false;
            const DRW_Dictionary* liveRoot = nullptr;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != frozen->second.rootOwner.handle)
                    continue;
                if (liveRoot != nullptr)
                    return false;
                liveRoot = &dictionary;
            }
            if (liveRoot == nullptr
                || !sameDictionary(frozen->second.rootOwner, *liveRoot))
                return false;
            const auto rootFrame = cData->m_standardDwgObjectFrames.find(
                {cData->importGeneration, frozen->second.rootOwner.handle});
            const DRW_Dictionary* rootFrameBaseline =
                rootFrame != cData->m_standardDwgObjectFrames.end()
                    && rootFrame->second.typedBaseline
                ? dynamic_cast<const DRW_Dictionary*>(
                    rootFrame->second.typedBaseline.get())
                : nullptr;
            if (rootFrame == cData->m_standardDwgObjectFrames.end()
                || rootFrame->second.generation != cData->importGeneration
                || !rootFrame->second.payloadMatched
                || rootFrameBaseline == nullptr
                || rootFrame->second.raw.m_handle
                    != frozen->second.rootOwner.handle
                || rootFrame->second.raw.m_objectType
                    != dwgObjType::DICTIONARY
                || rootFrame->second.raw.m_version != cData->sourceVersion
                || rootFrame->second.raw.m_isEntity
                || rootFrame->second.raw.m_isCustomClass
                || !rootFrame->second.raw.m_recordName.empty()
                || !rootFrame->second.raw.m_className.empty()
                || !standardDwgModelsEqual(
                    *rootFrameBaseline, frozen->second.rootOwner,
                    cData->sourceVersion, dwgObjType::DICTIONARY))
                return false;
            if (cData->sourceVersion == DRW::AC1014) {
                const dx_data::StandardDwgFrameKey nodKey{cData->importGeneration, nod.handle};
                const dx_data::StandardDwgFrameKey rootKey{cData->importGeneration, liveRoot->handle};
                const dx_data::StandardDwgFrameKey styleKey{cData->importGeneration, current.handle};
                const auto nodFrame = cData->m_standardDwgObjectFrames.find(nodKey);
                if (nodFrame == cData->m_standardDwgObjectFrames.end()
                    || !nodFrame->second.typedBaseline || !nodFrame->second.payloadMatched
                    || cData->m_opaqueDwgSourceFrameIdentities.count(nodKey) != 1u
                    || cData->m_opaqueDwgSourceFrameIdentities.count(rootKey) != 1u
                    || cData->m_opaqueDwgSourceFrameIdentities.count(styleKey) != 1u
                    || !cData->hasCompleteDwgDictionaryEntry(nod.handle, "ACAD_MLINESTYLE", liveRoot->handle)
                    || !cData->hasCompleteDwgDictionaryEntry(liveRoot->handle, current.name.c_str(), current.handle)
                    || !standardDwgModelsEqual(*nodFrame->second.typedBaseline, nod,
                                               cData->sourceVersion, dwgObjType::DICTIONARY)
                    || !hasLegacyDictionaryWireSource(nodFrame->second, nod)
                    || !hasLegacyDictionaryWireSource(rootFrame->second, *liveRoot)
                    || !dx_legacy_mlinestyle_wire::style(frame->second, current))
                    return false;
            }
            if (frozen->second.ac1024WireProof) {
                dx_dwgDictionaryCloningSource cloning;
                if (!cData->hasCompleteDwgDictionaryEntry(
                        nod.handle, "ACAD_MLINESTYLE", liveRoot->handle)
                    || !cData->hasCompleteDwgDictionaryEntry(
                        liveRoot->handle, "Standard", current.handle)
                    || !cData->getDwgDictionaryCloningSource(liveRoot->handle, cloning)
                    || !cloning.currentValueMatchesBaseline
                    || cData->m_opaqueDwgSourceFrameIdentities.count(
                        {cData->importGeneration, liveRoot->handle}) != 1u
                    || cData->m_opaqueDwgSourceFrameIdentities.count(
                        {cData->importGeneration, current.handle}) != 1u
                    || !dx_ac1024_mlinestyle_wire::observeRoot(rootFrame->second.raw, *liveRoot)
                    || !dx_ac1024_mlinestyle_wire::observeStyle(frame->second, current))
                    return false;
            }
        }
        return currentStyles.size()
            == m_dwgMLineStyleOutputSources.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgMLineStyles(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgMLineStylesInspected = false;
    if (m_dwgMLineStyleOutputSources.empty())
        return true;
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "MLINESTYLE DWG output proof failed: " << stage
                      << '\n';
        return false;
    };
    const bool supportedVersion = cData != nullptr
        && ((view.version == DRW::AC1024 && cData->sourceVersion != DRW::AC1014)
            || (cData->sourceVersion == DRW::AC1014
                && view.version == DRW::AC1014)
            || (cData->sourceVersion == DRW::AC1015
                && view.version == DRW::AC1015)
            || (cData->sourceVersion == DRW::AC1021
                && view.version == DRW::AC1021)
            || (cData->sourceVersion == DRW::AC1027
                && view.version == DRW::AC1027)
            || (cData->sourceVersion == DRW::AC1032
                && view.version == DRW::AC1032));
    if (dxfW == nullptr || cData == nullptr || !supportedVersion
        || !hasUnchangedDwgMLineStyleOutputSources())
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
        const auto findDictionary = [this](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const DRW_Dictionary* result = nullptr;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                if (result != nullptr)
                    return nullptr;
                result = &dictionary;
            }
            return result;
        };
        const DwgMLineStyleOutputSource& source =
            m_dwgMLineStyleOutputSources.begin()->second;
        for (const auto& dependency : source.linetypeDependencies) {
            const auto live = std::find_if(
                cData->lineTypes.begin(), cData->lineTypes.end(),
                [&dependency](const DRW_LType& candidate) {
                    return candidate.handle == dependency.first;
                });
            if (live == cData->lineTypes.end()
                || live->name != dependency.second
                || std::count_if(cData->lineTypes.begin(),
                    cData->lineTypes.end(), [&dependency](
                        const DRW_LType& candidate) {
                            return candidate.handle == dependency.first;
                    }) != 1u)
                return reject("source LTYPE dependency identity");
            const std::uint32_t emitted =
                dxfW->dxfWriteSourceLinetypeTargetHandle(dependency.first);
            if (emitted == 0u || emitted == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "LTYPE", "TABLES"))
                return reject("emitted LTYPE dependency identity");
        }
        const DRW_Dictionary& sourceRoot =
            source.rootOwner;
        const DRW_Dictionary& liveNod = cData->namedObjectDictionary;
        const auto rootEntry = std::find_if(
            liveNod.m_entries.begin(), liveNod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            });
        const DRW_Dictionary* liveRoot = findDictionary(sourceRoot.handle);
        if (rootEntry == liveNod.m_entries.end() || liveRoot == nullptr
            || liveNod.handle != source.nodHandle
            || liveNod.hardOwner != source.nodHardOwner
            || rootEntry->m_name != source.nodRootEntry.m_name
            || rootEntry->m_handle != sourceRoot.handle
            || rootEntry->m_dxfHandleCode
                != source.nodRootEntry.m_dxfHandleCode
            || !hasUnchangedDwgMLineStyleOutputSources())
            return reject("ACAD_MLINESTYLE root source");

        std::uint32_t emittedNod = 0u, emittedRoot = 0u;
        if (!mapHandle(source.nodHandle, emittedNod)
            || !mapHandle(sourceRoot.handle, emittedRoot)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedRoot, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedRoot, emittedNod))
            return reject("NOD/root emitted handle and owner roles");

        std::map<std::uint32_t, const DRW_MLineStyle*> expectedStyles;
        for (const auto& row : m_dwgMLineStyleOutputSources) {
            const DRW_MLineStyle& source = row.second.model;
            std::uint32_t emittedStyle = 0u, emittedOwner = 0u;
            if (row.first != source.handle
                || source.parentHandle != sourceRoot.handle
                || !mapHandle(source.handle, emittedStyle)
                || !mapHandle(sourceRoot.handle, emittedOwner)
                || emittedOwner != emittedRoot
                || !expectedStyles.emplace(emittedStyle, &source).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedStyle, "MLINESTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    emittedStyle, emittedOwner))
                return reject("source style identity and dictionary owner");
            const auto ownerEntry = std::find_if(
                sourceRoot.m_entries.begin(), sourceRoot.m_entries.end(),
                [&source](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == source.handle;
                });
            if (ownerEntry == sourceRoot.m_entries.end()
                || ownerEntry->m_name
                    != (cData->sourceVersion == DRW::AC1014 ? source.name : "Standard")
                || std::count_if(sourceRoot.m_entries.begin(),
                    sourceRoot.m_entries.end(), [&ownerEntry](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == ownerEntry->m_name;
                    }) != 1)
                return reject("unique Standard dictionary entry");
        }

        std::unordered_set<std::uint32_t> seenStyles, seenOwners, seenNods;
        const auto& linetypeDependencies = source.linetypeDependencies;
        bool namesMatch = true;
        const char* stagedFailure = "selected record inventory";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool style = expectedStyles.count(handle) != 0u;
                const bool owner = handle == emittedRoot;
                const bool nod = handle == emittedNod;
                if ((style && !asciiIdentifierEquals(name, "MLINESTYLE"))
                    || ((owner || nod)
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return style || owner || nod;
            },
            [&](const auto& shape, std::string_view body) {
                if (shape.handle == emittedNod) {
                    if (!seenNods.insert(shape.handle).second) {
                        stagedFailure = "duplicate NOD output record";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            const auto emittedEntry = std::find_if(
                                actual.m_entries.begin(),
                                actual.m_entries.end(),
                                [](const DRW_Dictionary::Entry& entry) {
                                    return entry.m_name == "ACAD_MLINESTYLE";
                                });
                            if (actual.handle != emittedNod
                                || emittedEntry == actual.m_entries.end()
                                || emittedEntry->m_handle != emittedRoot
                                || std::count_if(
                                    actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [](const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name == "ACAD_MLINESTYLE";
                                    }) != 1)
                                return false;
                            using Role = DRW_Dictionary::Entry::DxfHandleCode;
                            const Role expectedRole = source.nodRootEntry.m_dxfHandleCode
                                    == Role::Unspecified
                                ? (source.nodHardOwner
                                    ? Role::HardOwner : Role::SoftOwner)
                                : source.nodRootEntry.m_dxfHandleCode;
                            return emittedEntry->m_dxfHandleCode == expectedRole;
                        });
                    if (!decoded)
                        stagedFailure = "NOD root-key body or handle role";
                    return decoded;
                }
                if (shape.handle == emittedRoot) {
                    if (!seenOwners.insert(shape.handle).second) {
                        stagedFailure = "duplicate MLINESTYLE owner dictionary";
                        return false;
                    }
                    const auto sourceFrame = cData->m_standardDwgObjectFrames.find(
                        {cData->importGeneration, sourceRoot.handle});
                    if (!sourceRoot.extData.empty()
                        && (sourceFrame == cData->m_standardDwgObjectFrames.end()
                            || !sourceFrame->second.legacyEedWireAtImport
                            || !legacyEedOutputTextSafe(view, body, sourceRoot))) {
                        stagedFailure = "owner dictionary EED text transport";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::vector<std::uint32_t> references;
                            const auto verifyLayer = [this, &sourceFrame](
                                    const DRW_Variant& sourceValue,
                                    const DRW_Variant& actualValue,
                                    std::vector<std::uint32_t>& outputReferences) {
                                return sourceFrame != cData->m_standardDwgObjectFrames.end()
                                    && verifyStandardDwgOutputLayer(sourceFrame->second,
                                        sourceValue, actualValue, outputReferences);
                            };
                            return dx_standard_output::equal(
                                sourceRoot, actual, mapHandle, references, verifyLayer);
                        });
                    if (!decoded)
                        stagedFailure = "owner dictionary fields or entry role";
                    return decoded;
                }
                const auto selected = expectedStyles.find(shape.handle);
                if (selected == expectedStyles.end()
                    || !seenStyles.insert(shape.handle).second) {
                    stagedFailure = "duplicate or unexpected MLINESTYLE record";
                    return false;
                }
                const DRW_MLineStyle& source = *selected->second;
                std::uint32_t owner = 0u, xdict = 0u;
                if (!mapHandle(static_cast<std::uint32_t>(source.parentHandle),
                               owner)
                    || !mapHandle(source.xDictHandle, xdict))
                    return false;
                std::vector<std::uint32_t> reactors;
                for (const std::uint32_t reactor : source.reactorHandles) {
                    std::uint32_t emitted = 0u;
                    if (!mapHandle(reactor, emitted))
                        return false;
                    reactors.push_back(emitted);
                }
                DRW_MLineStyle projected = source;
                projected.fillColorMethod = 0u;
                for (DRW_MLineElement& element : projected.elements) {
                    element.colorMethod = 0u;
                    if (cData->sourceVersion == DRW::AC1032) {
                        const auto dependency = std::find_if(
                            linetypeDependencies.begin(),
                            linetypeDependencies.end(),
                            [&element](const auto& candidate) {
                                return candidate.first
                                    == element.linetypeHandle;
                            });
                        if (dependency
                            == linetypeDependencies.end())
                            return false;
                        element.linetype = dependency->second;
                    } else {
                        element.linetype = "BYLAYER";
                    }
                    element.linetypeIndex = -1;
                    element.linetypeHandle = 0u;
                }
                const auto reactorAppDataMatches = [&reactors](
                        const DRW_MLineStyle& actual) {
                    if (reactors.empty())
                        return actual.appData.empty();
                    if (actual.appData.size() != 1u
                        || actual.appData.front().size()
                            != reactors.size() + 2u)
                        return false;
                    const auto& group = actual.appData.front();
                    if (group.front().code() != 102
                        || group.front().type() != DRW_Variant::STRING
                        || group.front().content.s == nullptr
                        || *group.front().content.s != "ACAD_REACTORS")
                        return false;
                    auto field = group.begin();
                    ++field;
                    for (const std::uint32_t expected : reactors) {
                        if (field == group.end() || field->code() != 330
                            || field->type() != DRW_Variant::STRING
                            || field->content.s == nullptr)
                            return false;
                        const std::string& value = *field->content.s;
                        std::uint32_t handle = 0u;
                        const auto parsed = std::from_chars(
                            value.data(), value.data() + value.size(), handle, 16);
                        if (value.empty() || parsed.ec != std::errc{}
                            || parsed.ptr != value.data() + value.size()
                            || handle != expected)
                            return false;
                        ++field;
                    }
                    const DRW_Variant& close = group.back();
                    return close.code() == 102
                        && close.type() == DRW_Variant::STRING
                        && close.content.s != nullptr
                        && *close.content.s == "}";
                };
                dx_standard_output::Decoder decoder(view);
                const bool decoded = decoder.decodeRecord<DRW_MLineStyle>(
                    body, [&](const DRW_MLineStyle& actual) {
                        const bool handleMatches = actual.handle == shape.handle;
                        const bool typeMatches = actual.tType == source.tType;
                        const bool ownerMatches = actual.parentHandle == owner;
                        const bool xdictMatches = actual.xDictHandle == xdict;
                        const bool reactorsMatch = actual.reactorHandles == reactors;
                        const bool metadataMatches = actual.extData.empty()
                            && !actual.hasDataStorageBinaryData()
                            && !actual.hasDwgCommonLinkTail()
                            && actual.pendingAppIdResolutions.empty()
                            && actual.pendingLayerRefResolutions.empty();
                        const bool commonMatches = handleMatches && typeMatches
                            && ownerMatches && xdictMatches && reactorsMatch
                            && metadataMatches;
                        const bool reactorMatches = reactorAppDataMatches(actual);
                        const bool fieldsMatch = mlineFieldsEqual(projected, actual);
                        if (debug && (!commonMatches || !reactorMatches
                                      || !fieldsMatch)) {
                            std::cerr << "MLINESTYLE proof details: common="
                                      << commonMatches << " reactors="
                                      << reactorMatches << " fields="
                                      << fieldsMatch << " handle="
                                      << actual.handle << " owner="
                                      << actual.parentHandle << " sourceOwner="
                                      << owner << " appData="
                                      << actual.appData.size() << " react="
                                      << actual.reactorHandles.size()
                                      << " type=" << actual.tType
                                      << " sourceType=" << source.tType
                                      << " h/type/owner/xdict/react/meta="
                                      << handleMatches << '/' << typeMatches
                                      << '/' << ownerMatches << '/' << xdictMatches
                                      << '/' << reactorsMatch << '/'
                                      << metadataMatches
                                      << " fillMethod="
                                      << static_cast<unsigned>(actual.fillColorMethod)
                                      << " sourceFillMethod="
                                      << static_cast<unsigned>(source.fillColorMethod)
                                      << " elements=" << actual.elements.size()
                                      << '\n';
                            for (std::size_t i = 0u;
                                 i < actual.elements.size(); ++i) {
                                const auto& value = actual.elements[i];
                                std::cerr << "MLINESTYLE element " << i
                                          << " offset=" << value.offset
                                          << " color=" << value.color
                                          << " method="
                                          << static_cast<unsigned>(value.colorMethod)
                                          << " index=" << value.linetypeIndex
                                          << " name=" << value.linetype;
                                if (i < source.elements.size())
                                    std::cerr << " sourceOffset="
                                        << source.elements[i].offset
                                        << " sourceColor="
                                        << source.elements[i].color
                                        << " sourceMethod="
                                        << static_cast<unsigned>(source.elements[i].colorMethod)
                                        << " sourceIndex="
                                        << source.elements[i].linetypeIndex;
                                std::cerr << '\n';
                            }
                        }
                        if (!commonMatches)
                            stagedFailure = "MLINESTYLE common fields";
                        else if (!reactorMatches)
                            stagedFailure = "MLINESTYLE reactor app-data";
                        else if (!fieldsMatch)
                            stagedFailure = "MLINESTYLE typed payload";
                        return commonMatches && reactorMatches && fieldsMatch;
                    });
                if (!decoded)
                    stagedFailure = "MLINESTYLE common/body fields or reactor role";
                return decoded;
            });
        if (!inspected || !namesMatch
            || seenStyles.size() != expectedStyles.size()
            || seenOwners.size() != 1u || seenNods.size() != 1u)
            return reject(stagedFailure);
        m_dwgMLineStylesInspected = true;
        return true;
    } catch (...) {
        m_dwgMLineStylesInspected = false;
        return reject("exception during staged output inspection");
    }
}

namespace {
bool ac1024EmptyLayerStateDictionaryWireComplete(
        const DRW_UnsupportedObject& raw, const DRW_Dictionary& source) noexcept {
    const std::uint32_t handle = source.handle;
    // Independently decode the complete common and item handle
    // stream, not just the typed parser's validation marker.  An
    // extra byte or unsupported role must not become opaque output.
    if (raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 1024u
        || raw.m_rawBytes.size() != raw.m_objectSize
        || raw.m_bodyBitSize == 0u || raw.m_xDictFlag != 1u
        || raw.m_xDictHandle != 0u || raw.m_hasDataStorage
        || raw.m_parentHandle != source.parentHandle
        || raw.m_numReactors < 0
        || static_cast<std::size_t>(raw.m_numReactors)
            != source.reactorHandles.size()
        || raw.m_reactorHandles != source.reactorHandles)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    if (raw.m_bodyBitSize >= total)
        return false;
    const auto bodyEnd = total - raw.m_bodyBitSize;
    // Bind the entire body and detached string stream as well. A
    // successful typed parse only establishes bounds, not exhaustion.
    dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u, bodyEnd};
    const auto typeTag = body.take(2u);
    const auto type = static_cast<std::uint32_t>(typeTag == 0u
        ? body.take(8u) : typeTag == 1u ? body.take(8u) + 0x1f0u
                                       : body.little(2u));
    const auto self = dx_raster_wire::detail::handle(body, 0u, 0u, true);
    if (!body.good || type != 42u || self.value != handle
        || body.shortValue() != 0u
        || body.longValue() != source.reactorHandles.size()
        || body.take(1u) != 1u
        || body.longValue() != source.m_entries.size()
        || body.shortValue() != static_cast<std::uint32_t>(source.cloning)
        || body.take(8u) != static_cast<std::uint32_t>(source.hardOwner)
        || !body.good || bodyEnd < 1u)
        return false;
    dx_raster_wire::detail::Bits present{
        raw.m_rawBytes.data(), bodyEnd - 1u, bodyEnd};
    const bool hasStrings = present.take(1u) != 0u;
    if (!present.good)
        return false;
    if (source.m_entries.empty()) {
        if (hasStrings || body.pos != bodyEnd - 1u)
            return false;
    } else {
        // The witnessed one-entry profile carries one UTF-16 key,
        // a 16-bit string-size footer and the presence bit.
        if (!hasStrings || source.m_entries.size() != 1u || bodyEnd < 17u)
            return false;
        dx_raster_wire::detail::Bits footer{
            raw.m_rawBytes.data(), bodyEnd - 17u, bodyEnd - 1u};
        const auto textBits = static_cast<std::uint32_t>(footer.little(2u));
        if (!footer.good || (textBits & 0x8000u) != 0u
            || textBits > bodyEnd - 17u
            || body.pos != bodyEnd - 17u - textBits)
            return false;
        dx_raster_wire::detail::Bits text{
            raw.m_rawBytes.data(), body.pos, bodyEnd - 17u};
        const auto& name = source.m_entries.front().m_name;
        if (text.shortValue() != name.size())
            return false;
        for (const unsigned char character : name)
            if (text.little(2u) != character)
                return false;
        if (!text.good || text.pos != text.end)
            return false;
    }
    dx_raster_wire::detail::Bits wire{
        raw.m_rawBytes.data(), bodyEnd, total};
    const auto owner = dx_raster_wire::detail::handle(wire, 4u, handle);
    if (!wire.good || owner.value != source.parentHandle)
        return false;
    for (const auto reactor : source.reactorHandles) {
        const auto token = dx_raster_wire::detail::handle(wire, 4u, handle);
        if (!wire.good || token.value != reactor)
            return false;
    }
    for (const auto& entry : source.m_entries) {
        const auto token = dx_raster_wire::detail::handle(wire, 2u, handle);
        if (!wire.good || token.role != 2u || token.value != entry.m_handle)
            return false;
    }
    const auto padding = wire.end - wire.pos;
    // ODA 20.1 specifies only byte-alignment padding. The physical
    // profile has nonzero alignment bits; do not interpret them.
    if (padding >= 8u || !wire.skip(padding) || !wire.good)
        return false;
    return true;
}
// The separately traced R2007 two-root source has these exact role/length
// combinations. A complete body/string/footer and terminal handle scan is
// required on every preparation and later source recheck.
bool ac1021LayerStateDictionaryWireComplete(const DRW_UnsupportedObject& raw,
        const DRW_Dictionary& source, std::uint32_t extension,
        std::uint32_t states) noexcept {
    using K = dx_layerstates_dwg_wire::LinkKind;
    if (!source.extData.empty()) return false;
    return dx_layerstates_dwg_wire::observeAc1021Dictionary(raw, source,
        [](std::uint32_t, const std::string&) noexcept { return false; },
        [&](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
            if (kind == K::Owner) {
                const auto expectedRole = source.handle == extension ? 4u
                    : source.handle == states ? 8u : 12u;
                const auto expectedLength = source.handle == states ? 0u : 1u;
                return index == 0u && role == expectedRole && length == expectedLength;
            }
            if (kind == K::Reactor) return index == 0u && role == 4u && length == 2u;
            return kind == K::Item && index < source.m_entries.size()
                && role == 2u && length == 2u;
        });
}

bool ac1021LayerStateXrecordWireComplete(const DRW_UnsupportedObject& raw,
        const DRW_XRecord& source) noexcept {
    using K = dx_layerstates_dwg_wire::LinkKind;
    // Restrict the producer-compatibility vocabulary to the independently
    // observed named-view payload; this does not establish its semantics.
    const auto& values = source.m_dataEntries;
    if (values.size() != 27u || source.m_handleValues.size() != 8u) return false;
    const auto integer = [&](std::size_t index, int code, int expected) {
        return values[index].code() == code && values[index].type() == DRW_Variant::INTEGER
            && values[index].i_val() == expected;
    };
    const auto text = [&](std::size_t index, int code, const char* expected) {
        return values[index].code() == code && values[index].type() == DRW_Variant::STRING
            && values[index].content.s && *values[index].content.s == expected;
    };
    if (!integer(0u, 91, 33791) || !text(1u, 301, "") || !integer(2u, 290, 0)) return false;
    const int flags[] = {1,8,8,8};
    const int colors[] = {7,1,5,7};
    const char* names[] = {"Color_7","Color_1","Color_5","Color_7"};
    for (std::size_t i = 0u; i < 4u; ++i) {
        const auto at = 3u + 6u * i;
        if (values[at].code() != 330 || !integer(at + 1u, 90, flags[i])
            || !integer(at + 2u, 62, colors[i]) || !integer(at + 3u, 370, -3)
            || values[at + 4u].code() != 331 || !text(at + 5u, 1, names[i])) return false;
    }
    return dx_layerstates_dwg_wire::observeAc1021Xrecord(raw, source,
        [](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
            if (index != 0u) return false;
            if (kind == K::Owner) return role == 12u && length == 1u;
            return kind == K::Reactor && role == 4u && length == 2u;
        });
}
} // namespace

bool dx_iface::hasQualifiedDwgLayerStateScaleClass(
        const DRW_UnsupportedObject& raw) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024 || !cData->importGeneration
        || m_dwgLayerStateScaleCaptureFailed
        || m_dwgLayerStateScaleSourceOwner != cData
        || !hasCurrentDwgLayerControlSourceProof(*cData)) return false;
    try {
        const auto generation = cData->importGeneration;
        const auto captured = cData->m_opaqueDwgSourceFrames.find(
            {generation, raw.m_handle});
        const auto publication = m_dwgLayerStateScalePublications.find(raw.m_handle);
        const auto classes = cData->m_classEvidenceImports.find(generation);
        if (captured == cData->m_opaqueDwgSourceFrames.end()
            || &captured->second != &raw
            || cData->m_opaqueDwgSourceFrameIdentities.count({generation, raw.m_handle}) != 1u
            || publication == m_dwgLayerStateScalePublications.end()
            || classes == cData->m_classEvidenceImports.end()) return false;
        const auto& receipt = publication->second;
        const auto& pub = receipt.publication;
        const auto& table = classes->second;
        const auto& outcome = cData->dwgReadOutcome;
        if (receipt.generation != generation || receipt.attempt == 0u
            || !table.closed || table.result.state != dx_class_evidence::State::Joined
            || table.result.generation != generation
            || table.result.attempt != receipt.attempt
            || table.result.version != DRW::AC1024 || !table.rows
            || table.codePage != outcome.sourceCodePageId
            || table.codePagePresent != outcome.sourceCodePageFieldPresent
            || table.codePageRecognized != outcome.sourceCodePageRecognized
            || raw.m_version != DRW::AC1024 || raw.m_handle == 0u
            || raw.m_objectType < 500 || raw.m_isEntity || !raw.m_isCustomClass
            || !raw.m_hasClassDefinition || raw.m_recordName != "SCALE"
            || raw.m_className != "AcDbScale" || raw.m_hasDataStorage
            || !raw.m_commonHandleDataValidated
            || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
            || raw.m_objectSize != raw.m_rawBytes.size() || raw.m_rawBytes.empty()
            || pub.m_version != raw.m_version || pub.m_handle != raw.m_handle
            || !pub.m_hasSourceLocation || pub.m_sourceOffset != raw.m_objectOffset
            || (pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
                && pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
            || pub.m_numReactors < 0 || pub.m_reactorHandles.size() > 16u
            || static_cast<std::size_t>(pub.m_numReactors) != pub.m_reactorHandles.size()
            || !pub.m_controlHandles.empty()
            || pub.m_encodedType != raw.m_objectType || pub.m_resolvedType != raw.m_objectType
            || pub.m_isEntity || !pub.m_isCustomClass
            || pub.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
            || pub.m_recordName != raw.m_recordName || pub.m_className != raw.m_className
            || pub.m_commonLinkEvidence != raw.m_commonLinkEvidence
            || pub.m_commonHandleDataValidated != raw.m_commonHandleDataValidated
            || pub.m_parentHandle != raw.m_parentHandle
            || pub.m_reactorHandles != raw.m_reactorHandles
            || pub.m_numReactors != raw.m_numReactors || pub.m_xDictFlag != raw.m_xDictFlag
            || pub.m_xDictHandle != raw.m_xDictHandle || !pub.m_classStreamOrdinal
            || *pub.m_classStreamOrdinal >= table.rows->entries.size()) return false;
        for (const auto& candidate : m_dwgLayerStateScalePublications) {
            if (candidate.first == raw.m_handle) continue;
            const auto& other = candidate.second.publication;
            if (candidate.second.generation != generation || candidate.second.attempt != receipt.attempt
                || other.m_sourceMapOrdinal == pub.m_sourceMapOrdinal
                || (other.m_sourceOffsetSpace == pub.m_sourceOffsetSpace
                    && other.m_sourceOffset == pub.m_sourceOffset)) return false;
        }
        const auto ordinal = *pub.m_classStreamOrdinal;
        const auto& row = table.rows->entries[static_cast<std::size_t>(ordinal)];
        for (const auto& span : row.names)
            if (span.offset > table.rows->text.size()
                || span.size > table.rows->text.size() - span.offset) return false;
        std::size_t matches = 0u;
        for (const auto& candidate : table.rows->entries)
            if (candidate.number == raw.m_objectType
                || table.rows->name(candidate, 2u) == "SCALE"
                || table.rows->name(candidate, 1u) == "AcDbScale") ++matches;
        return matches == 1u && row.ordinal == ordinal && row.number == raw.m_objectType
            && row.state == DRW_DwgClassCoverageState::Published
            && row.reason == DRW_DwgClassCoverageReason::NoReason
            && row.descriptor >= 0 && row.data.m_present && row.strings.m_present
            && row.proxy == raw.m_classProxyFlag
            && row.wasProxy == static_cast<int>(raw.m_classWasProxy)
            && row.itemClass == raw.m_classEntityFlagRaw
            && row.entity == static_cast<int>(raw.m_isEntity)
            && row.entity == (row.itemClass == 0x1F2u ? 1 : 0)
            && row.version == raw.m_classDwgVersion
            && row.maintenance == raw.m_classMaintenanceVersion
            && row.unknown1 == raw.m_classUnknown1 && row.unknown2 == raw.m_classUnknown2
            && table.rows->name(row, 0u) == raw.m_classAppName
            && table.rows->name(row, 1u) == raw.m_className
            && table.rows->name(row, 2u) == raw.m_recordName;
    } catch (...) { return false; }
}

bool dx_iface::hasBoundAc1021DictionaryVarSource(const dx_data& data) const noexcept {
    if (&data != data.m_ac1021DictionaryVarSourceOwner
        || data.m_ac1021DictionaryVarCaptureFailed
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021 || data.importGeneration == 0u
        || !data.hasSingleSuccessfulNamedResourceImport()
        || !data.hasUnchangedDwgClassEvidence()
        || !data.hasNamedObjectDictionary || data.namedObjectDictionary.handle != 0xcu
        || !data.namedObjectDictionary.hasCompleteDwgEntries())
        return false;
    try {
        const auto generation = data.importGeneration;
        const auto* raw = boundDwgClassObject(data, 0x5acu,
            data.m_ac1021DictionaryVarPublication, nullptr, DRW::AC1021);
        const auto* owner = uniqueDwgSourceRecord(data.dictionaries, 0x5abu);
        const auto* variable = uniqueDwgSourceRecord(data.dictionaryVars, 0x5acu);
        const auto ownerFrame = data.m_standardDwgObjectFrames.find({generation, 0x5abu});
        if (!raw || raw->m_classEntityFlagRaw != 0x1f3u
            || !data.m_ac1021DictionaryVarPublication.publication.m_controlHandles.empty()
            || !owner || !variable
            || ownerFrame == data.m_standardDwgObjectFrames.end()
            || !ownerFrame->second.typedBaseline
            || ownerFrame->second.generation != generation
            || !data.hasCompleteDwgDictionaryEntry(0xcu, "AcDbVariableDictionary", 0x5abu)
            || !data.hasCompleteDwgDictionaryEntry(0x5abu, "CTABLESTYLE", 0x5acu)
            || data.m_opaqueDwgSourceFrameIdentities.count({generation, 0x5abu}) != 1u
            || !standardDwgModelsEqual(*ownerFrame->second.typedBaseline, *owner,
                                       DRW::AC1021, dwgObjType::DICTIONARY)
            || !dx_ac1021_dictionaryvar_wire::observeOwner(ownerFrame->second.raw, *owner)
            || !dx_ac1021_dictionaryvar_wire::observeVariable(*raw, *variable))
            return false;
        const auto& entries = data.namedObjectDictionary.m_entries;
        return std::count_if(entries.begin(), entries.end(), [](const auto& entry) {
            return entry.m_handle == 0x5abu || entry.m_name == "AcDbVariableDictionary";
        }) == 1;
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedDwgStandardAppIdSource(
        std::uint32_t handle, std::string_view name) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024 || !cData->importGeneration
        || handle == 0u || handle == DRW::NoHandle || name != "ACAD")
        return false;
    try {
        const auto generation = cData->importGeneration;
        const auto readAt = cData->m_rasterDwgNameImports.find(generation);
        const auto classAt = cData->m_classEvidenceImports.find(generation);
        const auto sourceAt = cData->m_standardDwgAppIdSources.find(
            {generation, handle});
        if (readAt == cData->m_rasterDwgNameImports.end() || !readAt->second
            || classAt == cData->m_classEvidenceImports.end()
            || sourceAt == cData->m_standardDwgAppIdSources.end()
            || !sourceAt->second)
            return false;
        const auto& read = *readAt->second;
        const auto& classImport = classAt->second;
        if (!read.closed || !read.valid || read.generation != generation
            || !read.attempt || read.version != DRW::AC1024
            || !classImport.closed
            || classImport.result.state != dx_class_evidence::State::Joined
            || classImport.result.generation != generation
            || classImport.result.attempt != read.attempt
            || classImport.result.version != DRW::AC1024
            || classImport.codePage != read.codePage
            || classImport.codePagePresent != read.codePagePresent
            || classImport.codePageRecognized != read.codePageRecognized)
            return false;
        const auto eventAt = read.apps.find(handle);
        if (eventAt == read.apps.end())
            return false;
        const auto& event = eventAt->second;
        if (event.duplicate || event.handle != handle
            || event.ordinal >= read.appEvents || read.layers.count(handle) != 0u
            || std::string_view(event.name) != name
            || !event.source || !event.source->matches(handle, event.name)
            || !event.source->bound(DRW::AC1024, "UTF-16")
            || event.source->decodeIssues() != 0u)
            return false;
        const DRW_AppId* live = nullptr;
        std::size_t matchingNames = 0u;
        for (const DRW_AppId& candidate : cData->appIds) {
            if (asciiIdentifierEquals(candidate.name, name))
                ++matchingNames;
            if (candidate.handle != handle)
                continue;
            if (live != nullptr)
                return false;
            live = &candidate;
        }
        return live != nullptr && matchingNames == 1u && std::string_view(live->name) == name
            && live->hasUnchangedDwgSourceName()
            && live->hasBoundDwgNameProfile(DRW::AC1024, "UTF-16")
            && live->dwgNameDecodeIssues() == 0u
            && live->sameDwgNameSource(*sourceAt->second)
            && sourceAt->second->handle == handle
            && std::string_view(sourceAt->second->name) == name
            && sourceAt->second->dwgNameSource() == event.source;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedArchitecturalMaterialAppIdTargets() const noexcept {
    using namespace dx_ac1024_aerial_appid_wire::detail;
    if (!cData || !hasQualifiedMechanicalMaterialAppIdSource()) return false;
    try {
        const auto generation = cData->importGeneration;
        const auto readAt = cData->m_rasterDwgNameImports.find(generation);
        if (readAt == cData->m_rasterDwgNameImports.end() || !readAt->second
            || !readAt->second->closed || !readAt->second->valid
            || readAt->second->generation != generation
            || readAt->second->attempt != aerialMaterialAppIdClassAttempt()) return false;
        const auto& read = *readAt->second;
        const auto& members = m_dwgAerialMaterialAppIdControl.publication.m_controlHandles;
        if (members.empty() || members.size() > 256u
            || cData->appIds.size() != members.size() || read.apps.size() != members.size()) return false;
        std::unordered_map<std::uint32_t, const DRW_AppId*> liveByHandle;
        std::unordered_set<std::string> nameKeys;
        liveByHandle.reserve(members.size());
        nameKeys.reserve(members.size());
        std::size_t totalNameBytes = 0u;
        for (const auto& app : cData->appIds) {
            if (!app.handle || app.handle == DRW::NoHandle || app.name.empty()
                || app.name.size() > 1024u || app.name.size() > 65536u - totalNameBytes)
                return false;
            totalNameBytes += app.name.size();
            if (!liveByHandle.emplace(app.handle, &app).second
                || !nameKeys.insert(layoutSymbolKey(app.name)).second) return false;
        }
        for (const auto handle : members) {
            const auto event = read.apps.find(handle);
            const auto snapshot = cData->m_standardDwgAppIdSources.find({generation, handle});
            if (snapshot == cData->m_standardDwgAppIdSources.end() || !snapshot->second) return false;
            const std::string_view name = snapshot->second->name;
            if (name.empty()) return false;
            if (event == read.apps.end() || event->second.duplicate
                || event->second.handle != handle || event->second.ordinal >= read.appEvents
                || read.layers.count(handle) != 0u
                || event->second.name != name || !event->second.source
                || !event->second.source->matches(handle, event->second.name)
                || !event->second.source->bound(DRW::AC1024, "UTF-16")
                || event->second.source->decodeIssues() != 0u
                || snapshot == cData->m_standardDwgAppIdSources.end() || !snapshot->second
                || snapshot->second->handle != handle || snapshot->second->name != name
                || snapshot->second->parentHandle != 0x09u
                || snapshot->second->dwgNameSource() != event->second.source) return false;
            const auto liveAt = liveByHandle.find(handle);
            if (liveAt == liveByHandle.end()) return false;
            const auto* live = liveAt->second;
            if (live->name != name
                || live->parentHandle != 0x09u || !live->hasUnchangedDwgSourceName()
                || !live->hasBoundDwgNameProfile(DRW::AC1024, "UTF-16")
                || live->dwgNameDecodeIssues() != 0u
                || !live->sameDwgNameSource(*snapshot->second)
                || !standardDwgCommonEqual(*snapshot->second, *live, DRW::AC1024)) return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedDwgLayerStateAppId(
        std::uint32_t handle, std::string_view name) const noexcept {
    return cData != nullptr
        && hasCurrentDwgLayerControlSourceProof(*cData)
        && hasQualifiedDwgStandardAppIdSource(handle, name);
}

// Source consistency for the independently observed AC1024 graph shape. This
// does not qualify producer semantics, unrelated NOD targets or staged output.
