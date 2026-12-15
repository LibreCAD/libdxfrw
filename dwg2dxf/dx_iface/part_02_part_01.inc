namespace {

template<class ResolveAppId, class ResolveLayer>
bool appendAcdsProxyExtendedData(Ac1024AcdsProxyPrefixProbe& prefix,
                                DRW_RawDxfObject& raw,
                                ResolveAppId&& resolveAppId,
                                ResolveLayer&& resolveLayer) {
    std::set<std::size_t> appIndexes;
    std::set<std::size_t> layerIndexes;
    for (const DRW_TableEntry::PendingHandleRef& reference :
         prefix.pendingAppIdResolutions) {
        if (reference.indexInExtData >= prefix.extData.size()
            || reference.handleRef == 0u
            || reference.handleRef == DRW::NoHandle
            || !appIndexes.insert(reference.indexInExtData).second)
            return false;
        DRW_Variant* value = prefix.extData[reference.indexInExtData];
        std::string name;
        if (!resolveAppId(reference.handleRef, name) || name.empty()
            || value == nullptr
            || value->code() != 1001 || value->type() != DRW_Variant::STRING
            || value->content.s == nullptr || !value->content.s->empty())
            return false;
        value->addString(1001, name);
    }
    for (const DRW_TableEntry::PendingHandleRef& reference :
         prefix.pendingLayerRefResolutions) {
        if (reference.indexInExtData >= prefix.extData.size()
            || reference.handleRef == 0u
            || reference.handleRef == DRW::NoHandle
            || !layerIndexes.insert(reference.indexInExtData).second)
            return false;
        DRW_Variant* value = prefix.extData[reference.indexInExtData];
        std::string name;
        if (!resolveLayer(reference.handleRef, name) || name.empty()
            || value == nullptr
            || value->code() != 1003 || value->type() != DRW_Variant::STRING
            || value->content.s == nullptr
            || !value->activeDwgLayerReference()
            || value->rawDwgLayerReference() != reference.handleRef)
            return false;
        value->setLayerRefName(name);
    }

    try {
        for (std::size_t index = 0u; index < prefix.extData.size(); ++index) {
            const DRW_Variant* value = prefix.extData[index];
            if (value == nullptr || value->code() < 1000
                || value->code() > 1071 || value->type() == DRW_Variant::INVALID
                || value->code() == 1005)
                return false;
            if ((value->code() == 1001 && appIndexes.count(index) != 1u)
                || (value->code() == 1003
                    && layerIndexes.count(index) != 1u))
                return false;
            raw.groups.push_back(*value);
        }
    } catch (...) {
        return false;
    }
    return true;
}

template<class ResolveAppId, class ResolveLayer>
bool makeAc1024OpaqueDwgRawProxyObject(
        const dx_data& data, const DRW_UnsupportedObject& frame,
        DRW_RawDxfObject& output, std::uint16_t& sourceClassNumber,
        std::vector<DRW_ProxyObjectIdRef>& sourceReferences,
        ResolveAppId&& resolveAppId, ResolveLayer&& resolveLayer,
        bool debug) {
    constexpr std::uint32_t kAc1024OdaProxyDrawingFormat = 0x25001Du;
    const auto fail = [&frame, debug](const char* stage) {
        if (debug)
            std::cerr << "AC1024 ACSH projection stage failed: handle="
                      << proxyHandleString(frame.m_handle)
                      << " stage=" << stage << '\n';
        return false;
    };
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || data.importGeneration == 0u
        || frame.m_version != DRW::AC1024 || !frame.m_isCustomClass
        || frame.m_isEntity || !frame.m_hasClassDefinition
        || frame.m_hasDataStorage || frame.m_handle == 0u
        || frame.m_handle == DRW::NoHandle
        || frame.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Validated
        || !frame.m_commonHandleDataValidated
        || frame.m_parentHandle == 0u || frame.m_parentHandle == DRW::NoHandle
        || frame.m_numReactors < 0
        || static_cast<std::size_t>(frame.m_numReactors)
            != frame.m_reactorHandles.size()
        || frame.m_xDictFlag > 1u || frame.m_rawBytes.empty()
        || frame.m_rawBytes.size() != frame.m_objectSize
        || frame.m_bodyBitSize == 0u
        || frame.m_bodyBitSize
            > static_cast<std::uint64_t>(frame.m_objectSize) * 8u
        || frame.m_objectSize > DRW::kMaxDxfBinaryPayloadBytes)
        return fail("frame admission");

    const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
    for (const DRW_DwgClassCoverageEntry& entry :
         data.dwgClassCoverage.m_entries) {
        if (entry.m_classNumber != frame.m_objectType)
            continue;
        if (sourceClass != nullptr)
            return fail("duplicate class number");
        sourceClass = &entry;
    }
    const bool acdsClass = frame.m_recordName == "ACAD_EVALUATION_GRAPH"
        ? frame.m_className == "AcDbEvalGraph"
        : frame.m_recordName.rfind("ACSH_", 0u) == 0u
            && frame.m_className.rfind("AcDbSh", 0u) == 0u;
    const bool persistentSubentManager =
        frame.m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
        && frame.m_className == "AcDbAssocPersSubentManager"
        && frame.m_classAppName == "ObjectDBX Classes";
    const bool barePersistentSubentManager =
        frame.m_recordName == "ACDBPERSSUBENTMANAGER"
        && frame.m_className == "AcDbPersSubentManager"
        && frame.m_classAppName == "AcDbPersSubentManager";
    const bool persistentManagerProxyProfile =
        persistentSubentManager || barePersistentSubentManager;
    DRW_Class classProbe;
    if ((!acdsClass && !persistentSubentManager
            && !barePersistentSubentManager)
        || sourceClass == nullptr
        || sourceClass->m_recordName != frame.m_recordName
        || sourceClass->m_className != frame.m_className
        || sourceClass->m_appName != frame.m_classAppName
        || sourceClass->m_proxyFlag != frame.m_classProxyFlag
        || sourceClass->m_wasAProxyFlag != (frame.m_classWasProxy ? 1 : 0)
        || sourceClass->m_entityFlagRaw != frame.m_classEntityFlagRaw
        || sourceClass->m_dwgVersion != frame.m_classDwgVersion
        || sourceClass->m_maintenanceVersion
            != frame.m_classMaintenanceVersion
        || sourceClass->m_unknown1 != frame.m_classUnknown1
        || sourceClass->m_unknown2 != frame.m_classUnknown2
        || !makeAc1024OpaqueProxyDxfClass(
            *sourceClass, sourceClass->m_instanceCount, classProbe)) {
        return fail("class evidence");
    }

    try {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
        if (outcome.sourceCodePageFieldPresent
            && outcome.sourceCodePageRecognized) {
            const char* page = dwgCodePageName(outcome.sourceCodePageId);
            if (page == nullptr)
                return fail("source codepage mapping");
            codec.setByteCodePage(page);
        } else if (outcome.sourceCodePageFieldPresent
                   && !outcome.sourceCodePageRecognized) {
            return fail("unrecognized source codepage");
        }

        dwgBuffer buffer(frame.m_rawBytes.data(), frame.m_rawBytes.size(),
                         &codec);
        Ac1024AcdsProxyPrefixProbe prefix;
        if (!prefix.parsePrefix(DRW::AC1024, &buffer, frame.m_bodyBitSize)
            || !buffer.isGood() || prefix.handle != frame.m_handle
            || prefix.objectDataEndBit() == 0u)
            return fail("common object/EED prefix parse");
        const std::uint64_t totalBits =
            static_cast<std::uint64_t>(frame.m_rawBytes.size()) * 8u;
        if (prefix.objectDataEndBit() > totalBits
            || frame.m_bodyBitSize
                != totalBits - prefix.objectDataEndBit())
            return fail("object data end boundary");
        const std::uint64_t dataStartBit =
            buffer.getPosition() * 8u + buffer.getBitPos();
        const std::uint64_t dataEndBit = prefix.objectDataEndBit();
        if (dataStartBit > dataEndBit
            || dataEndBit - dataStartBit
                > DRW::kMaxDxfBinaryPayloadBytes * 8u)
            return fail("object data bit span");

        std::uint64_t proxyBodyBitSize = dataEndBit - dataStartBit;
        // ODA's AC1024 ACAD_PROXY_OBJECT projection excludes the terminal
        // zero bit at the end of each captured custom-class object-data span.
        // Retain this bounded producer profile only when that bit is proven
        // zero; the source bytes and source frame boundaries remain untouched.
        if (proxyBodyBitSize == 0u || dataEndBit == 0u)
            return fail("proxy body terminal boundary");
        const std::uint64_t terminalBit = dataEndBit - 1u;
        const unsigned terminalValue =
            (frame.m_rawBytes[static_cast<std::size_t>(terminalBit >> 3u)]
             >> (7u - static_cast<unsigned>(terminalBit & 7u))) & 1u;
        if (terminalValue != 0u)
            return fail("proxy body terminal-bit profile");
        --proxyBodyBitSize;

        dwgBuffer handles = buffer.forkIndependent();
        if (!handles.setPosition(dataEndBit >> 3u))
            return fail("handle stream positioning");
        handles.setBitPos(static_cast<std::uint8_t>(dataEndBit & 7u));
        std::uint32_t owner = 0u;
        std::uint32_t xdictionary = 0u;
        std::vector<std::uint32_t> reactors;
        std::uint64_t handleEndBit = 0u;
        if (!handles.isGood()
            || !prefix.readCommonHandlePrefix(
                DRW::AC1024, handles, owner, reactors, xdictionary,
                handleEndBit)
            || owner != frame.m_parentHandle
            || reactors != frame.m_reactorHandles
            || xdictionary != frame.m_xDictHandle
            || reactors.size() != static_cast<std::size_t>(frame.m_numReactors))
            return fail("common owner/reactor/xDictionary handles");

        DRW_ProxyObject proxy;
        proxy.handle = frame.m_handle;
        proxy.parentHandle = owner;
        proxy.reactorHandles = reactors;
        proxy.xDictHandle = xdictionary;
        proxy.m_hasProxyCarrierId = true;
        proxy.m_proxyCarrierId = DRW_ProxyObject::kDwgType;
        proxy.m_hasProxyClassId = true;
        proxy.m_proxyClassId = sourceClass->m_classNumber;
        proxy.m_hasProxyDrawingFormat = true;
        proxy.m_proxyDrawingFormat = kAc1024OdaProxyDrawingFormat;
        proxy.m_hasFromDxf = true;
        proxy.m_fromDxf = false;
        proxy.m_hasObjectDataBitSize = true;
        proxy.m_objectDataBitSize = static_cast<std::uint32_t>(
            proxyBodyBitSize);
        if (!copyAcdsProxyBitRange(frame.m_rawBytes, dataStartBit,
                                   proxy.m_objectDataBitSize,
                                   proxy.m_objectData))
            return fail("proxy body bit copy");

        const auto currentBit = [](const dwgBuffer& value) {
            return static_cast<std::uint64_t>(value.getPosition()) * 8u
                + value.getBitPos();
        };
        while (currentBit(handles) <= handleEndBit
               && handleEndBit - currentBit(handles) >= 8u) {
            dwgBuffer rawProbe = handles.forkIndependent();
            const dwgHandle rawReference = rawProbe.getHandle();
            const dwgHandle resolvedReference =
                handles.getOffsetHandle(frame.m_handle);
            if (!rawProbe.isGood() || !handles.isGood()
                || currentBit(rawProbe) > handleEndBit
                || currentBit(handles) > handleEndBit)
                return fail("trailing proxy reference boundary");
            if (rawReference.code == DRW::DwgNullReference
                && rawReference.ref64 == 0u) {
                if (debug)
                    std::cerr << "AC1024 ACSH null handle terminator: handle="
                              << proxyHandleString(frame.m_handle)
                              << " size=" << static_cast<unsigned>(rawReference.size)
                              << " at=" << currentBit(handles)
                              << " end=" << handleEndBit << '\n';
                break;
            }
            const int dxfCode =
                DRW_ProxyObjectIdRef::dxfGroupCodeForDwgHandleCode(
                    rawReference.code);
            if (dxfCode < 0
                || resolvedReference.ref64
                    > std::numeric_limits<std::uint32_t>::max()
                || proxy.m_objectIdRefs.size()
                    >= DRW::kMaxDxfRawRecordGroups)
                return fail("trailing proxy reference role/value");
            DRW_ProxyObjectIdRef reference;
            reference.m_dxfCode = dxfCode;
            reference.m_handleCode = rawReference.code;
            reference.m_rawHandle = rawReference.ref64;
            reference.m_handle = resolvedReference.ref64;
            proxy.m_objectIdRefs.push_back(reference);
        }
        if (!handles.isGood() || currentBit(handles) > handleEndBit
            || handleEndBit - currentBit(handles) >= 8u)
            return fail("trailing proxy reference tail size");
        // ODA §20.1 specifies B* padding to byte-align the 2010+ object
        // handle stream. The bits carry no reference role and are not
        // required to be zero; only a full unexplained byte is rejected.
        while (currentBit(handles) < handleEndBit) {
            (void)handles.getBit();
        }
        if (!handles.isGood())
            return fail("handle stream padding boundary");

        DRW_RawDxfObject result;
        if (!makeRawProxyObject(proxy, sourceClass->m_classNumber, result))
            return fail("proxy fields or common EED");
        if (persistentManagerProxyProfile) {
            // Both retained AC1024 ODA projections place this class's one
            // reactor block before the owner group. The generic proxy helper
            // uses the opposite common-link ordering, so swap only this
            // source-witnessed class profile.
            if (proxy.reactorHandles.size() != 1u
                || result.groups.size() < 6u
                || result.groups[0].code() != 5
                || result.groups[1].code() != 330
                || result.groups[2].code() != 102
                || result.groups[3].code() != 330
                || result.groups[4].code() != 102
                || result.groups[5].code() != 100)
                return fail("persistent subentity manager link ordering");
            std::rotate(result.groups.begin() + 1,
                        result.groups.begin() + 2,
                        result.groups.begin() + 5);
        }
        // ODA omits the explicit zero-valued group-94 terminator when an
        // AC1024 ACSH proxy has no object-ID references. Keep the legacy
        // generic proxy representation unchanged outside this profile.
        if (proxy.m_objectIdRefs.empty() && !result.groups.empty()
            && result.groups.back().code() == 94)
            result.groups.pop_back();
        if (!appendAcdsProxyExtendedData(prefix, result,
                                         resolveAppId, resolveLayer))
            return fail("proxy common EED");
        result.m_version = DRW::AC1027;
        output = std::move(result);
        sourceClassNumber = sourceClass->m_classNumber;
        sourceReferences = std::move(proxy.m_objectIdRefs);
        return true;
    } catch (...) {
        return fail("allocation or codec failure");
    }
}

