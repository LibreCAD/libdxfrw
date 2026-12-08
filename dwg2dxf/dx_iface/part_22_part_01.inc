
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
