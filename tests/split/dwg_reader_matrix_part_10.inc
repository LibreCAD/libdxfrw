#line 18416 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testPersistentManagerIncompleteBodyTail(TestContext& t) {
    using namespace persistent_manager_test;

    Options manager;
    manager.classNumber = 601u;
    manager.handle = 0xD63u;
    manager.classVersion = 2;
    manager.unknown0 = 0;
    manager.unknown2 = 2;
    manager.associationStepCount = 392;
    manager.associationSubentities = 298;
    manager.stepCount = 6;
    manager.steps = {0, 7, 2, 0, 1, 1};
    manager.hasSubentityCount = true;
    manager.subentityCount = 0;
    manager.opaqueBodyTailBits = 64u;
    Options sentinel = manager;
    sentinel.handle = 0xD64u;
    sentinel.opaqueBodyTailBits = 0u;

    Frame managerObject, sentinelObject;
    std::vector<std::uint8_t> managerFrame, sentinelFrame;
    const bool built = makeFrame(manager, managerObject)
        && wrapFrame(manager, managerObject, managerFrame)
        && makeFrame(sentinel, sentinelObject)
        && wrapFrame(sentinel, sentinelObject, sentinelFrame);
    t.expect(built,
             "bounded PERSUBENTMGR suffix and following control are generated in memory");
    if (!built)
        return;

    const auto sentinelOffset = static_cast<std::uint32_t>(managerFrame.size());
    std::vector<std::uint8_t> bytes = managerFrame;
    bytes.insert(bytes.end(), sentinelFrame.begin(), sentinelFrame.end());
    PersistentManagerDispatchReader reader(
        bytes, manager.version, manager.classNumber);
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(
        bytes, manager.handle, sentinelOffset, sentinel.handle, sink);
    const auto parsedManager = std::find_if(
        sink.typed.begin(), sink.typed.end(), [&manager](
            const DRW_AssociativeObject& object) {
            return object.handle == manager.handle;
        });
    const auto parsedSentinel = std::find_if(
        sink.typed.begin(), sink.typed.end(), [&sentinel](
            const DRW_AssociativeObject& object) {
            return object.handle == sentinel.handle;
        });
    const auto rawManager = std::find_if(
        sink.raw.begin(), sink.raw.end(), [&manager](
            const DRW_UnsupportedObject& object) {
            return object.m_handle == manager.handle;
        });
    const auto managerPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [&manager](const DRW_DwgFramePublication& publication) {
            return publication.m_handle == manager.handle;
        });
    const auto sentinelPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [&sentinel](const DRW_DwgFramePublication& publication) {
            return publication.m_handle == sentinel.handle;
        });
    const bool partialBodyRetained = parsedManager != sink.typed.end()
        && parsedManager->m_persistentAssocStepCount == 392u
        && parsedManager->m_persistentAssocSubentityCount == 298u
        && parsedManager->m_persistentSteps
            == std::vector<std::uint32_t>{0u, 7u, 2u, 0u, 1u, 1u}
        && parsedManager->m_prefixStatuses.size() == 1u
        && parsedManager->m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Partial;
    const bool opaqueCarrierRetained = rawManager != sink.raw.end()
        && rawManager->m_rawBytes == managerObject.payload
        && !rawManager->m_typedPayloadValidated
        && managerPublication != sink.publications.end()
        && managerPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw;
    const bool followingFrameRetained = parsedSentinel != sink.typed.end()
        && parsedSentinel->m_prefixStatuses.size() == 1u
        && parsedSentinel->m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Complete
        && sentinelPublication != sink.publications.end()
        && sentinelPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::TypedAndRaw;
    const bool exactDisposition = read && reader.objectFailures() == 0u
        && partialBodyRetained && opaqueCarrierRetained
        && followingFrameRetained
        && sink.typed.size() == 2u && sink.raw.size() == 2u
        && sink.publications.size() == 2u;
    t.expect(exactDisposition,
             "unconsumed bounded body suffix remains unvalidated while the following complete frame publishes");
}

void testPersistentManagerPrefixDispatchCoreProfiles(TestContext& t) {
    using namespace persistent_manager_test;
    for (const std::uint16_t ordinal : {601u, 667u}) {
        for (int mode = 0; mode < 8; ++mode) {
            Options source;
            source.classNumber = ordinal;
            if (mode == 1)
                source.hasSubentityCount = true;
            else if (mode == 2)
                source.singleCountBit = true;
            else if (mode == 3)
                source.steps.pop_back();
            else if (mode == 4)
                source.associationSubentities = 1;
            else if (mode == 5) {
                source.version = DRW::AC1024;
                source.associationStepCount = 2;
                source.steps = {1, 2};
            } else if (mode == 6) {
                source.version = DRW::AC1024;
                source.associationStepCount = 2;
            } else if (mode == 7) {
                source.version = DRW::AC1024;
                source.associationStepCount = 4;
                source.steps = {3, 4};
            }
            Options sentinel;
            sentinel.classNumber = ordinal;
            sentinel.version = source.version;
            sentinel.handle = 0xD64u;
            sentinel.hasSubentityCount = true;
            Frame sourceObject, sentinelObject;
            std::vector<std::uint8_t> sourceFrame, sentinelFrame;
            const bool built = makeFrame(source, sourceObject)
                && wrapFrame(source, sourceObject, sourceFrame)
                && makeFrame(sentinel, sentinelObject)
                && wrapFrame(sentinel, sentinelObject, sentinelFrame);
            t.expect(built, "Persistent-manager dispatcher controls are generated from scratch");
            if (!built)
                continue;
            const auto nextOffset = static_cast<std::uint32_t>(sourceFrame.size());
            std::vector<std::uint8_t> bytes = sourceFrame;
            bytes.insert(bytes.end(), sentinelFrame.begin(), sentinelFrame.end());
            DRW_TextCodec codec;
            codec.setVersion(source.version, false);
            dwgBuffer outer(bytes.data(), bytes.size(), &codec);
            DwgObjectFrame checked;
            t.expect(checked.readAt(outer, source.version, 0u)
                         && checked.readAt(outer, source.version, nextOffset),
                     "Partial/malformed payloads retain independently CRC-valid object frames");
            PersistentManagerDispatchReader reader(bytes, source.version, ordinal);
            PersistentManagerDispatchSink sink;
            const bool read = reader.readObjects(bytes, source.handle, nextOffset,
                                                 sentinel.handle, sink);
            const auto rawSource = std::find_if(sink.raw.begin(), sink.raw.end(),
                [&source](const DRW_UnsupportedObject& object) {
                    return object.m_handle == source.handle;
                });
            const auto rawSentinel = std::find_if(sink.raw.begin(), sink.raw.end(),
                [&sentinel](const DRW_UnsupportedObject& object) {
                    return object.m_handle == sentinel.handle;
                });
            const auto typedSource = std::find_if(sink.typed.begin(), sink.typed.end(),
                [&source](const DRW_AssociativeObject& object) {
                    return object.handle == source.handle;
                });
            const auto sourcePublication = std::find_if(
                sink.publications.begin(), sink.publications.end(),
                [&source](const DRW_DwgFramePublication& publication) {
                    return publication.m_handle == source.handle;
                });
            const auto sentinelPublication = std::find_if(
                sink.publications.begin(), sink.publications.end(),
                [&sentinel](const DRW_DwgFramePublication& publication) {
                    return publication.m_handle == sentinel.handle;
                });
            const bool validPrefix = mode <= 1 || mode == 5 || mode == 7;
            const bool rawOnlyFallback = mode == 6;
            const bool accepted = validPrefix || rawOnlyFallback;
            const bool expectedPartialPrefix = mode == 0 || mode == 5 || mode == 7;
            const bool sourcePublicationMatches = accepted
                ? sourcePublication != sink.publications.end()
                    && sourcePublication->m_carrier
                        == ((expectedPartialPrefix || rawOnlyFallback)
                            ? DRW_DwgFramePublication::Carrier::Raw
                            : DRW_DwgFramePublication::Carrier::TypedAndRaw)
                : sourcePublication == sink.publications.end();
            bool partialPrefixMatches = !expectedPartialPrefix;
            if (expectedPartialPrefix && typedSource != sink.typed.end()) {
                const UTF8STRING expectedVersion = mode == 5 || mode == 7
                    ? "AC1024" : "AC1021";
                partialPrefixMatches = typedSource->m_classVersion == 2u
                    && typedSource->m_persistentUnknown0 == 0u
                    && typedSource->m_persistentUnknown2 == 2u
                    && typedSource->m_persistentAssocStepCount
                        == static_cast<std::uint32_t>(source.associationStepCount)
                    && typedSource->m_persistentAssocSubentityCount == 0u
                    && typedSource->m_persistentSteps.size() == 2u
                    && typedSource->m_persistentSteps[0]
                        == static_cast<std::uint32_t>(source.steps[0])
                    && typedSource->m_persistentSteps[1]
                        == static_cast<std::uint32_t>(source.steps[1])
                    && typedSource->m_persistentSubentityIds.empty()
                    && typedSource->m_prefixStatuses.size() == 1u
                    && typedSource->m_prefixStatuses[0].m_status
                        == DRW_AssociativePrefixStatus::ParseStatus::Partial
                    && typedSource->m_prefixStatuses[0].m_decodedCountValue == -1
                    && typedSource->m_prefixStatuses[0].m_sourceAssumption.find(
                        expectedVersion) != UTF8STRING::npos;
            }
            const bool matches = read && reader.objectFailures() == (accepted ? 0u : 1u)
                         && sink.typed.size() == (validPrefix ? 2u : 1u)
                         && sink.raw.size() == 2u
                         && rawSource != sink.raw.end() && rawSentinel != sink.raw.end()
                         && rawSource->m_rawBytes == sourceObject.payload
                         && rawSource->m_objectType == ordinal
                         && rawSource->m_hasClassDefinition
                         && rawSource->m_className == "AcDbPersSubentManager"
                         && !rawSource->m_typedPayloadValidated
                         && !rawSentinel->m_typedPayloadValidated
                         && sourcePublicationMatches
                         && sentinelPublication != sink.publications.end()
                         && sentinelPublication->m_carrier
                              == DRW_DwgFramePublication::Carrier::TypedAndRaw
                         && sink.publications.size() == (accepted ? 2u : 1u)
                         && (typedSource != sink.typed.end()) == validPrefix
                         && partialPrefixMatches;
            t.expect(matches,
                     "Exact partial profiles stay typed, AC1024 unknown bodies stay raw-only, malformed frames fail and the following object publishes");
            if (!matches) {
                std::cerr << "Persistent manager dispatch mode=" << mode
                          << " ordinal=" << ordinal << " read=" << read
                          << " failures=" << reader.objectFailures()
                          << " typed=" << sink.typed.size() << " raw=" << sink.raw.size();
                if (rawSource != sink.raw.end())
                    std::cerr << " sourceRawValidated=" << rawSource->m_typedPayloadValidated
                              << " sourceRawType=" << rawSource->m_objectType
                              << " sourceRawClass=" << rawSource->m_className
                              << " sourceRawBytesEqual=" << (rawSource->m_rawBytes == sourceObject.payload);
                if (rawSentinel != sink.raw.end())
                    std::cerr << " sentinelRawValidated=" << rawSentinel->m_typedPayloadValidated;
                std::cerr << '\n';
            }
        }
    }

    for (const DRW::Version version : {DRW::AC1027, DRW::AC1032}) {
        Options completeManager;
        completeManager.version = version;
        completeManager.classNumber = 601u;
        completeManager.classVersion = 2;
        completeManager.unknown0 = 0;
        completeManager.unknown2 = 2;
        completeManager.associationStepCount = 2;
        completeManager.associationSubentities = 2;
        completeManager.stepCount = 2;
        completeManager.steps = {11, 22};
        completeManager.hasSubentityCount = true;
        completeManager.subentityCount = 2;
        completeManager.subentities = {33, 44};
        Options completeSentinel = completeManager;
        completeSentinel.handle = 0xD64u;
        Frame completeManagerObject, completeSentinelObject;
        std::vector<std::uint8_t> completeManagerFrame,
            completeSentinelFrame;
        const bool completeBuilt = makeFrame(completeManager,
                                              completeManagerObject)
            && wrapFrame(completeManager, completeManagerObject,
                         completeManagerFrame)
            && makeFrame(completeSentinel, completeSentinelObject)
            && wrapFrame(completeSentinel, completeSentinelObject,
                         completeSentinelFrame);
        t.expect(completeBuilt,
                 "complete AC1027/AC1032 PERSUBENTMGR vectors are generated in memory");
        if (!completeBuilt)
            continue;

        const auto sentinelOffset = static_cast<std::uint32_t>(
            completeManagerFrame.size());
        std::vector<std::uint8_t> bytes = completeManagerFrame;
        bytes.insert(bytes.end(), completeSentinelFrame.begin(),
                     completeSentinelFrame.end());
        PersistentManagerDispatchReader reader(
            bytes, version, completeManager.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, completeManager.handle, sentinelOffset,
            completeSentinel.handle, sink);
        const auto source = std::find_if(
            sink.typed.begin(), sink.typed.end(),
            [&completeManager](const DRW_AssociativeObject& object) {
                return object.handle == completeManager.handle;
            });
        const auto rawSource = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&completeManager](const DRW_UnsupportedObject& object) {
                return object.m_handle == completeManager.handle;
            });
        const auto sourcePublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&completeManager](
                const DRW_DwgFramePublication& publication) {
                return publication.m_handle == completeManager.handle;
            });
        const bool exactTypedBody = source != sink.typed.end()
            && source->m_classVersion == 2u
            && source->m_persistentUnknown0 == 0u
            && source->m_persistentUnknown2 == 2u
            && source->m_persistentAssocStepCount == 2u
            && source->m_persistentAssocSubentityCount == 2u
            && source->m_persistentSteps
                == std::vector<std::uint32_t>{11u, 22u}
            && source->m_persistentSubentityIds
                == std::vector<std::uint32_t>{33u, 44u}
            && source->m_prefixStatuses.size() == 1u
            && source->m_prefixStatuses.front().m_status
                == DRW_AssociativePrefixStatus::ParseStatus::Complete;
        const bool completeDisposition = read
            && reader.objectFailures() == 0u
            && exactTypedBody
            && rawSource != sink.raw.end()
            && rawSource->m_rawBytes == completeManagerObject.payload
            && !rawSource->m_typedPayloadValidated
            && sourcePublication != sink.publications.end()
            && sourcePublication->m_carrier
                == DRW_DwgFramePublication::Carrier::TypedAndRaw
            && sink.typed.size() == 2u && sink.raw.size() == 2u
            && sink.publications.size() == 2u;
        t.expect(completeDisposition,
                 version == DRW::AC1027
                     ? "AC1027 PERSUBENTMGR complete scalar vectors publish exact typed fields and following frame"
                     : "AC1032 PERSUBENTMGR complete scalar vectors publish exact typed fields and following frame");
        if (!completeDisposition) {
            std::cerr << "Complete PERSUBENTMGR version="
                      << static_cast<int>(version) << " read=" << read
                      << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size();
            if (source != sink.typed.end())
                std::cerr << " classVersion=" << source->m_classVersion
                          << " unknown=" << source->m_persistentUnknown0
                          << "/" << source->m_persistentUnknown2
                          << " counts=" << source->m_persistentAssocStepCount
                          << "/" << source->m_persistentAssocSubentityCount
                          << " steps=" << source->m_persistentSteps.size()
                          << " firstStep="
                          << (source->m_persistentSteps.empty()
                              ? 0u : source->m_persistentSteps.front())
                          << " lastStep="
                          << (source->m_persistentSteps.empty()
                              ? 0u : source->m_persistentSteps.back())
                          << " subentities="
                          << source->m_persistentSubentityIds.size()
                          << " firstSub="
                          << (source->m_persistentSubentityIds.empty()
                              ? 0u : source->m_persistentSubentityIds.front())
                          << " lastSub="
                          << (source->m_persistentSubentityIds.empty()
                              ? 0u : source->m_persistentSubentityIds.back())
                          << " statuses=" << source->m_prefixStatuses.size()
                          << " prefixStatus="
                          << static_cast<int>(source->m_prefixStatuses.empty()
                              ? DRW_AssociativePrefixStatus::ParseStatus::Missing
                              : source->m_prefixStatuses.front().m_status);
            if (rawSource != sink.raw.end())
                std::cerr << " rawValidated=" << rawSource->m_typedPayloadValidated
                          << " rawBytesMatch="
                          << (rawSource->m_rawBytes
                              == completeManagerObject.payload);
            if (sourcePublication != sink.publications.end())
                std::cerr << " sourceCarrier="
                          << static_cast<int>(sourcePublication->m_carrier);
            std::cerr << '\n';
        }
    }
}

