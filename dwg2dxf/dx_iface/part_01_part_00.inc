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

namespace detail_view_style_fields {
    enum DetailField : std::size_t {
        Detail_DocVersion, Detail_DocDescription, Detail_DocModified, Detail_DocDisplayName, Detail_DocFlags,
        Detail_ClassVersion, Detail_Flags, Detail_IdentifierStyle, Detail_ArrowSymbol, Detail_BoundaryLineType,
        Detail_ViewLabelTextStyle, Detail_ConnectionLineType, Detail_BorderLineType,
        Detail_IdentifierColor, Detail_ArrowColor, Detail_BoundaryLineColor, Detail_ViewLabelTextColor,
        Detail_ConnectionLineColor, Detail_BorderLineColor, Detail_IdentifierHeight, Detail_ArrowSize,
        Detail_IdentifierOffset, Detail_ViewLabelTextHeight, Detail_ViewLabelOffset,
        Detail_BoundaryLineWeight, Detail_ViewLabelAttachment, Detail_ViewLabelAlignment,
        Detail_ConnectionLineWeight, Detail_BorderLineWeight, Detail_IdentifierPlacement,
        Detail_ModelEdge, Detail_IdentifierExclude, Detail_ViewLabelPattern, Detail_DetailFieldCount
    };
} // namespace detail_view_style_fields

template<typename SetInteger, typename SetUnsigned, typename SetDouble,
         typename SetString, typename SetHandle>
