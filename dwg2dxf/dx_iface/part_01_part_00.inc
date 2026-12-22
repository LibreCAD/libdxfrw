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

#line 104
namespace {
bool viewStyleCmcProjectsToDxfAci(
        const DRW_DwgCmcColorMetadata& source, int scalar) noexcept {
    if (!source.present) {
        return source.method == 0u && source.flags == 0u
            && source.rawIndex == 0u && source.rgb24 == -1 && !source.hasRgb
            && source.colorName.empty() && source.bookName.empty();
    }
    if (source.rawIndex != 0u || source.flags != 0u || source.hasRgb
        || source.rgb24 != -1 || !source.colorName.empty()
        || !source.bookName.empty())
        return false;
    switch (source.method) {
    case 0xC0u: // ByLayer
        return scalar == 256;
    case 0xC1u: // ByBlock
        return scalar == 0;
    case 0xC3u: // Indexed color
        return scalar >= 1 && scalar <= 255;
    case 0xC8u: // NONE uses DXF's 257 sentinel; DWG's scalar fallback is 256.
        return scalar == 256;
    default:
        return false;
    }
}

int viewStyleDxfAciValue(const DRW_DwgCmcColorMetadata& source,
                         int scalar) noexcept {
    return source.present && source.method == 0xC8u ? 257 : scalar;
}

bool insertRawDxfGroup(DRW_RawDxfObject& raw,
                       const std::string& subclassName,
                       int styleGroup, const DRW_Variant& value,
                       const UTF8STRING& rawLexeme) {
    if (value.code() < 1 || value.code() > 1071
        || value.code() == 71 || value.code() == 100
        || styleGroup < 1 || styleGroup > 4
        || raw.groups.size() > DRW::kMaxDxfApplicationGroupPairs - 2u
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;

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
        if (group.c_str() == subclassName)
            classBegin = index + 1u;
    }
    if (classBegin == raw.groups.size())
        return false;

    std::size_t lastTargetMarker = raw.groups.size();
    std::size_t nextHigherMarker = classEnd;
    for (std::size_t index = classBegin; index < classEnd; ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 71)
            continue;
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const int current = group.i_val();
        if (current == styleGroup)
            lastTargetMarker = index;
        else if (current > styleGroup && nextHigherMarker == classEnd)
            nextHigherMarker = index;
    }

    std::size_t insertAt = nextHigherMarker;
    std::vector<DRW_Variant> inserted;
    std::vector<UTF8STRING> insertedRawValues;
    const bool hasAsciiLexemes = raw.hasRawValues
        && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
            [](const UTF8STRING& text) { return !text.empty(); });
    if (lastTargetMarker != raw.groups.size()) {
        insertAt = classEnd;
        for (std::size_t index = lastTargetMarker + 1u; index < classEnd;
             ++index) {
            if (raw.groups[index].code() == 71) {
                insertAt = index;
                break;
            }
        }
        inserted.push_back(value);
        if (raw.hasRawValues)
            insertedRawValues.emplace_back(
                hasAsciiLexemes ? rawLexeme : UTF8STRING());
    } else {
        inserted.emplace_back(71, static_cast<std::int32_t>(styleGroup));
        inserted.push_back(value);
        if (raw.hasRawValues) {
            insertedRawValues.emplace_back(hasAsciiLexemes
                ? std::to_string(styleGroup) : UTF8STRING());
            insertedRawValues.emplace_back(
                hasAsciiLexemes ? rawLexeme : UTF8STRING());
        }
    }
    const auto position = raw.groups.begin()
        + static_cast<std::ptrdiff_t>(insertAt);
    raw.groups.insert(position, inserted.begin(), inserted.end());
    if (raw.hasRawValues) {
        const auto rawPosition = raw.rawValues.begin()
            + static_cast<std::ptrdiff_t>(insertAt);
        raw.rawValues.insert(rawPosition, insertedRawValues.begin(),
                             insertedRawValues.end());
        if (raw.rawValues.size() != raw.groups.size())
            return false;
    }
    return raw.groups.size() <= DRW::kMaxDxfApplicationGroupPairs;
}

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

