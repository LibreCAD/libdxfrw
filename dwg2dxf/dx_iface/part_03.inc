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
bool dx_iface::testAc1024DynamicBlockOwnerDictionary(
        const dx_data& data, std::uint32_t dictionaryHandle) noexcept {
    return hasAc1024DynamicBlockOwnerDictionary(data, dictionaryHandle);
}

bool dx_data::hasCompleteOpaqueDwgSourceCapture() const noexcept {
    const dx_dwgReadOutcome& outcome = dwgReadOutcome;
    if (!outcome.attempted)
        return true;
    if (outcome.opaqueSourceCaptureFailed || outcome.callbackCountsSaturated
        || importGeneration == 0u
        || outcome.opaqueSourceFramesCaptured != outcome.opaqueViewCallbacks)
        return false;

    const StandardDwgFrameKey first{importGeneration, 0u};
    const auto begin = m_opaqueDwgSourceFrameIdentities.lower_bound(first);
    std::size_t currentGenerationFrames = 0u;
    for (auto current = begin;
         current != m_opaqueDwgSourceFrameIdentities.end()
             && current->first == importGeneration;
         ++current) {
        if (current->second == 0u
            || ++currentGenerationFrames > outcome.opaqueViewCallbacks)
            return false;
    }
    return currentGenerationFrames == outcome.opaqueSourceFramesCaptured;
}

bool dx_data::legacyClassFrameCount(std::uint16_t classNumber,
                                    std::size_t& count) const noexcept {
    if (sourceFormat != dx_source_format::DWG || !dwgReadOutcome.attempted
        || !dwgReadOutcome.operationSucceeded || dwgReadOutcome.error != DRW::BAD_NONE
        || dwgReadOutcome.sourceVersion != sourceVersion
        || !dwgClassCoverage.m_complete
        || dwgClassCoverage.m_status != DRW_DwgClassCoverageStatus::FinalizedComplete
        || !hasUnchangedDwgClassEvidence())
        return false;
    std::size_t matches = 0u;
    for (const auto& row : dwgClassCoverage.m_entries)
        if (row.m_classNumber == classNumber
            && row.m_state == DRW_DwgClassCoverageState::Published
            && row.m_reason == DRW_DwgClassCoverageReason::None)
            ++matches;
    return matches == 1u && m_legacyFrameTypeCensus.count(
        importGeneration, m_classEvidenceAttempt, sourceVersion, classNumber, count);
}

bool dx_data::hasCompleteOpaqueDwgOutputQualification() const noexcept {
    const dx_dwgReadOutcome& outcome = dwgReadOutcome;
    if (!outcome.attempted)
        return true;
    if (!hasCompleteOpaqueDwgSourceCapture()
        || outcome.opaqueFramesOutputQualified != outcome.opaqueViewCallbacks)
        return false;

    const StandardDwgFrameKey first{importGeneration, 0u};
    const auto begin = m_opaqueDwgSourceFrameIdentities.lower_bound(first);
    std::size_t sourceFrames = 0u;
    std::size_t qualifiedFrames = 0u;
    for (auto current = begin;
         current != m_opaqueDwgSourceFrameIdentities.end()
             && current->first == importGeneration;
         ++current) {
        if (++sourceFrames > outcome.opaqueViewCallbacks
            || m_opaqueDwgOutputQualifiedFrameIdentities.count(*current) != 1u)
            return false;
        ++qualifiedFrames;
    }
    const auto qualifiedBegin =
        m_opaqueDwgOutputQualifiedFrameIdentities.lower_bound(first);
    for (auto current = qualifiedBegin;
         current != m_opaqueDwgOutputQualifiedFrameIdentities.end()
             && current->first == importGeneration;
         ++current) {
        if (m_opaqueDwgSourceFrameIdentities.count(*current) != 1u)
            return false;
    }
    return sourceFrames == outcome.opaqueViewCallbacks
        && qualifiedFrames == outcome.opaqueFramesOutputQualified;
}

