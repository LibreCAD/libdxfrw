

namespace {
bool rawTableStylePayloadMatches(dx_data& data,
        const DRW_RawDxfObject& raw, const DRW_TableStyle& typed) {
    const bool canOverlay = tableStyleCoreFieldsCanOverlay(raw, typed);
    const bool rawOnly = tableStyleCoreFieldsAreRawOnly(raw, typed);
    if (!canOverlay && !rawOnly)
        return false;
    struct RawCmcProjection {
        int rgb{-1};
        std::string name;
        std::string bookName;
        bool sawName{false};
        bool sawBookName{false};
    };
    struct RawBorderProjection {
        int lineWeight{0};
        int visible{0};
        int color{0};
        RawCmcProjection colorCmc;
    };
    struct RawRowProjection {
        std::string textStyleName;
        double textHeight{0.0};
        int textAlignment{0};
        int textColor{0};
        int fillColor{0};
        bool hasBackgroundColor{false};
        int valueDataType{0};
        int valueUnitType{0};
        RawCmcProjection textColorCmc;
        RawCmcProjection fillColorCmc;
        std::array<RawBorderProjection, 6> borders{};
        bool sawTextStyleName{false};
        bool sawTextHeight{false};
        bool sawTextAlignment{false};
        bool sawTextColor{false};
        bool sawFillColor{false};
        bool sawBackground{false};
        bool sawDataType{false};
        bool sawUnitType{false};
        std::array<bool, 6> sawLineWeight{};
        std::array<bool, 6> sawVisibility{};
        std::array<bool, 6> sawBorderColor{};
    };
    enum class ColorTarget : std::uint8_t {
        None,
        Text,
        Fill,
        Border
    };
    const auto readInteger = [](const DRW_Variant& group, int& value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        value = group.i_val();
        return true;
    };
    const auto readDouble = [](const DRW_Variant& group, double& value) {
        if (group.type() != DRW_Variant::DOUBLE
            || !std::isfinite(group.d_val()))
            return false;
        value = group.d_val();
        return true;
    };
    std::vector<RawRowProjection> rows;
    std::size_t descriptionCount = 0;
    bool sawBody = false;
    bool sawHeader = false;
    bool nestedProjectionValid = true;
    int currentRow = -1;
    ColorTarget colorTarget = ColorTarget::None;
    RawCmcProjection* currentCmc = nullptr;

    for (const DRW_Variant& group : raw.groups) {
        const int code = group.code();
        if (isDxfHandleCode(code) && code != 5 && code != 330)
            return false;
        if (code != 420 && code != 430 && code != 431) {
            colorTarget = ColorTarget::None;
            currentCmc = nullptr;
        }
        if (code == 3) {
            if (!tableStyleDescriptionMatchesRaw(
                    group, typed,
                    /*allowEditedDescription=*/true)
                || ++descriptionCount != 1u)
                return false;
            sawBody = true;
        } else if (code == 70 || code == 71 || code == 40
                   || code == 41) {
            sawBody = true;
        } else if (code == 281) {
            sawHeader = true;
            sawBody = true;
        } else if (code == 7 && sawBody && sawHeader) {
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr || rows.size() >= 3u) {
                nestedProjectionValid = false;
                currentRow = -1;
                continue;
            }
            const std::string key = layoutSymbolKey(group.c_str());
            if (key.empty()
                || std::count_if(data.textStyles.begin(),
                                 data.textStyles.end(),
                    [&key](const DRW_Textstyle& style) {
                        return layoutSymbolKey(style.name) == key;
                    }) != 1)
                return false;
            RawRowProjection row;
            row.textStyleName = group.c_str();
            row.sawTextStyleName = true;
            if (currentRow >= 0
                && (!rows[static_cast<std::size_t>(currentRow)].sawTextHeight
                    || !rows[static_cast<std::size_t>(currentRow)].sawTextAlignment
                    || !rows[static_cast<std::size_t>(currentRow)].sawTextColor
                    || !rows[static_cast<std::size_t>(currentRow)].sawFillColor
                    || !rows[static_cast<std::size_t>(currentRow)].sawBackground
                    || (rows[static_cast<std::size_t>(currentRow)].sawDataType
                        != rows[static_cast<std::size_t>(currentRow)].sawUnitType)))
                nestedProjectionValid = false;
            rows.push_back(std::move(row));
            currentRow = static_cast<int>(rows.size() - 1u);
            colorTarget = ColorTarget::None;
        } else if (currentRow >= 0) {
            RawRowProjection& row = rows[static_cast<std::size_t>(currentRow)];
            if (code == 140) {
                if (row.sawTextHeight)
                    nestedProjectionValid = false;
                if (!readDouble(group, row.textHeight))
                    return false;
                row.sawTextHeight = true;
            } else if (code == 170 || code == 62 || code == 63
                       || code == 283 || code == 90 || code == 91) {
                int value = 0;
                if (!readInteger(group, value))
                    return false;
                if (code == 170) {
                    if (row.sawTextAlignment)
                        nestedProjectionValid = false;
                    row.textAlignment = value;
                    row.sawTextAlignment = true;
                } else if (code == 62) {
                    if (row.sawTextColor)
                        nestedProjectionValid = false;
                    row.textColor = value;
                    row.sawTextColor = true;
                    colorTarget = ColorTarget::Text;
                    currentCmc = &row.textColorCmc;
                } else if (code == 63) {
                    if (row.sawFillColor)
                        nestedProjectionValid = false;
                    row.fillColor = value;
                    row.sawFillColor = true;
                    colorTarget = ColorTarget::Fill;
                    currentCmc = &row.fillColorCmc;
                } else if (code == 283) {
                    if (value != 0 && value != 1)
                        nestedProjectionValid = false;
                    if (row.sawBackground)
                        nestedProjectionValid = false;
                    row.hasBackgroundColor = value != 0;
                    row.sawBackground = true;
                } else if (code == 90) {
                    if (row.sawDataType)
                        nestedProjectionValid = false;
                    row.valueDataType = value;
                    if (!tableStyleValueDataTypeValid(
                            value, raw.m_version))
                        nestedProjectionValid = false;
                    row.sawDataType = true;
                } else {
                    if (row.sawUnitType)
                        nestedProjectionValid = false;
                    row.valueUnitType = value;
                    if (!tableStyleValueUnitTypeValid(
                            value, raw.m_version))
                        nestedProjectionValid = false;
                    row.sawUnitType = true;
                }
            } else if (code == 420 || code == 430 || code == 431) {
                if (currentCmc == nullptr
                    || colorTarget == ColorTarget::None)
                    return false;
                if (code == 420) {
                    if (currentCmc->rgb >= 0)
                        nestedProjectionValid = false;
                    if (!readInteger(group, currentCmc->rgb)
                        || currentCmc->rgb < 0
                        || currentCmc->rgb > 0xFFFFFF)
                        return false;
                } else {
                    if (group.type() != DRW_Variant::STRING
                        || group.c_str() == nullptr)
                        return false;
                    if (code == 430) {
                        if (currentCmc->sawName)
                            nestedProjectionValid = false;
                        currentCmc->name = group.c_str();
                        currentCmc->sawName = true;
                    } else {
                        if (currentCmc->sawBookName)
                            nestedProjectionValid = false;
                        currentCmc->bookName = group.c_str();
                        currentCmc->sawBookName = true;
                    }
                }
            } else if (code >= 274 && code <= 279) {
                const std::size_t index =
                    static_cast<std::size_t>(code - 274);
                if (row.sawLineWeight[index])
                    nestedProjectionValid = false;
                if (!readInteger(group, row.borders[index].lineWeight))
                    return false;
                row.sawLineWeight[index] = true;
            } else if (code >= 284 && code <= 289) {
                const std::size_t index =
                    static_cast<std::size_t>(code - 284);
                int value = 0;
                if (row.sawVisibility[index])
                    nestedProjectionValid = false;
                if (!readInteger(group, value)
                    || (value != 0 && value != 1))
                    nestedProjectionValid = false;
                row.borders[index].visible = value;
                row.sawVisibility[index] = true;
            } else if (code >= 64 && code <= 69) {
                const std::size_t index =
                    static_cast<std::size_t>(code - 64);
                if (row.sawBorderColor[index])
                    nestedProjectionValid = false;
                if (!readInteger(group, row.borders[index].color))
                    return false;
                row.sawBorderColor[index] = true;
                colorTarget = ColorTarget::Border;
                currentCmc = &row.borders[index].colorCmc;
            }
        }
    }
    if (descriptionCount != 1u)
        return false;
    for (const RawRowProjection& row : rows) {
        if (!row.sawTextStyleName || !row.sawTextHeight
            || !row.sawTextAlignment || !row.sawTextColor
            || !row.sawFillColor || !row.sawBackground
            || row.sawDataType != row.sawUnitType)
            nestedProjectionValid = false;
    }
    if (!nestedProjectionValid)
        return typed.m_rowStyles.empty();
    if (rows.size() != typed.m_rowStyles.size())
        return false;
    const auto cmcMatches = [](const RawCmcProjection& rawCmc,
                               const DRW_TableStyleCmcColor& typedCmc) {
        return rawCmc.rgb == typedCmc.m_rgb
            && rawCmc.name == typedCmc.m_name
            && rawCmc.bookName == typedCmc.m_bookName
            && typedCmc.m_method == 0 && typedCmc.m_flags == 0
            && typedCmc.m_reservedIndex == 0;
    };
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const RawRowProjection& rawRow = rows[index];
        const DRW_TableStyleRowStyle& row = typed.m_rowStyles[index];
        const std::string rawTextStyleKey =
            layoutSymbolKey(rawRow.textStyleName);
        const bool textStyleHandleMatches = row.m_textStyleHandle == 0u
            || (row.m_textStyleHandle != DRW::NoHandle
                && std::count_if(data.textStyles.begin(),
                                 data.textStyles.end(),
                    [&row, &rawTextStyleKey](
                            const DRW_Textstyle& textStyle) {
                        return textStyle.handle == row.m_textStyleHandle
                            && layoutSymbolKey(textStyle.name)
                                == rawTextStyleKey;
                    }) == 1);
        if (!rawRow.sawTextStyleName || !rawRow.sawTextHeight
            || !rawRow.sawTextAlignment || !rawRow.sawTextColor
            || !rawRow.sawFillColor || !rawRow.sawBackground
            || rawRow.sawDataType != rawRow.sawUnitType
            || row.m_textStyleName != rawRow.textStyleName
            || !textStyleHandleMatches
            || (row.m_textHeight != rawRow.textHeight
                && (!std::isfinite(row.m_textHeight)
                    || row.m_textHeight < 0.0))
            || (row.m_textAlignment != rawRow.textAlignment
                && (row.m_textAlignment < 0
                    || row.m_textAlignment
                        > std::numeric_limits<std::uint16_t>::max()))
            || (row.m_textColor != rawRow.textColor
                && (row.m_textColor < 0 || row.m_textColor > 255))
            || (row.m_fillColor != rawRow.fillColor
                && (row.m_fillColor < 0 || row.m_fillColor > 255))
            || (row.m_valueDataType != rawRow.valueDataType
                && (!rawRow.sawDataType
                    || !tableStyleValueDataTypeValid(
                        row.m_valueDataType, raw.m_version)))
            || (row.m_valueUnitType != rawRow.valueUnitType
                && (!rawRow.sawUnitType
                    || !tableStyleValueUnitTypeValid(
                        row.m_valueUnitType, raw.m_version)))
            || !row.m_valueFormatString.empty()
            || !cmcMatches(rawRow.textColorCmc, row.m_textColorCmc)
            || !cmcMatches(rawRow.fillColorCmc, row.m_fillColorCmc)
            || row.m_borders.size() != rawRow.borders.size())
            return false;
        for (std::size_t borderIndex = 0;
             borderIndex < rawRow.borders.size(); ++borderIndex) {
            const RawBorderProjection& rawBorder =
                rawRow.borders[borderIndex];
            const DRW_TableStyleBorder& border =
                row.m_borders[borderIndex];
            if (border.m_edgeFlags != (1 << borderIndex)
                || border.m_propertyOverrideFlags != 0
                || border.m_borderType != 0
                || border.m_lineTypeHandle != 0u
                || border.m_doubleLineSpacing != 0.0
                || (border.m_lineWeight != rawBorder.lineWeight
                    && (border.m_lineWeight
                            < std::numeric_limits<std::int16_t>::min()
                        || border.m_lineWeight
                            > std::numeric_limits<std::int16_t>::max()))
                || (border.m_visible != rawBorder.visible
                    && (border.m_visible != 0 && border.m_visible != 1))
                || (border.m_color != rawBorder.color
                    && (border.m_color < 0 || border.m_color > 255))
                || !cmcMatches(rawBorder.colorCmc, border.m_colorCmc))
                return false;
        }
    }
    return true;
}
} // namespace