UTF8STRING viewStyleHandleText(std::uint32_t value) {
    std::array<char, 9> text{};
    const auto result = std::to_chars(text.data(), text.data() + text.size(), value, 16);
    return result.ec == std::errc{}
        ? UTF8STRING(text.data(), static_cast<std::size_t>(result.ptr - text.data()))
        : UTF8STRING();
}

// Retain the source spelling when the typed value did not change. An updated
// value must also replace its raw lexeme when the source carries one.
struct ViewStyleOverlay {
    DRW_RawDxfObject& raw;
    const char* subclass;
    bool hasDocVersion = false;
    bool hasDescription = false;
    bool hasModified = false;
    bool hasDisplayName = false;
    bool hasDocFlags = false;
    bool hasClassVersion = false;
    bool hasFlags = false;
    bool hasIdentifierExclude = false;
    bool hasViewLabelPattern = false;
    bool hasLabelStyle = false;
    bool hasLabelColor = false;
    bool hasLabelHeight = false;
    bool hasLabelOffset = false;
    bool hasLabelAttachment = false;
    bool hasLabelAlignment = false;

    std::size_t index(const DRW_Variant& group) const {
        return static_cast<std::size_t>(&group - raw.groups.data());
    }

    bool setInteger(DRW_Variant& group, std::int64_t value) const {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const bool changed = group.i_val() != value;
        if (!assignRawDxfInteger(group, value))
            return false;
        if (changed && raw.hasRawValues)
            raw.rawValues[index(group)] = std::to_string(value);
        return true;
    }

    bool setUnsigned(DRW_Variant& group, std::uint32_t value) const {
        return setInteger(group, signedDxfLong(value));
    }