bool dx_iface::writeTableStyleRaw(DRW_RawDxfObject* raw,
                                  const DRW_TableStyle* typed) {
    if (dxfW == nullptr || raw == nullptr || typed == nullptr)
        return false;
    try {
        if (!tableStyleCoreFieldsCanOverlay(*raw, *typed)) {
            if (!tableStyleCoreFieldsAreRawOnly(*raw, *typed))
                return false;
            return dxfW->writeRawDxfObject(raw);
        }
        DRW_RawDxfObject output = *raw;
        if (!overlayTableStyleSupportedFields(output, *typed))
            return false;
        std::vector<std::pair<std::size_t, std::string>> stringOverrides;
        if (typed->hasDxfDescriptionBaseline()
            && typed->m_name != typed->dxfOriginalDescription()) {
            const auto description = std::find_if(
                output.groups.begin(), output.groups.end(),
                [](const DRW_Variant& group) { return group.code() == 3; });
            if (description == output.groups.end())
                return false;
            const std::size_t index = static_cast<std::size_t>(
                std::distance(output.groups.begin(), description));
            if (std::count_if(output.groups.begin(), output.groups.end(),
                    [](const DRW_Variant& group) {
                        return group.code() == 3;
                    }) != 1)
                return false;
            stringOverrides.emplace_back(index, typed->m_name);
        }
        const bool written = stringOverrides.empty()
            ? dxfW->writeRawDxfObject(&output)
            : dxfW->writeRawDxfObjectWithStringOverrides(
                &output, stringOverrides);
        if (!written)
            return false;
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::writeCellStyleMapRaw(std::uint32_t handle,
                                    const DRW_CellStyleMap* typed,
                                    DRW::Version version) {
    if (dxfW == nullptr || cData == nullptr || typed == nullptr
        || cData->sourceFormat != dx_source_format::DXF
        || cData->sourceVersion != version || typed->handle != handle)
        return false;
    try {
        std::size_t rawMatches = 0u;
        std::size_t typedBaselineMatches = 0u;
        std::size_t rawBaselineMatches = 0u;
        std::size_t currentTypedMatches = 0u;
        DRW_RawDxfObject* rawMap = nullptr;
        const DRW_CellStyleMap* typedBaseline = nullptr;
        const DRW_RawDxfObject* rawBaseline = nullptr;
        for (DRW_CellStyleMap& candidate : cData->cellStyleMaps) {
            if (candidate.handle == handle)
                ++currentTypedMatches;
        }
        for (DRW_RawDxfObject& candidate : cData->rawCellStyleMaps) {
            if (candidate.handle != handle)
                continue;
            ++rawMatches;
            rawMap = &candidate;
        }
        for (const DRW_CellStyleMap& candidate :
             cData->m_cellStyleMapDxfBaselines) {
            if (candidate.handle != handle)
                continue;
            ++typedBaselineMatches;
            typedBaseline = &candidate;
        }
        for (const DRW_RawDxfObject& candidate :
             cData->m_rawCellStyleMapDxfBaselines) {
            if (candidate.handle != handle)
                continue;
            ++rawBaselineMatches;
            rawBaseline = &candidate;
        }
        if (currentTypedMatches != 1u || rawMatches != 1u
            || rawMap == nullptr || typedBaselineMatches != 1u
            || typedBaseline == nullptr || rawBaselineMatches != 1u
            || rawBaseline == nullptr || rawMap->name != "CELLSTYLEMAP"
            || rawMap->parentHandle != typed->parentHandle
            || rawMap->m_version != version
            || !visualStyleRawIdentityMatches(*rawMap)
            || !retainedCellStyleMapsEqual(
                *typed, *typedBaseline,
                /*compareCellStyleNames=*/false,
                /*compareCellStyleClasses=*/false)
            || !retainedRawDxfObjectsEqual(*rawMap, *rawBaseline))
            return false;
        std::vector<std::pair<std::size_t, std::string>> nameOverrides;
        std::vector<std::pair<std::size_t, std::int32_t>> classOverrides;
        if (!collectCellStyleOverrides(
                *rawBaseline, *typedBaseline, *typed,
                nameOverrides, classOverrides))
            return false;
        return nameOverrides.empty() && classOverrides.empty()
            ? dxfW->writeRawDxfObject(rawMap)
            : dxfW->writeRawDxfObjectWithStringAndInt32Overrides(
                rawMap, nameOverrides, classOverrides);
    } catch (...) {
        return false;
    }
}

namespace {
// Seed the producer's complete ordered grammar. The shared overlay fills in
// typed values; explicit default and null fields are significant to readers.
void appendViewStyleFields(DRW_RawDxfObject& output,
                           std::initializer_list<int> codes) {
    for (const int code : codes) {
        if (code == 340) output.groups.emplace_back(code, "0");
        else if (code == 3 || code == 300) output.groups.emplace_back(code, "");
        else if (code == 40) output.groups.emplace_back(code, 0.0);
        else output.groups.emplace_back(code, 0);
    }
}
}

bool dx_iface::writeDetailViewStyleRaw(DRW_RawDxfObject* raw,
                                       const DRW_DetailViewStyle* typed) {
    if (dxfW == nullptr || typed == nullptr)
        return false;
    try {
        DRW_RawDxfObject output;
        if (raw == nullptr) {
            if (cData == nullptr
                || cData->sourceFormat != dx_source_format::DWG
                || cData->sourceVersion == DRW::UNKNOWNV
                || typed->handle == 0 || typed->handle == DRW::NoHandle
                || typed->parentHandle == 0
                || typed->parentHandle == DRW::NoHandle
                || typed->reactorCount() > 1
                || (typed->reactorCount() == 1u
                    && typed->reactorHandles
                        != std::vector<std::uint32_t>{
                            static_cast<std::uint32_t>(
                                typed->parentHandle)})
                || typed->extensionDictionaryFlag() > 1u
                || (typed->xDictHandle == DRW::NoHandle
                    && typed->extensionDictionaryFlag() != 0u)
                || typed->hasDataStorageBinaryData()
                || !typed->extData.empty() || !typed->appData.empty()
                || !typed->pendingAppIdResolutions.empty()
                || !typed->pendingLayerRefResolutions.empty()) {
                return false;
            }
            output.name = "ACDBDETAILVIEWSTYLE";
            output.handle = typed->handle;
            output.parentHandle = typed->parentHandle;
            output.m_version = cData->sourceVersion;
            output.groups.emplace_back(5, proxyHandleString(typed->handle));
            if (typed->reactorCount() == 1u) {
                output.groups.emplace_back(102, "{ACAD_REACTORS");
                output.groups.emplace_back(
                    330, proxyHandleString(typed->reactorHandles.front()));
                output.groups.emplace_back(102, "}");
            }
            if (typed->xDictHandle != 0u) {
                output.groups.emplace_back(102, "{ACAD_XDICTIONARY");
                output.groups.emplace_back(
                    360, proxyHandleString(typed->xDictHandle));
                output.groups.emplace_back(102, "}");
            }
            output.groups.emplace_back(330,
                                       proxyHandleString(typed->parentHandle));
            output.groups.emplace_back(100, "AcDbModelDocViewStyle");
            appendViewStyleFields(output, {70, 3, 290});
            output.groups.emplace_back(100, "AcDbDetailViewStyle");
            appendViewStyleFields(output, {70, 71, 90});
            output.groups.emplace_back(71, 1);
            appendViewStyleFields(output, {340, 62, 40, 340, 62, 40, 300, 40, 280});
            output.groups.emplace_back(71, 2);
            appendViewStyleFields(output, {340, 90, 62});
            output.groups.emplace_back(71, 3);
            appendViewStyleFields(output, {340, 62, 40, 90, 40, 90, 300});
            output.groups.emplace_back(71, 4);
            appendViewStyleFields(output, {340, 90, 62, 340, 90, 62, 280});
        } else {
            if (raw->name != "DETAILVIEWSTYLE"
                && raw->name != "ACDBDETAILVIEWSTYLE")
                return false;
            output = *raw;
        }
        if (!overlayDetailViewStyleGroups(output, *typed))
            return false;
        if (!dxfW->writeRawDxfObject(&output))
            return false;
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::writeSectionViewStyleRaw(DRW_RawDxfObject* raw,
                                        const DRW_SectionViewStyle* typed) {
    if (dxfW == nullptr || typed == nullptr)
        return false;
    try {
        DRW_RawDxfObject output;
        if (raw == nullptr) {
            if (cData == nullptr
                || cData->sourceFormat != dx_source_format::DWG
                || cData->sourceVersion == DRW::UNKNOWNV
                || typed->handle == 0 || typed->handle == DRW::NoHandle
                || typed->parentHandle == 0
                || typed->parentHandle == DRW::NoHandle
                || typed->reactorCount() > 1
                || (typed->reactorCount() == 1u
                    && typed->reactorHandles
                        != std::vector<std::uint32_t>{
                            static_cast<std::uint32_t>(
                                typed->parentHandle)})
                || typed->extensionDictionaryFlag() > 1u
                || (typed->xDictHandle == DRW::NoHandle
                    && typed->extensionDictionaryFlag() != 0u)
                || typed->hasDataStorageBinaryData()
                || !typed->extData.empty() || !typed->appData.empty()
                || !typed->pendingAppIdResolutions.empty()
                || !typed->pendingLayerRefResolutions.empty())
                return false;
            output.name = "ACDBSECTIONVIEWSTYLE";
            output.handle = typed->handle;
            output.parentHandle = typed->parentHandle;
            output.m_version = cData->sourceVersion;
            output.groups.emplace_back(5, proxyHandleString(typed->handle));
            if (typed->reactorCount() == 1u) {
                output.groups.emplace_back(102, "{ACAD_REACTORS");
                output.groups.emplace_back(
                    330, proxyHandleString(typed->reactorHandles.front()));
                output.groups.emplace_back(102, "}");
            }
            if (typed->xDictHandle != 0u) {
                output.groups.emplace_back(102, "{ACAD_XDICTIONARY");
                output.groups.emplace_back(
                    360, proxyHandleString(typed->xDictHandle));
                output.groups.emplace_back(102, "}");
            }
            output.groups.emplace_back(330,
                                       proxyHandleString(typed->parentHandle));
            output.groups.emplace_back(100, "AcDbModelDocViewStyle");
            appendViewStyleFields(output, {70, 3, 290});
            output.groups.emplace_back(100, "AcDbSectionViewStyle");
            appendViewStyleFields(output, {70, 71, 90});
            output.groups.emplace_back(71, 1);
            appendViewStyleFields(output, {340, 62, 40, 340, 340, 62, 40,
                                           300, 40, 90, 40, 90});
            output.groups.emplace_back(71, 2);
            appendViewStyleFields(output, {340, 90, 62, 340, 90, 62, 40, 40, 40});
            output.groups.emplace_back(71, 3);
            appendViewStyleFields(output, {340, 62, 40, 90, 40, 90, 300});
            output.groups.emplace_back(71, 4);
            appendViewStyleFields(output, {62, 62, 300, 40, 90, 290, 290, 90});
        } else {
            if (raw->name != "SECTIONVIEWSTYLE"
                && raw->name != "ACDBSECTIONVIEWSTYLE")
                return false;
            output = *raw;
        }
        if (!overlaySectionViewStyleGroups(output, *typed))
            return false;
        if (!dxfW->writeRawDxfObject(&output))
            return false;
        return true;
    } catch (...) {
        return false;
    }
}

namespace {

bool buildAc1024VisualStyleRaw(const DRW_VisualStyle& typed,
                               DRW_RawDxfObject& output) {
    const DRW_VisualStyleBody& body = typed.m_body;
    const DRW_VisualStyleEncoding& encoding = body.m_encoding;
    output = DRW_RawDxfObject{};
    output.name = "VISUALSTYLE";
    output.handle = typed.handle;
    output.parentHandle = typed.parentHandle;
    output.m_version = DRW::AC1024;
    output.groups.emplace_back(5, proxyHandleString(typed.handle));
    output.groups.emplace_back(102, "{ACAD_REACTORS");
    output.groups.emplace_back(
        330, proxyHandleString(typed.reactorHandles.front()));
    output.groups.emplace_back(102, "}");
    output.groups.emplace_back(330, proxyHandleString(typed.parentHandle));
    if (typed.xDictHandle != 0u) {
        output.groups.emplace_back(102, "{ACAD_XDICTIONARY");
        output.groups.emplace_back(360, proxyHandleString(typed.xDictHandle));
        output.groups.emplace_back(102, "}");
    }
    output.groups.emplace_back(100, "AcDbVisualStyle");
    output.groups.emplace_back(2, typed.desc);
    output.groups.emplace_back(70, typed.type);
    output.groups.emplace_back(177, body.extLightingModel);
    output.groups.emplace_back(291, body.internalOnly ? 1 : 0);

    const auto appendCompanion = [&output, &encoding](std::size_t index) {
        output.groups.emplace_back(
            176, static_cast<std::int32_t>(encoding.companions[index]));
    };
    const auto appendInteger = [&output, &appendCompanion](
                                   int code, std::int32_t value,
                                   std::size_t companion) {
        output.groups.emplace_back(code, value);
        appendCompanion(companion);
    };
    const auto appendReal = [&output, &appendCompanion](
                                int code, double value,
                                std::size_t companion) {
        output.groups.emplace_back(code, value);
        appendCompanion(companion);
    };
    const auto appendColor = [&output, &appendCompanion, &encoding](
                                 std::size_t colorIndex, int code,
                                 int extensionCode, std::size_t companion) {
        const DRW_VisualStyleColor& color = encoding.colors[colorIndex];
        int dxfColor = color.normalizedIndex;
        if (static_cast<std::uint8_t>(color.rawRgb >> 24u) == 0xC2u)
            dxfColor = 7; // LibreDWG's R2010 CMC fallback ACI.
        else if (static_cast<std::uint8_t>(color.rawRgb >> 24u) == 0xC8u)
            dxfColor = 257; // DXF's explicit None color index.
        output.groups.emplace_back(code, dxfColor);
        if (static_cast<std::uint8_t>(color.rawRgb >> 24u) == 0xC2u) {
            output.groups.emplace_back(
                extensionCode, static_cast<std::uint64_t>(color.rawRgb));
        }
        appendCompanion(companion);
    };

    appendInteger(71, body.faceLightingModel, 0u);
    appendInteger(72, body.faceLightingQuality, 1u);
    appendInteger(73, body.faceColorMode, 2u);
    appendInteger(90, body.faceModifier, 3u);
    appendReal(40, body.faceOpacity, 4u);
    appendReal(41, body.faceSpecular, 5u);
    appendColor(0u, 63, 421, 6u);
    appendInteger(74, body.edgeModel, 7u);
    appendInteger(91, body.edgeStyle, 8u);
    appendColor(1u, 64, 422, 9u);
    appendColor(2u, 65, 423, 10u);
    appendInteger(75, body.edgeObscuredLtype, 11u);
    appendInteger(175, body.edgeIntersectionLtype, 12u);
    appendReal(42, body.edgeCreaseAngle, 13u);
    appendInteger(92, body.edgeModifier, 14u);
    appendColor(3u, 66, 424, 15u);
    appendReal(43, body.edgeOpacity, 16u);
    appendInteger(76, body.edgeWidth, 17u);
    appendInteger(77, body.edgeOverhang, 18u);
    appendInteger(78, body.edgeJitter, 19u);
    appendColor(4u, 67, 425, 20u);
    appendInteger(79, body.edgeSilhouetteWidth, 21u);
    appendInteger(170, body.edgeHaloGap, 22u);
    appendInteger(171, encoding.sourceIsolines, 23u);
    appendInteger(290, body.edgeDoHidePrecision ? 1 : 0, 24u);
    appendInteger(93, body.displaySettings, 25u);
    appendReal(44, body.displayBrightness, 26u);
    appendInteger(173, body.displayShadowType, 27u);
    return true;
}

bool buildAc1021VisualStyleRaw(const DRW_VisualStyle& typed,
                               DRW_RawDxfObject& output) {
    const DRW_VisualStyleBody& body = typed.m_body;
    const DRW_VisualStyleEncoding& encoding = body.m_encoding;
    if (!body.hasLegacyReserved || !std::isfinite(body.legacyReserved))
        return false;
    output = DRW_RawDxfObject{};
    output.name = "VISUALSTYLE";
    output.handle = typed.handle;
    output.parentHandle = typed.parentHandle;
    output.m_version = DRW::AC1021;
    output.groups.emplace_back(5, proxyHandleString(typed.handle));
    output.groups.emplace_back(102, "{ACAD_REACTORS");
    output.groups.emplace_back(
        330, proxyHandleString(typed.reactorHandles.front()));
    output.groups.emplace_back(102, "}");
    output.groups.emplace_back(330, proxyHandleString(typed.parentHandle));
    if (typed.xDictHandle != 0u) {
        output.groups.emplace_back(102, "{ACAD_XDICTIONARY");
        output.groups.emplace_back(360, proxyHandleString(typed.xDictHandle));
        output.groups.emplace_back(102, "}");
    }
    output.groups.emplace_back(100, "AcDbVisualStyle");
    output.groups.emplace_back(2, typed.desc);
    output.groups.emplace_back(70, typed.type);

    const auto appendInteger = [&output](int code, std::int32_t value) {
        output.groups.emplace_back(code, value);
    };
    const auto appendReal = [&output](int code, double value) {
        output.groups.emplace_back(code, value);
    };
    const auto legacyAciForWitnessedCmc = [](std::uint32_t rawRgb) {
        if (rawRgb == 0xC2FFFFFFu)
            return 7;
        if (rawRgb == 0xC2808080u)
            return 9;
        // The admitted AC1021 source also contains C2787878, which has no
        // exact ACI palette entry and therefore uses the true-color fallback.
        return 256;
    };
    const auto appendColor = [&output, &encoding, &legacyAciForWitnessedCmc](
                                std::size_t colorIndex, int code,
                                int extensionCode) {
        const DRW_VisualStyleColor& color = encoding.colors[colorIndex];
        const std::uint8_t method =
            static_cast<std::uint8_t>(color.rawRgb >> 24u);
        const int dxfColor = method == 0xC2u
            ? legacyAciForWitnessedCmc(color.rawRgb)
            : (method == 0xC8u ? 257 : color.normalizedIndex);
        output.groups.emplace_back(code, dxfColor);
        if (method == 0xC2u)
            output.groups.emplace_back(
                extensionCode, static_cast<std::uint64_t>(color.rawRgb));
    };

    appendInteger(71, body.faceLightingModel);
    appendInteger(72, body.faceLightingQuality);
    appendInteger(73, body.faceColorMode);
    appendInteger(90, body.faceModifier);
    appendReal(40, body.faceOpacity);
    appendReal(41, body.faceSpecular);
    appendInteger(62, 5); // Legacy AC1021 face color constant in dwg2.spec.
    const std::uint8_t faceColorMethod = static_cast<std::uint8_t>(
        encoding.colors[0].rawRgb >> 24u);
    output.groups.emplace_back(63, faceColorMethod == 0xC2u
        ? legacyAciForWitnessedCmc(encoding.colors[0].rawRgb)
        : (faceColorMethod == 0xC8u ? 257
                                    : encoding.colors[0].normalizedIndex));
    if (faceColorMethod == 0xC2u)
        output.groups.emplace_back(
            421, static_cast<std::uint64_t>(encoding.colors[0].rawRgb));
    appendInteger(74, body.edgeModel);
    appendInteger(91, body.edgeStyle);
    appendColor(1u, 64, 422);
    appendColor(2u, 65, 423);
    appendInteger(75, body.edgeObscuredLtype);
    appendInteger(175, body.edgeIntersectionLtype);
    appendReal(42, body.edgeCreaseAngle);
    appendInteger(92, body.edgeModifier);
    appendColor(3u, 66, 424);
    appendReal(43, body.edgeOpacity);
    appendInteger(76, body.edgeWidth);
    appendInteger(77, body.edgeOverhang);
    appendInteger(78, body.edgeJitter);
    appendColor(4u, 67, 425);
    appendInteger(79, body.edgeSilhouetteWidth);
    appendInteger(170, body.edgeHaloGap);
    appendInteger(171, body.edgeIsolines);
    appendInteger(290, body.edgeDoHidePrecision ? 1 : 0);
    appendInteger(174, body.edgeStyleApply);
    appendInteger(93, body.displaySettings);
    appendReal(44, body.displayBrightness);
    appendInteger(173, body.displayShadowType);
    appendInteger(291, body.internalOnly ? 1 : 0);
    appendReal(45, body.legacyReserved);
    // XDATA follows all definition groups and retains its source order.
    for (const DRW_Variant* value : typed.extData) {
        if (value == nullptr)
            return false;
        output.groups.push_back(*value);
    }
    return true;
}

bool buildDwgVisualStyleRaw(DRW::Version sourceVersion,
                            const DRW_VisualStyle& typed,
                            DRW_RawDxfObject& output) {
    if (sourceVersion == DRW::AC1021)
        return buildAc1021VisualStyleRaw(typed, output);
    if (sourceVersion == DRW::AC1024)
        return buildAc1024VisualStyleRaw(typed, output);
    return false;
}

} // namespace

bool dx_iface::writeVisualStyleRaw(DRW_RawDxfObject* raw,
                                   const DRW_VisualStyle* typed) {
    if (dxfW == nullptr || typed == nullptr)
        return false;
    try {
        if (raw != nullptr) {
            if (raw->name != "VISUALSTYLE"
                || raw->handle != typed->handle
                || raw->parentHandle != typed->parentHandle
                || raw->m_version != dxfW->getVersion()
                || !visualStyleRawIdentityMatches(*raw))
                return false;
            return dxfW->writeRawDxfObject(raw);
        }

        if (cData == nullptr
            || cData->sourceFormat != dx_source_format::DWG
            || dxfW->getVersion() != cData->sourceVersion
            || !cData->hasCompleteDwgVisualStyleSourceProfile()
            || !hasUnchangedDxfVisualStyles())
            return false;
        const auto source = m_dxfVisualStyles.find(typed->handle);
        if (source == m_dxfVisualStyles.end()
            || !visualStyleModelEqual(*typed, source->second.model,
                                      cData->sourceVersion))
            return false;
        return dxfW->writeRawDxfObject(&source->second.output);
    } catch (...) {
        return false;
    }
}

bool dx_iface::collectAc1024AcdsOpaqueProxyObjects(
        const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
        std::vector<std::uint32_t>& materialHandles, bool debug) {
    const auto reject = [debug](const char* reason,
                                std::uint32_t handle = 0u) {
        if (debug)
            std::cerr << "AC1024 ACSH opaque-proxy closure rejected: handle="
                      << proxyHandleString(handle) << " reason=" << reason
                      << '\n';
        return false;
    };
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || data.importGeneration == 0u
        || data.acdsHistoryDwgFrameCaptureFailed
        || data.dwgAssociativeCaptureFailed
        || data.dwgReadOutcome.opaqueSourceCaptureFailed
        || data.acdsHistoryDwgFrames.empty()
        || data.acdsHistoryDwgFrames.size()
            > kMaxAdapterAcDsHistoryDwgFrameRecords
        || !data.dwgClassCoverage.m_complete
        || data.dwgClassCoverage.m_status
            != DRW_DwgClassCoverageStatus::FinalizedComplete
        || !data.proxyObjects.empty() || !data.rawProxyObjects.empty())
        return reject("source, capture, class table, or mixed-proxy profile");

    try {
        using FrameKey = dx_data::StandardDwgFrameKey;
        std::unordered_set<std::uint32_t> sourceTargets;
        std::unordered_map<std::uint32_t, std::size_t> classCounts;
        std::unordered_map<std::uint32_t, const DRW_UnsupportedObject*>
            acdsByHandle;
        std::unordered_map<std::uint32_t, DRW::ETYPE> entityTypesByHandle;
        std::unordered_map<std::uint32_t, std::size_t> dictionaryHandleCounts;
        std::unordered_map<std::uint32_t, std::size_t> materialHandleCounts;
        std::unordered_set<std::uint32_t> acdsOwnerHandles;
        std::unordered_set<std::uint32_t> proxyCandidateHandles;
        std::vector<const DRW_UnsupportedObject*> proxyFrames;
        std::vector<DRW_RawDxfObject> projected;
        std::set<std::uint32_t> projectedMaterials;
        proxyFrames.reserve(data.acdsHistoryDwgFrames.size()
                            + data.dwgAssociativeObjects.size());
        for (const DRW_UnsupportedObject& frame :
             data.acdsHistoryDwgFrames)
            proxyFrames.push_back(&frame);
        std::unordered_set<std::uint32_t> persistentSubentHandles;
        persistentSubentHandles.reserve(data.dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             data.dwgAssociativeObjects) {
            const bool assocPersistentManager =
                object.m_recordName == "ACDBASSOCPERSSUBENTMANAGER";
            const bool barePersistentManager =
                object.m_recordName == "ACDBPERSSUBENTMANAGER";
            if (!assocPersistentManager && !barePersistentManager)
                continue;
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !persistentSubentHandles.insert(object.handle).second)
                return reject("duplicate persistent subentity manager identity",
                              object.handle);
            const FrameKey key{data.importGeneration, object.handle};
            const auto raw = data.m_opaqueDwgSourceFrames.find(key);
            if (raw == data.m_opaqueDwgSourceFrames.end()
                || data.m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || raw->second.m_handle != object.handle
                || raw->second.m_recordName != object.m_recordName
                || raw->second.m_className
                    != (assocPersistentManager
                        ? "AcDbAssocPersSubentManager"
                        : "AcDbPersSubentManager")
                || raw->second.m_parentHandle != object.parentHandle
                || raw->second.m_reactorHandles != object.reactorHandles
                || raw->second.m_xDictHandle != object.xDictHandle)
                return reject("persistent subentity manager lacks an exact captured frame",
                              object.handle);
            proxyFrames.push_back(&raw->second);
        }
        if (proxyFrames.size() > kMaxAdapterAcDsHistoryDwgFrameRecords)
            return reject("proxy frame profile exceeds its record bound");
        projected.reserve(proxyFrames.size());
        sourceTargets.reserve(data.dwgReadOutcome.opaqueViewCallbacks
                              + proxyFrames.size());
        acdsByHandle.reserve(data.acdsHistoryDwgFrames.size());
        proxyCandidateHandles.reserve(proxyFrames.size());
        acdsOwnerHandles.reserve(proxyFrames.size());
        entityTypesByHandle.reserve(data.acdsHistoryDwgFrames.size());
        dictionaryHandleCounts.reserve(data.acdsHistoryDwgFrames.size());
        materialHandleCounts.reserve(data.materials.size());

        const auto addHandle = [&sourceTargets](std::uint32_t handle) {
            if (handle != 0u && handle != DRW::NoHandle)
                sourceTargets.insert(handle);
        };
        const auto addRange = [&addHandle](const auto& records) {
            for (const auto& record : records)
                addHandle(record.handle);
        };
        const auto resolveAppIdName = [&data](std::uint32_t handle,
                                               std::string& name) {
            const auto source = data.m_standardDwgAppIdSources.find(
                {data.importGeneration, handle});
            if (source == data.m_standardDwgAppIdSources.end()
                || !source->second || source->second->handle != handle
                || source->second->name.empty())
                return false;
            name = source->second->name;
            return true;
        };
        const auto resolveLayerName = [&data](std::uint32_t handle,
                                               std::string& name) {
            const auto source = data.m_standardDwgLayerSources.find(
                {data.importGeneration, handle});
            if (source == data.m_standardDwgLayerSources.end()
                || !source->second || source->second->handle != handle
                || source->second->name.empty())
                return false;
            name = source->second->name;
            return true;
        };
        const FrameKey first{data.importGeneration, 0u};
        for (auto current = data.m_opaqueDwgSourceFrameIdentities.lower_bound(first);
             current != data.m_opaqueDwgSourceFrameIdentities.end()
                 && current->first == data.importGeneration; ++current)
            addHandle(current->second);
        for (auto current = data.m_standardDwgObjectFrames.lower_bound(first);
             current != data.m_standardDwgObjectFrames.end()
                 && current->first.first == data.importGeneration; ++current)
            addHandle(current->first.second);
        for (auto current = data.m_standardDwgAppIdSources.lower_bound(first);
             current != data.m_standardDwgAppIdSources.end()
                 && current->first.first == data.importGeneration; ++current)
            addHandle(current->first.second);
        for (auto current = data.m_standardDwgLayerSources.lower_bound(first);
             current != data.m_standardDwgLayerSources.end()
                 && current->first.first == data.importGeneration; ++current)
            addHandle(current->first.second);
        addRange(data.lineTypes);
        addRange(data.layers);
        addRange(data.textStyles);
        addRange(data.appIds);
        addRange(data.blockRecords);
        addRange(data.layouts);
        addRange(data.dictionaries);
        addRange(data.xRecords);
        addRange(data.materials);
        addRange(data.placeholders);
        addRange(data.mLineStyles);
        addRange(data.evaluationGraphs);
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block == nullptr)
                return reject("null block in target inventory");
            addHandle(block->handle);
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    return reject("null entity in target inventory");
                addHandle(entity->handle);
            }
        }
        if (data.mBlock == nullptr)
            return reject("missing model-space block");
        addHandle(data.mBlock->handle);
        for (const DRW_Entity* entity : data.mBlock->ent) {
            if (entity == nullptr)
                return reject("null model-space entity");
            addHandle(entity->handle);
        }

        for (const DRW_UnsupportedObject* frame : proxyFrames) {
            if (frame == nullptr || frame->m_handle == 0u
                || frame->m_handle == DRW::NoHandle
                || !proxyCandidateHandles.insert(frame->m_handle).second)
                return reject("duplicate or invalid captured source handle",
                              frame == nullptr ? 0u : frame->m_handle);
            if (frame->m_recordName.rfind("ACSH_", 0u) == 0u
                || frame->m_recordName == "ACAD_EVALUATION_GRAPH") {
                if (!acdsByHandle.emplace(frame->m_handle, frame).second)
                    return reject("duplicate captured ACSH source handle",
                                  frame->m_handle);
            }
            if (frame->m_parentHandle != 0u
                && frame->m_parentHandle != DRW::NoHandle)
                acdsOwnerHandles.insert(frame->m_parentHandle);
            addHandle(frame->m_handle);
        }

        // The retained ACAD2013 projections establish this bounded AC1024
        // owner profile: ACSH proxy objects are owned by 3DSOLID entities,
        // other captured ACSH objects, or typed DICTIONARY objects. A present
        // handle with another kind is not an owner proof.
        std::unordered_set<const dx_ifaceBlock*> visitedBlocks;
        const auto indexEntityTypes = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return false;
            if (!visitedBlocks.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    return false;
                if (entity->handle == 0u || entity->handle == DRW::NoHandle)
                    continue;
                if (acdsOwnerHandles.count(entity->handle) == 0u)
                    continue;
                if (!entityTypesByHandle.emplace(entity->handle,
                                                 entity->eType).second)
                    return false;
            }
            return true;
        };
        if (!indexEntityTypes(data.mBlock))
            return reject("duplicate or invalid source entity target identity");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!indexEntityTypes(block))
                return reject("duplicate or invalid source entity target identity");
        }
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (acdsOwnerHandles.count(dictionary.handle) != 0u
                && dictionary.handle != 0u
                && dictionary.handle != DRW::NoHandle)
                ++dictionaryHandleCounts[dictionary.handle];
        }
        if (data.hasNamedObjectDictionary
            && data.namedObjectDictionary.handle != 0u
            && data.namedObjectDictionary.handle != DRW::NoHandle
            && acdsOwnerHandles.count(
                   data.namedObjectDictionary.handle) != 0u)
            ++dictionaryHandleCounts[data.namedObjectDictionary.handle];
        for (const DRW_Material& material : data.materials) {
            if (material.handle != 0u && material.handle != DRW::NoHandle)
                ++materialHandleCounts[material.handle];
        }

        for (const DRW_UnsupportedObject* framePointer : proxyFrames) {
            if (framePointer == nullptr)
                return reject("null source frame in proxy inventory");
            const DRW_UnsupportedObject& frame = *framePointer;
            const bool persistentSubentManager =
                frame.m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
                || frame.m_recordName == "ACDBPERSSUBENTMANAGER";
            if (persistentSubentManager) {
                if (frame.m_reactorHandles.size() != 1u
                    || frame.m_reactorHandles.front()
                        != frame.m_parentHandle
                    || frame.m_xDictHandle != 0u)
                    return reject("persistent subentity manager common links are outside the observed owner/reactor profile",
                                  frame.m_handle);
            } else {
                // Neither retained ACAD2013 projection has reactor or
                // XDICTIONARY links on the captured ACSH records.
                if (!frame.m_reactorHandles.empty())
                    return reject("reactor links are outside the observed ACSH frame profile",
                                  frame.m_handle);
                if (frame.m_xDictHandle != 0u)
                    return reject("xDictionary link is outside the observed ACSH profile",
                                  frame.m_handle);
            }
            DRW_RawDxfObject raw;
            std::uint16_t sourceClassNumber = 0u;
            std::vector<DRW_ProxyObjectIdRef> references;
            if (!makeAc1024OpaqueDwgRawProxyObject(
                    data, frame, raw, sourceClassNumber, references,
                    resolveAppIdName, resolveLayerName, debug)) {
                if (debug)
                    std::cerr << "AC1024 ACSH projection frame details: handle="
                              << proxyHandleString(frame.m_handle)
                              << " record=" << frame.m_recordName
                              << " class=" << frame.m_className
                              << " type=" << frame.m_objectType
                              << " frameVersion="
                              << static_cast<unsigned>(frame.m_version)
                              << " custom=" << frame.m_isCustomClass
                              << " entity=" << frame.m_isEntity
                              << " hasClass=" << frame.m_hasClassDefinition
                              << " storage=" << frame.m_hasDataStorage
                              << " rawBytes=" << frame.m_rawBytes.size()
                              << " objectBytes=" << frame.m_objectSize
                              << " bodyBits=" << frame.m_bodyBitSize
                              << " owner="
                              << proxyHandleString(frame.m_parentHandle)
                              << " reactors=" << frame.m_reactorHandles.size()
                              << " xdict="
                              << proxyHandleString(frame.m_xDictHandle)
                              << " commonEvidence="
                              << static_cast<unsigned>(
                                  frame.m_commonLinkEvidence)
                              << " commonValidated="
                              << frame.m_commonHandleDataValidated << '\n';
                return reject("source frame cannot be projected", frame.m_handle);
            }
            if (data.m_opaqueDwgSourceFrameIdentities.count(
                    {data.importGeneration, frame.m_handle}) != 1u)
                return reject("source-frame callback identity is absent",
                              frame.m_handle);
            ++classCounts[sourceClassNumber];

            const auto requireTarget = [&](std::uint64_t target) {
                return target <= std::numeric_limits<std::uint32_t>::max()
                    && sourceTargets.count(
                        static_cast<std::uint32_t>(target)) == 1u;
            };
            if (!requireTarget(frame.m_parentHandle))
                return reject("common owner has no captured source target",
                              frame.m_handle);
            const auto ownerEntity = entityTypesByHandle.find(
                frame.m_parentHandle);
            const bool ownerIs3dSolid =
                ownerEntity != entityTypesByHandle.end()
                && ownerEntity->second == DRW::E3DSOLID;
            const bool ownerIsAcdsObject =
                acdsByHandle.count(frame.m_parentHandle) == 1u;
            const auto ownerDictionary = dictionaryHandleCounts.find(
                frame.m_parentHandle);
            const bool ownerIsDictionary =
                ownerDictionary != dictionaryHandleCounts.end()
                && ownerDictionary->second == 1u;
            if (persistentSubentManager
                && (!ownerIsDictionary || ownerIs3dSolid
                    || ownerIsAcdsObject
                    || !requireTarget(frame.m_reactorHandles.front())))
                return reject("persistent subentity manager owner/reactor is not the observed unique DICTIONARY target",
                              frame.m_handle);
            const bool ownerHasWrongEntityKind =
                ownerEntity != entityTypesByHandle.end()
                && !ownerIs3dSolid;
            const bool ownerHasAmbiguousDictionary =
                ownerDictionary != dictionaryHandleCounts.end()
                && ownerDictionary->second != 1u;
            if (static_cast<unsigned>(ownerIs3dSolid)
                    + static_cast<unsigned>(ownerIsAcdsObject)
                    + static_cast<unsigned>(ownerIsDictionary) != 1u
                || ownerHasWrongEntityKind || ownerHasAmbiguousDictionary) {
                return reject("common owner has an unsupported target kind",
                              frame.m_handle);
            }
            for (const DRW_ProxyObjectIdRef& reference : references) {
                if (persistentSubentManager)
                    return reject("persistent subentity manager body references are outside the observed profile",
                                  frame.m_handle);
                if (reference.m_handle == 0u) {
                    const bool typedNull =
                        (reference.m_handleCode == DRW::DwgSoftPointer
                         || reference.m_handleCode == DRW::DwgHardPointer)
                        && reference.m_rawHandle == 0u;
                    if (!typedNull)
                        return reject("unqualified null proxy reference",
                                      frame.m_handle);
                    continue;
                }
                if (!requireTarget(reference.m_handle))
                    return reject("proxy reference has no captured target",
                                  frame.m_handle);
                if (reference.m_dxfCode == 360) {
                    if (acdsByHandle.count(static_cast<std::uint32_t>(
                            reference.m_handle)) != 1u)
                        return reject("group-360 target is not a captured ACSH object",
                                      frame.m_handle);
                } else if (reference.m_dxfCode == 330
                           || reference.m_dxfCode == 340) {
                    const auto material = materialHandleCounts.find(
                        static_cast<std::uint32_t>(reference.m_handle));
                    if (material == materialHandleCounts.end()
                        || material->second != 1u)
                        return reject("group-330/340 target is not a unique MATERIAL",
                                      frame.m_handle);
                    if (reference.m_dxfCode == 340)
                        projectedMaterials.insert(
                            static_cast<std::uint32_t>(reference.m_handle));
                } else {
                    return reject("proxy reference has an unsupported target role",
                                  frame.m_handle);
                }
            }
            projected.push_back(std::move(raw));
        }

        for (const DRW_DwgClassCoverageEntry& entry :
             data.dwgClassCoverage.m_entries) {
            const bool acdsClass = entry.m_recordName == "ACAD_EVALUATION_GRAPH"
                || entry.m_recordName.rfind("ACSH_", 0u) == 0u;
            const bool persistentSubentManager =
                entry.m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
                && entry.m_className == "AcDbAssocPersSubentManager"
                && entry.m_appName == "ObjectDBX Classes";
            const bool barePersistentSubentManager =
                entry.m_recordName == "ACDBPERSSUBENTMANAGER"
                && entry.m_className == "AcDbPersSubentManager"
                && entry.m_appName == "AcDbPersSubentManager";
            if (!acdsClass && !persistentSubentManager
                && !barePersistentSubentManager)
                continue;
            const auto count = classCounts.find(entry.m_classNumber);
            const std::size_t actual = count == classCounts.end()
                ? 0u : count->second;
            if (entry.m_state != DRW_DwgClassCoverageState::Published
                || entry.m_instanceCount < 0
                || actual
                    != static_cast<std::size_t>(entry.m_instanceCount))
                return reject("source class count does not match retained frames");
        }

        if (projected.size() != proxyFrames.size())
            return reject("projected-frame census mismatch");
        objects.insert(objects.end(),
                       std::make_move_iterator(projected.begin()),
                       std::make_move_iterator(projected.end()));
        materialHandles.insert(materialHandles.end(),
                               projectedMaterials.begin(),
                               projectedMaterials.end());
        return true;
    } catch (...) {
        return reject("allocation or source-index failure");
    }
}