bool dx_iface::prepareTableFallbackGraph(dx_data& data,
                                         DRW::Version targetVersion) {
    m_tableFallbacks.clear();
    m_emittedTableHandles.clear();
    m_tableStylesToEmit.clear();
    m_tableStyleDictionaryHandles.clear();
    m_dwgTableStyleOutputSources.clear();
    m_dwgTableStyleDictionarySources.clear();
    m_dwgTableStyleCellMapDictionarySources.clear();
    m_dwgTableStyleCellMapSources.clear();
    m_dwgTableStyleNamedObjectDictionarySource = DRW_Dictionary{};
    m_dwgTableStyleRootSourceCaptured = false;
    m_dwgTableStyleOutputSourceOwner = nullptr;
    m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgTableStyleOutputSourceGeneration = 0u;
    m_dwgTableStylesInspected = false;
    std::unordered_set<std::uint32_t> requestedStyleHandles;
    const auto sameInsertProjection = [](const DRW_Table& table,
                                         const DRW_Insert& insert) {
        return table.handle == insert.handle
            && table.parentHandle == insert.parentHandle
            && table.space == insert.space && table.name == insert.name
            && table.basePoint.x == insert.basePoint.x
            && table.basePoint.y == insert.basePoint.y
            && table.basePoint.z == insert.basePoint.z
            && table.xscale == insert.xscale && table.yscale == insert.yscale
            && table.zscale == insert.zscale && table.angle == insert.angle
            && table.extPoint.x == insert.extPoint.x
            && table.extPoint.y == insert.extPoint.y
            && table.extPoint.z == insert.extPoint.z;
    };
    const auto countFallbacks = [&data](const DRW_Table& table,
                                        DRW_Insert*& found,
                                        std::size_t& count) {
        const auto scan = [&table, &found, &count](
                const std::list<DRW_Entity*>& entities) {
            for (DRW_Entity* entity : entities) {
                if (entity == nullptr || entity->eType != DRW::INSERT
                    || entity->handle != table.handle)
                    continue;
                ++count;
                found = exactEntityForDxfWrite<DRW_Insert>(
                    entity, DRW::INSERT);
            }
        };
        if (data.mBlock != nullptr)
            scan(data.mBlock->ent);
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr)
                scan(block->ent);
        }
    };
    const auto blockCellAttributesClose = [&data](
            const DRW_TableCell& cell) {
        constexpr std::size_t maxAttributes = 10000u;
        constexpr std::size_t maxTextBytes = 16u * 1024u * 1024u;
        if (cell.m_attributes.empty())
            return true;
        if (cell.m_type != 2 || cell.m_blockHandle == 0u
            || cell.m_blockHandle == DRW::NoHandle
            || cell.m_attributes.size() > maxAttributes)
            return false;

        const DRW_Block_Record* targetRecord = nullptr;
        std::size_t targetRecordMatches = 0;
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (record.handle != cell.m_blockHandle)
                continue;
            targetRecord = &record;
            ++targetRecordMatches;
        }
        if (targetRecordMatches != 1u || targetRecord == nullptr)
            return false;

        const dx_ifaceBlock* targetBlock = nullptr;
        std::size_t targetBlockMatches = 0;
        const std::string targetName = layoutSymbolKey(targetRecord->name);
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block == nullptr || block->parentHandle != targetRecord->handle
                || layoutSymbolKey(block->name) != targetName)
                continue;
            targetBlock = block;
            ++targetBlockMatches;
        }
        if (targetBlockMatches != 1u || targetBlock == nullptr)
            return false;

        std::unordered_set<std::uint32_t> seenDefinitions;
        for (std::size_t index = 0; index < cell.m_attributes.size(); ++index) {
            const DRW_TableCellAttribute& attribute = cell.m_attributes[index];
            if (attribute.m_contentIndex != 0u
                || attribute.m_index != static_cast<int>(index)
                || attribute.m_attdefHandle == 0u
                || attribute.m_attdefHandle == DRW::NoHandle
                || attribute.m_text.size() > maxTextBytes
                || !seenDefinitions.insert(attribute.m_attdefHandle).second)
                return false;
            std::size_t definitionMatches = 0;
            for (const DRW_Entity* entity : targetBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::ATTDEF
                    && entity->handle == attribute.m_attdefHandle)
                    ++definitionMatches;
            }
            if (definitionMatches != 1u)
                return false;
        }
        return true;
    };

    for (DRW_Table& table : data.tables) {
        // Incomplete snapshots retain the historical INSERT projection only;
        // they are not eligible for semantic TABLE output.
        if (!table.m_hasSemanticContent || !table.m_semanticContentComplete)
            continue;
        if (table.handle == 0u || m_tableFallbacks.count(table.handle) != 0u)
            return false;
        DRW_Insert* fallback = nullptr;
        std::size_t count = 0;
        countFallbacks(table, fallback, count);
        if (count != 1u || fallback == nullptr
            || !sameInsertProjection(table, *fallback))
            return false;
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            if (!tableContentStyleIdValid(data.sourceVersion,
                                          row.m_styleId)
                || !tableContentStyleIdValid(targetVersion,
                                             row.m_styleId))
                return false;
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!tableContentStyleIdValid(data.sourceVersion,
                                              cell.m_styleId)
                    || !tableContentStyleIdValid(targetVersion,
                                                 cell.m_styleId)
                    || !blockCellAttributesClose(cell))
                    return false;
            }
        }
        bool hasBaseStyleReference = false;
        for (const DRW_TableColumn& column : table.m_content.m_columns) {
            if (!tableContentStyleIdValid(data.sourceVersion,
                                          column.m_styleId)
                || !tableContentStyleIdValid(targetVersion,
                                             column.m_styleId))
                return false;
            hasBaseStyleReference = hasBaseStyleReference
                || column.m_styleId != 0;
        }
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            hasBaseStyleReference = hasBaseStyleReference
                || row.m_styleId != 0;
            for (const DRW_TableCell& cell : row.m_cells)
                hasBaseStyleReference = hasBaseStyleReference
                    || cell.m_styleId != 0;
        }
        m_tableFallbacks.emplace(table.handle, &table);
        if (table.m_tableStyleHandle != table.m_content.m_tableStyleHandle
            || (hasBaseStyleReference
                && table.m_tableStyleHandle == 0u))
            return false;
        if (table.m_tableStyleHandle != 0u) {
            if (table.m_tableStyleHandle == DRW::NoHandle)
                return false;
            requestedStyleHandles.insert(table.m_tableStyleHandle);
        }
    }
    // Standalone TABLECONTENT carries its own group-340 TABLESTYLE edge.
    // Include that consumer in the same rooted dictionary plan as legacy TABLE
    // records so the writer can remap only a style that this export emits.
    for (const DRW_TableContentObject& content : data.tableContents) {
        const std::uint32_t styleHandle =
            content.m_content.m_tableStyleHandle;
        bool hasBaseStyleReference = false;
        const auto supportedStyleId = [&](std::int32_t styleId) {
            return tableContentStyleIdValid(data.sourceVersion, styleId)
                && tableContentStyleIdValid(targetVersion, styleId);
        };
        for (const DRW_TableColumn& column : content.m_content.m_columns) {
            if (!supportedStyleId(column.m_styleId))
                return false;
            hasBaseStyleReference = hasBaseStyleReference
                || column.m_styleId != 0;
        }
        for (const DRW_TableRow& row : content.m_content.m_rows) {
            if (!supportedStyleId(row.m_styleId))
                return false;
            hasBaseStyleReference = hasBaseStyleReference
                || row.m_styleId != 0;
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!supportedStyleId(cell.m_styleId))
                    return false;
                hasBaseStyleReference = hasBaseStyleReference
                    || cell.m_styleId != 0;
            }
        }
        if (hasBaseStyleReference
            && (styleHandle == 0u || styleHandle == DRW::NoHandle))
            return false;
        if (styleHandle != 0u)
            requestedStyleHandles.insert(styleHandle);
    }
    // Join captured selected sources once to live complete TABLE identities.
    // A missing source with no unmatched live table is an ordinary deletion;
    // an unmatched live table makes a deleted-versus-rekeyed identity ambiguous.
    const auto& tableSource = data.m_tableDxfSource;
    if (targetVersion == DRW::AC1018 && tableSource.generation != 0u
        && tableSource.version == DRW::AC1018) {
        const auto& source = tableSource;
        // A failed source capture cannot establish whether a live TABLE had
        // an explicit zero. Do not silently emit a presence-dropping record.
        if (!data.tables.empty() && (source.failed || source.contextFailed))
            return false;
        std::size_t scanWork = 0u;
        if (data.tables.size() > source.maxWork) return false;
        scanWork += data.tables.size();
        for (const auto& item : source.tables) {
            if (scanWork > source.maxWork
                || item.second.raw.groups.size() > (source.maxWork - scanWork) / 4u)
                return false;
            // Each profile scans its groups twice at planning and at dispatch.
            scanWork += 4u * item.second.raw.groups.size();
        }
        bool unmatchedLive = false, duplicateLive = false;
        std::unordered_set<std::uint32_t> liveHandles;
        for (const auto& table : data.tables) {
            if (!liveHandles.insert(table.handle).second) duplicateLive = true;
            if (source.tables.count(table.handle) == 0u) unmatchedLive = true;
        }
        for (const auto& item : source.tables) {
            if (!item.second.typed.m_hasSemanticContent || !item.second.typed.m_semanticContentComplete)
                continue;
            std::vector<std::uint8_t> presence;
            const auto profile = legacyTableZeroPresence(item.second.raw,item.second.typed,presence);
            if (profile == LegacyZeroPresence::None) continue;
            std::size_t modelBytes = 0u;
            if (!estimateTypedEntityRetainedBytes(item.second.typed,sizeof(DRW_Table),modelBytes)
                || scanWork > source.maxWork || modelBytes > (source.maxWork - scanWork) / 3u)
                return false;
            // Planning and dispatch live-model comparisons plus cell validation.
            scanWork += 3u * modelBytes;
            if (profile == LegacyZeroPresence::Invalid || duplicateLive || !source.closed || !source.successful
                || source.failed || source.contextFailed || source.generation != 1u
                || source.generation != data.importGeneration || source.version != DRW::AC1018
                || data.sourceFormat != dx_source_format::DXF || data.sourceVersion != source.version)
                return false;
            const auto live = m_tableFallbacks.find(item.first);
            if (live == m_tableFallbacks.end()) {
                if (liveHandles.count(item.first) != 0u || unmatchedLive) return false;
                continue;
            }
            if (!live->second || live->second->handle != item.second.typed.handle
                || live->second->parentHandle != item.second.typed.parentHandle
                || !sameTableBodyModel(*live->second,item.second.typed,DRW::AC1018))
                return false;
        }
    }
    if (requestedStyleHandles.empty())
        return true;
    if (targetVersion < DRW::AC1018 || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle)
        return false;
    if (!validateNamedObjectRootForExport(data, "ACAD_TABLESTYLE", true))
        return false;

    const DRW_Dictionary* styleDictionary = nullptr;
    std::size_t rootEntryMatches = 0;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (layoutSymbolKey(entry.m_name) != "ACAD_TABLESTYLE")
            continue;
        ++rootEntryMatches;
        if (entry.m_handle == 0 || entry.m_handle == DRW::NoHandle)
            return false;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != entry.m_handle)
                continue;
            if (styleDictionary != nullptr)
                return false;
            styleDictionary = &dictionary;
        }
    }
    if (rootEntryMatches != 1u || styleDictionary == nullptr
        || styleDictionary->parentHandle
            != data.namedObjectDictionary.handle
        || !styleDictionary->hasCompleteDxfEntries()
        || styleDictionary->m_entries.empty())
        return false;

    std::unordered_map<std::uint32_t, const DRW_TableStyle*> typedStyles;
    std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawStyles;
    for (const DRW_TableStyle& style : data.tableStyles) {
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !typedStyles.emplace(style.handle, &style).second)
            return false;
    }
    for (const DRW_RawDxfObject& raw : data.rawTableStyles) {
        if (raw.name != "TABLESTYLE" || raw.handle == 0
            || raw.handle == DRW::NoHandle
            || !visualStyleRawIdentityMatches(raw)
            || raw.parentHandle != styleDictionary->handle
            || (raw.m_version != DRW::UNKNOWNV
                && raw.m_version != targetVersion)
            || !rawStyles.emplace(raw.handle, &raw).second)
            return false;
    }
    const bool typedDwgTableStyleRoute =
        data.sourceFormat == dx_source_format::DWG;
    if (typedStyles.size() != styleDictionary->m_entries.size()
        || (typedDwgTableStyleRoute
            ? !rawStyles.empty()
            : rawStyles.size() != styleDictionary->m_entries.size()))
        return false;

    std::unordered_set<std::uint32_t> visitedStyleHandles;
    std::unordered_set<std::string> visitedStyleNames;
    for (const DRW_Dictionary::Entry& entry : styleDictionary->m_entries) {
        const std::string key = layoutSymbolKey(entry.m_name);
        const auto typed = typedStyles.find(entry.m_handle);
        const auto raw = rawStyles.find(entry.m_handle);
        const bool rawPayloadMatches = typedDwgTableStyleRoute
            || (raw != rawStyles.end()
                && typed != typedStyles.end()
                && rawTableStylePayloadMatches(data,*raw->second,
                                               *typed->second));
        if (key.empty() || entry.m_handle == 0
            || entry.m_handle == DRW::NoHandle
            || typed == typedStyles.end()
            || (typedDwgTableStyleRoute
                ? raw != rawStyles.end() : raw == rawStyles.end())
            || !visitedStyleHandles.insert(entry.m_handle).second
            || !visitedStyleNames.insert(key).second
            || typed->second->parentHandle != styleDictionary->handle
            || !rawPayloadMatches)
            return false;
        m_tableStylesToEmit.push_back(entry.m_handle);
    }
    if (visitedStyleHandles.size() != typedStyles.size()
        || (!typedDwgTableStyleRoute
            && visitedStyleHandles.size() != rawStyles.size()))
        return false;
    for (const std::uint32_t handle : requestedStyleHandles) {
        if (visitedStyleHandles.count(handle) != 1u)
            return false;
    }
    m_tableStyleDictionaryHandles.push_back(styleDictionary->handle);

    return true;
}

