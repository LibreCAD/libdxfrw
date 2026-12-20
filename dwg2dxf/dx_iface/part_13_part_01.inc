namespace {
// A reference may be null. Object identities must be non-null, and some
// dynamic block profiles require a published binding even for unchanged IDs.
struct OutputHandleMapper {
    enum class Role { Reference, Object, BoundObject };
    dxfRW& writer;
    Role role = Role::Reference;

    bool operator()(std::uint32_t source, std::uint32_t& emitted) const {
        emitted = 0u;
        if (source == 0u)
            return role == Role::Reference;
        const DRW_WritingContext* context = writer.getWritingContext();
        if (source == DRW::NoHandle || context == nullptr
            || context->ambiguousSourceHandles.count(source) != 0u)
            return false;
        emitted = writer.remapHandle(source);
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
        return (role != Role::BoundObject || bound)
            && emitted != 0u && emitted != DRW::NoHandle;
    }
};
} // namespace

bool dx_iface::prepareDwgMLineStyles(DRW::Version version) noexcept {
    m_dwgMLineStyleOutputSources.clear();
    m_dwgMLineStyleOutputOwner = nullptr;
    m_dwgMLineStyleOutputGeneration = 0u;
    m_dwgMLineStylesInspected = false;
    const auto skipProfile = [this](const char* reason) {
        if (m_debugDwgOutputQualification)
            std::cerr << "MLINESTYLE DWG output profile skipped: "
                      << reason << '\n';
        return true;
    };
    if (cData == nullptr)
        return false;
    // R13 has no dictionary cloning field. Require a source-presence-aware
    // target projection and independent duplicate-merge semantics before
    // qualifying its opaque MLINESTYLE callback for complete output.
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1012)
        return skipProfile("R13 dictionary cloning semantics remain unqualified");
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1014
            && cData->sourceVersion != DRW::AC1015
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024
            && cData->sourceVersion != DRW::AC1027
            && cData->sourceVersion != DRW::AC1032)
        || (cData->sourceVersion == DRW::AC1014 && version != DRW::AC1014)
        || (version != DRW::AC1024
            && !(cData->sourceVersion == DRW::AC1014
                && version == DRW::AC1014)
            && !(cData->sourceVersion == DRW::AC1015
                && version == DRW::AC1015)
            && !(cData->sourceVersion == DRW::AC1021
                && version == DRW::AC1021)
            && !(cData->sourceVersion == DRW::AC1027
                && version == DRW::AC1027)
            && !(cData->sourceVersion == DRW::AC1032
                && version == DRW::AC1032))
        || m_extensionMLineStyleHandles.empty())
        return skipProfile("version or no selected source style");

    // Admit only the source-backed STANDARD profiles in the tracked
    // witnesses. AC1032 additionally binds every element handle to a unique
    // ByLayer LTYPE source record; other MLINESTYLE bodies continue through
    // the existing writer without qualifying their opaque callbacks.
    if (m_extensionMLineStyleHandles.size() != 1u
        || cData->mLineStyles.size() != 1u
        || !cData->hasNamedObjectDictionary
        || !cData->hasSingleSuccessfulNamedResourceImport())
        return skipProfile("selected style census or import receipt");
    const DRW_MLineStyle& style = cData->mLineStyles.front();
    const bool expectedStyleName =
        (cData->sourceVersion == DRW::AC1014
         || cData->sourceVersion == DRW::AC1015
         || cData->sourceVersion == DRW::AC1027)
            ? (style.name == "Standard" || (cData->sourceVersion == DRW::AC1014 && style.name == "STANDARD"))
            : style.name == "STANDARD";
    if (!expectedStyleName || style.elements.size() != 2u
        || style.flags != 0 || !style.description.empty()
        || style.handle != m_extensionMLineStyleHandles.front()
        || style.handle == 0u || style.handle == DRW::NoHandle
        || style.parentHandle > UINT32_MAX
        || style.xDictHandle != 0u || !style.reactorHandles.size()
        || style.hasDataStorageBinaryData() || style.hasDwgCommonLinkTail()
        || !style.appData.empty() || !style.extData.empty()
        || !style.pendingAppIdResolutions.empty()
        || !style.pendingLayerRefResolutions.empty()
        || style.fillColor != 256 || style.fillColor24 != -1
        || style.fillColorMethod != 192u || style.fillColorFlags != 0u
        || !style.fillColorName.empty() || !style.fillColorBookName.empty()
        || style.fillColorDwgIndex != 0u
        || !std::isfinite(style.startAngle)
        || !std::isfinite(style.endAngle))
        return skipProfile("STANDARD style typed fields");
    // AC1027 output qualification is bounded to the peer-differenced Cover
    // MLINESTYLE profile: handle 0x18, owner 0x17, two BYLAYER elements.
    if (cData->sourceVersion == DRW::AC1027
        && (style.handle != 0x18u || style.parentHandle != 0x17u
            || style.name != "Standard" || style.flags != 0
            || !style.description.empty()
            || style.startAngle != 90.0 || style.endAngle != 90.0
            || style.elements[0].offset != 0.5
            || style.elements[1].offset != -0.5))
        return skipProfile("AC1027 peer-differenced body");
    std::vector<std::pair<std::uint32_t, std::string>> linetypeDependencies;
    for (const DRW_MLineElement& element : style.elements) {
        if (!std::isfinite(element.offset) || element.color != 256
            || element.color24 != -1 || element.colorMethod != 192u
            || element.colorFlags != 0u || !element.colorName.empty()
            || !element.colorBookName.empty() || element.colorDwgIndex != 0u
            || !element.linetype.empty())
            return skipProfile("element typed fields");
        if (cData->sourceVersion == DRW::AC1032) {
            if (element.linetypeHandle == 0u
                || element.linetypeHandle == DRW::NoHandle)
                return skipProfile("AC1032 element LTYPE handle");
            const auto lineType = std::find_if(
                cData->lineTypes.begin(), cData->lineTypes.end(),
                [&element](const DRW_LType& candidate) {
                    return candidate.handle == element.linetypeHandle;
                });
            if (lineType == cData->lineTypes.end()
                || lineType->name != "ByLayer"
                || std::count_if(cData->lineTypes.begin(),
                    cData->lineTypes.end(), [&element](
                        const DRW_LType& candidate) {
                            return candidate.handle
                                == element.linetypeHandle;
                        }) != 1u)
                return skipProfile("AC1032 element ByLayer LTYPE source");
            const auto existing = std::find_if(
                linetypeDependencies.begin(), linetypeDependencies.end(),
                [&element](const auto& dependency) {
                    return dependency.first == element.linetypeHandle;
                });
            if (existing == linetypeDependencies.end())
                linetypeDependencies.emplace_back(
                    element.linetypeHandle, lineType->name);
            else if (existing->second != lineType->name)
                return skipProfile("duplicate AC1032 element LTYPE identity");
        } else if (element.linetypeIndex != 32767
                   || element.linetypeHandle != 0u) {
            return skipProfile("legacy element ByLayer sentinel");
        }
    }

    const dx_data::StandardDwgFrameKey frameKey{
        cData->importGeneration, style.handle};
    const auto frame = cData->m_opaqueDwgSourceFrames.find(frameKey);
    // The AC1015 and AC1018 opaque callback frames have no common-link
    // projection even though the typed MLINESTYLE parsers captured owner and
    // reactor links. For this bounded single-style profile, require the exact
    // empty frame projection and bind links through the typed dictionary graph.
    const bool legacyFrameLinksMatch = frame
        != cData->m_opaqueDwgSourceFrames.end()
        && frame->second.m_parentHandle == 0u
        && frame->second.m_commonLinkEvidence
            == DRW_DwgCommonLinkEvidence::Unknown
        && frame->second.m_reactorHandles.empty()
        && frame->second.m_numReactors == 0
        && frame->second.m_xDictFlag == 0u
        && (frame->second.m_xDictHandle == 0u
            || frame->second.m_xDictHandle == DRW::NoHandle);
    const bool frameLinksMatch = (cData->sourceVersion == DRW::AC1014
                                  || cData->sourceVersion == DRW::AC1015
                                  || cData->sourceVersion == DRW::AC1018)
        ? legacyFrameLinksMatch
        : frame != cData->m_opaqueDwgSourceFrames.end()
            && frame->second.m_parentHandle == style.parentHandle
            && drwDwgCommonLinkEvidenceValidated(
                frame->second.m_commonLinkEvidence);
    if (frame == cData->m_opaqueDwgSourceFrames.end()
        || frame->second.m_objectType != 73
        || frame->second.m_handle != style.handle
        || frame->second.m_isEntity
        || frame->second.m_version != cData->sourceVersion
        || frame->second.m_hasDataStorage
        || !frameLinksMatch)
        return skipProfile("opaque MLINESTYLE source frame or common links");
    const bool ac1015WireProof = cData->sourceVersion == DRW::AC1015
        && version == DRW::AC1015;
    if (ac1015WireProof && !dx_legacy_mlinestyle_wire::style(frame->second, style))
        return skipProfile("AC1015 MLINESTYLE source wire");

    const DRW_Dictionary& nod = cData->namedObjectDictionary;
    if (nod.handle == 0u || nod.handle == DRW::NoHandle
        || nod.countCap || !nod.hasCompleteDwgEntries())
        return skipProfile("NOD source shape");
    const auto rootEntry = std::find_if(
        nod.m_entries.begin(), nod.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLINESTYLE";
        });
    if (rootEntry == nod.m_entries.end()
        || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            }) != 1)
        return skipProfile("NOD ACAD_MLINESTYLE root entry");
    const DRW_Dictionary* rootOwner = nullptr;
    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
        if (dictionary.handle != rootEntry->m_handle)
            continue;
        if (rootOwner != nullptr)
            return skipProfile("ambiguous ACAD_MLINESTYLE root owner");
        rootOwner = &dictionary;
    }
    const bool expectedCommonLinkTail = cData->sourceVersion == DRW::AC1014
        || cData->sourceVersion > DRW::AC1018;
    if (rootOwner == nullptr || rootOwner->handle == 0u
        || rootOwner->handle == DRW::NoHandle
        || rootOwner->parentHandle != nod.handle || rootOwner->countCap
        || !rootOwner->hasCompleteDwgEntries()
        || rootOwner->hardOwner != 0 || rootOwner->cloning
            != (cData->sourceVersion == DRW::AC1014 ? 0 : 1)
        || rootOwner->m_entries.size() != 1u
        || !rootOwner->appData.empty()
        || (!rootOwner->extData.empty() && cData->sourceVersion != DRW::AC1014)
        || rootOwner->hasDataStorageBinaryData()
        || rootOwner->hasDwgCommonLinkTail() != expectedCommonLinkTail
        || !rootOwner->pendingAppIdResolutions.empty()
        || !rootOwner->pendingLayerRefResolutions.empty()
        || rootOwner->m_entries.front().m_name
            != (cData->sourceVersion == DRW::AC1014 ? style.name : "Standard")
        || rootOwner->m_entries.front().m_handle != style.handle
        || style.parentHandle != rootOwner->handle
        || nod.m_entries.end() == std::find_if(
            nod.m_entries.begin(), nod.m_entries.end(),
            [rootOwner](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE"
                    && entry.m_handle == rootOwner->handle;
            })
        || rootOwner->reactorHandles != std::vector<std::uint32_t>{nod.handle}
        || style.reactorHandles
            != std::vector<std::uint32_t>{rootOwner->handle}) {
        return skipProfile("root owner DICTIONARY graph");
    }

    const auto rootFrame = cData->m_standardDwgObjectFrames.find(
        {cData->importGeneration, rootOwner->handle});
    const DRW_Dictionary* rootFrameBaseline =
        rootFrame != cData->m_standardDwgObjectFrames.end()
            && rootFrame->second.typedBaseline
        ? dynamic_cast<const DRW_Dictionary*>(
            rootFrame->second.typedBaseline.get())
        : nullptr;
    if (rootFrame == cData->m_standardDwgObjectFrames.end()
        || rootFrame->second.generation != cData->importGeneration
        || !rootFrame->second.payloadMatched
        || rootFrameBaseline == nullptr
        || rootFrame->second.raw.m_handle != rootOwner->handle
        || rootFrame->second.raw.m_objectType != dwgObjType::DICTIONARY
        || rootFrame->second.raw.m_version != cData->sourceVersion
        || rootFrame->second.raw.m_isEntity
        || rootFrame->second.raw.m_isCustomClass
        || !rootFrame->second.raw.m_recordName.empty()
        || !rootFrame->second.raw.m_className.empty()
        || !standardDwgModelsEqual(*rootFrameBaseline, *rootOwner,
                                   cData->sourceVersion,
                                   dwgObjType::DICTIONARY)
        || (!rootOwner->extData.empty() && !rootFrame->second.legacyEedWireAtImport))
        return skipProfile("root owner DICTIONARY source frame");

    try {
        const bool ac1024WireProof = cData->sourceVersion == DRW::AC1024
            && nod.handle == 0xCu && rootOwner->handle == 0x17u && style.handle == 0x18u
            && frame->second.m_objectSize == 83u && rootFrame->second.raw.m_objectSize == 34u
            && style.startAngle == 90.0 && style.endAngle == 90.0
            && style.elements[0].offset == 0.5 && style.elements[1].offset == -0.5;
        m_dwgMLineStyleOutputSources.emplace(
            style.handle,
            DwgMLineStyleOutputSource{
                style, *rootOwner, nod.handle, nod.hardOwner, *rootEntry,
                std::move(linetypeDependencies), ac1024WireProof, ac1015WireProof});
        m_dwgMLineStyleOutputOwner = cData;
        m_dwgMLineStyleOutputGeneration = cData->importGeneration;
        return hasUnchangedDwgMLineStyleOutputSources();
    } catch (...) {
        m_dwgMLineStyleOutputSources.clear();
        m_dwgMLineStyleOutputOwner = nullptr;
        m_dwgMLineStyleOutputGeneration = 0u;
        return false;
    }
}