void testPersistentManagerAc1032PartialDispatch(TestContext& t) {
    using namespace persistent_manager_test;
    Options ac1032Source;
    ac1032Source.version = DRW::AC1032;
    ac1032Source.classNumber = 601u;
    // Reproduce the public Platte physical profile: five bounded prefix BLs
    // [2,0,2,0,0], then a two-bit BL-zero tail, followed by the absent-string
    // footer. Keep the tail opaque because its field role is unresolved.
    ac1032Source.classVersion = 2;
    ac1032Source.unknown0 = 0;
    ac1032Source.unknown2 = 2;
    ac1032Source.associationStepCount = 0;
    ac1032Source.associationSubentities = 0;
    ac1032Source.stepCount = 0;
    ac1032Source.steps.clear();
    Options ac1032Sentinel;
    ac1032Sentinel.version = DRW::AC1032;
    ac1032Sentinel.classNumber = ac1032Source.classNumber;
    ac1032Sentinel.handle = 0xD64u;
    ac1032Sentinel.hasSubentityCount = true;
    Frame ac1032SourceObject, ac1032SentinelObject;
    std::vector<std::uint8_t> ac1032SourceFrame, ac1032SentinelFrame;
    const bool ac1032Built = makeFrame(ac1032Source, ac1032SourceObject)
        && wrapFrame(ac1032Source, ac1032SourceObject, ac1032SourceFrame)
        && makeFrame(ac1032Sentinel, ac1032SentinelObject)
        && wrapFrame(ac1032Sentinel, ac1032SentinelObject,
                     ac1032SentinelFrame);
    t.expect(ac1032Built,
             "AC1032 raw-only PERSUBENTMGR and following control are generated in memory");
    if (ac1032Built) {
        const auto nextOffset = static_cast<std::uint32_t>(
            ac1032SourceFrame.size());
        std::vector<std::uint8_t> bytes = ac1032SourceFrame;
        bytes.insert(bytes.end(), ac1032SentinelFrame.begin(),
                     ac1032SentinelFrame.end());
        PersistentManagerDispatchReader reader(
            bytes, DRW::AC1032, ac1032Source.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, ac1032Source.handle, nextOffset, ac1032Sentinel.handle,
            sink);
        const auto rawSource = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1032Source](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1032Source.handle;
            });
        const auto rawSentinel = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1032Sentinel](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1032Sentinel.handle;
            });
        const auto sourcePublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1032Source](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1032Source.handle;
            });
        const auto sentinelPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1032Sentinel](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1032Sentinel.handle;
            });
        const auto typedSource = std::find_if(
            sink.typed.begin(), sink.typed.end(),
            [&ac1032Source](const DRW_AssociativeObject& object) {
                return object.handle == ac1032Source.handle;
            });
        const bool partialPrefix = typedSource != sink.typed.end()
            && typedSource->m_classVersion == 2u
            && typedSource->m_persistentUnknown0 == 0u
            && typedSource->m_persistentUnknown2 == 2u
            && typedSource->m_persistentAssocStepCount == 0u
            && typedSource->m_persistentAssocSubentityCount == 0u
            && typedSource->m_persistentSteps.empty()
            && typedSource->m_persistentSubentityIds.empty()
            && typedSource->m_prefixStatuses.size() == 1u
            && typedSource->m_prefixStatuses.front().m_status
                == DRW_AssociativePrefixStatus::ParseStatus::Partial
            && typedSource->m_prefixStatuses.front().m_sourceAssumption.find(
                "AC1032") != UTF8STRING::npos;
        const bool partialRecovery = read && reader.objectFailures() == 0u
            && sink.typed.size() == 2u
            && partialPrefix
            && sink.raw.size() == 2u
            && rawSource != sink.raw.end()
            && rawSource->m_rawBytes == ac1032SourceObject.payload
            && rawSource->m_version == DRW::AC1032
            && rawSource->m_recordName == "ACDBPERSSUBENTMANAGER"
            && rawSource->m_className == "AcDbPersSubentManager"
            && !rawSource->m_typedPayloadValidated
            && rawSource->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawSource->m_parentHandle == 0xCu
            && rawSource->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawSentinel != sink.raw.end()
            && sourcePublication != sink.publications.end()
            && sourcePublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sentinelPublication != sink.publications.end()
            && sentinelPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::TypedAndRaw
            && sink.publications.size() == 2u;
        t.expect(partialRecovery,
                 "AC1032 source-bound PERSUBENTMGR prefix publishes partial typed fields and preserves the opaque carrier and following object");
        if (!partialRecovery) {
            std::cerr << "AC1032 PERSUBENTMGR raw-only recovery: read="
                      << read << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size();
            if (rawSource != sink.raw.end())
                std::cerr << " sourceBytes=" << rawSource->m_rawBytes.size()
                          << " sourceValidated="
                          << rawSource->m_typedPayloadValidated
                          << " owner=" << rawSource->m_parentHandle
                          << " reactors=" << rawSource->m_reactorHandles.size();
            std::cerr << '\n';
        }

        Options truncatedManager = ac1032Source;
        Frame truncatedManagerObject = ac1032SourceObject;
        std::vector<std::uint8_t> truncatedManagerFrame;
        bool truncatedBuilt = truncatedManagerObject.handleBits > 0u;
        if (truncatedBuilt) {
            --truncatedManagerObject.handleBits;
            truncatedBuilt = wrapFrame(truncatedManager,
                                       truncatedManagerObject,
                                       truncatedManagerFrame);
        }
        t.expect(truncatedBuilt,
                 "AC1032 PERSUBENTMGR truncated common-handle frame is generated in memory");
        if (truncatedBuilt) {
            const auto truncatedNextOffset = static_cast<std::uint32_t>(
                truncatedManagerFrame.size());
            std::vector<std::uint8_t> truncatedBytes = truncatedManagerFrame;
            truncatedBytes.insert(truncatedBytes.end(),
                                  ac1032SentinelFrame.begin(),
                                  ac1032SentinelFrame.end());
            PersistentManagerDispatchReader truncatedReader(
                truncatedBytes, DRW::AC1032,
                truncatedManager.classNumber);
            PersistentManagerDispatchSink truncatedSink;
            const bool truncatedRead = truncatedReader.readObjects(
                truncatedBytes, truncatedManager.handle,
                truncatedNextOffset, ac1032Sentinel.handle,
                truncatedSink);
            const bool sourceWithheld =
                std::none_of(truncatedSink.raw.begin(), truncatedSink.raw.end(),
                    [&truncatedManager](const DRW_UnsupportedObject& object) {
                        return object.m_handle == truncatedManager.handle;
                    })
                && std::none_of(truncatedSink.publications.begin(),
                    truncatedSink.publications.end(),
                    [&truncatedManager](
                        const DRW_DwgFramePublication& publication) {
                        return publication.m_handle == truncatedManager.handle;
                    });
            const bool sentinelSurvived = truncatedSink.raw.size() == 1u
                && truncatedSink.raw.front().m_handle
                    == ac1032Sentinel.handle
                && truncatedSink.publications.size() == 1u
                && truncatedSink.publications.front().m_handle
                    == ac1032Sentinel.handle;
            // Record-level parse failures are softened: the OBJECTS read
            // itself completes while withholding the bad record.
            const bool truncatedRejected = truncatedRead
                && truncatedReader.objectFailures() == 1u
                && sourceWithheld && sentinelSurvived;

            PersistentManagerDispatchReader correctedReader(
                bytes, DRW::AC1032, ac1032Source.classNumber);
            PersistentManagerDispatchSink correctedSink;
            const bool correctedRead = correctedReader.readObjects(
                bytes, ac1032Source.handle, nextOffset,
                ac1032Sentinel.handle, correctedSink);
            const bool correctedRetry = correctedRead
                && correctedReader.objectFailures() == 0u
                && correctedSink.typed.size() == 2u
                && std::any_of(correctedSink.typed.begin(),
                    correctedSink.typed.end(),
                    [&ac1032Source](const DRW_AssociativeObject& object) {
                        return object.handle == ac1032Source.handle
                            && object.m_prefixStatuses.size() == 1u
                            && object.m_prefixStatuses.front().m_status
                                == DRW_AssociativePrefixStatus::ParseStatus::Partial;
                    })
                && std::any_of(correctedSink.typed.begin(),
                    correctedSink.typed.end(),
                    [&ac1032Sentinel](const DRW_AssociativeObject& object) {
                        return object.handle == ac1032Sentinel.handle;
                    })
                && correctedSink.raw.size() == 2u
                && correctedSink.raw.front().m_handle
                    == ac1032Source.handle
                && correctedSink.raw.front().m_rawBytes
                    == ac1032SourceObject.payload
                && correctedSink.raw.back().m_handle
                    == ac1032Sentinel.handle
                && correctedSink.publications.size() == 2u;
            t.expect(truncatedRejected && correctedRetry,
                     "truncated AC1032 PERSUBENTMGR common handle tail is withheld, following object survives, and corrected input retries the partial prefix");
            if (!truncatedRejected || !correctedRetry) {
                std::cerr << "AC1032 PERSUBENTMGR bounded-shell retry: truncatedRead="
                          << truncatedRead
                          << " failures=" << truncatedReader.objectFailures()
                          << " sourceWithheld=" << sourceWithheld
                          << " sentinelSurvived=" << sentinelSurvived
                          << " truncatedRejected=" << truncatedRejected
                          << " raw=" << truncatedSink.raw.size()
                          << " publications=" << truncatedSink.publications.size()
                          << " correctedRead=" << correctedRead
                          << " correctedFailures=" << correctedReader.objectFailures()
                          << " correctedRetry=" << correctedRetry
                          << " correctedTyped=" << correctedSink.typed.size()
                          << " correctedRaw=" << correctedSink.raw.size()
                          << " correctedPublications=" << correctedSink.publications.size()
                          << '\n';
            }
        }
    }

}