void dx_iface::writeEntityOrTableFallback(DRW_Entity* entity) {
    if (entity == nullptr || entity->eType != DRW::INSERT) {
        writeEntity(entity);
        return;
    }
    const auto table = m_tableFallbacks.find(entity->handle);
    if (table == m_tableFallbacks.end()) {
        writeEntity(entity);
        return;
    }
    if (table->second == nullptr || table->second->handle != entity->handle) {
        (void)dxfW->writeTable(nullptr);
        return;
    }
    if (!m_emittedTableHandles.insert(entity->handle).second) {
        // Use the codec's normal transactional failure path: a typed TABLE
        // and its synthetic INSERT fallback must never both be published.
        (void)dxfW->writeTable(nullptr);
        return;
    }
    // The codec mints output identities on borrowed models. TABLE must use
    // the same source/linked-identity restoration as ordinary entities, or
    // the next export cannot join it to its unchanged 2D INSERT projection.
    writeEntity(table->second);
}

bool dx_iface::preallocateBlockRecordXdataEntityHandles() {
    if (cData == nullptr || dxfW == nullptr)
        return false;
    try {
        std::unordered_map<std::uint32_t, std::size_t> typedEntityHandleCounts;
        const auto countTypedEntityHandles = [&typedEntityHandleCounts](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity != nullptr && entity->handle != 0
                    && entity->handle != DRW::NoHandle)
                    ++typedEntityHandleCounts[entity->handle];
            }
        };
        countTypedEntityHandles(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks)
            countTypedEntityHandles(block);

        for (const DRW_Block_Record& record : cData->blockRecords) {
            for (const DRW_Variant* value : record.extData) {
                if (value == nullptr || value->code() != 1005
                    || value->type() != DRW_Variant::STRING
                    || value->content.s == nullptr)
                    continue; // writeExtData reports malformed values later.
                std::uint64_t sourceHandle = 0;
                const std::string& text = *value->content.s;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), sourceHandle, 16);
                if (parsed.ec != std::errc{}
                    || parsed.ptr != text.data() + text.size()
                    || sourceHandle == 0
                    || sourceHandle
                           > std::numeric_limits<std::uint32_t>::max())
                    continue; // Preserve writeExtData's validation boundary.
                const auto target = typedEntityHandleCounts.find(
                    static_cast<std::uint32_t>(sourceHandle));
                if (target == typedEntityHandleCounts.end())
                    continue; // Tables/objects use their own remap paths.
                if (target->second != 1u
                    || dxfW->preallocateEntityHandle(
                           static_cast<std::uint32_t>(sourceHandle)) == 0)
                    return false;
            }
        }
    } catch (...) {
        return false;
    }
    return true;
}