bool dx_iface::hasUnchangedDwgMLineStyleOutputSources() const noexcept {
    if (m_dwgMLineStyleOutputSources.empty())
        return m_dwgMLineStyleOutputOwner == nullptr
            && m_dwgMLineStyleOutputGeneration == 0u;
    if (cData == nullptr || m_dwgMLineStyleOutputOwner != cData
        || m_dwgMLineStyleOutputGeneration != cData->importGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1014
            && cData->sourceVersion != DRW::AC1015
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024
            && cData->sourceVersion != DRW::AC1027
            && cData->sourceVersion != DRW::AC1032)
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || cData->mLineStyles.size() != m_dwgMLineStyleOutputSources.size()
        || m_extensionMLineStyleHandles.size()
            != m_dwgMLineStyleOutputSources.size())
        return false;
    const auto sameDictionary = [this](const DRW_Dictionary& source,
                                       const DRW_Dictionary& current) {
        if (!standardDwgCommonEqual(source, current,
                                    cData->sourceVersion)
            || source.hardOwner != current.hardOwner
            || source.cloning != current.cloning || source.countCap
            || current.countCap
            || source.m_entries.size() != current.m_entries.size())
            return false;
        for (std::size_t index = 0u; index < source.m_entries.size(); ++index) {
            const auto& expected = source.m_entries[index];
            const auto& actual = current.m_entries[index];
            if (expected.m_name != actual.m_name
                || expected.m_handle != actual.m_handle
                || expected.m_dxfHandleCode != actual.m_dxfHandleCode)
                return false;
        }
        return true;
    };
    try {
        std::unordered_set<std::uint32_t> selected;
        for (const std::uint32_t handle : m_extensionMLineStyleHandles) {
            if (!selected.insert(handle).second
                || m_dwgMLineStyleOutputSources.count(handle) != 1u)
                return false;
        }
        std::unordered_set<std::uint32_t> currentStyles;
        for (const DRW_MLineStyle& current : cData->mLineStyles) {
            const auto frozen = m_dwgMLineStyleOutputSources.find(
                current.handle);
            if (frozen == m_dwgMLineStyleOutputSources.end()
                || !currentStyles.insert(current.handle).second
                || !standardDwgCommonEqual(frozen->second.model, current,
                                           cData->sourceVersion)
                || !mlineFieldsEqual(frozen->second.model, current))
                return false;
            if (cData->sourceVersion == DRW::AC1032) {
                std::unordered_set<std::uint32_t> currentDependencies;
                for (const DRW_MLineElement& element : current.elements) {
                    const auto expected = std::find_if(
                        frozen->second.linetypeDependencies.begin(),
                        frozen->second.linetypeDependencies.end(),
                        [&element](const auto& dependency) {
                            return dependency.first
                                == element.linetypeHandle;
                        });
                    const auto live = std::find_if(
                        cData->lineTypes.begin(), cData->lineTypes.end(),
                        [&element](const DRW_LType& candidate) {
                            return candidate.handle
                                == element.linetypeHandle;
                        });
                    if (element.linetypeHandle == 0u
                        || element.linetypeHandle == DRW::NoHandle
                        || expected
                            == frozen->second.linetypeDependencies.end()
                        || live == cData->lineTypes.end()
                        || live->name != expected->second
                        || std::count_if(cData->lineTypes.begin(),
                            cData->lineTypes.end(), [&element](
                                const DRW_LType& candidate) {
                                    return candidate.handle
                                        == element.linetypeHandle;
                            }) != 1u)
                        return false;
                    currentDependencies.insert(element.linetypeHandle);
                }
                if (currentDependencies.size()
                    != frozen->second.linetypeDependencies.size())
                    return false;
            }
            const auto frame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, current.handle});
            // Keep the AC1018 exception identical to admission: its source
            // links are frozen in the typed record and verified in the
            // staged MLINESTYLE/root-dictionary output proof.
            const bool legacyFrameLinksMatch =
                frame != cData->m_opaqueDwgSourceFrames.end()
                && frame->second.m_parentHandle == 0u
                && frame->second.m_commonLinkEvidence
                    == DRW_DwgCommonLinkEvidence::Unknown
                && frame->second.m_reactorHandles.empty()
                && frame->second.m_numReactors == 0
                && frame->second.m_xDictFlag == 0u
                && (frame->second.m_xDictHandle == 0u
                    || frame->second.m_xDictHandle == DRW::NoHandle);
            const bool frameLinksMatch =
                (cData->sourceVersion == DRW::AC1014
                 || cData->sourceVersion == DRW::AC1015
                 || cData->sourceVersion == DRW::AC1018)
                    ? legacyFrameLinksMatch
                    : frame != cData->m_opaqueDwgSourceFrames.end()
                        && frame->second.m_parentHandle
                            == current.parentHandle
                        && drwDwgCommonLinkEvidenceValidated(
                            frame->second.m_commonLinkEvidence);
            if (frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_objectType != 73
                || !frameLinksMatch)
                return false;
            if (frozen->second.ac1015WireProof
                && !dx_legacy_mlinestyle_wire::style(frame->second, current))
                return false;
            const DRW_Dictionary& nod = cData->namedObjectDictionary;
            const auto rootEntry = std::find_if(
                nod.m_entries.begin(), nod.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLINESTYLE";
                });
            if (nod.handle != frozen->second.nodHandle
                || nod.hardOwner != frozen->second.nodHardOwner
                || rootEntry == nod.m_entries.end()
                || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_MLINESTYLE";
                    }) != 1
                || rootEntry->m_name
                    != frozen->second.nodRootEntry.m_name
                || rootEntry->m_handle
                    != frozen->second.nodRootEntry.m_handle
                || rootEntry->m_dxfHandleCode
                    != frozen->second.nodRootEntry.m_dxfHandleCode)
                return false;
            const DRW_Dictionary* liveRoot = nullptr;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != frozen->second.rootOwner.handle)
                    continue;
                if (liveRoot != nullptr)
                    return false;
                liveRoot = &dictionary;
            }
            if (liveRoot == nullptr
                || !sameDictionary(frozen->second.rootOwner, *liveRoot))
                return false;
            const auto rootFrame = cData->m_standardDwgObjectFrames.find(
                {cData->importGeneration, frozen->second.rootOwner.handle});
            const DRW_Dictionary* rootFrameBaseline =
                rootFrame != cData->m_standardDwgObjectFrames.end()
                    && rootFrame->second.typedBaseline
                ? dynamic_cast<const DRW_Dictionary*>(
                    rootFrame->second.typedBaseline.get())
                : nullptr;
            if (rootFrame == cData->m_standardDwgObjectFrames.end()
                || rootFrame->second.generation != cData->importGeneration
                || !rootFrame->second.payloadMatched
                || rootFrameBaseline == nullptr
                || rootFrame->second.raw.m_handle
                    != frozen->second.rootOwner.handle
                || rootFrame->second.raw.m_objectType
                    != dwgObjType::DICTIONARY
                || rootFrame->second.raw.m_version != cData->sourceVersion
                || rootFrame->second.raw.m_isEntity
                || rootFrame->second.raw.m_isCustomClass
                || !rootFrame->second.raw.m_recordName.empty()
                || !rootFrame->second.raw.m_className.empty()
                || !standardDwgModelsEqual(
                    *rootFrameBaseline, frozen->second.rootOwner,
                    cData->sourceVersion, dwgObjType::DICTIONARY))
                return false;
            if (cData->sourceVersion == DRW::AC1014) {
                const dx_data::StandardDwgFrameKey nodKey{cData->importGeneration, nod.handle};
                const dx_data::StandardDwgFrameKey rootKey{cData->importGeneration, liveRoot->handle};
                const dx_data::StandardDwgFrameKey styleKey{cData->importGeneration, current.handle};
                const auto nodFrame = cData->m_standardDwgObjectFrames.find(nodKey);
                if (nodFrame == cData->m_standardDwgObjectFrames.end()
                    || !nodFrame->second.typedBaseline || !nodFrame->second.payloadMatched
                    || cData->m_opaqueDwgSourceFrameIdentities.count(nodKey) != 1u
                    || cData->m_opaqueDwgSourceFrameIdentities.count(rootKey) != 1u
                    || cData->m_opaqueDwgSourceFrameIdentities.count(styleKey) != 1u
                    || !cData->hasCompleteDwgDictionaryEntry(nod.handle, "ACAD_MLINESTYLE", liveRoot->handle)
                    || !cData->hasCompleteDwgDictionaryEntry(liveRoot->handle, current.name.c_str(), current.handle)
                    || !standardDwgModelsEqual(*nodFrame->second.typedBaseline, nod,
                                               cData->sourceVersion, dwgObjType::DICTIONARY)
                    || !hasLegacyDictionaryWireSource(nodFrame->second, nod)
                    || !hasLegacyDictionaryWireSource(rootFrame->second, *liveRoot)
                    || !dx_legacy_mlinestyle_wire::style(frame->second, current))
                    return false;
            }
            if (frozen->second.ac1024WireProof) {
                dx_dwgDictionaryCloningSource cloning;
                if (!cData->hasCompleteDwgDictionaryEntry(
                        nod.handle, "ACAD_MLINESTYLE", liveRoot->handle)
                    || !cData->hasCompleteDwgDictionaryEntry(
                        liveRoot->handle, "Standard", current.handle)
                    || !cData->getDwgDictionaryCloningSource(liveRoot->handle, cloning)
                    || !cloning.currentValueMatchesBaseline
                    || cData->m_opaqueDwgSourceFrameIdentities.count(
                        {cData->importGeneration, liveRoot->handle}) != 1u
                    || cData->m_opaqueDwgSourceFrameIdentities.count(
                        {cData->importGeneration, current.handle}) != 1u
                    || !dx_ac1024_mlinestyle_wire::observeRoot(rootFrame->second.raw, *liveRoot)
                    || !dx_ac1024_mlinestyle_wire::observeStyle(frame->second, current))
                    return false;
            }
        }
        return currentStyles.size()
            == m_dwgMLineStyleOutputSources.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgMLineStyles(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgMLineStylesInspected = false;
    if (m_dwgMLineStyleOutputSources.empty())
        return true;
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "MLINESTYLE DWG output proof failed: " << stage
                      << '\n';
        return false;
    };
    const bool supportedVersion = cData != nullptr
        && ((view.version == DRW::AC1024 && cData->sourceVersion != DRW::AC1014)
            || (cData->sourceVersion == DRW::AC1014
                && view.version == DRW::AC1014)
            || (cData->sourceVersion == DRW::AC1015
                && view.version == DRW::AC1015)
            || (cData->sourceVersion == DRW::AC1021
                && view.version == DRW::AC1021)
            || (cData->sourceVersion == DRW::AC1027
                && view.version == DRW::AC1027)
            || (cData->sourceVersion == DRW::AC1032
                && view.version == DRW::AC1032));
    if (dxfW == nullptr || cData == nullptr || !supportedVersion
        || !hasUnchangedDwgMLineStyleOutputSources())
        return reject("source snapshot or output version");

    try {
        const OutputHandleMapper mapHandle{*dxfW};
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
        const DwgMLineStyleOutputSource& source =
            m_dwgMLineStyleOutputSources.begin()->second;
        for (const auto& dependency : source.linetypeDependencies) {
            const auto live = std::find_if(
                cData->lineTypes.begin(), cData->lineTypes.end(),
                [&dependency](const DRW_LType& candidate) {
                    return candidate.handle == dependency.first;
                });
            if (live == cData->lineTypes.end()
                || live->name != dependency.second
                || std::count_if(cData->lineTypes.begin(),
                    cData->lineTypes.end(), [&dependency](
                        const DRW_LType& candidate) {
                            return candidate.handle == dependency.first;
                    }) != 1u)
                return reject("source LTYPE dependency identity");
            const std::uint32_t emitted =
                dxfW->dxfWriteSourceLinetypeTargetHandle(dependency.first);
            if (emitted == 0u || emitted == DRW::NoHandle
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "LTYPE", "TABLES"))
                return reject("emitted LTYPE dependency identity");
        }
        const DRW_Dictionary& sourceRoot =
            source.rootOwner;
        const DRW_Dictionary& liveNod = cData->namedObjectDictionary;
        const auto rootEntry = std::find_if(
            liveNod.m_entries.begin(), liveNod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            });
        const DRW_Dictionary* liveRoot = findDictionary(sourceRoot.handle);
        if (rootEntry == liveNod.m_entries.end() || liveRoot == nullptr
            || liveNod.handle != source.nodHandle
            || liveNod.hardOwner != source.nodHardOwner
            || rootEntry->m_name != source.nodRootEntry.m_name
            || rootEntry->m_handle != sourceRoot.handle
            || rootEntry->m_dxfHandleCode
                != source.nodRootEntry.m_dxfHandleCode
            || !hasUnchangedDwgMLineStyleOutputSources())
            return reject("ACAD_MLINESTYLE root source");

        std::uint32_t emittedNod = 0u, emittedRoot = 0u;
        if (!mapHandle(source.nodHandle, emittedNod)
            || !mapHandle(sourceRoot.handle, emittedRoot)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedNod, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedRoot, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedRoot, emittedNod))
            return reject("NOD/root emitted handle and owner roles");

        std::map<std::uint32_t, const DRW_MLineStyle*> expectedStyles;
        for (const auto& row : m_dwgMLineStyleOutputSources) {
            const DRW_MLineStyle& source = row.second.model;
            std::uint32_t emittedStyle = 0u, emittedOwner = 0u;
            if (row.first != source.handle
                || source.parentHandle != sourceRoot.handle
                || !mapHandle(source.handle, emittedStyle)
                || !mapHandle(sourceRoot.handle, emittedOwner)
                || emittedOwner != emittedRoot
                || !expectedStyles.emplace(emittedStyle, &source).second
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedStyle, "MLINESTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    emittedStyle, emittedOwner))
                return reject("source style identity and dictionary owner");
            const auto ownerEntry = std::find_if(
                sourceRoot.m_entries.begin(), sourceRoot.m_entries.end(),
                [&source](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == source.handle;
                });
            if (ownerEntry == sourceRoot.m_entries.end()
                || ownerEntry->m_name
                    != (cData->sourceVersion == DRW::AC1014 ? source.name : "Standard")
                || std::count_if(sourceRoot.m_entries.begin(),
                    sourceRoot.m_entries.end(), [&ownerEntry](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == ownerEntry->m_name;
                    }) != 1)
                return reject("unique Standard dictionary entry");
        }

        std::unordered_set<std::uint32_t> seenStyles, seenOwners, seenNods;
        const auto& linetypeDependencies = source.linetypeDependencies;
        bool namesMatch = true;
        const char* stagedFailure = "selected record inventory";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const bool style = expectedStyles.count(handle) != 0u;
                const bool owner = handle == emittedRoot;
                const bool nod = handle == emittedNod;
                if ((style && !asciiIdentifierEquals(name, "MLINESTYLE"))
                    || ((owner || nod)
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return style || owner || nod;
            },
            [&](const auto& shape, std::string_view body) {
                if (shape.handle == emittedNod) {
                    if (!seenNods.insert(shape.handle).second) {
                        stagedFailure = "duplicate NOD output record";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            const auto emittedEntry = std::find_if(
                                actual.m_entries.begin(),
                                actual.m_entries.end(),
                                [](const DRW_Dictionary::Entry& entry) {
                                    return entry.m_name == "ACAD_MLINESTYLE";
                                });
                            if (actual.handle != emittedNod
                                || emittedEntry == actual.m_entries.end()
                                || emittedEntry->m_handle != emittedRoot
                                || std::count_if(
                                    actual.m_entries.begin(),
                                    actual.m_entries.end(),
                                    [](const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name == "ACAD_MLINESTYLE";
                                    }) != 1)
                                return false;
                            using Role = DRW_Dictionary::Entry::DxfHandleCode;
                            const Role expectedRole = source.nodRootEntry.m_dxfHandleCode
                                    == Role::Unspecified
                                ? (source.nodHardOwner
                                    ? Role::HardOwner : Role::SoftOwner)
                                : source.nodRootEntry.m_dxfHandleCode;
                            return emittedEntry->m_dxfHandleCode == expectedRole;
                        });
                    if (!decoded)
                        stagedFailure = "NOD root-key body or handle role";
                    return decoded;
                }
                if (shape.handle == emittedRoot) {
                    if (!seenOwners.insert(shape.handle).second) {
                        stagedFailure = "duplicate MLINESTYLE owner dictionary";
                        return false;
                    }
                    const auto sourceFrame = cData->m_standardDwgObjectFrames.find(
                        {cData->importGeneration, sourceRoot.handle});
                    if (!sourceRoot.extData.empty()
                        && (sourceFrame == cData->m_standardDwgObjectFrames.end()
                            || !sourceFrame->second.legacyEedWireAtImport
                            || !legacyEedOutputTextSafe(view, body, sourceRoot))) {
                        stagedFailure = "owner dictionary EED text transport";
                        return false;
                    }
                    dx_standard_output::Decoder decoder(view);
                    const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                        body, [&](const DRW_Dictionary& actual) {
                            std::vector<std::uint32_t> references;
                            const auto verifyLayer = [this, &sourceFrame](
                                    const DRW_Variant& sourceValue,
                                    const DRW_Variant& actualValue,
                                    std::vector<std::uint32_t>& outputReferences) {
                                return sourceFrame != cData->m_standardDwgObjectFrames.end()
                                    && verifyStandardDwgOutputLayer(sourceFrame->second,
                                        sourceValue, actualValue, outputReferences);
                            };
                            return dx_standard_output::equal(
                                sourceRoot, actual, mapHandle, references, verifyLayer);
                        });
                    if (!decoded)
                        stagedFailure = "owner dictionary fields or entry role";
                    return decoded;
                }
                const auto selected = expectedStyles.find(shape.handle);
                if (selected == expectedStyles.end()
                    || !seenStyles.insert(shape.handle).second) {
                    stagedFailure = "duplicate or unexpected MLINESTYLE record";
                    return false;
                }
                const DRW_MLineStyle& source = *selected->second;
                std::uint32_t owner = 0u, xdict = 0u;
                if (!mapHandle(static_cast<std::uint32_t>(source.parentHandle),
                               owner)
                    || !mapHandle(source.xDictHandle, xdict))
                    return false;
                std::vector<std::uint32_t> reactors;
                for (const std::uint32_t reactor : source.reactorHandles) {
                    std::uint32_t emitted = 0u;
                    if (!mapHandle(reactor, emitted))
                        return false;
                    reactors.push_back(emitted);
                }
                DRW_MLineStyle projected = source;
                projected.fillColorMethod = 0u;
                for (DRW_MLineElement& element : projected.elements) {
                    element.colorMethod = 0u;
                    if (cData->sourceVersion == DRW::AC1032) {
                        const auto dependency = std::find_if(
                            linetypeDependencies.begin(),
                            linetypeDependencies.end(),
                            [&element](const auto& candidate) {
                                return candidate.first
                                    == element.linetypeHandle;
                            });
                        if (dependency
                            == linetypeDependencies.end())
                            return false;
                        element.linetype = dependency->second;
                    } else {
                        element.linetype = "BYLAYER";
                    }
                    element.linetypeIndex = -1;
                    element.linetypeHandle = 0u;
                }
                const auto reactorAppDataMatches = [&reactors](
                        const DRW_MLineStyle& actual) {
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
                    for (const std::uint32_t expected : reactors) {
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
                            || handle != expected)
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
                const bool decoded = decoder.decodeRecord<DRW_MLineStyle>(
                    body, [&](const DRW_MLineStyle& actual) {
                        const bool handleMatches = actual.handle == shape.handle;
                        const bool typeMatches = actual.tType == source.tType;
                        const bool ownerMatches = actual.parentHandle == owner;
                        const bool xdictMatches = actual.xDictHandle == xdict;
                        const bool reactorsMatch = actual.reactorHandles == reactors;
                        const bool metadataMatches = actual.extData.empty()
                            && !actual.hasDataStorageBinaryData()
                            && !actual.hasDwgCommonLinkTail()
                            && actual.pendingAppIdResolutions.empty()
                            && actual.pendingLayerRefResolutions.empty();
                        const bool commonMatches = handleMatches && typeMatches
                            && ownerMatches && xdictMatches && reactorsMatch
                            && metadataMatches;
                        const bool reactorMatches = reactorAppDataMatches(actual);
                        const bool fieldsMatch = mlineFieldsEqual(projected, actual);
                        if (debug && (!commonMatches || !reactorMatches
                                      || !fieldsMatch)) {
                            std::cerr << "MLINESTYLE proof details: common="
                                      << commonMatches << " reactors="
                                      << reactorMatches << " fields="
                                      << fieldsMatch << " handle="
                                      << actual.handle << " owner="
                                      << actual.parentHandle << " sourceOwner="
                                      << owner << " appData="
                                      << actual.appData.size() << " react="
                                      << actual.reactorHandles.size()
                                      << " type=" << actual.tType
                                      << " sourceType=" << source.tType
                                      << " h/type/owner/xdict/react/meta="
                                      << handleMatches << '/' << typeMatches
                                      << '/' << ownerMatches << '/' << xdictMatches
                                      << '/' << reactorsMatch << '/'
                                      << metadataMatches
                                      << " fillMethod="
                                      << static_cast<unsigned>(actual.fillColorMethod)
                                      << " sourceFillMethod="
                                      << static_cast<unsigned>(source.fillColorMethod)
                                      << " elements=" << actual.elements.size()
                                      << '\n';
                            for (std::size_t i = 0u;
                                 i < actual.elements.size(); ++i) {
                                const auto& value = actual.elements[i];
                                std::cerr << "MLINESTYLE element " << i
                                          << " offset=" << value.offset
                                          << " color=" << value.color
                                          << " method="
                                          << static_cast<unsigned>(value.colorMethod)
                                          << " index=" << value.linetypeIndex
                                          << " name=" << value.linetype;
                                if (i < source.elements.size())
                                    std::cerr << " sourceOffset="
                                        << source.elements[i].offset
                                        << " sourceColor="
                                        << source.elements[i].color
                                        << " sourceMethod="
                                        << static_cast<unsigned>(source.elements[i].colorMethod)
                                        << " sourceIndex="
                                        << source.elements[i].linetypeIndex;
                                std::cerr << '\n';
                            }
                        }
                        if (!commonMatches)
                            stagedFailure = "MLINESTYLE common fields";
                        else if (!reactorMatches)
                            stagedFailure = "MLINESTYLE reactor app-data";
                        else if (!fieldsMatch)
                            stagedFailure = "MLINESTYLE typed payload";
                        return commonMatches && reactorMatches && fieldsMatch;
                    });
                if (!decoded)
                    stagedFailure = "MLINESTYLE common/body fields or reactor role";
                return decoded;
            });
        if (!inspected || !namesMatch
            || seenStyles.size() != expectedStyles.size()
            || seenOwners.size() != 1u || seenNods.size() != 1u)
            return reject(stagedFailure);
        m_dwgMLineStylesInspected = true;
        return true;
    } catch (...) {
        m_dwgMLineStylesInspected = false;
        return reject("exception during staged output inspection");
    }
}