void testPersistentManagerPrefixDispatchR24AndRawProfiles(TestContext& t) {
    using namespace persistent_manager_test;
    testPersistentManagerAc1032PartialDispatch(t);

    for (const DRW::Version version : {DRW::AC1027}) {
        Options manager;
        manager.version = version;
        manager.classNumber = 601u;
        manager.associationStepCount = 0;
        manager.associationSubentities = 0;
        manager.stepCount = 0;
        manager.steps.clear();
        Options sentinel = manager;
        sentinel.handle = 0xD64u;
        Frame managerObject, sentinelObject;
        std::vector<std::uint8_t> managerFrame, sentinelFrame;
        const bool built = makeFrame(manager, managerObject)
            && wrapFrame(manager, managerObject, managerFrame)
            && makeFrame(sentinel, sentinelObject)
            && wrapFrame(sentinel, sentinelObject, sentinelFrame);
        t.expect(built,
                 "AC1027 observed PERSUBENTMGR prefix is generated in memory");
        if (!built)
            continue;

        const auto sentinelOffset = static_cast<std::uint32_t>(
            managerFrame.size());
        std::vector<std::uint8_t> bytes = managerFrame;
        bytes.insert(bytes.end(), sentinelFrame.begin(), sentinelFrame.end());
        PersistentManagerDispatchReader reader(
            bytes, version, manager.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, manager.handle, sentinelOffset, sentinel.handle, sink);
        const auto parsed = std::find_if(
            sink.typed.begin(), sink.typed.end(),
            [&manager](const DRW_AssociativeObject& object) {
                return object.handle == manager.handle;
            });
        const auto raw = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&manager](const DRW_UnsupportedObject& object) {
                return object.m_handle == manager.handle;
            });
        const bool sourcePartial = parsed != sink.typed.end()
            && parsed->m_classVersion == 2u
            && parsed->m_persistentUnknown0 == 0u
            && parsed->m_persistentUnknown2 == 2u
            && parsed->m_persistentAssocStepCount == 0u
            && parsed->m_persistentAssocSubentityCount == 0u
            && parsed->m_persistentSteps.empty()
            && parsed->m_persistentSubentityIds.empty()
            && parsed->m_prefixStatuses.size() == 1u
            && parsed->m_prefixStatuses.front().m_status
                == DRW_AssociativePrefixStatus::ParseStatus::Partial
            && parsed->m_prefixStatuses.front().m_decodedCountValue == -1
            && parsed->m_prefixStatuses.front().m_sourceAssumption.find(
                version == DRW::AC1027 ? "AC1027" : "AC1032")
                != UTF8STRING::npos;
        const bool preservedCarrier = raw != sink.raw.end()
            && raw->m_rawBytes == managerObject.payload
            && !raw->m_typedPayloadValidated;
        const bool exactProfile = read && reader.objectFailures() == 0u
            && sourcePartial && preservedCarrier
            && sink.typed.size() == 2u && sink.raw.size() == 2u
            && sink.publications.size() == 2u
            && std::any_of(sink.typed.begin(), sink.typed.end(),
                [&sentinel](const DRW_AssociativeObject& object) {
                    return object.handle == sentinel.handle;
                });
        t.expect(exactProfile,
                 "AC1027 source-bound PERSUBENTMGR prefix publishes partial typed fields, opaque tail and following frame");

        // One extra body bit must not widen this exact source profile. The
        // normal vector parser rejects the incomplete tail and raw-shell
        // recovery retains the object without publishing the typed prefix.
        Options nearMiss = manager;
        nearMiss.singleCountBit = true;
        Frame nearMissObject;
        std::vector<std::uint8_t> nearMissFrame;
        const bool nearMissBuilt = makeFrame(nearMiss, nearMissObject)
            && wrapFrame(nearMiss, nearMissObject, nearMissFrame);
        t.expect(nearMissBuilt,
                 "near-miss PERSUBENTMGR body bound is generated in memory");
        if (!nearMissBuilt)
            continue;
        const auto nearMissSentinelOffset = static_cast<std::uint32_t>(
            nearMissFrame.size());
        std::vector<std::uint8_t> nearMissBytes = nearMissFrame;
        nearMissBytes.insert(nearMissBytes.end(), sentinelFrame.begin(),
                             sentinelFrame.end());
        PersistentManagerDispatchReader nearMissReader(
            nearMissBytes, version, nearMiss.classNumber);
        PersistentManagerDispatchSink nearMissSink;
        const bool nearMissRead = nearMissReader.readObjects(
            nearMissBytes, nearMiss.handle, nearMissSentinelOffset,
            sentinel.handle, nearMissSink);
        const bool nearMissRawOnly = nearMissRead
            && nearMissReader.objectFailures() == 0u
            && nearMissSink.typed.size() == 1u
            && nearMissSink.typed.front().handle == sentinel.handle
            && nearMissSink.raw.size() == 2u
            && nearMissSink.raw.front().m_handle == nearMiss.handle
            && nearMissSink.raw.front().m_rawBytes == nearMissObject.payload
            && !nearMissSink.raw.front().m_typedPayloadValidated
            && nearMissSink.publications.size() == 2u;
        t.expect(nearMissRawOnly,
                 "one-bit near miss remains raw-only and following object recovers");

        Options invalidTail = manager;
        invalidTail.invalidTwoBitTail = true;
        Frame invalidTailObject;
        std::vector<std::uint8_t> invalidTailFrame;
        const bool invalidTailBuilt = makeFrame(invalidTail, invalidTailObject)
            && wrapFrame(invalidTail, invalidTailObject, invalidTailFrame);
        t.expect(invalidTailBuilt,
                 "truncated two-bit PERSUBENTMGR BL tail is generated in memory");
        if (!invalidTailBuilt)
            continue;
        const auto invalidTailSentinelOffset = static_cast<std::uint32_t>(
            invalidTailFrame.size());
        std::vector<std::uint8_t> invalidTailBytes = invalidTailFrame;
        invalidTailBytes.insert(invalidTailBytes.end(), sentinelFrame.begin(),
                                sentinelFrame.end());
        PersistentManagerDispatchReader invalidTailReader(
            invalidTailBytes, version, invalidTail.classNumber);
        PersistentManagerDispatchSink invalidTailSink;
        const bool invalidTailRead = invalidTailReader.readObjects(
            invalidTailBytes, invalidTail.handle, invalidTailSentinelOffset,
            sentinel.handle, invalidTailSink);
        const bool invalidTailRawOnly = invalidTailRead
            && invalidTailReader.objectFailures() == 0u
            && invalidTailSink.typed.size() == 1u
            && invalidTailSink.typed.front().handle == sentinel.handle
            && invalidTailSink.raw.size() == 2u
            && invalidTailSink.raw.front().m_handle == invalidTail.handle
            && invalidTailSink.raw.front().m_rawBytes == invalidTailObject.payload
            && !invalidTailSink.raw.front().m_typedPayloadValidated
            && invalidTailSink.publications.size() == 2u;
        t.expect(invalidTailRawOnly,
                 "truncated two-bit BL tail is rejected from the partial profile and following object recovers");
    }

    Options ac1027RawManager;
    ac1027RawManager.version = DRW::AC1027;
    ac1027RawManager.classNumber = 601u;
    Options ac1027RawManagerNext = ac1027RawManager;
    ac1027RawManagerNext.handle = 0xD64u;
    Frame ac1027RawManagerObject, ac1027RawManagerNextObject;
    std::vector<std::uint8_t> ac1027RawManagerFrame;
    std::vector<std::uint8_t> ac1027RawManagerNextFrame;
    const bool ac1027RawManagerBuilt =
        makeFrame(ac1027RawManager, ac1027RawManagerObject)
        && wrapFrame(ac1027RawManager, ac1027RawManagerObject,
                     ac1027RawManagerFrame)
        && makeFrame(ac1027RawManagerNext, ac1027RawManagerNextObject)
        && wrapFrame(ac1027RawManagerNext, ac1027RawManagerNextObject,
                     ac1027RawManagerNextFrame);
    t.expect(ac1027RawManagerBuilt,
             "AC1027 PERSUBENTMGR raw-only shell control is generated in memory");
    if (ac1027RawManagerBuilt) {
        const auto nextOffset = static_cast<std::uint32_t>(
            ac1027RawManagerFrame.size());
        std::vector<std::uint8_t> bytes = ac1027RawManagerFrame;
        bytes.insert(bytes.end(), ac1027RawManagerNextFrame.begin(),
                     ac1027RawManagerNextFrame.end());
        PersistentManagerDispatchReader reader(
            bytes, DRW::AC1027, ac1027RawManager.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, ac1027RawManager.handle, nextOffset,
            ac1027RawManagerNext.handle, sink);
        const auto rawFirst = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1027RawManager](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1027RawManager.handle;
            });
        const auto rawNext = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1027RawManagerNext](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1027RawManagerNext.handle;
            });
        const auto firstPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1027RawManager](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1027RawManager.handle;
            });
        const auto nextPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1027RawManagerNext](
                const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1027RawManagerNext.handle;
            });
        const bool rawOnlyAc1027Manager = read
            && reader.objectFailures() == 0u
            && sink.typed.empty() && sink.raw.size() == 2u
            && rawFirst != sink.raw.end()
            && rawFirst->m_rawBytes == ac1027RawManagerObject.payload
            && rawFirst->m_version == DRW::AC1027
            && rawFirst->m_objectType == ac1027RawManager.classNumber
            && rawFirst->m_recordName == "ACDBPERSSUBENTMANAGER"
            && rawFirst->m_className == "AcDbPersSubentManager"
            && !rawFirst->m_typedPayloadValidated
            && rawFirst->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawFirst->m_parentHandle == 0xCu
            && rawFirst->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawNext != sink.raw.end()
            && rawNext->m_rawBytes == ac1027RawManagerNextObject.payload
            && firstPublication != sink.publications.end()
            && firstPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && nextPublication != sink.publications.end()
            && nextPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sink.publications.size() == 2u;
        t.expect(rawOnlyAc1027Manager,
                 "AC1027 disputed PERSUBENTMGR frames publish raw-only after shell validation and retain the following frame");
        if (!rawOnlyAc1027Manager) {
            std::cerr << "AC1027 PERSUBENTMGR raw-only recovery: read="
                      << read << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size();
            std::cerr << '\n';
        }

        // A valid outer object CRC is not enough to publish a raw-only
        // manager when its common handle stream is truncated. Keep the later
        // frame readable, then prove the original generated profile succeeds
        // after the handle-span bound is restored.
        Options truncatedManager = ac1027RawManager;
        Frame truncatedManagerObject = ac1027RawManagerObject;
        std::vector<std::uint8_t> truncatedManagerFrame;
        bool truncatedBuilt = truncatedManagerObject.handleBits > 0u;
        if (truncatedBuilt) {
            --truncatedManagerObject.handleBits;
            truncatedBuilt = wrapFrame(truncatedManager,
                                       truncatedManagerObject,
                                       truncatedManagerFrame);
        }
        t.expect(truncatedBuilt,
                 "AC1027 PERSUBENTMGR truncated common-handle frame is generated in memory");
        if (truncatedBuilt) {
            const auto truncatedNextOffset = static_cast<std::uint32_t>(
                truncatedManagerFrame.size());
            std::vector<std::uint8_t> truncatedBytes = truncatedManagerFrame;
            truncatedBytes.insert(truncatedBytes.end(),
                                  ac1027RawManagerNextFrame.begin(),
                                  ac1027RawManagerNextFrame.end());
            PersistentManagerDispatchReader truncatedReader(
                truncatedBytes, DRW::AC1027,
                truncatedManager.classNumber);
            PersistentManagerDispatchSink truncatedSink;
            const bool truncatedRead = truncatedReader.readObjects(
                truncatedBytes, truncatedManager.handle,
                truncatedNextOffset, ac1027RawManagerNext.handle,
                truncatedSink);
            const bool sourceWithheld =
                std::none_of(truncatedSink.raw.begin(), truncatedSink.raw.end(),
                    [&truncatedManager](const DRW_UnsupportedObject& object) {
                        return object.m_handle == truncatedManager.handle;
                    })
                && std::none_of(truncatedSink.publications.begin(),
                    truncatedSink.publications.end(),
                    [&truncatedManager](
                        const DRW_DwgFramePublication& publication) {
                        return publication.m_handle == truncatedManager.handle;
                    });
            const bool sentinelSurvived = truncatedSink.raw.size() == 1u
                && truncatedSink.raw.front().m_handle
                    == ac1027RawManagerNext.handle
                && truncatedSink.publications.size() == 1u
                && truncatedSink.publications.front().m_handle
                    == ac1027RawManagerNext.handle;
            // Record-level parse failures are softened: the OBJECTS read
            // itself completes while withholding the bad record.
            const bool truncatedRejected = truncatedRead
                && truncatedReader.objectFailures() == 1u
                && sourceWithheld && sentinelSurvived;

            PersistentManagerDispatchReader correctedReader(
                bytes, DRW::AC1027, ac1027RawManager.classNumber);
            PersistentManagerDispatchSink correctedSink;
            const bool correctedRead = correctedReader.readObjects(
                bytes, ac1027RawManager.handle, nextOffset,
                ac1027RawManagerNext.handle, correctedSink);
            const bool correctedRetry = correctedRead
                && correctedReader.objectFailures() == 0u
                && correctedSink.typed.empty()
                && correctedSink.raw.size() == 2u
                && correctedSink.raw[0].m_handle
                    == ac1027RawManager.handle
                && correctedSink.raw[0].m_rawBytes
                    == ac1027RawManagerObject.payload
                && correctedSink.raw[1].m_handle
                    == ac1027RawManagerNext.handle
                && correctedSink.publications.size() == 2u;
            t.expect(truncatedRejected && correctedRetry,
                     "truncated PERSUBENTMGR common handle tail is withheld, following object survives, and corrected input retries raw-only");
            if (!truncatedRejected || !correctedRetry) {
                std::cerr << "PERSUBENTMGR bounded-shell retry: truncatedRead="
                          << truncatedRead
                          << " failures=" << truncatedReader.objectFailures()
                          << " sourceWithheld=" << sourceWithheld
                          << " sentinelSurvived=" << sentinelSurvived
                          << " truncatedRejected=" << truncatedRejected
                          << " raw=" << truncatedSink.raw.size()
                          << " publications=" << truncatedSink.publications.size()
                          << " correctedRead=" << correctedRead
                          << " correctedFailures=" << correctedReader.objectFailures()
                          << " correctedRetry=" << correctedRetry
                          << " correctedTyped=" << correctedSink.typed.size()
                          << " correctedRaw=" << correctedSink.raw.size()
                          << " correctedPublications=" << correctedSink.publications.size()
                          << '\n';
            }
        }
    }

}

