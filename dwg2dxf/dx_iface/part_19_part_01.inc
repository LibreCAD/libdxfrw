
bool dx_iface::inspectStandardDwgOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (cData == nullptr || dxfW == nullptr || m_standardDwgOutputInspected) return false;
    m_standardDwgOutputInspected = true;
    try {
        const auto* context = dxfW->getWritingContext();
        if (!context) return false;
        // Omitted-source rows are keyed by table handle; join owner
        // dictionaries by their captured identity instead of reusing that key.
        const auto findOmittedSortEntsOwner = [this](std::uint32_t handle) {
            return std::find_if(
                m_dwgOmittedSortEntsOutputSources.begin(),
                m_dwgOmittedSortEntsOutputSources.end(),
                [handle](const auto& row) {
                    return row.second.ownerDictionary.handle == handle;
                });
        };
        enum class BlockRecordMapping { NotBlockRecord, Mapped, Invalid };
        const auto mapBlockRecord = [this, context](std::uint32_t source,
                                                     std::uint32_t& output)
                -> BlockRecordMapping {
            output = 0u;
            if (source == 0u) return BlockRecordMapping::NotBlockRecord;
            if (cData == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return BlockRecordMapping::Invalid;
            const DRW_Block_Record* selected = nullptr;
            for (const DRW_Block_Record& candidate : cData->blockRecords) {
                if (candidate.handle != source)
                    continue;
                if (selected != nullptr)
                    return BlockRecordMapping::Invalid;
                selected = &candidate;
            }
            if (selected == nullptr)
                return BlockRecordMapping::NotBlockRecord;
            if (selected->name.empty()) return BlockRecordMapping::Invalid;
            if (asciiIdentifierEquals(selected->name, "*MODEL_SPACE"))
                output = DRW::DxfModelSpaceBlockRecordHandle;
            else if (asciiIdentifierEquals(selected->name, "*PAPER_SPACE"))
                output = DRW::DxfPaperSpaceBlockRecordHandle;
            else
                output = dxfW->getBlockRecordHandleToWrite(selected->name);
            if (output == 0u || output == DRW::NoHandle)
                return BlockRecordMapping::Invalid;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto alias = aliases->find(source);
                if (alias != aliases->end() && alias->second != output)
                    return BlockRecordMapping::Invalid;
            }
            return BlockRecordMapping::Mapped;
        };
        const auto mapCapturedCellStyleMap = [this, context](
                std::uint32_t source, std::uint32_t& output) {
            output = 0u;
            if (cData == nullptr || dxfW == nullptr
                || cData->sourceFormat != dx_source_format::DWG
                || (cData->sourceVersion != DRW::AC1021
                    && cData->sourceVersion != DRW::AC1024)
                || source == 0u || source == DRW::NoHandle
                || cData->importGeneration == 0u)
                return false;
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, source};
            const auto rawFrame = cData->m_opaqueDwgSourceFrames.find(key);
            if (rawFrame == cData->m_opaqueDwgSourceFrames.end()
                || rawFrame->second.m_handle != source
                || !asciiIdentifierEquals(
                    rawFrame->second.m_recordName, "CELLSTYLEMAP")
                || rawFrame->second.m_className != "AcDbCellStyleMap"
                || !rawFrame->second.m_isCustomClass
                || rawFrame->second.m_version != cData->sourceVersion
                || !rawFrame->second.m_typedPayloadValidated)
                return false;
            const DRW_CellStyleMap* cellStyleMap = nullptr;
            std::size_t cellStyleMapMatches = 0u;
            for (const DRW_CellStyleMap& candidate : cData->cellStyleMaps) {
                if (candidate.handle != source)
                    continue;
                cellStyleMap = &candidate;
                ++cellStyleMapMatches;
            }
            const DRW_Dictionary* ownerDictionary = nullptr;
            std::size_t ownerDictionaryMatches = 0u;
            if (cellStyleMap != nullptr) {
                for (const DRW_Dictionary& candidate : cData->dictionaries) {
                    if (candidate.handle != cellStyleMap->parentHandle)
                        continue;
                    ownerDictionary = &candidate;
                    ++ownerDictionaryMatches;
                }
            }
            const DRW_TableStyle* ownerStyle = nullptr;
            std::size_t ownerStyleMatches = 0u;
            if (ownerDictionary != nullptr) {
                for (const DRW_TableStyle& candidate : cData->tableStyles) {
                    if (candidate.handle != ownerDictionary->parentHandle)
                        continue;
                    ownerStyle = &candidate;
                    ++ownerStyleMatches;
                }
            }
            if (cellStyleMapMatches != 1u || ownerDictionaryMatches != 1u
                || ownerStyleMatches != 1u || cellStyleMap == nullptr
                || ownerDictionary == nullptr || ownerStyle == nullptr)
                return false;
            const auto ownerRaw = cData->m_opaqueDwgSourceFrames.find(
                {key.first, ownerStyle->handle});
            const auto styleMinted = context->sourceHandleToMintedMap.find(
                ownerStyle->handle);
            const auto mapMinted = context->sourceHandleToMintedMap.find(source);
            if (ownerRaw == cData->m_opaqueDwgSourceFrames.end()
                || !asciiIdentifierEquals(ownerRaw->second.m_recordName,
                    "TABLESTYLE")
                || ownerRaw->second.m_className != "AcDbTableStyle"
                || !ownerRaw->second.m_typedPayloadValidated
                || styleMinted == context->sourceHandleToMintedMap.end()
                || mapMinted == context->sourceHandleToMintedMap.end()
                || styleMinted->second == 0u
                || styleMinted->second == DRW::NoHandle
                || mapMinted->second == 0u
                || mapMinted->second == DRW::NoHandle)
                return false;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap}) {
                const auto alias = aliases->find(source);
                if (alias != aliases->end()
                    && alias->second != mapMinted->second)
                    return false;
            }
            const bool exactMembership = ownerStyle->xDictHandle != 0u
                && ownerStyle->xDictHandle == ownerDictionary->handle
                && ownerDictionary->hasCompleteDwgEntries()
                && std::count_if(ownerDictionary->m_entries.begin(),
                    ownerDictionary->m_entries.end(), [source](
                        const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(entry.m_name,
                                "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP")
                                && entry.m_handle == source;
                        }) == 1;
            const std::uint32_t emittedOwner = dxfW->remapHandle(
                ownerDictionary->handle);
            if (!exactMembership || emittedOwner == 0u
                || emittedOwner == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emittedOwner) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedOwner, "DICTIONARY", "OBJECTS")
                || dxfW->dxfWriteRecordHandleCount(styleMinted->second) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    styleMinted->second, "TABLESTYLE", "OBJECTS")
                || dxfW->dxfWriteRecordHandleCount(mapMinted->second) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    mapMinted->second, "CELLSTYLEMAP", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    mapMinted->second, emittedOwner))
                return false;
            output = mapMinted->second;
            return true;
        };
        const auto map = [this, context, &mapBlockRecord,
                          &mapCapturedCellStyleMap](
                std::uint32_t source, std::uint32_t& output) {
            output = 0u;
            if (source == 0u) return true;
            if (context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            // BLOCK_RECORD table entries are mapped by their source names,
            // not by the generic object/table handle aliases. In particular,
            // model/paper space use canonical DXF handles.
            const auto blockRecord = mapBlockRecord(source, output);
            if (blockRecord == BlockRecordMapping::Mapped) return true;
            if (blockRecord == BlockRecordMapping::Invalid) return false;
            if (mapCapturedCellStyleMap(source, output)) return true;
            const auto& layerControl = m_standardDwgLayerControlOutputProof;
            if (layerControl.inspected
                && source == layerControl.sourceControl) {
                if (!layerControl.matched || layerControl.generation == 0u
                    || layerControl.emittedTable != 2u) return false;
                output = layerControl.emittedTable;
                return true;
            }
            output = dxfW->dxfWriteEmittedSourceTableHandle(source);
            if (output != 0u) return true;
            unsigned bindings = 0u;
            const auto find = [&](const auto& table) {
                const auto found = table.find(source);
                if (found != table.end()) { output = found->second; ++bindings; }
            };
            find(context->sourceHandleToWrittenObjectMap);
            find(context->sourceHandleToWrittenTableMap);
            if (context->writtenSourceEntityHandles.count(source) != 0u)
                find(context->sourceHandleToMintedMap);
            if (bindings == 1u && output != 0u)
                return true;

            // A physical standard TABLESTYLE frame may be emitted through a
            // typed OBJECTS writer with a minted handle that is not published
            // in the generic object map. Admit that one edge only when the
            // captured raw frame, typed source model and
            // staged TABLESTYLE record all identify the same source object.
            const dx_data::StandardDwgFrameKey key{
                cData != nullptr ? cData->importGeneration : 0u, source};
            const auto rawFrame = cData != nullptr
                ? cData->m_opaqueDwgSourceFrames.find(key)
                : decltype(cData->m_opaqueDwgSourceFrames.find(key)){};
            if (bindings == 0u && cData != nullptr && dxfW != nullptr
                && cData->sourceFormat == dx_source_format::DWG
                && (cData->sourceVersion == DRW::AC1021
                    || cData->sourceVersion == DRW::AC1024)
                && key.first != 0u
                && rawFrame != cData->m_opaqueDwgSourceFrames.end()
                && rawFrame->second.m_handle == source
                && rawFrame->second.m_recordName == "TABLESTYLE"
                && rawFrame->second.m_className == "AcDbTableStyle"
                && rawFrame->second.m_isCustomClass
                && rawFrame->second.m_version == cData->sourceVersion
                && rawFrame->second.m_typedPayloadValidated) {
                const DRW_TableStyle* current = nullptr;
                std::size_t currentMatches = 0u;
                for (const DRW_TableStyle& candidate : cData->tableStyles) {
                    if (candidate.handle != source)
                        continue;
                    current = &candidate;
                    ++currentMatches;
                }
                const auto minted = context->sourceHandleToMintedMap.find(source);
                std::uint32_t emittedOwner = 0u;
                const std::uint32_t candidateHandle =
                    minted != context->sourceHandleToMintedMap.end()
                        ? minted->second : 0u;
                bool aliasesAgree = candidateHandle != 0u
                    && candidateHandle != DRW::NoHandle;
                for (const auto* aliases : {
                        &context->sourceHandleToWrittenTableMap,
                        &context->sourceHandleToWrittenObjectMap}) {
                    const auto alias = aliases->find(source);
                    if (alias != aliases->end()
                        && alias->second != candidateHandle)
                        aliasesAgree = false;
                }
                const DRW_Dictionary* owner = nullptr;
                std::size_t ownerMatches = 0u;
                if (current != nullptr) {
                    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                        if (dictionary.handle != current->parentHandle)
                            continue;
                        owner = &dictionary;
                        ++ownerMatches;
                    }
                }
                const bool uniqueSourceMembership = current != nullptr
                    && ownerMatches == 1u && owner != nullptr
                    && owner->hasCompleteDwgEntries()
                    && std::count_if(owner->m_entries.begin(), owner->m_entries.end(),
                        [source](const DRW_Dictionary::Entry& entry) {
                            return entry.m_name == "Standard"
                                && entry.m_handle == source;
                        }) == 1
                    && cData->hasNamedObjectDictionary
                    && cData->namedObjectDictionary.hasCompleteDwgEntries()
                    && std::count_if(
                        cData->namedObjectDictionary.m_entries.begin(),
                        cData->namedObjectDictionary.m_entries.end(),
                        [owner](const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(
                                       entry.m_name, "ACAD_TABLESTYLE")
                                && entry.m_handle == owner->handle;
                        }) == 1;
                if (currentMatches == 1u && current != nullptr
                    && uniqueSourceMembership && aliasesAgree) {
                    emittedOwner = dxfW->remapHandle(
                        static_cast<std::uint32_t>(current->parentHandle));
                    if (emittedOwner != 0u
                        && emittedOwner != DRW::NoHandle
                        && dxfW->dxfWriteRecordHandleCount(emittedOwner) == 1u
                        && dxfW->dxfWriteRecordHasIdentity(
                            emittedOwner, "DICTIONARY", "OBJECTS")
                        && dxfW->dxfWriteRecordHandleCount(candidateHandle) == 1u
                        && dxfW->dxfWriteRecordHasIdentity(
                            candidateHandle, "TABLESTYLE", "OBJECTS")
                        && dxfW->dxfWriteRecordHasOwner(
                            candidateHandle, emittedOwner)) {
                        output = candidateHandle;
                        return true;
                    }
                }
            }

            // A validated DWG SCALE snapshot is emitted as a custom OBJECTS
            // record; its identity is not always present in the generic table
            // aliases. Reuse that completed SCALE source/output proof when
            // translating a typed XRECORD handle value.
            const auto scale = m_dwgScaleOutputSources.find(source);
            if (scale != m_dwgScaleOutputSources.end()
                && m_dwgScalesInspected && hasUnchangedDwgScales()) {
                const std::uint32_t emitted = dxfW->remapHandle(source);
                const std::uint32_t emittedOwner = dxfW->remapHandle(
                    scale->second.model.parentHandle);
                if (emitted != 0u && emitted != DRW::NoHandle
                    && emittedOwner != 0u && emittedOwner != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(emitted) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(
                        emitted, "SCALE", "OBJECTS")
                    && dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner)) {
                    output = emitted;
                    return true;
                }
            }

            // The bounded DWG TABLESTYLE writer deliberately does not publish
            // a generic source-object binding. It can still own a source
            // DICTIONARY. Admit that dependency only after the TABLESTYLE
            // inspector authenticated the family and staged identity.
            const auto tableStyle = m_dwgTableStyleOutputSources.find(source);
            if (bindings == 0u
                && tableStyle != m_dwgTableStyleOutputSources.end()
                && m_dwgTableStylesInspected
                && hasUnchangedDwgTableStyleOutputSources()) {
                output = dxfW->remapHandle(source);
                bool bound = output != source;
                for (const auto* aliases : {
                        &context->sourceHandleToWrittenTableMap,
                        &context->sourceHandleToWrittenObjectMap,
                        &context->sourceHandleToMintedMap}) {
                    const auto alias = aliases->find(source);
                    if (alias == aliases->end())
                        continue;
                    if (bound && output != alias->second)
                        return false;
                    output = alias->second;
                    bound = true;
                }
                if (bound && output != 0u && output != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(output) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(
                        output, "TABLESTYLE", "OBJECTS"))
                    return true;
            }
            return false;
        };
        const auto isAseHierarchyIndexCache = [this](
                const DRW_XRecord& source) {
            if (cData == nullptr
                || cData->sourceFormat != dx_source_format::DWG
                || cData->sourceVersion != DRW::AC1024
                || !cData->hasNamedObjectDictionary
                || source.handle == 0u || source.handle == DRW::NoHandle
                || source.tType != DRW::XRECORD
                || source.m_cloning != 1
                || !source.m_values.empty()
                || source.m_dataEntries.size() != 36u
                || source.m_handleValues.size() != 36u
                || source.m_rawDataValid
                || source.hasDwgRawDataSourceRecord()
                || !source.hasExactDxfCoordinateTuples()
                || !source.name.empty() || source.flags != 0
                || source.xDictHandle != 0u || !source.appData.empty()
                || !source.extData.empty()
                || source.reactorHandles.size() != 1u
                || source.parentHandle == 0u
                || source.parentHandle == DRW::NoHandle
                || source.reactorHandles.front() != source.parentHandle
                || std::find(m_extensionXRecordHandles.begin(),
                             m_extensionXRecordHandles.end(), source.handle)
                    == m_extensionXRecordHandles.end())
                return false;

            const DRW_Dictionary* owner = nullptr;
            std::size_t ownerCount = 0u;
            for (const DRW_Dictionary& candidate : cData->dictionaries) {
                if (candidate.handle != source.parentHandle)
                    continue;
                owner = &candidate;
                ++ownerCount;
            }
            if (ownerCount != 1u || owner == nullptr
                || owner->parentHandle
                    != cData->namedObjectDictionary.handle
                || !owner->hasCompleteDwgEntries()
                || !owner->hasCompleteDxfEntries()
                || owner->m_entries.size() != 1u
                || std::find(m_extensionDictionaryHandles.begin(),
                             m_extensionDictionaryHandles.end(), owner->handle)
                    == m_extensionDictionaryHandles.end())
                return false;

            const auto cacheEntry = std::find_if(
                owner->m_entries.begin(), owner->m_entries.end(),
                [&source](const DRW_Dictionary::Entry& entry) {
                    return asciiIdentifierEquals(
                               entry.m_name,
                               "ASEBLOCKHIERARCHYINDEXRECORD")
                        && entry.m_handle == source.handle;
                });
            const auto rootEntry = std::find_if(
                cData->namedObjectDictionary.m_entries.begin(),
                cData->namedObjectDictionary.m_entries.end(),
                [owner](const DRW_Dictionary::Entry& entry) {
                    return asciiIdentifierEquals(
                               entry.m_name, "ASE_INDEX_DICTIONARY")
                        && entry.m_handle == owner->handle;
                });
            if (cacheEntry == owner->m_entries.end()
                || std::count_if(owner->m_entries.begin(),
                    owner->m_entries.end(), [&source](
                            const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == source.handle;
                    }) != 1
                || rootEntry
                    == cData->namedObjectDictionary.m_entries.end()
                || std::count_if(
                    cData->namedObjectDictionary.m_entries.begin(),
                    cData->namedObjectDictionary.m_entries.end(),
                    [owner](const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == owner->handle;
                    }) != 1)
                return false;

            std::unordered_set<std::uint32_t> danglingTargets;
            danglingTargets.reserve(source.m_dataEntries.size());
            for (std::size_t index = 0u;
                 index < source.m_dataEntries.size(); ++index) {
                const DRW_Variant& payload = source.m_dataEntries[index];
                std::uint64_t target = 0u;
                const bool payloadCode = payload.code() == 330;
                const bool payloadHandle =
                    dx_standard_output::handleValue(payload, target);
                const bool payloadTarget = target != 0u
                    && target != DRW::NoHandle
                    && target <= (std::numeric_limits<std::uint32_t>::max)();
                const bool compatibilityMatches =
                    source.m_handleValues[index].first == 330
                    && source.m_handleValues[index].second == target;
                const bool uniqueTarget = payloadTarget
                    && danglingTargets.insert(
                        static_cast<std::uint32_t>(target)).second;
                if (!payloadCode || !payloadHandle || !payloadTarget
                    || !compatibilityMatches || !uniqueTarget)
                    return false;
            }
            return true;
        };
        std::map<std::uint32_t, const dx_data::StandardDwgObjectFrame*> expected;
        for (const auto& source : cData->m_standardDwgObjectFrames) {
            const auto& frame = source.second;
            // AC1015 fixed DICTIONARY records carry their complete common
            // links inside the typed object body. The legacy raw callback
            // does not publish the modern separate-tail evidence bit, so
            // keep that state Unknown while allowing output qualification
            // only after the raw body, typed model, and complete membership
            // receipt have all matched. The output decoder below then checks
            // every emitted field, owner, and reference before qualification.
            const bool completeLegacyDictionaryPayload =
                completeAc1015DictionaryPayload(frame);
            const bool qualifiedOutputNames =
                hasQualifiedStandardDwgOutputNames(
                    frame.generation, frame.raw.m_handle, false);
            const auto* legacyDictionary = dx_legacy_dwg_wire::supported(cData->sourceVersion)
                && frame.raw.m_objectType == dwgObjType::DICTIONARY
                ? dynamic_cast<const DRW_Dictionary*>(frame.typedBaseline.get())
                : nullptr;
            const bool legacyDictionaryWire = !dx_legacy_dwg_wire::supported(cData->sourceVersion)
                || frame.raw.m_objectType != dwgObjType::DICTIONARY
                || (legacyDictionary
                    && (legacyDictionary->extData.empty() || view.version == DRW::AC1014)
                    && hasLegacyDictionaryWireSource(frame, *legacyDictionary));
            const bool standardOutputCandidate =
                frame.typedBaseline && frame.payloadMatched
                && !frame.opaquePayload
                && frame.hasNoObservedTextDecodeIssues()
                && (drwDwgCommonLinkEvidenceValidated(
                        frame.raw.m_commonLinkEvidence)
                    || completeLegacyDictionaryPayload
                    || (frame.raw.m_commonLinkEvidence
                            == DRW_DwgCommonLinkEvidence::Unknown
                        && frame.publication.m_commonLinkEvidence
                            == DRW_DwgCommonLinkEvidence::Unknown
                        && (cData->hasAc1018MinimalRootGroupSource(
                                frame.raw.m_handle)
                            || cData->hasAc1018WipeoutRootGroupSource(
                                frame.raw.m_handle)
                            || cData->hasAc1018RasterRootGroupSource(
                                frame.raw.m_handle))))
                && (!frame.sourceCodePageFieldPresent
                    || frame.sourceCodePageRecognized)
                && qualifiedOutputNames && legacyDictionaryWire;
            // Unknown/opaque carriers and unmodeled source state are not
            // upgraded by a successful typed projection/readback.
            if (!standardOutputCandidate)
                continue;
            const auto found = context->sourceHandleToWrittenObjectMap.find(source.first.second);
            std::uint32_t emitted = 0u;
            if (found != context->sourceHandleToWrittenObjectMap.end()) {
                emitted = found->second;
            } else if (frame.raw.m_objectType == dwgObjType::DICTIONARY
                       && context->ambiguousSourceHandles.count(source.first.second) == 0u) {
                // Some ordinary DICTIONARY writers preserve the source handle
                // without publishing a source-object binding. Admit that path
                // only as an exact emitted-record proof below.
                emitted = dxfW->remapHandle(source.first.second);
            }
            if (emitted != 0u && emitted != DRW::NoHandle
                && !expected.emplace(emitted, &frame).second) return false;
        }
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good()) return false;
        std::set<std::uint32_t> seen;
        std::size_t totalReferences = m_standardDwgOutputNameProofs.size();
        std::size_t bytes = m_standardDwgOutputNameBytes;
        return dx_standard_output::inspectSelected(view, [&](std::string_view, std::uint32_t handle) {
            return expected.find(handle) != expected.end();
        }, [&](const dx_standard_output::Shape& shape,
                                                    std::string_view body) {
            const auto found = expected.find(shape.handle);
            if (found == expected.end()) return true;
            if (!seen.insert(shape.handle).second) return false;
            ++m_standardDwgOutputObserved;
            if (!shape.complete()) return true;
            const auto& frame = *found->second;
            if (frame.legacyEedWireAtImport && frame.raw.m_objectType == dwgObjType::DICTIONARY) {
                const auto* dictionary = dynamic_cast<const DRW_Dictionary*>(frame.typedBaseline.get());
                if (!dictionary || !legacyEedOutputTextSafe(view, body, *dictionary)) return false;
            }
            StandardDwgOutputProof proof;
            proof.generation = frame.generation;
            proof.emitted = shape.handle;
            proof.objectType = frame.raw.m_objectType;
            bool matched = false;
            const auto verifyLayer = [this, &frame](const DRW_Variant& source,
                    const DRW_Variant& actual, std::vector<std::uint32_t>& references) {
                return verifyStandardDwgOutputLayer(frame, source, actual, references);
            };
            const auto compare = [&](const auto& actual) {
                using Record = std::decay_t<decltype(actual)>;
                const auto* source = dynamic_cast<const Record*>(frame.typedBaseline.get());
                const void* comparisonSource = source;
                if (frame.raw.m_objectType == dwgObjType::DICTIONARY) {
                    const auto projection = m_sortDictionaryOutputs.find(
                        frame.raw.m_handle);
                    if (projection != m_sortDictionaryOutputs.end()) {
                        const auto omitted =
                            findOmittedSortEntsOwner(projection->first);
                        if (!hasUnchangedDwgSortEntsOutputSources()
                            || omitted
                                == m_dwgOmittedSortEntsOutputSources.end()
                            || omitted->second.ownerDictionary.handle
                                != frame.raw.m_handle) {
                            comparisonSource = nullptr;
                        } else {
                            comparisonSource = &projection->second;
                        }
                    }
                }
                const auto mapper = [this, context, &map,
                    allowRemappedDictionaryHandles =
                        frame.raw.m_objectType == dwgObjType::DICTIONARY](
                            std::uint32_t sourceHandle,
                            std::uint32_t& outputHandle) {
                    if (map(sourceHandle, outputHandle)) return true;
                    if (!allowRemappedDictionaryHandles || sourceHandle == 0u
                        || context->ambiguousSourceHandles.count(sourceHandle) != 0u
                        || context->sourceHandleToWrittenObjectMap.count(sourceHandle) != 0u
                        || context->sourceHandleToWrittenTableMap.count(sourceHandle) != 0u
                        || context->writtenSourceEntityHandles.count(sourceHandle) != 0u)
                        return false;
                    outputHandle = dxfW->remapHandle(sourceHandle);
                    return outputHandle != 0u && outputHandle != DRW::NoHandle;
                };
                if constexpr (std::is_same<Record, DRW_XRecord>::value) {
                    const auto* cacheSource =
                        dynamic_cast<const DRW_XRecord*>(source);
                    if (cacheSource != nullptr
                        && isAseHierarchyIndexCache(*cacheSource)) {
                        dx_standard_output::NoLayerReferences noLayers;
                        const bool common =
                            dx_standard_output::commonEqual(
                                *cacheSource, actual,
                                dx_standard_output::Family::Xrecord,
                                mapper, proof.references, noLayers);
                        bool payload = common
                            && actual.tType == DRW::XRECORD
                            && actual.m_cloning == cacheSource->m_cloning
                            && actual.m_values.empty()
                            && actual.m_dataEntries.size() == 36u
                            && actual.m_handleValues.size() == 36u
                            && !actual.m_rawDataValid
                            && !actual.hasDwgRawDataSourceRecord()
                            && actual.hasExactDxfCoordinateTuples();
                        for (std::size_t index = 0u;
                             payload && index < cacheSource->m_dataEntries.size();
                             ++index) {
                            std::uint64_t sourceTarget = 0u;
                            std::uint64_t emittedTarget = 0u;
                            const DRW_Variant& sourceValue =
                                cacheSource->m_dataEntries[index];
                            const DRW_Variant& emittedValue =
                                actual.m_dataEntries[index];
                            const auto& sourceHandle =
                                cacheSource->m_handleValues[index];
                            const auto& emittedHandle =
                                actual.m_handleValues[index];
                            if (sourceValue.code() != 330
                                || !dx_standard_output::handleValue(
                                    sourceValue, sourceTarget)
                                || sourceHandle.first != 330
                                || sourceHandle.second != sourceTarget
                                || emittedValue.code() != 330
                                || !dx_standard_output::handleValue(
                                    emittedValue, emittedTarget)
                                || emittedHandle.first != 330
                                || emittedHandle.second != emittedTarget
                                || sourceTarget > (std::numeric_limits<std::uint32_t>::max)()) {
                                payload = false;
                                break;
                            }
                            const auto expectedTarget = dxfW->remapHandle(
                                static_cast<std::uint32_t>(sourceTarget));
                            // These 36 values belong to the witnessed ASE
                            // hierarchy index cache. Source graph admission
                            // proved each one dangling; keep them out of
                            // semantic reference closure and reject any
                            // accidental alias to an emitted DXF object.
                            payload = expectedTarget != 0u
                                && expectedTarget != DRW::NoHandle
                                && expectedTarget == emittedTarget
                                && dxfW->dxfWriteRecordHandleCount(
                                    emittedTarget) == 0u;
                        }
                        matched = common && payload;
                    } else {
                        const auto* expected =
                            static_cast<const Record*>(comparisonSource);
                        matched = expected && dx_standard_output::equal(
                            *expected, actual, mapper, proof.references,
                            verifyLayer);
                    }
                } else if constexpr (std::is_same<Record, DRW_Dictionary>::value) {
                    const auto* expected =
                        static_cast<const Record*>(comparisonSource);
                    matched = expected && dx_standard_output::equal(
                        *expected, actual, mapper, proof.references,
                        verifyLayer);
                    // The generated NOD has a separate exact output proof
                    // for its intentional DXF projection (for example, the
                    // default ACAD_PLOTSTYLENAME edge). Reuse that proof for
                    // this one root DICTIONARY after verifying the callback
                    // baseline is still the same source model. Other
                    // DICTIONARYs continue to require direct model equality.
                    const auto* namedObjectDictionary =
                        cData->hasNamedObjectDictionary
                            ? &cData->namedObjectDictionary : nullptr;
                    if (!matched && source != nullptr
                        && comparisonSource == source
                        && frame.raw.m_handle
                            == cData->namedObjectDictionary.handle
                        && namedObjectDictionary != nullptr) {
                        const GeneratedRootOutputProof* rootProof = nullptr;
                        bool duplicateRootProof = false;
                        for (const auto& candidate :
                             m_generatedRootOutputProofs) {
                            if (candidate.groups
                                || candidate.source != frame.raw.m_handle)
                                continue;
                            if (rootProof != nullptr) {
                                duplicateRootProof = true;
                                break;
                            }
                            rootProof = &candidate;
                        }
                        matched = !duplicateRootProof && rootProof != nullptr
                            && rootProof->emitted == shape.handle
                            && rootProof->owner == actual.parentHandle
                            && rootProof->commonCompared
                            && standardDwgModelsEqual(
                                *source, *namedObjectDictionary,
                                cData->sourceVersion,
                                dwgObjType::DICTIONARY);
                    }
                } else if constexpr (std::is_same<Record, DRW_Group>::value) {
                    const auto* expected =
                        static_cast<const Record*>(comparisonSource);
                    matched = expected && dx_standard_output::equal(
                        *expected, actual, mapper, proof.references,
                        verifyLayer);
                }
                proof.owner = actual.parentHandle;
                proof.extensionDictionary = actual.xDictHandle;
                proof.identityOnlyDictionary = frame.raw.m_objectType == dwgObjType::DICTIONARY
                    && context->sourceHandleToWrittenObjectMap.count(frame.raw.m_handle) == 0u;
                std::uint32_t emittedBlockRecord = 0u;
                proof.ownerIsBlockRecord = source != nullptr
                    && mapBlockRecord(source->parentHandle, emittedBlockRecord)
                        == BlockRecordMapping::Mapped
                    && emittedBlockRecord == actual.parentHandle;
                const auto& layerControl =
                    m_standardDwgLayerControlOutputProof;
                proof.ownerIsLayerControl = source != nullptr
                    && layerControl.inspected && layerControl.matched
                    && layerControl.generation == frame.generation
                    && frame.raw.m_handle == layerControl.sourceDictionary
                    && source->parentHandle == layerControl.sourceControl
                    && actual.parentHandle == layerControl.emittedTable;
                if (m_debugDwgOutputQualification
                    && frame.raw.m_objectType == dwgObjType::DICTIONARY
                    && findOmittedSortEntsOwner(frame.raw.m_handle)
                        != m_dwgOmittedSortEntsOutputSources.end()) {
                    const auto* actualDictionary =
                        dynamic_cast<const DRW_Dictionary*>(&actual);
                    const auto* expectedDictionary =
                        static_cast<const DRW_Dictionary*>(
                            comparisonSource);
                    std::cerr
                        << "SORTENTSTABLE owner DICTIONARY body proof: "
                        << "handle=" << frame.raw.m_handle
                        << " matched=" << matched
                        << " expected-entries="
                        << (expectedDictionary != nullptr
                            ? expectedDictionary->m_entries.size() : 0u)
                        << " actual-entries="
                        << (actualDictionary != nullptr
                            ? actualDictionary->m_entries.size() : 0u)
                        << " source=" << (source != nullptr)
                        << " owner=" << actual.parentHandle
                        << " xdict=" << actual.xDictHandle << '\n';
                }
                return true; // A partial projection stays explicitly unqualified.
            };
            bool decoded = false;
            if (shape.kind == dx_standard_output::Family::Dictionary
                && frame.raw.m_objectType == dwgObjType::DICTIONARY)
                decoded = decoder.decodeRecord<DRW_Dictionary>(body, compare);
            else if (shape.kind == dx_standard_output::Family::Group
                && frame.raw.m_objectType == dwgObjType::GROUP)
                decoded = decoder.decodeRecord<DRW_Group>(body, compare);
            else if (shape.kind == dx_standard_output::Family::Xrecord
                && frame.raw.m_objectType == dwgObjType::XRECORD)
                decoded = decoder.decodeRecord<DRW_XRecord>(body, compare);
            else return true;
            if (!decoded) return false;
            if (!matched) return true;
            const auto cost = sizeof(std::pair<const std::uint32_t, StandardDwgOutputProof>)
                + 4u * sizeof(void*) + proof.references.size() * sizeof(std::uint32_t);
            if (totalReferences > StandardDwgObjectCaptureMaxEntries
                || proof.references.size() > StandardDwgObjectCaptureMaxEntries - totalReferences
                || !standardDwgCaptureFits(bytes, cost)) return false;
            totalReferences += proof.references.size(); bytes += cost;
            return m_standardDwgOutputProofs.emplace(frame.raw.m_handle, std::move(proof)).second;
        });
    } catch (...) {
        return false;
    }
}