namespace {
bool ac1024EmptyLayerStateDictionaryWireComplete(
        const DRW_UnsupportedObject& raw, const DRW_Dictionary& source) noexcept {
    const std::uint32_t handle = source.handle;
    // Independently decode the complete common and item handle
    // stream, not just the typed parser's validation marker.  An
    // extra byte or unsupported role must not become opaque output.
    if (raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 1024u
        || raw.m_rawBytes.size() != raw.m_objectSize
        || raw.m_bodyBitSize == 0u || raw.m_xDictFlag != 1u
        || raw.m_xDictHandle != 0u || raw.m_hasDataStorage
        || raw.m_parentHandle != source.parentHandle
        || raw.m_numReactors < 0
        || static_cast<std::size_t>(raw.m_numReactors)
            != source.reactorHandles.size()
        || raw.m_reactorHandles != source.reactorHandles)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    if (raw.m_bodyBitSize >= total)
        return false;
    const auto bodyEnd = total - raw.m_bodyBitSize;
    // Bind the entire body and detached string stream as well. A
    // successful typed parse only establishes bounds, not exhaustion.
    dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u, bodyEnd};
    const auto typeTag = body.take(2u);
    const auto type = static_cast<std::uint32_t>(typeTag == 0u
        ? body.take(8u) : typeTag == 1u ? body.take(8u) + 0x1f0u
                                       : body.little(2u));
    const auto self = dx_raster_wire::detail::handle(body, 0u, 0u, true);
    if (!body.good || type != 42u || self.value != handle
        || body.shortValue() != 0u
        || body.longValue() != source.reactorHandles.size()
        || body.take(1u) != 1u
        || body.longValue() != source.m_entries.size()
        || body.shortValue() != static_cast<std::uint32_t>(source.cloning)
        || body.take(8u) != static_cast<std::uint32_t>(source.hardOwner)
        || !body.good || bodyEnd < 1u)
        return false;
    dx_raster_wire::detail::Bits present{
        raw.m_rawBytes.data(), bodyEnd - 1u, bodyEnd};
    const bool hasStrings = present.take(1u) != 0u;
    if (!present.good)
        return false;
    if (source.m_entries.empty()) {
        if (hasStrings || body.pos != bodyEnd - 1u)
            return false;
    } else {
        // The witnessed one-entry profile carries one UTF-16 key,
        // a 16-bit string-size footer and the presence bit.
        if (!hasStrings || source.m_entries.size() != 1u || bodyEnd < 17u)
            return false;
        dx_raster_wire::detail::Bits footer{
            raw.m_rawBytes.data(), bodyEnd - 17u, bodyEnd - 1u};
        const auto textBits = static_cast<std::uint32_t>(footer.little(2u));
        if (!footer.good || (textBits & 0x8000u) != 0u
            || textBits > bodyEnd - 17u
            || body.pos != bodyEnd - 17u - textBits)
            return false;
        dx_raster_wire::detail::Bits text{
            raw.m_rawBytes.data(), body.pos, bodyEnd - 17u};
        const auto& name = source.m_entries.front().m_name;
        if (text.shortValue() != name.size())
            return false;
        for (const unsigned char character : name)
            if (text.little(2u) != character)
                return false;
        if (!text.good || text.pos != text.end)
            return false;
    }
    dx_raster_wire::detail::Bits wire{
        raw.m_rawBytes.data(), bodyEnd, total};
    const auto owner = dx_raster_wire::detail::handle(wire, 4u, handle);
    if (!wire.good || owner.value != source.parentHandle)
        return false;
    for (const auto reactor : source.reactorHandles) {
        const auto token = dx_raster_wire::detail::handle(wire, 4u, handle);
        if (!wire.good || token.value != reactor)
            return false;
    }
    for (const auto& entry : source.m_entries) {
        const auto token = dx_raster_wire::detail::handle(wire, 2u, handle);
        if (!wire.good || token.role != 2u || token.value != entry.m_handle)
            return false;
    }
    const auto padding = wire.end - wire.pos;
    // ODA 20.1 specifies only byte-alignment padding. The physical
    // profile has nonzero alignment bits; do not interpret them.
    if (padding >= 8u || !wire.skip(padding) || !wire.good)
        return false;
    return true;
}
// The separately traced R2007 two-root source has these exact role/length
// combinations. A complete body/string/footer and terminal handle scan is
// required on every preparation and later source recheck.
bool ac1021LayerStateDictionaryWireComplete(const DRW_UnsupportedObject& raw,
        const DRW_Dictionary& source, std::uint32_t extension,
        std::uint32_t states) noexcept {
    using K = dx_layerstates_dwg_wire::LinkKind;
    if (!source.extData.empty()) return false;
    return dx_layerstates_dwg_wire::observeAc1021Dictionary(raw, source,
        [](std::uint32_t, const std::string&) noexcept { return false; },
        [&](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
            if (kind == K::Owner) {
                const auto expectedRole = source.handle == extension ? 4u
                    : source.handle == states ? 8u : 12u;
                const auto expectedLength = source.handle == states ? 0u : 1u;
                return index == 0u && role == expectedRole && length == expectedLength;
            }
            if (kind == K::Reactor) return index == 0u && role == 4u && length == 2u;
            return kind == K::Item && index < source.m_entries.size()
                && role == 2u && length == 2u;
        });
}