void verifyPersistentManagerAc1032TableContentRecovery(
        TestContext& t, persistent_manager_test::Options& ac1032ManagerSentinel,
        persistent_manager_test::Frame& managerSentinelObject) {
    using namespace persistent_manager_test;
    Options ac1032TableContent;
    ac1032TableContent.version = DRW::AC1032;
    ac1032TableContent.classNumber = 700u;
    ac1032TableContent.singleCountBit = true;
    Frame tableContentObject;
    std::vector<std::uint8_t> tableContentFrame, managerSentinelFrame;
    const bool tableContentBuilt = makeFrame(ac1032TableContent,
                                              tableContentObject)
        && wrapFrame(ac1032TableContent, tableContentObject,
                     tableContentFrame)
        && makeFrame(ac1032ManagerSentinel, managerSentinelObject)
        && wrapFrame(ac1032ManagerSentinel, managerSentinelObject,
                     managerSentinelFrame);
    t.expect(tableContentBuilt,
             "AC1032 TABLECONTENT raw-only recovery control is generated in memory");
    if (tableContentBuilt) {
        const auto nextOffset = static_cast<std::uint32_t>(
            tableContentFrame.size());
        std::vector<std::uint8_t> bytes = tableContentFrame;
        bytes.insert(bytes.end(), managerSentinelFrame.begin(),
                     managerSentinelFrame.end());
        PersistentManagerDispatchReader reader(
            bytes, DRW::AC1032, ac1032ManagerSentinel.classNumber);
        reader.addTableContentClass(ac1032TableContent.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, ac1032TableContent.handle, nextOffset,
            ac1032ManagerSentinel.handle, sink);
        const auto rawTableContent = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1032TableContent](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1032TableContent.handle;
            });
        const auto rawSentinel = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1032ManagerSentinel](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1032ManagerSentinel.handle;
            });
        const auto tablePublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1032TableContent](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1032TableContent.handle;
            });
        const auto sentinelPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1032ManagerSentinel](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1032ManagerSentinel.handle;
            });
        const bool rawOnlyTableContent = read && reader.objectFailures() == 0u
            && sink.tableContent.empty()
            && sink.typed.size() == 1u
            && sink.typed.front().handle == ac1032ManagerSentinel.handle
            && sink.raw.size() == 2u
            && rawTableContent != sink.raw.end()
            && rawTableContent->m_rawBytes == tableContentObject.payload
            && rawTableContent->m_version == DRW::AC1032
            && rawTableContent->m_objectType
                == ac1032TableContent.classNumber
            && rawTableContent->m_recordName == "TABLECONTENT"
            && rawTableContent->m_className == "AcDbTableContent"
            && !rawTableContent->m_typedPayloadValidated
            && rawTableContent->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawTableContent->m_parentHandle == 0xCu
            && rawTableContent->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawSentinel != sink.raw.end()
            && tablePublication != sink.publications.end()
            && tablePublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sentinelPublication != sink.publications.end()
            && sentinelPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::TypedAndRaw
            && sink.publications.size() == 2u;
        t.expect(rawOnlyTableContent,
                 "AC1032 disputed TABLECONTENT body stays raw-only after shell validation and does not block the following typed object");
        if (!rawOnlyTableContent) {
            std::cerr << "AC1032 TABLECONTENT raw-only recovery: read="
                      << read << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " tableContent=" << sink.tableContent.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size();
            if (rawTableContent != sink.raw.end())
                std::cerr << " sourceBytes="
                          << rawTableContent->m_rawBytes.size()
                          << " sourceValidated="
                          << rawTableContent->m_typedPayloadValidated
                          << " owner=" << rawTableContent->m_parentHandle
                          << " reactors="
                          << rawTableContent->m_reactorHandles.size();
            std::cerr << '\n';
        }
    }

}

