
bool dx_iface::finalizeDwgDynamicBlockOutputGraphSet() const noexcept {
    if (!m_dwgDynamicBlockOutputInspected || dxfW == nullptr
        || cData == nullptr
        || !hasUnchangedDwgDynamicBlockOutputGraphSet())
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;
    const auto mapObjectHandle = [this, context](
            std::uint32_t source, std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u || source == DRW::NoHandle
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
        return bound && emitted != 0u && emitted != DRW::NoHandle;
    };
    for (const auto& block : m_dwgDynamicBlockOutputBlocks) {
        std::uint32_t emitted = 0u;
        if (!mapObjectHandle(block.first, emitted)
            || dxfW->getBlockRecordHandleToWrite(block.second) != emitted
            || !dxfW->dxfWriteRecordHasIdentity(
                emitted, "BLOCK_RECORD", "TABLES"))
            return false;
    }
    for (const auto& dictionary : m_dwgDynamicBlockOutputDictionaries) {
        std::uint32_t emitted = 0u, emittedOwner = 0u;
        if (!mapObjectHandle(dictionary.first, emitted)
            || !mapObjectHandle(dictionary.second, emittedOwner)
            || !dxfW->dxfWriteRecordHasIdentity(
                emitted, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner))
            return false;
    }
    for (const auto& source : m_dwgDynamicBlockOutputSources) {
        std::uint32_t emitted = 0u, owner = 0u;
        if (!mapObjectHandle(source.first, emitted)
            || !mapObjectHandle(source.second.ownerHandle, owner)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                source.first, emitted, source.second.recordName, "OBJECTS",
                owner))
            return false;
    }
    for (const DwgDynamicBlockEntityOutputSource& source :
         m_dwgDynamicBlockEntityOutputSources) {
        const auto owner = m_dwgDynamicBlockOutputBlocks.find(
            source.ownerBlockHandle);
        if (owner == m_dwgDynamicBlockOutputBlocks.end())
            return false;
        const std::uint32_t emitted =
            dxfW->remapEntityHandle(source.handle);
        const std::uint32_t emittedOwner =
            dxfW->getBlockRecordHandleToWrite(owner->second);
        if (emitted == 0u || emitted == DRW::NoHandle
            || emittedOwner == 0u || emittedOwner == DRW::NoHandle
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                source.handle, emitted, source.recordName, "BLOCKS",
                emittedOwner))
            return false;
    }
    return true;
}