bool makeRawProxyObject(const DRW_ProxyObject& proxy,
                        std::int32_t outputClassId,
                        DRW_RawDxfObject& raw) {
    const auto expectedBytes = [](std::uint64_t bits) {
        return bits / 8u + ((bits & 7u) != 0 ? 1u : 0u);
    };
    if (proxy.handle == 0 || proxy.parentHandle == 0
        || !proxy.m_hasProxyCarrierId || !proxy.m_hasProxyClassId
        || !proxy.m_hasProxyDrawingFormat
        || !proxy.m_hasObjectDataBitSize
        || proxy.m_objectDataBitSize
               > DRW::kMaxDxfBinaryPayloadBytes * 8u
        || expectedBytes(proxy.m_objectDataBitSize)
               != proxy.m_objectData.size()
        || (proxy.m_hasProxyGraphicsByteSize
            && (proxy.m_proxyGraphicsByteSize
                    != proxy.m_binaryData.size()
                || proxy.m_proxyGraphicsByteSize
                       > DRW::kMaxDxfBinaryPayloadBytes))
        || (!proxy.m_hasProxyGraphicsByteSize
            && !proxy.m_binaryData.empty())
        || (proxy.m_hasUnknownDataByteSize
            && (proxy.m_unknownDataByteSize
                    != proxy.m_unknownData.size()
                || proxy.m_unknownDataByteSize
                       > DRW::kMaxDxfBinaryPayloadBytes))
        || (!proxy.m_hasUnknownDataByteSize
            && !proxy.m_unknownData.empty())) {
        return false;
    }
    const std::uint32_t significantLastBits =
        proxy.m_objectDataBitSize & 7u;
    if (significantLastBits != 0u
        && (proxy.m_objectData.back()
            & ((1u << (8u - significantLastBits)) - 1u)) != 0u) {
        return false;
    }

    raw = DRW_RawDxfObject{};
    raw.name = "ACAD_PROXY_OBJECT";
    raw.handle = proxy.handle;
    raw.parentHandle = proxy.parentHandle;
    raw.groups.emplace_back(5, proxyHandleString(proxy.handle));
    raw.groups.emplace_back(330, proxyHandleString(proxy.parentHandle));
    if (!proxy.reactorHandles.empty()) {
        raw.groups.emplace_back(102, "{ACAD_REACTORS");
        for (std::uint32_t reactor : proxy.reactorHandles) {
            if (reactor == 0)
                return false;
            raw.groups.emplace_back(330, proxyHandleString(reactor));
        }
        raw.groups.emplace_back(102, "}");
    }
    if (proxy.xDictHandle != 0) {
        raw.groups.emplace_back(102, "{ACAD_XDICTIONARY");
        raw.groups.emplace_back(360, proxyHandleString(proxy.xDictHandle));
        raw.groups.emplace_back(102, "}");
    }
    raw.groups.emplace_back(100, "AcDbProxyObject");
    raw.groups.emplace_back(90, proxy.m_proxyCarrierId);
    // DXF proxy class IDs are the 500-based ordinal positions of CLASS
    // records in this output, not the source DWG's class IDs.
    raw.groups.emplace_back(91, outputClassId);
    if (proxy.m_hasProxyGraphicsByteSize) {
        if (proxy.m_proxyGraphicsByteSize
            > static_cast<std::uint64_t>(
                  std::numeric_limits<std::int32_t>::max())) {
            return false;
        }
        raw.groups.emplace_back(92, static_cast<std::int32_t>(
            proxy.m_proxyGraphicsByteSize));
        if (!appendProxyBinaryGroups(raw, 310, proxy.m_binaryData))
            return false;
    }
    if (proxy.m_proxyDrawingFormat
        > static_cast<std::uint32_t>(
              std::numeric_limits<std::int32_t>::max())) {
        return false;
    }
    raw.groups.emplace_back(95, static_cast<std::int32_t>(
        proxy.m_proxyDrawingFormat));
    raw.groups.emplace_back(70,
        proxy.m_hasFromDxf && proxy.m_fromDxf ? 1 : 0);
    raw.groups.emplace_back(161,
        static_cast<std::int64_t>(proxy.m_objectDataBitSize));
    if (!appendProxyBinaryGroups(raw, 310, proxy.m_objectData))
        return false;
    if (proxy.m_hasUnknownDataByteSize) {
        raw.groups.emplace_back(162, static_cast<std::int64_t>(
            proxy.m_unknownDataByteSize));
        if (!appendProxyBinaryGroups(raw, 310, proxy.m_unknownData))
            return false;
    }
    for (const DRW_ProxyObjectIdRef& reference : proxy.m_objectIdRefs) {
        const int expectedDxfCode =
            DRW_ProxyObjectIdRef::dxfGroupCodeForDwgHandleCode(
                reference.m_handleCode);
        const bool typedNullReference =
            (reference.m_handleCode == DRW::DwgSoftPointer
             || reference.m_handleCode == DRW::DwgHardPointer)
            && reference.m_rawHandle == 0u && reference.m_handle == 0u;
        if (expectedDxfCode < 0 || reference.m_dxfCode != expectedDxfCode
            || (reference.m_dxfCode != 330 && reference.m_dxfCode != 340
             && reference.m_dxfCode != 350 && reference.m_dxfCode != 360)
            || (reference.m_handle == 0u && !typedNullReference)) {
            return false;
        }
        raw.groups.emplace_back(reference.m_dxfCode,
                                proxyHandleString(reference.m_handle));
    }
    raw.groups.emplace_back(94, 0);
    return true;
}