bool dx_iface::collectAcdsHistoryProxyObjects(
    const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
    std::vector<std::uint32_t>& materialHandles, bool debug) {
    if (data.dataStorageSections.empty())
        return true;
    std::vector<const DRW_ModelerGeometry*> linkedModelers;
    const auto inspect = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr
                || (!entity->hasDataStorageRecord
                    && !entity->hasDataStorageBinaryData()
                    && entity->dataStorageData.empty())) {
                continue;
            }
            if (entity->eType != DRW::E3DSOLID
                && entity->eType != DRW::REGION) {
                return false;
            }
            linkedModelers.push_back(
                static_cast<const DRW_ModelerGeometry*>(entity));
        }
        return true;
    };
    if (!inspect(data.mBlock))
        return false;
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != data.mBlock && !inspect(block))
            return false;
    }

    AcdsProxyHandleIndex byHandle;
    try {
        byHandle.reserve(data.proxyObjects.size());
        for (const DRW_ProxyObject& proxy : data.proxyObjects) {
            if (proxy.handle == 0
                || !byHandle.emplace(proxy.handle, &proxy).second) {
                if (debug) {
                    std::cerr << "ACDS history proxy index rejected: handle="
                              << proxyHandleString(proxy.handle)
                              << " reason=duplicate or zero source proxy handle\n";
                }
                return false;
            }
        }
    } catch (...) {
        if (debug) {
            std::cerr << "ACDS history proxy index rejected: "
                         "exception while indexing source proxy objects\n";
        }
        return false;
    }

    const std::size_t startingObjectCount = objects.size();
    std::unordered_set<std::uint32_t> modelerHandles;
    for (const DRW_ModelerGeometry* modeler : linkedModelers) {
        if (modeler == nullptr || modeler->handle == 0
            || !modelerHandles.insert(modeler->handle).second) {
            return false;
        }
        if (modeler->m_historyHandle == 0) {
            // REGION and 3DSOLID may lack operation history (e.g. BREP
            // removes solid history). inspect() already limited the entity
            // kinds. Do not invent a graph; the final inventory check still
            // refuses every unused proxy rather than dropping it.
            continue;
        }
        if (modeler->eType != DRW::E3DSOLID
            || !collectAcdsHistoryProxyGraph(data, *modeler, byHandle, objects,
                                             materialHandles, debug)) {
            return false;
        }
    }

    // This converter slice only emits proxy records that participate in the
    // witnessed modeler closures. Refuse to silently drop any other proxy.
    return objects.size() - startingObjectCount == data.proxyObjects.size();
}