bool dx_iface::hasUnchangedDwgSortEntsOutputSources() const noexcept {
    if (m_dwgSortEntsOutputSources.empty()
        && m_dwgOmittedSortEntsOutputSources.empty())
        return m_dwgSortEntsOutputSourceOwner == nullptr
            && m_dwgSortEntsOutputGeneration == 0u;
    if (cData == nullptr || cData != m_dwgSortEntsOutputSourceOwner
        || cData->importGeneration != m_dwgSortEntsOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || !cData->dwgReadOutcome.attempted
        || cData->sortEntsCaptureFailed
        || m_sortEmissionTables.size()
            != m_dwgSortEntsOutputSources.size()
        || cData->sortEntsTables.size()
            != cData->dwgSortEntsMemberships.size()
        || m_dwgSortEntsOutputSources.size()
                + m_dwgOmittedSortEntsOutputSources.size()
            > cData->sortEntsTables.size())
        return false;
    const DRW::Version sourceVersion = cData->sourceVersion;
    try {
        const auto tableEqual = [](const DRW_SortEntsTable& left,
                                   const DRW_SortEntsTable& right,
                                   DRW::Version version) {
            return standardDwgCommonEqual(left, right, version)
                && left.m_blockOwnerHandle == right.m_blockOwnerHandle
                && left.m_entityHandles == right.m_entityHandles
                && left.m_sortHandles == right.m_sortHandles;
        };
        std::unordered_map<std::uint32_t, const DRW_SortEntsTable*> tables;
        std::unordered_map<std::uint32_t, const DRW_DwgSortEntsMembership*>
            memberships;
        std::unordered_map<std::uint32_t, const DRW_SortEntsTable*> emissions;
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> blocks;
        tables.reserve(cData->sortEntsTables.size());
        memberships.reserve(cData->dwgSortEntsMemberships.size());
        emissions.reserve(m_sortEmissionTables.size());
        dictionaries.reserve(cData->dictionaries.size());
        blocks.reserve(cData->blockRecords.size());
        for (const DRW_SortEntsTable& table : cData->sortEntsTables)
            if (!tables.emplace(table.handle, &table).second)
                return false;
        for (const DRW_DwgSortEntsMembership& membership :
             cData->dwgSortEntsMemberships)
            if (!memberships.emplace(membership.m_tableHandle, &membership)
                     .second)
                return false;
        for (const DRW_SortEntsTable& emission : m_sortEmissionTables)
            if (!emissions.emplace(emission.handle, &emission).second)
                return false;
        for (const DRW_Dictionary& dictionary : cData->dictionaries)
            if (!dictionaries.emplace(dictionary.handle, &dictionary).second)
                return false;
        for (const DRW_Block_Record& block : cData->blockRecords)
            if (!blocks.emplace(block.handle, &block).second)
                return false;

        for (const auto& item : m_dwgSortEntsOutputSources) {
            const DwgSortEntsOutputSource& source = item.second;
            const auto currentIt = tables.find(source.table.handle);
            const auto membershipIt = memberships.find(source.table.handle);
            const auto emissionIt = emissions.find(source.table.handle);
            if (item.first != source.table.handle || currentIt == tables.end()
                || membershipIt == memberships.end()
                || emissionIt == emissions.end())
                return false;
            const DRW_SortEntsTable& current = *currentIt->second;
            const DRW_DwgSortEntsMembership& membership =
                *membershipIt->second;
            const DRW_SortEntsTable& currentEmission = *emissionIt->second;
            const auto currentDictionaryIt =
                dictionaries.find(source.ownerDictionary.handle);
            const auto currentBlockIt = blocks.find(source.ownerBlock.handle);
            const DRW_Dictionary* currentDictionary =
                currentDictionaryIt == dictionaries.end()
                    ? nullptr : currentDictionaryIt->second;
            const DRW_Block_Record* currentBlock =
                currentBlockIt == blocks.end() ? nullptr
                                               : currentBlockIt->second;
            if (current.handle != source.table.handle
                || !tableEqual(source.table, current, sourceVersion)
                || !tableEqual(source.emission, currentEmission,
                               sourceVersion)
                || membership.m_version != source.membership.m_version
                || membership.m_tableHandle != source.membership.m_tableHandle
                || membership.m_sourceOffset
                    != source.membership.m_sourceOffset
                || membership.m_sourceMapOrdinal
                    != source.membership.m_sourceMapOrdinal
                || membership.m_sourceOffsetSpace
                    != source.membership.m_sourceOffsetSpace
                || membership.m_hasSourceLocation
                    != source.membership.m_hasSourceLocation
                || membership.m_complete != source.membership.m_complete
                || membership.m_encodedType != source.membership.m_encodedType
                || membership.m_resolvedType
                    != source.membership.m_resolvedType
                || membership.m_recordName != source.membership.m_recordName
                || membership.m_className != source.membership.m_className
                || membership.m_classStreamOrdinal
                    != source.membership.m_classStreamOrdinal
                || membership.m_blockOwnerHandle
                    != source.membership.m_blockOwnerHandle
                || membership.m_entries.size()
                    != source.membership.m_entries.size()
                || currentDictionary == nullptr
                || !standardDwgModelsEqual(source.ownerDictionary,
                    *currentDictionary, sourceVersion,
                    dwgObjType::DICTIONARY)
                || currentBlock == nullptr
                || !standardDwgCommonEqual(source.ownerBlock, *currentBlock,
                                            sourceVersion)
                || source.ownerBlock.xDictHandle
                    != currentBlock->xDictHandle
                || source.ownerBlock.handle != source.table.m_blockOwnerHandle
                || source.ownerDictionary.handle != source.table.parentHandle
                || source.ownerDictionary.parentHandle
                    != source.ownerBlock.handle
                || source.ownerBlock.xDictHandle
                    != source.ownerDictionary.handle)
                return false;
            const auto ownerFrame = cData->m_standardDwgObjectFrames.find(
                {cData->importGeneration, source.ownerDictionary.handle});
            const DRW_Dictionary* ownerFrameBaseline =
                ownerFrame != cData->m_standardDwgObjectFrames.end()
                    && ownerFrame->second.typedBaseline
                ? dynamic_cast<const DRW_Dictionary*>(
                    ownerFrame->second.typedBaseline.get())
                : nullptr;
            if (ownerFrame == cData->m_standardDwgObjectFrames.end()
                || ownerFrame->second.generation != cData->importGeneration
                || !ownerFrame->second.payloadMatched
                || ownerFrameBaseline == nullptr
                || ownerFrame->second.raw.m_handle
                    != source.ownerDictionary.handle
                || ownerFrame->second.raw.m_objectType
                    != dwgObjType::DICTIONARY
                || ownerFrame->second.raw.m_version != sourceVersion
                || ownerFrame->second.raw.m_isEntity
                || ownerFrame->second.raw.m_isCustomClass
                || !ownerFrame->second.raw.m_recordName.empty()
                || !ownerFrame->second.raw.m_className.empty()
                || !standardDwgModelsEqual(
                    *ownerFrameBaseline, source.ownerDictionary,
                    sourceVersion, dwgObjType::DICTIONARY))
                return false;
            for (std::size_t index = 0u;
                 index < source.membership.m_entries.size(); ++index) {
                const auto& left = source.membership.m_entries[index];
                const auto& right = membership.m_entries[index];
                if (left.m_entityHandle != right.m_entityHandle
                    || left.m_sortHandle != right.m_sortHandle
                    || left.m_ordinal != right.m_ordinal
                    || left.m_sortFallsBackToEntity
                        != right.m_sortFallsBackToEntity)
                    return false;
            }
            const auto frame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, source.table.handle});
            if (source.objectType != source.membership.m_resolvedType
                || !source.membership.m_classStreamOrdinal.has_value()
                || !asciiIdentifierEquals(source.recordName,
                                          "SORTENTSTABLE")
                || source.className != "AcDbSortentsTable"
                || frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_handle != source.table.handle
                || frame->second.m_objectType != source.objectType
                || frame->second.m_version != sourceVersion
                || !asciiIdentifierEquals(frame->second.m_recordName,
                                          source.recordName)
                || frame->second.m_className != source.className)
                return false;
        }
        for (const auto& item : m_dwgOmittedSortEntsOutputSources) {
            const DwgOmittedSortEntsOutputSource& source = item.second;
            const auto currentIt = tables.find(source.table.handle);
            const auto membershipIt = memberships.find(source.table.handle);
            const auto dictionaryIt =
                dictionaries.find(source.ownerDictionary.handle);
            const auto blockIt = blocks.find(source.ownerBlock.handle);
            const auto projectionIt = m_sortDictionaryOutputs.find(
                source.ownerDictionary.handle);
            if (item.first != source.table.handle
                || currentIt == tables.end()
                || membershipIt == memberships.end()
                || dictionaryIt == dictionaries.end()
                || blockIt == blocks.end()
                || projectionIt == m_sortDictionaryOutputs.end())
                return false;
            const DRW_SortEntsTable& current = *currentIt->second;
            const DRW_DwgSortEntsMembership& membership =
                *membershipIt->second;
            const DRW_Dictionary& currentDictionary = *dictionaryIt->second;
            const DRW_Block_Record& currentBlock = *blockIt->second;
            const auto dictionaryFrame =
                cData->m_standardDwgObjectFrames.find(
                    {cData->importGeneration,
                     source.ownerDictionary.handle});
            const DRW_Dictionary* dictionaryBaseline =
                dictionaryFrame != cData->m_standardDwgObjectFrames.end()
                    && dictionaryFrame->second.typedBaseline
                ? dynamic_cast<const DRW_Dictionary*>(
                    dictionaryFrame->second.typedBaseline.get())
                : nullptr;
            const auto tableFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, source.table.handle});
            const std::string ownerName = layoutSymbolKey(
                currentBlock.name);
            const std::size_t sortEntryCount = std::count_if(
                source.ownerDictionary.m_entries.begin(),
                source.ownerDictionary.m_entries.end(),
                [&source](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS"
                        && entry.m_handle == source.table.handle;
                });
            const std::size_t allSortEntryCount = std::count_if(
                source.ownerDictionary.m_entries.begin(),
                source.ownerDictionary.m_entries.end(), [](
                    const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS";
                });
            DRW_Dictionary expectedProjection = source.ownerDictionary;
            expectedProjection.m_entries.erase(std::remove_if(
                expectedProjection.m_entries.begin(),
                expectedProjection.m_entries.end(), [](
                    const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS";
                }), expectedProjection.m_entries.end());
            const bool sourceProjectionMatches =
                sortEntryCount == 1u && allSortEntryCount == 1u
                && standardDwgModelsEqual(
                    expectedProjection, source.projectedOwnerDictionary,
                    sourceVersion, dwgObjType::DICTIONARY)
                && standardDwgModelsEqual(
                    expectedProjection, projectionIt->second,
                    sourceVersion, dwgObjType::DICTIONARY);
            if (!tableEqual(source.table, current, sourceVersion)
                || !current.m_entityHandles.empty()
                || !current.m_sortHandles.empty()
                || current.m_blockOwnerHandle
                    != source.ownerBlock.handle
                || current.parentHandle
                    != source.ownerDictionary.handle
                || current.xDictHandle != 0u
                || !current.extData.empty()
                || !current.appData.empty()
                || (!current.reactorHandles.empty()
                    && current.reactorHandles
                        != std::vector<std::uint32_t>{
                            source.ownerDictionary.handle})
                || !membership.m_complete
                || !membership.m_hasSourceLocation
                || !membership.m_classStreamOrdinal.has_value()
                || !source.membership.m_complete
                || !source.membership.m_hasSourceLocation
                || !source.membership.m_classStreamOrdinal.has_value()
                || membership.m_version != sourceVersion
                || membership.m_version != source.membership.m_version
                || membership.m_tableHandle != source.table.handle
                || membership.m_tableHandle
                    != source.membership.m_tableHandle
                || membership.m_sourceOffset
                    != source.membership.m_sourceOffset
                || membership.m_sourceMapOrdinal
                    != source.membership.m_sourceMapOrdinal
                || membership.m_sourceOffsetSpace
                    != source.membership.m_sourceOffsetSpace
                || membership.m_hasSourceLocation
                    != source.membership.m_hasSourceLocation
                || membership.m_complete != source.membership.m_complete
                || membership.m_encodedType
                    != source.membership.m_encodedType
                || membership.m_resolvedType
                    != source.membership.m_resolvedType
                || membership.m_classStreamOrdinal
                    != source.membership.m_classStreamOrdinal
                || membership.m_recordName != "SORTENTSTABLE"
                || membership.m_recordName
                    != source.membership.m_recordName
                || membership.m_className != "AcDbSortentsTable"
                || membership.m_className != source.membership.m_className
                || membership.m_blockOwnerHandle
                    != source.ownerBlock.handle
                || membership.m_blockOwnerHandle
                    != source.membership.m_blockOwnerHandle
                || !membership.m_entries.empty()
                || !source.membership.m_entries.empty()
                || !sourceProjectionMatches
                || !standardDwgModelsEqual(
                    source.ownerDictionary, currentDictionary,
                    sourceVersion, dwgObjType::DICTIONARY)
                || !standardDwgCommonEqual(
                    source.ownerBlock, currentBlock, sourceVersion)
                || currentBlock.xDictHandle
                    != source.ownerDictionary.handle
                || currentDictionary.parentHandle
                    != currentBlock.handle
                || source.ownerBlock.handle
                    != source.table.m_blockOwnerHandle
                || source.ownerDictionary.handle
                    != source.table.parentHandle
                || source.ownerDictionary.parentHandle
                    != source.ownerBlock.handle
                || source.ownerBlock.xDictHandle
                    != source.ownerDictionary.handle
                || source.objectType != membership.m_resolvedType
                || !asciiIdentifierEquals(source.recordName,
                                          "SORTENTSTABLE")
                || source.className != "AcDbSortentsTable"
                || ownerName.empty() || ownerName == "*MODEL_SPACE"
                || ownerName == "*PAPER_SPACE"
                || dictionaryBaseline == nullptr
                || dictionaryFrame == cData->m_standardDwgObjectFrames.end()
                || dictionaryFrame->second.generation
                    != cData->importGeneration
                || !dictionaryFrame->second.payloadMatched
                || dictionaryFrame->second.raw.m_handle
                    != source.ownerDictionary.handle
                || dictionaryFrame->second.raw.m_objectType
                    != dwgObjType::DICTIONARY
                || dictionaryFrame->second.raw.m_version != sourceVersion
                || dictionaryFrame->second.raw.m_isEntity
                || dictionaryFrame->second.raw.m_isCustomClass
                || !dictionaryFrame->second.raw.m_recordName.empty()
                || !dictionaryFrame->second.raw.m_className.empty()
                || !standardDwgModelsEqual(
                    *dictionaryBaseline, source.ownerDictionary,
                    sourceVersion, dwgObjType::DICTIONARY)
                || tableFrame == cData->m_opaqueDwgSourceFrames.end()
                || tableFrame->second.m_handle != source.table.handle
                || tableFrame->second.m_objectType != source.objectType
                || tableFrame->second.m_version != sourceVersion
                || !asciiIdentifierEquals(
                    tableFrame->second.m_recordName, source.recordName)
                || tableFrame->second.m_className != source.className)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgSortEntsOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgSortEntsOutputInspected = false;
    if (m_dwgSortEntsOutputSources.empty()
        && m_dwgOmittedSortEntsOutputSources.empty())
        return true;
    if (dxfW == nullptr || cData == nullptr
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || view.version != cData->sourceVersion
        || !hasUnchangedDwgSortEntsOutputSources()) {
        if (debug)
            std::cerr << "SORTENTSTABLE output binding rejected: source snapshot"
                      << '\n';
        return false;
    }
    try {
        const auto reject = [debug](const char* stage) {
            if (debug)
                std::cerr << "SORTENTSTABLE output binding rejected: "
                          << stage << '\n';
            return false;
        };
        struct ExpectedOutput {
            std::uint32_t sourceHandle{0u};
            std::uint32_t emittedTable{0u};
            std::uint32_t emittedDictionary{0u};
            std::uint32_t emittedBlock{0u};
            DRW_SortEntsTable table;
            DRW_Dictionary dictionary;
        };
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

        const auto mapBlockOwner = [this](
                const DRW_Block_Record& source,
                std::uint32_t& emitted) {
            if (asciiIdentifierEquals(source.name, "*MODEL_SPACE")) {
                emitted = DRW::DxfModelSpaceBlockRecordHandle;
                return true;
            }
            if (asciiIdentifierEquals(source.name, "*PAPER_SPACE")) {
                emitted = DRW::DxfPaperSpaceBlockRecordHandle;
                return true;
            }
            emitted = dxfW->getBlockRecordHandleToWrite(source.name);
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        std::vector<ExpectedOutput> expected;
        std::unordered_map<std::uint32_t, std::size_t> tableIndices;
        std::unordered_map<std::uint32_t, std::size_t> dictionaryIndices;
        std::unordered_set<std::uint32_t> emittedIdentities;
        const std::size_t sourceCount =
            m_dwgSortEntsOutputSources.size();
        expected.reserve(sourceCount);
        tableIndices.reserve(sourceCount);
        dictionaryIndices.reserve(sourceCount);
        emittedIdentities.reserve(sourceCount * 3u);
        for (const auto& item : m_dwgSortEntsOutputSources) {
            const DwgSortEntsOutputSource& source = item.second;
            ExpectedOutput output;
            output.sourceHandle = source.table.handle;
            if (item.first != source.table.handle
                || !mapHandle(source.table.handle, output.emittedTable)
                || !mapHandle(source.table.parentHandle,
                              output.emittedDictionary)
                || source.ownerBlock.handle
                    != source.table.m_blockOwnerHandle
                || !mapBlockOwner(source.ownerBlock, output.emittedBlock))
                return reject("source handle remapping");
            const bool tableIdentity = dxfW->dxfWriteRecordHasIdentity(
                output.emittedTable, "SORTENTSTABLE", "OBJECTS");
            const bool tableOwner = dxfW->dxfWriteRecordHasOwner(
                output.emittedTable, output.emittedDictionary);
            const bool dictionaryIdentity = dxfW->dxfWriteRecordHasIdentity(
                output.emittedDictionary, "DICTIONARY", "OBJECTS");
            const bool dictionaryOwner = dxfW->dxfWriteRecordHasOwner(
                output.emittedDictionary, output.emittedBlock);
            const bool blockIdentity = dxfW->dxfWriteRecordHasIdentity(
                output.emittedBlock, "BLOCK_RECORD", "TABLES");
            const bool tableUnique = dxfW->dxfWriteRecordHandleCount(
                output.emittedTable) == 1u;
            const bool dictionaryUnique = dxfW->dxfWriteRecordHandleCount(
                output.emittedDictionary) == 1u;
            const bool blockUnique = dxfW->dxfWriteRecordHandleCount(
                output.emittedBlock) == 1u;
            const bool uniqueIdentities =
                output.emittedTable != output.emittedDictionary
                && output.emittedTable != output.emittedBlock
                && output.emittedDictionary != output.emittedBlock
                && emittedIdentities.insert(output.emittedTable).second
                && emittedIdentities.insert(
                    output.emittedDictionary).second
                && emittedIdentities.insert(output.emittedBlock).second;
            if (!uniqueIdentities || !tableIdentity || !tableOwner
                || !dictionaryIdentity || !dictionaryOwner || !blockIdentity
                || !tableUnique || !dictionaryUnique || !blockUnique) {
                if (debug)
                    std::cerr << "SORTENTSTABLE staged roles: source="
                              << output.sourceHandle << " emitted=("
                              << output.emittedTable << ','
                              << output.emittedDictionary << ','
                              << output.emittedBlock << ") identity=("
                              << tableIdentity << ',' << dictionaryIdentity
                              << ',' << blockIdentity << ") owner=("
                              << tableOwner << ',' << dictionaryOwner
                              << ") unique=(" << tableUnique << ','
                              << dictionaryUnique << ',' << blockUnique
                              << ',' << uniqueIdentities << ")\n";
                return reject(
                    "emitted SORTENTSTABLE, DICTIONARY or BLOCK_RECORD identity/owner");
            }

            output.table = source.emission;
            if (!mapHandle(output.table.handle, output.table.handle)
                || !mapHandle(output.table.parentHandle,
                              output.table.parentHandle)
                || !mapBlockOwner(source.ownerBlock,
                                  output.table.m_blockOwnerHandle)
                || output.table.handle != output.emittedTable
                || output.table.parentHandle != output.emittedDictionary
                || output.table.m_blockOwnerHandle != output.emittedBlock)
                return reject("projected SORTENTSTABLE identity mapping");
            for (std::uint32_t& reactor : output.table.reactorHandles)
                if (!mapHandle(reactor, reactor))
                    return reject("SORTENTSTABLE reactor mapping");
            for (std::uint32_t& handle : output.table.m_entityHandles) {
                handle = dxfW->remapEntityHandle(handle);
                if (handle == 0u || handle == DRW::NoHandle
                    || dxfW->dxfWriteRecordHandleCount(handle) != 1u
                    || !dxfW->dxfWriteRecordHasOwner(
                        handle, output.emittedBlock))
                    return reject("SORTENTSTABLE target identity/owner");
            }
            output.table.setDwgCommonObjectState(0, 0u, false);
            output.table.setDwgCommonLinkTailValidated(false);
            if (!output.table.reactorHandles.empty()) {
                std::list<DRW_Variant> reactors;
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const std::uint32_t handle :
                     output.table.reactorHandles)
                    reactors.emplace_back(330,
                        UTF8STRING(proxyHandleString(handle)));
                reactors.emplace_back(102, UTF8STRING("}"));
                output.table.appData.push_front(std::move(reactors));
            }

            output.dictionary = source.ownerDictionary;
            if (m_selectedDwgAssociativeSource == cData) {
                const auto projection =
                    m_selectedDwgAssociativeDictionaryOutputs.find(
                        output.dictionary.handle);
                if (projection
                    != m_selectedDwgAssociativeDictionaryOutputs.end())
                    output.dictionary = projection->second;
            }
            if (!mapHandle(output.dictionary.handle,
                           output.dictionary.handle)
                || output.dictionary.parentHandle
                    != source.ownerBlock.handle)
                return reject(
                    "SORTENTSTABLE owner DICTIONARY identity mapping");
            output.dictionary.parentHandle = output.emittedBlock;
            if (output.dictionary.xDictHandle != 0u
                && !mapHandle(output.dictionary.xDictHandle,
                              output.dictionary.xDictHandle))
                return reject(
                    "SORTENTSTABLE owner DICTIONARY xdictionary mapping");
            for (std::uint32_t& reactor : output.dictionary.reactorHandles)
                if (!mapHandle(reactor, reactor))
                    return reject(
                        "SORTENTSTABLE owner DICTIONARY reactor mapping");
            for (DRW_Dictionary::Entry& entry :
                 output.dictionary.m_entries) {
                if (!mapHandle(entry.m_handle, entry.m_handle))
                    return reject(
                        "SORTENTSTABLE owner DICTIONARY entry mapping");
                if (entry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified)
                    entry.m_dxfHandleCode = output.dictionary.hardOwner
                        ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                        : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
            }
            if (output.dictionary.handle != output.emittedDictionary)
                return reject(
                    "SORTENTSTABLE owner DICTIONARY mapped identity");
            output.dictionary.setDwgCommonObjectState(0, 0u, false);
            output.dictionary.setDwgCommonLinkTailValidated(false);
            if (!output.dictionary.reactorHandles.empty()) {
                std::list<DRW_Variant> reactors;
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const std::uint32_t handle :
                     output.dictionary.reactorHandles)
                    reactors.emplace_back(330,
                        UTF8STRING(proxyHandleString(handle)));
                reactors.emplace_back(102, UTF8STRING("}"));
                output.dictionary.appData.push_front(std::move(reactors));
            }

            const std::size_t index = expected.size();
            if (!tableIndices.emplace(output.emittedTable, index).second
                || !dictionaryIndices.emplace(
                    output.emittedDictionary, index).second)
                return reject(
                    "duplicate emitted SORTENTSTABLE owner identities");
            expected.push_back(std::move(output));
        }

        std::vector<std::size_t> tableSeen(expected.size(), 0u);
        std::vector<std::size_t> dictionarySeen(expected.size(), 0u);
        dx_standard_output::Decoder decoder(view);
        bool namesMatch = true;
        const char* failingStage = "selected output record inventory";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const auto table = tableIndices.find(handle);
                const auto dictionary = dictionaryIndices.find(handle);
                if ((table != tableIndices.end()
                        && !asciiIdentifierEquals(name, "SORTENTSTABLE"))
                    || (dictionary != dictionaryIndices.end()
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return table != tableIndices.end()
                    || dictionary != dictionaryIndices.end();
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                const auto table = tableIndices.find(shape.handle);
                if (table != tableIndices.end()) {
                    failingStage = "SORTENTSTABLE output body";
                    const std::size_t index = table->second;
                    if (++tableSeen[index] != 1u
                        || shape.kind != dx_standard_output::Family::Other)
                        return false;
                    return decoder.decodeRecord<DRW_SortEntsTable>(
                        body, [&](const DRW_SortEntsTable& actual) {
                            const DRW_SortEntsTable& expectedTable =
                                expected[index].table;
                            const bool commonEqual =
                                standardDwgCommonEqual(
                                    expectedTable, actual,
                                    cData->sourceVersion);
                            const bool ownerEqual = commonEqual
                                && actual.m_blockOwnerHandle
                                    == expectedTable.m_blockOwnerHandle;
                            const bool entitiesEqual = ownerEqual
                                && actual.m_entityHandles
                                    == expectedTable.m_entityHandles;
                            const bool sortsEqual = entitiesEqual
                                && actual.m_sortHandles
                                    == expectedTable.m_sortHandles;
                            if (debug && !sortsEqual)
                                std::cerr
                                    << "SORTENTSTABLE body comparison: common="
                                    << commonEqual
                                    << " owner=" << ownerEqual
                                    << " entities=" << entitiesEqual
                                    << " sorts=" << sortsEqual
                                    << " source="
                                    << expected[index].sourceHandle
                                    << " expected=(" << expectedTable.handle
                                    << ',' << expectedTable.parentHandle << ','
                                    << expectedTable.m_blockOwnerHandle << ','
                                    << expectedTable.m_entityHandles.size()
                                    << ',' << expectedTable.m_sortHandles.size()
                                    << ") actual=(" << actual.handle << ','
                                    << actual.parentHandle << ','
                                    << actual.m_blockOwnerHandle << ','
                                    << actual.m_entityHandles.size() << ','
                                    << actual.m_sortHandles.size() << ")\n";
                            return sortsEqual;
                        });
                }

                const auto dictionary =
                    dictionaryIndices.find(shape.handle);
                if (dictionary == dictionaryIndices.end())
                    return false;
                failingStage = "SORTENTSTABLE owner DICTIONARY output body";
                const std::size_t index = dictionary->second;
                if (++dictionarySeen[index] != 1u
                    || shape.kind
                        != dx_standard_output::Family::Dictionary)
                    return false;
                return decoder.decodeRecord<DRW_Dictionary>(body,
                    [&](const DRW_Dictionary& actual) {
                        if (!standardDwgModelsEqual(
                                expected[index].dictionary, actual,
                                cData->sourceVersion,
                                dwgObjType::DICTIONARY))
                            return false;
                        std::size_t sortEntries = 0u;
                        for (const DRW_Dictionary::Entry& entry :
                             actual.m_entries) {
                            if (layoutSymbolKey(entry.m_name)
                                != "ACAD_SORTENTS")
                                continue;
                            if (entry.m_handle
                                != expected[index].emittedTable)
                                return false;
                            ++sortEntries;
                        }
                        return sortEntries == 1u;
                    });
            });
        if (!inspected || !namesMatch)
            return reject(failingStage);
        for (std::size_t index = 0u; index < expected.size(); ++index)
            if (tableSeen[index] != 1u || dictionarySeen[index] != 1u)
                return reject(
                    "selected SORTENTSTABLE/DICTIONARY output count");
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return reject("omitted SORTENTSTABLE output context");
        std::unordered_set<std::uint32_t> omittedTables;
        std::unordered_set<std::uint32_t> omittedDictionaries;
        omittedTables.reserve(m_dwgOmittedSortEntsOutputSources.size());
        omittedDictionaries.reserve(
            m_dwgOmittedSortEntsOutputSources.size());
        for (auto& item : m_dwgOmittedSortEntsOutputSources) {
            DwgOmittedSortEntsOutputSource& source = item.second;
            source.emittedTable = 0u;
            source.emittedDictionary = 0u;
            source.emittedBlock = 0u;
            std::uint32_t omittedTable = 0u;
            std::uint32_t emittedDictionary = 0u;
            std::uint32_t emittedBlock = 0u;
            if (item.first != source.table.handle
                || context->ambiguousSourceHandles.count(
                    source.table.handle) != 0u
                || !mapHandle(source.table.handle, omittedTable)
                || !mapHandle(source.ownerDictionary.handle,
                              emittedDictionary)
                || !mapBlockOwner(source.ownerBlock, emittedBlock)
                || !omittedTables.insert(omittedTable).second
                || !omittedDictionaries.insert(
                    emittedDictionary).second)
                return reject("omitted SORTENTSTABLE source/output mapping");
            const bool tableAbsent =
                dxfW->dxfWriteRecordHandleCount(omittedTable) == 0u;
            const bool dictionaryPresent =
                dxfW->dxfWriteRecordHandleCount(emittedDictionary) == 1u
                && dxfW->dxfWriteRecordHasIdentity(
                    emittedDictionary, "DICTIONARY", "OBJECTS")
                && dxfW->dxfWriteRecordHasOwner(
                    emittedDictionary, emittedBlock);
            const bool blockPresent =
                dxfW->dxfWriteRecordHandleCount(emittedBlock) == 1u
                && dxfW->dxfWriteRecordHasIdentity(
                    emittedBlock, "BLOCK_RECORD", "TABLES");
            if (!tableAbsent || !dictionaryPresent || !blockPresent) {
                if (debug)
                    std::cerr
                        << "SORTENTSTABLE no-op output roles: source="
                        << source.table.handle << " omitted=" << omittedTable
                        << " dictionary=" << emittedDictionary
                        << " block=" << emittedBlock << " absent="
                        << tableAbsent << " dictionary-role="
                        << dictionaryPresent << " block-role=" << blockPresent
                        << '\n';
                return reject("empty named-block table omission/owner output roles");
            }
            source.emittedTable = omittedTable;
            source.emittedDictionary = emittedDictionary;
            source.emittedBlock = emittedBlock;
        }
        m_dwgSortEntsOutputInspected = true;
        return true;
    } catch (...) {
        m_dwgSortEntsOutputInspected = false;
        if (debug)
            std::cerr << "SORTENTSTABLE output binding rejected: exception"
                      << '\n';
        return false;
    }
}