using AcdsProxyHandleIndex =
    std::unordered_map<std::uint32_t, const DRW_ProxyObject*>;

bool collectAcdsHistoryProxyGraph(
    const dx_data& data, const DRW_ModelerGeometry& modeler,
    const AcdsProxyHandleIndex& byHandle,
    std::vector<DRW_RawDxfObject>& output,
    std::vector<std::uint32_t>& materialHandles, bool debug) {
    static constexpr std::size_t kMaxProxyHistoryObjects = 3u;
    const auto reject = [&](const char* reason, std::uint32_t handle = 0,
                            std::size_t depth = 0) {
        if (debug) {
            std::cerr << "ACDS history graph rejected: modeler="
                      << proxyHandleString(modeler.handle)
                      << " history="
                      << proxyHandleString(modeler.m_historyHandle)
                      << " handle=" << proxyHandleString(handle)
                      << " depth=" << depth << " reason=" << reason << '\n';
        }
        return false;
    };
    if (modeler.m_historyHandle == 0 || modeler.handle == 0)
        return reject("missing modeler or history handle");

    // A DWG class number is assigned per drawing, not fixed by the object
    // type. Bind every proxy body to the independently parsed CLASSES record
    // instead of accepting a familiar numeric class-ID triple by coincidence.
    if (!data.dwgClassCoverage.m_complete
        || data.dwgClassCoverage.m_status
               != DRW_DwgClassCoverageStatus::FinalizedComplete) {
        return reject("source CLASSES coverage is incomplete");
    }

    struct ProxyClass {
        const char* recordName;
        const char* className;
        const char* subclass;
    };
    const auto proxyClassForSubclass = [](const std::string& subclass,
                                          ProxyClass& result) {
        if (subclass == "cn:AcDbShHistory") {
            result = {"ACSH_HISTORY_CLASS", "AcDbShHistory",
                      "cn:AcDbShHistory"};
            return true;
        }
        if (subclass == "cn:AcDbEvalGraph") {
            result = {"ACAD_EVALUATION_GRAPH", "AcDbEvalGraph",
                      "cn:AcDbEvalGraph"};
            return true;
        }
        if (subclass == "cn:AcDbShCone") {
            result = {"ACSH_CONE_CLASS", "AcDbShCone", "cn:AcDbShCone"};
            return true;
        }
        if (subclass == "cn:AcDbShBox") {
            result = {"ACSH_BOX_CLASS", "AcDbShBox", "cn:AcDbShBox"};
            return true;
        }
        if (subclass == "cn:AcDbShExtrusion") {
            result = {"ACSH_EXTRUSION_CLASS", "AcDbShExtrusion",
                      "cn:AcDbShExtrusion"};
            return true;
        }
        return false;
    };
    const auto sourceClassIdFor = [&data](const ProxyClass& proxyClass,
                                          std::int32_t& sourceClassId) {
        sourceClassId = 0;
        for (const DRW_DwgClassCoverageEntry& entry :
             data.dwgClassCoverage.m_entries) {
            if (entry.m_recordName != proxyClass.recordName
                || entry.m_className != proxyClass.className) {
                continue;
            }
            if (sourceClassId != 0
                || entry.m_state != DRW_DwgClassCoverageState::Published
                || entry.m_entityFlagRaw != 0x1F3
                || entry.m_classNumber < 500) {
                return false;
            }
            sourceClassId = entry.m_classNumber;
        }
        return sourceClassId != 0;
    };

    const std::size_t outputStart = output.size();
    std::array<ProxyClass, kMaxProxyHistoryObjects> expectedClasses{{
        {"ACSH_HISTORY_CLASS", "AcDbShHistory", "cn:AcDbShHistory"},
        {"ACAD_EVALUATION_GRAPH", "AcDbEvalGraph", "cn:AcDbEvalGraph"},
        {nullptr, nullptr, nullptr}}};
    std::array<std::int32_t, kMaxProxyHistoryObjects> sourceClassIds{{
        0, 0, 0}};
    if (!sourceClassIdFor(expectedClasses[0], sourceClassIds[0])
        || !sourceClassIdFor(expectedClasses[1], sourceClassIds[1])) {
        return reject("history/evaluation source class metadata is unqualified");
    }

    using HandleOwner = std::pair<std::uint32_t, std::uint32_t>;
    std::array<HandleOwner, kMaxProxyHistoryObjects> pending{};
    std::size_t pendingCount = 1u;
    pending[0] = {modeler.m_historyHandle, modeler.handle};
    std::array<HandleOwner, kMaxProxyHistoryObjects> expectedOwners{};
    std::size_t expectedOwnerCount = 0u;
    try {
        while (pendingCount != 0u) {
            if (output.size() - outputStart >= kMaxProxyHistoryObjects)
                return reject("history closure exceeds three objects",
                              pending[pendingCount - 1u].first,
                              output.size() - outputStart);
            const HandleOwner current = pending[--pendingCount];
            const std::uint32_t handle = current.first;
            std::size_t priorOwner = expectedOwnerCount;
            for (std::size_t index = 0; index < expectedOwnerCount; ++index) {
                if (expectedOwners[index].first == handle) {
                    priorOwner = index;
                    break;
                }
            }
            if (priorOwner != expectedOwnerCount) {
                if (expectedOwners[priorOwner].second != current.second)
                    return reject("proxy has conflicting expected owners",
                                  handle, output.size() - outputStart);
                continue;
            }
            if (expectedOwnerCount == expectedOwners.size())
                return reject("history closure exceeds three objects", handle,
                              output.size() - outputStart);
            expectedOwners[expectedOwnerCount++] = current;

            const auto found = byHandle.find(handle);
            if (found == byHandle.end()
                || found->second->parentHandle != current.second) {
                if (debug && found != byHandle.end()) {
                    const DRW_ProxyObject& candidate = *found->second;
                    std::cerr << "  proxy candidate for "
                              << proxyHandleString(handle)
                              << " expectedOwner="
                              << proxyHandleString(current.second)
                              << " [owner="
                              << proxyHandleString(candidate.parentHandle)
                              << " class=" << candidate.m_proxyClassId
                              << " subclass=" << candidate.m_proxySubclass
                              << " refs=" << candidate.m_objectIdRefs.size();
                    for (const DRW_ProxyObjectIdRef& ref :
                         candidate.m_objectIdRefs) {
                        std::cerr << ',' << ref.m_dxfCode << ':'
                                  << proxyHandleString(ref.m_handle);
                    }
                    std::cerr << "]\n";
                }
                return reject("proxy is missing, duplicated, or has wrong owner",
                              handle, output.size() - outputStart);
            }
            const DRW_ProxyObject& proxy = *found->second;
            const std::size_t depth = output.size() - outputStart;
            if (depth + 1u == kMaxProxyHistoryObjects
                && !proxyClassForSubclass(proxy.m_proxySubclass,
                    expectedClasses[depth])) {
                return reject("terminal history class is unsupported", handle,
                              depth);
            }
            if (depth >= kMaxProxyHistoryObjects
                || !proxy.m_hasProxyClassId
                || !sourceClassIdFor(expectedClasses[depth],
                                     sourceClassIds[depth])
                || (depth + 1u == kMaxProxyHistoryObjects
                    && (sourceClassIds[kMaxProxyHistoryObjects - 1u]
                            == sourceClassIds[0]
                        || sourceClassIds[kMaxProxyHistoryObjects - 1u]
                            == sourceClassIds[1]))
                || proxy.m_proxyClassId != sourceClassIds[depth]
                || proxy.m_proxySubclass != expectedClasses[depth].subclass
                || proxy.m_objectIdRefs.size() != 1u) {
                return reject("proxy identity, ordinal, or reference shape is unsupported",
                              handle, depth);
            }

            DRW_RawDxfObject raw;
            if (!makeRawProxyObject(proxy, proxy.m_proxyClassId, raw))
                return reject("proxy object fields cannot be re-emitted",
                              handle, depth);
            output.push_back(std::move(raw));

            const DRW_ProxyObjectIdRef& reference =
                proxy.m_objectIdRefs.front();
            if (reference.m_handle == 0
                || reference.m_handle
                       > std::numeric_limits<std::uint32_t>::max()) {
                return reject("history object reference is invalid", handle,
                              depth);
            }
            const std::uint32_t target =
                static_cast<std::uint32_t>(reference.m_handle);
            if (depth + 1u < kMaxProxyHistoryObjects) {
                if (reference.m_dxfCode != 360
                    || byHandle.find(target) == byHandle.end()) {
                    return reject("history link does not target a proxy object",
                                  handle, depth);
                }
                if (pendingCount == pending.size())
                    return reject("history closure exceeds three objects",
                                  target, depth + 1u);
                pending[pendingCount++] = {target, handle};
                continue;
            }

            if (reference.m_dxfCode != 340
                || byHandle.find(target) != byHandle.end())
                return reject("terminal link is not a material reference",
                              handle, depth);
            std::size_t materialMatches = 0;
            for (const DRW_Material& material : data.materials) {
                if (material.handle == target)
                    ++materialMatches;
            }
            if (materialMatches != 1u)
                return reject("terminal material target is missing or ambiguous",
                              handle, depth);
            if (std::find(materialHandles.begin(), materialHandles.end(),
                          target) == materialHandles.end()) {
                materialHandles.push_back(target);
            }
        }
    } catch (...) {
        return reject("exception while validating proxy graph");
    }
    if (output.size() - outputStart != kMaxProxyHistoryObjects)
        return reject("proxy graph has an incomplete closure",
                      modeler.m_historyHandle, output.size() - outputStart);
    return true;
}