bool ac1021LayerStateXrecordWireComplete(const DRW_UnsupportedObject& raw,
        const DRW_XRecord& source) noexcept {
    using K = dx_layerstates_dwg_wire::LinkKind;
    // Restrict the producer-compatibility vocabulary to the independently
    // observed named-view payload; this does not establish its semantics.
    const auto& values = source.m_dataEntries;
    if (values.size() != 27u || source.m_handleValues.size() != 8u) return false;
    const auto integer = [&](std::size_t index, int code, int expected) {
        return values[index].code() == code && values[index].type() == DRW_Variant::INTEGER
            && values[index].i_val() == expected;
    };
    const auto text = [&](std::size_t index, int code, const char* expected) {
        return values[index].code() == code && values[index].type() == DRW_Variant::STRING
            && values[index].content.s && *values[index].content.s == expected;
    };
    if (!integer(0u, 91, 33791) || !text(1u, 301, "") || !integer(2u, 290, 0)) return false;
    const int flags[] = {1,8,8,8};
    const int colors[] = {7,1,5,7};
    const char* names[] = {"Color_7","Color_1","Color_5","Color_7"};
    for (std::size_t i = 0u; i < 4u; ++i) {
        const auto at = 3u + 6u * i;
        if (values[at].code() != 330 || !integer(at + 1u, 90, flags[i])
            || !integer(at + 2u, 62, colors[i]) || !integer(at + 3u, 370, -3)
            || values[at + 4u].code() != 331 || !text(at + 5u, 1, names[i])) return false;
    }
    return dx_layerstates_dwg_wire::observeAc1021Xrecord(raw, source,
        [](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
            if (index != 0u) return false;
            if (kind == K::Owner) return role == 12u && length == 1u;
            return kind == K::Reactor && role == 4u && length == 2u;
        });
}
} // namespace