bool dx_iface::hasAc1024ReactorPlotStyleSource(const dx_data& data,
        const DRW_DictionaryWithDefault& dictionary,
        const DRW_AcDbPlaceholder& placeholder) noexcept {
    const dx_data::StandardDwgFrameKey dictionaryKey{data.importGeneration, dictionary.handle};
    const dx_data::StandardDwgFrameKey placeholderKey{data.importGeneration, placeholder.handle};
    const auto dictFrame = data.m_opaqueDwgSourceFrames.find(dictionaryKey);
    const auto placeFrame = data.m_opaqueDwgSourceFrames.find(placeholderKey);
    return data.importGeneration != 0u
        && dictionary.reactorCount() == 1 && placeholder.reactorCount() == 1
        && dictionary.extensionDictionaryFlag() == 1u
        && placeholder.extensionDictionaryFlag() == 1u
        && !dictionary.hasDataStorageBinaryData()
        && !placeholder.hasDataStorageBinaryData()
        && dictionary.pendingAppIdResolutions.empty()
        && dictionary.pendingLayerRefResolutions.empty()
        && placeholder.pendingAppIdResolutions.empty()
        && placeholder.pendingLayerRefResolutions.empty()
        && dictionary.cloning == 1 && dictionary.hardOwner == 0
        && dictFrame != data.m_opaqueDwgSourceFrames.end()
        && placeFrame != data.m_opaqueDwgSourceFrames.end()
        && data.m_opaqueDwgSourceFrameIdentities.count(dictionaryKey) == 1u
        && data.m_opaqueDwgSourceFrameIdentities.count(placeholderKey) == 1u
        && dictFrame->second.m_handle == dictionary.handle
        && placeFrame->second.m_handle == placeholder.handle
        && dictFrame->second.m_objectOffset != placeFrame->second.m_objectOffset
        && exactModernClassSourceMatches(data, dictFrame->second,
            "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1, DRW::AC1024)
        && exactAc1027ClassFrameCensus(data.m_opaqueDwgSourceFrames,
            data.importGeneration, dictFrame->second, 1u)
        && ((dx_ac1024_plotstyle_wire::matchesOneReactor(dictFrame->second, true,
                data.namedObjectDictionary.handle, placeholder.handle)
             && dx_ac1024_plotstyle_wire::matchesOneReactor(placeFrame->second, false,
                dictionary.handle, placeholder.handle))
            || (dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(dictFrame->second, true,
                data.namedObjectDictionary.handle, placeholder.handle)
             && dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(placeFrame->second, false,
                dictionary.handle, placeholder.handle)));
}

bool dx_iface::hasUnchangedDwgDictionaryDefaultOutputSources() const noexcept {
    if (m_dwgDictionaryDefaultOutputSources.empty())
        return m_dwgDictionaryDefaultOutputSourceOwner == nullptr
            && m_dwgDictionaryDefaultOutputSourceVersion == DRW::UNKNOWNV
            && m_dwgDictionaryDefaultOutputGeneration == 0u;
    if (cData == nullptr
        || cData != m_dwgDictionaryDefaultOutputSourceOwner
        || cData->importGeneration
            != m_dwgDictionaryDefaultOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion
            != m_dwgDictionaryDefaultOutputSourceVersion
        || (m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1015
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1018
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1021
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1024
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1027)
        || !cData->hasSingleSuccessfulDictionaryDefaultImport()
        || !cData->hasNamedObjectDictionary
        || m_dwgDictionaryDefaultOutputSources.size() != 1u
        || cData->dictionaryWithDefaults.size() != 1u
        || cData->placeholders.size() != 1u
        || m_extensionDictionaryWithDefaultHandles.size() != 1u
        || m_extensionPlaceholderHandles.size() != 1u)
        return false;
    try {
        const auto& source =
            *m_dwgDictionaryDefaultOutputSources.begin();
        const DwgDictionaryDefaultOutputSource& proof = source.second;
        const bool ac1024NoReactors =
            m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1024
            && proof.dictionary.reactorHandles.empty()
            && proof.placeholder.reactorHandles.empty();
        if (source.first != proof.dictionary.handle
            || m_extensionDictionaryWithDefaultHandles.front()
                != proof.dictionary.handle
            || m_extensionPlaceholderHandles.front()
                != proof.placeholder.handle
            || proof.dictionary.m_defaultEntryHandle
                != proof.placeholder.handle
            || !standardDwgModelsEqual(
                proof.dictionary, cData->dictionaryWithDefaults.front(),
                m_dwgDictionaryDefaultOutputSourceVersion,
                dwgObjType::DICTIONARY)
            || proof.dictionary.m_defaultEntryHandle
                != cData->dictionaryWithDefaults.front()
                    .m_defaultEntryHandle
            || !standardDwgCommonEqual(
                proof.placeholder, cData->placeholders.front(),
                m_dwgDictionaryDefaultOutputSourceVersion)
            || !standardDwgModelsEqual(
                proof.namedObjectDictionary,
                cData->namedObjectDictionary,
                m_dwgDictionaryDefaultOutputSourceVersion,
                dwgObjType::DICTIONARY))
            return false;

        const auto rootMatches = static_cast<std::size_t>(std::count_if(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [&proof](const DRW_Dictionary::Entry& entry) {
                return layoutSymbolKey(entry.m_name)
                        == "ACAD_PLOTSTYLENAME"
                    && entry.m_handle == proof.dictionary.handle;
            }));
        if (rootMatches != 1u
            || proof.dictionary.parentHandle
                != proof.namedObjectDictionary.handle
            || proof.dictionary.m_entries.size() != 1u
            || proof.dictionary.m_entries.front().m_name != "Normal"
            || proof.dictionary.m_entries.front().m_handle
                != proof.placeholder.handle
            || proof.placeholder.parentHandle != proof.dictionary.handle
            || ((m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027 || ac1024NoReactors)
                ? !proof.dictionary.reactorHandles.empty()
                : proof.dictionary.reactorHandles != std::vector<std::uint32_t>{proof.namedObjectDictionary.handle})
            || ((m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027 || ac1024NoReactors)
                ? !proof.placeholder.reactorHandles.empty()
                : proof.placeholder.reactorHandles != std::vector<std::uint32_t>{proof.dictionary.handle}))
            return false;

        const auto frameMatches = [this](
                std::uint32_t handle, int objectType,
                const std::string& recordName,
                const std::string& className, bool customClass) {
            const auto found = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, handle});
            return found != cData->m_opaqueDwgSourceFrames.end()
                && found->second.m_handle == handle
                && found->second.m_objectType == objectType
                && found->second.m_version
                    == m_dwgDictionaryDefaultOutputSourceVersion
                && found->second.m_isCustomClass == customClass
                && !found->second.m_isEntity
                && found->second.m_recordName == recordName
                && found->second.m_className == className;
        };
        if (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027) {
            const auto dictFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.dictionary.handle});
            const auto placeFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.placeholder.handle});
            if (dictFrame == cData->m_opaqueDwgSourceFrames.end()
                || placeFrame == cData->m_opaqueDwgSourceFrames.end()
                || proof.dictionary.cloning != 1 || proof.dictionary.hardOwner != 0
                || !exactAc1027ClassSourceMatches(*cData, dictFrame->second,
                    "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1)
                || !exactAc1027ClassFrameCensus(cData->m_opaqueDwgSourceFrames,
                    cData->importGeneration, dictFrame->second, 1u)
                || !dx_ac1027_plotstyle_wire::matches(dictFrame->second, true,
                    proof.namedObjectDictionary.handle, proof.placeholder.handle)
                || !dx_ac1027_plotstyle_wire::matches(placeFrame->second, false,
                    proof.dictionary.handle, proof.placeholder.handle))
                return false;
        }
        if (ac1024NoReactors) {
            const auto dictFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.dictionary.handle});
            const auto placeFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.placeholder.handle});
            if (dictFrame == cData->m_opaqueDwgSourceFrames.end()
                || placeFrame == cData->m_opaqueDwgSourceFrames.end()
                || proof.dictionary.reactorCount() != 0 || proof.placeholder.reactorCount() != 0
                || proof.dictionary.extensionDictionaryFlag() != 1u
                || proof.placeholder.extensionDictionaryFlag() != 1u
                || proof.dictionary.hasDataStorageBinaryData()
                || proof.placeholder.hasDataStorageBinaryData()
                || proof.dictionary.cloning != 1 || proof.dictionary.hardOwner != 0
                || !exactModernClassSourceMatches(*cData, dictFrame->second,
                    "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1, DRW::AC1024)
                || !exactAc1027ClassFrameCensus(cData->m_opaqueDwgSourceFrames,
                    cData->importGeneration, dictFrame->second, 1u)
                || !dx_ac1024_plotstyle_wire::matches(dictFrame->second, true,
                    proof.namedObjectDictionary.handle, proof.placeholder.handle)
                || !dx_ac1024_plotstyle_wire::matches(placeFrame->second, false,
                    proof.dictionary.handle, proof.placeholder.handle))
                return false;
        }
        if (proof.ac1024OneReactorWireProof
            && !hasAc1024ReactorPlotStyleSource(*cData, proof.dictionary, proof.placeholder))
            return false;
        return (proof.objectType == 500
                || (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027
                    && proof.objectType >= 500)
                || (ac1024NoReactors && proof.objectType >= 500)
                || (proof.ac1024OneReactorWireProof && proof.objectType >= 500)
                || exactAc1021GeneratedDictionaryDefaultClass(
                    *cData, proof.objectType, "ACDBDICTIONARYWDFLT",
                    "AcDbDictionaryWithDefault"))
            && asciiIdentifierEquals(proof.recordName,
                                     "ACDBDICTIONARYWDFLT")
            && proof.className == "AcDbDictionaryWithDefault"
            && frameMatches(proof.dictionary.handle, proof.objectType,
                            proof.recordName, proof.className, true)
            && proof.placeholderObjectType == 80
            && proof.placeholderRecordName.empty()
            && proof.placeholderClassName.empty()
            && frameMatches(proof.placeholder.handle,
                            proof.placeholderObjectType,
                            proof.placeholderRecordName,
                            proof.placeholderClassName, false);
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgBlockRepresentationDataOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_extensionBlockRepresentationDataOutputInspected = false;
    m_extensionBlockRepresentationDataOutputDebug = debug;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "BLOCKREPRESENTATIONDATA output proof rejected: "
                      << reason << '\n';
        return false;
    };
    if (m_extensionBlockRepresentationDataHandles.empty())
        return m_extensionBlockRepresentationDataSources.empty()
            || reject("empty selected handles with nonempty snapshots");
    const bool dwgSource = cData != nullptr
        && cData->sourceFormat == dx_source_format::DWG;
    const bool dxfSource = cData != nullptr
        && cData->sourceFormat == dx_source_format::DXF;
    if (dxfW == nullptr || cData == nullptr
        || (!dwgSource && !dxfSource)
        || cData->sourceVersion != DRW::AC1024
        || view.version != DRW::AC1024
        || m_extensionBlockRepresentationDataHandles.size()
            != m_extensionBlockRepresentationDataSources.size())
        return reject("invalid source, target version or selected-source cardinality");
    try {
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return reject("source-object output registry is unavailable");
        const auto matchesSourceClassTable = [this](
                const DRW_UnsupportedObject& raw) {
            if (cData->dwgClassCoverage.m_status
                    != DRW_DwgClassCoverageStatus::FinalizedComplete
                || !cData->dwgClassCoverage.m_complete)
                return false;
            std::size_t matches = 0u;
            for (const DRW_DwgClassCoverageEntry& entry :
                 cData->dwgClassCoverage.m_entries) {
                if (entry.m_classNumber
                        != static_cast<std::uint16_t>(raw.m_objectType)
                    || entry.m_recordName != raw.m_recordName
                    || entry.m_className != raw.m_className)
                    continue;
                if (entry.m_state
                    != DRW_DwgClassCoverageState::Published)
                    return false;
                ++matches;
            }
            return matches == 1u;
        };
        const auto stagedObjectHandle = [context](std::uint32_t source,
                                                   std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u || source == DRW::NoHandle
                || context->ambiguousSourceHandles.count(source) != 0u
                || context->writtenSourceEntityHandles.count(source) != 0u
                || context->sourceHandleToWrittenTableMap.count(source) != 0u
                || context->sourceHandleToMintedMap.count(source) != 0u)
                return false;
            const auto found = context->sourceHandleToWrittenObjectMap.find(
                source);
            if (found == context->sourceHandleToWrittenObjectMap.end()
                || found->second == 0u || found->second == DRW::NoHandle)
                return false;
            emitted = found->second;
            return true;
        };
        std::unordered_set<std::uint32_t> observedSources;
        observedSources.reserve(
            m_extensionBlockRepresentationDataSources.size());
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good())
            return reject("could not initialize the staged OBJECTS decoder");

        for (std::size_t index = 0u;
             index < m_extensionBlockRepresentationDataSources.size();
             ++index) {
            const DRW_BlockRepresentationData& source =
                m_extensionBlockRepresentationDataSources[index];
            if (source.handle
                    != m_extensionBlockRepresentationDataHandles[index])
                return reject("selected source handle changed");
            const DRW_BlockRepresentationData* current = nullptr;
            std::size_t currentMatches = 0u;
            for (const DRW_BlockRepresentationData& candidate :
                 cData->blockRepresentationData) {
                if (candidate.handle != source.handle)
                    continue;
                current = &candidate;
                ++currentMatches;
            }
            if (currentMatches != 1u || current == nullptr
                || !standardDwgCommonEqual(source, *current,
                                           DRW::AC1024)
                || source.m_flag != current->m_flag
                || source.m_blockHandle != current->m_blockHandle
                || source.bodyFullyDecoded()
                    != current->bodyFullyDecoded()
                || !current->bodyFullyDecoded()
                || current->parentHandle == 0u
                || current->parentHandle == DRW::NoHandle
                || current->xDictHandle != 0u
                || (dwgSource && !current->appData.empty())
                || (dxfSource
                    && !hasConsistentDxfCommonAppData(*current))
                || !current->extData.empty()
                || current->hasDataStorageBinaryData()
                || current->reactorHandles
                    != std::vector<std::uint32_t>{
                        static_cast<std::uint32_t>(current->parentHandle)})
                return reject("typed callback changed or has invalid common/body fields");

            if (dwgSource) {
                const dx_data::StandardDwgFrameKey sourceKey{
                    cData->importGeneration, source.handle};
                const auto raw = cData->m_opaqueDwgSourceFrames.find(
                    sourceKey);
                if (raw == cData->m_opaqueDwgSourceFrames.end()
                    || raw->second.m_handle != source.handle
                    || raw->second.m_version != DRW::AC1024
                    || !raw->second.m_isCustomClass
                    || raw->second.m_recordName
                        != "ACDB_BLOCKREPRESENTATION_DATA"
                    || raw->second.m_className
                        != "AcDbBlockRepresentationData"
                    || raw->second.m_objectType < 500
                    || raw->second.m_objectType
                        > std::numeric_limits<std::uint16_t>::max()
                    || !matchesSourceClassTable(raw->second)
                    || raw->second.m_parentHandle
                        != current->parentHandle)
                    return reject(
                        "captured source class/frame identity changed");
            } else if (!hasCompleteDxfDynamicBlockCarrierPairs(*cData)) {
                return reject("captured DXF source carrier identity changed");
            }
        }

        std::size_t outputRecords = 0u;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [](std::string_view name, std::uint32_t) {
                return name == "ACDB_BLOCKREPRESENTATION_DATA";
            },
            [&](const auto& shape, std::string_view body) {
                bool decoded = false;
                const auto failBody = [debug, &shape](const char* reason) {
                    if (debug)
                        std::cerr << "BLOCKREPRESENTATIONDATA body mismatch: handle="
                                  << shape.handle << " reason=" << reason
                                  << '\n';
                    return false;
                };
                const bool valid = decoder.decodeRecord<
                    DRW_BlockRepresentationData>(body,
                    [&](const DRW_BlockRepresentationData& actual) {
                        decoded = true;
                        if (shape.handle != actual.handle)
                            return failBody("record framing handle differs from typed handle");

                        const DRW_BlockRepresentationData* source = nullptr;
                        const DRW_BlockRepresentationData* current = nullptr;
                        std::uint32_t expectedHandle = 0u;
                        for (std::size_t index = 0u;
                             index < m_extensionBlockRepresentationDataSources.size();
                             ++index) {
                            const DRW_BlockRepresentationData& candidate =
                                m_extensionBlockRepresentationDataSources[index];
                            std::uint32_t mapped = 0u;
                            if (!stagedObjectHandle(candidate.handle, mapped)
                                || mapped != actual.handle)
                                continue;
                            if (source != nullptr)
                                return failBody("multiple source identities bind to staged record");
                            source = &candidate;
                            expectedHandle = mapped;
                            for (const DRW_BlockRepresentationData& live :
                                 cData->blockRepresentationData) {
                                if (live.handle == candidate.handle) {
                                    if (current != nullptr)
                                        return failBody("duplicate live typed source identity");
                                    current = &live;
                                }
                            }
                        }
                        if (source == nullptr || current == nullptr)
                            return failBody("staged identity has no unique source-object binding");
                        if (!observedSources.insert(source->handle).second)
                            return failBody("source identity emitted more than once");
                        if (actual.m_flag != source->m_flag
                            || actual.m_flag != current->m_flag
                            || !actual.bodyFullyDecoded())
                            return failBody("flag or typed body differs from source snapshot");
                        const bool commonFieldsValid =
                            actual.parentHandle != 0u
                            && actual.parentHandle != DRW::NoHandle
                            && static_cast<std::uint64_t>(actual.parentHandle)
                                <= std::numeric_limits<std::uint32_t>::max()
                            && actual.xDictHandle == 0u
                            && actual.appData.size() == 1u
                            && actual.extData.empty()
                            && !actual.hasDataStorageBinaryData()
                            && actual.reactorHandles
                                == std::vector<std::uint32_t>{
                                    static_cast<std::uint32_t>(
                                        actual.parentHandle)};
                        bool canonicalReactorGroup = false;
                        if (commonFieldsValid) {
                            const auto& group = actual.appData.front();
                            if (group.size() == 3u) {
                                auto item = group.cbegin();
                                const DRW_Variant& opener = *item++;
                                const DRW_Variant& reactor = *item++;
                                const DRW_Variant& closer = *item;
                                canonicalReactorGroup =
                                    opener.code() == 102
                                    && opener.type() == DRW_Variant::STRING
                                    && opener.content.s != nullptr
                                    && *opener.content.s == "ACAD_REACTORS"
                                    && reactor.code() == 330
                                    && reactor.type() == DRW_Variant::STRING
                                    && reactor.content.s != nullptr
                                    && closer.code() == 102
                                    && closer.type() == DRW_Variant::STRING
                                    && closer.content.s != nullptr
                                    && *closer.content.s == "}";
                            }
                        }
                        if (!commonFieldsValid || !canonicalReactorGroup) {
                            if (debug)
                                std::cerr << "BLOCKREPRESENTATIONDATA common fields: source-owner="
                                          << current->parentHandle << " output-owner="
                                          << actual.parentHandle << " reactors="
                                          << actual.reactorHandles.size() << " xdict="
                                          << actual.xDictHandle << " appdata-groups="
                                          << actual.appData.size() << " xdata="
                                          << actual.extData.size() << " storage="
                                          << actual.hasDataStorageBinaryData()
                                          << " canonical-reactors="
                                          << canonicalReactorGroup << '\n';
                            return failBody("common owner/reactor or excluded payload fields differ");
                        }
                        std::uint32_t expectedOwner = 0u;
                        if (!stagedObjectHandle(
                                static_cast<std::uint32_t>(
                                    current->parentHandle),
                                expectedOwner)
                            || actual.parentHandle != expectedOwner
                            || dxfW->dxfWriteRecordHandleCount(expectedHandle)
                                != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                expectedHandle,
                                "ACDB_BLOCKREPRESENTATION_DATA", "OBJECTS")
                            || !dxfW->dxfWriteRecordHasOwner(
                                expectedHandle, expectedOwner)
                            || dxfW->dxfWriteRecordHandleCount(expectedOwner)
                                != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                expectedOwner, "DICTIONARY", "OBJECTS"))
                            return failBody("source object or owner DICTIONARY output identity/edge is absent");

                        const DRW_Block_Record* blockSource = nullptr;
                        for (const DRW_Block_Record& candidate :
                             cData->blockRecords) {
                            if (candidate.handle != current->m_blockHandle)
                                continue;
                            if (blockSource != nullptr)
                                return failBody("source block target is ambiguous");
                            blockSource = &candidate;
                        }
                        if (blockSource == nullptr || blockSource->name.empty())
                            return failBody("source block target record is missing");
                        const std::uint32_t emittedBlock =
                            dxfW->getBlockRecordHandleToWrite(
                                blockSource->name);
                        if (emittedBlock == 0u
                            || emittedBlock == DRW::NoHandle
                            || actual.m_blockHandle != emittedBlock
                            || dxfW->dxfWriteRecordHandleCount(emittedBlock)
                                != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                emittedBlock, "BLOCK_RECORD", "TABLES")
                            || !dxfW->dxfWriteRecordHasOwner(
                                emittedBlock, 1u))
                        {
                            if (debug)
                                std::cerr << "BLOCKREPRESENTATIONDATA block target mismatch: source="
                                          << current->m_blockHandle << " name="
                                          << blockSource->name << " emitted="
                                          << emittedBlock << " actual="
                                          << actual.m_blockHandle << " count="
                                          << dxfW->dxfWriteRecordHandleCount(
                                                 emittedBlock)
                                          << " identity="
                                          << dxfW->dxfWriteRecordHasIdentity(
                                                 emittedBlock,
                                                 "BLOCK_RECORD", "TABLES")
                                          << " owner="
                                          << dxfW->dxfWriteRecordHasOwner(
                                                 emittedBlock, 1u) << '\n';
                            return false;
                        }
                        ++outputRecords;
                        return true;
                    });
                if (!valid && debug)
                    std::cerr << "BLOCKREPRESENTATIONDATA staged body failed: handle="
                              << shape.handle << " decoded=" << decoded << '\n';
                return valid;
            });
        if (!inspected
            || outputRecords
                != m_extensionBlockRepresentationDataSources.size()
            || observedSources.size()
                != m_extensionBlockRepresentationDataSources.size())
            return reject("staged record fields, source identity, owner, or BLOCK_RECORD target did not match");

        if (dwgSource) {
            for (const DRW_BlockRepresentationData& source :
                 m_extensionBlockRepresentationDataSources) {
                if (!recordOpaqueDwgOutputQualification(source.handle))
                    return reject("opaque source-frame output qualification could not be recorded");
            }
        }
        m_extensionBlockRepresentationDataOutputInspected = true;
        return true;
    } catch (...) {
        return reject("unexpected exception while checking staged records");
    }
}
