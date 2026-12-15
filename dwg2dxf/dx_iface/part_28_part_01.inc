
bool dx_data::getDwgDictionaryCloningSource(
        std::uint32_t dictionaryHandle,
        dx_dwgDictionaryCloningSource& observation) const noexcept {
    observation = {};
    if (dictionaryHandle == 0u || dictionaryHandle == DRW::NoHandle
        || sourceFormat != dx_source_format::DWG || importGeneration == 0u
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || sourceVersion != dwgReadOutcome.sourceVersion
        || m_standardDwgObjectCaptureFailed || m_standardDwgObjectPayloadFailed)
        return false;
    switch (sourceVersion) {
    case DRW::AC1012: case DRW::AC1014: case DRW::AC1015:
    case DRW::AC1018: case DRW::AC1021: case DRW::AC1024:
    case DRW::AC1027: case DRW::AC1032:
        break;
    default:
        return false;
    }
    const auto found = m_standardDwgObjectFrames.find(
        {importGeneration, dictionaryHandle});
    if (found == m_standardDwgObjectFrames.end())
        return false;
    const StandardDwgObjectFrame& frame = found->second;
    const auto* baseline = dynamic_cast<const DRW_Dictionary*>(
        frame.typedBaseline.get());
    const auto& publication = frame.publication;
    const auto& membership = frame.dictionaryMembership;
    if (frame.generation != importGeneration || frame.raw.m_version != sourceVersion
        || frame.raw.m_handle != dictionaryHandle
        || frame.raw.m_objectType != dwgObjType::DICTIONARY
        || frame.raw.m_isEntity || frame.raw.m_isCustomClass
        || !frame.publicationSeen || !frame.membershipSeen
        || !frame.sourceProfileBound || !frame.payloadMatched || frame.opaquePayload
        || baseline == nullptr || baseline->tType != DRW::DICTIONARY
        || baseline->handle != dictionaryHandle || !baseline->hasCompleteDwgEntries()
        || !publication.m_hasSourceLocation || publication.m_version != sourceVersion
        || publication.m_handle != dictionaryHandle || publication.m_isEntity
        || publication.m_isCustomClass || publication.m_resolvedType != dwgObjType::DICTIONARY
        || publication.m_encodedType != dwgObjType::DICTIONARY
        || publication.m_sourceOffset != frame.raw.m_objectOffset
        || (publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
            && publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || publication.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
        || !membership.m_complete || !membership.m_hasSourceLocation
        || membership.m_version != sourceVersion
        || membership.m_dictionaryHandle != dictionaryHandle
        || membership.m_sourceOffset != publication.m_sourceOffset
        || membership.m_sourceMapOrdinal != publication.m_sourceMapOrdinal
        || membership.m_sourceOffsetSpace != publication.m_sourceOffsetSpace)
        return false;
    const DRW_Dictionary* current = nullptr;
    if (hasNamedObjectDictionary && namedObjectDictionary.handle == dictionaryHandle)
        current = &namedObjectDictionary;
    for (const DRW_Dictionary& candidate : dictionaries) {
        if (candidate.handle != dictionaryHandle)
            continue;
        if (current != nullptr)
            return false;
        current = &candidate;
    }
    if (current == nullptr || current->tType != DRW::DICTIONARY)
        return false;
    const bool present = sourceVersion > DRW::AC1014;
    if (!present && baseline->cloning != 0)
        return false;
    observation.presence = present ? dx_dwgDictionaryCloningPresence::Present
                                   : dx_dwgDictionaryCloningPresence::Absent;
    observation.version = sourceVersion;
    if (present)
        observation.sourceValue = baseline->cloning;
    observation.currentValueMatchesBaseline = current->cloning == baseline->cloning
        && current->legacyDwgCloningAbsent() == baseline->legacyDwgCloningAbsent();
    return true;
}

bool dx_data::hasCompleteDwgDictionaryEntry(
        std::uint32_t dictionaryHandle, const char* entryName,
        std::uint32_t targetHandle) const noexcept {
    if (entryName == nullptr || entryName[0] == '\0'
        || dictionaryHandle == 0u || dictionaryHandle == DRW::NoHandle
        || targetHandle == 0u || targetHandle == DRW::NoHandle
        || sourceFormat != dx_source_format::DWG || importGeneration == 0u
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion == DRW::UNKNOWNV
        || sourceVersion != dwgReadOutcome.sourceVersion
        || m_standardDwgObjectCaptureFailed
        || m_standardDwgObjectPayloadFailed)
        return false;

    const auto found = m_standardDwgObjectFrames.find(
        {importGeneration, dictionaryHandle});
    if (found == m_standardDwgObjectFrames.end())
        return false;
    const StandardDwgObjectFrame& frame = found->second;
    if (frame.generation != importGeneration
        || frame.raw.m_version != dwgReadOutcome.sourceVersion
        || frame.raw.m_handle != dictionaryHandle
        || frame.raw.m_objectType != dwgObjType::DICTIONARY
        || !frame.publicationSeen || !frame.membershipSeen
        || !frame.sourceProfileBound || !frame.payloadMatched
        || !frame.typedBaseline
        || !frame.dictionaryMembership.m_complete
        || frame.dictionaryMembership.m_version
            != dwgReadOutcome.sourceVersion
        || frame.dictionaryMembership.m_dictionaryHandle != dictionaryHandle
        || !frame.dictionaryMembership.m_hasSourceLocation)
        return false;

    bool matched = false;
    for (const DRW_DwgDictionaryMembership::Entry& entry :
         frame.dictionaryMembership.m_entries) {
        if (entry.m_name != entryName)
            continue;
        if (matched || entry.m_handle != targetHandle)
            return false;
        matched = true;
    }
    return matched;
}

namespace {
bool matchesAc1018InlineText(dx_raster_wire::detail::Bits& body,
                             std::string_view text) noexcept {
    if (body.shortValue() != text.size() + 1u) return false;
    for (const char c : text)
        if (body.take(8u) != static_cast<unsigned char>(c)) return false;
    return body.take(8u) == 0u && body.good;
}

// ODA v5.4.1 §§20.1 and 20.4.44. Check the bounded AC1018 root/dictionary
// wire profiles independently of the typed parser and frame CRC.

bool matchesAc1018MinimalDictionaryWire(const DRW_UnsupportedObject& raw,
                                        std::uint32_t owner,
                                        std::uint32_t child,
                                        std::uint32_t wipeout = 0u,
                                        bool raster = false,
                                        std::string_view childName = "ACAD_GROUP") noexcept {
    using namespace dx_raster_wire::detail;
    if (raw.m_version != DRW::AC1018 || raw.m_objectType != dwgObjType::DICTIONARY
        || raw.m_handle == 0u || raw.m_rawBytes.empty()
        || raw.m_rawBytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    Bits body{raw.m_rawBytes.data(), 0u, total};
    if (body.shortValue() != dwgObjType::DICTIONARY) return false;
    const auto end = static_cast<std::uint32_t>(body.little(4u));
    if (!body.good || end > total || end <= body.pos) return false;
    body.end = end;
    const auto self = handle(body, 0u, 0u, true);
    if (!body.good || self.value != raw.m_handle || body.shortValue() != 0u
        || body.longValue() != 0u || body.take(1u) != 1u
        || body.longValue() != (child != 0u ? (wipeout != 0u ? 2u : 1u) : 0u)
        || body.shortValue() != 1u || body.take(8u) != 0u)
        return false;
    if (child != 0u && !matchesAc1018InlineText(body, childName)) return false;
    if (wipeout != 0u && (child == 0u || !matchesAc1018InlineText(
            body, raster ? "ACAD_IMAGE_VARS" : "ACAD_WIPEOUT_VARS")))
        return false;
    if (!body.good || body.pos != end) return false;
    Bits handles{raw.m_rawBytes.data(), end, total};
    const auto parent = handle(handles, 4u, raw.m_handle);
    if (!handles.good || parent.role != 4u || parent.value != owner) return false;
    if (child != 0u) {
        const auto item = handle(handles, 2u, raw.m_handle);
        if (!handles.good || item.role != 2u || item.value != child) return false;
    }
    if (wipeout != 0u) {
        const auto item = handle(handles, 2u, raw.m_handle);
        if (!handles.good || item.role != 2u || item.value != wipeout) return false;
    }
    const auto remaining = handles.end - handles.pos;
    return remaining < 8u && handles.take(remaining) == 0u && handles.good;
}

// ODA v5.4.1 §20.4.72 and the populated AC1018 source: one absolute
// hard-pointer member, no EED or reactors, a soft parent, and a physical
// canonical null XDictionary in the inline handle tail.
bool matchesAc1018SingleMemberGroupWire(const DRW_UnsupportedObject& raw,
                                       const DRW_Group& group) noexcept {
    using namespace dx_raster_wire::detail;
    if (raw.m_version != DRW::AC1018 || raw.m_objectType != dwgObjType::GROUP
        || raw.m_handle != group.handle || raw.m_handle == 0u
        || raw.m_bodyBitSize != 0u || raw.m_rawBytes.empty()
        || raw.m_rawBytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u
        || group.m_entityHandles.size() != 1u)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    Bits body{raw.m_rawBytes.data(), 0u, total};
    if (body.shortValue() != dwgObjType::GROUP) return false;
    const auto end = static_cast<std::uint32_t>(body.little(4u));
    if (!body.good || end > total || end <= body.pos) return false;
    body.end = end;
    const auto self = handle(body, 0u, 0u, true);
    if (!body.good || self.value != group.handle || body.shortValue() != 0u
        || body.longValue() != 0u || body.take(1u) != 0u
        || !matchesAc1018InlineText(body, group.m_description)
        || body.shortValue() != static_cast<std::uint32_t>(group.m_isUnnamed)
        || body.shortValue() != static_cast<std::uint32_t>(group.m_selectable)
        || body.longValue() != 1u || !body.good || body.pos != end)
        return false;
    Bits handles{raw.m_rawBytes.data(), end, total};
    const auto parent = handle(handles, DRW::DwgSoftPointer, group.handle);
    const auto xdict = handles.take(8u);
    const auto member = handle(handles, DRW::DwgHardPointer, group.handle);
    if (!handles.good || parent.role != DRW::DwgSoftPointer || parent.value != group.parentHandle
        || xdict != 0u || member.role != DRW::DwgHardPointer
        || member.value != group.m_entityHandles.front())
        return false;
    const auto remaining = handles.end - handles.pos;
    return remaining < 8u && handles.take(remaining) == 0u && handles.good;
}

// R2004 has an inline RL pre-handle bit boundary and BS class type; unlike
// R2010+ it has neither a handle-size prefix nor a detached string marker.
bool matchesAc1018DirectWipeoutWire(const DRW_UnsupportedObject& raw,
                                    std::uint32_t parent,
                                    std::uint16_t frame) noexcept {
    using namespace dx_raster_wire::detail;
    if (raw.m_version != DRW::AC1018 || raw.m_objectType < 500
        || frame > 1u || raw.m_handle == 0u || raw.m_bodyBitSize != 0u || raw.m_rawBytes.empty()
        || raw.m_rawBytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    Bits body{raw.m_rawBytes.data(), 0u, total};
    if (body.shortValue() != static_cast<std::uint32_t>(raw.m_objectType)) return false;
    const auto end = static_cast<std::uint32_t>(body.little(4u));
    if (!body.good || end > total || end <= body.pos) return false;
    body.end = end;
    const auto self = handle(body, 0u, 0u, true);
    if (!body.good || self.value != raw.m_handle || body.shortValue() != 0u
        || body.longValue() != 1u || body.take(1u) != 1u)
        return false;
    const auto frameStart = body.pos;
    if (body.shortValue() != frame || !body.good || body.pos != end
        || (frame == 1u && body.pos - frameStart != 10u))
        return false;
    Bits handles{raw.m_rawBytes.data(), end, total};
    const auto owner = handle(handles, 4u, raw.m_handle);
    const auto reactor = handle(handles, 4u, raw.m_handle);
    if (!handles.good || owner.role != 4u || reactor.role != 4u
        || owner.value != parent || reactor.value != parent) return false;
    const auto remaining = handles.end - handles.pos;
    return remaining < 8u && handles.take(remaining) == 0u && handles.good;
}

// ODA v5.4.1 20.4.91 and the AC1018 producer witness: inline 2004 object
// boundary and exact 0/{0,1}/1/3 scalar profiles, with distinct owner/reactor roles.
bool matchesAc1018DirectRasterWire(const DRW_UnsupportedObject& raw,
                                   std::uint32_t parent, std::int32_t frame) noexcept {
    using namespace dx_raster_wire::detail;
    if ((frame != 0 && frame != 1) || raw.m_version != DRW::AC1018 || raw.m_objectType < 500
        || raw.m_handle == 0u || raw.m_bodyBitSize != 0u || raw.m_rawBytes.empty()
        || raw.m_rawBytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    Bits body{raw.m_rawBytes.data(), 0u, total};
    if (body.shortValue() != static_cast<std::uint32_t>(raw.m_objectType)) return false;
    const auto end = static_cast<std::uint32_t>(body.little(4u));
    if (!body.good || end > total || end <= body.pos) return false;
    body.end = end;
    const auto self = handle(body, 0u, 0u, true);
    if (!body.good || self.value != raw.m_handle || body.shortValue() != 0u
        || body.longValue() != 1u || body.take(1u) != 1u
        || body.longValue() != 0u) return false;
    const auto frameStart = body.pos;
    if (body.shortValue() != static_cast<std::uint32_t>(frame)
        || (frame == 1 && body.pos - frameStart != 10u)
        || body.shortValue() != 1u || body.shortValue() != 3u
        || !body.good || body.pos != end) return false;
    Bits handles{raw.m_rawBytes.data(), end, total};
    const auto owner = handle(handles, 4u, raw.m_handle);
    const auto reactor = handle(handles, 4u, raw.m_handle);
    if (!handles.good || owner.role != 4u || reactor.role != 4u
        || owner.value != parent || reactor.value != parent) return false;
    const auto remaining = handles.end - handles.pos;
    return remaining < 8u && handles.take(remaining) == 0u && handles.good;
}
}

bool dx_data::hasAc1018MinimalRootGroupSource(std::uint32_t requested) const noexcept {
    if (sourceFormat != dx_source_format::DWG || sourceVersion != DRW::AC1018
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion != sourceVersion || importGeneration == 0u
        || m_standardDwgObjectCaptureFailed || m_standardDwgObjectPayloadFailed
        || !hasNamedObjectDictionary)
        return false;
    const auto headerRoot = headerC.dwgNamedObjectDictionaryReference();
    const auto root = namedObjectDictionary.handle;
    if (!headerRoot || !DRW_Header::isUsableDwgNamedObjectDictionaryReference(*headerRoot)
        || headerRoot->ref64 != root || root == 0u || root == DRW::NoHandle) {
        return false;
    }
    const auto rootFrame = m_standardDwgObjectFrames.find({importGeneration, root});
    if (rootFrame == m_standardDwgObjectFrames.end()) return false;
    const auto* rootModel = dynamic_cast<const DRW_Dictionary*>(rootFrame->second.typedBaseline.get());
    if (!rootModel || rootModel->parentHandle != 0u || rootModel->m_entries.size() != 1u
        || rootModel->m_entries[0].m_name != "ACAD_GROUP") return false;
    const auto child = rootModel->m_entries[0].m_handle;
    if (child == 0u || child == DRW::NoHandle || child == root) return false;
    const auto childFrame = m_standardDwgObjectFrames.find({importGeneration, child});
    if (childFrame == m_standardDwgObjectFrames.end()) return false;
    const auto* childModel = dynamic_cast<const DRW_Dictionary*>(childFrame->second.typedBaseline.get());
    if (!childModel || childModel->parentHandle != root || childModel->m_entries.size() > 1u)
        return false;
    const auto* entry = childModel->m_entries.empty() ? nullptr : &childModel->m_entries.front();
    if (requested != root && requested != child && (!entry || requested != entry->m_handle))
        return false;
    const auto valid = [this](const StandardDwgObjectFrame& frame, std::uint32_t handleValue) {
        return frame.generation == importGeneration && frame.raw.m_handle == handleValue
            && frame.publicationSeen && frame.membershipSeen && frame.sourceProfileBound
            && frame.payloadMatched && !frame.opaquePayload && frame.hasNoObservedTextDecodeIssues();
    };
    const auto validDictionary = [&valid](const StandardDwgObjectFrame& frame,
                                         std::uint32_t handleValue) {
        const auto& membership = frame.dictionaryMembership;
        return valid(frame, handleValue) && membership.m_complete
            && membership.m_version == DRW::AC1018
            && membership.m_dictionaryHandle == handleValue && membership.m_hasSourceLocation;
    };
    if (!validDictionary(rootFrame->second, root) || !validDictionary(childFrame->second, child)
        || !matchesAc1018MinimalDictionaryWire(rootFrame->second.raw, 0u, child))
        return false;
    if (!entry)
        return matchesAc1018MinimalDictionaryWire(childFrame->second.raw, root, 0u);

    const auto groupHandle = entry->m_handle;
    if (entry->m_name.empty() || groupHandle == 0u || groupHandle == DRW::NoHandle
        || groupHandle == root || groupHandle == child)
        return false;
    const auto found = m_standardDwgObjectFrames.find({importGeneration, groupHandle});
    if (found == m_standardDwgObjectFrames.end()) return false;
    const auto* group = dynamic_cast<const DRW_Group*>(found->second.typedBaseline.get());
    if (!group || group->m_entityHandles.size() != 1u) return false;
    const auto target = group->m_entityHandles.front();
    if (target == 0u || target == DRW::NoHandle || target == root || target == child || target == groupHandle)
        return false;
    const auto& membership = found->second.groupMembership;
    return group->parentHandle == child && group->name == entry->m_name
        && valid(found->second, groupHandle) && membership.m_complete
        && membership.m_version == DRW::AC1018 && membership.m_groupHandle == groupHandle
        && membership.m_hasSourceLocation
        && matchesAc1018MinimalDictionaryWire(childFrame->second.raw, root, groupHandle,
                                              0u, false, entry->m_name)
        && matchesAc1018SingleMemberGroupWire(found->second.raw, *group);
}

bool dx_data::hasAc1018WipeoutRootGroupSource(std::uint32_t requested) const noexcept {
    try {
    if (sourceFormat != dx_source_format::DWG || sourceVersion != DRW::AC1018
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion != sourceVersion || importGeneration == 0u
        || m_standardDwgObjectCaptureFailed || m_standardDwgObjectPayloadFailed
        || wipeoutVariablesCaptureFailed || !hasNamedObjectDictionary
        || !dwgClassCoverage.m_complete
        || dwgClassCoverage.m_status != DRW_DwgClassCoverageStatus::FinalizedComplete)
        return false;
    const auto headerRoot = headerC.dwgNamedObjectDictionaryReference();
    const auto root = namedObjectDictionary.handle;
    if (!headerRoot || !DRW_Header::isUsableDwgNamedObjectDictionaryReference(*headerRoot)
        || headerRoot->ref64 != root || root == 0u || root == DRW::NoHandle)
        return false;
    const auto rootFrame = m_standardDwgObjectFrames.find({importGeneration, root});
    if (rootFrame == m_standardDwgObjectFrames.end()) return false;
    const auto* rootModel = dynamic_cast<const DRW_Dictionary*>(rootFrame->second.typedBaseline.get());
    if (!rootModel || rootModel->parentHandle != 0u || rootModel->m_entries.size() != 2u
        || rootModel->m_entries[0].m_name != "ACAD_GROUP"
        || rootModel->m_entries[1].m_name != "ACAD_WIPEOUT_VARS") return false;
    const auto child = rootModel->m_entries[0].m_handle;
    const auto wipeout = rootModel->m_entries[1].m_handle;
    if (child == 0u || child == DRW::NoHandle || wipeout == 0u || wipeout == DRW::NoHandle
        || child == root || wipeout == root || child == wipeout
        || (requested != root && requested != child)) return false;
    if (!hasCompleteOpaqueDwgSourceCapture() || !hasUnchangedDwgClassEvidence()) return false;
    const auto childFrame = m_standardDwgObjectFrames.find({importGeneration, child});
    const auto raw = m_opaqueDwgSourceFrames.find({importGeneration, wipeout});
    const auto typed = dwgWipeoutVariables.find({importGeneration, wipeout});
    if (childFrame == m_standardDwgObjectFrames.end() || raw == m_opaqueDwgSourceFrames.end()
        || typed == dwgWipeoutVariables.end()) return false;
    const auto* childModel = dynamic_cast<const DRW_Dictionary*>(childFrame->second.typedBaseline.get());
    const auto valid = [this](const StandardDwgObjectFrame& frame, std::uint32_t value) {
        return frame.generation == importGeneration && frame.raw.m_handle == value
            && frame.publicationSeen && frame.membershipSeen && frame.sourceProfileBound
            && frame.payloadMatched && !frame.opaquePayload && frame.hasNoObservedTextDecodeIssues()
            && frame.dictionaryMembership.m_complete && frame.dictionaryMembership.m_version == DRW::AC1018
            && frame.dictionaryMembership.m_dictionaryHandle == value
            && frame.dictionaryMembership.m_hasSourceLocation;
    };
    const auto& variables = typed->second;
    const auto& wire = raw->second;
    const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
    for (const auto& entry : dwgClassCoverage.m_entries) {
        if (!sameAsciiName(entry.m_className, "AcDbWipeoutVariables")
            && !sameAsciiName(entry.m_recordName, "WIPEOUTVARIABLES")) continue;
        if (sourceClass) return false;
        sourceClass = &entry;
    }
    DRW_Class canonical;
    if (!sourceClass || sourceClass->m_state != DRW_DwgClassCoverageState::Published
        || sourceClass->m_reason != DRW_DwgClassCoverageReason::None
        || sourceClass->m_instanceCount != 1 || sourceClass->m_wasAProxyFlag != 0
        || sourceClass->m_entityFlag != 0 || sourceClass->m_classNumber != wire.m_objectType
        || !dxfRW::dxfClassForRecordName("WIPEOUTVARIABLES", canonical)
        || !sameAsciiName(sourceClass->m_className, canonical.className)
        || !sameAsciiName(sourceClass->m_recordName, "WIPEOUTVARIABLES")
        || !sameAsciiName(sourceClass->m_appName, canonical.appName)
        || !sameAsciiName(wire.m_className, sourceClass->m_className)
        || !sameAsciiName(wire.m_recordName, sourceClass->m_recordName)
        || !sameAsciiName(wire.m_classAppName, sourceClass->m_appName)
        || wire.m_classProxyFlag != sourceClass->m_proxyFlag
        || wire.m_classWasProxy != (sourceClass->m_wasAProxyFlag != 0)
        || wire.m_classEntityFlagRaw != sourceClass->m_entityFlagRaw
        || wire.m_classDwgVersion != sourceClass->m_dwgVersion
        || wire.m_classMaintenanceVersion != sourceClass->m_maintenanceVersion
        || wire.m_classUnknown1 != sourceClass->m_unknown1
        || wire.m_classUnknown2 != sourceClass->m_unknown2
        || m_opaqueDwgSourceFrameIdentities.count({importGeneration, wipeout}) != 1u)
        return false;
    std::size_t frameCount = 0u;
    for (const auto& frame : m_opaqueDwgSourceFrames)
        if (frame.first.first == importGeneration
            && sameAsciiName(frame.second.m_className, sourceClass->m_className)
            && sameAsciiName(frame.second.m_recordName, sourceClass->m_recordName))
            ++frameCount;
    if (frameCount != 1u) return false;
    return childModel && childModel->parentHandle == root && childModel->m_entries.empty()
        && valid(rootFrame->second, root) && valid(childFrame->second, child)
        && variables.handle == wipeout && variables.parentHandle == root
        && variables.m_displayFrame <= 1u && variables.reactorCount() == 1
        && variables.reactorHandles.size() == 1u && variables.reactorHandles.front() == root
        && variables.extensionDictionaryFlag() == 1u && variables.xDictHandle == 0u
        && !variables.hasDataStorageBinaryData() && variables.extData.empty() && variables.appData.empty()
        && wire.m_handle == wipeout && wire.m_isCustomClass && !wire.m_isEntity
        && wire.m_hasClassDefinition && !wire.m_hasDataStorage
        && wire.m_commonLinkEvidence == DRW_DwgCommonLinkEvidence::Unknown
        && sameAsciiName(wire.m_className, "AcDbWipeoutVariables")
        && sameAsciiName(wire.m_recordName, "WIPEOUTVARIABLES")
        && matchesAc1018MinimalDictionaryWire(rootFrame->second.raw, 0u, child, wipeout)
        && matchesAc1018MinimalDictionaryWire(childFrame->second.raw, root, 0u)
        && matchesAc1018DirectWipeoutWire(wire, root, variables.m_displayFrame);
    } catch (...) {
        return false;
    }
}

bool dx_data::hasAc1018RasterRootGroupSource(std::uint32_t requested) const noexcept {
    try {
    if (sourceFormat != dx_source_format::DWG || sourceVersion != DRW::AC1018
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion != sourceVersion || importGeneration == 0u
        || m_standardDwgObjectCaptureFailed || m_standardDwgObjectPayloadFailed
        || rasterVariablesCaptureFailed || !hasNamedObjectDictionary
        || !dwgClassCoverage.m_complete
        || dwgClassCoverage.m_status != DRW_DwgClassCoverageStatus::FinalizedComplete)
        return false;
    const auto headerRoot = headerC.dwgNamedObjectDictionaryReference();
    const auto root = namedObjectDictionary.handle;
    if (!headerRoot || !DRW_Header::isUsableDwgNamedObjectDictionaryReference(*headerRoot)
        || headerRoot->ref64 != root || root == 0u || root == DRW::NoHandle)
        return false;
    const auto rootFrame = m_standardDwgObjectFrames.find({importGeneration, root});
    if (rootFrame == m_standardDwgObjectFrames.end()) return false;
    const auto* rootModel = dynamic_cast<const DRW_Dictionary*>(rootFrame->second.typedBaseline.get());
    if (!rootModel || rootModel->parentHandle != 0u || rootModel->m_entries.size() != 2u
        || rootModel->m_entries[0].m_name != "ACAD_GROUP"
        || rootModel->m_entries[1].m_name != "ACAD_IMAGE_VARS") return false;
    const auto child = rootModel->m_entries[0].m_handle;
    const auto raster = rootModel->m_entries[1].m_handle;
    if (child == 0u || child == DRW::NoHandle || raster == 0u || raster == DRW::NoHandle
        || child == root || raster == root || child == raster
        || (requested != root && requested != child)) return false;
    if (!hasCompleteOpaqueDwgSourceCapture() || !hasUnchangedDwgClassEvidence()) return false;
    const auto childFrame = m_standardDwgObjectFrames.find({importGeneration, child});
    const auto raw = m_opaqueDwgSourceFrames.find({importGeneration, raster});
    const auto typed = dwgRasterVariables.find({importGeneration, raster});
    if (childFrame == m_standardDwgObjectFrames.end() || raw == m_opaqueDwgSourceFrames.end()
        || typed == dwgRasterVariables.end()) return false;
    const auto* childModel = dynamic_cast<const DRW_Dictionary*>(childFrame->second.typedBaseline.get());
    const auto valid = [this](const StandardDwgObjectFrame& frame, std::uint32_t value) {
        return frame.generation == importGeneration && frame.raw.m_handle == value
            && frame.publicationSeen && frame.membershipSeen && frame.sourceProfileBound
            && frame.payloadMatched && !frame.opaquePayload && frame.hasNoObservedTextDecodeIssues()
            && frame.dictionaryMembership.m_complete && frame.dictionaryMembership.m_version == DRW::AC1018
            && frame.dictionaryMembership.m_dictionaryHandle == value
            && frame.dictionaryMembership.m_hasSourceLocation;
    };
    const auto& variables = typed->second;
    const auto& wire = raw->second;
    const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
    for (const auto& entry : dwgClassCoverage.m_entries) {
        if (!sameAsciiName(entry.m_className, "AcDbRasterVariables")
            && !sameAsciiName(entry.m_recordName, "RASTERVARIABLES")) continue;
        if (sourceClass) return false;
        sourceClass = &entry;
    }
    DRW_Class canonical;
    if (!sourceClass || sourceClass->m_state != DRW_DwgClassCoverageState::Published
        || sourceClass->m_reason != DRW_DwgClassCoverageReason::None
        || sourceClass->m_instanceCount != 1 || sourceClass->m_wasAProxyFlag != 0
        || sourceClass->m_entityFlag != 0 || sourceClass->m_classNumber != wire.m_objectType
        || !dxfRW::dxfClassForRecordName("RASTERVARIABLES", canonical)
        || !sameAsciiName(sourceClass->m_className, canonical.className)
        || !sameAsciiName(sourceClass->m_recordName, "RASTERVARIABLES")
        || !sameAsciiName(sourceClass->m_appName, canonical.appName)
        || !sameAsciiName(wire.m_className, sourceClass->m_className)
        || !sameAsciiName(wire.m_recordName, sourceClass->m_recordName)
        || !sameAsciiName(wire.m_classAppName, sourceClass->m_appName)
        || wire.m_classProxyFlag != sourceClass->m_proxyFlag
        || wire.m_classWasProxy != (sourceClass->m_wasAProxyFlag != 0)
        || wire.m_classEntityFlagRaw != sourceClass->m_entityFlagRaw
        || wire.m_classDwgVersion != sourceClass->m_dwgVersion
        || wire.m_classMaintenanceVersion != sourceClass->m_maintenanceVersion
        || wire.m_classUnknown1 != sourceClass->m_unknown1
        || wire.m_classUnknown2 != sourceClass->m_unknown2
        || m_opaqueDwgSourceFrameIdentities.count({importGeneration, raster}) != 1u)
        return false;
    std::size_t frameCount = 0u;
    for (const auto& frame : m_opaqueDwgSourceFrames)
        if (frame.first.first == importGeneration
            && sameAsciiName(frame.second.m_className, sourceClass->m_className)
            && sameAsciiName(frame.second.m_recordName, sourceClass->m_recordName))
            ++frameCount;
    if (frameCount != 1u) return false;
    return childModel && childModel->parentHandle == root && childModel->m_entries.empty()
        && valid(rootFrame->second, root) && valid(childFrame->second, child)
        && variables.handle == raster && variables.parentHandle == root
        && variables.m_classVersion == 0 && (variables.m_imageFrame == 0 || variables.m_imageFrame == 1)
        && variables.m_imageQuality == 1 && variables.m_units == 3 && variables.reactorCount() == 1
        && variables.reactorHandles.size() == 1u && variables.reactorHandles.front() == root
        && variables.extensionDictionaryFlag() == 1u && variables.xDictHandle == 0u
        && !variables.hasDataStorageBinaryData() && variables.extData.empty() && variables.appData.empty()
        && wire.m_handle == raster && wire.m_isCustomClass && !wire.m_isEntity
        && wire.m_hasClassDefinition && !wire.m_hasDataStorage
        && wire.m_commonLinkEvidence == DRW_DwgCommonLinkEvidence::Unknown
        && sameAsciiName(wire.m_className, "AcDbRasterVariables")
        && sameAsciiName(wire.m_recordName, "RASTERVARIABLES")
        && matchesAc1018MinimalDictionaryWire(rootFrame->second.raw, 0u, child, raster, true)
        && matchesAc1018MinimalDictionaryWire(childFrame->second.raw, root, 0u)
        && matchesAc1018DirectRasterWire(wire, root, variables.m_imageFrame);
    } catch (...) {
        return false;
    }
}

bool dx_data::getCompleteDwgDictionaryOwner(
        std::uint32_t dictionaryHandle,
        std::uint32_t& ownerHandle) const noexcept {
    ownerHandle = DRW::NoHandle;
    if (dictionaryHandle == 0u || dictionaryHandle == DRW::NoHandle
        || sourceFormat != dx_source_format::DWG || importGeneration == 0u
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion == DRW::UNKNOWNV
        || sourceVersion != dwgReadOutcome.sourceVersion
        || m_standardDwgObjectCaptureFailed
        || m_standardDwgObjectPayloadFailed)
        return false;

    const auto found = m_standardDwgObjectFrames.find(
        {importGeneration, dictionaryHandle});
    if (found == m_standardDwgObjectFrames.end())
        return false;
    const StandardDwgObjectFrame& frame = found->second;
    const auto* dictionary = frame.typedBaseline
        ? dynamic_cast<const DRW_Dictionary*>(frame.typedBaseline.get())
        : nullptr;
    if (frame.generation != importGeneration
        || frame.raw.m_version != dwgReadOutcome.sourceVersion
        || frame.raw.m_handle != dictionaryHandle
        || frame.raw.m_objectType != dwgObjType::DICTIONARY
        || !frame.publicationSeen || !frame.membershipSeen
        || !frame.sourceProfileBound || !frame.payloadMatched
        || dictionary == nullptr || dictionary->handle != dictionaryHandle
        || ((!drwDwgCommonLinkEvidenceValidated(frame.publication.m_commonLinkEvidence)
             || dictionary->parentHandle != frame.publication.m_parentHandle)
            && !(frame.raw.m_commonLinkEvidence == DRW_DwgCommonLinkEvidence::Unknown
                 && frame.publication.m_commonLinkEvidence == DRW_DwgCommonLinkEvidence::Unknown
                 && (hasAc1018MinimalRootGroupSource(dictionaryHandle)
                     || hasAc1018WipeoutRootGroupSource(dictionaryHandle)
                     || hasAc1018RasterRootGroupSource(dictionaryHandle))))
        || !frame.dictionaryMembership.m_complete
        || frame.dictionaryMembership.m_version
            != dwgReadOutcome.sourceVersion
        || frame.dictionaryMembership.m_dictionaryHandle != dictionaryHandle
        || !frame.dictionaryMembership.m_hasSourceLocation)
        return false;
    ownerHandle = dictionary->parentHandle;
    return true;
}

// Narrow AC1024 model-space LINE source profiles: one ODA-produced and one
// locally generated. Only selected one-byte handle values vary; full body
// boundaries and handle roles are checked below.
bool dwgNativeAc1024SelectedBlockBody(
        const DwgVerifiedLineLayerRead::BlockWitness& source,
        const DRW_Block_Record& record, const DRW_DwgFramePublication& control) {
    using dx_raster_wire::detail::Bits;
    constexpr std::array<std::uint8_t, 10> expectedControl{{
        0x0c,0x00,0x42,0x6b,0x10,0x0c,0x45,0xcc,0x46,0xc0}};
    constexpr std::array<std::uint8_t, 14> generatedControl{{
        0x0c,0x00,0x40,0x69,0x00,0x00,0x00,0x00,0x40,0x30,0x31,0x17,0x31,0x18}};
    constexpr std::array<std::uint8_t, 49> generatedRecord{{
        0x0c,0x40,0x45,0xe9,0x01,0x01,0xa8,0x02,0x80,0x08,0x61,0x50,0x02,
        0x68,0x03,0x78,0x03,0x20,0x03,0x28,0x03,0x60,0x02,0xf8,0x02,0x98,
        0x03,0x80,0x03,0x08,0x03,0x18,0x03,0x28,0x05,0x67,0x00,0x50,0x40,
        0x4c,0x14,0x0c,0x46,0xcc,0x4d,0x8c,0x47,0x14,0x00}};
    constexpr std::array<std::uint8_t, 49> expectedRecord{{
        0x0c,0x40,0x45,0xeb,0x01,0x01,0xa8,0x02,0xa0,0x08,0x61,0x50,0x02,
        0x68,0x03,0x78,0x03,0x20,0x03,0x28,0x03,0x60,0x02,0xf8,0x02,0x98,
        0x03,0x80,0x03,0x08,0x03,0x18,0x03,0x28,0x05,0x67,0x00,0x50,0x42,
        0x54,0x0c,0x46,0x0c,0x4b,0xcc,0x46,0x54,0x46,0x80}};
    const auto matches = [](const auto& actual, const auto& expected, const auto& variable) {
        for (std::size_t bit=0u; bit<actual.size()*8u; ++bit) {
            bool ignored=false;
            for (const auto& range:variable) if (bit>=range.first && bit<range.second) ignored=true;
            if (!ignored && ((actual[bit/8u]^expected[bit/8u]) & (0x80u>>(bit%8u)))) return false;
        }
        return true;
    };
    constexpr std::array<std::pair<std::size_t,std::size_t>,3> controlValues{{
        {18u,26u},{50u,58u},{66u,74u}}};
    constexpr std::array<std::pair<std::size_t,std::size_t>,6> recordValues{{
        {18u,26u},{306u,314u},{330u,338u},{346u,354u},{362u,370u},{378u,386u}}};
    constexpr std::array<std::pair<std::size_t,std::size_t>,3> generatedControlValues{{
        {18u,26u},{88u,96u},{104u,112u}}};
    constexpr std::array<std::pair<std::size_t,std::size_t>,5> generatedRecordValues{{
        {18u,26u},{306u,314u},{338u,346u},{354u,362u},{370u,378u}}};
    if (!source.present || (source.generated
            ? (!matches(source.generatedControlBody,generatedControl,generatedControlValues)
                || !matches(source.recordBody,generatedRecord,generatedRecordValues))
            : (!matches(source.controlBody,expectedControl,controlValues)
                || !matches(source.recordBody,expectedRecord,recordValues)))
        || !source.control.m_hasSourceLocation || !source.record.m_hasSourceLocation
        || !source.block.m_hasSourceLocation || !source.line.m_hasSourceLocation
        || !source.endBlock.m_hasSourceLocation || source.control.m_handle != control.m_handle
        || source.control.m_sourceOffset != control.m_sourceOffset
        || source.control.m_sourceMapOrdinal != control.m_sourceMapOrdinal
        || source.control.m_sourceOffsetSpace != control.m_sourceOffsetSpace
        || source.record.m_handle != record.handle || record.parentHandle != control.m_handle
        || control.m_controlHandles.size()!=2u || control.m_controlHandles[0]!=record.handle
        || control.m_controlHandles[1]!=source.paperRecord || !source.paperRecord
        || record.name!="*Model_Space" || record.flags!=64 || record.xrefUnloaded
        || record.xrefIndex!=-1 || record.insUnits!=0 || record.canExplode != !source.generated
        || record.blockScaling!=0 || record.basePoint.x!=0.0 || record.basePoint.y!=0.0
        || record.basePoint.z!=0.0 || !record.xrefPath.empty() || !record.description.empty()
        || !record.previewData.empty() || record.insertCount!=0u || !record.insertHandles.empty()
        || record.xrefBlockHandle.ref || record.reactorCount()!=0 || !record.reactorHandles.empty()
        || record.extensionDictionaryFlag()!=(source.generated ? 0u : 1u) || record.xDictHandle
        || record.hasDataStorageBinaryData() || !record.extData.empty() || !record.appData.empty())
        return false;
    const auto token = [](Bits& bits, std::uint8_t role, std::uint8_t size, std::uint32_t expected) {
        const auto value=dx_raster_wire::detail::handle(bits,role,0u);
        return bits.good && value.role==role && value.length==size && value.value==expected;
    };
    const auto* controlBytes = source.generated ? source.generatedControlBody.data() : source.controlBody.data();
    Bits controlPrefix{controlBytes,0u,source.generated ? 64u : 34u};
    if (controlPrefix.take(2u)!=0u || controlPrefix.take(8u)!=48u
        || !token(controlPrefix,0u,1u,control.m_handle)) return false;
    Bits recordPrefix{source.recordBody.data(),0u,298u};
    if (recordPrefix.take(2u)!=0u || recordPrefix.take(8u)!=49u
        || !token(recordPrefix,0u,1u,record.handle)) return false;
    Bits controls{controlBytes,source.generated ? 64u : 34u,source.generated ? 112u : 80u};
    if (!token(controls,DRW::DwgSoftPointer,0u,0u)
        || (source.generated && !token(controls,DRW::DwgHardOwnership,0u,0u))
        || !token(controls,DRW::DwgHardOwnership,1u,record.handle)
        || !token(controls,DRW::DwgHardOwnership,1u,source.paperRecord)
        || (!source.generated && controls.take(6u)!=0u) || !controls.good || controls.pos!=controls.end) return false;
    Bits refs{source.recordBody.data(),298u,392u};
    if (!token(refs,DRW::DwgSoftPointer,1u,control.m_handle)
        || (source.generated && !token(refs,DRW::DwgHardOwnership,0u,0u))
        || !token(refs,DRW::DwgHardPointer,0u,0u)
        || !token(refs,DRW::DwgHardOwnership,1u,source.block.m_handle)
        || !token(refs,DRW::DwgHardOwnership,1u,source.line.m_handle)
        || !token(refs,DRW::DwgHardOwnership,1u,source.endBlock.m_handle)
        || !token(refs,DRW::DwgHardPointer,source.generated ? 0u : 1u,record.layoutHandle)
        || refs.take(6u)!=0u || !refs.good || refs.pos!=refs.end) return false;
    DRW_DwgBlockReachability reach;
    reach.m_version=DRW::AC1024; reach.m_complete=true; reach.m_blockRecord=source.record;
    reach.m_block=source.block; reach.m_endBlock=source.endBlock;
    reach.m_entities.push_back(source.line);
    return record.matchesDwgBlockReachability(reach);
}

bool dx_data::hasCompleteDwgBlockRecordControlMembership() const noexcept {
    const DRW_DwgFramePublication& control =
        m_dwgBlockControlPublication;
    if (sourceFormat != dx_source_format::DWG || importGeneration == 0u
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion == DRW::UNKNOWNV
        || sourceVersion != dwgReadOutcome.sourceVersion
        || m_dwgBlockControlCaptureFailed
        || !m_dwgBlockControlPublicationSeen
        || m_dwgBlockControlGeneration != importGeneration
        || basicTableCaptureFailed
        || control.m_handle == 0u || control.m_handle == DRW::NoHandle
        || control.m_version != dwgReadOutcome.sourceVersion
        || control.m_encodedType != DRW::DwgBlockControlObjectType
        || control.m_resolvedType != DRW::DwgBlockControlObjectType
        || control.m_recordName != "BLOCK_CONTROL"
        || control.m_carrier != DRW_DwgFramePublication::Carrier::Control
        || control.m_isEntity || control.m_isCustomClass
        || control.m_classStreamOrdinal.has_value()
        || !control.m_className.empty()
        || control.m_commonLinkEvidence
            != DRW_DwgCommonLinkEvidence::NotApplicable
        || !control.m_hasSourceLocation
        || (control.m_sourceOffsetSpace
                != DRW_DwgFrameOffsetSpace::PhysicalFile
            && control.m_sourceOffsetSpace
                != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || control.m_controlHandles.size() > kMaxAdapterBasicTableRecords
        || blockRecords.size() != control.m_controlHandles.size()
        || blockRecords.size() > kMaxAdapterBasicTableRecords)
        return false;

    try {
        std::unordered_set<std::uint32_t> declaredHandles;
        declaredHandles.reserve(control.m_controlHandles.size());
        for (std::uint32_t handle : control.m_controlHandles) {
            if (handle == 0u || handle == DRW::NoHandle
                || !declaredHandles.insert(handle).second)
                return false;
        }
        for (const DRW_Block_Record& record : blockRecords) {
            if (record.handle == 0u || record.handle == DRW::NoHandle
                || record.tType != DRW::BLOCK_RECORD
                || record.parentHandle != control.m_handle
                || declaredHandles.erase(record.handle) != 1u)
                return false;
        }
        if (!declaredHandles.empty()) return false;
        // A reader-issued native LINE/model-space candidate has stronger
        // evidence available. Revalidate it against current models; profiles
        // without that optional witness retain their previous behavior.
        if (m_ac1024BlockWitnessRequired) {
            if (!m_ac1024LineLayerReadToken
                || m_ac1024BlockWitnessReadToken != m_ac1024LineLayerReadToken
                || !m_ac1024LineLayerReadToken->blockWitness().present
                || !dwgReadOutcome.firstLineLayerSourceVerified
                || m_ac1024BlockWitnessOwner != this
                || m_ac1024BlockWitnessGeneration != importGeneration) return false;
            const auto& witness=m_ac1024LineLayerReadToken->blockWitness();
            const DRW_Block_Record* model=nullptr;
            for (const auto& record:blockRecords) if (record.handle==witness.record.m_handle) {
                if (model) return false;
                model=&record;
            }
            if (!model || !dwgNativeAc1024SelectedBlockBody(witness,*model,control)) return false;
            unsigned lines=0u;
            const auto inspect = [&](const dx_ifaceBlock* block) {
                if (!block) return true;
                for (const auto* entity:block->ent) if (entity && entity->handle==witness.line.m_handle) {
                    const auto* line=dynamic_cast<const DRW_Line*>(entity);
                    if (++lines!=1u || !line || line->eType!=DRW::LINE
                        || line->space!=DRW::ModelSpace || line->parentHandle!=DRW::NoHandle)
                        return false;
                }
                return true;
            };
            if (!inspect(mBlock)) return false;
            for (const auto* block:blocks) if (!inspect(block)) return false;
            if (lines!=1u) return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_data::hasCompleteDwgLineTypeControlMembership() const noexcept {
    const DRW_DwgFramePublication& control = m_dwgLtypeControlPublication;
    if (sourceFormat != dx_source_format::DWG || importGeneration == 0u
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion == DRW::UNKNOWNV
        || sourceVersion != dwgReadOutcome.sourceVersion
        || m_dwgLtypeControlCaptureFailed
        || !m_dwgLtypeControlPublicationSeen
        || m_dwgLtypeControlGeneration != importGeneration
        || basicTableCaptureFailed
        || control.m_handle == 0u || control.m_handle == DRW::NoHandle
        || control.m_version != dwgReadOutcome.sourceVersion
        || control.m_encodedType != DRW::DwgLTypeControlObjectType
        || control.m_resolvedType != DRW::DwgLTypeControlObjectType
        || control.m_recordName != "LTYPE_CONTROL"
        || control.m_carrier != DRW_DwgFramePublication::Carrier::Control
        || control.m_isEntity || control.m_isCustomClass
        || control.m_classStreamOrdinal.has_value()
        || !control.m_className.empty()
        || control.m_commonLinkEvidence
            != DRW_DwgCommonLinkEvidence::NotApplicable
        || !control.m_hasSourceLocation
        || (control.m_sourceOffsetSpace
                != DRW_DwgFrameOffsetSpace::PhysicalFile
            && control.m_sourceOffsetSpace
                != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || control.m_controlHandles.size() < 3u
        || control.m_controlHandles.size() > kMaxAdapterBasicTableRecords
        || lineTypes.size() != control.m_controlHandles.size())
        return false;

    try {
        std::unordered_set<std::uint32_t> declaredHandles;
        declaredHandles.reserve(control.m_controlHandles.size());
        for (const std::uint32_t handle : control.m_controlHandles) {
            if (handle == 0u || handle == DRW::NoHandle
                || !declaredHandles.insert(handle).second)
                return false;
        }

        const std::size_t phantomStart =
            control.m_controlHandles.size() - 2u;
        std::unordered_map<std::uint32_t, const DRW_LType*> recordsByHandle;
        recordsByHandle.reserve(lineTypes.size());
        std::unordered_set<std::string> names;
        names.reserve(lineTypes.size());
        for (const DRW_LType& record : lineTypes) {
            if (record.handle == 0u || record.handle == DRW::NoHandle
                || record.parentHandle != control.m_handle
                || record.name.empty()
                || declaredHandles.erase(record.handle) != 1u
                || !recordsByHandle.emplace(record.handle, &record).second)
                return false;
            std::string key;
            key.reserve(record.name.size());
            for (const unsigned char value : record.name) {
                key.push_back(value >= 'a' && value <= 'z'
                                  ? static_cast<char>(value - 'a' + 'A')
                                  : static_cast<char>(value));
            }
            if (!names.insert(std::move(key)).second)
                return false;
        }
        if (!declaredHandles.empty())
            return false;

        const auto findNamedHandle = [&recordsByHandle](const char* name,
                                                        std::uint32_t& handle) {
            handle = 0u;
            for (const auto& row : recordsByHandle) {
                if (!sameAsciiName(row.second->name, name))
                    continue;
                if (handle != 0u)
                    return false;
                handle = row.first;
            }
            return handle != 0u;
        };
        std::uint32_t byBlockHandle = 0u;
        std::uint32_t byLayerHandle = 0u;
        std::uint32_t continuousHandle = 0u;
        if (!findNamedHandle("BYBLOCK", byBlockHandle)
            || !findNamedHandle("BYLAYER", byLayerHandle)
            || !findNamedHandle("CONTINUOUS", continuousHandle))
            return false;

        const auto byBlock = control.m_controlHandles[phantomStart];
        const auto byLayer = control.m_controlHandles[phantomStart + 1u];
        const bool phantomNamesMatch =
            (byBlock == byBlockHandle && byLayer == byLayerHandle)
            || (byBlock == byLayerHandle && byLayer == byBlockHandle);
        const auto countedEnd = control.m_controlHandles.cbegin()
            + static_cast<std::ptrdiff_t>(phantomStart);
        return phantomNamesMatch
            && std::find(control.m_controlHandles.cbegin(), countedEnd,
                         continuousHandle) != countedEnd;
    } catch (...) {
        return false;
    }
}

bool dx_data::hasBoundedDwgLinetypeDependencySubset() const noexcept {
    if (sourceFormat != dx_source_format::DWG
        || sourceVersion != DRW::AC1021 || importGeneration == 0u
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion != DRW::AC1021
        || m_dwgLtypeDependencySubsetGeneration != importGeneration
        || m_dwgLtypeDependencySubsetControl != DRW::DwgLtypeControlHandle
        || !m_dwgLtypeControlCaptureFailed
        || m_dwgLtypeControlPublicationSeen
        || m_dwgLtypeDependencySubsetSources.size() != 1u
        || lineTypes.size() != 1u || mLeaderStyles.size() != 1u
        || !layers.empty() || !blockRecords.empty() || !blocks.empty()
        || (mBlock != nullptr
            && (!mBlock->ent.empty() || !mBlock->rawEntities.empty()))
        || basicTableCaptureFailed)
        return false;

    try {
        const auto& integrity = dwgReadOutcome.observations.integrity;
        if (integrity.sourceRecorded != 3u || integrity.retained != 3u
            || integrity.extractionOmitted != 0u
            || integrity.reportedUpstreamDropped != 0u
            || integrity.aggregateSaturated)
            return false;
        std::size_t ltypeNullMembers = 0u;
        std::size_t blockNullMembers = 0u;
        std::size_t headerLayerReferences = 0u;
        for (std::size_t index = 0u; index < integrity.retained; ++index) {
            const DwgReadIntegrityObservation& row = integrity.rows[index];
            if (row.severity != DwgIntegritySeverity::Error
                || row.version != DRW::AC1021 || !row.hasLogicalHandle)
                return false;
            if (row.kind == DwgIntegrityCheckKind::TableControlNullMember
                && row.logicalHandle == DRW::DwgLtypeControlHandle) {
                ++ltypeNullMembers;
            } else if (row.kind
                           == DwgIntegrityCheckKind::TableControlNullMember
                       && row.logicalHandle == 0x01u) {
                ++blockNullMembers;
            } else if (row.kind
                           == DwgIntegrityCheckKind::HeaderCurrentLayerReference
                       && row.logicalHandle == 0x0Eu) {
                ++headerLayerReferences;
            } else {
                return false;
            }
        }
        if (ltypeNullMembers != 1u || blockNullMembers != 1u
            || headerLayerReferences != 1u)
            return false;

        const DRW_LType& lineType = lineTypes.front();
        const DRW_LType& baseline =
            m_dwgLtypeDependencySubsetSources.front();
        const DRW_MLeaderStyle& style = mLeaderStyles.front();
        if (lineType.handle == 0u || lineType.handle == DRW::NoHandle
            || lineType.parentHandle != m_dwgLtypeDependencySubsetControl
            || !sameAsciiName(lineType.name, "BYBLOCK")
            || !lineType.path.empty() || !lineType.segments.empty()
            || !lineType.shapeHandles.empty() || lineType.size != 0
            || !lineType.extData.empty()
            || !lineType.pendingAppIdResolutions.empty()
            || !lineType.pendingLayerRefResolutions.empty()
            || !lineTypeSourceEqual(lineType, baseline, sourceVersion)
            || style.handle == 0u || style.handle == DRW::NoHandle
            || style.leaderLineTypeHandle.ref != lineType.handle
            || style.leaderLineTypeHandle.ref64 != lineType.handle
            || style.leaderLineTypeHandle.rawCode != DRW::DwgHardPointer)
            return false;

        for (const dx_ifaceBlock* block : blocks)
            if (block == nullptr || !block->ent.empty()
                || !block->rawEntities.empty())
                return false;
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_data::getLayerTableControlExtensionDictionary(
        std::uint32_t& controlHandle,
        std::uint32_t& dictionaryHandle) const noexcept {
    controlHandle = 0u;
    dictionaryHandle = 0u;
    if (sourceFormat == dx_source_format::DWG) {
        if (m_dwgLayerControlCaptureFailed)
            return false;
        if (!m_dwgLayerControlPublicationSeen)
            return true;

        const DRW_DwgFramePublication& control =
            m_dwgLayerControlPublication;
        if (importGeneration == 0u || !dwgReadOutcome.attempted
            || sourceVersion == DRW::UNKNOWNV
            || sourceVersion != dwgReadOutcome.sourceVersion
            || m_dwgLayerControlGeneration != importGeneration
            || basicTableCaptureFailed
            || control.m_handle == 0u || control.m_handle == DRW::NoHandle
            || control.m_version != dwgReadOutcome.sourceVersion
            || control.m_encodedType != DRW::DwgLayerControlObjectType
            || control.m_resolvedType != DRW::DwgLayerControlObjectType
            || control.m_recordName != "LAYER_CONTROL"
            || control.m_carrier != DRW_DwgFramePublication::Carrier::Control
            || control.m_isEntity || control.m_isCustomClass
            || control.m_classStreamOrdinal.has_value()
            || !control.m_className.empty()
            || control.m_commonLinkEvidence
                != DRW_DwgCommonLinkEvidence::NotApplicable
            || !control.m_hasSourceLocation
            || (control.m_sourceOffsetSpace
                    != DRW_DwgFrameOffsetSpace::PhysicalFile
                && control.m_sourceOffsetSpace
                    != DRW_DwgFrameOffsetSpace::DecodedBuffer)
            || control.m_xDictFlag > 1u
            || control.m_controlHandles.size()
                > kMaxAdapterBasicTableRecords
            || layers.size() != control.m_controlHandles.size()
            || layers.size() > kMaxAdapterBasicTableRecords)
            return false;

        try {
            std::unordered_set<std::uint32_t> declaredHandles;
            declaredHandles.reserve(control.m_controlHandles.size());
            for (std::uint32_t handle : control.m_controlHandles) {
                if (handle == 0u || handle == DRW::NoHandle
                    || !declaredHandles.insert(handle).second)
                    return false;
            }
            for (const DRW_Layer& layer : layers) {
                if (layer.handle == 0u || layer.handle == DRW::NoHandle
                    || layer.parentHandle != control.m_handle
                    || declaredHandles.erase(layer.handle) != 1u)
                    return false;
            }
            if (!declaredHandles.empty())
                return false;
        } catch (...) {
            return false;
        }
        controlHandle = control.m_handle;
        dictionaryHandle = control.m_xDictHandle == DRW::NoHandle
            ? 0u : control.m_xDictHandle;
        if (dictionaryHandle == controlHandle)
            return false;
        return true;
    }

    if (sourceFormat == dx_source_format::DXF) {
        if (m_dxfLayerControlCaptureFailed)
            return false;
        if (!m_dxfLayerControlSourceSeen) {
            // Hand-authored adapter data has no parser capture. A completed
            // DXF may also omit TABLES/LAYER entirely; entity callbacks then
            // create consumer-side layer rows (normally layer 0), which have
            // no source TABLE control identity or extension ownership to
            // replay. Permit that canonical rewrite only when no synthesized
            // row carries an extension dictionary. A failed/incomplete read
            // or an unproven layer extension still fails closed.
            if (!dxfReadOutcome.attempted)
                return true;
            if (!dxfReadOutcome.operationSucceeded)
                return false;
            return std::none_of(layers.begin(), layers.end(),
                [](const DRW_Layer& layer) {
                    return layer.xDictHandle != 0u;
                });
        }
        if (importGeneration == 0u
            || m_dxfLayerControlGeneration != importGeneration
            || (dxfReadOutcome.attempted
                && (!dxfReadOutcome.operationSucceeded
                    || dxfReadOutcome.sourceVersion == DRW::UNKNOWNV)))
            return false;
        controlHandle = m_dxfLayerControlHandle;
        dictionaryHandle = m_dxfLayerControlXDictHandle;
        if ((dictionaryHandle != 0u && controlHandle == 0u)
            || controlHandle == DRW::NoHandle)
            return false;
        if (dictionaryHandle == 0u)
            return true;
        if (layers.size() > kMaxAdapterBasicTableRecords)
            return false;
        try {
            std::unordered_set<std::uint32_t> seen;
            seen.reserve(layers.size());
            for (const DRW_Layer& layer : layers) {
                if (layer.handle == 0u || layer.handle == DRW::NoHandle
                    || layer.parentHandle != controlHandle
                    || !seen.insert(layer.handle).second)
                    return false;
            }
        } catch (...) {
            return false;
        }
        return true;
    }
    return true;
}

bool dx_data::hasUnchangedAcdsRawDxfSections() const noexcept {
    if (m_acdsRawDxfSectionCaptureFailed)
        return false;
    bool first = true;
    std::size_t previous = 0u;
    for (const auto& baseline : m_acdsRawDxfSectionBaselines) {
        if (baseline.generation == 0u || baseline.generation > importGeneration
            || (!first && baseline.sectionIndex <= previous)
            || baseline.sectionIndex >= rawDxfSections.size())
            return false;
        first = false;
        previous = baseline.sectionIndex;
        const auto& original = baseline.section;
        const auto& current = rawDxfSections[baseline.sectionIndex];
        if (original.m_name != current.m_name || original.m_version != current.m_version
            || original.m_hasRawValues != current.m_hasRawValues
            || original.m_rawValues != current.m_rawValues
            || original.m_groups.size() != current.m_groups.size())
            return false;
        for (std::size_t index = 0; index < original.m_groups.size(); ++index) {
            if (!retainedVariantEqual(original.m_groups[index], current.m_groups[index]))
                return false;
        }
    }
    return true;
}

bool dx_data::hasBoundDxfSunStudyGraph() const noexcept {
    try {
        if (sourceFormat != dx_source_format::DXF
            || (sourceVersion != DRW::AC1024 && sourceVersion != DRW::AC1027
                && sourceVersion != DRW::AC1032)
            || importGeneration != 1u || !dxfReadOutcome.operationSucceeded
            || dxfReadOutcome.sourceVersion != sourceVersion || sunStudyCaptureFailed
            || m_sunStudyRawGeneration != importGeneration || sunStudies.size() != 1u
            || sunStudyRetainedRecords != 1u || rawSunStudies.size() != 1u
            || m_sunStudyRawBaselines.size() != 1u || m_sunStudyTypedBaselines.size() != 1u
            || !hasNamedObjectDictionary || namedObjectDictionary.handle == 0u
            || namedObjectDictionary.handle == DRW::NoHandle
            || namedObjectDictionary.parentHandle != 0u
            || namedObjectDictionary.m_entries.empty() || namedObjectDictionary.m_entries.size() > 3u
            || !namedObjectDictionary.name.empty() || namedObjectDictionary.flags != 0u
            || namedObjectDictionary.hardOwner != 0 || namedObjectDictionary.cloning != 1
            || namedObjectDictionary.xDictHandle != 0u || !namedObjectDictionary.reactorHandles.empty()
            || !namedObjectDictionary.appData.empty() || !namedObjectDictionary.extData.empty())
            return false;
        const auto& study = sunStudies.front();
        const auto& baseline = m_sunStudyTypedBaselines.front();
        const auto& raw = rawSunStudies.front();
        if (raw.m_version != sourceVersion || !retainedRawDxfObjectsEqual(raw, m_sunStudyRawBaselines.front())
            || !standardDwgCommonEqual(study, baseline, sourceVersion)
            || !dx_sunstudy_dxf_profile::matches(raw, study)
            || !dx_sunstudy_dxf_profile::matches(m_sunStudyRawBaselines.front(), baseline))
            return false;
        const DRW_Dictionary* owner = nullptr;
        for (const auto& dictionary : dictionaries) {
            if (dictionary.handle != study.parentHandle) continue;
            if (owner) return false;
            owner = &dictionary;
        }
        if (!owner || owner->parentHandle != namedObjectDictionary.handle
            || owner->handle == namedObjectDictionary.handle || owner->m_entries.size() != 1u
            || !owner->name.empty() || owner->flags != 0u
            || owner->hardOwner != 0 || owner->cloning != 1 || owner->xDictHandle != 0u
            || !owner->reactorHandles.empty() || !owner->appData.empty() || !owner->extData.empty()
            || owner->m_entries.front().m_handle != study.handle
            || owner->m_entries.front().m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || owner->m_entries.front().m_name.empty() || owner->m_entries.front().m_name.size() > 128u)
            return false;
        const auto& capture = m_tableDxfSource;
        if (capture.generation != importGeneration || !capture.closed || !capture.successful
            || capture.failed || capture.contextFailed || capture.structuralCaptureFailed
            || capture.resourceProofCaptureFailed || !capture.structuralPending.empty()) return false;
        // CLASS callbacks omit unknown fields. Require the authenticated,
        // opt-in whole-source observation for this profile so canonicalizing
        // the output class cannot silently discard source metadata.
        const auto sameOwner = [](const auto& a, const auto& b) noexcept {
            return a.get() == b.get() && !a.owner_before(b) && !b.owner_before(a);
        };
        const auto& wholeInput = capture.wholeInput;
        const bool hasRootPlotStyle = std::any_of(namedObjectDictionary.m_entries.begin(),
            namedObjectDictionary.m_entries.end(), [](const auto& entry) {
                return asciiIdentifierEquals(entry.m_name, "ACAD_PLOTSTYLENAME");
            });
        struct ExpectedClass {
            const char* recordName;
            const char* className;
            const char* appName;
            int proxyFlag;
            int instanceCount;
        };
        static constexpr std::array<ExpectedClass, 3> expectedClasses{{
            {"SUNSTUDY", "AcDbSunStudy", "SCENEOE", 1153, 1},
            {"DICTIONARYWDFLT", "AcDbDictionaryWithDefault", "ObjectDBX Classes", 0, 1},
            {"ACDBPLACEHOLDER", "AcDbPlaceHolder", "ObjectDBX Classes", 0, 1}
        }};
        const auto expectedClassCount = hasRootPlotStyle ? 3u : 1u;
        if (!capture.wholeSelected || !capture.wholePending || capture.wholeFailed
            || !capture.wholeFinished || !wholeInput || !sameOwner(wholeInput, capture.wholeInputOwner)
            || wholeInput->container != this || wholeInput->generation != importGeneration
            || wholeInput->containerId != m_entitiesContainerIdentity.value
            || !wholeInput->source || !sameOwner(wholeInput->source, capture.wholeSourceOwner)
            || !wholeInput->context.captured || wholeInput->context.sourceVersion != sourceVersion
            || wholeInput->context.codecVersion != dxfReadOutcome.codecVersion
            || wholeInput->context.codePagePolicy != dxfReadOutcome.requestedCodePagePolicy
            || wholeInput->source->state() != WholeSourceV2::State::ThroughEof
            || wholeInput->source->version() != sourceVersion
            || wholeInput->source->binary() != wholeInput->context.binary
            || wholeInput->source->fieldCount() > 1000000u || dxfClassCaptureFailed
            || dxfClassRetainedRecords != expectedClassCount
            || dxfClasses.size() != expectedClassCount)
            return false;
        // The writer alternates between these two public class-record names
        // for AcDbDictionaryWithDefault on first and repeated output passes.
        // Keep every remaining class field and the section ordering exact.
        for (std::size_t index = 0u; index < expectedClassCount; ++index) {
            const auto& actual = dxfClasses[index];
            const auto& expected = expectedClasses[index];
            const bool recordNameMatches = actual.recName == expected.recordName
                || (index == 1u && actual.recName == "ACDBDICTIONARYWDFLT");
            if (!recordNameMatches || actual.className != expected.className
                || actual.appName != expected.appName || actual.proxyFlag != expected.proxyFlag
                || actual.instanceCount != expected.instanceCount || actual.wasaProxyFlag != 0
                || actual.entityFlag != 0) return false;
        }
        const auto& whole = *wholeInput->source;
        const auto textField = [&](std::size_t index, int code, std::string_view value) {
            if (index >= whole.fieldCount()) return false;
            const auto f = whole.field(index);
            return whole.bounds(f) && !f.ignored && f.code == code
                && f.kind == DxfReadRecordView::Text && whole.value(f) == value;
        };
        const auto intField = [&](std::size_t index, int code, int value) {
            if (index >= whole.fieldCount()) return false;
            const auto f = whole.field(index);
            return whole.bounds(f) && !f.ignored && f.code == code
                && f.kind == DxfReadRecordView::Integer && f.integer == value;
        };
        std::size_t classSections = 0u;
        std::size_t classSectionStart = 0u;
        for (std::size_t i = 0u; i < whole.fieldCount(); ++i) {
            if (!textField(i, 0, "SECTION") || !textField(i + 1u, 2, "CLASSES")) continue;
            ++classSections;
            classSectionStart = i;
        }
        if (classSections != 1u) return false;
        std::size_t classField = classSectionStart + 2u;
        for (std::size_t index = 0u; index < expectedClassCount; ++index) {
            const auto& expected = expectedClasses[index];
            const bool recordNameMatches = textField(classField + 1u, 1, expected.recordName)
                || (index == 1u && textField(classField + 1u, 1, "ACDBDICTIONARYWDFLT"));
            if (!textField(classField, 0, "CLASS")
                || !recordNameMatches
                || !textField(classField + 2u, 2, expected.className)
                || !textField(classField + 3u, 3, expected.appName)
                || !intField(classField + 4u, 90, expected.proxyFlag)
                || !intField(classField + 5u, 91, expected.instanceCount)
                || !intField(classField + 6u, 280, 0)
                || !intField(classField + 7u, 281, 0)) return false;
            classField += 8u;
        }
        if (!textField(classField, 0, "ENDSEC")) return false;
        const auto sourceMatches = [&](const DRW_Dictionary& live, bool root) {
            const auto found = capture.structuralInputs.find(live.handle);
            if (found == capture.structuralInputs.end() || !found->second) return false;
            const auto& input = found->second;
            if (input->container != this || input->generation != importGeneration
                || input->containerId != m_entitiesContainerIdentity.value || !input->paired
                || !input->context || !input->context->captured || input->context->sourceVersion != sourceVersion
                || !input->raw || !input->model || input->index >= capture.structuralInputOwners.size()
                || input.get() != capture.structuralInputOwners[input->index].get()
                || input.owner_before(capture.structuralInputOwners[input->index])
                || capture.structuralInputOwners[input->index].owner_before(input)
                || input->kind != (root ? dxfRW::DxfStructuralSourceView::Kind::RootDictionary
                                       : dxfRW::DxfStructuralSourceView::Kind::Dictionary)) return false;
            const auto* original = dynamic_cast<const DRW_Dictionary*>(input->model.get());
            return original && input->raw->m_version == sourceVersion
                && standardDwgModelsEqual(live, *original, sourceVersion, dwgObjType::DICTIONARY)
                && dx_sunstudy_dxf_profile::matchesDictionary(*input->raw, *original);
        };
        const bool rootSourceMatches = sourceMatches(namedObjectDictionary, true);
        const bool ownerSourceMatches = sourceMatches(*owner, false);
        if (!rootSourceMatches || !ownerSourceMatches) return false;
        std::size_t ownerEdges = 0u;
        std::size_t groupEdges = 0u;
        std::size_t plotStyleEdges = 0u;
        for (const auto& entry : namedObjectDictionary.m_entries) {
            if (entry.m_handle == owner->handle && !entry.m_name.empty()
                && entry.m_name.size() <= 128u
                && entry.m_dxfHandleCode == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner) {
                ++ownerEdges;
                continue;
            }
            if (asciiIdentifierEquals(entry.m_name, "ACAD_GROUP")) {
                ++groupEdges;
                if (entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                    || entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                    || entry.m_handle == owner->handle || entry.m_handle == study.handle
                    || entry.m_handle == namedObjectDictionary.handle) return false;
                const DRW_Dictionary* group = nullptr;
                for (const auto& dictionary : dictionaries) {
                    if (dictionary.handle != entry.m_handle) continue;
                    if (group) return false;
                    group = &dictionary;
                }
                if (!group || group->parentHandle != namedObjectDictionary.handle
                    || !group->m_entries.empty() || !group->name.empty() || group->flags != 0u
                    || group->hardOwner != 0 || group->cloning != 1 || group->xDictHandle != 0u
                    || !group->reactorHandles.empty() || !group->appData.empty() || !group->extData.empty()
                    || !sourceMatches(*group, false)) return false;
                continue;
            }
            if (asciiIdentifierEquals(entry.m_name, "ACAD_PLOTSTYLENAME")) {
                ++plotStyleEdges;
                if (entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                    || entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                    || entry.m_handle == owner->handle || entry.m_handle == study.handle
                    || entry.m_handle == namedObjectDictionary.handle) return false;
                const DRW_DictionaryWithDefault* plotDictionary = nullptr;
                for (const auto& dictionary : dictionaryWithDefaults) {
                    if (dictionary.handle != entry.m_handle) continue;
                    if (plotDictionary) return false;
                    plotDictionary = &dictionary;
                }
                if (!plotDictionary || plotDictionary->parentHandle != namedObjectDictionary.handle
                    || plotDictionary->m_entries.size() != 1u
                    || !plotDictionary->hasCompleteDxfPayload()
                    || !asciiIdentifierEquals(plotDictionary->m_entries.front().m_name, "NORMAL")
                    || plotDictionary->m_entries.front().m_handle == 0u
                    || plotDictionary->m_entries.front().m_handle == DRW::NoHandle
                    || plotDictionary->m_entries.front().m_handle != plotDictionary->m_defaultEntryHandle
                    || plotDictionary->m_entries.front().m_dxfHandleCode
                        != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                    || !hasSingleSuccessfulDictionaryDefaultImport()) return false;
                continue;
            }
            return false;
        }
        const bool closedRoot = ownerEdges == 1u && groupEdges <= 1u && plotStyleEdges <= 1u
            && namedObjectDictionary.m_entries.size() == 1u + groupEdges + plotStyleEdges;
        return closedRoot;
    } catch (...) { return false; }
}

bool dx_data::hasUnchangedRawSectionRecords() const noexcept {
    if (rawSectionRecordsCaptureFailed
        || m_rawSectionRecordBaselines.size()
            != rawSectionRecords.size())
        return false;
    auto baseline = m_rawSectionRecordBaselines.begin();
    auto current = rawSectionRecords.begin();
    for (; baseline != m_rawSectionRecordBaselines.end();
         ++baseline, ++current) {
        if (!retainedRawDxfObjectsEqual(*baseline, *current))
            return false;
    }
    return true;
}

bool dx_data::hasUnchangedDxfDbColorRawObjects() const noexcept {
    if (dxfDbColorRawCaptureFailed
        || dxfDbColorRawObjects.size() != m_dxfDbColorRawBaselines.size()
        || dxfDbColorRawObjects.size() > kMaxAdapterDbColorRawRecords
        || dxfDbColorRawRetainedRecords != dxfDbColorRawObjects.size()
        || dxfDbColorRawRetainedGroups > kMaxAdapterDbColorRawGroups
        || dxfDbColorRawRetainedBytes
            > kMaxAdapterDbColorRawRetainedBytes)
        return false;
    auto baseline = m_dxfDbColorRawBaselines.begin();
    auto current = dxfDbColorRawObjects.begin();
    std::size_t groups = 0u;
    for (; current != dxfDbColorRawObjects.end(); ++current, ++baseline) {
        if (baseline->first != current->first
            || !retainedRawDxfObjectsEqual(baseline->second,
                                          current->second)
            || current->second.groups.size()
                > kMaxAdapterDbColorRawGroups - groups)
            return false;
        groups += current->second.groups.size();
    }
    return groups == dxfDbColorRawRetainedGroups;
}