bool dx_iface::hasQualifiedDwgLayerStateScaleClass(
        const DRW_UnsupportedObject& raw) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024 || !cData->importGeneration
        || m_dwgLayerStateScaleCaptureFailed
        || m_dwgLayerStateScaleSourceOwner != cData
        || !hasCurrentDwgLayerControlSourceProof(*cData)) return false;
    try {
        const auto generation = cData->importGeneration;
        const auto captured = cData->m_opaqueDwgSourceFrames.find(
            {generation, raw.m_handle});
        const auto publication = m_dwgLayerStateScalePublications.find(raw.m_handle);
        const auto classes = cData->m_classEvidenceImports.find(generation);
        if (captured == cData->m_opaqueDwgSourceFrames.end()
            || &captured->second != &raw
            || cData->m_opaqueDwgSourceFrameIdentities.count({generation, raw.m_handle}) != 1u
            || publication == m_dwgLayerStateScalePublications.end()
            || classes == cData->m_classEvidenceImports.end()) return false;
        const auto& receipt = publication->second;
        const auto& pub = receipt.publication;
        const auto& table = classes->second;
        const auto& outcome = cData->dwgReadOutcome;
        if (receipt.generation != generation || receipt.attempt == 0u
            || !table.closed || table.result.state != dx_class_evidence::State::Joined
            || table.result.generation != generation
            || table.result.attempt != receipt.attempt
            || table.result.version != DRW::AC1024 || !table.rows
            || table.codePage != outcome.sourceCodePageId
            || table.codePagePresent != outcome.sourceCodePageFieldPresent
            || table.codePageRecognized != outcome.sourceCodePageRecognized
            || raw.m_version != DRW::AC1024 || raw.m_handle == 0u
            || raw.m_objectType < 500 || raw.m_isEntity || !raw.m_isCustomClass
            || !raw.m_hasClassDefinition || raw.m_recordName != "SCALE"
            || raw.m_className != "AcDbScale" || raw.m_hasDataStorage
            || !raw.m_commonHandleDataValidated
            || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
            || raw.m_objectSize != raw.m_rawBytes.size() || raw.m_rawBytes.empty()
            || pub.m_version != raw.m_version || pub.m_handle != raw.m_handle
            || !pub.m_hasSourceLocation || pub.m_sourceOffset != raw.m_objectOffset
            || (pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
                && pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
            || pub.m_numReactors < 0 || pub.m_reactorHandles.size() > 16u
            || static_cast<std::size_t>(pub.m_numReactors) != pub.m_reactorHandles.size()
            || !pub.m_controlHandles.empty()
            || pub.m_encodedType != raw.m_objectType || pub.m_resolvedType != raw.m_objectType
            || pub.m_isEntity || !pub.m_isCustomClass
            || pub.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
            || pub.m_recordName != raw.m_recordName || pub.m_className != raw.m_className
            || pub.m_commonLinkEvidence != raw.m_commonLinkEvidence
            || pub.m_commonHandleDataValidated != raw.m_commonHandleDataValidated
            || pub.m_parentHandle != raw.m_parentHandle
            || pub.m_reactorHandles != raw.m_reactorHandles
            || pub.m_numReactors != raw.m_numReactors || pub.m_xDictFlag != raw.m_xDictFlag
            || pub.m_xDictHandle != raw.m_xDictHandle || !pub.m_classStreamOrdinal
            || *pub.m_classStreamOrdinal >= table.rows->entries.size()) return false;
        for (const auto& candidate : m_dwgLayerStateScalePublications) {
            if (candidate.first == raw.m_handle) continue;
            const auto& other = candidate.second.publication;
            if (candidate.second.generation != generation || candidate.second.attempt != receipt.attempt
                || other.m_sourceMapOrdinal == pub.m_sourceMapOrdinal
                || (other.m_sourceOffsetSpace == pub.m_sourceOffsetSpace
                    && other.m_sourceOffset == pub.m_sourceOffset)) return false;
        }
        const auto ordinal = *pub.m_classStreamOrdinal;
        const auto& row = table.rows->entries[static_cast<std::size_t>(ordinal)];
        for (const auto& span : row.names)
            if (span.offset > table.rows->text.size()
                || span.size > table.rows->text.size() - span.offset) return false;
        std::size_t matches = 0u;
        for (const auto& candidate : table.rows->entries)
            if (candidate.number == raw.m_objectType
                || table.rows->name(candidate, 2u) == "SCALE"
                || table.rows->name(candidate, 1u) == "AcDbScale") ++matches;
        return matches == 1u && row.ordinal == ordinal && row.number == raw.m_objectType
            && row.state == DRW_DwgClassCoverageState::Published
            && row.reason == DRW_DwgClassCoverageReason::NoReason
            && row.descriptor >= 0 && row.data.m_present && row.strings.m_present
            && row.proxy == raw.m_classProxyFlag
            && row.wasProxy == static_cast<int>(raw.m_classWasProxy)
            && row.itemClass == raw.m_classEntityFlagRaw
            && row.entity == static_cast<int>(raw.m_isEntity)
            && row.entity == (row.itemClass == 0x1F2u ? 1 : 0)
            && row.version == raw.m_classDwgVersion
            && row.maintenance == raw.m_classMaintenanceVersion
            && row.unknown1 == raw.m_classUnknown1 && row.unknown2 == raw.m_classUnknown2
            && table.rows->name(row, 0u) == raw.m_classAppName
            && table.rows->name(row, 1u) == raw.m_className
            && table.rows->name(row, 2u) == raw.m_recordName;
    } catch (...) { return false; }
}