bool overlayExistingDetailViewStyleGroups(
        DRW_RawDxfObject& raw, const DRW_DetailViewStyle& style,
        std::array<bool, detail_view_style_fields::Detail_DetailFieldCount>& seen,
        const SetInteger& setRawDxfInteger, const SetUnsigned& setRawDxfUnsigned,
        const SetDouble& setRawDxfDouble, const SetString& setRawDxfString,
        const SetHandle& setRawDxfHandle) {
    using namespace detail_view_style_fields;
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
                mark(Detail_DocVersion);
                if (!setRawDxfInteger(group,
                        style.m_modelDoc.m_modelDocClassVersion)) return false;
                break;
            case 3:
                mark(Detail_DocDescription);
                if (!setRawDxfString(group, style.m_modelDoc.m_description)) return false;
                break;
            case 290:
                mark(Detail_DocModified);
                if (!setRawDxfInteger(group,
                        style.m_modelDoc.m_modifiedForRecompute ? 1 : 0)) return false;
                break;
            case 300:
                mark(Detail_DocDisplayName);
                if (!setRawDxfString(group, style.m_modelDoc.m_displayName)) return false;
                break;
            case 90:
                mark(Detail_DocFlags);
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
            mark(Detail_ClassVersion);
            if (!setRawDxfInteger(group, style.m_classVersion)) return false;
            break;
        case 340:
            if (currentGroup == 1) {
                const bool first = handleCount++ == 0;
                mark(first ? Detail_IdentifierStyle : Detail_ArrowSymbol);
                const std::uint32_t value = first
                    ? style.m_identifierStyleHandle : style.m_arrowSymbolHandle;
                if (!setRawDxfHandle(group, value)) return false;
            } else if (currentGroup == 2) {
                mark(Detail_BoundaryLineType);
                if (!setRawDxfHandle(group, style.m_boundaryLineTypeHandle)) return false;
            } else if (currentGroup == 3) {
                mark(Detail_ViewLabelTextStyle);
                if (!setRawDxfHandle(group, style.m_viewLabelTextStyleHandle)) return false;
            } else if (currentGroup == 4) {
                const bool first = handleCount++ == 0;
                mark(first ? Detail_ConnectionLineType : Detail_BorderLineType);
                const std::uint32_t value = first
                    ? style.m_connectionLineTypeHandle : style.m_borderLineTypeHandle;
                if (!setRawDxfHandle(group, value)) return false;
            }
            break;
        case 62:
            if (currentGroup == 1) {
                const bool first = colorCount++ == 0;
                mark(first ? Detail_IdentifierColor : Detail_ArrowColor);
                const std::size_t colorIndex = first ? 0u : 1u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_identifierColor : style.m_arrowSymbolColor);
                if (!setRawDxfInteger(group, value)) return false;
            } else if (currentGroup == 2) {
                mark(Detail_BoundaryLineColor);
                if (!setRawDxfInteger(group, viewStyleDxfAciValue(
                        style.m_colorCmc[2], style.m_boundaryLineColor))) return false;
            } else if (currentGroup == 3) {
                mark(Detail_ViewLabelTextColor);
                if (!setRawDxfInteger(group, viewStyleDxfAciValue(
                        style.m_colorCmc[3], style.m_viewLabelTextColor))) return false;
            } else if (currentGroup == 4) {
                const bool first = colorCount++ == 0;
                mark(first ? Detail_ConnectionLineColor : Detail_BorderLineColor);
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
                mark(occurrence == 0 ? Detail_IdentifierHeight
                    : occurrence == 1 ? Detail_ArrowSize : Detail_IdentifierOffset);
                const double value = occurrence == 0
                    ? style.m_identifierHeight
                    : occurrence == 1 ? style.m_arrowSymbolSize
                                      : style.m_identifierOffset;
                if (!setRawDxfDouble(group, value)) return false;
            } else if (currentGroup == 3) {
                const bool first = doubleCount++ == 0;
                mark(first ? Detail_ViewLabelTextHeight : Detail_ViewLabelOffset);
                const double value = first
                    ? style.m_viewLabelTextHeight : style.m_viewLabelOffset;
                if (!setRawDxfDouble(group, value)) return false;
            }
            break;
        case 90:
            if (currentGroup == 0 || currentGroup == -1) {
                mark(Detail_Flags);
                if (!setRawDxfUnsigned(group, style.m_flags)) return false;
            } else if (currentGroup == 2) {
                mark(Detail_BoundaryLineWeight);
                if (!setRawDxfInteger(group, style.m_boundaryLineWeight)) return false;
            } else if (currentGroup == 3) {
                const bool first = longCount++ == 0;
                mark(first ? Detail_ViewLabelAttachment : Detail_ViewLabelAlignment);
                const std::uint32_t value = first
                    ? style.m_viewLabelAttachment : style.m_viewLabelAlignment;
                if (!setRawDxfUnsigned(group, value)) return false;
            } else if (currentGroup == 4) {
                const bool first = longCount++ == 0;
                mark(first ? Detail_ConnectionLineWeight : Detail_BorderLineWeight);
                const std::int32_t value = first
                    ? style.m_connectionLineWeight : style.m_borderLineWeight;
                if (!setRawDxfInteger(group, value)) return false;
            }
            break;
        case 280:
            if (currentGroup == 1) {
                mark(Detail_IdentifierPlacement);
                if (!setRawDxfInteger(group, style.m_identifierPlacement)) return false;
            } else if (currentGroup == 4) {
                mark(Detail_ModelEdge);
                if (!setRawDxfInteger(group, style.m_modelEdge)) return false;
            }
            break;
        case 300:
            if (currentGroup == 1) {
                mark(Detail_IdentifierExclude);
                if (!setRawDxfString(group, style.m_identifierExcludeCharacters)) return false;
            } else if (currentGroup == 3) {
                mark(Detail_ViewLabelPattern);
                if (!setRawDxfString(group, style.m_viewLabelPattern)) return false;
            }
            break;
        default:
            break;
        }
    }
    if (!sawDetailSubclass)
        return false;
    return true;
}