bool dx_iface::preallocateDxfMLineLinetypeXdataEntityHandles() {
    if (cData==nullptr || dxfW==nullptr
        || !hasUnchangedDxfMLineLinetypes())
        return false;
    for (const auto& row:m_dxfMLineLinetypes) {
        if (row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityModels.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityOwners.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityTypes.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntitySourceSections.size()
            || row.second.xdataEntityHandles.size()
                !=row.second.xdataEntityBlockRecords.size()) return false;
        for (std::size_t i=0u;i<row.second.xdataEntityHandles.size();++i) {
            if (row.second.xdataEntityHandles[i]==0u
                || row.second.xdataEntityModels[i]==nullptr
                || row.second.xdataEntityOwners[i]==0u
                || dxfW->preallocateEntityHandle(
                    row.second.xdataEntityHandles[i])==0u)
                return false;
        }
    }
    return true;
}

bool dx_iface::isClosedDwgGeoDataGraph(const DRW_GeoData& geo) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1027 || cData->importGeneration == 0u
        || cData->dictionaryCaptureFailed || geo.m_version != 3
        || geo.handle == 0u || geo.handle == DRW::NoHandle
        || geo.parentHandle == 0u || geo.parentHandle == DRW::NoHandle
        || geo.m_hostBlockHandle == 0u || geo.m_hostBlockHandle == DRW::NoHandle
        || geo.parentHandle == geo.m_hostBlockHandle
        || geo.reactorCount() != 1 || geo.reactorHandles.size() != 1u
        || geo.reactorHandles.front() != geo.parentHandle
        || geo.xDictHandle != 0u || geo.extensionDictionaryFlag() != 1u
        || geo.hasDataStorageBinaryData() || !geo.appData.empty()
        || !geo.extData.empty())
        return false;
    try {
        const DRW_Block_Record* host = nullptr;
        std::size_t hostCount = 0u, hostNames = 0u, hostDictionaryOwners = 0u;
        for (const DRW_Block_Record& block : cData->blockRecords) {
            if (sameAsciiName(block.name, "*Model_Space"))
                ++hostNames;
            if (block.xDictHandle == geo.parentHandle)
                ++hostDictionaryOwners;
            if (block.handle == geo.m_hostBlockHandle) {
                host = &block;
                ++hostCount;
            }
        }
        if (!cData->hasCompleteDwgBlockRecordControlMembership()
            || hostCount != 1u || hostNames != 1u || hostDictionaryOwners != 1u
            || host == nullptr || !sameAsciiName(host->name, "*Model_Space")
            || host->xDictHandle != geo.parentHandle
            || host->flags != 64 || host->xrefUnloaded
            || host->insUnits != 0 || !host->canExplode || host->blockScaling != 0
            || host->basePoint.x != 0.0 || host->basePoint.y != 0.0
            || host->basePoint.z != 0.0 || host->xrefIndex != -1
            || host->xrefBlockHandle.ref != 0u || !host->xrefPath.empty()
            || !host->description.empty() || !host->previewData.empty()
            || host->insertCount != 0u || !host->insertHandles.empty()
            || host->reactorCount() != 0 || !host->reactorHandles.empty()
            || host->extensionDictionaryFlag() != 0u
            || host->hasDataStorageBinaryData() || !host->appData.empty()
            || !host->extData.empty()
            || !cData->m_dwgGeoHostSeen || cData->m_dwgGeoHostCaptureFailed
            || !cData->m_dwgGeoHostProfile
            || cData->m_dwgGeoHostGeneration != cData->importGeneration
            || cData->m_dwgGeoHostHandle != host->handle
            || cData->m_dwgGeoHostParent != host->parentHandle
            || cData->m_dwgGeoHostDictionary != host->xDictHandle)
            return false;
        const DRW_Dictionary* owner = nullptr;
        std::size_t owners = 0u, targetEntries = 0u, dictionaryAliases = 0u;
        const auto countEntries = [&targetEntries, &dictionaryAliases, &geo](const auto& dictionary) {
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                if (entry.m_handle == geo.handle)
                    ++targetEntries;
                else if (entry.m_handle == geo.parentHandle)
                    ++dictionaryAliases;
            }
        };
        if (cData->hasNamedObjectDictionary)
            countEntries(cData->namedObjectDictionary);
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            countEntries(dictionary);
            if (dictionary.handle == geo.parentHandle) {
                owner = &dictionary;
                ++owners;
            }
        }
        for (const DRW_DictionaryWithDefault& dictionary : cData->dictionaryWithDefaults)
            countEntries(dictionary);
        if (owners != 1u || owner == nullptr || targetEntries != 1u
            || dictionaryAliases != 0u
            || owner->parentHandle != host->handle || owner->flags != 0
            || owner->hardOwner != 1 || owner->cloning != 1
            || !owner->hasCompleteDwgEntries() || owner->countCap
            || owner->m_entries.size() != 1u
            || owner->m_entries.front().m_name != "ACAD_GEOGRAPHICDATA"
            || owner->m_entries.front().m_handle != geo.handle
            || owner->m_entries.front().m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
            || owner->xDictHandle != 0u || owner->extensionDictionaryFlag() != 1u
            || owner->reactorCount() != 0 || !owner->reactorHandles.empty()
            || owner->hasDataStorageBinaryData() || !owner->appData.empty()
            || !owner->extData.empty())
            return false;
        const dx_data::StandardDwgFrameKey dictionaryKey{
            cData->importGeneration, owner->handle};
        const auto dictionaryFrame = cData->m_standardDwgObjectFrames.find(dictionaryKey);
        std::uint32_t sourceOwner = DRW::NoHandle;
        if (cData->m_opaqueDwgSourceFrameIdentities.count(dictionaryKey) != 1u
            || !cData->getCompleteDwgDictionaryOwner(owner->handle, sourceOwner)
            || sourceOwner != host->handle
            || dictionaryFrame == cData->m_standardDwgObjectFrames.end()
            || dictionaryFrame->second.raw.m_objectType != dwgObjType::DICTIONARY
            || dictionaryFrame->second.raw.m_handle != owner->handle
            || dictionaryFrame->second.raw.m_version != cData->sourceVersion
            || dictionaryFrame->second.raw.m_isEntity
            || dictionaryFrame->second.raw.m_hasDataStorage
            || !dictionaryFrame->second.publicationSeen
            || !dictionaryFrame->second.membershipSeen
            || !dictionaryFrame->second.payloadMatched
            || !dictionaryFrame->second.typedBaseline
            || dictionaryFrame->second.opaquePayload
            || !standardDwgModelsEqual(*owner, *dictionaryFrame->second.typedBaseline,
                                       cData->sourceVersion, dwgObjType::DICTIONARY))
            return false;
        const auto source = cData->m_opaqueDwgSourceFrames.find(
            {cData->importGeneration, geo.handle});
        return source != cData->m_opaqueDwgSourceFrames.end()
            && source->second.m_version == cData->sourceVersion
            && source->second.m_handle == geo.handle
            && source->second.m_commonHandleDataValidated
            && drwDwgCommonLinkEvidenceValidated(source->second.m_commonLinkEvidence)
            && source->second.m_parentHandle == owner->handle
            && source->second.m_numReactors == 1
            && source->second.m_reactorHandles == geo.reactorHandles
            && source->second.m_xDictHandle == 0u
            && source->second.m_xDictFlag == 1u;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDwgGeoDataGraphs() const noexcept {
    if (m_extensionGeoDataHandles.empty())
        return m_dwgGeoDataGraphs.empty();
    if (cData == nullptr || cData != m_dwgGeoDataSourceOwner
        || cData->importGeneration == 0u
        || cData->importGeneration != m_dwgGeoDataSourceGeneration)
        return false;
    for (const std::uint32_t handle : m_extensionGeoDataHandles) {
        const dx_data::GeoDataKey key{cData->importGeneration, handle};
        const auto geo = cData->geoDataObjects.find(key);
        const auto role = cData->m_dwgGeoDataSourceRoles.find(key);
        const auto source = cData->m_opaqueDwgSourceFrames.find(key);
        if (geo == cData->geoDataObjects.end()
            || role == cData->m_dwgGeoDataSourceRoles.end()
            || source == cData->m_opaqueDwgSourceFrames.end()
            || geo->second.handle != handle
            || role->second.first != geo->second.m_version
            || role->second.second != geo->second.m_hostBlockHandle
            || source->second.m_parentHandle != geo->second.parentHandle
            || source->second.m_numReactors != geo->second.reactorCount()
            || source->second.m_reactorHandles != geo->second.reactorHandles
            || source->second.m_xDictHandle != geo->second.xDictHandle
            || source->second.m_xDictFlag != geo->second.extensionDictionaryFlag()
            || source->second.m_hasDataStorage != geo->second.hasDataStorageBinaryData())
            return false;
    }
    for (const DwgGeoDataGraphBinding& binding : m_dwgGeoDataGraphs) {
        const auto geo = cData->geoDataObjects.find(
            {cData->importGeneration, binding.object});
        if (geo == cData->geoDataObjects.end()
            || geo->second.parentHandle != binding.dictionary
            || geo->second.m_hostBlockHandle != binding.host
            || !isClosedDwgGeoDataGraph(geo->second))
            return false;
    }
    return true;
}