    bool setDouble(DRW_Variant& group, double value) const {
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
            raw.rawValues[index(group)].assign(text.data(), encoded.ptr);
        }
        return true;
    }

    bool setString(DRW_Variant& group, const UTF8STRING& value) const {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const bool changed = value != group.c_str();
        if (!assignRawDxfString(group, value))
            return false;
        if (changed && raw.hasRawValues)
            raw.rawValues[index(group)] = value;
        return true;
    }

    bool setHandle(DRW_Variant& group, std::uint32_t value) const {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const char* begin = group.c_str();
        const char* end = begin + std::char_traits<char>::length(begin);
        std::uint32_t previous = 0;
        const auto parsed = std::from_chars(begin, end, previous, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            return false;
        const UTF8STRING replacement = viewStyleHandleText(value);
        if (replacement.empty() || !assignRawDxfString(group, replacement))
            return false;
        if (previous != value && raw.hasRawValues)
            raw.rawValues[index(group)] = replacement;
        return true;
    }

    bool updateModelDoc(DRW_Variant& group, const DRW_ModelDocViewStyle& doc) {
        switch (group.code()) {
        case 70:
            hasDocVersion = true;
            return setInteger(group, doc.m_modelDocClassVersion);
        case 3:
            hasDescription = true;
            return setString(group, doc.m_description);
        case 290:
            hasModified = true;
            return setInteger(group, doc.m_modifiedForRecompute ? 1 : 0);
        case 300:
            hasDisplayName = true;
            return setString(group, doc.m_displayName);
        case 90:
            hasDocFlags = true;
            return setUnsigned(group, doc.m_viewStyleFlags);
        default:
            return true;
        }
    }

    template<typename Style>
    bool updateLabel(DRW_Variant& group, const Style& style, std::size_t colorIndex,
                     std::size_t& doubleCount, std::size_t& longCount) {
        switch (group.code()) {
        case 340:
            hasLabelStyle = true;
            return setHandle(group, style.m_viewLabelTextStyleHandle);
        case 62:
            hasLabelColor = true;
            return setInteger(group, viewStyleDxfAciValue(
                style.m_colorCmc[colorIndex], style.m_viewLabelTextColor));
        case 40:
            if (doubleCount++ == 0) {
                hasLabelHeight = true;
                return setDouble(group, style.m_viewLabelTextHeight);
            }
            hasLabelOffset = true;
            return setDouble(group, style.m_viewLabelOffset);
        case 90:
            if (longCount++ == 0) {
                hasLabelAttachment = true;
                return setUnsigned(group, style.m_viewLabelAttachment);
            }
            hasLabelAlignment = true;
            return setUnsigned(group, style.m_viewLabelAlignment);
        case 300:
            hasViewLabelPattern = true;
            return setString(group, style.m_viewLabelPattern);
        default:
            return true;
        }
    }

    template<typename T>
    struct Field {
        bool seen;
        T value;
        T defaultValue;
    };

    // A repeated DXF code identifies fields by position. Add missing values
    // through the last non-default edit, including any earlier placeholders.
    template<typename T, typename Emit>
    static bool insertMissing(std::initializer_list<Field<T>> fields, Emit emit) {
        auto end = fields.begin();
        for (auto it = fields.begin(); it != fields.end(); ++it) {
            if (!it->seen && it->value != it->defaultValue)
                end = it + 1;
        }
        for (auto it = fields.begin(); it != end; ++it) {
            if (!it->seen && !emit(it->value, static_cast<std::size_t>(it - fields.begin())))
                return false;
        }
        return true;
    }

    bool insertHandles(int group, std::initializer_list<Field<std::uint32_t>> fields) const {
        return insertMissing(fields, [this, group](std::uint32_t value, std::size_t) {
            // A null handle can stand in for an earlier defaulted field.
            const auto text = viewStyleHandleText(value);
            return !text.empty()
                && insertRawDxfGroup(raw, subclass, group, DRW_Variant(340, text), text);
        });
    }

    template<typename Style>
    bool insertColors(int group, const Style& style, std::size_t firstColor,
                      std::initializer_list<Field<int>> fields) const {
        if (firstColor > style.m_colorCmc.size()
            || fields.size() > style.m_colorCmc.size() - firstColor)
            return false;
        return insertMissing(fields, [&](int scalar, std::size_t index) {
            const int color = viewStyleDxfAciValue(style.m_colorCmc[firstColor + index], scalar);
            return color >= std::numeric_limits<std::int16_t>::min()
                && color <= std::numeric_limits<std::int16_t>::max()
                && insertRawDxfGroup(raw, subclass, group, DRW_Variant(62, color),
                                     std::to_string(color));
        });
    }

    bool insertDoubles(int group, std::initializer_list<Field<double>> fields) const {
        return insertMissing(fields, [this, group](double value, std::size_t) {
            if (!std::isfinite(value))
                return false;
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value,
                std::chars_format::general, std::numeric_limits<double>::max_digits10);
            return encoded.ec == std::errc{}
                && insertRawDxfGroup(raw, subclass, group, DRW_Variant(40, value),
                                     UTF8STRING(text.data(), encoded.ptr));
        });
    }

    bool insertIntegers(int group, int code,
                        std::initializer_list<Field<std::int32_t>> fields) const {
        return insertMissing(fields, [this, group, code](std::int32_t value, std::size_t) {
            return insertRawDxfGroup(raw, subclass, group, DRW_Variant(code, value),
                                     std::to_string(value));
        });
    }

    template<typename Style>
    bool insertLabelStyle(const Style& style, const Style& defaults,
                          std::size_t colorIndex) const {
        return insertHandles(3, {
                {hasLabelStyle, style.m_viewLabelTextStyleHandle,
                    defaults.m_viewLabelTextStyleHandle}})
            && insertColors(3, style, colorIndex, {
                {hasLabelColor, style.m_viewLabelTextColor, defaults.m_viewLabelTextColor}});
    }

    template<typename Style>
    bool insertLabelMeasurements(const Style& style, const Style& defaults) const {
        return insertDoubles(3, {
                {hasLabelHeight, style.m_viewLabelTextHeight, defaults.m_viewLabelTextHeight},
                {hasLabelOffset, style.m_viewLabelOffset, defaults.m_viewLabelOffset}})
            && insertIntegers(3, 90, {
                {hasLabelAttachment, signedDxfLong(style.m_viewLabelAttachment),
                    signedDxfLong(defaults.m_viewLabelAttachment)},
                {hasLabelAlignment, signedDxfLong(style.m_viewLabelAlignment),
                    signedDxfLong(defaults.m_viewLabelAlignment)}});
    }

    template<typename Style>
    bool insertMissingHeader(const Style& style, const Style& defaults) const {
        const auto& doc = style.m_modelDoc;
        const auto& base = defaults.m_modelDoc;
        if (!hasDocVersion && doc.m_modelDocClassVersion != base.m_modelDocClassVersion
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(70, static_cast<std::int32_t>(doc.m_modelDocClassVersion)),
                std::to_string(doc.m_modelDocClassVersion)))
            return false;
        if (!hasDescription && doc.m_description != base.m_description
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(3, doc.m_description), doc.m_description))
            return false;
        if (!hasModified && doc.m_modifiedForRecompute != base.m_modifiedForRecompute
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(290, doc.m_modifiedForRecompute ? 1 : 0),
                doc.m_modifiedForRecompute ? "1" : "0"))
            return false;
        if (!hasDisplayName && doc.m_displayName != base.m_displayName
            && !insertRawModelDocViewStyleGroup(raw,
                DRW_Variant(300, doc.m_displayName), doc.m_displayName))
            return false;
        if (!hasDocFlags && doc.m_viewStyleFlags != base.m_viewStyleFlags) {
            const auto flags = signedDxfLong(doc.m_viewStyleFlags);
            if (!insertRawModelDocViewStyleGroup(raw,
                    DRW_Variant(90, flags), std::to_string(flags)))
                return false;
        }
        if (!hasClassVersion && style.m_classVersion != defaults.m_classVersion
            && (style.m_classVersion > std::numeric_limits<std::int16_t>::max()
                || !insertRawViewStyleHeaderGroup(raw, subclass,
                    DRW_Variant(70, static_cast<std::int32_t>(style.m_classVersion)),
                    std::to_string(style.m_classVersion))))
            return false;
        if (!hasFlags && style.m_flags != defaults.m_flags) {
            const auto flags = signedDxfLong(style.m_flags);
            if (!insertRawViewStyleHeaderGroup(raw, subclass,
                    DRW_Variant(90, flags), std::to_string(flags)))
                return false;
        }
        if (!hasIdentifierExclude
            && style.m_identifierExcludeCharacters != defaults.m_identifierExcludeCharacters
            && !insertRawDxfTextGroup(raw, subclass, 1, style.m_identifierExcludeCharacters))
            return false;
        return hasViewLabelPattern || style.m_viewLabelPattern == defaults.m_viewLabelPattern
            || insertRawDxfTextGroup(raw, subclass, 3, style.m_viewLabelPattern);
    }
};