void verifyPersistentManagerOsnapRawOnlyProfiles(TestContext& t) {
    using namespace persistent_manager_test;
    Options ac1027RawOsnap;
    ac1027RawOsnap.version = DRW::AC1027;
    ac1027RawOsnap.classNumber = 700u;
    ac1027RawOsnap.associationStepCount = -1;
    Options ac1027RawOsnapNext = ac1027RawOsnap;
    ac1027RawOsnapNext.handle = 0xD64u;
    Frame ac1027RawOsnapObject, ac1027RawOsnapNextObject;
    std::vector<std::uint8_t> ac1027RawOsnapFrame;
    std::vector<std::uint8_t> ac1027RawOsnapNextFrame;
    const bool ac1027RawOsnapBuilt =
        makeFrame(ac1027RawOsnap, ac1027RawOsnapObject)
        && wrapFrame(ac1027RawOsnap, ac1027RawOsnapObject,
                     ac1027RawOsnapFrame)
        && makeFrame(ac1027RawOsnapNext, ac1027RawOsnapNextObject)
        && wrapFrame(ac1027RawOsnapNext, ac1027RawOsnapNextObject,
                     ac1027RawOsnapNextFrame);
    t.expect(ac1027RawOsnapBuilt,
             "AC1027 osnap action-parameter raw-only shell control is generated in memory");
    if (ac1027RawOsnapBuilt) {
        const auto nextOffset = static_cast<std::uint32_t>(
            ac1027RawOsnapFrame.size());
        std::vector<std::uint8_t> bytes = ac1027RawOsnapFrame;
        bytes.insert(bytes.end(), ac1027RawOsnapNextFrame.begin(),
                     ac1027RawOsnapNextFrame.end());
        PersistentManagerDispatchReader reader(bytes, DRW::AC1027, 601u);
        reader.addClass(ac1027RawOsnap.classNumber,
            "ACDBASSOCOSNAPPOINTREFACTIONPARAM",
            "AcDbAssocOsnapPointRefActionParam");
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, ac1027RawOsnap.handle, nextOffset,
            ac1027RawOsnapNext.handle, sink);
        const auto rawFirst = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1027RawOsnap](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1027RawOsnap.handle;
            });
        const auto rawNext = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1027RawOsnapNext](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1027RawOsnapNext.handle;
            });
        const auto firstPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1027RawOsnap](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1027RawOsnap.handle;
            });
        const auto nextPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1027RawOsnapNext](
                const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1027RawOsnapNext.handle;
            });
        const bool rawOnlyAc1027Osnap = read
            && reader.objectFailures() == 0u
            && sink.typed.empty() && sink.raw.size() == 2u
            && rawFirst != sink.raw.end()
            && rawFirst->m_rawBytes == ac1027RawOsnapObject.payload
            && rawFirst->m_version == DRW::AC1027
            && rawFirst->m_objectType == ac1027RawOsnap.classNumber
            && rawFirst->m_recordName
                == "ACDBASSOCOSNAPPOINTREFACTIONPARAM"
            && rawFirst->m_className == "AcDbAssocOsnapPointRefActionParam"
            && !rawFirst->m_typedPayloadValidated
            && rawFirst->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawFirst->m_parentHandle == 0xCu
            && rawFirst->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawNext != sink.raw.end()
            && rawNext->m_rawBytes == ac1027RawOsnapNextObject.payload
            && firstPublication != sink.publications.end()
            && firstPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && nextPublication != sink.publications.end()
            && nextPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sink.publications.size() == 2u;
        t.expect(rawOnlyAc1027Osnap,
                 "AC1027 disputed osnap action-parameter frames publish raw-only after shell validation and retain the following frame");
        if (!rawOnlyAc1027Osnap) {
            std::cerr << "AC1027 osnap action-parameter raw-only recovery: read="
                      << read << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size();
            std::cerr << '\n';
        }
    }

    Options ac1032RawOsnap = ac1027RawOsnap;
    ac1032RawOsnap.version = DRW::AC1032;
    Options ac1032RawOsnapNext = ac1032RawOsnap;
    ac1032RawOsnapNext.handle = 0xD64u;
    Frame ac1032RawOsnapObject, ac1032RawOsnapNextObject;
    std::vector<std::uint8_t> ac1032RawOsnapFrame;
    std::vector<std::uint8_t> ac1032RawOsnapNextFrame;
    const bool ac1032RawOsnapBuilt =
        makeFrame(ac1032RawOsnap, ac1032RawOsnapObject)
        && wrapFrame(ac1032RawOsnap, ac1032RawOsnapObject,
                     ac1032RawOsnapFrame)
        && makeFrame(ac1032RawOsnapNext, ac1032RawOsnapNextObject)
        && wrapFrame(ac1032RawOsnapNext, ac1032RawOsnapNextObject,
                     ac1032RawOsnapNextFrame);
    t.expect(ac1032RawOsnapBuilt,
             "AC1032 osnap action-parameter raw-only shell control is generated in memory");
    if (ac1032RawOsnapBuilt) {
        const auto nextOffset = static_cast<std::uint32_t>(
            ac1032RawOsnapFrame.size());
        std::vector<std::uint8_t> bytes = ac1032RawOsnapFrame;
        bytes.insert(bytes.end(), ac1032RawOsnapNextFrame.begin(),
                     ac1032RawOsnapNextFrame.end());
        PersistentManagerDispatchReader reader(bytes, DRW::AC1032, 601u);
        reader.addClass(ac1032RawOsnap.classNumber,
            "ACDBASSOCOSNAPPOINTREFACTIONPARAM",
            "AcDbAssocOsnapPointRefActionParam");
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, ac1032RawOsnap.handle, nextOffset,
            ac1032RawOsnapNext.handle, sink);
        const auto rawFirst = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1032RawOsnap](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1032RawOsnap.handle;
            });
        const auto rawNext = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1032RawOsnapNext](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1032RawOsnapNext.handle;
            });
        const auto firstPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1032RawOsnap](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1032RawOsnap.handle;
            });
        const auto nextPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1032RawOsnapNext](
                const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1032RawOsnapNext.handle;
            });
        const bool rawOnlyAc1032Osnap = read
            && reader.objectFailures() == 0u
            && sink.typed.empty() && sink.raw.size() == 2u
            && rawFirst != sink.raw.end()
            && rawFirst->m_rawBytes == ac1032RawOsnapObject.payload
            && rawFirst->m_version == DRW::AC1032
            && rawFirst->m_objectType == ac1032RawOsnap.classNumber
            && rawFirst->m_recordName
                == "ACDBASSOCOSNAPPOINTREFACTIONPARAM"
            && rawFirst->m_className == "AcDbAssocOsnapPointRefActionParam"
            && !rawFirst->m_typedPayloadValidated
            && rawFirst->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawFirst->m_parentHandle == 0xCu
            && rawFirst->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawNext != sink.raw.end()
            && rawNext->m_rawBytes == ac1032RawOsnapNextObject.payload
            && firstPublication != sink.publications.end()
            && firstPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && nextPublication != sink.publications.end()
            && nextPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sink.publications.size() == 2u;
        t.expect(rawOnlyAc1032Osnap,
                 "AC1032 osnap action-parameter frames publish raw-only after shell validation and retain the following frame");
        if (!rawOnlyAc1032Osnap) {
            std::cerr << "AC1032 osnap action-parameter raw-only recovery: read="
                      << read << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size()
                      << '\n';
        }
    }

}

void verifyPersistentManagerAc1027TableContentRecovery(TestContext& t) {
    using namespace persistent_manager_test;
    Options ac1027TableContent;
    ac1027TableContent.version = DRW::AC1027;
    ac1027TableContent.classNumber = 700u;
    Options ac1027TableContentSentinel = ac1027TableContent;
    ac1027TableContentSentinel.handle = 0xD64u;
    Frame ac1027TableContentObject, ac1027TableContentSentinelObject;
    std::vector<std::uint8_t> ac1027TableContentFrame;
    std::vector<std::uint8_t> ac1027TableContentSentinelFrame;
    const bool ac1027TableContentBuilt =
        makeFrame(ac1027TableContent, ac1027TableContentObject)
        && wrapFrame(ac1027TableContent, ac1027TableContentObject,
                     ac1027TableContentFrame)
        && makeFrame(ac1027TableContentSentinel,
                     ac1027TableContentSentinelObject)
        && wrapFrame(ac1027TableContentSentinel,
                     ac1027TableContentSentinelObject,
                     ac1027TableContentSentinelFrame);
    t.expect(ac1027TableContentBuilt,
             "AC1027 TABLECONTENT raw-only recovery control is generated in memory");
    if (ac1027TableContentBuilt) {
        const auto nextOffset = static_cast<std::uint32_t>(
            ac1027TableContentFrame.size());
        std::vector<std::uint8_t> bytes = ac1027TableContentFrame;
        bytes.insert(bytes.end(), ac1027TableContentSentinelFrame.begin(),
                     ac1027TableContentSentinelFrame.end());
        PersistentManagerDispatchReader reader(
            bytes, DRW::AC1027, 601u);
        reader.addTableContentClass(ac1027TableContent.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, ac1027TableContent.handle, nextOffset,
            ac1027TableContentSentinel.handle, sink);
        const auto rawFirst = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1027TableContent](const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1027TableContent.handle;
            });
        const auto rawSecond = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&ac1027TableContentSentinel](
                const DRW_UnsupportedObject& object) {
                return object.m_handle == ac1027TableContentSentinel.handle;
            });
        const auto firstPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1027TableContent](const DRW_DwgFramePublication& publication) {
                return publication.m_handle == ac1027TableContent.handle;
            });
        const auto secondPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&ac1027TableContentSentinel](
                const DRW_DwgFramePublication& publication) {
                return publication.m_handle ==
                    ac1027TableContentSentinel.handle;
            });
        const bool rawOnlyAc1027 = read && reader.objectFailures() == 0u
            && sink.tableContent.empty() && sink.typed.empty()
            && sink.raw.size() == 2u
            && rawFirst != sink.raw.end()
            && rawFirst->m_rawBytes == ac1027TableContentObject.payload
            && rawFirst->m_version == DRW::AC1027
            && rawFirst->m_objectType == ac1027TableContent.classNumber
            && rawFirst->m_recordName == "TABLECONTENT"
            && rawFirst->m_className == "AcDbTableContent"
            && !rawFirst->m_typedPayloadValidated
            && rawFirst->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawFirst->m_parentHandle == 0xCu
            && rawFirst->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawSecond != sink.raw.end()
            && rawSecond->m_rawBytes == ac1027TableContentSentinelObject.payload
            && !rawSecond->m_typedPayloadValidated
            && firstPublication != sink.publications.end()
            && firstPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && secondPublication != sink.publications.end()
            && secondPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sink.publications.size() == 2u;
        t.expect(rawOnlyAc1027,
                 "AC1027 disputed TABLECONTENT frames publish raw-only after shell validation and retain the following frame");
        if (!rawOnlyAc1027) {
            std::cerr << "AC1027 TABLECONTENT raw-only recovery: read="
                      << read << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " tableContent=" << sink.tableContent.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size();
            std::cerr << '\n';
        }
    }

}