bool dx_iface::inspectDwgGeoDataTables(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    m_dwgGeoDataTablesInspected = false;
    if (m_dwgGeoDataGraphs.empty()) return true;
    if (m_dwgGeoDataGraphs.size() != 1u || dxfW == nullptr
        || view.version != DRW::AC1027 || !hasUnchangedDwgGeoDataGraphs()) return false;
    try {
        const std::uint32_t dictionary = dxfW->remapHandle(
            m_dwgGeoDataGraphs.front().dictionary);
        std::size_t seen = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view name, std::uint32_t handle) {
                return name == "BLOCK_RECORD"
                    && handle == DRW::DxfModelSpaceBlockRecordHandle;
            }, [&](const auto& shape, std::string_view body) {
                if (++seen != 1u) return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token token;
                bool inExtension = false, sawSubclass = false;
                unsigned groups = 0u, targets = 0u;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 100) sawSubclass = true;
                    if (token.code == 102 && token.text == "{ACAD_XDICTIONARY") {
                        if (sawSubclass || inExtension || ++groups != 1u) return false;
                        inExtension = true;
                    } else if (token.code == 102 && token.text == "}" && inExtension) {
                        inExtension = false;
                    } else if (inExtension && token.code == 360) {
                        std::uint32_t value = 0u;
                        const auto parsed = std::from_chars(token.text.data(),
                            token.text.data() + token.text.size(), value, 16);
                        if (parsed.ec != std::errc{}
                            || parsed.ptr != token.text.data() + token.text.size()
                            || value != dictionary || ++targets != 1u) return false;
                    }
                }
                if (inExtension || groups != 1u || targets != 1u) return false;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeBlockRecord(body, [&](const DRW_Block_Record& actual) {
                    return actual.handle == shape.handle
                        && sameAsciiName(actual.name, "*Model_Space")
                        && actual.xDictHandle == dictionary;
                });
            });
        m_dwgGeoDataTablesInspected = inspected && seen == 1u;
        return m_dwgGeoDataTablesInspected;
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgGeoDataObjects(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgGeoDataObjectsInspected = false;
    if (m_dwgGeoDataGraphs.empty()) return true;
    if (m_dwgGeoDataGraphs.size() != 1u || dxfW == nullptr
        || !m_dwgGeoDataTablesInspected || view.version != DRW::AC1027
        || !hasUnchangedDwgGeoDataGraphs()) return false;
    try {
        const auto& graph = m_dwgGeoDataGraphs.front();
        const DRW_GeoData& source = cData->geoDataObjects.at(
            {cData->importGeneration, graph.object});
        const std::uint32_t object = dxfW->remapHandle(graph.object);
        const std::uint32_t dictionary = dxfW->remapHandle(graph.dictionary);
        std::size_t seen = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [object](std::string_view name, std::uint32_t handle) {
                return name == "GEODATA" && handle == object;
            }, [&](const auto&, std::string_view body) {
                if (++seen != 1u) return false;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_GeoData>(body, [&](const DRW_GeoData& actual) {
                    const auto point = [](const DRW_Coord& a, const DRW_Coord& b) {
                        return a.x == b.x && a.y == b.y && a.z == b.z;
                    };
                    if (actual.handle != object || actual.parentHandle != dictionary
                        || actual.m_hostBlockHandle != DRW::DxfModelSpaceBlockRecordHandle
                        || actual.reactorHandles != std::vector<std::uint32_t>{dictionary}
                        || actual.m_version != source.m_version
                        || actual.m_coordinatesType != source.m_coordinatesType
                        || !point(actual.m_designPoint, source.m_designPoint)
                        || !point(actual.m_referencePoint, source.m_referencePoint)
                        || !point(actual.m_upDirection, source.m_upDirection)
                        || !point(actual.m_northDirection, source.m_northDirection)
                        || actual.m_horizontalUnitScale != source.m_horizontalUnitScale
                        || actual.m_verticalUnitScale != source.m_verticalUnitScale
                        || actual.m_horizontalUnits != source.m_horizontalUnits
                        || actual.m_verticalUnits != source.m_verticalUnits
                        || actual.m_scaleEstimationMethod != source.m_scaleEstimationMethod
                        || actual.m_userSpecifiedScaleFactor != source.m_userSpecifiedScaleFactor
                        || actual.m_enableSeaLevelCorrection != source.m_enableSeaLevelCorrection
                        || actual.m_seaLevelElevation != source.m_seaLevelElevation
                        || actual.m_coordinateProjectionRadius != source.m_coordinateProjectionRadius
                        || actual.m_coordinateSystemDefinition != source.m_coordinateSystemDefinition
                        || actual.m_geoRssTag != source.m_geoRssTag
                        || actual.m_observationFromTag != source.m_observationFromTag
                        || actual.m_observationToTag != source.m_observationToTag
                        || actual.m_observationCoverageTag != source.m_observationCoverageTag
                        || actual.m_points.size() != source.m_points.size()
                        || actual.m_faces.size() != source.m_faces.size()) return false;
                    for (std::size_t i = 0u; i < source.m_points.size(); ++i)
                        if (!point(actual.m_points[i].m_source, source.m_points[i].m_source)
                            || !point(actual.m_points[i].m_destination, source.m_points[i].m_destination)) return false;
                    for (std::size_t i = 0u; i < source.m_faces.size(); ++i)
                        if (actual.m_faces[i].m_index1 != source.m_faces[i].m_index1
                            || actual.m_faces[i].m_index2 != source.m_faces[i].m_index2
                            || actual.m_faces[i].m_index3 != source.m_faces[i].m_index3) return false;
                    return true;
                });
            });
        m_dwgGeoDataObjectsInspected = inspected && seen == 1u;
        return m_dwgGeoDataObjectsInspected;
    } catch (...) { return false; }
}