bool dx_iface::collectAcdsTypedPrimitiveHistoryObjects(
    const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
    std::vector<DRW_EvaluationGraph>& graphs,
    std::vector<std::uint32_t>& materialHandles, bool debug) {
    const auto reject = [&](const char* reason, std::uint32_t handle = 0) {
        if (debug) {
            std::cerr << "ACDS typed primitive closure rejected: handle="
                      << proxyHandleString(handle) << " reason=" << reason
                      << '\n';
        }
        return false;
    };
    const auto isQualifiedAc1021InlineSabModeler = [](
            const DRW_ModelerGeometry& modeler) {
        if (modeler.eType != DRW::E3DSOLID
            || modeler.m_dwgSourceVersion != DRW::AC1021
            || modeler.m_modelerVersion != 2u || modeler.m_isEmpty
            || !modeler.m_hasModelerData || modeler.m_objectSize == 0u
            || modeler.m_rawBytes.size() != modeler.m_objectSize
            || modeler.m_dwgAcisPayload.empty()
            || modeler.m_payloadRanges.size() != 1u
            || modeler.hasDataStorageRecord
            || modeler.hasDataStorageBinaryData()
            || !modeler.dataStorageData.empty())
            return false;
        const DRW_ModelerPayloadRange& range =
            modeler.m_payloadRanges.front();
        if (range.m_kind != DRW_ModelerPayloadRange::Kind::Sab
            || range.m_section != DRW_ModelerPayloadRange::Section::Body
            || range.m_consistency
                   != DRW_ModelerPayloadRange::Consistency::Exact
            || range.m_confidence
                   != DRW_ModelerPayloadRange::Confidence::Marker
            || range.m_length != modeler.m_dwgAcisPayload.size()
            || range.m_bitOffset >= 8u)
            return false;
        DRW_SabData sab;
        return drw_parseSab(modeler.m_dwgAcisPayload.data(),
                            modeler.m_dwgAcisPayload.size(), sab)
            && sab.header.signature == "ACIS BinaryFile"
            && sab.header.version == 21200;
    };
    bool hasQualifiedInlineSabModeler = false;
    const auto findInlineSabModeler = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr || entity->eType != DRW::E3DSOLID)
                continue;
            const auto* modeler =
                static_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler->m_dwgAcisPayload.empty())
                continue;
            if (!isQualifiedAc1021InlineSabModeler(*modeler)
                || hasQualifiedInlineSabModeler)
                return false;
            hasQualifiedInlineSabModeler = true;
        }
        return true;
    };
    if (data.sourceFormat == dx_source_format::DWG
        && data.sourceVersion == DRW::AC1021) {
        if (!findInlineSabModeler(data.mBlock))
            return reject("multiple or unqualified AC1021 inline SAB modelers");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != data.mBlock && !findInlineSabModeler(block))
                return reject("multiple or unqualified AC1021 inline SAB modelers");
        }
    }
    if ((data.dataStorageSections.empty() && !hasQualifiedInlineSabModeler)
        || !data.proxyObjects.empty()
        || !data.rawProxyObjects.empty()) {
        return reject("typed lane requires a qualified carrier and no proxy records");
    }
    if (!data.dwgClassCoverage.m_complete
        || data.dwgClassCoverage.m_status
               != DRW_DwgClassCoverageStatus::FinalizedComplete) {
        return reject("source CLASSES coverage is incomplete");
    }

    const auto hasOnePublishedClass = [&data](const char* recordName,
                                               const char* className) {
        std::size_t matches = 0;
        std::uint16_t classNumber = 0;
        for (const DRW_DwgClassCoverageEntry& entry :
             data.dwgClassCoverage.m_entries) {
            if (entry.m_recordName != recordName
                || entry.m_className != className) {
                continue;
            }
            ++matches;
            classNumber = entry.m_classNumber;
            if (entry.m_state != DRW_DwgClassCoverageState::Published
                || entry.m_classNumber < 500u
                || entry.m_entityFlagRaw != 0x1F3u) {
                return false;
            }
        }
        return matches == 1u && classNumber >= 500u;
    };
    const bool hasBoxClass = hasOnePublishedClass(
        "ACSH_BOX_CLASS", "AcDbShBox");
    const bool hasTorusClass = hasOnePublishedClass(
        "ACSH_TORUS_CLASS", "AcDbShTorus");
    if (!hasOnePublishedClass("ACSH_HISTORY_CLASS", "AcDbShHistory")
        || !hasOnePublishedClass("ACAD_EVALUATION_GRAPH", "AcDbEvalGraph")
        || hasBoxClass == hasTorusClass) {
        return reject("required source custom-class metadata is not unique");
    }

    const auto hasCompletePrefixes = [](
        const DRW_AcShHistoryObject& object,
        std::initializer_list<DRW_AssociativePrefixStatus::Kind> kinds) {
        if (object.m_prefixStatuses.size() != kinds.size())
            return false;
        auto expected = kinds.begin();
        for (const DRW_AssociativePrefixStatus& status :
             object.m_prefixStatuses) {
            if (expected == kinds.end() || status.m_kind != *expected
                || status.m_status
                       != DRW_AssociativePrefixStatus::ParseStatus::Complete) {
                return false;
            }
            ++expected;
        }
        return expected == kinds.end();
    };
    const auto commonLinksAreEmpty = [](const DRW_TableEntry& object) {
        return object.extData.empty() && object.appData.empty()
            && object.reactorHandles.empty() && object.xDictHandle == 0
            // ODA §14.5.2 defines the R2004+ XDic Missing Flag as 1 when
            // no XDictionary handle is stored. This is the normal no-dict
            // state and does not represent an omitted DXF extension edge.
            && object.extensionDictionaryFlag() <= 1u;
    };
    const auto historyNodeColorIsDxfRepresentable = [](
            const DRW_AcShHistoryObject::HistoryNodePrefix& color) {
        if (color.m_hasRgbColor || !color.m_colorName.empty()
            || !color.m_colorBookName.empty())
            return false;
        if (!color.m_hasColorCmcMetadata)
            return true;
        if (color.m_colorFlags != 0
            || (color.m_colorIndexIsReserved
                && color.m_colorIndexRaw != 0))
            return false;
        switch (color.m_colorMethod) {
        case 0xC0u: // ByLayer
            return color.m_colorIndex == 256u;
        case 0xC1u: // ByBlock
            return color.m_colorIndex == 0u;
        case 0xC3u: // ACI
            return color.m_colorIndex > 0u && color.m_colorIndex <= 255u;
        default:
            // Truecolor and other CMC methods have no verified ACSH DXF
            // mapping in this serializer; do not project them as group 62.
            return false;
        }
    };

    std::unordered_map<std::uint32_t, const DRW_AcShHistoryObject*> historyByHandle;
    for (const DRW_AcShHistoryObject& object : data.acshHistoryObjects) {
        if (object.handle == 0
            || !historyByHandle.emplace(object.handle, &object).second) {
            return reject("duplicate or zero typed ACSH handle", object.handle);
        }
    }
    std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> graphByHandle;
    for (const DRW_EvaluationGraph& graph : data.evaluationGraphs) {
        if (graph.handle == 0
            || !graphByHandle.emplace(graph.handle, &graph).second) {
            return reject("duplicate or zero EvaluationGraph handle",
                          graph.handle);
        }
    }

    std::vector<const DRW_ModelerGeometry*> modelers;
    const auto inspect = [&modelers,
                          &isQualifiedAc1021InlineSabModeler](
            const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr
                || (!entity->hasDataStorageRecord
                    && !entity->hasDataStorageBinaryData()
                    && entity->dataStorageData.empty()
                    && (entity->eType != DRW::E3DSOLID
                        || !isQualifiedAc1021InlineSabModeler(
                            *static_cast<const DRW_ModelerGeometry*>(entity))))) {
                continue;
            }
            if (entity->eType != DRW::E3DSOLID
                && entity->eType != DRW::REGION) {
                return false;
            }
            modelers.push_back(
                static_cast<const DRW_ModelerGeometry*>(entity));
        }
        return true;
    };
    if (!inspect(data.mBlock))
        return reject("DataStorage owner is not a modeler entity");
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != data.mBlock && !inspect(block))
            return reject("DataStorage owner is not a modeler entity");
    }

    std::vector<DRW_RawDxfObject> typedObjects;
    std::vector<DRW_EvaluationGraph> typedGraphs;
    std::vector<std::uint32_t> typedMaterials;
    std::unordered_set<std::uint32_t> modelerHandles;
    std::unordered_set<std::uint32_t> usedHistoryHandles;
    std::unordered_set<std::uint32_t> usedGraphHandles;
    std::unordered_set<std::uint32_t> usedShapeHandles;

    const auto addString = [](DRW_RawDxfObject& object, int code,
                              const std::string& value) {
        object.groups.emplace_back(code, value);
    };
    const auto addInt = [](DRW_RawDxfObject& object, int code,
                           std::int32_t value) {
        object.groups.emplace_back(code, value);
    };
    const auto buildHistoryObject = [&](const DRW_AcShHistoryObject& history,
                                        DRW_RawDxfObject& output) {
        output.name = "ACSH_HISTORY_CLASS";
        output.handle = history.handle;
        output.parentHandle = history.parentHandle;
        addString(output, 5, proxyHandleString(history.handle));
        addString(output, 330, proxyHandleString(history.parentHandle));
        addString(output, 100, "AcDbShHistory");
        addInt(output, 90, history.m_major);
        addInt(output, 91, history.m_minor);
        addString(output, 360, proxyHandleString(history.m_ownerHandle));
        addInt(output, 92, history.m_historyNodeId);
        addInt(output, 280, history.m_showHistory ? 1 : 0);
        addInt(output, 281, history.m_recordHistory ? 1 : 0);
        return true;
    };
    const auto buildPrimitiveObject = [&](const DRW_AcShHistoryObject& shape,
                                          DRW_RawDxfObject& output) {
        const bool isTorus = shape.m_recordName == "ACSH_TORUS_CLASS";
        output.name = shape.m_recordName;
        output.handle = shape.handle;
        output.parentHandle = shape.parentHandle;
        addString(output, 5, proxyHandleString(shape.handle));
        addString(output, 330, proxyHandleString(shape.parentHandle));
        addString(output, 100, "AcDbEvalExpr");
        addInt(output, 90, shape.m_evalExprPrefix.m_id);
        addInt(output, 98, shape.m_evalExprPrefix.m_value98);
        addInt(output, 99, shape.m_evalExprPrefix.m_value99);
        addString(output, 100, "AcDbShHistoryNode");
        addInt(output, 90, shape.m_historyNodePrefix.m_major);
        addInt(output, 91, shape.m_historyNodePrefix.m_minor);
        int code = 40;
        for (double value : shape.m_historyNodePrefix.m_transform)
            output.groups.emplace_back(code++, value);
        addInt(output, 62, static_cast<std::int32_t>(
            shape.m_historyNodePrefix.m_colorIndex));
        addInt(output, 92, shape.m_historyNodePrefix.m_nodeValue);
        addString(output, 347, proxyHandleString(
            shape.m_historyNodePrefix.m_handle));
        addString(output, 100, "AcDbShPrimitive");
        addString(output, 100, isTorus ? "AcDbShTorus" : "AcDbShBox");
        addInt(output, 90, shape.m_major);
        addInt(output, 91, shape.m_minor);
        for (std::size_t index = 0; index < shape.m_shapeParams.size(); ++index)
            output.groups.emplace_back(40 + static_cast<int>(index),
                                       shape.m_shapeParams[index]);
        return true;
    };

    for (const DRW_ModelerGeometry* modeler : modelers) {
        if (modeler == nullptr || modeler->handle == 0
            || !modelerHandles.insert(modeler->handle).second) {
            return reject("duplicate or zero DataStorage modeler handle");
        }
        if (modeler->m_historyHandle == 0) {
            // A historyless REGION/3DSOLID may coexist with a typed BOX.
            // Keep closing all actual histories and reject leftover objects
            // below; absence is not permission to discard a partial graph.
            continue;
        }
        if (modeler->eType != DRW::E3DSOLID)
            return reject("only 3DSOLID may own the BOX history profile",
                          modeler->handle);
        const auto historyIt = historyByHandle.find(modeler->m_historyHandle);
        if (historyIt == historyByHandle.end())
            return reject("modeler history handle is not typed",
                          modeler->m_historyHandle);
        const DRW_AcShHistoryObject& history = *historyIt->second;
        const bool historyCommonLinksEmpty = commonLinksAreEmpty(history);
        const bool historyPrefixesComplete = hasCompletePrefixes(history, {
            DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode});
        if (history.m_recordName != "ACSH_HISTORY_CLASS"
            || history.parentHandle != modeler->handle
            || history.m_ownerHandle == 0
            || history.m_major > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || history.m_minor > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || history.m_historyNodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || !historyCommonLinksEmpty || !historyPrefixesComplete) {
            return reject("history object owner or body is incomplete",
                          history.handle);
        }
        const auto graphIt = graphByHandle.find(history.m_ownerHandle);
        if (graphIt == graphByHandle.end())
            return reject("history graph handle is not typed",
                          history.m_ownerHandle);
        const DRW_EvaluationGraph& graph = *graphIt->second;
        if (graph.parentHandle != history.handle || graph.m_value96 != 1
            || graph.m_value97 != 1 || graph.m_nodes.size() != 1u
            || !graph.m_edges.empty() || !commonLinksAreEmpty(graph)) {
            return reject("EvaluationGraph shape is outside the BOX profile",
                          graph.handle);
        }
        const DRW_EvaluationGraphNode& node = graph.m_nodes.front();
        if (node.m_index != 0 || node.m_flags != 32
            || node.m_nextNodeIndex != 1 || node.m_data1 != -1
            || node.m_data2 != -1 || node.m_data3 != -1
            || node.m_data4 != -1 || node.m_expressionHandle == 0) {
            return reject("EvaluationGraph node is outside the BOX profile",
                          graph.handle);
        }
        const auto boxIt = historyByHandle.find(node.m_expressionHandle);
        if (boxIt == historyByHandle.end())
            return reject("graph expression handle is not typed",
                          node.m_expressionHandle);
        const DRW_AcShHistoryObject& shape = *boxIt->second;
        const bool isBox = shape.m_recordName == "ACSH_BOX_CLASS";
        const bool isTorus = shape.m_recordName == "ACSH_TORUS_CLASS";
        if ((!isBox && !isTorus)
            || (isBox && !hasBoxClass) || (isTorus && !hasTorusClass)
            || shape.parentHandle != graph.handle
            || !commonLinksAreEmpty(shape)
            || !hasCompletePrefixes(shape, {
                DRW_AssociativePrefixStatus::Kind::AcDbEvalExpr,
                DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode,
                DRW_AssociativePrefixStatus::Kind::AcShActionBody})
            || !shape.m_evalExprPrefix.m_complete
            || shape.m_evalExprPrefix.m_hasEvaluatedValue
            || shape.m_evalExprPrefix.m_valueCode > 0
            || shape.m_evalExprPrefix.m_id <= 0
            || !shape.m_historyNodePrefix.m_complete
            || shape.m_historyNodePrefix.m_major < 0
            || shape.m_historyNodePrefix.m_minor < 0
            || static_cast<std::uint32_t>(
                   shape.m_historyNodePrefix.m_major) != history.m_major
            || static_cast<std::uint32_t>(
                   shape.m_historyNodePrefix.m_minor) != history.m_minor
            || shape.m_historyNodePrefix.m_nodeValue != (isBox ? 3 : 0)
            || (isBox && shape.m_historyNodePrefix.m_handle == 0)
            || (isTorus && shape.m_historyNodePrefix.m_handle != 0)
            || !historyNodeColorIsDxfRepresentable(
                   shape.m_historyNodePrefix)
            || shape.m_major != static_cast<std::uint32_t>(
                   shape.m_historyNodePrefix.m_major)
            || shape.m_minor != static_cast<std::uint32_t>(
                   shape.m_historyNodePrefix.m_minor)
            || shape.m_shapeParams.size() != (isBox ? 3u : 2u)
            || std::any_of(shape.m_shapeParams.begin(), shape.m_shapeParams.end(),
                           [](double value) {
                               return !std::isfinite(value) || value <= 0.0;
                           })
            || std::any_of(shape.m_historyNodePrefix.m_transform.begin(),
                           shape.m_historyNodePrefix.m_transform.end(),
                           [](double value) {
                               return !std::isfinite(value);
                           })) {
            return reject("primitive class body or prefix is incomplete",
                          shape.handle);
        }
        std::size_t materialMatches = 0;
        for (const DRW_Material& material : data.materials) {
            if (isBox && material.handle == shape.m_historyNodePrefix.m_handle)
                ++materialMatches;
        }
        if ((isBox && materialMatches != 1u)
            || (isTorus && materialMatches != 0u))
            return reject("primitive material link is missing or ambiguous",
                          shape.handle);

        if (!usedHistoryHandles.insert(history.handle).second
            || !usedGraphHandles.insert(graph.handle).second
            || !usedShapeHandles.insert(shape.handle).second) {
            return reject("history closure is shared or ambiguous",
                          modeler->handle);
        }
        DRW_RawDxfObject historyOutput;
        DRW_RawDxfObject shapeOutput;
        buildHistoryObject(history, historyOutput);
        buildPrimitiveObject(shape, shapeOutput);
        typedObjects.push_back(std::move(historyOutput));
        typedObjects.push_back(std::move(shapeOutput));
        typedGraphs.push_back(graph);
        if (isBox && std::find(typedMaterials.begin(), typedMaterials.end(),
                               shape.m_historyNodePrefix.m_handle)
                == typedMaterials.end()) {
            typedMaterials.push_back(shape.m_historyNodePrefix.m_handle);
        }
    }

    if (usedHistoryHandles.size() * 2u != data.acshHistoryObjects.size()
        || usedGraphHandles.size() != data.evaluationGraphs.size()
        || usedHistoryHandles.empty()) {
        return reject("unmatched ACSH objects or EvaluationGraphs remain");
    }
    objects.swap(typedObjects);
    graphs.swap(typedGraphs);
    materialHandles.insert(materialHandles.end(), typedMaterials.begin(),
                           typedMaterials.end());
    return true;
}