void verifyPersistentManagerAc1021Ac1024TableContentProfiles(TestContext& t) {
    using namespace persistent_manager_test;
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        Options tableContentSource;
        tableContentSource.version = version;
        tableContentSource.classNumber = 700u;
        Options typedSentinel;
        typedSentinel.version = version;
        typedSentinel.classNumber = 601u;
        typedSentinel.handle = 0xD64u;
        typedSentinel.hasSubentityCount = true;
        Frame tableContentObject, sentinelObject;
        std::vector<std::uint8_t> tableContentFrame, sentinelFrame;
        const bool built = makeFrame(tableContentSource, tableContentObject)
            && wrapFrame(tableContentSource, tableContentObject,
                         tableContentFrame)
            && makeFrame(typedSentinel, sentinelObject)
            && wrapFrame(typedSentinel, sentinelObject, sentinelFrame);
        t.expect(built,
                 "R2007/R2010 TABLECONTENT raw-shell recovery inputs are generated in memory");
        if (!built)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(
            tableContentFrame.size());
        std::vector<std::uint8_t> bytes = tableContentFrame;
        bytes.insert(bytes.end(), sentinelFrame.begin(), sentinelFrame.end());
        PersistentManagerDispatchReader reader(bytes, version, 601u);
        reader.addTableContentClass(tableContentSource.classNumber);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(
            bytes, tableContentSource.handle, nextOffset,
            typedSentinel.handle, sink);
        const auto rawSource = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&tableContentSource](const DRW_UnsupportedObject& object) {
                return object.m_handle == tableContentSource.handle;
            });
        const auto rawSentinel = std::find_if(
            sink.raw.begin(), sink.raw.end(),
            [&typedSentinel](const DRW_UnsupportedObject& object) {
                return object.m_handle == typedSentinel.handle;
            });
        const auto sourcePublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&tableContentSource](const DRW_DwgFramePublication& value) {
                return value.m_handle == tableContentSource.handle;
            });
        const auto sentinelPublication = std::find_if(
            sink.publications.begin(), sink.publications.end(),
            [&typedSentinel](const DRW_DwgFramePublication& value) {
                return value.m_handle == typedSentinel.handle;
            });
        const bool rawOnlyFallback = read && reader.objectFailures() == 0u
            && sink.tableContent.empty() && sink.typed.size() == 1u
            && sink.typed.front().handle == typedSentinel.handle
            && sink.raw.size() == 2u
            && rawSource != sink.raw.end()
            && rawSource->m_rawBytes == tableContentObject.payload
            && rawSource->m_version == version
            && rawSource->m_objectType == tableContentSource.classNumber
            && rawSource->m_recordName == "TABLECONTENT"
            && rawSource->m_className == "AcDbTableContent"
            && !rawSource->m_typedPayloadValidated
            && rawSource->m_commonLinkEvidence
                == DRW_DwgCommonLinkEvidence::Validated
            && rawSource->m_parentHandle == 0xCu
            && rawSource->m_reactorHandles
                == std::vector<std::uint32_t>{0xCu}
            && rawSentinel != sink.raw.end()
            && rawSentinel->m_rawBytes == sentinelObject.payload
            && sourcePublication != sink.publications.end()
            && sourcePublication->m_carrier
                == DRW_DwgFramePublication::Carrier::Raw
            && sentinelPublication != sink.publications.end()
            && sentinelPublication->m_carrier
                == DRW_DwgFramePublication::Carrier::TypedAndRaw
            && sink.publications.size() == 2u;
        t.expect(rawOnlyFallback,
                 "AC1021/AC1024 failed TABLECONTENT body stays raw-only after common-shell validation and following typed object recovers");
        if (!rawOnlyFallback) {
            std::cerr << "TABLECONTENT raw-only fallback version="
                      << static_cast<int>(version) << " read=" << read
                      << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " tableContent=" << sink.tableContent.size()
                      << " raw=" << sink.raw.size()
                      << " publications=" << sink.publications.size()
                      << '\n';
        }
    }

    testAc1021TableContentColumnCountSecurity(t);
    testAc1021TableContentColumnCustomItemCountSecurity(t);
    testAc1021TableContentRowCountSecurity(t);
    testAc1021TableContentRowCustomItemCountSecurity(t);
    testAc1021TableContentMergedRangeCountSecurity(t);
    testAc1021TableContentFieldReferenceCountSecurity(t);
    testAc1021TableContentCellCountSecurity(t);
    testAc1021TableContentCellContentCountSecurity(t);
    testAc1021TableContentCellAttributeCountSecurity(t);
    testAc1021TableContentCellCustomItemCountSecurity(t);

}