bool dx_iface::prepareDwgGeoDataOutput(bool debug) {
    m_extensionGeoDataHandles.clear();
    m_dwgGeoDataSourceOwner = nullptr;
    m_dwgGeoDataSourceGeneration = 0u;
    m_dwgGeoDataGraphs.clear();
    m_dwgGeoDataTablesInspected = false;
    m_dwgGeoDataObjectsInspected = false;
    const auto fail = [debug](const char* reason) {
        if (debug)
            std::cerr << "GEODATA output profile failed: " << reason << '\n';
        return false;
    };
    if (cData == nullptr)
        return fail("missing adapter data");
    if (cData->sourceFormat != dx_source_format::DWG)
        return true;
    if (cData->geoDataCaptureFailed)
        return fail("typed callback capture failed");

    const std::uint64_t generation = cData->importGeneration;
    const auto firstGeoData = cData->geoDataObjects.lower_bound({generation, 0u});
    std::size_t typedCount = 0u;
    for (auto current = firstGeoData;
         current != cData->geoDataObjects.end()
             && current->first.first == generation;
         ++current)
        ++typedCount;

    const auto matchesFamily = [](const std::string& className,
                                  const std::string& recordName) noexcept {
        return asciiIdentifierEquals(className, "ACDBGEODATA")
            || asciiIdentifierEquals(recordName, "GEODATA")
            || asciiIdentifierEquals(recordName, "ACDBGEODATA");
    };
    const bool completeClassReport = cData->dwgClassCoverage.m_complete
        && cData->dwgClassCoverage.m_status
            == DRW_DwgClassCoverageStatus::FinalizedComplete
        && cData->hasUnchangedDwgClassEvidence();
    if (!completeClassReport) {
        if (typedCount != 0u || countDwgClassFamilyFrames(
                cData->m_opaqueDwgSourceFrames, generation, nullptr, matchesFamily) != 0u)
            return fail("complete unchanged DWG CLASS evidence unavailable");
        return true;
    }

    const auto isGeoDataClass = [&matchesFamily](const DRW_DwgClassCoverageEntry& entry) {
        return matchesFamily(entry.m_className, entry.m_recordName);
    };
    const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
    for (const DRW_DwgClassCoverageEntry& entry :
         cData->dwgClassCoverage.m_entries) {
        if (!isGeoDataClass(entry))
            continue;
        if (sourceClass != nullptr)
            return fail("ambiguous source GEODATA CLASS rows");
        sourceClass = &entry;
    }

    const std::size_t sourceFrameCount = countDwgClassFamilyFrames(
        cData->m_opaqueDwgSourceFrames, generation, sourceClass, matchesFamily);

    if (sourceClass == nullptr) {
        return typedCount == 0u && sourceFrameCount == 0u
            ? true : fail("typed or source frames lack a matching CLASS row");
    }
    if (hasBoundLegacyEmptyClass(*sourceClass)) return true;
    if (sourceClass->m_state != DRW_DwgClassCoverageState::Published
        || sourceClass->m_reason != DRW_DwgClassCoverageReason::None
        || sourceClass->m_instanceCount < 0
        || sourceClass->m_wasAProxyFlag != 0
        || sourceClass->m_entityFlag != 0
        || !sameAsciiName(sourceClass->m_className, "AcDbGeoData")
        || (!sameAsciiName(sourceClass->m_recordName, "GEODATA")
            && !sameAsciiName(sourceClass->m_recordName, "ACDBGEODATA")))
        return fail("source CLASS is unpublished, proxy, entity, or unsupported name");

    DRW_Class canonicalClass;
    if (!dxfRW::dxfClassForRecordName("GEODATA", canonicalClass)
        || !sameAsciiName(canonicalClass.className,
                          sourceClass->m_className)
        || !sameAsciiName(canonicalClass.appName, sourceClass->m_appName)
        || canonicalClass.proxyFlag != sourceClass->m_proxyFlag)
        return fail("source CLASS metadata differs from canonical DXF GEODATA");

    if (static_cast<std::size_t>(sourceClass->m_instanceCount)
            != sourceFrameCount
        || sourceFrameCount != typedCount)
        return fail("CLASS instance count, opaque frames, and typed callbacks differ");
    if (typedCount == 0u)
        return true;
    if (generation == 0u || cData->blockRecords.empty())
        return fail("missing import generation or BLOCK_RECORD table");
    m_dwgGeoDataSourceOwner = cData;
    m_dwgGeoDataSourceGeneration = generation;

    std::unordered_set<std::uint32_t> outputHandles;
    try {
        outputHandles.reserve(typedCount);
        m_extensionGeoDataHandles.reserve(typedCount);
        for (auto current = firstGeoData;
             current != cData->geoDataObjects.end()
                 && current->first.first == generation;
             ++current) {
            const DRW_GeoData& geoData = current->second;
            const bool dictionaryGraph = isClosedDwgGeoDataGraph(geoData);
            const auto sourceRole = cData->m_dwgGeoDataSourceRoles.find(current->first);
            if (current->first.second == 0u
                || current->first.second == DRW::NoHandle
                || geoData.handle != current->first.second
                || sourceRole == cData->m_dwgGeoDataSourceRoles.end()
                || sourceRole->second.first != geoData.m_version
                || sourceRole->second.second != geoData.m_hostBlockHandle
                || geoData.m_version < 1 || geoData.m_version > 3
                || geoData.parentHandle == 0u
                || geoData.parentHandle == DRW::NoHandle
                || (!dictionaryGraph
                    && (geoData.m_version > 2
                        || geoData.m_hostBlockHandle != geoData.parentHandle
                        || !geoData.reactorHandles.empty()
                        || geoData.reactorCount() != 0
                        || geoData.extensionDictionaryFlag() != 0u))
                || geoData.xDictHandle != 0u
                || geoData.hasDataStorageBinaryData()
                || !geoData.appData.empty() || !geoData.extData.empty()
                || !outputHandles.insert(geoData.handle).second)
                return fail("body, common metadata, owner, host pointer, or identity is outside the closed profile");

            const DRW_UnsupportedObject* sourceFrame = nullptr;
            const dx_data::StandardDwgFrameKey sourceKey{
                generation, geoData.handle};
            const auto raw = cData->m_opaqueDwgSourceFrames.find(sourceKey);
            if (raw == cData->m_opaqueDwgSourceFrames.end())
                return fail("typed record lacks a retained source frame");
            sourceFrame = &raw->second;
            if (!sourceFrame->m_isCustomClass || sourceFrame->m_isEntity
                || !sourceFrame->m_hasClassDefinition
                || sourceFrame->m_objectType != sourceClass->m_classNumber
                || !sameAsciiName(sourceFrame->m_className,
                                  sourceClass->m_className)
                || !sameAsciiName(sourceFrame->m_recordName,
                                  sourceClass->m_recordName))
                return fail("source frame/class binding mismatch");
            if (!sourceFrame->m_commonHandleDataValidated
                || !drwDwgCommonLinkEvidenceValidated(
                    sourceFrame->m_commonLinkEvidence))
                return fail("source frame common-link evidence is unvalidated");
            if (sourceFrame->m_parentHandle != geoData.parentHandle)
                return fail("source frame owner differs from typed GEODATA owner");
            if (sourceFrame->m_numReactors != geoData.reactorCount()
                || sourceFrame->m_reactorHandles != geoData.reactorHandles
                || sourceFrame->m_xDictHandle != geoData.xDictHandle
                || sourceFrame->m_xDictFlag != geoData.extensionDictionaryFlag()
                || sourceFrame->m_hasDataStorage != geoData.hasDataStorageBinaryData())
                return fail("source frame common links differ from typed GEODATA");

            std::size_t hostMatches = 0u;
            for (const DRW_Block_Record& block : cData->blockRecords) {
                if (block.handle == geoData.m_hostBlockHandle) {
                    if (!sameAsciiName(block.name, "*Model_Space"))
                        return fail("host pointer resolves to a non-model-space BLOCK_RECORD");
                    ++hostMatches;
                }
            }
            if (hostMatches != 1u)
                return fail("host pointer does not resolve to one model-space BLOCK_RECORD");
            m_extensionGeoDataHandles.push_back(geoData.handle);
            if (dictionaryGraph)
                m_dwgGeoDataGraphs.push_back({geoData.handle,
                    static_cast<std::uint32_t>(geoData.parentHandle),
                    geoData.m_hostBlockHandle});
        }
    } catch (...) {
        m_extensionGeoDataHandles.clear();
        m_dwgGeoDataGraphs.clear();
        return fail("allocation failure while preparing output bindings");
    }
    return m_extensionGeoDataHandles.size() == typedCount;
}