bool configureAcdsMaterialDictionary(
    const dx_data& data, const std::vector<std::uint32_t>& referencedMaterials,
    std::vector<DRW_Dictionary>& namedDictionaries,
    std::vector<std::pair<std::string, std::string>>& rootEntries,
    std::vector<std::uint32_t>& materialHandles) {
    if (referencedMaterials.empty())
        return true;
    std::unordered_set<std::uint32_t> required(referencedMaterials.begin(),
                                                referencedMaterials.end());
    const DRW_Dictionary* materialDictionary = nullptr;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        // R2010+ DWG readers do not publish the implicit NamedObjectsDictionary
        // body (handle C). Reconstruct only ACAD_MATERIAL when one complete
        // root-owned dictionary has entries that all resolve uniquely to
        // typed MATERIAL objects and includes every history reference.
        if (dictionary.handle == 0 || dictionary.handle == 0xCu
            || dictionary.handle == 0xDu || dictionary.parentHandle != 0xCu
            || !dictionary.hasCompleteDwgEntries()
            || dictionary.m_entries.empty()) {
            continue;
        }

        std::unordered_set<std::uint32_t> entries;
        bool matchesMaterials = true;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (entry.m_handle == 0 || !entries.insert(entry.m_handle).second) {
                matchesMaterials = false;
                break;
            }
            std::size_t matches = 0;
            for (const DRW_Material& material : data.materials) {
                if (material.handle == entry.m_handle)
                    ++matches;
            }
            if (matches != 1u) {
                matchesMaterials = false;
                break;
            }
        }
        if (!matchesMaterials
            || !std::all_of(required.begin(), required.end(),
                            [&entries](std::uint32_t handle) {
                                return entries.count(handle) != 0;
                            })) {
            continue;
        }
        if (materialDictionary != nullptr)
            return false;
        materialDictionary = &dictionary;
    }
    if (materialDictionary == nullptr)
        return false;

    for (const DRW_Dictionary::Entry& entry : materialDictionary->m_entries)
        materialHandles.push_back(entry.m_handle);
    namedDictionaries.push_back(*materialDictionary);
    rootEntries.emplace_back("ACAD_MATERIAL",
                             proxyHandleString(materialDictionary->handle));
    return true;
}

