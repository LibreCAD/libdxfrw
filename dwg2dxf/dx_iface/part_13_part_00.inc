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
}
