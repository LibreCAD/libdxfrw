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
namespace {
bool insertRawModelDocViewStyleGroup(DRW_RawDxfObject& raw,
                                     const DRW_Variant& value,
                                     const UTF8STRING& rawLexeme) {
    if ((value.code() != 70 && value.code() != 3 && value.code() != 290
            && value.code() != 300 && value.code() != 90)
        || raw.groups.size() >= DRW::kMaxDxfApplicationGroupPairs
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;
    const auto fieldOrder = [](int code) {
        switch (code) {
        case 70: return 0;
        case 3: return 1;
        case 290: return 2;
        case 300: return 3;
        case 90: return 4;
        default: return -1;
        }
    };
    std::size_t classBegin = raw.groups.size();
    std::size_t classEnd = raw.groups.size();
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 100 || group.type() != DRW_Variant::STRING
            || group.c_str() == nullptr)
            continue;
        if (classBegin != raw.groups.size()) {
            classEnd = index;
            break;
        }
        if (std::string_view(group.c_str()) == "AcDbModelDocViewStyle")
            classBegin = index + 1u;
    }
    if (classBegin == raw.groups.size())
        return false;

    const int requestedOrder = fieldOrder(value.code());
    std::size_t insertAt = classEnd;
    bool duplicateField = false;
    for (std::size_t index = classBegin; index < classEnd; ++index) {
        const int currentOrder = fieldOrder(raw.groups[index].code());
        if (currentOrder < 0)
            continue;
        if (currentOrder == requestedOrder) {
            duplicateField = true;
            break;
        }
        if (currentOrder > requestedOrder) {
            insertAt = index;
            break;
        }
    }
    if (duplicateField)
        return false;

    const bool hasAsciiLexemes = raw.hasRawValues
        && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
            [](const UTF8STRING& text) { return !text.empty(); });
    const auto position = raw.groups.begin()
        + static_cast<std::ptrdiff_t>(insertAt);
    raw.groups.insert(position, value);
    if (raw.hasRawValues) {
        const auto rawPosition = raw.rawValues.begin()
            + static_cast<std::ptrdiff_t>(insertAt);
        raw.rawValues.insert(rawPosition,
            hasAsciiLexemes ? rawLexeme : UTF8STRING());
        if (raw.rawValues.size() != raw.groups.size())
            return false;
    }
    return raw.groups.size() <= DRW::kMaxDxfApplicationGroupPairs;
}

bool insertRawViewStyleHeaderGroup(DRW_RawDxfObject& raw,
                                   const char* subclassName,
                                   const DRW_Variant& value,
                                   const UTF8STRING& rawLexeme) {
    if ((value.code() != 70 && value.code() != 90)
        || subclassName == nullptr
        || raw.groups.size() >= DRW::kMaxDxfApplicationGroupPairs
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;

    std::size_t classBegin = raw.groups.size();
    std::size_t classEnd = raw.groups.size();
    bool foundSubclass = false;
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 100 || group.type() != DRW_Variant::STRING
            || group.c_str() == nullptr)
            continue;
        if (foundSubclass) {
            classEnd = index;
            break;
        }
        if (std::string_view(group.c_str()) == subclassName) {
            classBegin = index + 1u;
            foundSubclass = true;
        }
    }
    if (!foundSubclass)
        return false;

    std::size_t headerEnd = classEnd;
    for (std::size_t index = classBegin; index < classEnd; ++index) {
        if (raw.groups[index].code() != 71)
            continue;
        if (raw.groups[index].type() != DRW_Variant::INTEGER)
            return false;
        headerEnd = index;
        break;
    }

    const int requestedOrder = value.code() == 70 ? 0 : 1;
    std::size_t insertAt = headerEnd;
    for (std::size_t index = classBegin; index < headerEnd; ++index) {
        const int code = raw.groups[index].code();
        if (code == 70 || code == 90) {
            const int currentOrder = code == 70 ? 0 : 1;
            if (currentOrder == requestedOrder)
                return false;
            if (currentOrder > requestedOrder) {
                insertAt = index;
                break;
            }
            continue;
        }
        // The known class header is code 70 followed by code 90. Do not
        // guess where a missing field belongs around an unfamiliar prefix.
        return false;
    }

    const bool hasAsciiLexemes = raw.hasRawValues
        && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
            [](const UTF8STRING& text) { return !text.empty(); });
    const auto position = raw.groups.begin()
        + static_cast<std::ptrdiff_t>(insertAt);
    raw.groups.insert(position, value);
    if (raw.hasRawValues) {
        const auto rawPosition = raw.rawValues.begin()
            + static_cast<std::ptrdiff_t>(insertAt);
        raw.rawValues.insert(rawPosition,
            hasAsciiLexemes ? rawLexeme : UTF8STRING());
        if (raw.rawValues.size() != raw.groups.size())
            return false;
    }
    return raw.groups.size() <= DRW::kMaxDxfApplicationGroupPairs;
}

bool insertRawDxfTextGroup(DRW_RawDxfObject& raw,
                           const std::string& subclassName,
                           int styleGroup, const UTF8STRING& value) {
    return !value.empty()
        && insertRawDxfGroup(raw, subclassName, styleGroup,
                             DRW_Variant(300, value), value);
}