namespace {
// Selected same-profile raw BOX history transport. This is a field/role
// contract, not a generic ACSH decoder or an ACIS semantic qualification.
bool hasAcdsDxfHistorySources(const dx_data& data) {
    return data.acdsHistoryDxfImport.historyCallbacks != 0u
        || std::any_of(data.rawAcdsHistoryObjects.begin(), data.rawAcdsHistoryObjects.end(),
            [](const auto& row) { return row.name.rfind("ACSH_", 0u) == 0u; });
}
bool acdsDxfHistoryClosure(const dx_data& data, DRW::Version version, bool sectionsAdopted = false) {
    const auto& receipt = data.acdsHistoryDxfImport;
    if (receipt.historyCallbacks == 0u) return false;
    if (data.sourceFormat != dx_source_format::DXF || data.sourceVersion != version
        || (version != DRW::AC1027 && version != DRW::AC1032)
        || receipt.generation == 0u || receipt.generation != data.importGeneration
        || receipt.version != version || !receipt.successful || receipt.failed
        || receipt.callbacks != data.rawAcdsHistoryObjects.size()
        || receipt.callbacks > kMaxAcdsDxfHistoryRecords
        || data.evaluationGraphs.size() > kMaxAcdsDxfHistoryRecords
        || data.acshHistoryObjects.size() > kMaxAcdsDxfHistoryRecords
        || data.materials.size() > kMaxAcdsDxfHistoryRecords
        || data.dxfClasses.size() > kMaxAcdsDxfHistoryRecords
        || !data.dataStorageSections.empty() || data.acshHistoryCaptureFailed || data.evaluationGraphCaptureFailed
        || (sectionsAdopted ? !data.rawDxfSections.empty()
            : data.rawDxfSections.empty() || !data.hasUnchangedAcdsRawDxfSections())) return false;
    using Raw = DRW_RawDxfObject;
    std::unordered_map<std::uint32_t, const Raw*> rows;
    std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> graphs;
    std::unordered_map<std::uint32_t, const DRW_ModelerGeometry*> modelers;
    std::unordered_map<std::uint32_t, unsigned> materials;
    std::map<std::string, int> classes;
    std::size_t groups = 0u, histories = 0u;
    for (const auto& raw : data.rawAcdsHistoryObjects) {
        if (raw.groups.size() > kMaxAcdsDxfHistoryGroups - groups
            || raw.handle == 0u || raw.handle == DRW::NoHandle
            || raw.m_version != version || !rows.emplace(raw.handle, &raw).second) return false;
        groups += raw.groups.size();
        if (raw.name != "ACSH_HISTORY_CLASS" && raw.name != "ACSH_BOX_CLASS"
            && raw.name != "ACSH_TORUS_CLASS"
            && raw.name != "ACAD_EVALUATION_GRAPH") return false;
        histories += raw.name != "ACAD_EVALUATION_GRAPH";
        ++classes[raw.name];
    }
    if (groups != receipt.groups || histories != receipt.historyCallbacks) return false;
    // DXF's typed ACSH callback publishes an identity shell, not the native
    // field body. Pair it exactly; the retained raw groups own the body proof.
    std::unordered_set<std::uint32_t> typedHistory;
    for (const auto& typed : data.acshHistoryObjects) {
        const auto raw = rows.find(typed.handle);
        if (raw == rows.end() || raw->second->name != typed.m_recordName
            || raw->second->name == "ACAD_EVALUATION_GRAPH"
            || raw->second->parentHandle != typed.parentHandle
            || !typedHistory.insert(typed.handle).second
            || !typed.appData.empty() || !typed.extData.empty()
            || !typed.reactorHandles.empty() || typed.xDictHandle != 0u
            || typed.m_major != 0u || typed.m_minor != 0u || typed.m_ownerHandle != 0u
            || typed.m_historyNodeId != 0u || typed.m_showHistory || typed.m_recordHistory
            || !typed.m_shapeParams.empty() || !typed.m_prefixStatuses.empty()
            || typed.m_evalExprPrefix.m_complete || typed.m_historyNodePrefix.m_complete
            || typed.m_extrusionDxfProjection.m_transformAndOptionFieldsComplete) return false;
    }
    if (typedHistory.size() != histories) return false;
    for (const auto& expected : classes) {
        DRW_Class known;
        if (!dxfRW::dxfClassForRecordName(expected.first.c_str(), known)) return false;
        unsigned count = 0u;
        for (const auto& cls : data.dxfClasses) if (cls.recName == expected.first) {
            if (++count != 1u || cls.className != known.className
                || cls.instanceCount != expected.second || cls.wasaProxyFlag != 0) return false;
        }
        if (count != 1u) return false;
    }
    for (const auto& graph : data.evaluationGraphs)
        if (!graphs.emplace(graph.handle, &graph).second) return false;
    for (const auto& material : data.materials) ++materials[material.handle];
    std::size_t examinedEntities = 0u;
    const auto inspect = [&](const dx_ifaceBlock* block) {
        if (!block) return true;
        for (const auto* entity : block->ent) {
            if (++examinedEntities > kMaxAcdsDxfHistoryGroups) return false;
            if (!entity || (entity->eType != DRW::E3DSOLID && entity->eType != DRW::REGION)) continue;
            if (entity->handle == 0u || entity->handle == DRW::NoHandle
                || !modelers.emplace(entity->handle, static_cast<const DRW_ModelerGeometry*>(entity)).second
                || rows.count(entity->handle) != 0u) return false;
        }
        return true;
    };
    if (!inspect(data.mBlock)) return false;
    for (const auto* block : data.blocks) if (block != data.mBlock && !inspect(block)) return false;
    const auto text = [](const Raw& row, std::size_t at, int code, const char* value) {
        return at < row.groups.size() && row.groups[at].code() == code
            && row.groups[at].type() == DRW_Variant::STRING && row.groups[at].c_str()
            && std::strcmp(row.groups[at].c_str(), value) == 0;
    };
    const auto integer = [](const Raw& row, std::size_t at, int code, std::int32_t value) {
        return at < row.groups.size() && row.groups[at].code() == code
            && row.groups[at].type() == DRW_Variant::INTEGER && row.groups[at].i_val() == value;
    };
    const auto handle = [](const Raw& row, std::size_t at, int code,
                           std::uint32_t& value, bool allowZero = false) {
        if (at >= row.groups.size() || row.groups[at].code() != code
            || row.groups[at].type() != DRW_Variant::STRING || !row.groups[at].content.s) return false;
        const auto& token = *row.groups[at].content.s;
        if (token.empty() || token.size() > 8u) return false;
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value, 16);
        return parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size()
            && (allowZero || value != 0u) && value != DRW::NoHandle;
    };
    const auto identity = [&](const Raw& row) {
        std::uint32_t self = 0u, owner = 0u;
        return handle(row, 0u, 5, self) && self == row.handle
            && handle(row, 1u, 330, owner) && owner == row.parentHandle;
    };
    std::unordered_set<std::uint32_t> used;
    for (const auto& item : modelers) {
        const auto& modeler = *item.second;
        if (modeler.m_historyHandle == 0u) continue;
        if (modeler.eType != DRW::E3DSOLID) return false;
        const auto history = rows.find(modeler.m_historyHandle);
        if (history == rows.end()) return false;
        const auto& h = *history->second;
        std::uint32_t graphHandle = 0u;
        if (h.name != "ACSH_HISTORY_CLASS" || h.groups.size() != 9u || !identity(h)
            || h.parentHandle != modeler.handle || !text(h, 2u, 100, "AcDbShHistory")
            || !handle(h, 5u, 360, graphHandle)) return false;
        for (auto at : {3u, 4u, 6u, 7u, 8u}) {
            const int code = at == 3u ? 90 : at == 4u ? 91 : at == 6u ? 92 : at == 7u ? 280 : 281;
            if (h.groups[at].code() != code || h.groups[at].type() != DRW_Variant::INTEGER
                || h.groups[at].i_val() < 0 || (at >= 7u && h.groups[at].i_val() > 1)) return false;
        }
        const auto graphRaw = rows.find(graphHandle);
        const auto graphTyped = graphs.find(graphHandle);
        if (graphRaw == rows.end() || graphTyped == graphs.end()) return false;
        const auto& g = *graphRaw->second;
        const auto& typed = *graphTyped->second;
        if (g.name != "ACAD_EVALUATION_GRAPH" || g.groups.size() != 13u || !identity(g)
            || g.parentHandle != h.handle || typed.parentHandle != h.handle
            || typed.m_nodes.size() != 1u || !typed.m_edges.empty()
            || !typed.appData.empty() || !typed.extData.empty() || !typed.reactorHandles.empty() || typed.xDictHandle != 0u
            || !text(g, 2u, 100, "AcDbEvalGraph")
            || !integer(g, 3u, 96, typed.m_value96) || !integer(g, 4u, 97, typed.m_value97)) return false;
        const auto& node = typed.m_nodes.front();
        std::uint32_t expression = 0u;
        if (!integer(g, 5u, 91, node.m_index) || !integer(g, 6u, 93, node.m_flags)
            || !integer(g, 7u, 95, node.m_nextNodeIndex) || !handle(g, 8u, 360, expression)
            || expression != node.m_expressionHandle
            || !integer(g, 9u, 92, node.m_data1) || !integer(g, 10u, 92, node.m_data2)
            || !integer(g, 11u, 92, node.m_data3) || !integer(g, 12u, 92, node.m_data4)) return false;
        const auto box = rows.find(expression);
        if (box == rows.end()) return false;
        const auto& b = *box->second;
        const bool isBox = b.name == "ACSH_BOX_CLASS";
        const bool isTorus = b.name == "ACSH_TORUS_CLASS";
        const std::size_t shapeValueCount = isBox ? 3u : isTorus ? 2u : 0u;
        std::uint32_t material = 0u;
        if ((!isBox && !isTorus)
            || b.groups.size() != 32u + shapeValueCount || !identity(b)
            || b.parentHandle != g.handle || !text(b, 2u, 100, "AcDbEvalExpr")
            || !text(b, 6u, 100, "AcDbShHistoryNode") || !text(b, 28u, 100, "AcDbShPrimitive")
            || !text(b, 29u, 100, isBox ? "AcDbShBox" : "AcDbShTorus")
            || !handle(b, 27u, 347, material, isTorus)
            || (isBox && (materials[material] != 1u
                || rows.count(material) != 0u || modelers.count(material) != 0u))
            || (isTorus && material != 0u)) return false;
        for (auto at : {3u,4u,5u,7u,8u,25u,26u,30u,31u}) {
            const int code = at == 3u || at == 7u || at == 30u ? 90 : at == 4u ? 98
                : at == 5u ? 99 : at == 8u || at == 31u ? 91 : at == 25u ? 62 : 92;
            if (b.groups[at].code() != code || b.groups[at].type() != DRW_Variant::INTEGER) return false;
        }
        for (std::size_t at = 9u; at != 25u; ++at)
            if (b.groups[at].code() != 40 + static_cast<int>(at - 9u)
                || b.groups[at].type() != DRW_Variant::DOUBLE || !std::isfinite(b.groups[at].d_val())) return false;
        for (std::size_t at = 32u; at != 32u + shapeValueCount; ++at)
            if (b.groups[at].code() != 40 + static_cast<int>(at - 32u)
                || b.groups[at].type() != DRW_Variant::DOUBLE || !std::isfinite(b.groups[at].d_val())
                || b.groups[at].d_val() <= 0.0) return false;
        if (!used.insert(h.handle).second || !used.insert(g.handle).second || !used.insert(b.handle).second) return false;
    }
    return used.size() == rows.size() && graphs.size() * 3u == rows.size();
}
}