bool dx_iface::hasBoundAc1021DictionaryVarSource(const dx_data& data) const noexcept {
    if (&data != data.m_ac1021DictionaryVarSourceOwner
        || data.m_ac1021DictionaryVarCaptureFailed
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021 || data.importGeneration == 0u
        || !data.hasSingleSuccessfulNamedResourceImport()
        || !data.hasUnchangedDwgClassEvidence()
        || !data.hasNamedObjectDictionary || data.namedObjectDictionary.handle != 0xcu
        || !data.namedObjectDictionary.hasCompleteDwgEntries())
        return false;
    try {
        const auto generation = data.importGeneration;
        const auto* raw = boundDwgClassObject(data, 0x5acu,
            data.m_ac1021DictionaryVarPublication, nullptr, DRW::AC1021);
        const auto* owner = uniqueDwgSourceRecord(data.dictionaries, 0x5abu);
        const auto* variable = uniqueDwgSourceRecord(data.dictionaryVars, 0x5acu);
        const auto ownerFrame = data.m_standardDwgObjectFrames.find({generation, 0x5abu});
        if (!raw || raw->m_classEntityFlagRaw != 0x1f3u
            || !data.m_ac1021DictionaryVarPublication.publication.m_controlHandles.empty()
            || !owner || !variable
            || ownerFrame == data.m_standardDwgObjectFrames.end()
            || !ownerFrame->second.typedBaseline
            || ownerFrame->second.generation != generation
            || !data.hasCompleteDwgDictionaryEntry(0xcu, "AcDbVariableDictionary", 0x5abu)
            || !data.hasCompleteDwgDictionaryEntry(0x5abu, "CTABLESTYLE", 0x5acu)
            || data.m_opaqueDwgSourceFrameIdentities.count({generation, 0x5abu}) != 1u
            || !standardDwgModelsEqual(*ownerFrame->second.typedBaseline, *owner,
                                       DRW::AC1021, dwgObjType::DICTIONARY)
            || !dx_ac1021_dictionaryvar_wire::observeOwner(ownerFrame->second.raw, *owner)
            || !dx_ac1021_dictionaryvar_wire::observeVariable(*raw, *variable))
            return false;
        const auto& entries = data.namedObjectDictionary.m_entries;
        return std::count_if(entries.begin(), entries.end(), [](const auto& entry) {
            return entry.m_handle == 0x5abu || entry.m_name == "AcDbVariableDictionary";
        }) == 1;
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedDwgStandardAppIdSource(
        std::uint32_t handle, std::string_view name) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024 || !cData->importGeneration
        || handle == 0u || handle == DRW::NoHandle || name != "ACAD")
        return false;
    try {
        const auto generation = cData->importGeneration;
        const auto readAt = cData->m_rasterDwgNameImports.find(generation);
        const auto classAt = cData->m_classEvidenceImports.find(generation);
        const auto sourceAt = cData->m_standardDwgAppIdSources.find(
            {generation, handle});
        if (readAt == cData->m_rasterDwgNameImports.end() || !readAt->second
            || classAt == cData->m_classEvidenceImports.end()
            || sourceAt == cData->m_standardDwgAppIdSources.end()
            || !sourceAt->second)
            return false;
        const auto& read = *readAt->second;
        const auto& classImport = classAt->second;
        if (!read.closed || !read.valid || read.generation != generation
            || !read.attempt || read.version != DRW::AC1024
            || !classImport.closed
            || classImport.result.state != dx_class_evidence::State::Joined
            || classImport.result.generation != generation
            || classImport.result.attempt != read.attempt
            || classImport.result.version != DRW::AC1024
            || classImport.codePage != read.codePage
            || classImport.codePagePresent != read.codePagePresent
            || classImport.codePageRecognized != read.codePageRecognized)
            return false;
        const auto eventAt = read.apps.find(handle);
        if (eventAt == read.apps.end())
            return false;
        const auto& event = eventAt->second;
        if (event.duplicate || event.handle != handle
            || event.ordinal >= read.appEvents || read.layers.count(handle) != 0u
            || std::string_view(event.name) != name
            || !event.source || !event.source->matches(handle, event.name)
            || !event.source->bound(DRW::AC1024, "UTF-16")
            || event.source->decodeIssues() != 0u)
            return false;
        const DRW_AppId* live = nullptr;
        std::size_t matchingNames = 0u;
        for (const DRW_AppId& candidate : cData->appIds) {
            if (asciiIdentifierEquals(candidate.name, name))
                ++matchingNames;
            if (candidate.handle != handle)
                continue;
            if (live != nullptr)
                return false;
            live = &candidate;
        }
        return live != nullptr && matchingNames == 1u && std::string_view(live->name) == name
            && live->hasUnchangedDwgSourceName()
            && live->hasBoundDwgNameProfile(DRW::AC1024, "UTF-16")
            && live->dwgNameDecodeIssues() == 0u
            && live->sameDwgNameSource(*sourceAt->second)
            && sourceAt->second->handle == handle
            && std::string_view(sourceAt->second->name) == name
            && sourceAt->second->dwgNameSource() == event.source;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedArchitecturalMaterialAppIdTargets() const noexcept {
    using namespace dx_ac1024_aerial_appid_wire::detail;
    if (!cData || !hasQualifiedMechanicalMaterialAppIdSource()) return false;
    try {
        const auto generation = cData->importGeneration;
        const auto readAt = cData->m_rasterDwgNameImports.find(generation);
        if (readAt == cData->m_rasterDwgNameImports.end() || !readAt->second
            || !readAt->second->closed || !readAt->second->valid
            || readAt->second->generation != generation
            || readAt->second->attempt != aerialMaterialAppIdClassAttempt()) return false;
        const auto& read = *readAt->second;
        const auto& members = m_dwgAerialMaterialAppIdControl.publication.m_controlHandles;
        if (members.empty() || members.size() > 256u
            || cData->appIds.size() != members.size() || read.apps.size() != members.size()) return false;
        std::unordered_map<std::uint32_t, const DRW_AppId*> liveByHandle;
        std::unordered_set<std::string> nameKeys;
        liveByHandle.reserve(members.size());
        nameKeys.reserve(members.size());
        std::size_t totalNameBytes = 0u;
        for (const auto& app : cData->appIds) {
            if (!app.handle || app.handle == DRW::NoHandle || app.name.empty()
                || app.name.size() > 1024u || app.name.size() > 65536u - totalNameBytes)
                return false;
            totalNameBytes += app.name.size();
            if (!liveByHandle.emplace(app.handle, &app).second
                || !nameKeys.insert(layoutSymbolKey(app.name)).second) return false;
        }
        for (const auto handle : members) {
            const auto event = read.apps.find(handle);
            const auto snapshot = cData->m_standardDwgAppIdSources.find({generation, handle});
            if (snapshot == cData->m_standardDwgAppIdSources.end() || !snapshot->second) return false;
            const std::string_view name = snapshot->second->name;
            if (name.empty()) return false;
            if (event == read.apps.end() || event->second.duplicate
                || event->second.handle != handle || event->second.ordinal >= read.appEvents
                || read.layers.count(handle) != 0u
                || event->second.name != name || !event->second.source
                || !event->second.source->matches(handle, event->second.name)
                || !event->second.source->bound(DRW::AC1024, "UTF-16")
                || event->second.source->decodeIssues() != 0u
                || snapshot == cData->m_standardDwgAppIdSources.end() || !snapshot->second
                || snapshot->second->handle != handle || snapshot->second->name != name
                || snapshot->second->parentHandle != 0x09u
                || snapshot->second->dwgNameSource() != event->second.source) return false;
            const auto liveAt = liveByHandle.find(handle);
            if (liveAt == liveByHandle.end()) return false;
            const auto* live = liveAt->second;
            if (live->name != name
                || live->parentHandle != 0x09u || !live->hasUnchangedDwgSourceName()
                || !live->hasBoundDwgNameProfile(DRW::AC1024, "UTF-16")
                || live->dwgNameDecodeIssues() != 0u
                || !live->sameDwgNameSource(*snapshot->second)
                || !standardDwgCommonEqual(*snapshot->second, *live, DRW::AC1024)) return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedDwgLayerStateAppId(
        std::uint32_t handle, std::string_view name) const noexcept {
    return cData != nullptr
        && hasCurrentDwgLayerControlSourceProof(*cData)
        && hasQualifiedDwgStandardAppIdSource(handle, name);
}

// Source consistency for the independently observed AC1024 graph shape. This
// does not qualify producer semantics, unrelated NOD targets or staged output.