namespace {
namespace point_cloud_source {
using Physical = DRW_DxfPhysicalEntitySource;

const Physical* findRecord(const std::vector<Physical>& records,
                           const DRW_DxfPhysicalRecordSpan& begin) {
    const auto found = std::lower_bound(records.begin(), records.end(),
        begin.ordinal, [](const Physical& record, std::size_t ordinal) {
            return record.marker.ordinal < ordinal;
        });
    return found != records.end()
            && found->marker.ordinal == begin.ordinal
        ? &*found : nullptr;
}

// Erasing a matched handle rejects duplicate callbacks, including a callback
// from a BLOCK that already appeared in ENTITIES. The inventory must end empty.
template<typename Cloud>
struct Inventory {
    static constexpr bool extended = std::is_same_v<Cloud, DRW_PointCloudEx>;
    static constexpr auto type = extended ? DRW::POINTCLOUDEX : DRW::POINTCLOUD;
    std::unordered_map<std::uint32_t, const Cloud*> pending;

    bool collect(const dx_data& data) {
        std::unordered_set<const dx_ifaceBlock*> scanned;
        const auto scan = [&](const dx_ifaceBlock* block) {
            if (!block)
                return false;
            if (!scanned.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (!entity)
                    return false;
                if (entity->eType != type)
                    continue;
                const auto* cloud = dynamic_cast<const Cloud*>(entity);
                if (!cloud || typeid(*entity) != typeid(Cloud)
                    || cloud->handle == 0u || cloud->handle == DRW::NoHandle
                    || !pending.emplace(cloud->handle, cloud).second)
                    return false;
            }
            return true;
        };
        return scan(data.mBlock) && std::all_of(data.blocks.begin(), data.blocks.end(), scan);
    }

    bool bind(const Cloud& original, DRW::Version version) {
        const auto emitted = pending.find(original.handle);
        if (emitted == pending.end() || original.parentHandle != emitted->second->parentHandle)
            return false;
        if constexpr (extended) {
            if (!pointCloudExModelEqual(original, *emitted->second, version))
                return false;
        } else if (!pointCloudModelEqual(original, *emitted->second, version)) {
            return false;
        }
        pending.erase(emitted);
        return true;
    }

    template<typename Scope>
    const char* bindEntities(const Scope& scope, const dx_data& data,
                             std::uint64_t containerId, bool allowDefinitionReferences) {
        using Callback = DRW_DxfEntitiesCallback;
        constexpr auto callback = extended ? Callback::addPointCloudEx : Callback::addPointCloud;
        constexpr auto name = extended ? "POINTCLOUDEX" : "POINTCLOUD";
        const auto& certificate = scope.certificate;
        if (scope.container != &data
            || scope.generation != data.importGeneration
            || scope.containerId != containerId
            || !scope.physical || !scope.delivery || !scope.observed
            || !scope.context || !certificate
            || certificate->container != &data
            || certificate->generation != scope.generation
            || certificate->containerId != scope.containerId
            || certificate->section != scope.section
            || certificate->physical.get() != scope.physical.get()
            || certificate->delivery.get() != scope.delivery.get()
            || certificate->observed.get() != scope.observed.get()
            || scope.physical->status
                != DRW_DxfEntitiesSource::Status::Complete
            || scope.delivery->status
                != DRW_DxfEntitiesDeliverySource::Status::Complete
            || scope.delivery->completedEvents
                != scope.delivery->events.size()
            || scope.observed->size() != scope.delivery->events.size()
            || scope.physical->version != data.sourceVersion
            || scope.delivery->version != scope.physical->version
            || scope.delivery->binary != scope.physical->binary
            || !scope.context->captured
            || scope.context->sourceVersion != scope.physical->version
            || scope.context->binary != scope.physical->binary) {
            return extended
                ? "DXF ENTITIES source/delivery ownership is incomplete"
                : "DXF ENTITIES POINTCLOUD source/delivery ownership is incomplete";
        }
        std::unordered_set<std::size_t> matchedPhysical;
        for (std::size_t i = 0u; i < scope.delivery->events.size(); ++i) {
            const auto& event = scope.delivery->events[i];
            if (event.callback != callback)
                continue;
            const auto& observed = (*scope.observed)[i];
            if (event.origin
                    != DRW_DxfEntitiesDeliveryEvent::Origin::Parser
                || event.dispatch >= scope.delivery->dispatches.size()
                || !event.hasValue
                || event.entityType
                    != static_cast<std::int32_t>(type)
                || !observed.valueObserved || observed.modelUnavailable
                || !observed.model) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX event lacks an exact typed callback"
                    : "DXF ENTITIES POINTCLOUD event lacks an exact typed callback";
            }
            const auto& dispatch =
                scope.delivery->dispatches[event.dispatch];
            if (dispatch.events != 1u || dispatch.firstEvent != i) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX dispatch is not one-to-one"
                    : "DXF ENTITIES POINTCLOUD dispatch is not one-to-one";
            }
            const Physical* record = findRecord(
                scope.physical->records, dispatch.begin);
            if (record == nullptr
                || !pointCloudExDispatchMatchesRecord(
                    *record, dispatch.begin, dispatch.end)
                || !pointCloudPhysicalRecordValid(*record, name, data.sourceVersion,
                                                  scope.physical->binary)
                || !matchedPhysical.insert(record->marker.ordinal).second) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX event does not bind to one complete physical record"
                    : "DXF ENTITIES POINTCLOUD event does not bind to one complete physical record";
            }
            const DRW_Entity& observedModel = *observed.model;
            const auto* cloud = dynamic_cast<const Cloud*>(&observedModel);
            const bool identified = cloud && typeid(observedModel) == typeid(Cloud)
                && cloud->handle == event.handle && cloud->parentHandle == event.owner;
            if constexpr (extended) {
                if (!identified || !pointCloudExSourceFieldProfileComplete(
                        *record, *cloud, data.sourceVersion, scope.physical->binary)
                    || !bind(*cloud, data.sourceVersion))
                    return "DXF ENTITIES POINTCLOUDEX fields are outside the bounded profile or differ from its emitted model";
            } else {
                if (!identified)
                    return "DXF ENTITIES POINTCLOUD callback identity or owner differs from its dispatch";
                if (!pointCloudSourceFieldProfileComplete(
                        *record, *cloud, data.sourceVersion, scope.physical->binary,
                        allowDefinitionReferences))
                    return allowDefinitionReferences
                        ? "DXF ENTITIES POINTCLOUD fields or definition/reactor references are outside the classic graph profile"
                        : "DXF ENTITIES POINTCLOUD fields are outside the reference-free field profile";
                if (!bind(*cloud, data.sourceVersion))
                    return "DXF ENTITIES POINTCLOUD callback differs from its emitted model";
            }
        }
        for (const Physical& record : scope.physical->records) {
            if (dx_block_membership::equal(record.name, name)
                && matchedPhysical.count(record.marker.ordinal) != 1u) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX physical record has no unique typed callback"
                    : "DXF ENTITIES POINTCLOUD physical record has no unique typed callback";
            }
        }
        return nullptr;
    }
};