void verifyPersistentManagerTableContentValueFailureProfiles(
        TestContext& t, const persistent_manager_test::Options& ac1032ManagerSentinel,
        const persistent_manager_test::Frame& managerSentinelObject) {
    using namespace persistent_manager_test;
    GeneratedTableContentObject detachedValueObject;
    const bool detachedValueBuilt = makeGeneratedR24TableContentObject(
        0xE700u, false, detachedValueObject);
    t.expect(detachedValueBuilt,
             "AC1032 detached-TV TABLECONTENT carrier is generated in memory");
    if (detachedValueBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1032, false);
        TestableTableContentObject parsed;
        std::vector<std::uint8_t> truncated = detachedValueObject.payload;
        if (!truncated.empty())
            truncated.pop_back();
        dwgBuffer invalid(truncated.data(), truncated.size(), &codec);
        const bool refusedTruncation = !parsed.parseDwg(
            DRW::AC1032, &invalid, detachedValueObject.handleBits)
            && !parsed.m_parseComplete
            && !parsed.m_semanticContentComplete
            && parsed.m_content.m_rows.empty();
        dwgBuffer retry(detachedValueObject.payload.data(),
                        detachedValueObject.payload.size(), &codec);
        const bool retried = parsed.parseDwg(
            DRW::AC1032, &retry, detachedValueObject.handleBits)
            && parsed.m_parseComplete
            && parsed.m_semanticContentComplete
            && parsed.m_content.m_rows.size() == 1u
            && parsed.m_content.m_rows[0].m_cells.size() == 1u
            && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
            && parsed.m_content.m_rows[0].m_cells[0].m_contents[0]
                   .m_value.m_value.type() == DRW_Variant::STRING
            && std::string(parsed.m_content.m_rows[0].m_cells[0]
                               .m_contents[0].m_value.m_value.c_str())
                   == "Detached";
        t.expect(refusedTruncation && retried,
                 "detached-TV TABLECONTENT rolls back truncated state and retries on the same parser with complete value semantics");
        if (!refusedTruncation || !retried) {
            std::cerr << "AC1032 detached-TV TABLECONTENT retry: truncation="
                      << refusedTruncation << " retry=" << retried
                      << " parseComplete=" << parsed.m_parseComplete
                      << " semanticComplete="
                      << parsed.m_semanticContentComplete
                      << " rows=" << parsed.m_content.m_rows.size()
                      << '\n';
        }

        GeneratedTableContentObject wrongTableStyleRoleObject;
        GeneratedTableContentObject validTableStyleRoleObject;
        const bool wrongRoleBuilt = makeGeneratedR24TableContentObject(
            0xE702u, false, wrongTableStyleRoleObject, true)
            && makeGeneratedR24TableContentObject(
                0xE702u, false, validTableStyleRoleObject, false, false,
                GeneratedTableContentRoleFailure::None, 1, false, 0xE705u)
            && generatedTableHandleMatches(wrongTableStyleRoleObject, 1u,
                                           DRW::DwgSoftPointer, 0xE705u)
            && generatedTableHandleMatches(validTableStyleRoleObject, 1u,
                                           DRW::DwgHardPointer, 0xE705u);
        TestableTableContentObject roleRetry;
        dwgBuffer wrongRoleInput(wrongTableStyleRoleObject.payload.data(),
                                 wrongTableStyleRoleObject.payload.size(),
                                 &codec);
        const bool wrongRoleAccepted = wrongRoleBuilt
            && roleRetry.parseDwg(DRW::AC1032, &wrongRoleInput,
                                  wrongTableStyleRoleObject.handleBits);
        const bool wrongRoleRefused = wrongRoleBuilt && !wrongRoleAccepted
            && !roleRetry.m_parseComplete
            && !roleRetry.m_semanticContentComplete
            && roleRetry.m_content.m_rows.empty();
        dwgBuffer correctRoleRetry(validTableStyleRoleObject.payload.data(),
                                   validTableStyleRoleObject.payload.size(), &codec);
        const bool correctedRoleRetry = wrongRoleRefused
            && roleRetry.parseDwg(DRW::AC1032, &correctRoleRetry,
                                  validTableStyleRoleObject.handleBits)
            && roleRetry.m_parseComplete
            && roleRetry.m_semanticContentComplete
            && roleRetry.m_content.m_tableStyleHandle == 0xE705u
            && roleRetry.m_content.m_rows.size() == 1u;
        t.expect(wrongRoleRefused && correctedRoleRetry,
                 "TABLECONTENT rejects a wrong final table-style role, rolls back, and retries on the same parser");
        if (!wrongRoleRefused || !correctedRoleRetry)
            std::cerr << "TABLECONTENT table-style role: built=" << wrongRoleBuilt
                      << " accepted=" << wrongRoleAccepted << " reset=" << wrongRoleRefused
                      << " retry=" << correctedRoleRetry << " complete=" << roleRetry.m_parseComplete
                      << " semantic=" << roleRetry.m_semanticContentComplete << '\n';

        const auto checkStyleHandleRole = [&codec, &t](
            GeneratedTableContentRoleFailure failure,
            const char* label) {
            GeneratedTableContentObject wrongObject;
            GeneratedTableContentObject validObject;
            const bool controlsBuilt = makeGeneratedR24TableContentObject(
                    0xE703u, false, wrongObject, false, true, failure,
                    1, false, 0u, true)
                && makeGeneratedR24TableContentObject(
                    0xE704u, false, validObject, false, true,
                    GeneratedTableContentRoleFailure::None, 1, false, 0u, true)
                && generatedTableHandleMatches(wrongObject,
                    failure == GeneratedTableContentRoleFailure::ContentTextStyle ? 1u : 2u,
                    DRW::DwgSoftPointer, 0xE705u)
                && generatedTableHandleMatches(validObject, 1u, DRW::DwgHardPointer, 0xE705u)
                && generatedTableHandleMatches(validObject, 2u, DRW::DwgHardPointer, 0xE705u);
            TestableTableContentObject parser;
            bool rejectedAndReset = false;
            bool validRetry = false;
            bool wrongAccepted = false;
            bool validParsed = false;
            if (controlsBuilt) {
                dwgBuffer wrongInput(wrongObject.payload.data(),
                                     wrongObject.payload.size(), &codec);
                wrongAccepted = parser.parseDwg(
                    DRW::AC1032, &wrongInput, wrongObject.handleBits);
                rejectedAndReset = !wrongAccepted
                    && !parser.m_parseComplete
                    && !parser.m_semanticContentComplete
                    && parser.m_content.m_rows.empty();
                dwgBuffer validInput(validObject.payload.data(),
                                     validObject.payload.size(), &codec);
                validParsed = rejectedAndReset && parser.parseDwg(
                    DRW::AC1032, &validInput, validObject.handleBits);
                validRetry = validParsed
                    && parser.m_parseComplete
                    && !parser.m_semanticContentComplete
                    && parser.m_content.m_rows.size() == 1u
                    && parser.m_content.m_rows[0].m_cells.size() == 1u;
            }
            const std::string message = std::string("TABLECONTENT ")
                + label + " wrong-role reference rolls back and retries on the same parser";
            t.expect(controlsBuilt && rejectedAndReset && validRetry, message);
            if (!controlsBuilt || !rejectedAndReset || !validRetry)
                std::cerr << "TABLECONTENT " << label << ": built=" << controlsBuilt
                          << " accepted=" << wrongAccepted << " reset=" << rejectedAndReset
                          << " validParsed=" << validParsed << " retry=" << validRetry
                          << " complete=" << parser.m_parseComplete
                          << " semantic=" << parser.m_semanticContentComplete
                          << " rows=" << parser.m_content.m_rows.size() << '\n';
            return controlsBuilt && rejectedAndReset && validRetry;
        };
        checkStyleHandleRole(
            GeneratedTableContentRoleFailure::ContentTextStyle,
            "cell-style text-style");
        checkStyleHandleRole(
            GeneratedTableContentRoleFailure::BorderLineType,
            "cell-style border-linetype");

        const auto checkCellContentHandleRole = [&codec, &t](
            std::int32_t contentType, const char* label) {
            GeneratedTableContentObject wrongObject;
            GeneratedTableContentObject validObject;
            const bool controlsBuilt = makeGeneratedR24TableContentObject(
                    0xE706u, false, wrongObject, false, false,
                    GeneratedTableContentRoleFailure::CellContentReference,
                    contentType)
                && makeGeneratedR24TableContentObject(
                    0xE707u, false, validObject, false, false,
                    GeneratedTableContentRoleFailure::None, contentType);
            TestableTableContentObject parser;
            bool rejectedAndReset = false;
            bool validRetry = false;
            if (controlsBuilt) {
                dwgBuffer wrongInput(wrongObject.payload.data(),
                                     wrongObject.payload.size(), &codec);
                rejectedAndReset = !parser.parseDwg(
                        DRW::AC1032, &wrongInput, wrongObject.handleBits)
                    && !parser.m_parseComplete
                    && !parser.m_semanticContentComplete
                    && parser.m_content.m_rows.empty();
                dwgBuffer validInput(validObject.payload.data(),
                                     validObject.payload.size(), &codec);
                validRetry = rejectedAndReset
                    && parser.parseDwg(DRW::AC1032, &validInput,
                                       validObject.handleBits)
                    && parser.m_parseComplete
                    && parser.m_content.m_rows.size() == 1u
                    && parser.m_content.m_rows[0].m_cells.size() == 1u
                    && parser.m_content.m_rows[0].m_cells[0]
                           .m_contents.size() == 1u
                    && parser.m_content.m_rows[0].m_cells[0]
                           .m_contents[0].m_type == contentType
                    && parser.m_content.m_rows[0].m_cells[0]
                           .m_contents[0].m_handle == 0xE705u;
            }
            const std::string message = std::string("TABLECONTENT ")
                + label
                + " hard-pointer role rolls back and retries on the same parser";
            t.expect(controlsBuilt && rejectedAndReset && validRetry,
                     message);
            return controlsBuilt && rejectedAndReset && validRetry;
        };
        checkCellContentHandleRole(2, "FIELD content reference");
        checkCellContentHandleRole(4, "block content reference");

        GeneratedTableContentObject wrongFieldOwnerObject;
        GeneratedTableContentObject validFieldOwnerObject;
        const bool fieldOwnerControlsBuilt =
            makeGeneratedR24TableContentObject(
                0xE708u, false, wrongFieldOwnerObject, false, false,
                GeneratedTableContentRoleFailure::TableFieldReference,
                1, true)
            && makeGeneratedR24TableContentObject(
                0xE709u, false, validFieldOwnerObject, false, false,
                GeneratedTableContentRoleFailure::None, 1, true);
        TestableTableContentObject fieldOwnerRetry;
        bool fieldOwnerRejectedAndReset = false;
        bool fieldOwnerValidRetry = false;
        if (fieldOwnerControlsBuilt) {
            dwgBuffer wrongFieldOwnerInput(
                wrongFieldOwnerObject.payload.data(),
                wrongFieldOwnerObject.payload.size(), &codec);
            fieldOwnerRejectedAndReset = !fieldOwnerRetry.parseDwg(
                    DRW::AC1032, &wrongFieldOwnerInput,
                    wrongFieldOwnerObject.handleBits)
                && !fieldOwnerRetry.m_parseComplete
                && !fieldOwnerRetry.m_semanticContentComplete
                && fieldOwnerRetry.m_content.m_rows.empty()
                && fieldOwnerRetry.m_content.m_fieldHandles.empty();
            dwgBuffer validFieldOwnerInput(
                validFieldOwnerObject.payload.data(),
                validFieldOwnerObject.payload.size(), &codec);
            fieldOwnerValidRetry = fieldOwnerRejectedAndReset
                && fieldOwnerRetry.parseDwg(
                    DRW::AC1032, &validFieldOwnerInput,
                    validFieldOwnerObject.handleBits)
                && fieldOwnerRetry.m_parseComplete
                && fieldOwnerRetry.m_content.m_fieldHandles
                    == std::vector<std::uint32_t>{0xE708u};
        }
        t.expect(fieldOwnerControlsBuilt && fieldOwnerRejectedAndReset
                     && fieldOwnerValidRetry,
                 "TABLECONTENT table-level FIELD hard-owner role rolls back and retries on the same parser");

        std::vector<std::uint8_t> detachedFrame, sentinelFrame;
        const bool wrapped = wrapGeneratedR24Object(
                detachedValueObject, detachedFrame)
            && wrapFrame(ac1032ManagerSentinel, managerSentinelObject,
                         sentinelFrame);
        t.expect(wrapped,
                 "detached-TV TABLECONTENT and following sentinel frames wrap in memory");
        if (wrapped) {
            const auto sentinelOffset = static_cast<std::uint32_t>(
                detachedFrame.size());
            std::vector<std::uint8_t> bytes = detachedFrame;
            bytes.insert(bytes.end(), sentinelFrame.begin(),
                         sentinelFrame.end());
            PersistentManagerDispatchReader reader(
                bytes, DRW::AC1032, ac1032ManagerSentinel.classNumber);
            reader.addTableContentClass(700u);
            PersistentManagerDispatchSink sink;
            const bool read = reader.readObjects(
                bytes, 0xE700u, sentinelOffset,
                ac1032ManagerSentinel.handle, sink);
            const bool published = read && reader.objectFailures() == 0u
                && sink.tableContent.size() == 1u
                && sink.tableContent.front().m_parseComplete
                && sink.tableContent.front().m_semanticContentComplete
                && sink.tableContent.front().m_content.m_rows.size() == 1u
                && sink.tableContent.front().m_content.m_rows[0]
                       .m_cells.size() == 1u
                && sink.tableContent.front().m_content.m_rows[0]
                       .m_cells[0].m_contents.size() == 1u
                && std::string(sink.tableContent.front().m_content.m_rows[0]
                                   .m_cells[0].m_contents[0].m_value
                                   .m_value.c_str()) == "Detached"
                && sink.typed.size() == 1u
                && sink.typed.front().handle
                    == ac1032ManagerSentinel.handle;
            t.expect(published,
                     "detached-TV TABLECONTENT publishes complete typed semantics and recovers the following object");
        }
    }

    GeneratedTableContentObject bodyStringObject;
    const bool bodyStringBuilt = makeGeneratedR24TableContentObject(
        0xE701u, true, bodyStringObject);
    t.expect(bodyStringBuilt,
             "AC1032 body-byte-count TABLECONTENT carrier is generated in memory");
    if (bodyStringBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1032, false);
        TestableTableContentObject parsed;
        dwgBuffer input(bodyStringObject.payload.data(),
                        bodyStringObject.payload.size(), &codec);
        const bool acceptedObservedLayout = parsed.parseDwg(
                DRW::AC1032, &input, bodyStringObject.handleBits)
            && parsed.m_parseComplete
            && !parsed.m_semanticContentComplete
            && parsed.m_content.m_rows.size() == 1u
            && parsed.m_content.m_rows[0].m_cells.size() == 1u
            && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
            && std::string(parsed.m_content.m_rows[0].m_cells[0]
                               .m_contents[0].m_value.m_value.c_str()) == "Body";
        t.expect(acceptedObservedLayout,
                 "AC1032 body-byte-count CADVALUE is boundedly decoded without semantic output qualification");
        if (!acceptedObservedLayout) {
            std::cerr << "AC1032 observed body-string decode: parseComplete="
                      << parsed.m_parseComplete << " semanticComplete="
                      << parsed.m_semanticContentComplete << " rows="
                      << parsed.m_content.m_rows.size() << '\n';
        }

        std::vector<std::uint8_t> truncatedBody = bodyStringObject.payload;
        if (!truncatedBody.empty())
            truncatedBody.pop_back();
        TestableTableContentObject bodyRetry;
        dwgBuffer invalidBody(truncatedBody.data(), truncatedBody.size(),
                              &codec);
        const bool rolledBack = !bodyRetry.parseDwg(
            DRW::AC1032, &invalidBody, bodyStringObject.handleBits)
            && !bodyRetry.m_parseComplete
            && !bodyRetry.m_semanticContentComplete
            && bodyRetry.m_content.m_rows.empty();
        dwgBuffer detachedRetry(detachedValueObject.payload.data(),
                               detachedValueObject.payload.size(), &codec);
        const bool retryAfterBodyTruncation = detachedValueBuilt
            && bodyRetry.parseDwg(DRW::AC1032, &detachedRetry,
                                  detachedValueObject.handleBits)
            && bodyRetry.m_parseComplete
            && bodyRetry.m_semanticContentComplete
            && bodyRetry.m_content.m_rows.size() == 1u
            && bodyRetry.m_content.m_rows[0].m_cells.size() == 1u
            && bodyRetry.m_content.m_rows[0].m_cells[0].m_contents.size()
                == 1u
            && std::string(bodyRetry.m_content.m_rows[0].m_cells[0]
                               .m_contents[0].m_value.m_value.c_str())
                   == "Detached";
        t.expect(rolledBack && retryAfterBodyTruncation,
                 "truncated body-byte-count carrier rolls back and the same parser retries with the detached-TV control");

        std::vector<std::uint8_t> bodyStringFrame, sentinelFrame;
        const bool wrapped = wrapGeneratedR24Object(
                bodyStringObject, bodyStringFrame)
            && wrapFrame(ac1032ManagerSentinel, managerSentinelObject,
                         sentinelFrame);
        t.expect(wrapped,
                 "body-byte-count TABLECONTENT and following sentinel frames wrap in memory");
        if (wrapped) {
            const auto sentinelOffset = static_cast<std::uint32_t>(
                bodyStringFrame.size());
            std::vector<std::uint8_t> bytes = bodyStringFrame;
            bytes.insert(bytes.end(), sentinelFrame.begin(),
                         sentinelFrame.end());
            PersistentManagerDispatchReader reader(
                bytes, DRW::AC1032, ac1032ManagerSentinel.classNumber);
            reader.addTableContentClass(700u);
            PersistentManagerDispatchSink sink;
            DRW_TableContentObject destinationSentinel;
            destinationSentinel.handle = 0xACEu;
            sink.tableContent.push_back(destinationSentinel);
            const bool read = reader.readObjects(
                bytes, 0xE701u, sentinelOffset,
                ac1032ManagerSentinel.handle, sink);
            const auto rawCandidate = std::find_if(
                sink.raw.begin(), sink.raw.end(), [](const DRW_UnsupportedObject& object) {
                    return object.m_handle == 0xE701u;
                });
            const bool recovered = read && reader.objectFailures() == 0u
                && sink.tableContent.size() == 1u
                && sink.tableContent.front().handle == 0xACEu
                && sink.typed.size() == 1u
                && sink.typed.front().handle == ac1032ManagerSentinel.handle
                && rawCandidate != sink.raw.end()
                && !rawCandidate->m_typedPayloadValidated;
            t.expect(recovered,
                     "body-byte-count candidate stays raw-only and following typed object still publishes");
            if (!recovered) {
                std::cerr << "TABLECONTENT raw-only recovery: read=" << read
                          << " failures=" << reader.objectFailures()
                          << " tableContent=" << sink.tableContent.size()
                          << " typed=" << sink.typed.size()
                          << " raw=" << sink.raw.size()
                          << " publications=" << sink.publications.size()
                          << " candidate=" << (rawCandidate != sink.raw.end());
                if (rawCandidate != sink.raw.end())
                    std::cerr << " candidateValidated="
                              << rawCandidate->m_typedPayloadValidated;
                std::cerr << '\n';
            }
        }
    }
}