bool overlayDetailViewStyleGroups(DRW_RawDxfObject& raw,
                                  const DRW_DetailViewStyle& style) {
    if (raw.handle != style.handle || raw.parentHandle != style.parentHandle
        || raw.groups.size() > DRW::kMaxDxfApplicationGroupPairs
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;
    const std::array<int, 6> detailColors{{
        style.m_identifierColor, style.m_arrowSymbolColor,
        style.m_boundaryLineColor, style.m_viewLabelTextColor,
        style.m_connectionLineColor, style.m_borderLineColor}};
    for (std::size_t index = 0; index < detailColors.size(); ++index) {
        if (!viewStyleCmcProjectsToDxfAci(style.m_colorCmc[index],
                                          detailColors[index]))
            return false;
    }

    const auto rawIndex = [&raw](const DRW_Variant& group) {
        return static_cast<std::size_t>(&group - raw.groups.data());
    };
    const auto decimalText = [](std::int64_t value) {
        std::array<char, 32> text{};
        const auto result = std::to_chars(text.data(), text.data() + text.size(),
                                          value);
        return result.ec == std::errc{}
            ? UTF8STRING(text.data(), static_cast<std::size_t>(result.ptr - text.data()))
            : UTF8STRING();
    };
    const auto signedDxfLong = [](std::uint32_t value) {
        const std::int64_t signedValue =
            value <= static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max())
                ? static_cast<std::int64_t>(value)
                : static_cast<std::int64_t>(value) - 0x100000000LL;
        return static_cast<std::int32_t>(signedValue);
    };
    const auto handleText = [](std::uint32_t value) {
        std::array<char, 9> text{};
        const auto result = std::to_chars(text.data(), text.data() + text.size(),
                                          value, 16);
        return result.ec == std::errc{}
            ? UTF8STRING(text.data(), static_cast<std::size_t>(result.ptr - text.data()))
            : UTF8STRING();
    };
    const auto updateRawLexeme = [&raw, &rawIndex](
            const DRW_Variant& group, const UTF8STRING& value) {
        if (raw.hasRawValues)
            raw.rawValues[rawIndex(group)] = value;
    };
    const auto setRawDxfInteger = [&updateRawLexeme, &decimalText](
            DRW_Variant& group, std::int64_t value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const bool changed = group.i_val() != value;
        if (!assignRawDxfInteger(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, decimalText(value));
        return true;
    };
    const auto setRawDxfUnsigned = [&updateRawLexeme, &decimalText](
            DRW_Variant& group, std::uint32_t value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const std::int64_t signedValue =
            value <= static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max())
                ? static_cast<std::int64_t>(value)
                : static_cast<std::int64_t>(value) - 0x100000000LL;
        const bool changed = group.i_val() != signedValue;
        if (!assignRawDxfUnsigned(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, decimalText(signedValue));
        return true;
    };
    const auto setRawDxfDouble = [&raw, &rawIndex](
            DRW_Variant& group, double value) {
        if (group.type() != DRW_Variant::DOUBLE || !std::isfinite(value))
            return false;
        const bool changed = group.d_val() != value;
        if (!assignRawDxfDouble(group, value))
            return false;
        if (changed && raw.hasRawValues) {
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            raw.rawValues[rawIndex(group)] = UTF8STRING(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        }
        return true;
    };
    const auto setRawDxfString = [&updateRawLexeme](
            DRW_Variant& group, const UTF8STRING& value) {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const bool changed = value != group.c_str();
        if (!assignRawDxfString(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, value);
        return true;
    };
    const auto setRawDxfHandle = [&updateRawLexeme](
            DRW_Variant& group, std::uint32_t value) {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const char* begin = group.c_str();
        const char* end = begin + std::char_traits<char>::length(begin);
        std::uint32_t previous = 0;
        const auto parsed = std::from_chars(begin, end, previous, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            return false;
        std::array<char, 9> text{};
        const auto encoded = std::to_chars(text.data(), text.data() + text.size(),
                                           value, 16);
        if (encoded.ec != std::errc{})
            return false;
        const UTF8STRING replacement(
            text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        const bool changed = previous != value;
        if (!assignRawDxfHandle(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, replacement);
        return true;
    };

    enum DetailField : std::size_t {
        DocVersion, DocDescription, DocModified, DocDisplayName, DocFlags,
        ClassVersion, Flags, IdentifierStyle, ArrowSymbol, BoundaryLineType,
        ViewLabelTextStyle, ConnectionLineType, BorderLineType,
        IdentifierColor, ArrowColor, BoundaryLineColor, ViewLabelTextColor,
        ConnectionLineColor, BorderLineColor, IdentifierHeight, ArrowSize,
        IdentifierOffset, ViewLabelTextHeight, ViewLabelOffset,
        BoundaryLineWeight, ViewLabelAttachment, ViewLabelAlignment,
        ConnectionLineWeight, BorderLineWeight, IdentifierPlacement,
        ModelEdge, IdentifierExclude, ViewLabelPattern, DetailFieldCount
    };
    std::array<bool, DetailFieldCount> seen{};
    const auto mark = [&seen](DetailField field) {
        seen[static_cast<std::size_t>(field)] = true;
    };

    std::string subclass;
    bool sawDetailSubclass = false;
    int currentGroup = -1;
    std::size_t handleCount = 0;
    std::size_t colorCount = 0;
    std::size_t doubleCount = 0;
    std::size_t longCount = 0;
    for (DRW_Variant& group : raw.groups) {
        const int code = group.code();
        if (code == 100) {
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
                return false;
            subclass = group.c_str();
            sawDetailSubclass = sawDetailSubclass
                || subclass == "AcDbDetailViewStyle";
            currentGroup = -1;
            handleCount = colorCount = doubleCount = longCount = 0;
            continue;
        }
        if (subclass == "AcDbModelDocViewStyle") {
            switch (code) {
            case 70:
                mark(DocVersion);
                if (!setRawDxfInteger(group,
                        style.m_modelDoc.m_modelDocClassVersion)) return false;
                break;
            case 3:
                mark(DocDescription);
                if (!setRawDxfString(group, style.m_modelDoc.m_description)) return false;
                break;
            case 290:
                mark(DocModified);
                if (!setRawDxfInteger(group,
                        style.m_modelDoc.m_modifiedForRecompute ? 1 : 0)) return false;
                break;
            case 300:
                mark(DocDisplayName);
                if (!setRawDxfString(group, style.m_modelDoc.m_displayName)) return false;
                break;
            case 90:
                mark(DocFlags);
                if (!setRawDxfUnsigned(group,
                        style.m_modelDoc.m_viewStyleFlags)) return false;
                break;
            default:
                break;
            }
            continue;
        }
        if (subclass != "AcDbDetailViewStyle")
            continue;
        if (code == 71) {
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            currentGroup = group.i_val();
            handleCount = colorCount = doubleCount = longCount = 0;
            continue;
        }
        switch (code) {
        case 70:
            mark(ClassVersion);
            if (!setRawDxfInteger(group, style.m_classVersion)) return false;
            break;
        case 340:
            if (currentGroup == 1) {
                const bool first = handleCount++ == 0;
                mark(first ? IdentifierStyle : ArrowSymbol);
                const std::uint32_t value = first
                    ? style.m_identifierStyleHandle : style.m_arrowSymbolHandle;
                if (!setRawDxfHandle(group, value)) return false;
            } else if (currentGroup == 2) {
                mark(BoundaryLineType);
                if (!setRawDxfHandle(group, style.m_boundaryLineTypeHandle)) return false;
            } else if (currentGroup == 3) {
                mark(ViewLabelTextStyle);
                if (!setRawDxfHandle(group, style.m_viewLabelTextStyleHandle)) return false;
            } else if (currentGroup == 4) {
                const bool first = handleCount++ == 0;
                mark(first ? ConnectionLineType : BorderLineType);
                const std::uint32_t value = first
                    ? style.m_connectionLineTypeHandle : style.m_borderLineTypeHandle;
                if (!setRawDxfHandle(group, value)) return false;
            }
            break;
        case 62:
            if (currentGroup == 1) {
                const bool first = colorCount++ == 0;
                mark(first ? IdentifierColor : ArrowColor);
                const std::size_t colorIndex = first ? 0u : 1u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_identifierColor : style.m_arrowSymbolColor);
                if (!setRawDxfInteger(group, value)) return false;
            } else if (currentGroup == 2) {
                mark(BoundaryLineColor);
                if (!setRawDxfInteger(group, viewStyleDxfAciValue(
                        style.m_colorCmc[2], style.m_boundaryLineColor))) return false;
            } else if (currentGroup == 3) {
                mark(ViewLabelTextColor);
                if (!setRawDxfInteger(group, viewStyleDxfAciValue(
                        style.m_colorCmc[3], style.m_viewLabelTextColor))) return false;
            } else if (currentGroup == 4) {
                const bool first = colorCount++ == 0;
                mark(first ? ConnectionLineColor : BorderLineColor);
                const std::size_t colorIndex = first ? 4u : 5u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_connectionLineColor : style.m_borderLineColor);
                if (!setRawDxfInteger(group, value)) return false;
            }
            break;
        case 40:
            if (currentGroup == 1) {
                const std::size_t occurrence = doubleCount++;
                mark(occurrence == 0 ? IdentifierHeight
                    : occurrence == 1 ? ArrowSize : IdentifierOffset);
                const double value = occurrence == 0
                    ? style.m_identifierHeight
                    : occurrence == 1 ? style.m_arrowSymbolSize
                                      : style.m_identifierOffset;
                if (!setRawDxfDouble(group, value)) return false;
            } else if (currentGroup == 3) {
                const bool first = doubleCount++ == 0;
                mark(first ? ViewLabelTextHeight : ViewLabelOffset);
                const double value = first
                    ? style.m_viewLabelTextHeight : style.m_viewLabelOffset;
                if (!setRawDxfDouble(group, value)) return false;
            }
            break;
        case 90:
            if (currentGroup == 0 || currentGroup == -1) {
                mark(Flags);
                if (!setRawDxfUnsigned(group, style.m_flags)) return false;
            } else if (currentGroup == 2) {
                mark(BoundaryLineWeight);
                if (!setRawDxfInteger(group, style.m_boundaryLineWeight)) return false;
            } else if (currentGroup == 3) {
                const bool first = longCount++ == 0;
                mark(first ? ViewLabelAttachment : ViewLabelAlignment);
                const std::uint32_t value = first
                    ? style.m_viewLabelAttachment : style.m_viewLabelAlignment;
                if (!setRawDxfUnsigned(group, value)) return false;
            } else if (currentGroup == 4) {
                const bool first = longCount++ == 0;
                mark(first ? ConnectionLineWeight : BorderLineWeight);
                const std::int32_t value = first
                    ? style.m_connectionLineWeight : style.m_borderLineWeight;
                if (!setRawDxfInteger(group, value)) return false;
            }
            break;
        case 280:
            if (currentGroup == 1) {
                mark(IdentifierPlacement);
                if (!setRawDxfInteger(group, style.m_identifierPlacement)) return false;
            } else if (currentGroup == 4) {
                mark(ModelEdge);
                if (!setRawDxfInteger(group, style.m_modelEdge)) return false;
            }
            break;
        case 300:
            if (currentGroup == 1) {
                mark(IdentifierExclude);
                if (!setRawDxfString(group, style.m_identifierExcludeCharacters)) return false;
            } else if (currentGroup == 3) {
                mark(ViewLabelPattern);
                if (!setRawDxfString(group, style.m_viewLabelPattern)) return false;
            }
            break;
        default:
            break;
        }
    }
    if (!sawDetailSubclass)
        return false;
    const DRW_DetailViewStyle defaults;
    const auto missing = [&seen](DetailField field) {
        return !seen[static_cast<std::size_t>(field)];
    };
    const bool insertDocVersion = missing(DocVersion)
        && style.m_modelDoc.m_modelDocClassVersion
            != defaults.m_modelDoc.m_modelDocClassVersion;
    const bool insertDocDescription = missing(DocDescription)
        && style.m_modelDoc.m_description
            != defaults.m_modelDoc.m_description;
    const bool insertDocModified = missing(DocModified)
        && style.m_modelDoc.m_modifiedForRecompute
            != defaults.m_modelDoc.m_modifiedForRecompute;
    const bool insertDocDisplayName = missing(DocDisplayName)
        && style.m_modelDoc.m_displayName
            != defaults.m_modelDoc.m_displayName;
    const bool insertDocFlags = missing(DocFlags)
        && style.m_modelDoc.m_viewStyleFlags
            != defaults.m_modelDoc.m_viewStyleFlags;
    const bool insertClassVersion = missing(ClassVersion)
        && style.m_classVersion != defaults.m_classVersion;
    const bool insertFlags = missing(Flags)
        && style.m_flags != defaults.m_flags;
    const bool insertIdentifierExclude = missing(IdentifierExclude)
        && style.m_identifierExcludeCharacters
            != defaults.m_identifierExcludeCharacters;
    const bool insertViewLabelPattern = missing(ViewLabelPattern)
        && style.m_viewLabelPattern != defaults.m_viewLabelPattern;
    const bool insertViewLabelTextStyle = missing(ViewLabelTextStyle)
        && style.m_viewLabelTextStyleHandle
            != defaults.m_viewLabelTextStyleHandle;
    const bool insertIdentifierStyle = missing(IdentifierStyle)
        && style.m_identifierStyleHandle != defaults.m_identifierStyleHandle;
    const bool insertArrowSymbol = missing(ArrowSymbol)
        && style.m_arrowSymbolHandle != defaults.m_arrowSymbolHandle;
    const bool insertIdentifierColor = missing(IdentifierColor)
        && style.m_identifierColor != defaults.m_identifierColor;
    const bool insertArrowColor = missing(ArrowColor)
        && style.m_arrowSymbolColor != defaults.m_arrowSymbolColor;
    const bool insertIdentifierHeight = missing(IdentifierHeight)
        && style.m_identifierHeight != defaults.m_identifierHeight;
    const bool insertArrowSize = missing(ArrowSize)
        && style.m_arrowSymbolSize != defaults.m_arrowSymbolSize;
    const bool insertIdentifierOffset = missing(IdentifierOffset)
        && style.m_identifierOffset != defaults.m_identifierOffset;
    const bool insertViewLabelTextHeight = missing(ViewLabelTextHeight)
        && style.m_viewLabelTextHeight != defaults.m_viewLabelTextHeight;
    const bool insertViewLabelOffset = missing(ViewLabelOffset)
        && style.m_viewLabelOffset != defaults.m_viewLabelOffset;
    const bool insertViewLabelAttachment = missing(ViewLabelAttachment)
        && style.m_viewLabelAttachment != defaults.m_viewLabelAttachment;
    const bool insertViewLabelAlignment = missing(ViewLabelAlignment)
        && style.m_viewLabelAlignment != defaults.m_viewLabelAlignment;
    const bool insertConnectionLineType = missing(ConnectionLineType)
        && style.m_connectionLineTypeHandle
            != defaults.m_connectionLineTypeHandle;
    const bool insertBorderLineType = missing(BorderLineType)
        && style.m_borderLineTypeHandle != defaults.m_borderLineTypeHandle;
    const bool insertConnectionLineColor = missing(ConnectionLineColor)
        && style.m_connectionLineColor != defaults.m_connectionLineColor;
    const bool insertBorderLineColor = missing(BorderLineColor)
        && style.m_borderLineColor != defaults.m_borderLineColor;
    const bool insertConnectionLineWeight = missing(ConnectionLineWeight)
        && style.m_connectionLineWeight != defaults.m_connectionLineWeight;
    const bool insertBorderLineWeight = missing(BorderLineWeight)
        && style.m_borderLineWeight != defaults.m_borderLineWeight;
    const bool insertViewLabelTextColor = missing(ViewLabelTextColor)
        && style.m_viewLabelTextColor != defaults.m_viewLabelTextColor;
    const bool insertIdentifierPlacement = missing(IdentifierPlacement)
        && style.m_identifierPlacement != defaults.m_identifierPlacement;
    const bool insertModelEdge = missing(ModelEdge)
        && style.m_modelEdge != defaults.m_modelEdge;
    const bool insertBoundaryLineType = missing(BoundaryLineType)
        && style.m_boundaryLineTypeHandle
            != defaults.m_boundaryLineTypeHandle;
    const bool insertBoundaryLineColor = missing(BoundaryLineColor)
        && style.m_boundaryLineColor != defaults.m_boundaryLineColor;
    const bool insertBoundaryLineWeight = missing(BoundaryLineWeight)
        && style.m_boundaryLineWeight != defaults.m_boundaryLineWeight;
    if ((missing(DocVersion) && !insertDocVersion
            && style.m_modelDoc.m_modelDocClassVersion
                != defaults.m_modelDoc.m_modelDocClassVersion)
        || (missing(DocDescription) && !insertDocDescription
            && style.m_modelDoc.m_description != defaults.m_modelDoc.m_description)
        || (missing(DocModified) && !insertDocModified
            && style.m_modelDoc.m_modifiedForRecompute
                != defaults.m_modelDoc.m_modifiedForRecompute)
        || (missing(DocDisplayName) && !insertDocDisplayName
            && style.m_modelDoc.m_displayName != defaults.m_modelDoc.m_displayName)
        || (missing(DocFlags) && !insertDocFlags
            && style.m_modelDoc.m_viewStyleFlags
                != defaults.m_modelDoc.m_viewStyleFlags)
        || (missing(ClassVersion) && !insertClassVersion
            && style.m_classVersion != defaults.m_classVersion)
        || (missing(Flags) && !insertFlags
            && style.m_flags != defaults.m_flags)
        || (missing(IdentifierStyle) && !insertIdentifierStyle
            && style.m_identifierStyleHandle != defaults.m_identifierStyleHandle)
        || (missing(ArrowSymbol) && !insertArrowSymbol
            && style.m_arrowSymbolHandle != defaults.m_arrowSymbolHandle)
        || (missing(BoundaryLineType) && !insertBoundaryLineType
            && style.m_boundaryLineTypeHandle != defaults.m_boundaryLineTypeHandle)
        || (missing(ViewLabelTextStyle) && !insertViewLabelTextStyle
            && style.m_viewLabelTextStyleHandle != defaults.m_viewLabelTextStyleHandle)
        || (missing(ConnectionLineType) && !insertConnectionLineType
            && style.m_connectionLineTypeHandle != defaults.m_connectionLineTypeHandle)
        || (missing(BorderLineType) && !insertBorderLineType
            && style.m_borderLineTypeHandle != defaults.m_borderLineTypeHandle)
        || (missing(IdentifierColor) && !insertIdentifierColor
            && style.m_identifierColor != defaults.m_identifierColor)
        || (missing(ArrowColor) && !insertArrowColor
            && style.m_arrowSymbolColor != defaults.m_arrowSymbolColor)
        || (missing(BoundaryLineColor) && !insertBoundaryLineColor
            && style.m_boundaryLineColor != defaults.m_boundaryLineColor)
        || (missing(ViewLabelTextColor) && !insertViewLabelTextColor
            && style.m_viewLabelTextColor != defaults.m_viewLabelTextColor)
        || (missing(ConnectionLineColor) && !insertConnectionLineColor
            && style.m_connectionLineColor != defaults.m_connectionLineColor)
        || (missing(BorderLineColor) && !insertBorderLineColor
            && style.m_borderLineColor != defaults.m_borderLineColor)
        || (missing(IdentifierHeight) && !insertIdentifierHeight
            && style.m_identifierHeight != defaults.m_identifierHeight)
        || (missing(ArrowSize) && !insertArrowSize
            && style.m_arrowSymbolSize != defaults.m_arrowSymbolSize)
        || (missing(IdentifierOffset) && !insertIdentifierOffset
            && style.m_identifierOffset != defaults.m_identifierOffset)
        || (missing(ViewLabelTextHeight) && !insertViewLabelTextHeight
            && style.m_viewLabelTextHeight != defaults.m_viewLabelTextHeight)
        || (missing(ViewLabelOffset) && !insertViewLabelOffset
            && style.m_viewLabelOffset != defaults.m_viewLabelOffset)
        || (missing(BoundaryLineWeight) && !insertBoundaryLineWeight
            && style.m_boundaryLineWeight != defaults.m_boundaryLineWeight)
        || (missing(ViewLabelAttachment) && !insertViewLabelAttachment
            && style.m_viewLabelAttachment != defaults.m_viewLabelAttachment)
        || (missing(ViewLabelAlignment) && !insertViewLabelAlignment
            && style.m_viewLabelAlignment != defaults.m_viewLabelAlignment)
        || (missing(ConnectionLineWeight) && !insertConnectionLineWeight
            && style.m_connectionLineWeight != defaults.m_connectionLineWeight)
        || (missing(BorderLineWeight) && !insertBorderLineWeight
            && style.m_borderLineWeight != defaults.m_borderLineWeight)
        || (missing(IdentifierPlacement) && !insertIdentifierPlacement
            && style.m_identifierPlacement != defaults.m_identifierPlacement)
        || (missing(ModelEdge) && !insertModelEdge
            && style.m_modelEdge != defaults.m_modelEdge)
        || (missing(IdentifierExclude) && !insertIdentifierExclude
            && style.m_identifierExcludeCharacters
                != defaults.m_identifierExcludeCharacters)
        || (missing(ViewLabelPattern) && !insertViewLabelPattern
            && style.m_viewLabelPattern != defaults.m_viewLabelPattern)) {
        return false;
    }
    if ((insertDocVersion
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(70, static_cast<std::int32_t>(
                    style.m_modelDoc.m_modelDocClassVersion)),
                std::to_string(style.m_modelDoc.m_modelDocClassVersion)))
        || (insertDocDescription
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(3, style.m_modelDoc.m_description),
                style.m_modelDoc.m_description))
        || (insertDocModified
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(290,
                    static_cast<std::int32_t>(
                        style.m_modelDoc.m_modifiedForRecompute ? 1 : 0)),
                style.m_modelDoc.m_modifiedForRecompute ? "1" : "0"))
        || (insertDocDisplayName
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(300, style.m_modelDoc.m_displayName),
                style.m_modelDoc.m_displayName))
        || (insertDocFlags
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(90,
                    signedDxfLong(style.m_modelDoc.m_viewStyleFlags)),
                decimalText(signedDxfLong(
                    style.m_modelDoc.m_viewStyleFlags))))
        || (insertClassVersion
            && (style.m_classVersion
                    > static_cast<std::uint16_t>(
                        std::numeric_limits<std::int16_t>::max())
                || !insertRawViewStyleHeaderGroup(raw,
                    "AcDbDetailViewStyle",
                    DRW_Variant(70,
                        static_cast<std::int32_t>(style.m_classVersion)),
                    std::to_string(style.m_classVersion))))
        || (insertFlags
            && !insertRawViewStyleHeaderGroup(raw,
                "AcDbDetailViewStyle",
                DRW_Variant(90, signedDxfLong(style.m_flags)),
                decimalText(signedDxfLong(style.m_flags))))
        || (insertIdentifierExclude
            && !insertRawDxfTextGroup(raw, "AcDbDetailViewStyle", 1,
                                      style.m_identifierExcludeCharacters))
        || (insertViewLabelPattern
            && !insertRawDxfTextGroup(raw, "AcDbDetailViewStyle", 3,
                                      style.m_viewLabelPattern)))
        return false;
    const auto insertGroup1Handle = [&raw, &handleText](
            std::uint32_t handle) {
        if (handle == 0 || handle == DRW::NoHandle)
            return false;
        const UTF8STRING reference = handleText(handle);
        return !reference.empty()
            && insertRawDxfGroup(raw, "AcDbDetailViewStyle", 1,
                DRW_Variant(340, reference), reference);
    };
    if (insertIdentifierStyle
        && !insertGroup1Handle(style.m_identifierStyleHandle))
        return false;
    if (insertArrowSymbol) {
        if (missing(IdentifierStyle) && !insertIdentifierStyle
            && !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 1,
                DRW_Variant(340, UTF8STRING("0")), "0"))
            return false;
        if (!insertGroup1Handle(style.m_arrowSymbolHandle))
            return false;
    }
    const auto insertGroup1Color = [&raw, &style](
            std::size_t index, int scalar) {
        const int color = viewStyleDxfAciValue(style.m_colorCmc[index], scalar);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color > std::numeric_limits<std::int16_t>::max())
            return false;
        const UTF8STRING lexeme = std::to_string(color);
        return insertRawDxfGroup(raw, "AcDbDetailViewStyle", 1,
            DRW_Variant(62, static_cast<std::int32_t>(color)), lexeme);
    };
    if (insertIdentifierColor
        && !insertGroup1Color(0u, style.m_identifierColor))
        return false;
    if (insertArrowColor) {
        if (missing(IdentifierColor) && !insertIdentifierColor
            && !insertGroup1Color(0u, style.m_identifierColor))
            return false;
        if (!insertGroup1Color(1u, style.m_arrowSymbolColor))
            return false;
    }
    int lastMissingGroup1Double = -1;
    if (insertIdentifierHeight)
        lastMissingGroup1Double = 0;
    if (insertArrowSize)
        lastMissingGroup1Double = 1;
    if (insertIdentifierOffset)
        lastMissingGroup1Double = 2;
    const auto insertGroup1Double = [&raw](double value) {
        if (!std::isfinite(value))
            return false;
        std::array<char, 64> text{};
        const auto encoded = std::to_chars(
            text.data(), text.data() + text.size(), value,
            std::chars_format::general,
            std::numeric_limits<double>::max_digits10);
        if (encoded.ec != std::errc{})
            return false;
        const UTF8STRING lexeme(text.data(),
            static_cast<std::size_t>(encoded.ptr - text.data()));
        return insertRawDxfGroup(raw, "AcDbDetailViewStyle", 1,
            DRW_Variant(40, value), lexeme);
    };
    for (int occurrence = 0; occurrence <= lastMissingGroup1Double;
         ++occurrence) {
        const DetailField field = occurrence == 0 ? IdentifierHeight
            : occurrence == 1 ? ArrowSize : IdentifierOffset;
        if (missing(field)) {
            const double value = occurrence == 0
                ? style.m_identifierHeight
                : occurrence == 1 ? style.m_arrowSymbolSize
                                  : style.m_identifierOffset;
            if (!insertGroup1Double(value))
                return false;
        }
    }
    const int lastMissingGroup3Double = insertViewLabelOffset ? 1
        : insertViewLabelTextHeight ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup3Double;
         ++occurrence) {
        const DetailField field = occurrence == 0
            ? ViewLabelTextHeight : ViewLabelOffset;
        if (missing(field)) {
            const double value = occurrence == 0
                ? style.m_viewLabelTextHeight : style.m_viewLabelOffset;
            if (!std::isfinite(value))
                return false;
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            const UTF8STRING lexeme(text.data(),
                static_cast<std::size_t>(encoded.ptr - text.data()));
            if (!insertRawDxfGroup(raw, "AcDbDetailViewStyle", 3,
                    DRW_Variant(40, value), lexeme))
                return false;
        }
    }
    const int lastMissingGroup3Long = insertViewLabelAlignment ? 1
        : insertViewLabelAttachment ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup3Long;
         ++occurrence) {
        const DetailField field = occurrence == 0
            ? ViewLabelAttachment : ViewLabelAlignment;
        if (missing(field)) {
            const std::uint32_t unsignedValue = occurrence == 0
                ? style.m_viewLabelAttachment : style.m_viewLabelAlignment;
            const std::int32_t value = signedDxfLong(unsignedValue);
            if (!insertRawDxfGroup(raw, "AcDbDetailViewStyle", 3,
                    DRW_Variant(90, value), decimalText(value)))
                return false;
        }
    }
    const auto insertGroup4Handle = [&raw, &handleText](
            std::uint32_t handle) {
        const UTF8STRING reference = handleText(handle);
        return !reference.empty()
            && insertRawDxfGroup(raw, "AcDbDetailViewStyle", 4,
                DRW_Variant(340, reference), reference);
    };
    if (insertConnectionLineType
        && !insertGroup4Handle(style.m_connectionLineTypeHandle))
        return false;
    if (insertBorderLineType) {
        if (missing(ConnectionLineType) && !insertConnectionLineType
            && !insertGroup4Handle(style.m_connectionLineTypeHandle))
            return false;
        if (!insertGroup4Handle(style.m_borderLineTypeHandle))
            return false;
    }
    const auto insertGroup4Color = [&raw, &style](
            std::size_t index, int scalar) {
        const int color = viewStyleDxfAciValue(style.m_colorCmc[index], scalar);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color > std::numeric_limits<std::int16_t>::max())
            return false;
        const UTF8STRING lexeme = std::to_string(color);
        return insertRawDxfGroup(raw, "AcDbDetailViewStyle", 4,
            DRW_Variant(62, static_cast<std::int32_t>(color)), lexeme);
    };
    if (insertConnectionLineColor
        && !insertGroup4Color(4u, style.m_connectionLineColor))
        return false;
    if (insertBorderLineColor) {
        if (missing(ConnectionLineColor) && !insertConnectionLineColor
            && !insertGroup4Color(4u, style.m_connectionLineColor))
            return false;
        if (!insertGroup4Color(5u, style.m_borderLineColor))
            return false;
    }
    int lastMissingGroup4Weight = -1;
    if (insertConnectionLineWeight)
        lastMissingGroup4Weight = 0;
    if (insertBorderLineWeight)
        lastMissingGroup4Weight = 1;
    for (int occurrence = 0; occurrence <= lastMissingGroup4Weight;
         ++occurrence) {
        const DetailField field = occurrence == 0
            ? ConnectionLineWeight : BorderLineWeight;
        if (missing(field)) {
            const std::int32_t value = occurrence == 0
                ? style.m_connectionLineWeight : style.m_borderLineWeight;
            const UTF8STRING lexeme = std::to_string(value);
            if (!insertRawDxfGroup(raw, "AcDbDetailViewStyle", 4,
                    DRW_Variant(90, value), lexeme))
                return false;
        }
    }
    if (insertViewLabelTextStyle) {
        const UTF8STRING reference = handleText(
            style.m_viewLabelTextStyleHandle);
        if (style.m_viewLabelTextStyleHandle == 0
            || style.m_viewLabelTextStyleHandle == DRW::NoHandle
            || reference.empty()
            || !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 3,
                DRW_Variant(340, reference), reference))
            return false;
    }
    if (insertViewLabelTextColor) {
        const int color = viewStyleDxfAciValue(
            style.m_colorCmc[3], style.m_viewLabelTextColor);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color
                > std::numeric_limits<std::int16_t>::max()
            || !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 3,
                DRW_Variant(62, color), std::to_string(color)))
            return false;
    }
    if ((insertIdentifierPlacement
            && !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 1,
                DRW_Variant(280,
                    static_cast<std::int32_t>(style.m_identifierPlacement)),
                std::to_string(style.m_identifierPlacement)))
        || (insertModelEdge
            && !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 4,
                DRW_Variant(280,
                    static_cast<std::int32_t>(style.m_modelEdge)),
                std::to_string(style.m_modelEdge))))
        return false;
    if (insertBoundaryLineColor) {
        const int color = viewStyleDxfAciValue(
            style.m_colorCmc[2], style.m_boundaryLineColor);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color
                > std::numeric_limits<std::int16_t>::max()
            || !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 2,
                DRW_Variant(62, static_cast<std::int32_t>(color)),
                std::to_string(color)))
            return false;
    }
    if (insertBoundaryLineWeight
        && !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 2,
            DRW_Variant(90, style.m_boundaryLineWeight),
            std::to_string(style.m_boundaryLineWeight)))
        return false;
    if (insertBoundaryLineType) {
        const UTF8STRING reference = handleText(style.m_boundaryLineTypeHandle);
        if (style.m_boundaryLineTypeHandle == 0
            || style.m_boundaryLineTypeHandle == DRW::NoHandle
            || reference.empty()
            || !insertRawDxfGroup(raw, "AcDbDetailViewStyle", 2,
                DRW_Variant(340, reference), reference))
            return false;
    }
    return true;
}