bool configureDxfMaterialDictionary(
    const dx_data& data, DRW::Version targetVersion,
    std::vector<DRW_Dictionary>& namedDictionaries,
    std::vector<std::pair<std::string, std::string>>& rootEntries,
    std::vector<std::uint32_t>& materialHandles, std::string& failure,
    const std::map<std::uint32_t,UTF8STRING>* outputNames=nullptr) {
    const auto reject = [&failure](const char* reason) {
        failure = reason;
        return false;
    };
    namedDictionaries.clear();
    rootEntries.clear();
    materialHandles.clear();
    if (data.sourceFormat != dx_source_format::DXF)
        return true;

    bool hasMaterialReference = false;
    const auto inspectTypedEntities = [&hasMaterialReference](
            const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity != nullptr && entity->material != 0)
                hasMaterialReference = true;
        }
        return true;
    };
    if (!inspectTypedEntities(data.mBlock))
        return reject("unable to inspect typed entity material references");
    for (const dx_ifaceBlock* block : data.blocks) {
        if (!inspectTypedEntities(block))
            return reject("unable to inspect typed entity material references");
    }

    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& handle) {
        if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
            return false;
        const std::string_view text(value.c_str());
        if (text.empty() || text.size() > 8u)
            return false;
        std::uint32_t parsed = 0;
        const auto result = std::from_chars(text.data(),
                                            text.data() + text.size(),
                                            parsed, 16);
        if (result.ec != std::errc{}
            || result.ptr != text.data() + text.size())
            return false;
        handle = parsed;
        return true;
    };
    const auto rawMaterialIdentityMatches = [&parseHandle](
            const DRW_RawDxfObject& raw) {
        std::size_t selfHandleCount = 0;
        std::size_t ownerHandleCount = 0;
        int applicationDepth = 0;
        bool inXdata = false;
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() == 102) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                const std::string_view marker(group.c_str());
                if (marker.size() > 1u && marker.front() == '{') {
                    ++applicationDepth;
                } else if (marker == "}" && applicationDepth != 0) {
                    --applicationDepth;
                } else {
                    return false;
                }
                continue;
            }
            if (applicationDepth != 0)
                continue;
            if (group.code() == 1001) {
                inXdata = true;
                continue;
            }
            if (inXdata && group.code() >= 1000 && group.code() <= 1071)
                continue;
            inXdata = false;
            if (group.code() != 5 && group.code() != 330)
                continue;
            std::uint32_t handle = 0;
            if (!parseHandle(group, handle))
                return false;
            const bool selfHandle = group.code() == 5;
            std::size_t& count = selfHandle
                ? selfHandleCount : ownerHandleCount;
            const std::uint32_t expected = selfHandle
                ? raw.handle : raw.parentHandle;
            if (++count != 1u || handle != expected)
                return false;
            if (raw.hasRawValues) {
                if (index >= raw.rawValues.size())
                    return false;
                DRW_Variant rawValue(5, raw.rawValues[index]);
                std::uint32_t sourceHandle = 0;
                if (!parseHandle(rawValue, sourceHandle)
                    || sourceHandle != expected)
                    return false;
            }
        }
        return applicationDepth == 0 && selfHandleCount == 1u
            && ownerHandleCount == 1u;
    };
    const auto scanRawEntityMaterialReferences = [&parseHandle](
            const dx_ifaceBlock* block, const auto& visitor) {
        if (block == nullptr)
            return true;
        for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
            int applicationDepth = 0;
            bool inXdata = false;
            bool inAcDbEntitySubclass = false;
            for (const DRW_Variant& group : event.record.groups) {
                if (group.code() == 102) {
                    if (group.type() != DRW_Variant::STRING
                        || group.c_str() == nullptr)
                        return false;
                    const std::string_view marker(group.c_str());
                    if (marker.size() > 1u && marker.front() == '{') {
                        ++applicationDepth;
                    } else if (marker == "}" && applicationDepth != 0) {
                        --applicationDepth;
                    } else {
                        return false;
                    }
                    continue;
                }
                if (applicationDepth != 0)
                    continue;
                if (group.code() == 1001) {
                    inXdata = true;
                    continue;
                }
                if (inXdata && group.code() >= 1000
                    && group.code() <= 1071)
                    continue;
                inXdata = false;
                if (group.code() == 100) {
                    if (group.type() != DRW_Variant::STRING
                        || group.c_str() == nullptr)
                        return false;
                    inAcDbEntitySubclass =
                        std::string_view(group.c_str()) == "AcDbEntity";
                    continue;
                }
                if (group.code() != 347)
                    continue;
                std::uint32_t handle = 0;
                if (!inAcDbEntitySubclass
                    || !parseHandle(group, handle) || !visitor(handle))
                    return false;
            }
            if (applicationDepth != 0)
                return false;
        }
        return true;
    };
    const auto inspectRawMaterialReferences = [&hasMaterialReference](
            std::uint32_t handle) {
        hasMaterialReference = hasMaterialReference || handle != 0;
        return true;
    };
    if (!scanRawEntityMaterialReferences(data.mBlock,
                                         inspectRawMaterialReferences))
        return reject("raw entity has malformed framing or group-347 handle");
    for (const dx_ifaceBlock* block : data.blocks) {
        if (!scanRawEntityMaterialReferences(
                block, inspectRawMaterialReferences))
            return reject("raw entity has malformed framing or group-347 handle");
    }

    if (data.materials.empty() && data.rawMaterialObjects.empty()
        && !hasMaterialReference)
        return true;
    if (targetVersion != data.sourceVersion
        || targetVersion < DRW::AC1021 || targetVersion > DRW::AC1032)
        return reject("MATERIAL replay requires the exact AC1021-AC1032 source profile");
    if (!data.hasSingleSuccessfulMaterialImport())
        return reject("typed/raw MATERIAL import receipt is incomplete or ambiguous");
    if (data.materials.empty() || data.rawMaterialObjects.empty()
        || data.materials.size() != data.rawMaterialObjects.size()
        || data.materials.size() > DRW_Dictionary::kMaxEntries)
        return reject("MATERIAL carrier inventory is incomplete or exceeds the dictionary limit");
    if (!data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || !data.namedObjectDictionary.hasCompleteDxfEntries())
        return reject("MATERIAL replay requires a complete Named Objects Dictionary");

    try {
        const DRW_Dictionary::Entry* materialRootEntry = nullptr;
        std::size_t materialRootEntryCount = 0;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (normalizedObjectName(entry.m_name) != "ACAD_MATERIAL")
                continue;
            materialRootEntry = &entry;
            ++materialRootEntryCount;
        }
        if (materialRootEntryCount != 1u || materialRootEntry == nullptr
            || materialRootEntry->m_handle == 0
            || materialRootEntry->m_handle == DRW::NoHandle)
            return reject("MATERIAL graph requires exactly one ACAD_MATERIAL NOD entry");
        if (std::count_if(data.namedObjectDictionary.m_entries.begin(),
                          data.namedObjectDictionary.m_entries.end(),
                [materialRootEntry](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == materialRootEntry->m_handle;
                }) != 1)
            return reject("ACAD_MATERIAL dictionary is aliased by another NOD key");

        const DRW_Dictionary* materialDictionary = nullptr;
        std::size_t dictionaryMatches = 0;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != materialRootEntry->m_handle)
                continue;
            materialDictionary = &dictionary;
            ++dictionaryMatches;
        }
        if (dictionaryMatches != 1u || materialDictionary == nullptr
            || materialDictionary->parentHandle
                   != data.namedObjectDictionary.handle
            || !materialDictionary->hasCompleteDxfEntries()
            || materialDictionary->m_entries.size() != data.materials.size())
            return reject("ACAD_MATERIAL target is not one complete NOD-owned dictionary covering every MATERIAL");

        std::unordered_map<std::uint32_t, const DRW_Material*> materialsByHandle;
        materialsByHandle.reserve(data.materials.size());
        for (const DRW_Material& material : data.materials) {
            if (material.handle == 0 || material.handle == DRW::NoHandle
                || material.parentHandle != materialDictionary->handle
                || !materialsByHandle.emplace(material.handle, &material).second)
                return reject("typed MATERIAL identity or dictionary owner is invalid");
        }
        std::unordered_set<std::uint32_t> dictionaryTargets;
        std::unordered_set<std::string> dictionaryNames;
        dictionaryTargets.reserve(materialDictionary->m_entries.size());
        dictionaryNames.reserve(materialDictionary->m_entries.size());
        for (const DRW_Dictionary::Entry& entry :
             materialDictionary->m_entries) {
            const std::string key = normalizedObjectName(entry.m_name);
            const auto material = materialsByHandle.find(entry.m_handle);
            if (key.empty() || entry.m_handle == 0
                || entry.m_handle == DRW::NoHandle
                || !dictionaryNames.insert(key).second
                || !dictionaryTargets.insert(entry.m_handle).second
                || material == materialsByHandle.end()
                || normalizedObjectName(outputNames && outputNames->count(entry.m_handle)
                    ? outputNames->at(entry.m_handle) : material->second->m_name) != key)
                return reject("ACAD_MATERIAL entry is empty, duplicated, or does not resolve to one typed MATERIAL");
        }

        std::unordered_set<std::uint32_t> rawTargets;
        rawTargets.reserve(data.rawMaterialObjects.size());
        for (const DRW_RawDxfObject& raw : data.rawMaterialObjects) {
            if (normalizedObjectName(raw.name) != "MATERIAL"
                || raw.m_version != data.sourceVersion
                || raw.handle == 0 || raw.handle == DRW::NoHandle
                || raw.parentHandle != materialDictionary->handle
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size())
                || !rawMaterialIdentityMatches(raw)
                || materialsByHandle.count(raw.handle) != 1u
                || !rawTargets.insert(raw.handle).second)
                return reject("raw MATERIAL carrier does not match one dictionary-owned typed record");
        }
        if (dictionaryTargets != rawTargets
            || dictionaryTargets.size() != materialsByHandle.size())
            return reject("ACAD_MATERIAL dictionary does not cover every paired raw/typed MATERIAL exactly once");

        const auto requireMaterial = [&materialsByHandle](
                std::uint32_t handle) {
            return handle == 0 || materialsByHandle.count(handle) == 1u;
        };
        const auto validateTypedReferences = [&requireMaterial](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity != nullptr && !requireMaterial(entity->material))
                    return false;
            }
            return true;
        };
        if (!validateTypedReferences(data.mBlock))
            return reject("typed entity group-347 reference does not resolve to an emitted MATERIAL");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!validateTypedReferences(block))
                return reject("typed entity group-347 reference does not resolve to an emitted MATERIAL");
        }
        const auto validateRawReference = [&requireMaterial](
                std::uint32_t handle) {
            return requireMaterial(handle);
        };
        if (!scanRawEntityMaterialReferences(data.mBlock,
                                             validateRawReference))
            return reject("raw entity group-347 reference does not resolve to an emitted MATERIAL");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!scanRawEntityMaterialReferences(block,
                                                 validateRawReference))
                return reject("raw entity group-347 reference does not resolve to an emitted MATERIAL");
        }

        materialHandles.reserve(dictionaryTargets.size());
        for (const DRW_Dictionary::Entry& entry :
             materialDictionary->m_entries)
            materialHandles.push_back(entry.m_handle);
        namedDictionaries.push_back(*materialDictionary);
        rootEntries.emplace_back(materialRootEntry->m_name,
                                 proxyHandleString(materialDictionary->handle));
        return true;
    } catch (...) {
        namedDictionaries.clear();
        rootEntries.clear();
        materialHandles.clear();
        return reject("ACAD_MATERIAL graph inventory allocation failed");
    }
}