void testPersistentManagerPrefixDispatchTableContentProfiles(TestContext& t) {
    using namespace persistent_manager_test;
    Options ac1032ManagerSentinel;
    ac1032ManagerSentinel.version = DRW::AC1032;
    ac1032ManagerSentinel.classNumber = 601u;
    ac1032ManagerSentinel.handle = 0xD64u;
    ac1032ManagerSentinel.hasSubentityCount = true;
    Frame managerSentinelObject;
    verifyPersistentManagerAc1032TableContentRecovery(
        t, ac1032ManagerSentinel, managerSentinelObject);
    verifyPersistentManagerOsnapRawOnlyProfiles(t);
    verifyPersistentManagerAc1027TableContentRecovery(t);
    verifyPersistentManagerAc1021Ac1024TableContentProfiles(t);
    verifyPersistentManagerTableContentValueFailureProfiles(
        t, ac1032ManagerSentinel, managerSentinelObject);
}

void testPersistentManagerPrefixDispatch(TestContext& t) {
    testPersistentManagerPrefixDispatchCoreProfiles(t);
    testPersistentManagerPrefixDispatchR24AndRawProfiles(t);
    testPersistentManagerPrefixDispatchTableContentProfiles(t);
}

struct GeneratedAc1018OpaqueTableObject {
    std::vector<std::uint8_t> payload;
    std::vector<std::uint8_t> frame;
};

bool makeGeneratedAc1018OpaqueTableObject(
    std::uint16_t classNumber, std::uint32_t handle,
    GeneratedAc1018OpaqueTableObject& output,
    bool truncateObjectData = false) {
    constexpr DRW::Version version = DRW::AC1018;
    dwgBufferW object;
    const auto makeHandle = [](std::uint8_t code, std::uint32_t ref) {
        dwgHandle value;
        value.code = code;
        value.size = ref <= 0xFFu ? 1u : 2u;
        value.ref = ref;
        value.ref64 = ref;
        return value;
    };
    object.putObjType(version, classNumber);
    const std::size_t objectSizeBit = object.bitCount();
    object.putRawLong32(0u); // RL end of pre-handle object data.
    object.putHandle(makeHandle(DRW::DwgNullReference, handle));
    object.putBitShort(0u); // no EED.
    object.putBitLong(1u); // one persistent reactor.
    object.putBit(1u); // no extension dictionary.
    const auto objectDataEndBit = static_cast<std::uint32_t>(
        object.bitCount() - (truncateObjectData ? 1u : 0u));
    object.patchRawLong32AtBit(objectSizeBit, objectDataEndBit);
    object.putHandle(makeHandle(DRW::DwgSoftPointer, 0xCu)); // parent.
    object.putHandle(makeHandle(DRW::DwgSoftPointer, 0xCu)); // reactor.
    object.alignToByte();
    if (!object.isGood())
        return false;
    output.payload = object.data();

    dwgBufferW frame;
    frame.putModularShort(static_cast<std::int32_t>(output.payload.size()));
    frame.putBytes(output.payload.data(), output.payload.size());
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    if (!frame.isGood())
        return false;
    output.frame = frame.data();
    return true;
}

void testAc1018PersubentManagerBodyRemainsUnvalidated(TestContext& t) {
    constexpr std::uint16_t classNumber = 601u;
    constexpr std::uint32_t sourceHandle = 0xA106u;
    constexpr std::uint32_t nextHandle = 0xA107u;
    GeneratedAc1018OpaqueTableObject source, next;
    const bool framesBuilt = makeGeneratedAc1018OpaqueTableObject(
            classNumber, sourceHandle, source)
        && makeGeneratedAc1018OpaqueTableObject(
            classNumber, nextHandle, next);
    t.expect(framesBuilt,
             "AC1018 PERSUBENTMGR missing-body controls are generated in memory");
    if (!framesBuilt)
        return;

    const auto nextOffset = static_cast<std::uint32_t>(source.frame.size());
    std::vector<std::uint8_t> bytes = source.frame;
    bytes.insert(bytes.end(), next.frame.begin(), next.frame.end());
    PersistentManagerDispatchReader reader(bytes, DRW::AC1018, classNumber);
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(bytes, sourceHandle, nextOffset,
                                         nextHandle, sink);
    const auto typedSource = std::find_if(
        sink.typed.begin(), sink.typed.end(),
        [sourceHandle](const DRW_AssociativeObject& object) {
            return object.handle == sourceHandle;
        });
    const auto rawSource = std::find_if(
        sink.raw.begin(), sink.raw.end(),
        [sourceHandle](const DRW_UnsupportedObject& object) {
            return object.m_handle == sourceHandle;
        });
    const auto sourcePublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [sourceHandle](const DRW_DwgFramePublication& publication) {
            return publication.m_handle == sourceHandle;
        });
    const auto nextPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [nextHandle](const DRW_DwgFramePublication& publication) {
            return publication.m_handle == nextHandle;
        });
    const bool missingBodyIsNotValidated = read
        && reader.objectFailures() == 0u
        && sink.typed.size() == 2u && sink.raw.size() == 2u
        && typedSource != sink.typed.end()
        && typedSource->m_prefixStatuses.size() == 1u
        && typedSource->m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Missing
        && rawSource != sink.raw.end()
        && rawSource->m_rawBytes == source.payload
        && rawSource->m_version == DRW::AC1018
        && !rawSource->m_typedPayloadValidated
        && sourcePublication != sink.publications.end()
        && sourcePublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw
        && nextPublication != sink.publications.end()
        && nextPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw;
    t.expect(missingBodyIsNotValidated,
             "AC1018 PERSUBENTMGR keeps its missing body status and does not mark its raw carrier typed-validated");
    if (!missingBodyIsNotValidated) {
        std::cerr << "AC1018 PERSUBENTMGR missing-body read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.typed.size()
                  << " raw=" << sink.raw.size();
        if (typedSource != sink.typed.end())
            std::cerr << " statusCount=" << typedSource->m_prefixStatuses.size()
                      << " status="
                      << (typedSource->m_prefixStatuses.empty() ? -1
                          : static_cast<int>(typedSource->m_prefixStatuses.front().m_status));
        if (rawSource != sink.raw.end())
            std::cerr << " rawValidated=" << rawSource->m_typedPayloadValidated;
        if (sourcePublication != sink.publications.end())
            std::cerr << " sourceCarrier="
                      << static_cast<int>(sourcePublication->m_carrier);
        if (nextPublication != sink.publications.end())
            std::cerr << " nextCarrier="
                      << static_cast<int>(nextPublication->m_carrier);
        std::cerr << '\n';
    }
}

void testAc1015PersubentManagerBoundedPartialPrefix(TestContext& t) {
    using namespace persistent_manager_test;
    class ParserProbe final : public DRW_AssociativeObject {
    public:
        using DRW_AssociativeObject::DRW_AssociativeObject;
        using DRW_AssociativeObject::parseDwg;
    };
    Options source;
    source.version = DRW::AC1015;
    source.classNumber = 601u;
    source.handle = 0xD63u;
    source.classVersion = 2;
    source.unknown0 = 0;
    source.unknown2 = 2;
    source.associationStepCount = 4;
    source.associationSubentities = 0;
    source.stepCount = 2;
    source.steps = {3, 4};
    Options following = source;
    following.handle = 0xD64u;
    following.hasSubentityCount = true;
    following.subentityCount = 0;

    Frame sourceObject, followingObject;
    std::vector<std::uint8_t> sourceFrame, followingFrame;
    const bool built = makeAc1015Frame(source, sourceObject)
        && wrapFrame(source, sourceObject, sourceFrame)
        && makeAc1015Frame(following, followingObject)
        && wrapFrame(following, followingObject, followingFrame);
    t.expect(built,
             "AC1015 PERSUBENTMGR partial-prefix and following frames are generated in memory");
    if (!built)
        return;

    Options truncated = source;
    truncated.steps = {3};
    Frame truncatedObject;
    const bool truncatedBuilt = makeAc1015Frame(truncated, truncatedObject);
    t.expect(truncatedBuilt,
             "AC1015 PERSUBENTMGR truncated candidate prefix is generated in memory");
    if (!truncatedBuilt)
        return;
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1015, false);
    ParserProbe retryParser("ACDBPERSSUBENTMANAGER");
    dwgBuffer truncatedInput(truncatedObject.payload.data(),
                             truncatedObject.payload.size(), &codec);
    const bool truncatedRetainedAsMissing =
        retryParser.parseDwg(DRW::AC1015, &truncatedInput, 0u)
        && truncatedInput.isGood()
        && retryParser.m_prefixStatuses.size() == 1u
        && retryParser.m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Missing
        && retryParser.m_persistentSteps.empty()
        && retryParser.m_persistentAssocStepCount == 0u;
    dwgBuffer correctedInput(sourceObject.payload.data(),
                             sourceObject.payload.size(), &codec);
    const bool correctedRetry =
        retryParser.parseDwg(DRW::AC1015, &correctedInput, 0u)
        && correctedInput.isGood()
        && retryParser.m_prefixStatuses.size() == 1u
        && retryParser.m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Partial
        && retryParser.m_persistentSteps
            == std::vector<std::uint32_t>{3u, 4u};
    t.expect(truncatedRetainedAsMissing && correctedRetry,
             "AC1015 candidate parsing rolls back a short vector and the same parser retries with the exact bounded profile");

    const auto followingOffset = static_cast<std::uint32_t>(sourceFrame.size());
    std::vector<std::uint8_t> bytes = sourceFrame;
    bytes.insert(bytes.end(), followingFrame.begin(), followingFrame.end());
    PersistentManagerDispatchReader reader(bytes, DRW::AC1015,
                                           source.classNumber);
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(
        bytes, source.handle, followingOffset, following.handle, sink);
    const auto typedSource = std::find_if(
        sink.typed.begin(), sink.typed.end(), [&source](
            const DRW_AssociativeObject& object) {
            return object.handle == source.handle;
        });
    const auto rawSource = std::find_if(
        sink.raw.begin(), sink.raw.end(), [&source](
            const DRW_UnsupportedObject& object) {
            return object.m_handle == source.handle;
        });
    const auto followingPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(), [&following](
            const DRW_DwgFramePublication& publication) {
            return publication.m_handle == following.handle;
        });
    const bool exactPartialPrefix = typedSource != sink.typed.end()
        && typedSource->m_classVersion == 2u
        && typedSource->m_persistentUnknown0 == 0u
        && typedSource->m_persistentUnknown2 == 2u
        && typedSource->m_persistentAssocStepCount == 4u
        && typedSource->m_persistentAssocSubentityCount == 0u
        && typedSource->m_persistentSteps
            == std::vector<std::uint32_t>{3u, 4u}
        && typedSource->m_persistentSubentityIds.empty()
        && typedSource->m_prefixStatuses.size() == 1u
        && typedSource->m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Partial
        && typedSource->m_prefixStatuses.front().m_decodedCountValue == -1
        && typedSource->m_prefixStatuses.front().m_sourceAssumption.find(
               "AC1015") != UTF8STRING::npos;
    const bool rawRetained = rawSource != sink.raw.end()
        && rawSource->m_rawBytes == sourceObject.payload
        && !rawSource->m_typedPayloadValidated;
    const bool recovered = read && reader.objectFailures() == 0u
        && sink.typed.size() == 2u && sink.raw.size() == 2u
        && sink.publications.size() == 2u
        && exactPartialPrefix && rawRetained
        && followingPublication != sink.publications.end()
        && followingPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw;
    t.expect(recovered,
             "AC1015 exact bounded prefix stays partial/raw-carried and following frame recovers");
    if (!recovered) {
        std::cerr << "AC1015 PERSUBENTMGR read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.typed.size()
                  << " raw=" << sink.raw.size()
                  << " publications=" << sink.publications.size() << '\n';
    }
}
}