enum SectionField : std::size_t {
    DocVersion, DocDescription, DocModified, DocDisplayName, DocFlags,
    ClassVersion, Flags, IdentifierStyle, ArrowStart, ArrowEnd,
    PlaneLineType, BendLineType, ViewLabelTextStyle,
    IdentifierColor, ArrowColor, PlaneLineColor, BendLineColor,
    ViewLabelTextColor, HatchColor, HatchBackgroundColor,
    IdentifierHeight, ArrowSize, ArrowExtension, IdentifierOffset,
    BendLineLength, EndLineOvershoot, EndLineLength,
    ViewLabelTextHeight, ViewLabelOffset, HatchScale, HatchAngles,
    IdentifierPosition, ArrowPosition, PlaneLineWeight, BendLineWeight,
    ViewLabelAttachment, ViewLabelAlignment, HatchTransparency,
    UnknownB1, UnknownB2, IdentifierExclude, ViewLabelPattern,
    HatchPattern, SectionFieldCount
};

bool finishSectionViewStyleGroups(
        DRW_RawDxfObject& raw, const DRW_SectionViewStyle& style,
        std::array<bool, SectionFieldCount>& seen, bool sawSectionSubclass,
        std::size_t hatchAngleCount,
        const std::vector<std::size_t>& hatchAngleGroupIndices,
        std::size_t hatchAngleTotalGroupIndex,
        std::int64_t sourceHatchAngleTotal, bool hasHatchAngleTotal) {
    const auto decimalText = [](std::int64_t value) {
        std::array<char, 32> text{};
        const auto result = std::to_chars(text.data(), text.data() + text.size(),
                                          value);
        return result.ec == std::errc{}
            ? UTF8STRING(text.data(), static_cast<std::size_t>(result.ptr - text.data()))
            : UTF8STRING();
    };
    const auto handleText = [](std::uint32_t value) {
        std::array<char, 9> text{};
        const auto result = std::to_chars(text.data(), text.data() + text.size(),
                                          value, 16);
        return result.ec == std::errc{}
            ? UTF8STRING(text.data(), static_cast<std::size_t>(result.ptr - text.data()))
            : UTF8STRING();
    };
    const std::size_t desiredHatchAngleCount = style.m_hatchAngles.size();
    if (desiredHatchAngleCount != 0u && !hasHatchAngleTotal
        && hatchAngleCount == 0u) {
        std::string currentSubclass;
        std::size_t sectionEnd = raw.groups.size();
        std::size_t group4Marker = raw.groups.size();
        std::size_t group4MarkerCount = 0u;
        bool sawSectionSubclass = false;
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() == 100) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                if (currentSubclass == "AcDbSectionViewStyle") {
                    sectionEnd = index;
                    break;
                }
                currentSubclass = group.c_str();
                sawSectionSubclass = sawSectionSubclass
                    || currentSubclass == "AcDbSectionViewStyle";
                continue;
            }
            if (currentSubclass != "AcDbSectionViewStyle"
                || group.code() != 71)
                continue;
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            if (group.i_val() == 4) {
                group4Marker = index;
                ++group4MarkerCount;
            }
        }
        if (!sawSectionSubclass
            || group4MarkerCount != 1u
            || group4Marker >= sectionEnd
            || raw.groups.size() >= DRW::kMaxDxfApplicationGroupPairs
            || (raw.hasRawValues
                && raw.rawValues.size() != raw.groups.size()))
            return false;

        std::size_t group4End = sectionEnd;
        for (std::size_t index = group4Marker + 1u;
             index < sectionEnd; ++index) {
            if (raw.groups[index].code() == 71) {
                group4End = index;
                break;
            }
        }
        std::size_t insertAt = group4Marker + 1u;
        for (std::size_t index = group4Marker + 1u;
             index < group4End; ++index) {
            switch (raw.groups[index].code()) {
            case 62: // hatch foreground/background colors
            case 300: // hatch pattern name
            case 40:  // hatch scale (angles cannot be present here)
            case 90:  // hatch transparency
            case 290: // hatch flags
                insertAt = index + 1u;
                break;
            default:
                break;
            }
        }

        const UTF8STRING lexeme = std::to_string(desiredHatchAngleCount);
        raw.groups.insert(raw.groups.begin()
                + static_cast<std::ptrdiff_t>(insertAt),
            DRW_Variant(90, static_cast<std::int32_t>(desiredHatchAngleCount)));
        if (raw.hasRawValues) {
            const bool hasAsciiLexemes = std::any_of(
                raw.rawValues.begin(), raw.rawValues.end(),
                [](const UTF8STRING& value) { return !value.empty(); });
            raw.rawValues.insert(raw.rawValues.begin()
                    + static_cast<std::ptrdiff_t>(insertAt),
                hasAsciiLexemes ? lexeme : UTF8STRING());
            if (raw.rawValues.size() != raw.groups.size())
                return false;
        }
        hatchAngleTotalGroupIndex = insertAt;
        sourceHatchAngleTotal = 0;
        hasHatchAngleTotal = true;
        seen[static_cast<std::size_t>(HatchAngles)] = true;
    }
    if (!sawSectionSubclass
        || desiredHatchAngleCount > DRW_SectionViewStyle::kMaxHatchAngles
        || (hasHatchAngleTotal
            && sourceHatchAngleTotal
                != static_cast<std::int64_t>(hatchAngleCount))
        || (!hasHatchAngleTotal && hatchAngleCount != 0u)
        || (!hasHatchAngleTotal
            && desiredHatchAngleCount != hatchAngleCount)
        || (!style.m_hatchAngles.empty() && !hasHatchAngleTotal)) {
        return false;
    }
    for (double angle : style.m_hatchAngles) {
        if (!std::isfinite(angle))
            return false;
    }
    if (desiredHatchAngleCount < hatchAngleCount) {
        for (std::size_t occurrence = hatchAngleCount;
             occurrence > desiredHatchAngleCount; --occurrence) {
            const std::size_t index = hatchAngleGroupIndices[occurrence - 1u];
            raw.groups.erase(raw.groups.begin()
                + static_cast<std::ptrdiff_t>(index));
            if (raw.hasRawValues) {
                raw.rawValues.erase(raw.rawValues.begin()
                    + static_cast<std::ptrdiff_t>(index));
            }
        }
    } else if (desiredHatchAngleCount > hatchAngleCount) {
        if (!hasHatchAngleTotal
            || hatchAngleTotalGroupIndex >= raw.groups.size())
            return false;
        std::size_t insertAt = hatchAngleCount == 0u
            ? hatchAngleTotalGroupIndex + 1u
            : hatchAngleGroupIndices.back() + 1u;
        const bool hasAsciiLexemes = raw.hasRawValues
            && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
                [](const UTF8STRING& value) { return !value.empty(); });
        for (std::size_t occurrence = hatchAngleCount;
             occurrence < desiredHatchAngleCount; ++occurrence) {
            if (raw.groups.size() >= DRW::kMaxDxfApplicationGroupPairs)
                return false;
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(),
                style.m_hatchAngles[occurrence], std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            const UTF8STRING lexeme(text.data(),
                static_cast<std::size_t>(encoded.ptr - text.data()));
            raw.groups.insert(raw.groups.begin()
                    + static_cast<std::ptrdiff_t>(insertAt),
                DRW_Variant(40, style.m_hatchAngles[occurrence]));
            if (raw.hasRawValues) {
                raw.rawValues.insert(raw.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(insertAt),
                    hasAsciiLexemes ? lexeme : UTF8STRING());
                if (raw.rawValues.size() != raw.groups.size())
                    return false;
            }
            ++insertAt;
        }
    }
    const DRW_SectionViewStyle defaults;
    const auto missing = [&seen](SectionField field) {
        return !seen[static_cast<std::size_t>(field)];
    };
    const bool insertDocVersion = missing(DocVersion)
        && style.m_modelDoc.m_modelDocClassVersion
            != defaults.m_modelDoc.m_modelDocClassVersion;
    const bool insertDocDescription = missing(DocDescription)
        && style.m_modelDoc.m_description
            != defaults.m_modelDoc.m_description;
    const bool insertDocModified = missing(DocModified)
        && style.m_modelDoc.m_modifiedForRecompute
            != defaults.m_modelDoc.m_modifiedForRecompute;
    const bool insertDocDisplayName = missing(DocDisplayName)
        && style.m_modelDoc.m_displayName
            != defaults.m_modelDoc.m_displayName;
    const bool insertDocFlags = missing(DocFlags)
        && style.m_modelDoc.m_viewStyleFlags
            != defaults.m_modelDoc.m_viewStyleFlags;
    const bool insertClassVersion = missing(ClassVersion)
        && style.m_classVersion != defaults.m_classVersion;
    const bool insertFlags = missing(Flags)
        && style.m_flags != defaults.m_flags;
    const bool insertIdentifierExclude = missing(IdentifierExclude)
        && style.m_identifierExcludeCharacters
            != defaults.m_identifierExcludeCharacters;
    const bool insertViewLabelPattern = missing(ViewLabelPattern)
        && style.m_viewLabelPattern != defaults.m_viewLabelPattern;
    const bool insertViewLabelTextStyle = missing(ViewLabelTextStyle)
        && style.m_viewLabelTextStyleHandle
            != defaults.m_viewLabelTextStyleHandle;
    const bool insertIdentifierStyle = missing(IdentifierStyle)
        && style.m_identifierStyleHandle != defaults.m_identifierStyleHandle;
    const bool insertArrowStart = missing(ArrowStart)
        && style.m_arrowStartSymbolHandle != defaults.m_arrowStartSymbolHandle;
    const bool insertArrowEnd = missing(ArrowEnd)
        && style.m_arrowEndSymbolHandle != defaults.m_arrowEndSymbolHandle;
    const bool insertPlaneLineType = missing(PlaneLineType)
        && style.m_planeLineTypeHandle != defaults.m_planeLineTypeHandle;
    const bool insertBendLineType = missing(BendLineType)
        && style.m_bendLineTypeHandle != defaults.m_bendLineTypeHandle;
    const bool insertIdentifierColor = missing(IdentifierColor)
        && style.m_identifierColor != defaults.m_identifierColor;
    const bool insertArrowColor = missing(ArrowColor)
        && style.m_arrowSymbolColor != defaults.m_arrowSymbolColor;
    const bool insertPlaneLineColor = missing(PlaneLineColor)
        && style.m_planeLineColor != defaults.m_planeLineColor;
    const bool insertBendLineColor = missing(BendLineColor)
        && style.m_bendLineColor != defaults.m_bendLineColor;
    const bool insertPlaneLineWeight = missing(PlaneLineWeight)
        && style.m_planeLineWeight != defaults.m_planeLineWeight;
    const bool insertBendLineWeight = missing(BendLineWeight)
        && style.m_bendLineWeight != defaults.m_bendLineWeight;
    const bool insertBendLineLength = missing(BendLineLength)
        && style.m_bendLineLength != defaults.m_bendLineLength;
    const bool insertEndLineOvershoot = missing(EndLineOvershoot)
        && style.m_endLineOvershoot != defaults.m_endLineOvershoot;
    const bool insertEndLineLength = missing(EndLineLength)
        && style.m_endLineLength != defaults.m_endLineLength;
    const bool insertViewLabelTextHeight = missing(ViewLabelTextHeight)
        && style.m_viewLabelTextHeight != defaults.m_viewLabelTextHeight;
    const bool insertViewLabelOffset = missing(ViewLabelOffset)
        && style.m_viewLabelOffset != defaults.m_viewLabelOffset;
    const bool insertViewLabelAttachment = missing(ViewLabelAttachment)
        && style.m_viewLabelAttachment != defaults.m_viewLabelAttachment;
    const bool insertViewLabelAlignment = missing(ViewLabelAlignment)
        && style.m_viewLabelAlignment != defaults.m_viewLabelAlignment;
    const bool insertIdentifierHeight = missing(IdentifierHeight)
        && style.m_identifierHeight != defaults.m_identifierHeight;
    const bool insertArrowSize = missing(ArrowSize)
        && style.m_arrowSymbolSize != defaults.m_arrowSymbolSize;
    const bool insertArrowExtension = missing(ArrowExtension)
        && style.m_arrowSymbolExtensionLength
            != defaults.m_arrowSymbolExtensionLength;
    const bool insertIdentifierOffset = missing(IdentifierOffset)
        && style.m_identifierOffset != defaults.m_identifierOffset;
    const bool insertIdentifierPosition = missing(IdentifierPosition)
        && style.m_identifierPosition != defaults.m_identifierPosition;
    const bool insertArrowPosition = missing(ArrowPosition)
        && style.m_arrowPosition != defaults.m_arrowPosition;
    const bool insertViewLabelTextColor = missing(ViewLabelTextColor)
        && style.m_viewLabelTextColor != defaults.m_viewLabelTextColor;
    const bool insertHatchColor = missing(HatchColor)
        && style.m_hatchColor != defaults.m_hatchColor;
    const bool insertHatchBackgroundColor = missing(HatchBackgroundColor)
        && style.m_hatchBackgroundColor != defaults.m_hatchBackgroundColor;
    const bool insertHatchScale = missing(HatchScale)
        && (style.m_hatchScale != defaults.m_hatchScale
            || !style.m_hatchAngles.empty());
    const bool insertHatchTransparency = missing(HatchTransparency)
        && (style.m_hatchTransparency != defaults.m_hatchTransparency
            || !style.m_hatchAngles.empty());
    const bool insertUnknownB1 = missing(UnknownB1)
        && style.m_unknownB1 != defaults.m_unknownB1;
    const bool insertUnknownB2 = missing(UnknownB2)
        && style.m_unknownB2 != defaults.m_unknownB2;
    const bool insertHatchPattern = missing(HatchPattern)
        && style.m_hatchPattern != defaults.m_hatchPattern;
    if ((missing(DocVersion) && !insertDocVersion
            && style.m_modelDoc.m_modelDocClassVersion
                != defaults.m_modelDoc.m_modelDocClassVersion)
        || (missing(DocDescription) && !insertDocDescription
            && style.m_modelDoc.m_description != defaults.m_modelDoc.m_description)
        || (missing(DocModified) && !insertDocModified
            && style.m_modelDoc.m_modifiedForRecompute
                != defaults.m_modelDoc.m_modifiedForRecompute)
        || (missing(DocDisplayName) && !insertDocDisplayName
            && style.m_modelDoc.m_displayName != defaults.m_modelDoc.m_displayName)
        || (missing(DocFlags) && !insertDocFlags
            && style.m_modelDoc.m_viewStyleFlags
                != defaults.m_modelDoc.m_viewStyleFlags)
        || (missing(ClassVersion) && !insertClassVersion
            && style.m_classVersion != defaults.m_classVersion)
        || (missing(Flags) && !insertFlags
            && style.m_flags != defaults.m_flags)
        || (missing(IdentifierStyle) && !insertIdentifierStyle
            && style.m_identifierStyleHandle != defaults.m_identifierStyleHandle)
        || (missing(ArrowStart) && !insertArrowStart
            && style.m_arrowStartSymbolHandle != defaults.m_arrowStartSymbolHandle)
        || (missing(ArrowEnd) && !insertArrowEnd
            && style.m_arrowEndSymbolHandle != defaults.m_arrowEndSymbolHandle)
        || (missing(PlaneLineType) && !insertPlaneLineType
            && style.m_planeLineTypeHandle != defaults.m_planeLineTypeHandle)
        || (missing(BendLineType) && !insertBendLineType
            && style.m_bendLineTypeHandle != defaults.m_bendLineTypeHandle)
        || (missing(ViewLabelTextStyle) && !insertViewLabelTextStyle
            && style.m_viewLabelTextStyleHandle != defaults.m_viewLabelTextStyleHandle)
        || (missing(IdentifierColor) && !insertIdentifierColor
            && style.m_identifierColor != defaults.m_identifierColor)
        || (missing(ArrowColor) && !insertArrowColor
            && style.m_arrowSymbolColor != defaults.m_arrowSymbolColor)
        || (missing(PlaneLineColor) && !insertPlaneLineColor
            && style.m_planeLineColor != defaults.m_planeLineColor)
        || (missing(BendLineColor) && !insertBendLineColor
            && style.m_bendLineColor != defaults.m_bendLineColor)
        || (missing(ViewLabelTextColor) && !insertViewLabelTextColor
            && style.m_viewLabelTextColor != defaults.m_viewLabelTextColor)
        || (missing(HatchColor) && !insertHatchColor
            && style.m_hatchColor != defaults.m_hatchColor)
        || (missing(HatchBackgroundColor)
            && !insertHatchBackgroundColor
            && style.m_hatchBackgroundColor != defaults.m_hatchBackgroundColor)
        || (missing(IdentifierHeight) && !insertIdentifierHeight
            && style.m_identifierHeight != defaults.m_identifierHeight)
        || (missing(ArrowSize) && !insertArrowSize
            && style.m_arrowSymbolSize != defaults.m_arrowSymbolSize)
        || (missing(ArrowExtension) && !insertArrowExtension
            && style.m_arrowSymbolExtensionLength
                != defaults.m_arrowSymbolExtensionLength)
        || (missing(IdentifierOffset) && !insertIdentifierOffset
            && style.m_identifierOffset != defaults.m_identifierOffset)
        || (missing(BendLineLength) && !insertBendLineLength
            && style.m_bendLineLength != defaults.m_bendLineLength)
        || (missing(EndLineOvershoot) && !insertEndLineOvershoot
            && style.m_endLineOvershoot != defaults.m_endLineOvershoot)
        || (missing(EndLineLength) && !insertEndLineLength
            && style.m_endLineLength != defaults.m_endLineLength)
        || (missing(ViewLabelTextHeight) && !insertViewLabelTextHeight
            && style.m_viewLabelTextHeight != defaults.m_viewLabelTextHeight)
        || (missing(ViewLabelOffset) && !insertViewLabelOffset
            && style.m_viewLabelOffset != defaults.m_viewLabelOffset)
        || (missing(HatchScale) && !insertHatchScale
            && style.m_hatchScale != defaults.m_hatchScale)
        || (missing(HatchAngles) && !style.m_hatchAngles.empty())
        || (missing(IdentifierPosition)
            && !insertIdentifierPosition
            && style.m_identifierPosition != defaults.m_identifierPosition)
        || (missing(ArrowPosition)
            && !insertArrowPosition
            && style.m_arrowPosition != defaults.m_arrowPosition)
        || (missing(PlaneLineWeight) && !insertPlaneLineWeight
            && style.m_planeLineWeight != defaults.m_planeLineWeight)
        || (missing(BendLineWeight) && !insertBendLineWeight
            && style.m_bendLineWeight != defaults.m_bendLineWeight)
        || (missing(ViewLabelAttachment) && !insertViewLabelAttachment
            && style.m_viewLabelAttachment != defaults.m_viewLabelAttachment)
        || (missing(ViewLabelAlignment) && !insertViewLabelAlignment
            && style.m_viewLabelAlignment != defaults.m_viewLabelAlignment)
        || (missing(HatchTransparency) && !insertHatchTransparency
            && style.m_hatchTransparency != defaults.m_hatchTransparency)
        || (missing(UnknownB1) && !insertUnknownB1
            && style.m_unknownB1 != defaults.m_unknownB1)
        || (missing(UnknownB2) && !insertUnknownB2
            && style.m_unknownB2 != defaults.m_unknownB2)
        || (missing(IdentifierExclude) && !insertIdentifierExclude
            && style.m_identifierExcludeCharacters
                != defaults.m_identifierExcludeCharacters)
        || (missing(ViewLabelPattern) && !insertViewLabelPattern
            && style.m_viewLabelPattern != defaults.m_viewLabelPattern)
        || (missing(HatchPattern) && !insertHatchPattern
            && style.m_hatchPattern != defaults.m_hatchPattern)) {
        return false;
    }
    const auto signedDxfLong = [](std::uint32_t value) {
        const std::int64_t signedValue =
            value <= static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max())
                ? static_cast<std::int64_t>(value)
                : static_cast<std::int64_t>(value) - 0x100000000LL;
        return static_cast<std::int32_t>(signedValue);
    };
    if ((insertDocVersion
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(70, static_cast<std::int32_t>(
                    style.m_modelDoc.m_modelDocClassVersion)),
                std::to_string(style.m_modelDoc.m_modelDocClassVersion)))
        || (insertDocDescription
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(3, style.m_modelDoc.m_description),
                style.m_modelDoc.m_description))
        || (insertDocModified
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(290, static_cast<std::int32_t>(
                    style.m_modelDoc.m_modifiedForRecompute ? 1 : 0)),
                style.m_modelDoc.m_modifiedForRecompute ? "1" : "0"))
        || (insertDocDisplayName
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(300, style.m_modelDoc.m_displayName),
                style.m_modelDoc.m_displayName))
        || (insertDocFlags
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(90,
                    signedDxfLong(style.m_modelDoc.m_viewStyleFlags)),
                std::to_string(signedDxfLong(
                    style.m_modelDoc.m_viewStyleFlags))))
        || (insertClassVersion
            && (style.m_classVersion
                    > static_cast<std::uint16_t>(
                        std::numeric_limits<std::int16_t>::max())
                || !insertRawViewStyleHeaderGroup(raw,
                    "AcDbSectionViewStyle",
                    DRW_Variant(70,
                        static_cast<std::int32_t>(style.m_classVersion)),
                    std::to_string(style.m_classVersion))))
        || (insertFlags
            && !insertRawViewStyleHeaderGroup(raw,
                "AcDbSectionViewStyle",
                DRW_Variant(90, signedDxfLong(style.m_flags)),
                decimalText(signedDxfLong(style.m_flags))))
        || (insertIdentifierExclude
            && !insertRawDxfTextGroup(raw, "AcDbSectionViewStyle", 1,
                                      style.m_identifierExcludeCharacters))
        || (insertViewLabelPattern
            && !insertRawDxfTextGroup(raw, "AcDbSectionViewStyle", 3,
                                      style.m_viewLabelPattern))
        || (insertHatchPattern
            && !insertRawDxfTextGroup(raw, "AcDbSectionViewStyle", 4,
                                      style.m_hatchPattern)))
        return false;
    const auto insertGroup4Color = [&raw, &style](
            std::size_t index, int scalar) {
        const int color = viewStyleDxfAciValue(style.m_colorCmc[index], scalar);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color > std::numeric_limits<std::int16_t>::max())
            return false;
        const UTF8STRING lexeme = std::to_string(color);
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 4,
            DRW_Variant(62, static_cast<std::int32_t>(color)), lexeme);
    };
    if (insertHatchColor && !insertGroup4Color(5u, style.m_hatchColor))
        return false;
    if (insertHatchBackgroundColor) {
        if (missing(HatchColor) && !insertHatchColor
            && !insertGroup4Color(5u, style.m_hatchColor))
            return false;
        if (!insertGroup4Color(6u, style.m_hatchBackgroundColor))
            return false;
    }
    if (insertHatchScale) {
        if (!std::isfinite(style.m_hatchScale)
            || raw.groups.size() >= DRW::kMaxDxfApplicationGroupPairs
            || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
            return false;

        std::size_t sectionBegin = raw.groups.size();
        std::size_t sectionEnd = raw.groups.size();
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() != 100 || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                continue;
            if (sectionBegin != raw.groups.size()) {
                sectionEnd = index;
                break;
            }
            if (std::string_view(group.c_str()) == "AcDbSectionViewStyle")
                sectionBegin = index + 1u;
        }
        if (sectionBegin == raw.groups.size())
            return false;

        std::size_t group4Marker = raw.groups.size();
        for (std::size_t index = sectionBegin; index < sectionEnd; ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() != 71)
                continue;
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            if (group.i_val() == 4) {
                if (group4Marker != raw.groups.size())
                    return false;
                group4Marker = index;
            }
        }
        if (group4Marker == raw.groups.size()) {
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), style.m_hatchScale,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            const UTF8STRING lexeme(text.data(),
                static_cast<std::size_t>(encoded.ptr - text.data()));
            if (!insertRawDxfGroup(raw, "AcDbSectionViewStyle", 4,
                    DRW_Variant(40, style.m_hatchScale), lexeme))
                return false;
        } else {
            std::size_t insertAt = sectionEnd;
            for (std::size_t index = group4Marker + 1u;
                 index < sectionEnd; ++index) {
                const int code = raw.groups[index].code();
                if (code == 71 || code == 40 || code == 90 || code == 290) {
                    insertAt = index;
                    break;
                }
            }
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), style.m_hatchScale,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            const UTF8STRING lexeme(text.data(),
                static_cast<std::size_t>(encoded.ptr - text.data()));
            raw.groups.insert(raw.groups.begin()
                    + static_cast<std::ptrdiff_t>(insertAt),
                DRW_Variant(40, style.m_hatchScale));
            if (raw.hasRawValues) {
                const bool hasAsciiLexemes = std::any_of(
                    raw.rawValues.begin(), raw.rawValues.end(),
                    [](const UTF8STRING& value) { return !value.empty(); });
                raw.rawValues.insert(raw.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(insertAt),
                    hasAsciiLexemes ? lexeme : UTF8STRING());
                if (raw.rawValues.size() != raw.groups.size())
                    return false;
            }
        }
    }
    if (insertHatchTransparency) {
        if (raw.groups.size() >= DRW::kMaxDxfApplicationGroupPairs
            || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
            return false;

        std::size_t sectionBegin = raw.groups.size();
        std::size_t sectionEnd = raw.groups.size();
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() != 100 || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                continue;
            if (sectionBegin != raw.groups.size()) {
                sectionEnd = index;
                break;
            }
            if (std::string_view(group.c_str()) == "AcDbSectionViewStyle")
                sectionBegin = index + 1u;
        }
        if (sectionBegin == raw.groups.size())
            return false;

        std::size_t group4Marker = raw.groups.size();
        for (std::size_t index = sectionBegin; index < sectionEnd; ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() != 71)
                continue;
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            if (group.i_val() == 4) {
                if (group4Marker != raw.groups.size())
                    return false;
                group4Marker = index;
            }
        }

        const UTF8STRING lexeme = std::to_string(style.m_hatchTransparency);
        const DRW_Variant transparency(90, style.m_hatchTransparency);
        if (group4Marker == raw.groups.size()) {
            if (!insertRawDxfGroup(raw, "AcDbSectionViewStyle", 4,
                    transparency, lexeme))
                return false;
        } else {
            std::size_t insertAt = sectionEnd;
            for (std::size_t index = group4Marker + 1u;
                 index < sectionEnd; ++index) {
                const int code = raw.groups[index].code();
                if (code == 71 || code == 90 || code == 290) {
                    insertAt = index;
                    break;
                }
            }
            const bool hasAsciiLexemes = raw.hasRawValues
                && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
                    [](const UTF8STRING& value) { return !value.empty(); });
            raw.groups.insert(raw.groups.begin()
                    + static_cast<std::ptrdiff_t>(insertAt),
                transparency);
            if (raw.hasRawValues) {
                raw.rawValues.insert(raw.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(insertAt),
                    hasAsciiLexemes ? lexeme : UTF8STRING());
                if (raw.rawValues.size() != raw.groups.size())
                    return false;
            }
        }
    }
    const int lastMissingGroup4Boolean = insertUnknownB2 ? 1
        : insertUnknownB1 ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup4Boolean;
         ++occurrence) {
        const SectionField field = occurrence == 0 ? UnknownB1 : UnknownB2;
        if (missing(field)) {
            const bool value = occurrence == 0
                ? style.m_unknownB1 : style.m_unknownB2;
            if (!insertRawDxfGroup(raw, "AcDbSectionViewStyle", 4,
                    DRW_Variant(290, static_cast<std::int32_t>(value)),
                    value ? "1" : "0"))
                return false;
        }
    }
    int lastMissingGroup1Handle = insertArrowEnd ? 2
        : insertArrowStart ? 1 : insertIdentifierStyle ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup1Handle;
         ++occurrence) {
        const SectionField field = occurrence == 0 ? IdentifierStyle
            : occurrence == 1 ? ArrowStart : ArrowEnd;
        if (missing(field)) {
            const std::uint32_t handle = occurrence == 0
                ? style.m_identifierStyleHandle
                : occurrence == 1 ? style.m_arrowStartSymbolHandle
                                  : style.m_arrowEndSymbolHandle;
            const UTF8STRING reference = handleText(handle);
            if (reference.empty()
                || !insertRawDxfGroup(raw, "AcDbSectionViewStyle", 1,
                    DRW_Variant(340, reference), reference))
                return false;
        }
    }
    const auto insertGroup1Color = [&raw, &style](
            std::size_t index, int scalar) {
        const int color = viewStyleDxfAciValue(style.m_colorCmc[index], scalar);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color > std::numeric_limits<std::int16_t>::max())
            return false;
        const UTF8STRING lexeme = std::to_string(color);
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 1,
            DRW_Variant(62, static_cast<std::int32_t>(color)), lexeme);
    };
    if (insertIdentifierColor
        && !insertGroup1Color(0u, style.m_identifierColor))
        return false;
    if (insertArrowColor) {
        if (missing(IdentifierColor) && !insertIdentifierColor
            && !insertGroup1Color(0u, style.m_identifierColor))
            return false;
        if (!insertGroup1Color(1u, style.m_arrowSymbolColor))
            return false;
    }
    const int lastMissingGroup2Handle = insertBendLineType ? 1
        : insertPlaneLineType ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup2Handle;
         ++occurrence) {
        const SectionField field = occurrence == 0
            ? PlaneLineType : BendLineType;
        if (missing(field)) {
            const std::uint32_t handle = occurrence == 0
                ? style.m_planeLineTypeHandle : style.m_bendLineTypeHandle;
            const bool defaultPlanePlaceholder = occurrence == 0
                && !insertPlaneLineType && insertBendLineType
                && handle == defaults.m_planeLineTypeHandle;
            if (handle == DRW::NoHandle && !defaultPlanePlaceholder)
                return false;
            const UTF8STRING reference = handleText(handle);
            if (reference.empty()
                || !insertRawDxfGroup(raw, "AcDbSectionViewStyle", 2,
                    DRW_Variant(340, reference), reference))
                return false;
        }
    }
    const auto insertGroup2Color = [&raw, &style](
            std::size_t index, int scalar) {
        const int color = viewStyleDxfAciValue(style.m_colorCmc[index], scalar);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color > std::numeric_limits<std::int16_t>::max())
            return false;
        const UTF8STRING lexeme = std::to_string(color);
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 2,
            DRW_Variant(62, static_cast<std::int32_t>(color)), lexeme);
    };
    if (insertPlaneLineColor
        && !insertGroup2Color(2u, style.m_planeLineColor))
        return false;
    if (insertBendLineColor) {
        if (missing(PlaneLineColor) && !insertPlaneLineColor
            && !insertGroup2Color(2u, style.m_planeLineColor))
            return false;
        if (!insertGroup2Color(3u, style.m_bendLineColor))
            return false;
    }
    const auto insertGroup2Long = [&raw](std::int32_t value) {
        const UTF8STRING lexeme = std::to_string(value);
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 2,
            DRW_Variant(90, value), lexeme);
    };
    if (insertPlaneLineWeight
        && !insertGroup2Long(style.m_planeLineWeight))
        return false;
    if (insertBendLineWeight) {
        if (missing(PlaneLineWeight) && !insertPlaneLineWeight
            && !insertGroup2Long(style.m_planeLineWeight))
            return false;
        if (!insertGroup2Long(style.m_bendLineWeight))
            return false;
    }
    const int lastMissingGroup2Double = insertEndLineLength ? 2
        : insertEndLineOvershoot ? 1 : insertBendLineLength ? 0 : -1;
    const auto insertGroup2Double = [&raw](double value) {
        if (!std::isfinite(value))
            return false;
        std::array<char, 64> text{};
        const auto encoded = std::to_chars(
            text.data(), text.data() + text.size(), value,
            std::chars_format::general,
            std::numeric_limits<double>::max_digits10);
        if (encoded.ec != std::errc{})
            return false;
        const UTF8STRING lexeme(text.data(),
            static_cast<std::size_t>(encoded.ptr - text.data()));
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 2,
            DRW_Variant(40, value), lexeme);
    };
    for (int occurrence = 0; occurrence <= lastMissingGroup2Double;
         ++occurrence) {
        const SectionField field = occurrence == 0 ? BendLineLength
            : occurrence == 1 ? EndLineOvershoot : EndLineLength;
        if (missing(field)) {
            const double value = occurrence == 0 ? style.m_bendLineLength
                : occurrence == 1 ? style.m_endLineOvershoot
                                  : style.m_endLineLength;
            if (!insertGroup2Double(value))
                return false;
        }
    }
    int lastMissingGroup1Double = -1;
    if (insertIdentifierHeight)
        lastMissingGroup1Double = 0;
    if (insertArrowSize)
        lastMissingGroup1Double = 1;
    if (insertArrowExtension)
        lastMissingGroup1Double = 2;
    if (insertIdentifierOffset)
        lastMissingGroup1Double = 3;
    const auto insertGroup1Double = [&raw](double value) {
        if (!std::isfinite(value))
            return false;
        std::array<char, 64> text{};
        const auto encoded = std::to_chars(
            text.data(), text.data() + text.size(), value,
            std::chars_format::general,
            std::numeric_limits<double>::max_digits10);
        if (encoded.ec != std::errc{})
            return false;
        const UTF8STRING lexeme(text.data(),
            static_cast<std::size_t>(encoded.ptr - text.data()));
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 1,
            DRW_Variant(40, value), lexeme);
    };
    for (int occurrence = 0; occurrence <= lastMissingGroup1Double;
         ++occurrence) {
        const SectionField field = occurrence == 0 ? IdentifierHeight
            : occurrence == 1 ? ArrowSize
            : occurrence == 2 ? ArrowExtension : IdentifierOffset;
        if (missing(field)) {
            const double value = occurrence == 0
                ? style.m_identifierHeight
                : occurrence == 1 ? style.m_arrowSymbolSize
                : occurrence == 2
                    ? style.m_arrowSymbolExtensionLength
                    : style.m_identifierOffset;
            if (!insertGroup1Double(value))
                return false;
        }
    }
    const int lastMissingGroup1Long = insertArrowPosition ? 1
        : insertIdentifierPosition ? 0 : -1;
    const auto insertGroup1Long = [&raw](std::int32_t value) {
        const UTF8STRING lexeme = std::to_string(value);
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 1,
            DRW_Variant(90, value), lexeme);
    };
    for (int occurrence = 0; occurrence <= lastMissingGroup1Long;
         ++occurrence) {
        const SectionField field = occurrence == 0
            ? IdentifierPosition : ArrowPosition;
        if (missing(field)) {
            const std::int32_t value = occurrence == 0
                ? style.m_identifierPosition : style.m_arrowPosition;
            if (!insertGroup1Long(value))
                return false;
        }
    }
    if (insertViewLabelTextStyle) {
        const UTF8STRING reference = handleText(
            style.m_viewLabelTextStyleHandle);
        if (style.m_viewLabelTextStyleHandle == 0
            || style.m_viewLabelTextStyleHandle == DRW::NoHandle
            || reference.empty()
            || !insertRawDxfGroup(raw, "AcDbSectionViewStyle", 3,
                DRW_Variant(340, reference), reference))
            return false;
    }
    if (insertViewLabelTextColor) {
        const int color = viewStyleDxfAciValue(
            style.m_colorCmc[4], style.m_viewLabelTextColor);
        if (color < std::numeric_limits<std::int16_t>::min()
            || color
                > std::numeric_limits<std::int16_t>::max()
            || !insertRawDxfGroup(raw, "AcDbSectionViewStyle", 3,
                DRW_Variant(62, color), std::to_string(color)))
            return false;
    }
    int lastMissingGroup3Double = insertViewLabelOffset ? 1
        : insertViewLabelTextHeight ? 0 : -1;
    const auto insertGroup3Double = [&raw](double value) {
        if (!std::isfinite(value))
            return false;
        std::array<char, 64> text{};
        const auto encoded = std::to_chars(
            text.data(), text.data() + text.size(), value,
            std::chars_format::general,
            std::numeric_limits<double>::max_digits10);
        if (encoded.ec != std::errc{})
            return false;
        const UTF8STRING lexeme(text.data(),
            static_cast<std::size_t>(encoded.ptr - text.data()));
        return insertRawDxfGroup(raw, "AcDbSectionViewStyle", 3,
            DRW_Variant(40, value), lexeme);
    };
    for (int occurrence = 0; occurrence <= lastMissingGroup3Double;
         ++occurrence) {
        const SectionField field = occurrence == 0
            ? ViewLabelTextHeight : ViewLabelOffset;
        if (missing(field)) {
            const double value = occurrence == 0
                ? style.m_viewLabelTextHeight : style.m_viewLabelOffset;
            if (!insertGroup3Double(value))
                return false;
        }
    }
    int lastMissingGroup3Long = insertViewLabelAlignment ? 1
        : insertViewLabelAttachment ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup3Long;
         ++occurrence) {
        const SectionField field = occurrence == 0
            ? ViewLabelAttachment : ViewLabelAlignment;
        if (missing(field)) {
            const std::uint32_t value = occurrence == 0
                ? style.m_viewLabelAttachment : style.m_viewLabelAlignment;
            const std::int64_t signedValue =
                value <= static_cast<std::uint32_t>(
                             std::numeric_limits<std::int32_t>::max())
                    ? static_cast<std::int64_t>(value)
                    : static_cast<std::int64_t>(value) - 0x100000000LL;
            const UTF8STRING lexeme = decimalText(signedValue);
            if (lexeme.empty()
                || !insertRawDxfGroup(raw, "AcDbSectionViewStyle", 3,
                    DRW_Variant(90, static_cast<std::int32_t>(signedValue)),
                    lexeme))
                return false;
        }
    }
    return true;
}