template<typename Missing, typename HandleText>
bool insertDetailIdentifierGroups(DRW_RawDxfObject& raw,
        const DRW_DetailViewStyle& style, const Missing& missing,
        const HandleText& handleText, bool insertIdentifierStyle,
        bool insertArrowSymbol, bool insertIdentifierColor, bool insertArrowColor,
        bool insertIdentifierHeight, bool insertArrowSize,
        bool insertIdentifierOffset) {
    using namespace detail_view_style_fields;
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
        if (missing(Detail_IdentifierStyle) && !insertIdentifierStyle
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
        if (missing(Detail_IdentifierColor) && !insertIdentifierColor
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
        const DetailField field = occurrence == 0 ? Detail_IdentifierHeight
            : occurrence == 1 ? Detail_ArrowSize : Detail_IdentifierOffset;
        if (missing(field)) {
            const double value = occurrence == 0
                ? style.m_identifierHeight
                : occurrence == 1 ? style.m_arrowSymbolSize
                                  : style.m_identifierOffset;
            if (!insertGroup1Double(value))
                return false;
        }
    }
    return true;
}

template<typename Missing, typename SignedLong, typename DecimalText>
bool insertDetailLabelMeasurements(DRW_RawDxfObject& raw,
        const DRW_DetailViewStyle& style, const Missing& missing,
        const SignedLong& signedDxfLong, const DecimalText& decimalText,
        bool insertViewLabelOffset, bool insertViewLabelTextHeight,
        bool insertViewLabelAlignment, bool insertViewLabelAttachment) {
    using namespace detail_view_style_fields;
    const int lastMissingGroup3Double = insertViewLabelOffset ? 1
        : insertViewLabelTextHeight ? 0 : -1;
    for (int occurrence = 0; occurrence <= lastMissingGroup3Double;
         ++occurrence) {
        const DetailField field = occurrence == 0
            ? Detail_ViewLabelTextHeight : Detail_ViewLabelOffset;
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
            ? Detail_ViewLabelAttachment : Detail_ViewLabelAlignment;
        if (missing(field)) {
            const std::uint32_t unsignedValue = occurrence == 0
                ? style.m_viewLabelAttachment : style.m_viewLabelAlignment;
            const std::int32_t value = signedDxfLong(unsignedValue);
            if (!insertRawDxfGroup(raw, "AcDbDetailViewStyle", 3,
                    DRW_Variant(90, value), decimalText(value)))
                return false;
        }
    }
    return true;
}

template<typename Missing, typename HandleText>
bool insertDetailConnectionGroups(DRW_RawDxfObject& raw,
        const DRW_DetailViewStyle& style, const Missing& missing,
        const HandleText& handleText, bool insertConnectionLineType,
        bool insertBorderLineType, bool insertConnectionLineColor,
        bool insertBorderLineColor, bool insertConnectionLineWeight,
        bool insertBorderLineWeight) {
    using namespace detail_view_style_fields;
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
        if (missing(Detail_ConnectionLineType) && !insertConnectionLineType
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
        if (missing(Detail_ConnectionLineColor) && !insertConnectionLineColor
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
            ? Detail_ConnectionLineWeight : Detail_BorderLineWeight;
        if (missing(field)) {
            const std::int32_t value = occurrence == 0
                ? style.m_connectionLineWeight : style.m_borderLineWeight;
            const UTF8STRING lexeme = std::to_string(value);
            if (!insertRawDxfGroup(raw, "AcDbDetailViewStyle", 4,
                    DRW_Variant(90, value), lexeme))
                return false;
        }
    }
    return true;
}

template<typename HandleText>
bool insertDetailBoundaryGroups(DRW_RawDxfObject& raw,
        const DRW_DetailViewStyle& style, const HandleText& handleText,
        bool insertBoundaryLineColor, bool insertBoundaryLineWeight,
        bool insertBoundaryLineType) {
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

    using namespace detail_view_style_fields;
    std::array<bool, Detail_DetailFieldCount> seen{};
    if (!overlayExistingDetailViewStyleGroups(raw, style, seen,
            setRawDxfInteger, setRawDxfUnsigned, setRawDxfDouble,
            setRawDxfString, setRawDxfHandle))
        return false;
    const DRW_DetailViewStyle defaults;
    const auto missing = [&seen](DetailField field) {
        return !seen[static_cast<std::size_t>(field)];
    };
    const bool insertDocVersion = missing(Detail_DocVersion)
        && style.m_modelDoc.m_modelDocClassVersion
            != defaults.m_modelDoc.m_modelDocClassVersion;
    const bool insertDocDescription = missing(Detail_DocDescription)
        && style.m_modelDoc.m_description
            != defaults.m_modelDoc.m_description;
    const bool insertDocModified = missing(Detail_DocModified)
        && style.m_modelDoc.m_modifiedForRecompute
            != defaults.m_modelDoc.m_modifiedForRecompute;
    const bool insertDocDisplayName = missing(Detail_DocDisplayName)
        && style.m_modelDoc.m_displayName
            != defaults.m_modelDoc.m_displayName;
    const bool insertDocFlags = missing(Detail_DocFlags)
        && style.m_modelDoc.m_viewStyleFlags
            != defaults.m_modelDoc.m_viewStyleFlags;
    const bool insertClassVersion = missing(Detail_ClassVersion)
        && style.m_classVersion != defaults.m_classVersion;
    const bool insertFlags = missing(Detail_Flags)
        && style.m_flags != defaults.m_flags;
    const bool insertIdentifierExclude = missing(Detail_IdentifierExclude)
        && style.m_identifierExcludeCharacters
            != defaults.m_identifierExcludeCharacters;
    const bool insertViewLabelPattern = missing(Detail_ViewLabelPattern)
        && style.m_viewLabelPattern != defaults.m_viewLabelPattern;
    const bool insertViewLabelTextStyle = missing(Detail_ViewLabelTextStyle)
        && style.m_viewLabelTextStyleHandle
            != defaults.m_viewLabelTextStyleHandle;
    const bool insertIdentifierStyle = missing(Detail_IdentifierStyle)
        && style.m_identifierStyleHandle != defaults.m_identifierStyleHandle;
    const bool insertArrowSymbol = missing(Detail_ArrowSymbol)
        && style.m_arrowSymbolHandle != defaults.m_arrowSymbolHandle;
    const bool insertIdentifierColor = missing(Detail_IdentifierColor)
        && style.m_identifierColor != defaults.m_identifierColor;
    const bool insertArrowColor = missing(Detail_ArrowColor)
        && style.m_arrowSymbolColor != defaults.m_arrowSymbolColor;
    const bool insertIdentifierHeight = missing(Detail_IdentifierHeight)
        && style.m_identifierHeight != defaults.m_identifierHeight;
    const bool insertArrowSize = missing(Detail_ArrowSize)
        && style.m_arrowSymbolSize != defaults.m_arrowSymbolSize;
    const bool insertIdentifierOffset = missing(Detail_IdentifierOffset)
        && style.m_identifierOffset != defaults.m_identifierOffset;
    const bool insertViewLabelTextHeight = missing(Detail_ViewLabelTextHeight)
        && style.m_viewLabelTextHeight != defaults.m_viewLabelTextHeight;
    const bool insertViewLabelOffset = missing(Detail_ViewLabelOffset)
        && style.m_viewLabelOffset != defaults.m_viewLabelOffset;
    const bool insertViewLabelAttachment = missing(Detail_ViewLabelAttachment)
        && style.m_viewLabelAttachment != defaults.m_viewLabelAttachment;
    const bool insertViewLabelAlignment = missing(Detail_ViewLabelAlignment)
        && style.m_viewLabelAlignment != defaults.m_viewLabelAlignment;
    const bool insertConnectionLineType = missing(Detail_ConnectionLineType)
        && style.m_connectionLineTypeHandle
            != defaults.m_connectionLineTypeHandle;
    const bool insertBorderLineType = missing(Detail_BorderLineType)
        && style.m_borderLineTypeHandle != defaults.m_borderLineTypeHandle;
    const bool insertConnectionLineColor = missing(Detail_ConnectionLineColor)
        && style.m_connectionLineColor != defaults.m_connectionLineColor;
    const bool insertBorderLineColor = missing(Detail_BorderLineColor)
        && style.m_borderLineColor != defaults.m_borderLineColor;
    const bool insertConnectionLineWeight = missing(Detail_ConnectionLineWeight)
        && style.m_connectionLineWeight != defaults.m_connectionLineWeight;
    const bool insertBorderLineWeight = missing(Detail_BorderLineWeight)
        && style.m_borderLineWeight != defaults.m_borderLineWeight;
    const bool insertViewLabelTextColor = missing(Detail_ViewLabelTextColor)
        && style.m_viewLabelTextColor != defaults.m_viewLabelTextColor;
    const bool insertIdentifierPlacement = missing(Detail_IdentifierPlacement)
        && style.m_identifierPlacement != defaults.m_identifierPlacement;
    const bool insertModelEdge = missing(Detail_ModelEdge)
        && style.m_modelEdge != defaults.m_modelEdge;
    const bool insertBoundaryLineType = missing(Detail_BoundaryLineType)
        && style.m_boundaryLineTypeHandle
            != defaults.m_boundaryLineTypeHandle;
    const bool insertBoundaryLineColor = missing(Detail_BoundaryLineColor)
        && style.m_boundaryLineColor != defaults.m_boundaryLineColor;
    const bool insertBoundaryLineWeight = missing(Detail_BoundaryLineWeight)
        && style.m_boundaryLineWeight != defaults.m_boundaryLineWeight;
    if ((missing(Detail_DocVersion) && !insertDocVersion
            && style.m_modelDoc.m_modelDocClassVersion
                != defaults.m_modelDoc.m_modelDocClassVersion)
        || (missing(Detail_DocDescription) && !insertDocDescription
            && style.m_modelDoc.m_description != defaults.m_modelDoc.m_description)
        || (missing(Detail_DocModified) && !insertDocModified
            && style.m_modelDoc.m_modifiedForRecompute
                != defaults.m_modelDoc.m_modifiedForRecompute)
        || (missing(Detail_DocDisplayName) && !insertDocDisplayName
            && style.m_modelDoc.m_displayName != defaults.m_modelDoc.m_displayName)
        || (missing(Detail_DocFlags) && !insertDocFlags
            && style.m_modelDoc.m_viewStyleFlags
                != defaults.m_modelDoc.m_viewStyleFlags)
        || (missing(Detail_ClassVersion) && !insertClassVersion
            && style.m_classVersion != defaults.m_classVersion)
        || (missing(Detail_Flags) && !insertFlags
            && style.m_flags != defaults.m_flags)
        || (missing(Detail_IdentifierStyle) && !insertIdentifierStyle
            && style.m_identifierStyleHandle != defaults.m_identifierStyleHandle)
        || (missing(Detail_ArrowSymbol) && !insertArrowSymbol
            && style.m_arrowSymbolHandle != defaults.m_arrowSymbolHandle)
        || (missing(Detail_BoundaryLineType) && !insertBoundaryLineType
            && style.m_boundaryLineTypeHandle != defaults.m_boundaryLineTypeHandle)
        || (missing(Detail_ViewLabelTextStyle) && !insertViewLabelTextStyle
            && style.m_viewLabelTextStyleHandle != defaults.m_viewLabelTextStyleHandle)
        || (missing(Detail_ConnectionLineType) && !insertConnectionLineType
            && style.m_connectionLineTypeHandle != defaults.m_connectionLineTypeHandle)
        || (missing(Detail_BorderLineType) && !insertBorderLineType
            && style.m_borderLineTypeHandle != defaults.m_borderLineTypeHandle)
        || (missing(Detail_IdentifierColor) && !insertIdentifierColor
            && style.m_identifierColor != defaults.m_identifierColor)
        || (missing(Detail_ArrowColor) && !insertArrowColor
            && style.m_arrowSymbolColor != defaults.m_arrowSymbolColor)
        || (missing(Detail_BoundaryLineColor) && !insertBoundaryLineColor
            && style.m_boundaryLineColor != defaults.m_boundaryLineColor)
        || (missing(Detail_ViewLabelTextColor) && !insertViewLabelTextColor
            && style.m_viewLabelTextColor != defaults.m_viewLabelTextColor)
        || (missing(Detail_ConnectionLineColor) && !insertConnectionLineColor
            && style.m_connectionLineColor != defaults.m_connectionLineColor)
        || (missing(Detail_BorderLineColor) && !insertBorderLineColor
            && style.m_borderLineColor != defaults.m_borderLineColor)
        || (missing(Detail_IdentifierHeight) && !insertIdentifierHeight
            && style.m_identifierHeight != defaults.m_identifierHeight)
        || (missing(Detail_ArrowSize) && !insertArrowSize
            && style.m_arrowSymbolSize != defaults.m_arrowSymbolSize)
        || (missing(Detail_IdentifierOffset) && !insertIdentifierOffset
            && style.m_identifierOffset != defaults.m_identifierOffset)
        || (missing(Detail_ViewLabelTextHeight) && !insertViewLabelTextHeight
            && style.m_viewLabelTextHeight != defaults.m_viewLabelTextHeight)
        || (missing(Detail_ViewLabelOffset) && !insertViewLabelOffset
            && style.m_viewLabelOffset != defaults.m_viewLabelOffset)
        || (missing(Detail_BoundaryLineWeight) && !insertBoundaryLineWeight
            && style.m_boundaryLineWeight != defaults.m_boundaryLineWeight)
        || (missing(Detail_ViewLabelAttachment) && !insertViewLabelAttachment
            && style.m_viewLabelAttachment != defaults.m_viewLabelAttachment)
        || (missing(Detail_ViewLabelAlignment) && !insertViewLabelAlignment
            && style.m_viewLabelAlignment != defaults.m_viewLabelAlignment)
        || (missing(Detail_ConnectionLineWeight) && !insertConnectionLineWeight
            && style.m_connectionLineWeight != defaults.m_connectionLineWeight)
        || (missing(Detail_BorderLineWeight) && !insertBorderLineWeight
            && style.m_borderLineWeight != defaults.m_borderLineWeight)
        || (missing(Detail_IdentifierPlacement) && !insertIdentifierPlacement
            && style.m_identifierPlacement != defaults.m_identifierPlacement)
        || (missing(Detail_ModelEdge) && !insertModelEdge
            && style.m_modelEdge != defaults.m_modelEdge)
        || (missing(Detail_IdentifierExclude) && !insertIdentifierExclude
            && style.m_identifierExcludeCharacters
                != defaults.m_identifierExcludeCharacters)
        || (missing(Detail_ViewLabelPattern) && !insertViewLabelPattern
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
    if (!insertDetailIdentifierGroups(raw, style, missing, handleText,
            insertIdentifierStyle, insertArrowSymbol, insertIdentifierColor,
            insertArrowColor, insertIdentifierHeight, insertArrowSize,
            insertIdentifierOffset))
        return false;
    if (!insertDetailLabelMeasurements(raw, style, missing, signedDxfLong,
            decimalText, insertViewLabelOffset, insertViewLabelTextHeight,
            insertViewLabelAlignment, insertViewLabelAttachment))
        return false;
    if (!insertDetailConnectionGroups(raw, style, missing, handleText,
            insertConnectionLineType, insertBorderLineType,
            insertConnectionLineColor, insertBorderLineColor,
            insertConnectionLineWeight, insertBorderLineWeight))
        return false;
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
    if (!insertDetailBoundaryGroups(raw, style, handleText,
            insertBoundaryLineColor, insertBoundaryLineWeight,
            insertBoundaryLineType))
        return false;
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
}