bool appendAcdsDataSection(
    const dx_data& data, DRW::Version outputVersion,
    const std::vector<DRW_RawDxfSection>& sourceSections,
    std::vector<DRW_RawDxfSection>& projectedSections,
    bool& appended, bool debug) {
    projectedSections.clear();
    appended = false;
    bool hasExistingAcdsData = false;
    for (const DRW_RawDxfSection& section : sourceSections) {
        if (section.m_name == "ACDSDATA"
            || section.m_name == "acdsdata") {
            hasExistingAcdsData = true;
            break;
        }
    }

    std::vector<const DRW_ModelerGeometry*> linkedModelers;
    std::unordered_set<std::uint32_t> linkedHandles;
    const auto hasConsistentOwner = [&data](const DRW_Entity& entity,
                                             const dx_ifaceBlock* block) {
        if (entity.parentHandle == 0
            || entity.parentHandle == DRW::NoHandle)
            return true;

        if (block == data.mBlock) {
            const char* expectedName = entity.space == DRW::PaperSpace
                ? "*PAPER_SPACE" : "*MODEL_SPACE";
            bool matchedRecord = false;
            for (const DRW_Block_Record& record : data.blockRecords) {
                if (record.handle != entity.parentHandle)
                    continue;
                if (layoutSymbolKey(record.name) != expectedName)
                    return false;
                matchedRecord = true;
            }
            if (matchedRecord)
                return true;
            const std::uint32_t fixedHandle =
                entity.space == DRW::PaperSpace
                    ? DRW::DxfPaperSpaceBlockRecordHandle
                    : DRW::DxfModelSpaceBlockRecordHandle;
            return entity.parentHandle == fixedHandle;
        }

        if (block == nullptr)
            return false;
        const std::string expectedName = layoutSymbolKey(block->name);
        bool matchedRecord = false;
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (record.handle != entity.parentHandle)
                continue;
            if (layoutSymbolKey(record.name) != expectedName)
                return false;
            matchedRecord = true;
        }
        if (matchedRecord)
            return true;
        return block->parentHandle != 0
            && block->parentHandle != DRW::NoHandle
            && entity.parentHandle == block->parentHandle;
    };
    const auto inspectBlock = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr)
                continue;
            const bool carriesDataStorage = entity->hasDataStorageRecord
                || entity->hasDataStorageBinaryData()
                || !entity->dataStorageData.empty();
            if (!carriesDataStorage)
                continue;
            if (!hasConsistentOwner(*entity, block))
                return false;
            if (entity->eType != DRW::E3DSOLID
                && entity->eType != DRW::REGION) {
                return false;
            }
            const auto* modeler =
                static_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler->handle == 0
                || !linkedHandles.insert(modeler->handle).second) {
                return false;
            }
            linkedModelers.push_back(modeler);
        }
        return true;
    };

    if (!inspectBlock(data.mBlock))
        return false;
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block == data.mBlock)
            continue;
        if (!inspectBlock(block))
            return false;
    }

    if (data.dataStorageSections.empty())
        return linkedModelers.empty();
    if (data.dataStorageSections.size() != 1u)
        return false;
    const DRW_DataStorageSection& storage = data.dataStorageSections.front();
    if (storage.records.empty() && linkedModelers.empty())
        return true;
    AcdsOutputSchemaRoles schemaRoles;
    const bool schemasQualified =
        matchesQualifiedR2013PlusAcdsSchemas(storage, schemaRoles);
    if (debug && !schemasQualified) {
        std::cerr << "ACDS schema fingerprint details: declared="
                  << storage.schemaCount << " decoded=" << storage.schemas.size()
                  << " propertyNames=" << storage.schemaPropertyNameCount
                  << '/' << storage.schemaPropertyNames.size() << '\n';
        for (std::size_t index = 0;
             index < storage.schemaPropertyNames.size(); ++index) {
            std::cerr << "  property-name[" << index << "]="
                      << storage.schemaPropertyNames[index] << '\n';
        }
        for (const DRW_DataStorageSchema& schema : storage.schemas) {
            std::cerr << "  schema[" << schema.index << "] segment="
                      << schema.segmentIndex << " indexes=";
            for (std::uint64_t value : schema.indexes)
                std::cerr << value << ',';
            std::cerr << " properties=";
            for (const DRW_DataStorageSchemaProperty& property :
                 schema.properties) {
                std::cerr << '[' << property.name << " index="
                          << property.nameIndex << " type=" << property.type
                          << " flags=" << property.flags << " unknown="
                          << property.unknown1 << '/' << property.unknown2
                          << " count=" << property.valueCount << " values=";
                for (const std::vector<std::uint8_t>& value : property.values) {
                    std::cerr << '{';
                    for (std::uint8_t byte : value)
                        std::cerr << static_cast<unsigned>(byte) << ',';
                    std::cerr << '}';
                }
                std::cerr << ']';
            }
            std::cerr << '\n';
        }
        for (const DRW_DataStorageRecord& record : storage.records) {
            std::cerr << "  record handle=" << record.handleKey
                      << " schemaIndex=" << record.schemaIndex
                      << " bytes=" << record.payload.size()
                      << " marker=" << record.hasPayloadMarker
                      << " markerSection=" << record.payloadMarkerSection
                      << '\n';
        }
    }
    if (hasExistingAcdsData || !isR2013PlusAcdsDxfVersion(outputVersion)
        || storage.m_name != "AcDb:AcDsPrototype_1b"
        || storage.m_version != outputVersion || storage.parseFailed
        || !storage.structurallyValid || !storage.replayAllowed
        || !storage.payloadsRetained
        || !schemasQualified
        || !storage.duplicateRecordHandleKeys.empty()
        || storage.records.size() < linkedModelers.size()) {
        if (debug) {
            std::cerr << "ACDS projection rejected: output="
                      << static_cast<int>(outputVersion)
                      << " existingSection=" << hasExistingAcdsData
                      << " storageName=" << storage.m_name
                      << " storageVersion="
                      << static_cast<int>(storage.m_version)
                      << " parsed=" << !storage.parseFailed
                      << " structurallyValid=" << storage.structurallyValid
                      << " replayAllowed=" << storage.replayAllowed
                      << " payloadsRetained=" << storage.payloadsRetained
                      << " schemasQualified=" << schemasQualified
                      << " duplicateKeys="
                      << storage.duplicateRecordHandleKeys.size()
                      << " records=" << storage.records.size()
                      << " linkedModelers=" << linkedModelers.size()
                      << '\n';
        }
        return false;
    }

    std::unordered_map<std::uint32_t, const DRW_ModelerGeometry*> byHandle;
    for (const DRW_ModelerGeometry* modeler : linkedModelers) {
        if (modeler == nullptr || !modeler->hasDataStorageBinaryData()
            || !modeler->hasDataStorageRecord || modeler->m_isEmpty
            || !modeler->m_hasModelerData
            || !modeler->m_dwgAcisPayload.empty()
            || modeler->dataStorageHandle != modeler->handle
            || modeler->dataStorageHandleKey.empty()
            || modeler->dataStorageData.empty()
            || modeler->dataStorageData.size()
                   > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
            || !hasSabSignature(modeler->dataStorageData)
            || !byHandle.emplace(modeler->handle, modeler).second) {
            return false;
        }
    }

    std::unordered_set<std::string> recordKeys;
    std::unordered_set<std::uint32_t> matchedModelers;
    std::size_t thumbnailCount = 0;
    for (const DRW_DataStorageRecord& record : storage.records) {
        if (!record.isHandleSafe
            || record.handle == 0 || record.handleKey.empty()
            || !recordKeys.insert(record.handleKey).second
            || record.payload.empty()
            || record.payload.size() > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
            || record.dataByteLength != record.payload.size()) {
            return false;
        }
        if (record.isBlobReference) {
            // ODA 5.4.1 24.2.2.3/.3.1: blob pages store one logical byte
            // array. Emit its already-decoded bytes, never its page descriptor.
            // Partial retention or inconsistent public page metadata is not
            // evidence that the complete logical payload is available.
            if (!record.blobPayloadRetained
                || record.blobTotalByteLength != record.payload.size()
                || record.blobPageCount == 0u
                || record.blobPageCount > DRW_DataStorageConst::HARD_MAX_ENTRIES
                || record.blobPages.size() != record.blobPageCount
                || record.blobPages.size() > record.payload.size())
                return false;
            std::size_t pageBytes = 0u;
            for (const auto& page : record.blobPages) {
                if (page.byteLength == 0u
                    || page.byteLength > DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE
                    || page.byteLength > record.payload.size() - pageBytes)
                    return false;
                pageBytes += page.byteLength;
            }
            if (pageBytes != record.payload.size())
                return false;
        }
        if (record.schemaIndex == schemaRoles.thumbnailSchemaIndex
            && !record.hasPayloadMarker
            && hasPngSignature(record.payload)) {
            // DataStorage schema 0 is the independently verified
            // Thumbnail_Data property. Preserve layout thumbnails as
            // unowned ACDSDATA records; their handles do not name modelers.
            ++thumbnailCount;
            continue;
        }
        if (record.schemaIndex != schemaRoles.modelerSchemaIndex)
            return false;
        if (!record.hasPayloadMarker
            || record.payloadMarkerLength == 0u
            || record.payloadMarkerOffset > record.payload.size()
            || record.payloadMarkerLength
                   > record.payload.size() - record.payloadMarkerOffset) {
            return false;
        }
        if (record.handle > std::numeric_limits<std::uint32_t>::max())
            return false;
        const auto linked = byHandle.find(static_cast<std::uint32_t>(record.handle));
        if (linked == byHandle.end()
            || linked->second->dataStorageHandleKey != record.handleKey
            || linked->second->dataStorageData != record.payload
            || !hasSabSignature(record.payload)
            || !matchedModelers.insert(linked->first).second) {
            return false;
        }
    }
    if (matchedModelers.size() != linkedModelers.size()
        || storage.orphanRecordCount > thumbnailCount
        || storage.unboundRecordCount
               != thumbnailCount - storage.orphanRecordCount
        || storage.records.size() != linkedModelers.size() + thumbnailCount)
        return false;

    DRW_RawDxfSection section;
    section.m_name = "ACDSDATA";
    section.m_version = outputVersion;
    section.m_groups.emplace_back(70, 2);
    section.m_groups.emplace_back(71, 2);

    addAcdsSchemaHeader(section, 0, "AcDb_Thumbnail_Schema",
                        "Thumbnail_Data");
    addAcdsSchemaAttributes(section, 0);
    addAcdsSchemaHeader(section, 1, "AcDb3DSolid_ASM_Data", "ASM_Data");
    addAcdsSchemaAttributes(section, 1);
    addAcdsMarkerSchema(section, 2,
                        "AcDbDs::TreatedAsObjectDataSchema",
                        "AcDbDs::TreatedAsObjectData");
    addAcdsMarkerSchema(section, 3, "AcDbDs::LegacySchema",
                        "AcDbDs::Legacy");
    addAcdsMarkerSchema(section, 4, "AcDbDs::IndexedPropertySchema",
                        "AcDs:Indexable");
    section.m_groups.emplace_back(0, "ACDSSCHEMA");
    section.m_groups.emplace_back(90, 5);
    section.m_groups.emplace_back(1, "AcDbDs::HandleAttributeSchema");
    section.m_groups.emplace_back(2, "AcDbDs::HandleAttribute");
    section.m_groups.emplace_back(280, 7);
    section.m_groups.emplace_back(91, 1);
    section.m_groups.emplace_back(284, 1);

    static constexpr char hexDigits[] = "0123456789ABCDEF";
    constexpr std::size_t bytesPerChunk = 127u;
    for (const DRW_DataStorageRecord& record : storage.records) {
        if (record.payload.size() > static_cast<std::size_t>(
                std::numeric_limits<std::int32_t>::max())) {
            return false;
        }
        section.m_groups.emplace_back(0, "ACDSRECORD");
        const bool isThumbnail =
            record.schemaIndex == schemaRoles.thumbnailSchemaIndex
            && !record.hasPayloadMarker;
        section.m_groups.emplace_back(90, isThumbnail ? 0 : 1);
        section.m_groups.emplace_back(2, "AcDbDs::ID");
        section.m_groups.emplace_back(280, 10);
        section.m_groups.emplace_back(320, record.handleKey);
        section.m_groups.emplace_back(2,
            isThumbnail ? "Thumbnail_Data" : "ASM_Data");
        section.m_groups.emplace_back(280, 15);
        section.m_groups.emplace_back(94,
            static_cast<std::int32_t>(record.payload.size()));
        for (std::size_t offset = 0; offset < record.payload.size();
             offset += bytesPerChunk) {
            const std::size_t count = std::min(
                bytesPerChunk, record.payload.size() - offset);
            std::string hex;
            hex.reserve(count * 2u);
            for (std::size_t index = 0; index < count; ++index) {
                const std::uint8_t value = record.payload[offset + index];
                hex.push_back(hexDigits[value >> 4u]);
                hex.push_back(hexDigits[value & 0x0fu]);
            }
            section.m_groups.emplace_back(310, std::move(hex));
        }
    }
    try {
        projectedSections = sourceSections;
        projectedSections.push_back(std::move(section));
    } catch (...) {
        projectedSections.clear();
        return false;
    }
    appended = true;
    return true;
}

} // namespace