template<typename Source>
const char* bindExBlocks(const Source& source, const dx_data& data,
                         Inventory<DRW_PointCloudEx>& inventory) {
    using BlockCallback = DRW_DxfBlockCallback;
    for (const auto& blockEntry : source.blockSources) {
        const auto& row = blockEntry.second;
        if (!row.children || !row.delivery) {
            if (row.deliveryExpected) {
                return "DXF BLOCK POINTCLOUDEX source scope was not fully captured";
            }
            continue;
        }
        if (!row.closed || !row.beginPaired || !row.footerPaired
            || !row.deliveryFinished || row.deliveryPending
            || row.deliveryNext != row.delivery->events.size()
            || row.children->status
                != DRW_DxfBlockChildrenSource::Status::Complete
            || row.delivery->status
                != DRW_DxfBlockDeliverySource::Status::Complete
            || row.children->version != data.sourceVersion
            || row.delivery->version != row.children->version
            || row.delivery->binary != row.children->binary
            || row.children->blockHandle != blockEntry.first
            || row.delivery->blockHandle != blockEntry.first
            || row.pointCloudExModels.size()
                != row.pointCloudExModelOwners.size()) {
            return "DXF BLOCK point-cloud source/delivery closure is incomplete";
        }
        std::unordered_set<std::size_t> matchedPhysical;
        std::size_t blockCloudEvents = 0u;
        for (std::size_t i = 0u; i < row.delivery->events.size(); ++i) {
            const auto& event = row.delivery->events[i];
            if (event.callback != BlockCallback::addPointCloudEx)
                continue;
            ++blockCloudEvents;
            if (!event.hasValue
                || event.entityType
                    != static_cast<std::int32_t>(DRW::POINTCLOUDEX)
                || event.dispatch >= row.delivery->dispatches.size()) {
                return "DXF BLOCK POINTCLOUDEX event is malformed";
            }
            const auto& dispatch = row.delivery->dispatches[event.dispatch];
            const Physical* record = findRecord(
                row.children->records, dispatch.begin);
            const auto model = row.pointCloudExModels.find(event.dispatch);
            const auto owner = row.pointCloudExModelOwners.find(event.dispatch);
            if (dispatch.events != 1u || dispatch.firstEvent != i
                || record == nullptr
                || !pointCloudExDispatchMatchesRecord(
                    *record, dispatch.begin, dispatch.end)
                || !pointCloudExPhysicalRecordValid(
                    *record, row.children->version, row.children->binary)
                || !matchedPhysical.insert(record->marker.ordinal).second
                || model == row.pointCloudExModels.end()
                || owner == row.pointCloudExModelOwners.end()
                || !model->second || !owner->second
                || model->second.get() != owner->second.get()
                || model->second->handle != event.handle
                || model->second->parentHandle != event.owner
                || !pointCloudExSourceFieldProfileComplete(
                    *record, *model->second, row.children->version,
                    row.children->binary)
                || !inventory.bind(*model->second, row.children->version)) {
                return "DXF BLOCK POINTCLOUDEX fields are outside the bounded profile or differ from their output model";
            }
        }
        if (blockCloudEvents != row.pointCloudExModels.size()) {
            return "DXF BLOCK POINTCLOUDEX model snapshots do not match callbacks";
        }
        for (const Physical& record : row.children->records) {
            if (dx_block_membership::equal(record.name, "POINTCLOUDEX")
                && matchedPhysical.count(record.marker.ordinal) != 1u) {
                return "DXF BLOCK POINTCLOUDEX physical record has no unique typed callback";
            }
        }
    }
    return nullptr;
}

template<typename Cloud, typename Source>
bool bindSources(const dx_data& data, const Source& source, std::uint64_t containerId,
                 std::size_t& boundCount, const char*& failure,
                 bool allowDefinitionReferences = false) noexcept {
    constexpr bool extended = Inventory<Cloud>::extended;
    boundCount = 0u;
    failure = extended ? "incomplete DXF point-cloud source capture"
                       : "incomplete DXF POINTCLOUD source capture";
    if (data.sourceFormat != dx_source_format::DXF
        || data.importGeneration == 0u
        || !data.dxfReadOutcome.readReturned
        || data.dxfReadOutcome.readThrew
        || !data.dxfReadOutcome.operationSucceeded
        || data.dxfReadOutcome.error != DRW::BAD_NONE
        || source.generation != data.importGeneration
        || !source.closed || !source.successful || source.failed
        || source.contextFailed || source.reader != nullptr
        || source.entitiesCaptureFailed
        || source.entitiesDeliveryCaptureFailed
        || source.blockSourceCaptureFailed
        || source.blockChildrenCaptureFailed
        || source.blockDeliveryCaptureFailed
        || !containerId)
        return false;
    try {
        Inventory<Cloud> inventory;
        if (!inventory.collect(data)) {
            failure = extended
                ? "retained DXF POINTCLOUDEX output inventory is ambiguous"
                : "retained DXF POINTCLOUD output inventory is ambiguous";
            return false;
        }
        const auto count = inventory.pending.size();
        for (const auto& scope : source.entitiesDeliveries) {
            failure = inventory.bindEntities(scope, data, containerId, allowDefinitionReferences);
            if (failure)
                return false;
        }
        if constexpr (extended) {
            failure = bindExBlocks(source, data, inventory);
            if (failure)
                return false;
        }
        if (!inventory.pending.empty()) {
            failure = extended
                ? "DXF POINTCLOUDEX callbacks and emitted entity inventory differ"
                : "DXF POINTCLOUD callbacks and emitted entity inventory differ";
            return false;
        }
        boundCount = count;
        failure = nullptr;
        return true;
    } catch (...) {
        failure = extended
            ? "allocation failure while binding DXF POINTCLOUDEX source rows"
            : "allocation failure while binding DXF POINTCLOUD source rows";
        return false;
    }
}
} // namespace point_cloud_source
}

bool dx_iface::validateImportedDxfPointCloudExSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure) noexcept {
    data.pointCloudExSourceBindingAttempted = true;
    data.pointCloudExSourceBindingComplete = false;
    data.pointCloudExSourceFieldProfileComplete = false;
    data.pointCloudExSourceBoundEntities = 0u;
    if (!point_cloud_source::bindSources<DRW_PointCloudEx>(data, data.m_tableDxfSource,
            data.m_entitiesContainerIdentity.value, boundCount, failure))
        return false;
    data.pointCloudExSourceBoundEntities = boundCount;
    data.pointCloudExSourceFieldProfileComplete = true;
    data.pointCloudExSourceBindingComplete = true;
    return true;
}