bool overlaySectionViewStyleGroups(DRW_RawDxfObject& raw,
                                   const DRW_SectionViewStyle& style) {
    if (raw.handle != style.handle || raw.parentHandle != style.parentHandle
        || raw.groups.size() > DRW::kMaxDxfApplicationGroupPairs
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;
    const std::array<int, 7> sectionColors{{
        style.m_identifierColor, style.m_arrowSymbolColor,
        style.m_planeLineColor, style.m_bendLineColor,
        style.m_viewLabelTextColor, style.m_hatchColor,
        style.m_hatchBackgroundColor}};
    for (std::size_t index = 0; index < sectionColors.size(); ++index) {
        if (!viewStyleCmcProjectsToDxfAci(style.m_colorCmc[index],
                                          sectionColors[index]))
            return false;
    }

    const auto rawIndex = [&raw](const DRW_Variant& group) {
        return static_cast<std::size_t>(&group - raw.groups.data());
    };
    const auto decimalText = [](std::int64_t value) {
        std::array<char, 32> text{};
        const auto result = std::to_chars(text.data(), text.data() + text.size(),
                                          value);
        return result.ec == std::errc{}
            ? UTF8STRING(text.data(), static_cast<std::size_t>(result.ptr - text.data()))
            : UTF8STRING();
    };
    const auto updateRawLexeme = [&raw, &rawIndex](
            const DRW_Variant& group, const UTF8STRING& value) {
        if (raw.hasRawValues)
            raw.rawValues[rawIndex(group)] = value;
    };
    const auto setRawDxfInteger = [&updateRawLexeme, &decimalText](
            DRW_Variant& group, std::int64_t value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const bool changed = group.i_val() != value;
        if (!assignRawDxfInteger(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, decimalText(value));
        return true;
    };
    const auto setRawDxfUnsigned = [&updateRawLexeme, &decimalText](
            DRW_Variant& group, std::uint32_t value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const std::int64_t signedValue =
            value <= static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max())
                ? static_cast<std::int64_t>(value)
                : static_cast<std::int64_t>(value) - 0x100000000LL;
        const bool changed = group.i_val() != signedValue;
        if (!assignRawDxfUnsigned(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, decimalText(signedValue));
        return true;
    };
    const auto setRawDxfDouble = [&raw, &rawIndex](
            DRW_Variant& group, double value) {
        if (group.type() != DRW_Variant::DOUBLE)
            return false;
        const bool changed = group.d_val() != value;
        if (!assignRawDxfDouble(group, value))
            return false;
        if (changed && raw.hasRawValues) {
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            raw.rawValues[rawIndex(group)] = UTF8STRING(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        }
        return true;
    };
    const auto setRawDxfString = [&updateRawLexeme](
            DRW_Variant& group, const UTF8STRING& value) {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const bool changed = value != group.c_str();
        if (!assignRawDxfString(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, value);
        return true;
    };
    const auto setRawDxfHandle = [&updateRawLexeme](
            DRW_Variant& group, std::uint32_t value) {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const char* begin = group.c_str();
        const char* end = begin + std::char_traits<char>::length(begin);
        std::uint32_t previous = 0;
        const auto parsed = std::from_chars(begin, end, previous, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            return false;
        std::array<char, 9> text{};
        const auto encoded = std::to_chars(text.data(), text.data() + text.size(),
                                           value, 16);
        if (encoded.ec != std::errc{})
            return false;
        const UTF8STRING replacement(
            text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        const bool changed = previous != value;
        if (!assignRawDxfHandle(group, value))
            return false;
        if (changed)
            updateRawLexeme(group, replacement);
        return true;
    };


    std::array<bool, SectionFieldCount> seen{};
    const auto mark = [&seen](SectionField field) {
        seen[static_cast<std::size_t>(field)] = true;
    };

    std::string subclass;
    bool sawSectionSubclass = false;
    int currentGroup = -1;
    std::size_t handleCount = 0;
    std::size_t colorCount = 0;
    std::size_t doubleCount = 0;
    std::size_t longCount = 0;
    std::size_t boolCount = 0;
    std::size_t hatchAngleCount = 0;
    std::size_t hatchAngleTotalGroupIndex = raw.groups.size();
    std::int64_t sourceHatchAngleTotal = -1;
    std::vector<std::size_t> hatchAngleGroupIndices;
    hatchAngleGroupIndices.reserve(std::min(raw.groups.size(),
        static_cast<std::size_t>(DRW_SectionViewStyle::kMaxHatchAngles)));
    bool hasHatchAngleTotal = false;
    for (DRW_Variant& group : raw.groups) {
        const int code = group.code();
        if (code == 100) {
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
                return false;
            subclass = group.c_str();
            sawSectionSubclass = sawSectionSubclass
                || subclass == "AcDbSectionViewStyle";
            currentGroup = -1;
            handleCount = colorCount = doubleCount = longCount = boolCount = 0;
            continue;
        }
        if (subclass == "AcDbModelDocViewStyle") {
            switch (code) {
            case 70:
                mark(DocVersion);
                if (!setRawDxfInteger(group,
                        style.m_modelDoc.m_modelDocClassVersion)) return false;
                break;
            case 3:
                mark(DocDescription);
                if (!setRawDxfString(group, style.m_modelDoc.m_description)) return false;
                break;
            case 290:
                mark(DocModified);
                if (!setRawDxfInteger(group,
                        style.m_modelDoc.m_modifiedForRecompute ? 1 : 0)) return false;
                break;
            case 300:
                mark(DocDisplayName);
                if (!setRawDxfString(group, style.m_modelDoc.m_displayName)) return false;
                break;
            case 90:
                mark(DocFlags);
                if (!setRawDxfUnsigned(group,
                        style.m_modelDoc.m_viewStyleFlags)) return false;
                break;
            default:
                break;
            }
            continue;
        }
        if (subclass != "AcDbSectionViewStyle")
            continue;
        if (code == 71) {
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            currentGroup = group.i_val();
            handleCount = colorCount = doubleCount = longCount = boolCount = 0;
            continue;
        }
        switch (code) {
        case 70:
            mark(ClassVersion);
            if (!setRawDxfInteger(group, style.m_classVersion)) return false;
            break;
        case 340:
            if (currentGroup == 1) {
                const std::size_t occurrence = handleCount++;
                mark(occurrence == 0 ? IdentifierStyle
                    : occurrence == 1 ? ArrowStart : ArrowEnd);
                const std::uint32_t value = occurrence == 0
                    ? style.m_identifierStyleHandle
                    : occurrence == 1 ? style.m_arrowStartSymbolHandle
                                      : style.m_arrowEndSymbolHandle;
                if (!setRawDxfHandle(group, value)) return false;
            } else if (currentGroup == 2) {
                const bool first = handleCount++ == 0;
                mark(first ? PlaneLineType : BendLineType);
                const std::uint32_t value = first
                    ? style.m_planeLineTypeHandle : style.m_bendLineTypeHandle;
                if (!setRawDxfHandle(group, value)) return false;
            } else if (currentGroup == 3) {
                mark(ViewLabelTextStyle);
                if (!setRawDxfHandle(group, style.m_viewLabelTextStyleHandle)) return false;
            }
            break;
        case 62:
            if (currentGroup == 1) {
                const bool first = colorCount++ == 0;
                mark(first ? IdentifierColor : ArrowColor);
                const std::size_t colorIndex = first ? 0u : 1u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_identifierColor : style.m_arrowSymbolColor);
                if (!setRawDxfInteger(group, value)) return false;
            } else if (currentGroup == 2) {
                const bool first = colorCount++ == 0;
                mark(first ? PlaneLineColor : BendLineColor);
                const std::size_t colorIndex = first ? 2u : 3u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_planeLineColor : style.m_bendLineColor);
                if (!setRawDxfInteger(group, value)) return false;
            } else if (currentGroup == 3) {
                mark(ViewLabelTextColor);
                if (!setRawDxfInteger(group, viewStyleDxfAciValue(
                        style.m_colorCmc[4], style.m_viewLabelTextColor))) return false;
            } else if (currentGroup == 4) {
                const bool first = colorCount++ == 0;
                mark(first ? HatchColor : HatchBackgroundColor);
                const std::size_t colorIndex = first ? 5u : 6u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_hatchColor : style.m_hatchBackgroundColor);
                if (!setRawDxfInteger(group, value)) return false;
            }
            break;
        case 40:
            if (currentGroup == 1) {
                const std::size_t occurrence = doubleCount++;
                mark(occurrence == 0 ? IdentifierHeight
                    : occurrence == 1 ? ArrowSize
                    : occurrence == 2 ? ArrowExtension : IdentifierOffset);
                const double value = occurrence == 0
                    ? style.m_identifierHeight
                    : occurrence == 1 ? style.m_arrowSymbolSize
                    : occurrence == 2 ? style.m_arrowSymbolExtensionLength
                                      : style.m_identifierOffset;
                if (!setRawDxfDouble(group, value)) return false;
            } else if (currentGroup == 2) {
                const std::size_t occurrence = doubleCount++;
                mark(occurrence == 0 ? BendLineLength
                    : occurrence == 1 ? EndLineOvershoot : EndLineLength);
                const double value = occurrence == 0
                    ? style.m_bendLineLength
                    : occurrence == 1 ? style.m_endLineOvershoot
                                      : style.m_endLineLength;
                if (!setRawDxfDouble(group, value)) return false;
            } else if (currentGroup == 3) {
                const bool first = doubleCount++ == 0;
                mark(first ? ViewLabelTextHeight : ViewLabelOffset);
                const double value = first
                    ? style.m_viewLabelTextHeight : style.m_viewLabelOffset;
                if (!setRawDxfDouble(group, value)) return false;
            } else if (currentGroup == 4) {
                const bool first = doubleCount++ == 0;
                mark(first ? HatchScale : HatchAngles);
                double value = style.m_hatchScale;
                if (!first) {
                    if (hatchAngleCount
                        >= DRW_SectionViewStyle::kMaxHatchAngles)
                        return false;
                    hatchAngleGroupIndices.push_back(rawIndex(group));
                    if (hatchAngleCount < style.m_hatchAngles.size())
                        value = style.m_hatchAngles[hatchAngleCount];
                    ++hatchAngleCount;
                    if (hatchAngleCount <= style.m_hatchAngles.size()
                        && !setRawDxfDouble(group, value))
                        return false;
                    break;
                }
                if (!setRawDxfDouble(group, value)) return false;
            }
            break;
        case 90:
            if (currentGroup == 0 || currentGroup == -1) {
                mark(Flags);
                if (!setRawDxfUnsigned(group, style.m_flags)) return false;
            } else if (currentGroup == 1) {
                const bool first = longCount++ == 0;
                mark(first ? IdentifierPosition : ArrowPosition);
                const std::int32_t value = first
                    ? style.m_identifierPosition : style.m_arrowPosition;
                if (!setRawDxfInteger(group, value)) return false;
            } else if (currentGroup == 2) {
                const bool first = longCount++ == 0;
                mark(first ? PlaneLineWeight : BendLineWeight);
                const std::int32_t value = first
                    ? style.m_planeLineWeight : style.m_bendLineWeight;
                if (!setRawDxfInteger(group, value)) return false;
            } else if (currentGroup == 3) {
                const bool first = longCount++ == 0;
                mark(first ? ViewLabelAttachment : ViewLabelAlignment);
                const std::uint32_t value = first
                    ? style.m_viewLabelAttachment : style.m_viewLabelAlignment;
                if (!setRawDxfUnsigned(group, value)) return false;
            } else if (currentGroup == 4) {
                if (longCount++ == 0) {
                    mark(HatchTransparency);
                    if (!setRawDxfInteger(group, style.m_hatchTransparency)) return false;
                } else {
                    mark(HatchAngles);
                    if (hasHatchAngleTotal
                        || style.m_hatchAngles.size()
                            > DRW_SectionViewStyle::kMaxHatchAngles
                        || style.m_hatchAngles.size() > static_cast<std::size_t>(
                            std::numeric_limits<std::int32_t>::max())
                        || group.type() != DRW_Variant::INTEGER)
                        return false;
                    sourceHatchAngleTotal = group.i_val();
                    hatchAngleTotalGroupIndex = rawIndex(group);
                    if (sourceHatchAngleTotal < 0
                        || sourceHatchAngleTotal
                            > DRW_SectionViewStyle::kMaxHatchAngles
                        || !setRawDxfInteger(group,
                            static_cast<std::int32_t>(style.m_hatchAngles.size())))
                        return false;
                    hasHatchAngleTotal = true;
                }
            }
            break;
        case 290:
            if (currentGroup == 4 && boolCount < 2u) {
                const bool first = boolCount++ == 0;
                mark(first ? UnknownB1 : UnknownB2);
                const bool value = first
                    ? style.m_unknownB1 : style.m_unknownB2;
                if (!setRawDxfInteger(group, value ? 1 : 0)) return false;
            }
            break;
        case 300:
            if (currentGroup == 1) {
                mark(IdentifierExclude);
                if (!setRawDxfString(group, style.m_identifierExcludeCharacters)) return false;
            } else if (currentGroup == 3) {
                mark(ViewLabelPattern);
                if (!setRawDxfString(group, style.m_viewLabelPattern)) return false;
            } else if (currentGroup == 4) {
                mark(HatchPattern);
                if (!setRawDxfString(group, style.m_hatchPattern)) return false;
            }
            break;
        default:
            break;
        }
    }
    return finishSectionViewStyleGroups(raw, style, seen, sawSectionSubclass,
        hatchAngleCount, hatchAngleGroupIndices, hatchAngleTotalGroupIndex,
        sourceHatchAngleTotal, hasHatchAngleTotal);
}

constexpr std::array<const char*, 3> dxfHeaderVisualStyleReferenceNames{{
    "$INTERFEREOBJVS", "$INTERFEREVPVS", "$DRAGVS"
}};

bool hasDxfHeaderVisualStyleReference(const DRW_Header& header) {
    for (const char* name : dxfHeaderVisualStyleReferenceNames) {
        std::uint32_t handle = 0;
        bool present = false;
        if (!header.getDxfVisualStyleReferenceHandle(name, handle, present)
            || present)
            return true;
    }
    return false;
}

// A fixed buffer independently bounds the formatter, including future added
// fields. Reserve a footer so truncation never masquerades as a full report.
class DwgReadReportBuffer {
public:
    void append(const char* text) noexcept {
        const std::size_t count = std::char_traits<char>::length(text);
        const std::size_t copied = std::min(count, contentLimit - used);
        std::copy_n(text, copied, bytes.begin() + used);
        used += copied;
        truncated = truncated || copied != count;
    }
    template<typename Integer> void integer(Integer value) noexcept {
        std::array<char, 32> text{};
        const auto result = std::to_chars(text.data(), text.data() + text.size() - 1,
                                          value);
        if (result.ec == std::errc{}) {
            *result.ptr = '\0';
            append(text.data());
        }
    }
    template<typename Integer> void field(const char* name, Integer value) noexcept {
        append(name); append("="); integer(static_cast<std::uint64_t>(value)); append(" ");
    }
    void prefix(const DwgReadBytePrefix& value) noexcept {
        static constexpr char hex[] = "0123456789abcdef";
        append("raw-prefix=\"");
        // Values from the public struct may be caller-constructed. Clamp the
        // length even though the core extractor always obeys this invariant.
        const std::size_t renderedBytes = std::min(value.length, value.bytes.size());
        for (std::size_t index = 0; index < renderedBytes;
             ++index) {
            const unsigned byte = value.bytes[index];
            const char escaped[] = {'\\', 'x', hex[byte >> 4], hex[byte & 15], '\0'};
            append(escaped);
        }
        append("\" ");
        field("prefixBytes", renderedBytes);
        field("sourceBytes", value.sourceBytes);
        append(renderedBytes != value.sourceBytes || value.length > value.bytes.size()
            ? "nameTruncated=true " : "nameTruncated=false ");
    }
    void write(std::ostream& output) const {
        output.write(bytes.data(), static_cast<std::streamsize>(used));
        if (truncated)
            output.write(footer, sizeof(footer) - 1);
    }
private:
    static constexpr char footer[] =
        "\nDWG read report: truncated=true (report-byte-limit)\n";
    static constexpr std::size_t contentLimit =
        dx_iface::DwgReadReportMaxBytes - (sizeof(footer) - 1);
    std::array<char, dx_iface::DwgReadReportMaxBytes> bytes{};
    std::size_t used{0};
    bool truncated{false};
};

bool observedDwgSemanticGaps(const DwgReadObservations& value) noexcept {
    return value.entityParseFailures != 0 || value.objectParseFailures != 0
        || value.skippedCustomClasses.sourceNames != 0
        || value.skippedUnsupportedObjects.sourceNames != 0
        || value.dataStorageLinkFailures != 0;
}

bool hasDwgReadWarning(const dx_dwgReadOutcome& outcome) noexcept {
    const DwgReadObservations& value = outcome.observations;
    return !outcome.operationSucceeded || outcome.standardObjectCaptureFailed
        || outcome.standardObjectPayloadValidationFailed
        || outcome.hasUnsupportedSourceCodePage()
        || observedDwgSemanticGaps(value)
        || value.classesCrcMismatch != 0 || value.reader21CrcMismatch != 0
        || value.reader18HeaderCrcMismatch != 0
        || value.dataStorageOrphanRecords != 0
        || value.integrity.sourceRecorded != 0
        || value.integrity.reportedUpstreamDropped != 0
        || value.frames.status == DRW_DwgFrameCoverageStatus::FinalizedPartial;
}

bool hasNamedDwgSkip(const DwgReadNamedObservations& observations) noexcept {
    return observations.sourceNames != 0 || observations.instances != 0
        || observations.omittedNames != 0
        || observations.omittedInstances != 0
        || observations.aggregateSaturated;
}

bool hasOnlyRecoverableAc1024AcshParseFailures(
        const dx_data& data, DRW::Version targetVersion) noexcept {
    const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
    const DwgReadObservations& observations = outcome.observations;
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || targetVersion != DRW::AC1027
        || observations.entityParseFailures != 0u
        || observations.objectParseFailures == 0u
        || observations.frames.status
            != DRW_DwgFrameCoverageStatus::FinalizedComplete
        || data.acdsHistoryDwgFrameCaptureFailed)
        return false;

    try {
        std::unordered_set<std::uint32_t> typedHandles;
        typedHandles.reserve(data.acshHistoryObjects.size());
        for (const DRW_AcShHistoryObject& typed : data.acshHistoryObjects) {
            if (typed.handle == 0u || typed.handle == DRW::NoHandle
                || !typedHandles.insert(typed.handle).second)
                return false;
        }

        std::unordered_set<std::uint32_t> rawHandles;
        rawHandles.reserve(data.acdsHistoryDwgFrames.size());
        std::size_t recovered = 0u;
        for (const DRW_UnsupportedObject& raw : data.acdsHistoryDwgFrames) {
            const bool acshFrame = raw.m_recordName.rfind("ACSH_", 0u) == 0u
                || raw.m_className.rfind("AcDbSh", 0u) == 0u;
            if (!acshFrame)
                continue;
            if (raw.m_handle == 0u || raw.m_handle == DRW::NoHandle
                || !rawHandles.insert(raw.m_handle).second)
                return false;
            if (typedHandles.find(raw.m_handle) != typedHandles.end())
                continue;

            const bool qualifiedAcshClass =
                (raw.m_recordName == "ACSH_REVOLVE_CLASS"
                 && raw.m_className == "AcDbShRevolve")
                || (raw.m_recordName == "ACSH_LOFT_CLASS"
                    && raw.m_className == "AcDbShLoft");
            if (raw.m_version != DRW::AC1024 || !qualifiedAcshClass
                || !raw.m_isCustomClass || raw.m_isEntity
                || !raw.m_hasClassDefinition
                || raw.m_commonLinkEvidence
                    != DRW_DwgCommonLinkEvidence::Validated
                || !raw.m_commonHandleDataValidated
                || raw.m_parentHandle == 0u
                || raw.m_parentHandle == DRW::NoHandle
                || raw.m_objectSize == 0u
                || raw.m_objectSize != raw.m_rawBytes.size()
                || raw.m_bodyBitSize == 0u
                || raw.m_bodyBitSize
                    > static_cast<std::uint64_t>(raw.m_objectSize) * 8u)
                return false;
            ++recovered;
        }
        return recovered != 0u
            && recovered == observations.objectParseFailures;
    } catch (...) {
        return false;
    }
}

bool strictDwgReadOutcomeIsComplete(const dx_data& data,
                                    DRW::Version targetVersion) noexcept {
    const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
    if (!outcome.attempted)
        return true;  // Programmatically constructed models have no read receipt.
    if (!outcome.operationSucceeded || outcome.error != DRW::BAD_NONE
        || outcome.sourceVersion == DRW::UNKNOWNV
        || outcome.sourceVersion != data.sourceVersion)
        return false;

    const DwgReadObservations& observations = outcome.observations;
    const bool unrecoveredParseGaps =
        observations.entityParseFailures != 0u
        || (observations.objectParseFailures != 0u
            && !hasOnlyRecoverableAc1024AcshParseFailures(
                data, targetVersion));
    if (unrecoveredParseGaps
        || hasNamedDwgSkip(observations.skippedCustomClasses)
        || hasNamedDwgSkip(observations.skippedUnsupportedObjects)
        || observations.dataStorageOrphanRecords != 0
        || observations.frames.status
               != DRW_DwgFrameCoverageStatus::FinalizedComplete
        || observations.frames.unrecognizedDispositions != 0
        || outcome.callbackCountsSaturated
        || data.acdsHistoryDwgFrameCaptureFailed
        || data.hasStandardDwgObjectCaptureFailure()
        || data.hasStandardDwgObjectPayloadFailure()
        || !data.hasCompleteOpaqueDwgSourceCapture()
        || observations.integrity.extractionOmitted != 0
        || observations.integrity.reportedUpstreamDropped != 0
        || observations.integrity.aggregateSaturated
        || !data.hasCompleteDwgLineTypeControlMembership())
        return false;

    const std::size_t integrityRows = std::min(
        observations.integrity.retained,
        observations.integrity.rows.size());
    for (std::size_t index = 0; index < integrityRows; ++index) {
        const DwgReadIntegrityObservation& diagnostic =
            observations.integrity.rows[index];
        if (diagnostic.severity == DwgIntegritySeverity::Error
            || diagnostic.kind
                == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
            || diagnostic.kind
                == DwgIntegrityCheckKind::TemplateDescriptionUnsupported
            || diagnostic.kind == DwgIntegrityCheckKind::TemplateMissing)
            return false;
    }
    return true;
}

bool dwgReadOutcomeAllowsBoundedPartialExport(const dx_data& data) noexcept {
    const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
    if (!outcome.attempted)
        return false;  // An explicit partial-read request requires a DWG receipt.
    if (!outcome.operationSucceeded || outcome.error != DRW::BAD_NONE
        || outcome.sourceVersion == DRW::UNKNOWNV
        || outcome.sourceVersion != data.sourceVersion
        || (!data.hasCompleteDwgLineTypeControlMembership()
            && !data.hasBoundedDwgLinetypeDependencySubset()))
        return false;

    const DwgReadObservations& observations = outcome.observations;
    const auto status = observations.frames.status;
    if ((status != DRW_DwgFrameCoverageStatus::FinalizedComplete
         && status != DRW_DwgFrameCoverageStatus::FinalizedPartial)
        || observations.frames.unrecognizedDispositions != 0)
        return false;

    const auto& dispositions = observations.frames.dispositions;
    constexpr std::size_t pending = static_cast<std::size_t>(
        DRW_DwgFrameDisposition::Pending);
    constexpr std::size_t deferred = static_cast<std::size_t>(
        DRW_DwgFrameDisposition::Deferred);
    constexpr std::size_t staged = static_cast<std::size_t>(
        DRW_DwgFrameDisposition::Staged);
    constexpr std::size_t unresolved = static_cast<std::size_t>(
        DRW_DwgFrameDisposition::Unresolved);
    if (dispositions[pending] != 0 || dispositions[deferred] != 0
        || dispositions[staged] != 0 || dispositions[unresolved] != 0)
        return false;

    std::size_t accounted = 0;
    for (const std::size_t count : dispositions) {
        if (accounted > observations.frames.sourceFrames
            || count > observations.frames.sourceFrames - accounted)
            return false;
        accounted += count;
    }
    if (accounted != observations.frames.sourceFrames)
        return false;

    // Partial conversion may tolerate terminal semantic losses, but it cannot
    // authorize an incomplete integrity ledger or an adapter-side capture
    // failure whose disposition is not bounded by the frame report.
    if (outcome.callbackCountsSaturated || data.acdsHistoryDwgFrameCaptureFailed
        || observations.integrity.aggregateSaturated
        || observations.integrity.extractionOmitted != 0
        || observations.integrity.reportedUpstreamDropped != 0
        || observations.integrity.sourceRecorded
               != observations.integrity.retained)
        return false;

    const std::size_t integrityRows = std::min(
        observations.integrity.retained,
        observations.integrity.rows.size());
    for (std::size_t index = 0; index < integrityRows; ++index) {
        if (!partialDwgIntegrityRowAllowed(observations.integrity.rows[index],
                data.hasBoundedDwgLinetypeDependencySubset()))
            return false;
    }
    return true;
}

bool visualStyleRawIdentityMatches(const DRW_RawDxfObject& object) {
    if (object.handle == 0 || object.handle == DRW::NoHandle
        || object.parentHandle == 0 || object.parentHandle == DRW::NoHandle
        || (object.hasRawValues
            && object.rawValues.size() != object.groups.size()))
        return false;

    const auto parseHandle = [](const std::string& text,
                                std::uint32_t& handle) {
        if (text.empty() || text.size() > 16u)
            return false;
        std::uint64_t parsed = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const std::from_chars_result result =
            std::from_chars(begin, end, parsed, 16);
        if (result.ec != std::errc{} || result.ptr != end || parsed == 0
            || parsed > std::numeric_limits<std::uint32_t>::max())
            return false;
        handle = static_cast<std::uint32_t>(parsed);
        return true;
    };

    std::size_t selfHandleCount = 0;
    std::size_t ownerHandleCount = 0;
    int applicationDepth = 0;
    for (std::size_t index = 0; index < object.groups.size(); ++index) {
        const DRW_Variant& group = object.groups[index];
        if (group.code() == 102) {
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            const std::string_view marker(group.c_str());
            if (marker.size() > 1u && marker.front() == '{') {
                ++applicationDepth;
            } else if (marker == "}") {
                if (applicationDepth == 0)
                    return false;
                --applicationDepth;
            } else {
                return false;
            }
            continue;
        }
        if (applicationDepth != 0
            || (group.code() != 5 && group.code() != 330))
            continue;
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;

        std::uint32_t decodedHandle = 0;
        const std::uint32_t expectedHandle =
            group.code() == 5 ? object.handle : object.parentHandle;
        std::size_t& count = group.code() == 5
            ? selfHandleCount : ownerHandleCount;
        if (++count != 1u
            || !parseHandle(group.c_str(), decodedHandle)
            || decodedHandle != expectedHandle)
            return false;
        if (object.hasRawValues) {
            std::uint32_t sourceHandle = 0;
            if (!parseHandle(object.rawValues[index], sourceHandle)
                || sourceHandle != expectedHandle)
                return false;
        }
    }
    return applicationDepth == 0 && selfHandleCount == 1u
        && ownerHandleCount == 1u;
}

bool asciiIdentifierEquals(std::string_view source,
                           std::string_view expected) noexcept {
    if (source.size() != expected.size())
        return false;
    for (std::size_t index = 0; index < source.size(); ++index) {
        char character = source[index];
        if (character >= 'a' && character <= 'z')
            character = static_cast<char>(character - 'a' + 'A');
        if (character != expected[index])
            return false;
    }
    return true;
}

bool isDynamicBlockDxfRecordName(std::string_view name) noexcept {
    const auto contains = [name](std::string_view token) {
        if (token.empty() || token.size() > name.size())
            return false;
        for (std::size_t offset = 0u;
             offset <= name.size() - token.size(); ++offset) {
            if (asciiIdentifierEquals(name.substr(offset, token.size()),
                                      token))
                return true;
        }
        return false;
    };
    const auto endsWith = [name](std::string_view suffix) {
        return suffix.size() <= name.size()
            && asciiIdentifierEquals(
                name.substr(name.size() - suffix.size()), suffix);
    };
    if (name.empty() || asciiIdentifierEquals(name, "BLOCK")
        || asciiIdentifierEquals(name, "BLOCK_HEADER")
        || asciiIdentifierEquals(name, "BLOCK_CONTROL")
        || asciiIdentifierEquals(name, "BLOCK_RECORD")
        || !contains("BLOCK"))
        return false;
    return endsWith("PARAMETER") || endsWith("ACTION")
        || endsWith("GRIP") || endsWith("COMPONENT")
        || contains("GRIPLOCATIONCOMPONENT") || contains("PROXYNODE")
        || contains("PURGEPREVENTER")
        || contains("PARAMDEPENDENCYBODY")
        || contains("PROPERTIESTABLE") || contains("REPRESENTATION");
}

// A definition reachable through the image dictionary is a document root even
// with no IMAGE user (ODA ch20). Use one inventory for graph traversal, planning
// and final source checks; never join a global handle to an older import.
template<class RecordVisitor, class EdgeVisitor>
bool collectRootedImageDefinitions(const dx_data& data, const DRW_Dictionary*& dictionary,
    std::map<dx_data::ImageDefinitionKey, const DRW_ImageDef*>& definitions,
    RecordVisitor record, EdgeVisitor edge) {
    dictionary = nullptr;
    if (!data.hasNamedObjectDictionary) return true;
    const auto& nod = data.namedObjectDictionary;
    if (nod.m_entries.size() > DRW_Dictionary::kMaxEntries) return false;
    const DRW_Dictionary::Entry* root = nullptr;
    for (const auto& entry : nod.m_entries) if (asciiIdentifierEquals(entry.m_name, "ACAD_IMAGE_DICT")) {
        if (root) return false;
        root = &entry;
    }
    if (!root) return true; // Preserve the authored/filename-only route.
    if (!nod.handle || nod.handle == DRW::NoHandle || nod.parentHandle != 0u
        || !root->m_handle || root->m_handle == DRW::NoHandle
        || !nod.hasCompleteDwgEntries() || !nod.hasCompleteDxfEntries()
        || data.dictionaries.size() > dx_iface::ImageDefinitionCaptureMaxRecords
        || data.imageDefinitions.size() > dx_iface::ImageDefinitionCaptureMaxRecords) return false;
    for (const auto& entry : nod.m_entries) {
        if (!edge() || (&entry != root && entry.m_handle == root->m_handle)) return false;
    }
    for (const auto& value : data.dictionaries) {
        if (!record()) return false;
        if (value.handle != root->m_handle) continue;
        if (dictionary || value.parentHandle != nod.handle) return false;
        dictionary = &value;
    }
    if (!dictionary || dictionary->countCap || !dictionary->hasCompleteDwgEntries()
        || !dictionary->hasCompleteDxfEntries() || dictionary->m_entries.size() > DRW_Dictionary::kMaxEntries
        || data.invalidImageDefinitionGenerations.count(data.importGeneration)) return false;
    std::set<std::string> names;
    std::size_t bytes = 0u;
    for (const auto& entry : dictionary->m_entries) {
        if (!edge() || !record() || entry.m_name.empty() || !addStringPayloadBytes(entry.m_name, bytes)
            || !names.insert(layoutSymbolKey(entry.m_name)).second) return false;
        const auto* definition = data.findImageDefinition(data.importGeneration, entry.m_handle);
        if (!definition || !entry.m_handle || entry.m_handle == DRW::NoHandle
            || definition->handle != entry.m_handle || definition->parentHandle != dictionary->handle
            || definitions.size() >= dx_iface::ImageDefinitionCaptureMaxRecords
            || !definitions.emplace(dx_data::ImageDefinitionKey{data.importGeneration, entry.m_handle}, definition).second) return false;
    }
    for (const auto& entry : data.imageDefinitions) {
        if (!record()) return false;
        if (data.sourceFormat != dx_source_format::Unknown && entry.first.first != data.importGeneration
            && definitions.count({data.importGeneration, entry.first.second})) return false;
    }
    return true;
}

bool asciiIdentifierStartsWith(std::string_view source,
                               std::string_view prefix) noexcept {
    if (source.size() < prefix.size())
        return false;
    for (std::size_t index = 0; index < prefix.size(); ++index) {
        char character = source[index];
        if (character >= 'a' && character <= 'z')
            character = static_cast<char>(character - 'a' + 'A');
        if (character != prefix[index])
            return false;
    }
    return true;
}

bool renderSettingsNameMatchesKind(std::string_view sourceName,
                                   DRW_RenderSettings::Kind kind) {
    switch (kind) {
    case DRW_RenderSettings::Settings:
        return asciiIdentifierEquals(sourceName, "RENDERSETTINGS")
            || asciiIdentifierEquals(sourceName, "ACDBRENDERSETTINGS");
    case DRW_RenderSettings::Global:
        return asciiIdentifierEquals(sourceName, "RENDERGLOBAL")
            || asciiIdentifierEquals(sourceName, "ACDBRENDERGLOBAL");
    case DRW_RenderSettings::Environment:
        return asciiIdentifierEquals(sourceName, "RENDERENVIRONMENT")
            || asciiIdentifierEquals(sourceName, "ACDBRENDERENVIRONMENT");
    case DRW_RenderSettings::Entry:
        return asciiIdentifierEquals(sourceName, "RENDERENTRY")
            || asciiIdentifierEquals(sourceName, "ACDBRENDERENTRY");
    case DRW_RenderSettings::RapidRT:
        return asciiIdentifierEquals(sourceName, "RAPIDRTRENDERSETTINGS")
            || asciiIdentifierEquals(sourceName,
                                     "ACDBRAPIDRTRENDERSETTINGS");
    case DRW_RenderSettings::MentalRay:
        return asciiIdentifierEquals(sourceName, "MENTALRAYRENDERSETTINGS")
            || asciiIdentifierEquals(sourceName,
                                     "ACDBMENTALRAYRENDERSETTINGS");
    }
    return false;
}

// Index each preset dictionary once. Engine-specific roots remain distinct;
// the historical plotting root is also retained for compatible raw replay.
bool indexRenderPresetRoots(const dx_data& data,
        std::unordered_map<std::uint32_t,const DRW_RenderSettings*>& targets,
        const std::function<const UTF8STRING*(std::uint32_t)>& editedName) {
    std::unordered_map<std::uint32_t,const DRW_RenderSettings*> presets;
    std::unordered_set<std::uint32_t> owners;
    for(const auto& value:data.renderSettings){
        if(value.m_kind!=DRW_RenderSettings::Settings&&value.m_kind!=DRW_RenderSettings::RapidRT&&value.m_kind!=DRW_RenderSettings::MentalRay)continue;
        if(!value.handle||value.handle==DRW::NoHandle||!presets.emplace(value.handle,&value).second)return false;
        owners.insert(value.parentHandle);
    }
    if(presets.empty())return true;
    std::unordered_map<std::uint32_t,const DRW_Dictionary*> dictionaries;
    for(const auto& value:data.dictionaries)if(owners.count(value.handle)&&!dictionaries.emplace(value.handle,&value).second)return false;
    std::unordered_set<std::uint32_t> seenRoots;
    for(const auto& entry:data.namedObjectDictionary.m_entries){
        if(!owners.count(entry.m_handle))continue;
        const auto key=layoutSymbolKey(entry.m_name);const char* canonical=nullptr;
        for(const char* name:{"ACAD_RENDER_SETTINGS","ACAD_RENDER_RAPIDRT_SETTINGS","ACAD_RENDER_PLOT_SETTINGS"})if(key==name)canonical=name;
        if(!canonical||!seenRoots.insert(entry.m_handle).second||!validateNamedObjectRootForExport(data,canonical,true))return false;
        const auto found=dictionaries.find(entry.m_handle);
        if(found==dictionaries.end()||!found->second->hasCompleteDxfEntries())return false;
        std::unordered_set<std::string> names;
        for(const auto& member:found->second->m_entries){const auto value=presets.find(member.m_handle);const auto name=layoutSymbolKey(member.m_name);
            const auto* edited=editedName(member.m_handle);
            if(value==presets.end()||value->second->parentHandle!=entry.m_handle||!dx_rendering_roots::allows(key,value->second->m_kind)
                ||name.empty()||(edited ? member.m_name!=*edited : name!=layoutSymbolKey(value->second->m_name))||!names.insert(name).second
                ||!targets.emplace(member.m_handle,value->second).second)return false;
        }
    }
    return targets.size()==presets.size();
}

std::string normalizedObjectName(std::string name) {
    for (char& character : name) {
        if (character >= 'a' && character <= 'z')
            character = static_cast<char>(character - 'a' + 'A');
    }
    return name;
}

struct RawAcDbPlaceholderReferences {
    std::uint32_t handle{0};
    std::uint32_t owner{0};
    std::vector<std::uint32_t> reactors;
};
}