bool dx_iface::finalizeStandardDwgOutputProofs() noexcept {
    // These are finalized modeled-field facts, not a source decoder/kernel
    // qualification and not the imported opaque-retention completeness count.
    if (cData == nullptr || cData->m_standardDwgObjectFrames.empty()) return true;
    if (!dxfW || !m_standardDwgOutputInspected || m_standardDwgOutputFinalized) return false;
    try {
        for (auto current = m_standardDwgOutputProofs.begin(); current != m_standardDwgOutputProofs.end();) {
            const auto& proof = current->second;
            const char* name = proof.objectType == dwgObjType::DICTIONARY ? "DICTIONARY"
                : proof.objectType == dwgObjType::GROUP ? "GROUP" : "XRECORD";
            const auto* context = dxfW->getWritingContext();
            const bool identityMatches = proof.identityOnlyDictionary
                ? proof.objectType == dwgObjType::DICTIONARY && context != nullptr
                    && context->ambiguousSourceHandles.count(current->first) == 0u
                    && dxfW->remapHandle(current->first) == proof.emitted
                    && dxfW->dxfWriteRecordHandleCount(proof.emitted) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(proof.emitted, name, "OBJECTS")
                    && dxfW->dxfWriteRecordHasOwner(proof.emitted, proof.owner)
                : dxfW->dxfWriteSourceObjectHasIdentity(current->first,
                    proof.emitted, name, "OBJECTS", proof.owner);
            bool ownerRoleMatches = true;
            if (proof.ownerIsBlockRecord) {
                ownerRoleMatches = dxfW->dxfWriteRecordHandleCount(proof.owner) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(
                        proof.owner, "BLOCK_RECORD", "TABLES");
            }
            if (proof.ownerIsLayerControl) {
                const auto& layerControl =
                    m_standardDwgLayerControlOutputProof;
                ownerRoleMatches = !proof.ownerIsBlockRecord
                    && layerControl.inspected && layerControl.matched
                    && layerControl.generation == proof.generation
                    && layerControl.sourceDictionary == current->first
                    && layerControl.emittedTable == proof.owner
                    && layerControl.emittedDictionary == proof.emitted
                    && dxfW->dxfWriteRecordHandleCount(proof.owner) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(
                        proof.owner, "TABLE", "TABLES")
                    && dxfW->dxfWriteRecordHasOwner(proof.owner, 0u)
                    && dxfW->dxfWriteRecordHandleCount(proof.emitted) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(
                        proof.emitted, "DICTIONARY", "OBJECTS")
                    && dxfW->dxfWriteRecordHasOwner(
                        proof.emitted, proof.owner);
            }
            bool closed = identityMatches && ownerRoleMatches
                && hasQualifiedStandardDwgOutputNames(proof.generation, current->first, true);
            if (proof.extensionDictionary != 0u
                && (!dxfW->dxfWriteRecordHasIdentity(proof.extensionDictionary, "DICTIONARY", "OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(proof.extensionDictionary, proof.emitted)))
                closed = false;
            for (const auto reference : proof.references) {
                const auto count = dxfW->dxfWriteRecordHandleCount(reference);
                const bool blockRecordRole = proof.ownerIsBlockRecord
                    && reference == proof.owner;
                const bool layerControlRole = proof.ownerIsLayerControl
                    && reference == proof.owner;
                if (count != 1u || (blockRecordRole
                    && !dxfW->dxfWriteRecordHasIdentity(
                        reference, "BLOCK_RECORD", "TABLES"))
                    || (layerControlRole
                        && !dxfW->dxfWriteRecordHasIdentity(
                            reference, "TABLE", "TABLES"))) closed = false;
            }
            if (!closed) {
                if (m_debugDwgOutputQualification
                    && std::any_of(
                        m_dwgOmittedSortEntsOutputSources.begin(),
                        m_dwgOmittedSortEntsOutputSources.end(),
                        [&current](const auto& row) {
                            return row.second.ownerDictionary.handle
                                == current->first;
                        }))
                    std::cerr
                        << "SORTENTSTABLE owner DICTIONARY proof closed="
                        << closed << " handle=" << current->first
                        << " identity=" << identityMatches
                        << " owner-role=" << ownerRoleMatches
                        << " names="
                        << hasQualifiedStandardDwgOutputNames(
                               proof.generation, current->first, true)
                        << " refs=" << proof.references.size()
                        << " emitted=" << proof.emitted
                        << " owner=" << proof.owner << '\n';
                current = m_standardDwgOutputProofs.erase(current);
            }
            else ++current;
        }
        // Resolve dictionary-derived GROUP names only after *all* candidate
        // dictionaries have passed their own final identity/edge checks.
        // Source handle order is not a dependency ordering. Index membership
        // once instead of rescanning a large dictionary for every GROUP.
        std::map<std::uint32_t, bool> groupNames;
        for (const auto& candidate : m_standardDwgOutputProofs) {
            const auto& proof = candidate.second;
            if (proof.objectType != dwgObjType::DICTIONARY) continue;
            const auto source = cData->m_standardDwgObjectFrames.find({proof.generation, candidate.first});
            const auto* dictionary = source == cData->m_standardDwgObjectFrames.end() ? nullptr
                : dynamic_cast<const DRW_Dictionary*>(source->second.typedBaseline.get());
            if (!dictionary) return false;
            for (const auto& entry : dictionary->m_entries) {
                const auto target = m_standardDwgOutputProofs.find(entry.m_handle);
                if (target == m_standardDwgOutputProofs.end() || target->second.objectType != dwgObjType::GROUP
                    || target->second.generation != proof.generation) continue;
                const auto groupSource = cData->m_standardDwgObjectFrames.find({proof.generation, target->first});
                const auto* group = groupSource == cData->m_standardDwgObjectFrames.end() ? nullptr
                    : dynamic_cast<const DRW_Group*>(groupSource->second.typedBaseline.get());
                if (!group || group->parentHandle != candidate.first) continue;
                const auto association = groupNames.emplace(target->first, entry.m_name == group->name);
                if (!association.second) association.first->second = false;
            }
        }
        for (auto current = m_standardDwgOutputProofs.begin(); current != m_standardDwgOutputProofs.end();) {
            const auto& proof = current->second;
            bool closed = true;
            if (proof.objectType == dwgObjType::GROUP) {
                const auto association = groupNames.find(current->first);
                closed = association != groupNames.end() && association->second;
            }
            if (!closed) current = m_standardDwgOutputProofs.erase(current);
            else ++current;
        }
        // Handle-bearing legacy EED is admitted only with an exact staged
        // dictionary comparison and closed output references, even in R13
        // explicit-partial mode. An erased/missing proof must not fall back to
        // publishing a dangling reference as a qualified source projection.
        if (dx_legacy_dwg_wire::supported(cData->sourceVersion)
            && dxfW->getVersion() == DRW::AC1014) {
            for (const auto& row : cData->m_standardDwgObjectFrames) {
                const auto& frame = row.second;
                if (frame.generation != cData->importGeneration || !frame.legacyEedWireAtImport
                    || frame.raw.m_objectType != dwgObjType::DICTIONARY) continue;
                const auto* dictionary = dynamic_cast<const DRW_Dictionary*>(frame.typedBaseline.get());
                if (!dictionary) return false;
                const bool hasHandle = std::any_of(dictionary->extData.begin(), dictionary->extData.end(),
                    [](const DRW_Variant* value) { return value && (value->code() == 1005 || value->code() == 1003); });
                if (hasHandle && m_standardDwgOutputProofs.count(frame.raw.m_handle) != 1u) return false;
            }
        }
        m_standardDwgOutputFinalized = true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::finalizeDwgPlotSettingsOutputProofs() noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted)
        return true;
    if (!hasUnchangedDwgPlotSettingsSources())
        return false;
    std::size_t expected = 0u;
    for (const auto& source : cData->m_dwgPlotSettingsSources)
        if (source.first.first == cData->importGeneration)
            ++expected;
    if (expected == 0u) {
        m_dwgPlotSettingsOutputFinalized = true;
        return m_dwgPlotSettingsOutputProofs.empty();
    }
    if (!dxfW || !m_dwgPlotSettingsOutputInspected
        || m_dwgPlotSettingsOutputFinalized
        || !m_standardDwgOutputFinalized
        || m_dwgPlotSettingsOutputProofs.size() != expected)
        return false;
    try {
        const auto* context = dxfW->getWritingContext();
        if (context == nullptr)
            return false;
        for (const auto& row : cData->m_dwgPlotSettingsSources) {
            if (row.first.first != cData->importGeneration)
                continue;
            const DRW_PlotSettings& source = row.second.typedBaseline;
            const auto proofIt =
                m_dwgPlotSettingsOutputProofs.find(row.first.second);
            if (proofIt == m_dwgPlotSettingsOutputProofs.end())
                return false;
            const DwgPlotSettingsOutputProof& proof = proofIt->second;
            const std::uint32_t owner =
                dxfW->remapHandle(source.parentHandle);
            if (proof.generation != cData->importGeneration
                || proof.source != source.handle
                || proof.emitted != dxfW->remapHandle(source.handle)
                || proof.owner != owner
                || context->ambiguousSourceHandles.count(source.handle) != 0u
                || context->ambiguousSourceHandles.count(
                    source.parentHandle) != 0u
                || dxfW->dxfWriteRecordHandleCount(proof.emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    proof.emitted, "PLOTSETTINGS", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(proof.emitted, owner)
                || !dxfW->dxfWriteSourceObjectHasIdentity(
                    source.handle, proof.emitted, "PLOTSETTINGS", "OBJECTS",
                    owner)
                || !cData->hasCompleteDwgDictionaryEntry(
                    source.parentHandle, source.pageSetupName.c_str(),
                    source.handle))
                return false;

            if (!cData->hasNamedObjectDictionary
                || cData->namedObjectDictionary.handle == 0u
                || cData->namedObjectDictionary.handle == DRW::NoHandle)
                return false;
            const std::uint32_t nodHandle =
                cData->namedObjectDictionary.handle;
            if (!cData->hasCompleteDwgDictionaryEntry(
                    nodHandle, "ACAD_PLOTSETTINGS", source.parentHandle))
                return false;
            const auto parentProof =
                m_standardDwgOutputProofs.find(source.parentHandle);
            const auto nodProof = m_standardDwgOutputProofs.find(nodHandle);
            const std::uint32_t emittedParent =
                dxfW->remapHandle(source.parentHandle);
            const std::uint32_t emittedNod = dxfW->remapHandle(nodHandle);
            if (parentProof == m_standardDwgOutputProofs.end()
                || nodProof == m_standardDwgOutputProofs.end()
                || parentProof->second.generation
                    != cData->importGeneration
                || nodProof->second.generation != cData->importGeneration
                || parentProof->second.objectType != dwgObjType::DICTIONARY
                || nodProof->second.objectType != dwgObjType::DICTIONARY
                || parentProof->second.emitted != emittedParent
                || parentProof->second.owner != emittedNod
                || dxfW->dxfWriteRecordHandleCount(emittedParent) != 1u
                || dxfW->dxfWriteRecordHandleCount(emittedNod) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedParent, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    emittedParent, emittedNod)
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedNod, "DICTIONARY", "OBJECTS")
                || std::count(parentProof->second.references.begin(),
                              parentProof->second.references.end(),
                              proof.emitted) != 1
                || std::count(nodProof->second.references.begin(),
                              nodProof->second.references.end(),
                              emittedParent) != 1)
                return false;
            for (const std::uint32_t reference : proof.references)
                if (reference == 0u || reference == DRW::NoHandle
                    || dxfW->dxfWriteRecordHandleCount(reference) != 1u)
                    return false;
            const auto validateTableDependency =
                [this](const DRW_TableEntry::PendingHandleRef& reference,
                       bool layer) {
                    const auto output = m_standardDwgOutputNameProofs.find(
                        {cData->importGeneration, reference.handleRef});
                    if (output == m_standardDwgOutputNameProofs.end()
                        || output->second.generation
                            != cData->importGeneration
                        || output->second.source != reference.handleRef
                        || output->second.layer != layer
                        || !output->second.matched
                        || !output->second.eligible)
                        return false;
                    const std::uint32_t expectedOwner =
                        !layer && dxfW->getVersion() <= DRW::AC1014
                            ? static_cast<std::uint32_t>(DRW::NoHandle)
                            : output->second.table;
                    return dxfW->dxfWriteSourceTableHasIdentity(
                            reference.handleRef, output->second.emitted,
                            layer ? "LAYER" : "APPID", expectedOwner)
                        && dxfW->dxfWriteRecordHasIdentity(
                            output->second.table, "TABLE", "TABLES")
                        && (dxfW->getVersion() <= DRW::AC1014
                            || dxfW->dxfWriteRecordHasOwner(
                                output->second.table, 0u));
                };
            for (const auto& reference :
                 source.dwgEedAppIdReferences)
                if (!validateTableDependency(reference, false))
                    return false;
            for (const auto& reference :
                 source.dwgEedLayerReferences)
                if (!validateTableDependency(reference, true))
                    return false;
        }
        m_dwgPlotSettingsOutputFinalized = true;
        return true;
    } catch (...) {
        return false;
    }
}

void dx_iface::addUnsupportedObject(const DRW_UnsupportedObject& data) {
    if (cData == nullptr)
        return;
    // A raw-only MLINE has no typed callback and therefore no preview. Keep
    // its raw carrier, but fail the explicit preview requirement.
    if (m_requireMLinePreview && cData->sourceFormat == dx_source_format::DWG
        && data.m_isEntity && data.m_objectType == dwgType::MLINE
        && !data.m_typedPayloadValidated)
        noteMLinePreviewFailure(data.m_handle, 0u);
    const bool underlayDefinitionClass =
        data.m_recordName == "PDFDEFINITION"
        || data.m_recordName == "DGNDEFINITION"
        || data.m_recordName == "DWFDEFINITION"
        || data.m_className == "AcDbPdfDefinition"
        || data.m_className == "AcDbDgnDefinition"
        || data.m_className == "AcDbDwfDefinition";
    const bool typedUnderlayDefinition =
        cData->dwgReadOutcome.attempted
        && cData->sourceFormat == dx_source_format::DWG
        && underlayDefinitionClass
        && cData->underlayDefinitions.count(
               {cData->importGeneration, data.m_handle}) == 1u;
    const bool rasterFrame = cData->dwgReadOutcome.attempted
        && isRasterDwgSource(data.m_objectType, data.m_recordName,
                             data.m_className);
    if (rasterFrame)
        retainRasterDwgSource(data);
    // The reader emits this validated legacy control-list carrier for
    // correlation, but it is not a drawable/semantic record. Referenced
    // viewport-header records arrive separately and remain fail-closed.
    const bool viewportEntityHeaderControl =
        data.m_recordName
        == DRW_UnsupportedObject::vportEntityHeaderControlRecordName();
    if (cData->dwgReadOutcome.attempted && !viewportEntityHeaderControl
        && !typedUnderlayDefinition)
        countDwgReadCallback(cData->dwgReadOutcome.opaqueViewCallbacks);

    if (isStandardDwgObjectType(data.m_objectType) && !data.m_isCustomClass) {
        if (cData->dwgReadOutcome.attempted)
            retainStandardDwgObjectFrame(data);
        return;
    }
    if (rasterFrame)
        return;
    // These objects have a complete public DRW_UnderlayDefinition model and
    // arrive through linkUnderlay before the auxiliary raw callback. The typed
    // output route owns them; classifying them as opaque would require a raw
    // callback publication in addition to the typed record.
    if (typedUnderlayDefinition)
        return;

    const auto hasObjectContextDataToken = [](const std::string& value) {
        constexpr char token[] = "OBJECTCONTEXTDATA";
        constexpr std::size_t tokenLength = sizeof(token) - 1u;
        if (value.size() < tokenLength)
            return false;
        for (std::size_t start = 0;
             start <= value.size() - tokenLength; ++start) {
            bool matches = true;
            for (std::size_t offset = 0; offset < tokenLength; ++offset) {
                unsigned char character = static_cast<unsigned char>(
                    value[start + offset]);
                if (character >= 'a' && character <= 'z')
                    character = static_cast<unsigned char>(
                        character - 'a' + 'A');
                if (character != static_cast<unsigned char>(token[offset])) {
                    matches = false;
                    break;
                }
            }
            if (matches)
                return true;
        }
        return false;
    };
    if (hasObjectContextDataToken(data.m_recordName)
        || hasObjectContextDataToken(data.m_className))
        cData->standaloneObjectContextDataPresent = true;

    const bool evaluationGraph =
        data.m_recordName == "ACAD_EVALUATION_GRAPH"
        || data.m_className == "AcDbEvalGraph";
    const bool historyObject =
        data.m_recordName.rfind("ACSH_", 0u) == 0u
        || data.m_className.rfind("AcDbSh", 0u) == 0u;
    if (!viewportEntityHeaderControl && !evaluationGraph && !historyObject
        && !rasterFrame && cData->dwgReadOutcome.attempted)
        (void)retainOpaqueDwgSourceFrame(data);
    if (data.m_isEntity)
        return;

    if (!evaluationGraph && !historyObject)
        return;
    if (cData->acdsHistoryDwgFrameCaptureFailed)
        return;
    if (cData->acdsHistoryDwgFrames.size()
        >= kMaxAdapterAcDsHistoryDwgFrameRecords) {
        cData->acdsHistoryDwgFrameCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    if (!estimateAcDsHistoryDwgFrameBytes(data, estimatedBytes)
        || cData->acdsHistoryDwgFrameRetainedBytes
            > kMaxAdapterAcDsHistoryDwgFrameRetainedBytes
        || estimatedBytes > kMaxAdapterAcDsHistoryDwgFrameRetainedBytes
                               - cData->acdsHistoryDwgFrameRetainedBytes) {
        cData->acdsHistoryDwgFrameCaptureFailed = true;
        return;
    }
    try {
        cData->acdsHistoryDwgFrames.push_back(data);
        cData->acdsHistoryDwgFrameRetainedBytes += estimatedBytes;
        if (cData->dwgReadOutcome.attempted) {
            countDwgReadCallback(
                cData->dwgReadOutcome.opaqueFramesRetainedByAdapter);
            if (cData->sourceFormat == dx_source_format::DWG
                && cData->importGeneration != 0u) {
                if (!recordOpaqueDwgSourceFrameIdentity(data)) {
                    cData->acdsHistoryDwgFrames.pop_back();
                    cData->acdsHistoryDwgFrameRetainedBytes -= estimatedBytes;
                    cData->acdsHistoryDwgFrameCaptureFailed = true;
                    return;
                }
            }
        }
    } catch (...) {
        cData->acdsHistoryDwgFrameCaptureFailed = true;
    }
}

void dx_iface::addObjectContextData(const DRW_ObjectContextData& data) {
    (void)data;
    if (cData != nullptr)
        cData->standaloneObjectContextDataPresent = true;
}

namespace {

bool tableSourcePointEqual(const DRW_Coord& a, const DRW_Coord& b) noexcept {
    return retainedDoubleEqual(a.x,b.x) && retainedDoubleEqual(a.y,b.y) && retainedDoubleEqual(a.z,b.z);
}

bool tableSourceCadValueEqual(const DRW_CadValue& a, const DRW_CadValue& b) noexcept {
    return a.m_formatFlags==b.m_formatFlags && a.m_dataType==b.m_dataType
        && a.m_dataSize==b.m_dataSize && a.m_unitType==b.m_unitType
        && a.m_formatString==b.m_formatString && a.m_valueString==b.m_valueString
        && a.m_handle==b.m_handle && a.m_rawData==b.m_rawData
        && retainedVariantEqual(a.m_value,b.m_value)
        && a.m_value.rawDwgLayerReference()==b.m_value.rawDwgLayerReference();
}

bool tableSourceCellEqual(const DRW_TableCell& a, const DRW_TableCell& b) noexcept {
    const auto scalars=[](const DRW_TableCell& c) {
        return std::tie(c.m_flags,c.m_type,c.m_edgeFlags,c.m_isMerged,c.m_autoFit,c.m_mergedWidth,c.m_mergedHeight,
            c.m_toolTip,c.m_textStyleName,c.m_styleId,c.m_overrideStyleType,c.m_virtualEdgeFlags,c.m_overrideFlags,
            c.m_valueHandle,c.m_textStyleHandle,c.m_textStyleOverrideHandle,c.m_blockHandle,c.m_hasLinkedData,
            c.m_dataLinkHandle,c.m_linkedDataRowCount,c.m_linkedDataColumnCount,c.m_linkedDataUnknown,
            c.m_geometryFlags,c.m_geometryHandle,c.m_geometryRecordFlags,c.m_textColorRgb,c.m_textColorMethod,
            c.m_fillColorRgb,c.m_fillColorMethod,c.m_backgroundEnabled,c.m_textAlignment);
    };
    if (scalars(a)!=scalars(b) || a.m_attributes.size()!=b.m_attributes.size()
        || a.m_contents.size()!=b.m_contents.size()
        || !tableSourcePointEqual(a.m_geometryTopLeft,b.m_geometryTopLeft)
        || !tableSourcePointEqual(a.m_geometryCenter,b.m_geometryCenter)) return false;
    const double left[]={a.m_rotation,a.m_blockScale,a.m_width,a.m_height,a.m_contentWidth,a.m_contentHeight,
        a.m_geometryWidth,a.m_geometryHeight,a.m_textHeight};
    const double right[]={b.m_rotation,b.m_blockScale,b.m_width,b.m_height,b.m_contentWidth,b.m_contentHeight,
        b.m_geometryWidth,b.m_geometryHeight,b.m_textHeight};
    for (std::size_t i=0;i<sizeof(left)/sizeof(left[0]);++i)
        if (!retainedDoubleEqual(left[i],right[i])) return false;
    for (std::size_t i=0;i<a.m_borders.size();++i) {
        const auto& x=a.m_borders[i]; const auto& y=b.m_borders[i];
        if (std::tie(x.m_lineWeight,x.m_visible,x.m_colorRgb,x.m_colorMethod)
            !=std::tie(y.m_lineWeight,y.m_visible,y.m_colorRgb,y.m_colorMethod)) return false;
    }
    for (std::size_t i=0;i<a.m_attributes.size();++i) {
        const auto& x=a.m_attributes[i]; const auto& y=b.m_attributes[i];
        if (std::tie(x.m_attdefHandle,x.m_index,x.m_text,x.m_contentIndex)
            !=std::tie(y.m_attdefHandle,y.m_index,y.m_text,y.m_contentIndex)) return false;
    }
    for (std::size_t i=0;i<a.m_contents.size();++i) {
        const auto& x=a.m_contents[i]; const auto& y=b.m_contents[i];
        if (x.m_type!=y.m_type || x.m_text!=y.m_text || x.m_handle!=y.m_handle
            || !tableSourceCadValueEqual(x.m_value,y.m_value)) return false;
    }
    return true;
}

bool tableSourceContentCoreEqual(const DRW_TableContent& a, const DRW_TableContent& b) noexcept {
    if (a.m_name!=b.m_name || a.m_description!=b.m_description || a.m_tableStyleHandle!=b.m_tableStyleHandle
        || a.m_overrideStyleType!=b.m_overrideStyleType || a.m_fieldHandles!=b.m_fieldHandles
        || a.m_columns.size()!=b.m_columns.size() || a.m_rows.size()!=b.m_rows.size()
        || a.m_mergedRanges.size()!=b.m_mergedRanges.size() || a.m_subrecordRanges.size()!=b.m_subrecordRanges.size()) return false;
    for (std::size_t i=0;i<a.m_columns.size();++i) {
        const auto& x=a.m_columns[i]; const auto& y=b.m_columns[i];
        if (std::tie(x.m_name,x.m_styleId,x.m_overrideStyleType)!=std::tie(y.m_name,y.m_styleId,y.m_overrideStyleType)
            || !retainedDoubleEqual(x.m_width,y.m_width)) return false;
    }
    for (std::size_t i=0;i<a.m_rows.size();++i) {
        const auto& x=a.m_rows[i]; const auto& y=b.m_rows[i];
        if (x.m_styleId!=y.m_styleId || x.m_overrideStyleType!=y.m_overrideStyleType
            || !retainedDoubleEqual(x.m_height,y.m_height) || x.m_cells.size()!=y.m_cells.size()) return false;
        for (std::size_t j=0;j<x.m_cells.size();++j)
            if (!tableSourceCellEqual(x.m_cells[j],y.m_cells[j])) return false;
    }
    for (std::size_t i=0;i<a.m_mergedRanges.size();++i) {
        const auto& x=a.m_mergedRanges[i]; const auto& y=b.m_mergedRanges[i];
        if (std::tie(x.m_topRow,x.m_leftColumn,x.m_bottomRow,x.m_rightColumn)
            !=std::tie(y.m_topRow,y.m_leftColumn,y.m_bottomRow,y.m_rightColumn)) return false;
    }
    for (std::size_t i=0;i<a.m_subrecordRanges.size();++i) {
        const auto& x=a.m_subrecordRanges[i]; const auto& y=b.m_subrecordRanges[i];
        if (std::tie(x.m_name,x.m_startBit,x.m_bitSize,x.m_version,x.m_count,x.m_parseComplete)
            !=std::tie(y.m_name,y.m_startBit,y.m_bitSize,y.m_version,y.m_count,y.m_parseComplete)) return false;
    }
    return true;
}

bool tableSourceScopeEqual(const DRW_TableContentDxfMetadata::Scope& a,
                           const DRW_TableContentDxfMetadata::Scope& b) noexcept {
    if (a.m_customData!=b.m_customData || !retainedCellStyleEqual(a.m_style,b.m_style)
        || a.m_customItems.size()!=b.m_customItems.size()) return false;
    for (std::size_t i=0;i<a.m_customItems.size();++i)
        if (a.m_customItems[i].m_name!=b.m_customItems[i].m_name
            || !tableSourceCadValueEqual(a.m_customItems[i].m_value,b.m_customItems[i].m_value)) return false;
    return true;
}

bool tableSourceGeometryEqual(const DRW_TableGeometryContent& a,
                              const DRW_TableGeometryContent& b) noexcept {
    return tableSourcePointEqual(a.m_topLeft,b.m_topLeft) && tableSourcePointEqual(a.m_center,b.m_center)
        && retainedDoubleEqual(a.m_contentWidth,b.m_contentWidth) && retainedDoubleEqual(a.m_contentHeight,b.m_contentHeight)
        && retainedDoubleEqual(a.m_width,b.m_width) && retainedDoubleEqual(a.m_height,b.m_height)
        && a.m_unknown==b.m_unknown;
}

bool tableSourceMetadataEqual(const DRW_TableContentDxfMetadata& a,
                              const DRW_TableContentDxfMetadata& b) noexcept {
    if (a.m_columns.size()!=b.m_columns.size() || a.m_rows.size()!=b.m_rows.size()
        || a.m_linkedDataUnknown92!=b.m_linkedDataUnknown92 || !retainedCellStyleEqual(a.m_tableStyle,b.m_tableStyle)) return false;
    for (std::size_t i=0;i<a.m_columns.size();++i)
        if (!tableSourceScopeEqual(a.m_columns[i],b.m_columns[i])) return false;
    for (std::size_t i=0;i<a.m_rows.size();++i) {
        const auto& x=a.m_rows[i]; const auto& y=b.m_rows[i];
        if (!tableSourceScopeEqual(x.m_scope,y.m_scope) || x.m_cells.size()!=y.m_cells.size()) return false;
        for (std::size_t j=0;j<x.m_cells.size();++j) {
            const auto& c=x.m_cells[j]; const auto& d=y.m_cells[j];
            if (!tableSourceScopeEqual(c.m_scope,d.m_scope) || c.m_contentFormats.size()!=d.m_contentFormats.size()
                || c.m_geometry.size()!=d.m_geometry.size()) return false;
            for (std::size_t k=0;k<c.m_contentFormats.size();++k) {
                const auto& p=c.m_contentFormats[k]; const auto& q=d.m_contentFormats[k];
                if (static_cast<bool>(p)!=static_cast<bool>(q) || (p && !retainedTableStyleContentEqual(*p,*q))) return false;
            }
            for (std::size_t k=0;k<c.m_geometry.size();++k)
                if (!tableSourceGeometryEqual(c.m_geometry[k],d.m_geometry[k])) return false;
        }
    }
    return true;
}

std::shared_ptr<const DRW_TableContentDxfMetadata> freezeTableSourceMetadata(
        const std::shared_ptr<const DRW_TableContentDxfMetadata>& source) {
    if (!source) return {};
    auto copy=std::make_shared<DRW_TableContentDxfMetadata>(*source);
    for (auto& row : copy->m_rows) for (auto& cell : row.m_cells) for (auto& format : cell.m_contentFormats)
        if (format) format=std::make_shared<const DRW_TableStyleContentFormat>(*format);
    return copy;
}

bool tableSourceRawSpellingsEqual(const DRW_RawDxfObject& raw, std::size_t byteCap,
                                 std::string* validatedBody=nullptr) {
    if (raw.groups.size()!=raw.rawValues.size()) return false;
    if (!raw.hasRawValues) return std::all_of(raw.rawValues.begin(),raw.rawValues.end(),
        [](const UTF8STRING& value) {return value.empty();});
    std::size_t bytes=0u;
    for (const auto& value : raw.rawValues) {
        if (value.find_first_of("\r\n")!=std::string::npos || value.find('\0')!=std::string::npos
            || !addAssociativeRetainedBytes(value.size(),bytes)
            || !addAssociativeRetainedBytes(12u,bytes)) return false;
    }
    if (bytes>byteCap) return false;
    std::string body; body.reserve(bytes);
    for (std::size_t i=0;i<raw.groups.size();++i) {
        body+=std::to_string(raw.groups[i].code()); body+='\n';
        body+=raw.rawValues[i]; body+='\n';
    }
    dxfRW::DxfObjectsWriteView view{};
    view.bytes=body; view.version=raw.m_version; view.binary=false; view.codePage="UTF-8";
    const bool equal=dx_standard_output::rawScalarTransportEqual(raw.groups,body,view,
        [](std::uint32_t source,std::uint32_t& target) {target=source; return true;},false,byteCap,true);
    if (equal && validatedBody) *validatedBody=std::move(body);
    return equal;
}

// Recreate only an in-memory read view. This is not an output-admission path.
// ASCII keeps physical spellings; binary keeps binary text/caret semantics and
// exact double bits. The first pass bounds all writes before stream allocation.
bool tableResourceSourceBody(const DRW_RawDxfObject& raw,std::size_t cap,std::string& body) {
    if (!tableSourceRawSpellingsEqual(raw,cap,&body)) return false;
    for (const auto& value:raw.groups)
        if (value.isLayerRef() || value.rawDwgLayerReference()!=0u || value.dwgCmColorValue()) return false;
    if (raw.hasRawValues) return true;
    std::size_t bytes=0u;
    for (const auto& value:raw.groups) {
        const auto kind=dxfValueKindForCode(value.code(),DxfClassifierProfile::StandaloneSafe);
        std::size_t size=0u;
        if (kind==DxfValueKind::Str || kind==DxfValueKind::Bin) {
            if (value.type()!=DRW_Variant::STRING || !value.content.s
                || value.content.s->find('\0')!=std::string::npos) return false;
            size=value.content.s->size()+1u;
            if (kind==DxfValueKind::Bin && (value.content.s->size()%2u || value.content.s->size()>510u)) return false;
        } else if (kind==DxfValueKind::Dbl) {
            if (value.type()!=DRW_Variant::DOUBLE || !std::isfinite(value.d_val())) return false;
            size=8u;
        } else if (kind==DxfValueKind::I64) {
            if (value.type()!=DRW_Variant::INTEGER64) return false;
            size=8u;
        } else if (kind==DxfValueKind::I16 || kind==DxfValueKind::I32 || kind==DxfValueKind::Bln) {
            if (value.type()!=DRW_Variant::INTEGER) return false;
            const int number=value.i_val();
            if ((kind==DxfValueKind::I16 && (number<-32768 || number>32767))
                || (kind==DxfValueKind::Bln && number!=0 && number!=1)) return false;
            size=kind==DxfValueKind::I16?2u:kind==DxfValueKind::I32?4u:1u;
        } else return false;
        if (!addAssociativeRetainedBytes(size,bytes) || !addAssociativeRetainedBytes(2u,bytes) || bytes>cap) return false;
    }
    std::ostringstream stream(std::ios::out|std::ios::binary);
    dxfWriterBinary writer(&stream);
    for (const auto& value:raw.groups) {
        const int code=value.code();const auto kind=dxfValueKindForCode(code,DxfClassifierProfile::StandaloneSafe);
        bool written=false;
        switch(kind) {
        case DxfValueKind::Str:written=writer.writeRawString(code,*value.content.s);break;
        case DxfValueKind::Dbl:written=writer.writeDouble(code,value.d_val());break;
        case DxfValueKind::I16:written=writer.writeInt16(code,value.i_val());break;
        case DxfValueKind::I32:written=writer.writeInt32(code,value.i_val());break;
        case DxfValueKind::I64:written=writer.writeInt64(code,value.i64_val());break;
        case DxfValueKind::Bln:written=writer.writeBool(code,value.i_val()!=0);break;
        case DxfValueKind::Bin: {
            // Captured binary chunks can use the full one-byte length domain;
            // do not split physical groups through the writer's 127-byte cap.
            const auto& text=*value.content.s;
            stream.put(static_cast<char>(code));stream.put(static_cast<char>(code>>8));
            stream.put(static_cast<char>(text.size()/2u));
            for(std::size_t i=0;i<text.size();i+=2u) {
                unsigned byte=0u;const auto parsed=std::from_chars(text.data()+i,text.data()+i+2u,byte,16);
                if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+i+2u)return false;
                stream.put(static_cast<char>(byte));
            }
            written=stream.good();break;
        }
        default:return false;
        }
        if(!written)return false;
    }
    body=stream.str();
    if(body.size()>bytes)return false;
    dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=raw.m_version;view.binary=true;view.codePage="UTF-8";
    return dx_standard_output::rawScalarTransportEqual(raw.groups,body,view,
        [](std::uint32_t source,std::uint32_t& target){target=source;return true;},false,cap,true);
}

bool tableStyleSourceEqual(const DRW_TableStyle& a,const DRW_TableStyle& b,DRW::Version version) {
    if (!standardDwgCommonEqual(a,b,version) || a.m_name!=b.m_name || a.m_flowDirection!=b.m_flowDirection
        || a.m_flags!=b.m_flags || !retainedDoubleEqual(a.m_horizontalCellMargin,b.m_horizontalCellMargin)
        || !retainedDoubleEqual(a.m_verticalCellMargin,b.m_verticalCellMargin)
        || a.m_titleSuppressed!=b.m_titleSuppressed || a.m_headerSuppressed!=b.m_headerSuppressed
        || a.m_r24PrefixPresent!=b.m_r24PrefixPresent
        || a.m_r24ClassVersion!=b.m_r24ClassVersion
        || a.m_r24UnknownValue1!=b.m_r24UnknownValue1
        || a.m_r24UnknownValue2!=b.m_r24UnknownValue2
        || a.m_unknownHandle!=b.m_unknownHandle || !retainedCellStyleEqual(a.m_tableCellStyle,b.m_tableCellStyle)
        || a.m_rowStyles.size()!=b.m_rowStyles.size() || a.m_cellStyles.size()!=b.m_cellStyles.size()
        || a.m_subrecordRanges.size()!=b.m_subrecordRanges.size()
        || a.hasDxfDescriptionBaseline()!=b.hasDxfDescriptionBaseline()
        || a.dxfOriginalDescription()!=b.dxfOriginalDescription() || a.dxfOriginalDescriptionRaw()!=b.dxfOriginalDescriptionRaw()) return false;
    for(std::size_t i=0;i<a.m_rowStyles.size();++i) {
        const auto& x=a.m_rowStyles[i];const auto& y=b.m_rowStyles[i];
        if(x.m_textStyleName!=y.m_textStyleName || x.m_textStyleHandle!=y.m_textStyleHandle
            || !retainedDoubleEqual(x.m_textHeight,y.m_textHeight) || x.m_textAlignment!=y.m_textAlignment
            || x.m_textColor!=y.m_textColor || x.m_fillColor!=y.m_fillColor
            || !retainedTableStyleColorEqual(x.m_textColorCmc,y.m_textColorCmc)
            || !retainedTableStyleColorEqual(x.m_fillColorCmc,y.m_fillColorCmc)
            || x.m_hasBackgroundColor!=y.m_hasBackgroundColor || x.m_valueDataType!=y.m_valueDataType
            || x.m_valueUnitType!=y.m_valueUnitType || x.m_valueFormatString!=y.m_valueFormatString
            || !retainedTableStyleBordersEqual(x.m_borders,y.m_borders)) return false;
    }
    for(std::size_t i=0;i<a.m_cellStyles.size();++i)
        if(!retainedCellStyleEqual(a.m_cellStyles[i],b.m_cellStyles[i]))return false;
    for(std::size_t i=0;i<a.m_subrecordRanges.size();++i) {
        const auto& x=a.m_subrecordRanges[i];const auto& y=b.m_subrecordRanges[i];
        if(x.m_name!=y.m_name || x.m_startBit!=y.m_startBit || x.m_bitSize!=y.m_bitSize
            || x.m_version!=y.m_version || x.m_count!=y.m_count || x.m_parseComplete!=y.m_parseComplete)return false;
    }
    return true;
}

void appendDwgDynamicString(std::vector<DRW_Variant>& groups, int code,
                            const std::string& value) {
    groups.emplace_back(code, value);
}

void appendDwgDynamicInt(std::vector<DRW_Variant>& groups, int code,
                         std::int32_t value) {
    groups.emplace_back(code, value);
}

void appendDwgDynamicHandle(std::vector<DRW_Variant>& groups, int code,
                            std::uint32_t value, dxfRW& writer) {
    groups.emplace_back(code, writer.toHexStrHandle(value));
}

bool appendDwgDynamicObjectHeader(
        std::vector<DRW_Variant>& groups, const DRW_TableEntry& source,
        std::uint32_t owner, dxfRW& writer,
        bool ownerBeforeAppData = false,
        bool allowReactorAppData = false,
        bool allowExtendedData = false) {
    if (source.handle == 0u || source.handle == DRW::NoHandle
        || owner == 0u || owner == DRW::NoHandle || source.xDictHandle != 0u
        || (!allowReactorAppData && !source.appData.empty())
        || (!allowExtendedData && !source.extData.empty()))
        return false;
    bool hasReactorAppGroup = false;
    if (allowReactorAppData) {
        for (const auto& application : source.appData) {
            if (dx_standard_output::appName(application) != "ACAD_REACTORS"
                || hasReactorAppGroup
                || !dx_standard_output::reservedGroupExact(
                    application, source, true))
                return false;
            hasReactorAppGroup = true;
        }
    }
    appendDwgDynamicHandle(groups, 5, source.handle, writer);
    if (ownerBeforeAppData)
        appendDwgDynamicHandle(groups, 330, owner, writer);
    if (!source.reactorHandles.empty() || hasReactorAppGroup) {
        appendDwgDynamicString(groups, 102, "{ACAD_REACTORS");
        for (const std::uint32_t reactor : source.reactorHandles) {
            if (reactor == 0u || reactor == DRW::NoHandle)
                return false;
            appendDwgDynamicHandle(groups, 330, reactor, writer);
        }
        appendDwgDynamicString(groups, 102, "}");
    }
    if (!ownerBeforeAppData)
        appendDwgDynamicHandle(groups, 330, owner, writer);
    return true;
}

bool appendDwgDynamicObjectXdata(
        std::vector<DRW_Variant>& groups, const DRW_TableEntry& source,
        dxfRW& writer) {
    for (const DRW_Variant* value : source.extData) {
        if (value == nullptr || value->code() < 1000 || value->code() > 1071)
            return false;
        if (value->code() >= 1010 && value->code() <= 1013) {
            const DRW_Coord* point = value->coord();
            if (value->type() != DRW_Variant::COORD || point == nullptr
                || !std::isfinite(point->x) || !std::isfinite(point->y)
                || !std::isfinite(point->z))
                return false;
            groups.emplace_back(value->code(), point->x);
            groups.emplace_back(value->code() + 10, point->y);
            groups.emplace_back(value->code() + 20, point->z);
            continue;
        }
        if (value->code() != 1005) {
            const bool valid =
                ((value->code() == 1000 || value->code() == 1001
                  || value->code() == 1002 || value->code() == 1003)
                    && value->type() == DRW_Variant::STRING
                    && value->c_str() != nullptr)
                || (value->code() == 1004
                    && ((value->type() == DRW_Variant::STRING
                         && value->c_str() != nullptr)
                        || (value->type() == DRW_Variant::BINARY
                            && value->binary() != nullptr
                            && value->binary()->size()
                                <= DRW::kMaxDxfBinaryPayloadBytes)))
                || ((value->code() == 1040 || value->code() == 1041
                     || value->code() == 1042)
                    && value->type() == DRW_Variant::DOUBLE
                    && std::isfinite(value->d_val()))
                || (value->code() == 1070
                    && value->type() == DRW_Variant::INTEGER)
                || (value->code() == 1071
                    && (value->type() == DRW_Variant::INTEGER
                        || value->type() == DRW_Variant::INTEGER64));
            if (!valid)
                return false;
            groups.push_back(*value);
            continue;
        }
        if (value->type() != DRW_Variant::STRING || value->c_str() == nullptr)
            return false;
        const std::string_view text(value->c_str());
        std::uint64_t parsed = 0u;
        const std::from_chars_result result = std::from_chars(
            text.data(), text.data() + text.size(), parsed, 16);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size()
            || parsed > std::numeric_limits<std::uint32_t>::max())
            return false;
        groups.emplace_back(1005, writer.toHexStrHandle(
            static_cast<std::uint32_t>(parsed)));
    }
    return true;
}
}