namespace detail_view_style_fields {
    enum DetailField : std::size_t {
        Detail_IdentifierStyle, Detail_ArrowSymbol, Detail_BoundaryLineType,
        Detail_ConnectionLineType, Detail_BorderLineType,
        Detail_IdentifierColor, Detail_ArrowColor, Detail_BoundaryLineColor,
        Detail_ConnectionLineColor, Detail_BorderLineColor, Detail_IdentifierHeight, Detail_ArrowSize,
        Detail_IdentifierOffset,
        Detail_BoundaryLineWeight,
        Detail_ConnectionLineWeight, Detail_BorderLineWeight, Detail_IdentifierPlacement,
        Detail_ModelEdge, Detail_DetailFieldCount
    };
} // namespace detail_view_style_fields

bool overlayExistingDetailViewStyleGroups(
        DRW_RawDxfObject& raw, const DRW_DetailViewStyle& style,
        std::array<bool, detail_view_style_fields::Detail_DetailFieldCount>& seen,
        ViewStyleOverlay& overlay) {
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
            if (!overlay.updateModelDoc(group, style.m_modelDoc))
                return false;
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
        if (currentGroup == 3 && code != 70) {
            if (!overlay.updateLabel(group, style, 3u, doubleCount, longCount))
                return false;
            continue;
        }
        switch (code) {
        case 70:
            overlay.hasClassVersion = true;
            if (!overlay.setInteger(group, style.m_classVersion)) return false;
            break;
        case 340:
            if (currentGroup == 1) {
                const bool first = handleCount++ == 0;
                mark(first ? Detail_IdentifierStyle : Detail_ArrowSymbol);
                const std::uint32_t value = first
                    ? style.m_identifierStyleHandle : style.m_arrowSymbolHandle;
                if (!overlay.setHandle(group, value)) return false;
            } else if (currentGroup == 2) {
                mark(Detail_BoundaryLineType);
                if (!overlay.setHandle(group, style.m_boundaryLineTypeHandle)) return false;
            } else if (currentGroup == 4) {
                const bool first = handleCount++ == 0;
                mark(first ? Detail_ConnectionLineType : Detail_BorderLineType);
                const std::uint32_t value = first
                    ? style.m_connectionLineTypeHandle : style.m_borderLineTypeHandle;
                if (!overlay.setHandle(group, value)) return false;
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
                if (!overlay.setInteger(group, value)) return false;
            } else if (currentGroup == 2) {
                mark(Detail_BoundaryLineColor);
                if (!overlay.setInteger(group, viewStyleDxfAciValue(
                        style.m_colorCmc[2], style.m_boundaryLineColor))) return false;
            } else if (currentGroup == 4) {
                const bool first = colorCount++ == 0;
                mark(first ? Detail_ConnectionLineColor : Detail_BorderLineColor);
                const std::size_t colorIndex = first ? 4u : 5u;
                const int value = viewStyleDxfAciValue(
                    style.m_colorCmc[colorIndex], first
                    ? style.m_connectionLineColor : style.m_borderLineColor);
                if (!overlay.setInteger(group, value)) return false;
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
                if (!overlay.setDouble(group, value)) return false;
            }
            break;
        case 90:
            if (currentGroup == 0 || currentGroup == -1) {
                overlay.hasFlags = true;
                if (!overlay.setUnsigned(group, style.m_flags)) return false;
            } else if (currentGroup == 2) {
                mark(Detail_BoundaryLineWeight);
                if (!overlay.setInteger(group, style.m_boundaryLineWeight)) return false;
            } else if (currentGroup == 4) {
                const bool first = longCount++ == 0;
                mark(first ? Detail_ConnectionLineWeight : Detail_BorderLineWeight);
                const std::int32_t value = first
                    ? style.m_connectionLineWeight : style.m_borderLineWeight;
                if (!overlay.setInteger(group, value)) return false;
            }
            break;
        case 280:
            if (currentGroup == 1) {
                mark(Detail_IdentifierPlacement);
                if (!overlay.setInteger(group, style.m_identifierPlacement)) return false;
            } else if (currentGroup == 4) {
                mark(Detail_ModelEdge);
                if (!overlay.setInteger(group, style.m_modelEdge)) return false;
            }
            break;
        case 300:
            if (currentGroup == 1) {
                overlay.hasIdentifierExclude = true;
                if (!overlay.setString(group, style.m_identifierExcludeCharacters)) return false;
            }
            break;
        default:
            break;
        }
    }
    return sawDetailSubclass;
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

    ViewStyleOverlay overlay{raw, "AcDbDetailViewStyle"};
    using namespace detail_view_style_fields;
    std::array<bool, Detail_DetailFieldCount> seen{};
    if (!overlayExistingDetailViewStyleGroups(raw, style, seen, overlay))
        return false;
    const DRW_DetailViewStyle defaults;
    return overlay.insertMissingHeader(style, defaults)
        && overlay.insertHandles(1, {
            {seen[Detail_IdentifierStyle], style.m_identifierStyleHandle,
                defaults.m_identifierStyleHandle},
            {seen[Detail_ArrowSymbol], style.m_arrowSymbolHandle, defaults.m_arrowSymbolHandle}})
        && overlay.insertColors(1, style, 0, {
            {seen[Detail_IdentifierColor], style.m_identifierColor, defaults.m_identifierColor},
            {seen[Detail_ArrowColor], style.m_arrowSymbolColor, defaults.m_arrowSymbolColor}})
        && overlay.insertDoubles(1, {
            {seen[Detail_IdentifierHeight], style.m_identifierHeight, defaults.m_identifierHeight},
            {seen[Detail_ArrowSize], style.m_arrowSymbolSize, defaults.m_arrowSymbolSize},
            {seen[Detail_IdentifierOffset], style.m_identifierOffset,
                defaults.m_identifierOffset}})
        && overlay.insertLabelMeasurements(style, defaults)
        && overlay.insertHandles(4, {
            {seen[Detail_ConnectionLineType], style.m_connectionLineTypeHandle,
                defaults.m_connectionLineTypeHandle},
            {seen[Detail_BorderLineType], style.m_borderLineTypeHandle,
                defaults.m_borderLineTypeHandle}})
        && overlay.insertColors(4, style, 4, {
            {seen[Detail_ConnectionLineColor], style.m_connectionLineColor,
                defaults.m_connectionLineColor},
            {seen[Detail_BorderLineColor], style.m_borderLineColor, defaults.m_borderLineColor}})
        && overlay.insertIntegers(4, 90, {
            {seen[Detail_ConnectionLineWeight], style.m_connectionLineWeight,
                defaults.m_connectionLineWeight},
            {seen[Detail_BorderLineWeight], style.m_borderLineWeight,
                defaults.m_borderLineWeight}})
        && overlay.insertLabelStyle(style, defaults, 3)
        && overlay.insertIntegers(1, 280, {
            {seen[Detail_IdentifierPlacement], style.m_identifierPlacement,
                defaults.m_identifierPlacement}})
        && overlay.insertIntegers(4, 280, {
            {seen[Detail_ModelEdge], style.m_modelEdge, defaults.m_modelEdge}})
        && overlay.insertColors(2, style, 2, {
            {seen[Detail_BoundaryLineColor], style.m_boundaryLineColor,
                defaults.m_boundaryLineColor}})
        && overlay.insertIntegers(2, 90, {
            {seen[Detail_BoundaryLineWeight], style.m_boundaryLineWeight,
                defaults.m_boundaryLineWeight}})
        && overlay.insertHandles(2, {
            {seen[Detail_BoundaryLineType], style.m_boundaryLineTypeHandle,
                defaults.m_boundaryLineTypeHandle}});
}

enum SectionField : std::size_t {
    IdentifierStyle, ArrowStart, ArrowEnd,
    PlaneLineType, BendLineType,
    IdentifierColor, ArrowColor, PlaneLineColor, BendLineColor,
    HatchColor, HatchBackgroundColor,
    IdentifierHeight, ArrowSize, ArrowExtension, IdentifierOffset,
    BendLineLength, EndLineOvershoot, EndLineLength,
    HatchScale, HatchAngles,
    IdentifierPosition, ArrowPosition, PlaneLineWeight, BendLineWeight,
    HatchTransparency,
    UnknownB1, UnknownB2,
    HatchPattern, SectionFieldCount
};
}