bool dx_iface::prepareAcdsDxfHistory(DRW::Version version) {
    if (cData->rawAcdsHistoryObjects.size() > kMaxAcdsDxfHistoryRecords) return false;
    if (!hasAcdsDxfHistorySources(*cData)) return true;
    try {
        if (!acdsDxfHistoryClosure(*cData, version)) return false;
        m_acdsDxfHistoryObjects = cData->rawAcdsHistoryObjects;
        m_acdsDxfHistoryClasses = cData->dxfClasses;
        m_acdsDxfHistoryReceipt = cData->acdsHistoryDxfImport;
        m_acdsDxfHistoryGeneration = cData->importGeneration;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedAcdsDxfHistorySources() const noexcept {
    if (m_acdsDxfHistoryObjects.empty()) return cData == nullptr
        || (cData->rawAcdsHistoryObjects.size() <= kMaxAcdsDxfHistoryRecords && !hasAcdsDxfHistorySources(*cData));
    try {
        if (!cData || cData->importGeneration != m_acdsDxfHistoryGeneration
            || cData->rawAcdsHistoryObjects.size() != m_acdsDxfHistoryObjects.size()
            || cData->dxfClasses.size() != m_acdsDxfHistoryClasses.size()
            // The codec exclusively owns the already-validated raw sections
            // during write(); the caller's moved-from container must stay empty.
            || !acdsDxfHistoryClosure(*cData, m_acdsDxfHistoryObjects.front().m_version, true)) return false;
        const auto& r = cData->acdsHistoryDxfImport; const auto& s = m_acdsDxfHistoryReceipt;
        if (r.generation != s.generation || r.version != s.version || r.callbacks != s.callbacks
            || r.historyCallbacks != s.historyCallbacks || r.groups != s.groups || r.bytes != s.bytes
            || r.failed != s.failed || r.successful != s.successful) return false;
        for (std::size_t n = 0u; n != m_acdsDxfHistoryClasses.size(); ++n) {
            const auto& a = cData->dxfClasses[n]; const auto& b = m_acdsDxfHistoryClasses[n];
            if (a.recName != b.recName || a.className != b.className || a.appName != b.appName
                || a.proxyFlag != b.proxyFlag || a.instanceCount != b.instanceCount
                || a.wasaProxyFlag != b.wasaProxyFlag || a.entityFlag != b.entityFlag) return false;
        }
        for (std::size_t n = 0u; n != m_acdsDxfHistoryObjects.size(); ++n) {
            const auto& a = cData->rawAcdsHistoryObjects[n]; const auto& b = m_acdsDxfHistoryObjects[n];
            if (a.name != b.name || a.handle != b.handle || a.parentHandle != b.parentHandle
                || a.m_version != b.m_version || a.hasRawValues != b.hasRawValues || a.rawValues != b.rawValues
                || a.groups.size() != b.groups.size()) return false;
            for (std::size_t k = 0u; k != a.groups.size(); ++k)
                if (!retainedVariantEqual(a.groups[k], b.groups[k])) return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectAcdsDxfHistory(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_acdsDxfHistoryObjects.empty()) return true;
    if (m_acdsDxfHistoryInspected || !hasUnchangedAcdsDxfHistorySources()) return false;
    m_acdsDxfHistoryInspected = true;
    try {
        std::map<std::uint32_t, const DRW_RawDxfObject*> expected;
        for (const auto& row : m_acdsDxfHistoryObjects) expected.emplace(dxfW->remapHandle(row.handle), &row);
        std::unordered_set<std::uint32_t> seen;
        const bool inspected = dx_standard_output::inspectSelected(view, [&](std::string_view, std::uint32_t handle) {
            return expected.count(handle) != 0u;
        }, [&](const auto& shape, std::string_view body) {
            const auto& row = *expected.at(shape.handle);
            if (!seen.insert(shape.handle).second) return false;
            return dx_standard_output::rawScalarTransportEqual(row.groups, body, view,
                [this](std::uint32_t source, std::uint32_t& actual) {
                    actual = dxfW->remapHandle(source);
                    return actual != 0u && actual != DRW::NoHandle;
                });
        });
        return inspected && seen.size() == expected.size();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDynamicBlockOutputProfile() const noexcept {
    return cData != nullptr
        && hasClosedDynamicBlockOutputProfile(*cData);
}

bool dx_iface::hasUnchangedExtensionDictionaryOwnerSources() const noexcept {
    if (m_extensionDictionaryOwnerSourceOwner == nullptr)
        return m_extensionDictionaryOwnerSources.empty();
    const dx_data* data = m_extensionDictionaryOwnerSourceOwner;
    if ((cData != nullptr && cData != data)
        || data->importGeneration
            != m_extensionDictionaryOwnerSourceGeneration)
        return false;
    try {
        const bool hasLayerControlOwnerSource = std::any_of(
            m_extensionDictionaryOwnerSources.begin(),
            m_extensionDictionaryOwnerSources.end(),
            [](const ExtensionDictionaryOwnerSource& source) {
                return source.kind
                    == ExtensionDictionaryOwnerSource::Kind::LayerTableControl;
            });
        if (hasLayerControlOwnerSource
            && data->sourceFormat == dx_source_format::DWG
            && data->sourceVersion == DRW::AC1024
            && !hasCurrentDwgLayerControlSourceProof(*data))
            return false;
        std::vector<ExtensionDictionaryOwnerSource> current;
        current.reserve(m_extensionDictionaryOwnerSources.size());
        const auto append = [&current, this](
                ExtensionDictionaryOwnerSource::Kind kind,
                const auto& owner) {
            if (owner.xDictHandle == 0u)
                return true;
            if (owner.handle == 0u || owner.handle == DRW::NoHandle
                || owner.xDictHandle == DRW::NoHandle
                || current.size() >= m_extensionDictionaryOwnerSources.size())
                return false;
            current.push_back({kind, owner.handle,
                static_cast<std::uint32_t>(owner.parentHandle),
                owner.xDictHandle});
            return true;
        };
        std::uint32_t layerControlHandle = 0u;
        std::uint32_t layerControlDictionary = 0u;
        if (!data->getLayerTableControlExtensionDictionary(
                layerControlHandle, layerControlDictionary))
            return false;
        if (layerControlDictionary != 0u) {
            struct LayerControlOwner {
                std::uint32_t handle;
                std::uint32_t parentHandle;
                std::uint32_t xDictHandle;
            } owner{layerControlHandle, 0u, layerControlDictionary};
            if (!append(ExtensionDictionaryOwnerSource::Kind::LayerTableControl,
                        owner))
                return false;
        }
        for (const DRW_Layer& layer : data->layers) {
            if (!append(ExtensionDictionaryOwnerSource::Kind::Layer, layer))
                return false;
        }
        for (const DRW_Layout& layout : data->layouts) {
            if (!append(ExtensionDictionaryOwnerSource::Kind::Layout, layout))
                return false;
        }
        const auto appendEntities = [&append](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity != nullptr
                    && !append(ExtensionDictionaryOwnerSource::Kind::Entity,
                               *entity))
                    return false;
            }
            return true;
        };
        if (!appendEntities(data->mBlock))
            return false;
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block != data->mBlock && !appendEntities(block))
                return false;
        }
        if (current.size() != m_extensionDictionaryOwnerSources.size())
            return false;
        for (std::size_t index = 0; index < current.size(); ++index) {
            const auto& expected = m_extensionDictionaryOwnerSources[index];
            const auto& actual = current[index];
            if (actual.kind != expected.kind
                || actual.handle != expected.handle
                || actual.parentHandle != expected.parentHandle
                || actual.dictionaryHandle != expected.dictionaryHandle)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}
