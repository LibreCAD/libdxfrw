namespace {
bool parseModelerVersionFrame(bool empty, std::uint16_t modelerVersion,
                              bool expectedSuccess) {
    std::vector<std::uint8_t> bytes;
    if (!buildModelerVersionFrame(empty, modelerVersion, bytes))
        return false;

    dwgBuffer buffer(bytes.data(), bytes.size());
    LocalModelerGeometry parsed(DRW::E3DSOLID);
    const bool parseSucceeded = parsed.parseDwg(DRW::AC1018, &buffer);
    if (parseSucceeded != expectedSuccess)
        return false;
    if (!expectedSuccess) {
        return !buffer.isGood() && parsed.handle == DRW::NoHandle
            && parsed.m_modelerVersion == 0 && parsed.m_rawBytes.empty()
            && parsed.m_dwgAcisPayload.empty()
            && parsed.m_payloadRanges.empty();
    }
    if (parsed.m_isEmpty != empty || parsed.m_hasModelerData == empty)
        return false;
    return parsed.m_modelerVersion == (empty ? 0 : modelerVersion)
        && parsed.handle == 0x120u && parsed.m_dwgAcisPayload.empty()
        && parsed.m_payloadRanges.empty();
}

bool runModelerDwgVersionValidation() {
    if (!(parseModelerVersionFrame(true, 0, true)
        && parseModelerVersionFrame(false, 1, true)
        && parseModelerVersionFrame(false, 2, true)
        && parseModelerVersionFrame(false, 0, false)
        && parseModelerVersionFrame(false, 3, false)))
        return false;

    // A 2013+ entity advertises an external AcDs/SAB carrier. Its entity-local
    // BS must remain opaque rather than being mistaken for the SAB version;
    // this mirrors the independently observed AC1027 Cover.dwg decode where
    // the field reads as 168 and the linked AcDs record supplies SAB v2.
    std::vector<std::uint8_t> externalFrame;
    std::uint32_t externalHandleBits = 0;
    if (!buildModelerExternalSabFrame(168, true, externalFrame,
                                      externalHandleBits))
        return false;
    dwgBuffer externalBuffer(externalFrame.data(), externalFrame.size());
    LocalModelerGeometry external(DRW::E3DSOLID);
    if (!external.parseDwg(DRW::AC1027, &externalBuffer,
                           externalHandleBits)
        || !externalBuffer.isGood() || external.handle != 0x120u
        || !external.hasDataStorageBinaryData() || external.m_isEmpty
        || !external.m_hasModelerData || external.m_modelerVersion != 168
        || !external.m_dwgAcisPayload.empty()
        || !external.m_payloadRanges.empty()) {
        std::cerr << "modeler AC1027 external-carrier parse/check failed: good="
                  << externalBuffer.isGood()
                  << " handle=" << external.handle
                  << " hasDsData=" << external.hasDataStorageBinaryData()
                  << " version=" << external.m_modelerVersion << '\n';
        return false;
    }

    std::vector<std::uint8_t> unadvertisedFrame;
    std::uint32_t unadvertisedHandleBits = 0;
    if (!buildModelerExternalSabFrame(168, false, unadvertisedFrame,
                                      unadvertisedHandleBits))
        return false;
    dwgBuffer unadvertisedBuffer(unadvertisedFrame.data(),
                                 unadvertisedFrame.size());
    LocalModelerGeometry unadvertised(DRW::E3DSOLID);
    if (unadvertised.parseDwg(DRW::AC1027, &unadvertisedBuffer,
                              unadvertisedHandleBits)
        || unadvertisedBuffer.isGood()) {
        std::cerr << "modeler AC1027 unadvertised external version was accepted\n";
        return false;
    }

    static constexpr std::uint8_t marker[] = {
        0x0E, 0x03, 'E', 'n', 'd', 0x0E, 0x02, 'o', 'f',
        0x0E, 0x04, 'A', 'C', 'I', 'S', 0x0D, 0x04,
        'd', 'a', 't', 'a'};
    std::vector<std::uint8_t> sab = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e',
        0xFC, 0x53, 0x00, 0x00};
    sab.insert(sab.end(), std::begin(marker), std::end(marker));
    const std::vector<std::uint8_t> exactSab = sab;
    sab.insert(sab.end(), {0xA5, 0x5A}); // wireframe/body bytes after ACIS

    const auto checkVersion = [&](DRW::Version version) {
        const std::vector<std::uint8_t>& body =
            version == DRW::AC1018 ? exactSab : sab;
        std::vector<std::uint8_t> frame;
        std::uint32_t handleBits = 0;
        std::uint64_t payloadStartBit = 0;
        std::uint64_t bodyEndBit = 0;
        if (!buildModelerInlineSabFrame(version, body, frame, handleBits,
                                        &payloadStartBit, &bodyEndBit)) {
            std::cerr << "modeler inline SAB frame builder failed for version "
                      << static_cast<int>(version) << '\n';
            return false;
        }
        dwgBuffer buffer(frame.data(), frame.size());
        LocalModelerGeometry parsed(DRW::E3DSOLID);
        const bool parseSucceeded = parsed.parseDwg(version, &buffer, handleBits);
        if (!parseSucceeded || parsed.m_modelerVersion != 2
            || parsed.handle != 0x120u || parsed.m_dwgSourceVersion != version
            || parsed.m_dwgAcisPayload != exactSab
            || parsed.m_payloadRanges.size() != 1
            || parsed.m_payloadRanges.front().m_kind
                   != DRW_ModelerPayloadRange::Kind::Sab
            || parsed.m_payloadRanges.front().m_consistency
                   != DRW_ModelerPayloadRange::Consistency::Exact
            || parsed.m_payloadRanges.front().m_confidence
                   != DRW_ModelerPayloadRange::Confidence::Marker
            || parsed.m_payloadRanges.front().m_length != exactSab.size()
            || parsed.m_payloadRanges.front().m_offset
                   != static_cast<std::size_t>(payloadStartBit >> 3)
            || parsed.m_payloadRanges.front().m_bitOffset
                   != static_cast<std::uint8_t>(payloadStartBit & 7u)
            || payloadStartBit + exactSab.size() * 8u > bodyEndBit
            || !parsed.m_rawBytes.empty()
            || (version == DRW::AC1018 && buffer.getRawChar8() != 0xD7u)
            || !buffer.isGood()) {
            std::cerr << "modeler inline SAB parse/check failed: version="
                      << static_cast<int>(version)
                      << " parse=" << parseSucceeded
                      << " modeler-version=" << parsed.m_modelerVersion
                      << " handle=" << parsed.handle
                      << " payload=" << parsed.m_dwgAcisPayload.size()
                      << " expected=" << exactSab.size()
                      << " ranges=" << parsed.m_payloadRanges.size()
                      << " good=" << buffer.isGood() << '\n';
            return false;
        }

        // Ambiguous, missing, truncated, and text-SAT carriers remain a
        // successful typed read but never receive a qualified SAB payload.
        std::vector<std::uint8_t> ambiguous = exactSab;
        ambiguous.insert(ambiguous.end(), std::begin(marker), std::end(marker));
        std::vector<std::uint8_t> missingMarker{
            'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e',
            0xFC, 0x53, 0x00, 0x00};
        std::vector<std::uint8_t> truncatedMarker = missingMarker;
        truncatedMarker.insert(truncatedMarker.end(), std::begin(marker),
                               std::end(marker) - 1);
        std::vector<std::uint8_t> nonSab{
            'A', 'C', 'I', 'S', ' ', 'S', 'A', 'T', ' ', 'C', 'O', 'N', 'T', 'R', 'O', 'L'};
        nonSab.insert(nonSab.end(), std::begin(marker), std::end(marker));
        const auto rejectsExtraction = [version](
            const std::vector<std::uint8_t>& body) {
            std::vector<std::uint8_t> frameBytes;
            std::uint32_t frameHandleBits = 0;
            if (!buildModelerInlineSabFrame(version, body, frameBytes,
                                            frameHandleBits)) {
                std::cerr << "modeler negative frame builder failed for version "
                          << static_cast<int>(version) << '\n';
                return false;
            }
            dwgBuffer localBuffer(frameBytes.data(), frameBytes.size());
            LocalModelerGeometry local(DRW::E3DSOLID);
            const bool localParse = local.parseDwg(version, &localBuffer,
                                                   frameHandleBits);
            if (!localParse || !local.m_dwgAcisPayload.empty()
                || !local.m_payloadRanges.empty()
                || local.m_dwgSourceVersion != DRW::UNKNOWNV
                || (version == DRW::AC1018
                    && localBuffer.getRawChar8() != 0xD7u)
                || !localBuffer.isGood()) {
                std::cerr << "modeler negative parse failed: version="
                          << static_cast<int>(version)
                          << " parse=" << localParse
                          << " payload=" << local.m_dwgAcisPayload.size()
                          << " ranges=" << local.m_payloadRanges.size()
                          << '\n';
                return false;
            }
            // The dispatcher's opaque frame carrier must not be decoded as
            // SAB when no exact inline carrier was extracted.
            local.m_rawBytes = frameBytes;
            const bool decodeRejected = !local.decodeWireframe()
                && local.m_wireframe.empty();
            if (!decodeRejected)
                std::cerr << "modeler frame fallback was decoded\n";
            return decodeRejected;
        };
        return rejectsExtraction(ambiguous)
            && rejectsExtraction(missingMarker)
            && rejectsExtraction(truncatedMarker)
            && rejectsExtraction(nonSab);
    };
    return checkVersion(DRW::AC1018) && checkVersion(DRW::AC1021)
        && checkVersion(DRW::AC1024);
}

bool runAc1024Acis700SatDxfRoundTrip() {
    const auto failStage = [](const char *stage) {
        std::cerr << "AC1024 ACIS 700 DXF output check failed: " << stage
                  << '\n';
        return false;
    };
    std::vector<std::uint8_t> sab{
        'A','C','I','S',' ','B','i','n','a','r','y','F','i','l','e'};
    const auto putU32 = [&sab](std::uint32_t value) {
        for (unsigned shift = 0u; shift < 32u; shift += 8u)
            sab.push_back(static_cast<std::uint8_t>(value >> shift));
    };
    const auto putString = [&sab](std::uint8_t tag, const char *value,
                                  std::size_t length) {
        sab.push_back(tag);
        sab.push_back(static_cast<std::uint8_t>(length));
        sab.insert(sab.end(), value, value + length);
    };
    const auto putDouble = [&sab](double value) {
        sab.push_back(DRW_SabTag::Double);
        std::uint64_t bits = 0u;
        std::memcpy(&bits, &value, sizeof(value));
        for (unsigned shift = 0u; shift < 64u; shift += 8u)
            sab.push_back(static_cast<std::uint8_t>(bits >> shift));
    };
    putU32(700u);
    putU32(0u); // observed ACIS 700 zero-count profile; terminal required
    putU32(1u);
    putU32(0u);
    putString(DRW_SabTag::Str, "P", 1u);
    putString(DRW_SabTag::Str, "A", 1u);
    putString(DRW_SabTag::Str, "D", 1u);
    putDouble(1.0);
    putDouble(0.1);
    putDouble(0.01);
    putString(DRW_SabTag::EntityType, "body", 4u);
    sab.push_back(DRW_SabTag::BoolTrue);
    sab.push_back(DRW_SabTag::RecordEnd);
    putString(DRW_SabTag::EntityType, "End-of-ACIS-data", 16u);
    sab.push_back(DRW_SabTag::RecordEnd);

    DRW_SabData parsedSab;
    DRW_SabParseOutcome parseOutcome;
    if (!drw_parseSabWithOutcome(sab.data(), sab.size(), parsedSab,
                                 parseOutcome)
        || !parseOutcome.complete || !parseOutcome.terminalRecordSeen
        || parsedSab.header.version != 700
        || parsedSab.header.numRecords != 0
        || parsedSab.records.size() != 2u)
        return failStage("generated complete v700 SAB profile");
    std::vector<std::uint8_t> sat;
    if (!drw_convertSabToSatV1(sab.data(), sab.size(), DRW::AC1024, sat)
        || sat.empty())
        return failStage("convert generated v700 SAB to SAT 700");

    DRW_ModelerGeometry sourceModeler(DRW::E3DSOLID);
    sourceModeler.m_modelerVersion = 2u;
    sourceModeler.m_dwgSourceVersion = DRW::AC1024;
    sourceModeler.m_objectSize = static_cast<std::uint32_t>(
        55u + sab.size());
    sourceModeler.m_bodyBitSize = 29u;
    sourceModeler.m_hasModelerData = true;
    sourceModeler.m_rawBytes.resize(sourceModeler.m_objectSize, 0u);
    sourceModeler.m_dwgAcisPayload = sab;
    const std::string appIdName = "ACAD_OBJECT_CHANGE_GUID";
    sourceModeler.extData.push_back(
        std::make_shared<DRW_Variant>(1001, appIdName));
    DRW_ModelerPayloadRange range;
    range.m_kind = DRW_ModelerPayloadRange::Kind::Sab;
    range.m_section = DRW_ModelerPayloadRange::Section::Body;
    range.m_offset = 50u;
    range.m_bitOffset = 7u;
    range.m_length = sab.size();
    range.m_consistency = DRW_ModelerPayloadRange::Consistency::Exact;
    range.m_confidence = DRW_ModelerPayloadRange::Confidence::Marker;
    range.m_markerText =
        "End-of-ACIS-data (tagged SAB marker; AC1018/AC1021/AC1024)";
    sourceModeler.m_payloadRanges.push_back(range);

    std::vector<std::uint8_t> expectedDxfPayload = sat;
    for (std::uint8_t& byte : expectedDxfPayload) {
        if (byte > 0x20u && byte <= 0x7Eu)
            byte = static_cast<std::uint8_t>(0x9Fu - byte);
    }
    const std::filesystem::path base =
        std::filesystem::temp_directory_path();
    std::error_code ec;
    const std::filesystem::path missingAppIdOutput = base
        / "libdxfrw-ac1024-acis700-missing-appid.dxf";
    std::filesystem::remove(missingAppIdOutput, ec);
    dx_data missingAppIdSource;
    missingAppIdSource.mBlock->ent.push_back(
        new DRW_ModelerGeometry(sourceModeler));
    dx_iface missingAppIdExporter;
    const bool missingAppIdRefused = !missingAppIdExporter.fileExport(
        missingAppIdOutput.string(), DRW::AC1024, false,
        &missingAppIdSource, false)
        && !std::filesystem::exists(missingAppIdOutput);
    std::filesystem::remove(missingAppIdOutput, ec);
    if (!missingAppIdRefused)
        return failStage("missing EED APPID dependency must refuse atomically");

    for (bool binary : {false, true}) {
        const std::string mode = binary ? "binary" : "ascii";
        const std::filesystem::path output = base
            / ("libdxfrw-ac1024-acis700-" + mode + ".dxf");
        const std::filesystem::path reexport = base
            / ("libdxfrw-ac1024-acis700-" + mode + "-reexport.dxf");
        std::filesystem::remove(output, ec);
        std::filesystem::remove(reexport, ec);

        const std::string priorBytes = "prior modeler destination";
        {
            std::ofstream prior(output, std::ios::binary);
            prior.write(priorBytes.data(),
                        static_cast<std::streamsize>(priorBytes.size()));
            if (!prior.good())
                return failStage("seed wireframe refusal destination");
        }
        dx_data flaggedSource;
        DRW_AppId flaggedAppId;
        flaggedAppId.name = appIdName;
        flaggedSource.appIds.push_back(flaggedAppId);
        auto* flaggedModeler =
            new DRW_ModelerGeometry(sourceModeler);
        flaggedModeler->m_hasWireframe = true;
        flaggedSource.mBlock->ent.push_back(flaggedModeler);
        dx_iface exporter;
        if (exporter.fileExport(output.string(), DRW::AC1024, binary,
                                &flaggedSource, false))
            return failStage("unmapped wireframe output was accepted");
        {
            std::ifstream prior(output, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(prior), {}};
            if (retained != priorBytes)
                return failStage("wireframe refusal changed destination");
        }

        dx_data source;
        DRW_AppId appId;
        appId.name = appIdName;
        source.appIds.push_back(appId);
        source.mBlock->ent.push_back(
            new DRW_ModelerGeometry(sourceModeler));
        if (!exporter.fileExport(output.string(), DRW::AC1024, binary,
                                 &source, false))
            return failStage("wireframe-cleared source-bound retry");

        dx_data imported;
        dx_iface importer;
        if (!importer.fileImport(output.string(), &imported, false))
            return failStage("public ASCII/Binary DXF readback");
        bool found = false;
        for (const DRW_Entity *entity : imported.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::E3DSOLID)
                continue;
            const auto *decoded =
                static_cast<const DRW_ModelerGeometry *>(entity);
            found = decoded->m_modelerVersion == 1u
                && decoded->m_rawBytes == expectedDxfPayload
                && !decoded->m_dxfPayloadChunks.empty()
                && decoded->m_dwgAcisPayload.empty()
                && !decoded->m_hasWireframe
                && decoded->m_dwgSourceVersion == DRW::UNKNOWNV;
            found = found && std::any_of(decoded->extData.begin(),
                decoded->extData.end(), [&appIdName](const auto& value) {
                    return value != nullptr && value->code() == 1001
                        && value->stringEquals(appIdName);
                }) && std::any_of(imported.appIds.begin(), imported.appIds.end(),
                [&appIdName](const DRW_AppId& value) {
                    return value.name == appIdName;
                });
            for (const DRW_ModelerPayloadChunk& chunk :
                 decoded->m_dxfPayloadChunks) {
                found = found
                    && (chunk.m_groupCode == 1 || chunk.m_groupCode == 3);
            }
            break;
        }
        if (!found)
            return failStage("typed SAT 700 text-carrier readback");

        dx_iface reExporter;
        if (!reExporter.fileExport(reexport.string(), DRW::AC1024, binary,
                                   &imported, false))
            return failStage("same-encoding SAT text re-export");
        dx_data reimported;
        dx_iface reimporter;
        if (!reimporter.fileImport(reexport.string(), &reimported, false))
            return failStage("same-encoding SAT text re-import");
        bool replayMatches = false;
        for (const DRW_Entity *entity : reimported.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
                const auto *decoded =
                    static_cast<const DRW_ModelerGeometry *>(entity);
                replayMatches = decoded->m_modelerVersion == 1u
                    && decoded->m_rawBytes == expectedDxfPayload
                    && !decoded->m_dxfPayloadChunks.empty()
                    && !decoded->m_hasWireframe;
                break;
            }
        }
        std::filesystem::remove(output, ec);
        std::filesystem::remove(reexport, ec);
        if (!replayMatches)
            return failStage("SAT text import-export-import readback");
    }

    dx_data crossVersionSource;
    crossVersionSource.mBlock->ent.push_back(
        new DRW_ModelerGeometry(sourceModeler));
    const std::filesystem::path rejected = base
        / "libdxfrw-ac1024-acis700-cross-version-rejected.dxf";
    std::filesystem::remove(rejected, ec);
    dx_iface crossVersionExporter;
    const bool crossVersionRefused = !crossVersionExporter.fileExport(
        rejected.string(), DRW::AC1027, false, &crossVersionSource, false)
        && !std::filesystem::exists(rejected);
    std::filesystem::remove(rejected, ec);
    if (!crossVersionRefused)
        return failStage("atomic refusal for AC1027 cross-version output");
    return true;
}

DRW_UnsupportedObject makeLocalRawReplayObject(
    DRW::Version version, std::uint16_t classNumber, std::uint32_t handle,
    std::uint32_t encodedHandle = 0) {
    return libdxfrw_test::makeRawCustomObject(
        version, classNumber, handle, "LOCAL_RAW_REPLAY",
        "AcDbLocalRawReplay", "LOCAL_S110", encodedHandle);
}

DRW_UnsupportedObject makeCliSkippedObject(
    int kind, std::size_t ordinal, DRW::Version version = DRW::AC1027) {
    const std::uint32_t handle =
        0x700u + static_cast<std::uint32_t>(ordinal * 2u);
    if (kind != 4)
        return makeLocalRawReplayObject(version, 500u, handle);

    static const std::array<const char*, 3> recordNames{{
        "LOCAL_CLI_SKIP_A", "LOCAL_CLI_SKIP_B", "LOCAL_CLI_SKIP_C"}};
    static const std::array<const char*, 3> classNames{{
        "AcDbLocalCliSkipA", "AcDbLocalCliSkipB", "AcDbLocalCliSkipC"}};
    static const std::array<const char*, 3> appNames{{
        "LOCAL_S121", "LOCAL_S122", "LOCAL_S123"}};
    if (ordinal >= recordNames.size())
        return {};
    return libdxfrw_test::makeRawCustomObject(
        version, static_cast<std::uint16_t>(500u + ordinal), handle,
        recordNames[ordinal], classNames[ordinal], appNames[ordinal]);
}

class LocalRawReplayInterface final : public dx_iface {
public:
    explicit LocalRawReplayInterface(dwgRW* writer = nullptr,
                                     bool staleModelerOwnerProbe = false,
                                     std::vector<std::uint8_t> acdsSectionData = {},
                                     bool storageBackedModeler = false,
                                     std::vector<std::uint8_t> storagePayload = {},
                                     std::vector<std::uint8_t> secondStoragePayload = {},
                                     bool userBlockOwnedSecondModeler = false,
                                     std::uint32_t storagePayloadMarkerOffset = 0u)
        : writer_(writer), first_(makeLocalRawReplayObject(
              DRW::AC1027, 500, 0x700u, 0x6FFu)),
          second_(makeLocalRawReplayObject(DRW::AC1027, 501, 0x702u)),
          third_(makeLocalRawReplayObject(DRW::AC1027, 500, 0x706u)),
          staleModelerOwnerProbe_(staleModelerOwnerProbe),
          storageBackedModeler_(storageBackedModeler),
          pairedStorageModelers_(!secondStoragePayload.empty()),
          userBlockOwnedSecondModeler_(userBlockOwnedSecondModeler),
          secondStoragePayload_(std::move(secondStoragePayload)) {
        first_.m_objectSize = static_cast<std::uint32_t>(first_.m_rawBytes.size());
        second_.m_objectSize = static_cast<std::uint32_t>(second_.m_rawBytes.size());
        third_.m_objectSize = static_cast<std::uint32_t>(third_.m_rawBytes.size());
        third_.m_recordName = "LOCAL_RAW_REPLAY_ALT";
        third_.m_className = "AcDbLocalRawReplayAlt";
        third_.m_classAppName = "LOCAL_S113";
        section_.m_name = "LocalRawS110";
        section_.m_version = DRW::AC1027;
        section_.m_data = {0x53u, 0x31u, 0x31u, 0x30u, 0x01u};
        acdsSection_.m_name = "AcDb:AcDsPrototype_1b";
        acdsSection_.m_version = DRW::AC1027;
        acdsSection_.m_data = std::move(acdsSectionData);
        const std::uint32_t sourceOwner = staleModelerOwnerProbe_
            ? 0x6F0u : DRW::NoHandle;
        std::uint32_t modelerHandleBits = 0;
        const bool modelerFrameBuilt = buildModelerExternalSabFrame(
            2u, storageBackedModeler_, modelerRaw_.m_rawBytes,
            modelerHandleBits,
            0x708u, sourceOwner);
        modelerRaw_.m_objectType = 38; // ODA §20.4.41 3DSOLID
        modelerRaw_.m_handle = 0x708u;
        modelerRaw_.m_parentHandle = sourceOwner;
        modelerRaw_.m_blockOwnerHandle =
            DRW::DwgModelSpaceBlockRecordHandle;
        modelerRaw_.m_bodyBitSize = modelerHandleBits;
        modelerRaw_.m_objectSize = static_cast<std::uint32_t>(
            modelerRaw_.m_rawBytes.size());
        modelerRaw_.m_isEntity = true;
        modelerRaw_.m_isCustomClass = false;
        modelerRaw_.m_hasDataStorage = storageBackedModeler_;
        modelerRaw_.m_version = DRW::AC1027;
        modelerRaw_.setCommonLinkEvidence(
            sourceOwner == DRW::NoHandle
                ? DRW_DwgCommonLinkEvidence::ValidatedAbsent
                : DRW_DwgCommonLinkEvidence::Validated);
        bool modelerPeerBuilt = false;
        if (modelerFrameBuilt) {
            std::vector<std::uint8_t> peerFrameBytes = modelerRaw_.m_rawBytes;
            dwgBuffer peerFrame(peerFrameBytes.data(), peerFrameBytes.size());
            modelerPeerBuilt = modelerTyped_.parseDwg(
                DRW::AC1027, &peerFrame, modelerRaw_.m_bodyBitSize)
                && peerFrame.isGood();
            if (modelerPeerBuilt) {
                modelerTyped_.m_rawBytes = modelerRaw_.m_rawBytes;
                modelerTyped_.m_objectSize = modelerRaw_.m_objectSize;
                modelerTyped_.m_bodyBitSize = modelerRaw_.m_bodyBitSize;
                if (storageBackedModeler_) {
                    modelerTyped_.hasDataStorageRecord = true;
                    modelerTyped_.dataStorageHandle = 0x708u;
                    modelerTyped_.dataStorageHandleKey = "708";
                    modelerTyped_.dataStorageData = std::move(storagePayload);
                    modelerTyped_.dataStorageSegmentIndex = 2u;
                    modelerTyped_.dataStorageSchemaIndex = 7u;
                    modelerTyped_.hasDataStoragePayloadMarker = true;
                    modelerTyped_.dataStoragePayloadMarkerOffset =
                        storagePayloadMarkerOffset;
                    modelerTyped_.dataStoragePayloadMarkerLength = 15u;
                    modelerTyped_.dataStoragePayloadMarkerSection =
                        "datastore";
                    modelerTyped_.m_dwgSourceVersion = DRW::AC1027;
                    modelerTyped_.m_modelerVersion = 2u;
                    modelerTyped_.m_isEmpty = false;
                    modelerTyped_.m_hasModelerData = true;
                }
            }
        }
        if (!modelerFrameBuilt || !modelerPeerBuilt)
            modelerRaw_.m_rawBytes.clear();

        if (pairedStorageModelers_ && !userBlockOwnedSecondModeler_)
            initializeSecondModeler(DRW::NoHandle);
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& data) override { data.vars.clear(); }

    void writeDwgClasses() override {
        if (writer_ == nullptr)
            return;
        registeredFirst_ = writer_->registerRawDwgObjectClass(&first_);
        registeredSecond_ = writer_->registerRawDwgObjectClass(&second_);
        registeredThird_ = writer_->registerRawDwgObjectClass(&third_);
        rejectedNullClass_ = !writer_->registerRawDwgObjectClass(nullptr);
    }

    void writeBlocks() override {
        if (writer_ == nullptr || !userBlockOwnedSecondModeler_)
            return;
        const std::uint32_t blockRecordHandle = writer_->defineBlock(
            "LOCAL_ACDS_MODEL_OWNER", DRW_Coord(0.0, 0.0, 0.0));
        if (!pairedStorageModelers_ || blockRecordHandle == 0
            || !writer_->beginBlockContent(blockRecordHandle)) {
            writer_->markDwgWriteFailure();
            return;
        }
        const bool frameBuilt = initializeSecondModeler(blockRecordHandle);
        replayedSecondModeler_ = frameBuilt
            && writer_->writeRawDwgObject(
                &secondModelerRaw_, &secondModelerTyped_);
        if (replayedSecondModeler_)
            writeEvents_.push_back(
                "O:" + std::to_string(secondModelerRaw_.m_handle));
        else
            writer_->markDwgWriteFailure();
        if (!writer_->endBlockContent())
            writer_->markDwgWriteFailure();
    }
    void writeBlockRecords() override {}
    void writeEntities() override {
        if (writer_ == nullptr)
            return;
        rejectedUnpairedModeler_ =
            !writer_->writeRawDwgObject(&modelerRaw_);
        DRW_UnsupportedObject remappedModeler = modelerRaw_;
        remappedModeler.m_handle = 0x709u;
        rejectedModelerHandleRemap_ =
            !writer_->writeRawDwgObject(&remappedModeler, &modelerTyped_);
        DRW_UnsupportedObject changedRawFrame = modelerRaw_;
        if (!changedRawFrame.m_rawBytes.empty())
            changedRawFrame.m_rawBytes.back() ^= 0x01u;
        rejectedModelerRawFrameEdit_ =
            !changedRawFrame.m_rawBytes.empty()
            && !writer_->writeRawDwgObject(&changedRawFrame, &modelerTyped_);
        LocalModelerGeometry changedLayer = modelerTyped_;
        changedLayer.layer = "EDITED_LAYER";
        rejectedModelerTypedEdit_ =
            !writer_->writeRawDwgObject(&modelerRaw_, &changedLayer);
        LocalModelerGeometry changedBody = modelerTyped_;
        changedBody.m_dwgAcisPayload.push_back(0xA5u);
        rejectedModelerBodyEdit_ =
            !writer_->writeRawDwgObject(&modelerRaw_, &changedBody);
        LocalModelerGeometry changedHistory = modelerTyped_;
        changedHistory.m_historyHandle = 0x710u;
        rejectedModelerHistoryLink_ =
            !writer_->writeRawDwgObject(&modelerRaw_, &changedHistory);
        DRW_UnsupportedObject movedBlockOwner = modelerRaw_;
        movedBlockOwner.m_blockOwnerHandle = 0x6F0u;
        rejectedModelerOwnerEdit_ =
            !writer_->writeRawDwgObject(&movedBlockOwner, &modelerTyped_);
        if (storageBackedModeler_) {
            LocalModelerGeometry mismatchedDataStorage = modelerTyped_;
            mismatchedDataStorage.dataStorageHandleKey = "709";
            rejectedModelerDataStorage_ = !writer_->writeRawDwgObject(
                &modelerRaw_, &mismatchedDataStorage);
            // A self-consistent handle/key for another object must not bind
            // its AcDs data to this modeler frame.
            LocalModelerGeometry otherObjectStorage = modelerTyped_;
            otherObjectStorage.dataStorageHandle = 0x709u;
            otherObjectStorage.dataStorageHandleKey = "709";
            rejectedModelerCrossIdentity_ = !writer_->writeRawDwgObject(
                &modelerRaw_, &otherObjectStorage);
        } else {
            LocalModelerGeometry externalDataStorage = modelerTyped_;
            externalDataStorage.setHasDataStorageBinaryData(true);
            rejectedModelerDataStorage_ = !writer_->writeRawDwgObject(
                &modelerRaw_, &externalDataStorage);
        }
        replayedModeler_ = writer_->writeRawDwgObject(
            &modelerRaw_, &modelerTyped_);
        if (replayedModeler_)
            writeEvents_.push_back("O:" + std::to_string(modelerRaw_.m_handle));
        else if (staleModelerOwnerProbe_)
            writer_->markDwgWriteFailure();
        if (pairedStorageModelers_ && !userBlockOwnedSecondModeler_) {
            replayedSecondModeler_ = writer_->writeRawDwgObject(
                &secondModelerRaw_, &secondModelerTyped_);
            if (replayedSecondModeler_)
                writeEvents_.push_back(
                    "O:" + std::to_string(secondModelerRaw_.m_handle));
            else
                writer_->markDwgWriteFailure();
        }
    }

    bool initializeSecondModeler(std::uint32_t ownerHandle) {
        const std::uint32_t sourceOwner = ownerHandle;
        secondModelerOwnerHandle_ = sourceOwner == DRW::NoHandle
            ? DRW::DwgModelSpaceBlockRecordHandle : sourceOwner;
        std::uint32_t secondModelerHandleBits = 0;
        const bool frameBuilt = buildModelerExternalSabFrame(
            2u, true, secondModelerRaw_.m_rawBytes,
            secondModelerHandleBits, 0x704u, sourceOwner);
        secondModelerRaw_.m_objectType = 38; // ODA §20.4.41 3DSOLID
        secondModelerRaw_.m_handle = 0x704u;
        secondModelerRaw_.m_parentHandle = sourceOwner;
        secondModelerRaw_.m_blockOwnerHandle = secondModelerOwnerHandle_;
        secondModelerRaw_.m_bodyBitSize = secondModelerHandleBits;
        secondModelerRaw_.m_objectSize = static_cast<std::uint32_t>(
            secondModelerRaw_.m_rawBytes.size());
        secondModelerRaw_.m_isEntity = true;
        secondModelerRaw_.m_isCustomClass = false;
        secondModelerRaw_.m_hasDataStorage = true;
        secondModelerRaw_.m_version = DRW::AC1027;
        secondModelerRaw_.setCommonLinkEvidence(
            sourceOwner == DRW::NoHandle
                ? DRW_DwgCommonLinkEvidence::ValidatedAbsent
                : DRW_DwgCommonLinkEvidence::Validated);
        bool peerBuilt = false;
        if (frameBuilt) {
            std::vector<std::uint8_t> peerFrameBytes =
                secondModelerRaw_.m_rawBytes;
            dwgBuffer peerFrame(peerFrameBytes.data(), peerFrameBytes.size());
            peerBuilt = secondModelerTyped_.parseDwg(
                DRW::AC1027, &peerFrame,
                secondModelerRaw_.m_bodyBitSize) && peerFrame.isGood();
            if (peerBuilt) {
                secondModelerTyped_.m_rawBytes =
                    secondModelerRaw_.m_rawBytes;
                secondModelerTyped_.m_objectSize =
                    secondModelerRaw_.m_objectSize;
                secondModelerTyped_.m_bodyBitSize =
                    secondModelerRaw_.m_bodyBitSize;
                secondModelerTyped_.hasDataStorageRecord = true;
                secondModelerTyped_.dataStorageHandle = 0x704u;
                secondModelerTyped_.dataStorageHandleKey = "704";
                secondModelerTyped_.dataStorageData = secondStoragePayload_;
                secondModelerTyped_.dataStorageSegmentIndex = 2u;
                secondModelerTyped_.dataStorageSchemaIndex = 7u;
                secondModelerTyped_.hasDataStoragePayloadMarker = true;
                secondModelerTyped_.dataStoragePayloadMarkerOffset = 0u;
                secondModelerTyped_.dataStoragePayloadMarkerLength = 15u;
                secondModelerTyped_.dataStoragePayloadMarkerSection =
                    "datastore";
                secondModelerTyped_.m_dwgSourceVersion = DRW::AC1027;
                secondModelerTyped_.m_modelerVersion = 2u;
                secondModelerTyped_.m_isEmpty = false;
                secondModelerTyped_.m_hasModelerData = true;
            }
        }
        if (!frameBuilt || !peerBuilt)
            secondModelerRaw_.m_rawBytes.clear();
        return frameBuilt && peerBuilt;
    }
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {
        if (writer_ == nullptr)
            return;
        replayedFirst_ = writer_->writeRawDwgObject(&first_);
        capturedFirstFrame_ = writer_->getLastDwgObjectFrame(firstFrame_);
        if (replayedFirst_)
            writeEvents_.push_back("O:" + std::to_string(first_.m_handle));

        DRW_UnsupportedObject malformed = second_;
        malformed.m_handle = 0x703u;
        malformed.m_objectType = 102;
        malformed.m_isCustomClass = false;
        malformed.m_className.clear();
        malformed.m_recordName.clear();
        malformed.m_rawBytes = {0x00u};
        malformed.m_objectSize = 1;
        malformed.m_bodyBitSize = 0;
        rejectedMalformed_ = !writer_->writeRawDwgObject(&malformed);
        rejectedNullObject_ = !writer_->writeRawDwgObject(nullptr);
        DRW_UnsupportedObject emptyObject = second_;
        emptyObject.m_handle = 0x705u;
        emptyObject.m_rawBytes.clear();
        emptyObject.m_objectSize = 0;
        rejectedEmptyObject_ = !writer_->writeRawDwgObject(&emptyObject);

        DRW_UnsupportedObject wrongVersion = second_;
        wrongVersion.m_handle = 0x704u;
        wrongVersion.m_version = DRW::AC1024;
        rejectedWrongVersion_ = !writer_->writeRawDwgObject(&wrongVersion);

        DRW_RawDwgSection wrongSection = section_;
        wrongSection.m_version = DRW::AC1024;
        rejectedWrongSectionVersion_ = !writer_->writeRawDwgSection(&wrongSection);
        DRW_RawDwgSection invalidEncoding = section_;
        invalidEncoding.m_name = "LocalRawS112Encoding";
        invalidEncoding.m_encoding = 3;
        rejectedInvalidEncoding_ = !writer_->writeRawDwgSection(&invalidEncoding);
        DRW_RawDwgSection encrypted = section_;
        encrypted.m_name = "LocalRawS112Encrypted";
        encrypted.m_encrypted = 1;
        rejectedEncrypted_ = !writer_->writeRawDwgSection(&encrypted);
        DRW_RawDwgSection oversized = section_;
        oversized.m_name = "LocalRawS112Oversized";
        oversized.m_maxSize = 0xFFFFFFFFu;
        rejectedOversized_ = !writer_->writeRawDwgSection(&oversized);
        DRW_RawDwgSection emptyName = section_;
        emptyName.m_name.clear();
        rejectedEmptySectionName_ = !writer_->writeRawDwgSection(&emptyName);
        DRW_RawDwgSection malformedAcds = section_;
        malformedAcds.m_name = "AcDb:AcDsPrototype_1b";
        malformedAcds.m_data = {0x01u};
        rejectedMalformedAcdsSection_ =
            !writer_->writeRawDwgSection(&malformedAcds);
        replayedAcdsSection_ = writer_->writeRawDwgSection(&acdsSection_);
        if (replayedAcdsSection_)
            writeEvents_.push_back("S:" + acdsSection_.m_name);

        replayedSecond_ = writer_->writeRawDwgObject(&second_);
        capturedSecondFrame_ = writer_->getLastDwgObjectFrame(secondFrame_);
        if (replayedSecond_)
            writeEvents_.push_back("O:" + std::to_string(second_.m_handle));
        DRW_UnsupportedObject duplicate = first_;
        rejectedDuplicateHandle_ = !writer_->writeRawDwgObject(&duplicate);
        replayedThird_ = writer_->writeRawDwgObject(&third_);
        capturedThirdFrame_ = writer_->getLastDwgObjectFrame(thirdFrame_);
        if (replayedThird_)
            writeEvents_.push_back("O:" + std::to_string(third_.m_handle));
        replayedSection_ = writer_->writeRawDwgSection(&section_);
        if (replayedSection_)
            writeEvents_.push_back("S:" + section_.m_name);
        rejectedDuplicateSection_ = !writer_->writeRawDwgSection(&section_);
    }
    void writeAppId() override {}

    void addUnsupportedObject(const DRW_UnsupportedObject& object) override {
        readObjects_.push_back(object);
        readEvents_.push_back("O:" + std::to_string(object.m_handle));
    }
    void addRawDwgSection(const DRW_RawDwgSection& section) override {
        readSections_.push_back(section);
        readEvents_.push_back("S:" + section.m_name);
    }

    dwgRW* writer_ {nullptr};
    DRW_UnsupportedObject modelerRaw_;
    LocalModelerGeometry modelerTyped_ {DRW::E3DSOLID};
    DRW_UnsupportedObject secondModelerRaw_;
    LocalModelerGeometry secondModelerTyped_ {DRW::E3DSOLID};
    DRW_UnsupportedObject first_;
    DRW_UnsupportedObject second_;
    DRW_UnsupportedObject third_;
    DRW_RawDwgSection section_;
    DRW_RawDwgSection acdsSection_;
    std::vector<DRW_UnsupportedObject> readObjects_;
    std::vector<DRW_RawDwgSection> readSections_;
    std::vector<std::string> writeEvents_;
    std::vector<std::string> readEvents_;
    bool staleModelerOwnerProbe_ {false};
    bool storageBackedModeler_ {false};
    bool pairedStorageModelers_ {false};
    bool userBlockOwnedSecondModeler_ {false};
    std::vector<std::uint8_t> secondStoragePayload_;
    std::uint32_t secondModelerOwnerHandle_ {DRW::NoHandle};
    bool rejectedUnpairedModeler_ {false};
    bool rejectedModelerHandleRemap_ {false};
    bool rejectedModelerRawFrameEdit_ {false};
    bool rejectedModelerTypedEdit_ {false};
    bool rejectedModelerBodyEdit_ {false};
    bool rejectedModelerHistoryLink_ {false};
    bool rejectedModelerOwnerEdit_ {false};
    bool rejectedModelerDataStorage_ {false};
    bool rejectedModelerCrossIdentity_ {false};
    bool replayedModeler_ {false};
    bool replayedSecondModeler_ {false};
    DRW::DwgObjectFrameReceipt firstFrame_;
    DRW::DwgObjectFrameReceipt secondFrame_;
    DRW::DwgObjectFrameReceipt thirdFrame_;
    bool registeredFirst_ {false};
    bool registeredSecond_ {false};
    bool registeredThird_ {false};
    bool rejectedNullClass_ {false};
    bool replayedFirst_ {false};
    bool capturedFirstFrame_ {false};
    bool rejectedMalformed_ {false};
    bool rejectedNullObject_ {false};
    bool rejectedEmptyObject_ {false};
    bool rejectedWrongVersion_ {false};
    bool rejectedWrongSectionVersion_ {false};
    bool rejectedInvalidEncoding_ {false};
    bool rejectedEncrypted_ {false};
    bool rejectedOversized_ {false};
    bool rejectedEmptySectionName_ {false};
    bool rejectedMalformedAcdsSection_ {false};
    bool replayedAcdsSection_ {false};
    bool replayedSecond_ {false};
    bool capturedSecondFrame_ {false};
    bool rejectedDuplicateHandle_ {false};
    bool replayedThird_ {false};
    bool capturedThirdFrame_ {false};
    bool replayedSection_ {false};
    bool rejectedDuplicateSection_ {false};
    dx_data data_;
};

bool runNonemptyRawAcdsSectionRoundTrip() {
    const std::vector<std::uint8_t> sectionBytes =
        makeLocalEmptyRecordAcDsBytes();
    const DRW_DataStorageSection expectedStorage =
        DRW_parseDataStorage(sectionBytes, DRW::AC1027);
    if (expectedStorage.parseFailed || !expectedStorage.structurallyValid
        || !expectedStorage.replayAllowed || !expectedStorage.records.empty())
        return false;

    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / "libdxfrw-nonempty-acds-raw-section.dwg";
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dwgRW writer(output.string().c_str());
    LocalRawReplayInterface writeIface(&writer, false, sectionBytes);
    if (!writer.write(&writeIface, DRW::AC1027, true)
        || !writeIface.replayedAcdsSection_)
        return false;

    dwgRW reader(output.string().c_str());
    LocalRawReplayInterface readIface;
    if (!reader.read(&readIface, true)
        || readIface.data_.dataStorageSections.size() != 1u
        || readIface.data_.dataStorageSections.front().parseFailed
        || !readIface.data_.dataStorageSections.front().structurallyValid
        || !readIface.data_.dataStorageSections.front().records.empty())
        return false;
    const auto section = std::find_if(
        readIface.readSections_.begin(), readIface.readSections_.end(),
        [](const DRW_RawDwgSection& value) {
            return value.m_name == "AcDb:AcDsPrototype_1b";
        });
    return section != readIface.readSections_.end()
        && section->m_data == sectionBytes;
}

// Append a locally authored ODA 24.2.2.7 search segment without changing
// the existing data-record offsets. This makes the generated replay section
// discoverable by an independent consumer, not merely by our reader.
std::vector<std::uint8_t> withLocalDataStorageSearch(
    const std::vector<std::uint8_t>& source) {
    const DRW_DataStorageSection parsed = DRW_parseDataStorage(source, DRW::AC1027, false);
    if (parsed.parseFailed || !parsed.structurallyValid || parsed.searchSegmentIndex != -1
        || parsed.segmentIndexOffset > source.size()
        || parsed.segmentIndexEntryCount != parsed.segments.size())
        return {};
    const auto indexSegment = std::find_if(parsed.segments.begin(), parsed.segments.end(),
        [&parsed](const DRW_DataStorageSegment& segment) {
            return segment.offset == parsed.segmentIndexOffset;
        });
    if (indexSegment == parsed.segments.end()) return {};
    const std::size_t indexEntry = parsed.segmentIndexOffset + 48u
        + static_cast<std::size_t>(parsed.segmentIndexEntryCount) * 12u;
    if (indexEntry > source.size() || source.size() - indexEntry < 12u
        || indexEntry + 12u > indexSegment->offset + indexSegment->size)
        return {};
    std::map<std::uint32_t, std::vector<std::uint64_t>> bySchema;
    for (const auto& record : parsed.records)
        bySchema[record.schemaIndex].push_back(record.handle);
    std::vector<std::uint8_t> payload;
    const auto append = [&payload](std::uint64_t value, unsigned count) {
        for (unsigned i = 0; i < count; ++i)
            payload.push_back(static_cast<std::uint8_t>(value >> (i * 8u)));
    };
    append(bySchema.size(), 4);
    for (const auto& group : bySchema) {
        append(group.first, 4); append(group.second.size(), 8);
        for (std::size_t index = 0; index < group.second.size(); ++index)
            append(index, 8);
        append(1, 4); append(0, 4); append(group.second.size(), 4);
        for (std::size_t index = 0; index < group.second.size(); ++index) {
            append(group.second[index], 8); append(1, 8); append(index, 8);
        }
    }
    const std::size_t offset = (source.size() + 63u) & ~std::size_t{63u};
    const std::size_t segmentSize = (48u + payload.size() + 63u) & ~std::size_t{63u};
    if (offset + segmentSize > UINT32_MAX) return {};
    std::vector<std::uint8_t> bytes = source;
    bytes.resize(offset + segmentSize, 0x70u);
    std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(offset),
              bytes.begin() + static_cast<std::ptrdiff_t>(offset + 48u), 0u);
    const auto put = [&bytes](std::size_t at, std::uint64_t value, unsigned count) {
        for (unsigned i = 0; i < count; ++i)
            bytes[at + i] = static_cast<std::uint8_t>(value >> (i * 8u));
    };
    put(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE, 2);
    std::copy_n("search", 6, bytes.begin() + static_cast<std::ptrdiff_t>(offset + 2u));
    put(offset + 8u, parsed.segmentIndexEntryCount, 4);
    put(offset + 16u, segmentSize, 4); put(offset + 24u, 1u, 4);
    std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(offset + 40u),
              bytes.begin() + static_cast<std::ptrdiff_t>(offset + 48u), 0x55u);
    std::copy(payload.begin(), payload.end(), bytes.begin() + static_cast<std::ptrdiff_t>(offset + 48u));
    put(indexEntry, offset, 8); put(indexEntry + 8u, segmentSize, 4);
    put(32u, parsed.segmentIndexEntryCount + 1u, 4);
    put(44u, parsed.segmentIndexEntryCount, 4); put(52u, bytes.size(), 4);
    return bytes;
}

template<class Fail>
bool verifyLocalRawModelerDataStorageReplayReadback(
        const std::filesystem::path& output,
        const std::vector<std::uint8_t>& payload,
        const std::vector<std::uint8_t>& unrelatedPayload,
        const std::vector<std::uint8_t>& secondPayload,
        const std::vector<std::uint8_t>& sectionBytes,
        std::uint32_t expectedUserOwnerHandle, Fail fail) {
    dwgRW reader(output.string().c_str());
    LocalRawReplayInterface readIface;
    if (!reader.read(&readIface, true)
        || readIface.data_.dataStorageSections.size() != 1u)
        return fail("paired raw read or AcDs section count");
    const DRW_DataStorageSection& readStorage =
        readIface.data_.dataStorageSections.front();
    const DRW_DataStorageRecord* readRecord =
        readStorage.findRecordByHandle(0x708u);
    const DRW_DataStorageRecord* readUnrelatedRecord =
        readStorage.findRecordByHandle(0x709u);
    const DRW_DataStorageRecord* readSecondRecord =
        readStorage.findRecordByHandle(0x704u);
    // The generated drawing has a validated non-modeler frame at 0x709, so
    // its deliberately unrelated thumbnail record is unbound (not orphaned).
    const bool unboundThumbnailFrame = readStorage.unboundRecordCount == 1u
        && readStorage.orphanRecordCount == 0u
        && std::count_if(readStorage.diagnostics.begin(),
                         readStorage.diagnostics.end(),
            [](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code == "datastorage-unbound-source-frame"
                    && diagnostic.hasHandle && diagnostic.handle == 0x709u;
            }) == 1;
    if (readStorage.parseFailed || !readStorage.structurallyValid
        || !readStorage.replayAllowed || !unboundThumbnailFrame
        || readStorage.records.size() != 3u
        || readStorage.records.front().handle != 0x704u
        || readStorage.records.back().handle != 0x708u
        || readRecord == nullptr
        || readRecord->payload != payload || readUnrelatedRecord == nullptr
        || readUnrelatedRecord->payload != unrelatedPayload
        || readUnrelatedRecord->hasPayloadMarker || readSecondRecord == nullptr
        || readSecondRecord->handleKey != "704"
        || readSecondRecord->schemaIndex != 7u
        || readSecondRecord->payload != secondPayload
        || !readSecondRecord->hasPayloadMarker) {
        std::cerr << "AcDs readback closure detail: failed="
                  << readStorage.parseFailed << " valid="
                  << readStorage.structurallyValid << " replay="
                  << readStorage.replayAllowed << " orphan="
                  << readStorage.orphanRecordCount << " unbound="
                  << readStorage.unboundRecordCount << " records="
                  << readStorage.records.size() << " first="
                  << (readStorage.records.empty() ? 0u
                      : readStorage.records.front().handle) << " last="
                  << (readStorage.records.empty() ? 0u
                      : readStorage.records.back().handle)
                  << " main=" << (readRecord != nullptr)
                  << " main-payload=" << (readRecord != nullptr
                      && readRecord->payload == payload)
                  << " unrelated=" << (readUnrelatedRecord != nullptr)
                  << " unrelated-payload=" << (readUnrelatedRecord != nullptr
                      && readUnrelatedRecord->payload == unrelatedPayload)
                  << " unrelated-marker=" << (readUnrelatedRecord != nullptr
                      && readUnrelatedRecord->hasPayloadMarker)
                  << " second=" << (readSecondRecord != nullptr)
                  << " second-key=" << (readSecondRecord != nullptr
                      && readSecondRecord->handleKey == "704")
                  << " second-schema=" << (readSecondRecord != nullptr
                      && readSecondRecord->schemaIndex == 7u)
                  << " second-payload=" << (readSecondRecord != nullptr
                      && readSecondRecord->payload == secondPayload)
                  << " second-marker=" << (readSecondRecord != nullptr
                      && readSecondRecord->hasPayloadMarker) << '\n';
        return fail("read AcDs record closure");
    }
    const DRW_ModelerGeometry* readModeler = nullptr;
    const DRW_ModelerGeometry* readSecondModeler = nullptr;
    const dx_ifaceBlock* userBlockOwner = nullptr;
    if (readIface.data_.mBlock != nullptr) {
        for (const DRW_Entity* entity : readIface.data_.mBlock->ent) {
            const auto* modeler =
                dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler != nullptr && modeler->handle == 0x708u) {
                readModeler = modeler;
            }
        }
    }
    for (const dx_ifaceBlock* block : readIface.data_.blocks) {
        if (block == nullptr)
            continue;
        if (block->name == "LOCAL_ACDS_MODEL_OWNER")
            userBlockOwner = block;
        for (const DRW_Entity* entity : block->ent) {
            const auto* modeler =
                dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler != nullptr && modeler->handle == 0x704u)
                readSecondModeler = modeler;
        }
    }
    const auto userBlockRecord = std::find_if(
        readIface.data_.blockRecords.cbegin(),
        readIface.data_.blockRecords.cend(),
        [](const DRW_Block_Record& record) {
            return record.name == "LOCAL_ACDS_MODEL_OWNER";
        });
    const auto rawSection = std::find_if(
        readIface.readSections_.cbegin(), readIface.readSections_.cend(),
        [](const DRW_RawDwgSection& section) {
            return section.m_name == "AcDb:AcDsPrototype_1b";
        });
    if (readModeler == nullptr || !readModeler->hasDataStorageRecord
        || !readModeler->hasDataStorageBinaryData()
        || readModeler->dataStorageHandle != 0x708u
        || readModeler->dataStorageHandleKey != "708"
        || readModeler->dataStorageSchemaIndex != 7u
        || readModeler->dataStorageData != payload
        || readSecondModeler == nullptr
        || userBlockOwner == nullptr
        || userBlockRecord == readIface.data_.blockRecords.cend()
        || userBlockRecord->handle != expectedUserOwnerHandle
        || userBlockOwner->parentHandle != expectedUserOwnerHandle
        || userBlockOwner->ent.size() != 1u
        || readSecondModeler->parentHandle
               != expectedUserOwnerHandle
        || !readSecondModeler->hasDataStorageRecord
        || !readSecondModeler->hasDataStorageBinaryData()
        || readSecondModeler->dataStorageHandle != 0x704u
        || readSecondModeler->dataStorageHandleKey != "704"
        || readSecondModeler->dataStorageSchemaIndex != 7u
        || readSecondModeler->dataStorageData != secondPayload
        || rawSection == readIface.readSections_.cend()
        || rawSection->m_data != sectionBytes)
        return fail("read modeler link or raw byte equality");

    return true;
}

bool runRawModelerDataStorageReplayContract() {
    const auto fail = [](const char* detail) {
        std::cerr << "AcDs/modeler replay test: " << detail << "\n";
        return false;
    };
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken();
    const std::vector<std::uint8_t> unrelatedPayload{
        'F', 'O', 'N', 'T', '-', 'D', 'A', 'T', 'A'};
    std::vector<std::uint8_t> secondPayload = makeLocalSabCarrierToken();
    secondPayload.push_back(0xB7u);
    const std::vector<LocalDataStorageWireRecord> records{
        {0x708u, 7u, payload}, {0x709u, 3u, unrelatedPayload},
        {0x704u, 7u, secondPayload}};
    const std::vector<std::uint8_t> rawSectionBytes =
        makeLocalDataStorageRecordsAcDsBytes(records, {2u, 1u, 0u});
    const std::vector<std::uint8_t> sectionBytes =
        withLocalDataStorageSearch(rawSectionBytes);
    const DRW_DataStorageSection expectedStorage =
        DRW_parseDataStorage(sectionBytes, DRW::AC1027);
    const DRW_DataStorageRecord* expectedRecord =
        expectedStorage.findRecordByHandle(0x708u);
    const DRW_DataStorageRecord* expectedUnrelatedRecord =
        expectedStorage.findRecordByHandle(0x709u);
    const DRW_DataStorageRecord* expectedSecondRecord =
        expectedStorage.findRecordByHandle(0x704u);
    if (sectionBytes.empty() || expectedStorage.parseFailed
        || !expectedStorage.structurallyValid || !expectedStorage.replayAllowed
        || !expectedStorage.payloadsRetained || expectedRecord == nullptr
        || expectedUnrelatedRecord == nullptr || expectedSecondRecord == nullptr
        || expectedStorage.records.size() != 3u
        || expectedStorage.records.front().handle != 0x704u
        || expectedStorage.records.back().handle != 0x708u
        || expectedRecord->handleKey != "708"
        || expectedRecord->schemaIndex != 7u
        || expectedRecord->payload != payload
        || !expectedRecord->hasPayloadMarker
        || expectedRecord->payloadMarkerOffset != 0u
        || expectedRecord->payloadMarkerSection != "datastore"
        || expectedUnrelatedRecord->payload != unrelatedPayload
        || expectedUnrelatedRecord->hasPayloadMarker
        || expectedSecondRecord->handleKey != "704"
        || expectedSecondRecord->schemaIndex != 7u
        || expectedSecondRecord->payload != secondPayload
        || !expectedSecondRecord->hasPayloadMarker) {
        std::cerr << "AcDs generated: size=" << sectionBytes.size()
                  << " failed=" << expectedStorage.parseFailed
                  << " valid=" << expectedStorage.structurallyValid
                  << " replay=" << expectedStorage.replayAllowed
                  << " retained=" << expectedStorage.payloadsRetained
                  << " records=" << expectedStorage.records.size()
                  << " diagnostics=" << expectedStorage.diagnostics.size()
                  << "\n";
        for (const auto& diagnostic : expectedStorage.diagnostics)
            std::cerr << "  " << diagnostic.code << ": "
                      << diagnostic.message << "\n";
        return fail("generated record parser check");
    }

    const auto makeOutputPath = [](const char* purpose) {
        static std::uint64_t sequence = 0;
        const std::uint64_t nonce = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        return std::filesystem::temp_directory_path()
            / (std::string("libdxfrw-") + purpose + "-"
               + std::to_string(nonce) + "-"
               + std::to_string(sequence++) + ".dwg");
    };
    const auto rejectsWrite = [&](const char* purpose,
                                  const std::vector<std::uint8_t>& section,
                                  const std::vector<std::uint8_t>& typedPayload,
                                  bool storageBackedModeler) {
        const std::filesystem::path output = makeOutputPath(purpose);
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{output};
        dwgRW writer(output.string().c_str());
        LocalRawReplayInterface writeIface(
            &writer, false, section, storageBackedModeler, typedPayload);
        return !writer.write(&writeIface, DRW::AC1027, true);
    };

    const std::filesystem::path output = makeOutputPath("acds-bound-replay");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};
    dwgRW writer(output.string().c_str());
    // defineBlock() allocates handles during writeBlocks(), before these
    // preserved fixed-modeler frames are replayed. Reserve both source
    // handles up front so the generated block records cannot claim them.
    if (!writer.reserveHandle(0x708u) || !writer.reserveHandle(0x704u))
        return fail("paired modeler handle reservation");
    LocalRawReplayInterface writeIface(
        &writer, false, sectionBytes, true, payload, secondPayload, true);
    if (!writer.write(&writeIface, DRW::AC1027, true)
        || !writeIface.replayedModeler_
        || !writeIface.replayedSecondModeler_
        || !modelerStorageFlagMatchesWireBit(
            writeIface.modelerRaw_.m_rawBytes, 0x708u, DRW::NoHandle, true)
        || !modelerStorageFlagMatchesWireBit(
            writeIface.secondModelerRaw_.m_rawBytes, 0x704u,
            writeIface.secondModelerRaw_.m_parentHandle, true)
        || writeIface.secondModelerOwnerHandle_ == DRW::NoHandle
        || !writeIface.replayedAcdsSection_
        || !writeIface.rejectedModelerDataStorage_
        || !writeIface.rejectedModelerCrossIdentity_) {
        std::cerr << "AcDs paired-write detail: required-modeler="
                  << writeIface.replayedModeler_
                  << " user-block-modeler="
                  << writeIface.replayedSecondModeler_
                  << " owner=" << writeIface.secondModelerOwnerHandle_
                  << " section=" << writeIface.replayedAcdsSection_
                  << " mutation-refused="
                  << writeIface.rejectedModelerDataStorage_
                  << " writer-error=" << writer.getError() << '\n';
        return fail("paired raw write or local mutation refusal");
    }

    if (!verifyLocalRawModelerDataStorageReplayReadback(
            output, payload, unrelatedPayload, secondPayload, sectionBytes,
            writeIface.secondModelerOwnerHandle_, fail))
        return false;

    std::vector<std::uint8_t> wrongPayloadSection = sectionBytes;
    constexpr std::size_t payloadOffset = 320u + 112u + 4u;
    wrongPayloadSection[payloadOffset + payload.size() - 1u] ^= 0x01u;
    std::vector<std::uint8_t> wrongHandleSection =
        makeLocalDataStorageRecordAcDsBytes(0x709u, 7u, payload);
    std::vector<std::uint8_t> wrongSchemaSection =
        makeLocalDataStorageRecordAcDsBytes(0x708u, 8u, payload);
    const std::vector<std::uint8_t> orphanSection =
        makeLocalDataStorageRecordAcDsBytes(0x708u, 7u, payload);
    const std::vector<std::uint8_t> duplicateHandleSection =
        makeLocalDataStorageRecordsAcDsBytes({
            {0x708u, 7u, payload}, {0x708u, 7u, payload}});
    std::vector<std::uint8_t> decoyMarkerPayload{
        'N', 'O', 'T', '-', 'A', 'C', 'I', 'S', '-', 'D', 'A', 'T', 'A'};
    const std::vector<std::uint8_t> markerToken = makeLocalSabCarrierToken();
    decoyMarkerPayload.insert(decoyMarkerPayload.end(), markerToken.begin(),
                              markerToken.begin() + 15);
    const std::vector<std::uint8_t> decoyMarkerSection =
        makeLocalDataStorageRecordsAcDsBytes({
            {0x708u, 7u, payload}, {0x70Au, 3u, decoyMarkerPayload}});
    // A single valid record isolates the search gate: no other SAB record can
    // trigger the orphan check and mask a missing or forged search association.
    const std::vector<std::uint8_t> singleNoSearch =
        makeLocalDataStorageRecordAcDsBytes(0x708u, 7u, payload);
    const std::vector<std::uint8_t> singleSearch =
        withLocalDataStorageSearch(singleNoSearch);
    const DRW_DataStorageSection singleMetadata =
        DRW_parseDataStorage(singleSearch, DRW::AC1027, false);
    if (singleSearch.empty() || singleMetadata.searchSegmentIndex < 0)
        return fail("single search fixture");
    const auto& searchSegment = singleMetadata.segments[
        static_cast<std::size_t>(singleMetadata.searchSegmentIndex)];
    const std::array<std::uint8_t, 8> modelerKey{{0x08u, 0x07u, 0, 0, 0, 0, 0, 0}};
    auto searchBegin = singleSearch.cbegin() + static_cast<std::ptrdiff_t>(searchSegment.payloadOffset);
    auto searchEnd = searchBegin + static_cast<std::ptrdiff_t>(searchSegment.payloadByteLength);
    auto handleField = std::search(searchBegin, searchEnd, modelerKey.begin(), modelerKey.end());
    if (handleField == searchEnd || std::distance(handleField, searchEnd) < 24)
        return fail("search handle field");
    const std::size_t handleOffset = static_cast<std::size_t>(handleField - singleSearch.cbegin());
    auto wrongSearchHandle = singleSearch;
    wrongSearchHandle[handleOffset] = 0x09u;
    auto wrongSearchIndex = singleSearch;
    wrongSearchIndex[handleOffset + 16u] = 0x7fu;
    auto malformedSearch = singleSearch;
    std::fill_n(malformedSearch.begin() + static_cast<std::ptrdiff_t>(searchSegment.payloadOffset), 4, 0xffu);
    const auto rejectsSearchAndRetries = [&](const char* purpose,
                                            const std::vector<std::uint8_t>& malformed) {
        const auto path = makeOutputPath(purpose);
        struct Cleanup { std::filesystem::path path; ~Cleanup() {
            std::error_code error; std::filesystem::remove(path, error);
        }} cleanup{path};
        { std::ofstream sentinel(path, std::ios::binary); sentinel << "prior destination"; }
        dwgRW codec(path.string().c_str());
        LocalRawReplayInterface adapter(&codec, false, malformed, true, payload);
        if (codec.write(&adapter, DRW::AC1027, true)) return false;
        std::ifstream before(path, std::ios::binary);
        const std::string saved{std::istreambuf_iterator<char>(before), {}};
        before.close();
        if (saved != "prior destination") return false;
        adapter.acdsSection_.m_data = singleSearch;
        if (!codec.write(&adapter, DRW::AC1027, true)) return false;
        dwgRW reader(path.string().c_str());
        LocalRawReplayInterface captured;
        if (!reader.read(&captured, true) || captured.data_.dataStorageSections.size() != 1u)
            return false;
        const auto* record = captured.data_.dataStorageSections.front().findRecordByHandle(0x708u);
        return record && record->payload == payload;
    };
    const bool missingSearchRejected = rejectsSearchAndRetries("acds-missing-search", singleNoSearch);
    const bool wrongSearchHandleRejected = rejectsSearchAndRetries("acds-wrong-search-handle", wrongSearchHandle);
    const bool wrongSearchIndexRejected = rejectsSearchAndRetries("acds-wrong-search-index", wrongSearchIndex);
    const bool malformedSearchRejected = rejectsSearchAndRetries("acds-malformed-search", malformedSearch);
    const auto& pairedSearchSegment = expectedStorage.segments[
        static_cast<std::size_t>(expectedStorage.searchSegmentIndex)];
    auto pairedBegin = sectionBytes.cbegin() + static_cast<std::ptrdiff_t>(pairedSearchSegment.payloadOffset);
    auto pairedEnd = pairedBegin + static_cast<std::ptrdiff_t>(pairedSearchSegment.payloadByteLength);
    const std::array<std::uint8_t, 8> secondKey{{0x04u, 0x07u, 0, 0, 0, 0, 0, 0}};
    const auto pairedFirst = std::search(pairedBegin, pairedEnd, modelerKey.begin(), modelerKey.end());
    const auto pairedSecond = std::search(pairedBegin, pairedEnd, secondKey.begin(), secondKey.end());
    if (pairedFirst == pairedEnd || pairedSecond == pairedEnd
        || std::distance(pairedFirst, pairedEnd) < 24
        || std::distance(pairedSecond, pairedEnd) < 24)
        return fail("paired search handle fields");
    const std::size_t firstIndex = static_cast<std::size_t>(pairedFirst - sectionBytes.cbegin()) + 16u;
    const std::size_t secondIndex = static_cast<std::size_t>(pairedSecond - sectionBytes.cbegin()) + 16u;
    if (sectionBytes[firstIndex] == sectionBytes[secondIndex])
        return fail("paired search index setup");
    auto swappedSearch = sectionBytes;
    std::swap(swappedSearch[firstIndex], swappedSearch[secondIndex]);
    auto duplicatedSearch = sectionBytes;
    duplicatedSearch[firstIndex] = duplicatedSearch[secondIndex];
    const auto rejectsPairedSearchAndRetries = [&](const char* purpose,
                                                   const std::vector<std::uint8_t>& malformed) {
        const auto path = makeOutputPath(purpose);
        struct Cleanup { std::filesystem::path path; ~Cleanup() {
            std::error_code error; std::filesystem::remove(path, error);
        }} cleanup{path};
        { std::ofstream sentinel(path, std::ios::binary); sentinel << "prior destination"; }
        dwgRW codec(path.string().c_str());
        if (!codec.reserveHandle(0x708u) || !codec.reserveHandle(0x704u)) return false;
        LocalRawReplayInterface adapter(&codec, false, malformed, true, payload, secondPayload, true);
        if (codec.write(&adapter, DRW::AC1027, true)) return false;
        std::ifstream before(path, std::ios::binary);
        const std::string saved{std::istreambuf_iterator<char>(before), {}};
        before.close();
        if (saved != "prior destination") return false;
        adapter.acdsSection_.m_data = sectionBytes;
        if (!codec.write(&adapter, DRW::AC1027, true)) return false;
        dwgRW reader(path.string().c_str()); LocalRawReplayInterface captured;
        if (!reader.read(&captured, true) || captured.data_.dataStorageSections.size() != 1u)
            return false;
        const auto& storage = captured.data_.dataStorageSections.front();
        const auto* first = storage.findRecordByHandle(0x708u);
        const auto* second = storage.findRecordByHandle(0x704u);
        return first && second && first->payload == payload && second->payload == secondPayload;
    };
    auto reorderedDataIndex = sectionBytes;
    if (expectedStorage.dataIndexSegmentIndex < 0 || expectedStorage.dataIndexEntries.size() != 3u)
        return fail("paired data index setup");
    const auto& dataIndexSegment = expectedStorage.segments[
        static_cast<std::size_t>(expectedStorage.dataIndexSegmentIndex)];
    const auto firstRow = static_cast<std::size_t>(dataIndexSegment.payloadOffset) + 8u;
    if (firstRow > reorderedDataIndex.size() || reorderedDataIndex.size() - firstRow < 36u)
        return fail("paired data index range");
    for (std::size_t i = 0; i < 12u; ++i)
        std::swap(reorderedDataIndex[firstRow + i], reorderedDataIndex[firstRow + 24u + i]);
    const bool swappedSearchRejected = rejectsPairedSearchAndRetries("acds-swapped-search-index", swappedSearch);
    const bool duplicatedSearchRejected = rejectsPairedSearchAndRetries("acds-duplicated-search-index", duplicatedSearch);
    const bool reorderedDataIndexRejected = rejectsPairedSearchAndRetries("acds-reordered-data-index", reorderedDataIndex);
    const bool missingSectionRejected =
        rejectsWrite("acds-missing-section", {}, payload, true);
    const bool wrongPayloadRejected =
        rejectsWrite("acds-wrong-payload", wrongPayloadSection, payload, true);
    const bool wrongHandleRejected =
        rejectsWrite("acds-wrong-handle", wrongHandleSection, payload, true);
    const bool wrongSchemaRejected =
        rejectsWrite("acds-wrong-schema", wrongSchemaSection, payload, true);
    const bool orphanMarkerRejected =
        rejectsWrite("acds-orphan-marker", orphanSection, {}, false);
    const bool duplicateHandleRejected = rejectsWrite(
        "acds-duplicate-handle", duplicateHandleSection, payload, true);
    const bool decoyMarkerRejected = rejectsWrite(
        "acds-decoy-marker", decoyMarkerSection, payload, true);
    // A source-bound carrier cannot contain only a truncated fixed SAB
    // header. The same writer must succeed after explicit 31-byte repair.
    auto header31 = makeLocalSabCarrierToken();
    header31.resize(31u);
    auto header30 = header31;
    header30.pop_back();
    const auto shortSection = withLocalDataStorageSearch(
        makeLocalDataStorageRecordAcDsBytes(0x708u, 7u, header30));
    const auto repairedSection = withLocalDataStorageSearch(
        makeLocalDataStorageRecordAcDsBytes(0x708u, 7u, header31));
    const auto boundaryPath = makeOutputPath("acds-sab-header-boundary");
    struct BoundaryCleanup { std::filesystem::path path; ~BoundaryCleanup() {
        std::error_code error; std::filesystem::remove(path, error);
    }} boundaryCleanup{boundaryPath};
    { std::ofstream sentinel(boundaryPath, std::ios::binary); sentinel << "prior destination"; }
    dwgRW boundaryWriter(boundaryPath.string().c_str());
    LocalRawReplayInterface boundaryAdapter(
        &boundaryWriter, false, shortSection, true, header30);
    bool headerBoundary = !boundaryWriter.write(&boundaryAdapter, DRW::AC1027, true);
    { std::ifstream before(boundaryPath, std::ios::binary);
      headerBoundary = headerBoundary
          && std::string(std::istreambuf_iterator<char>{before}, {}) == "prior destination"; }
    boundaryAdapter.acdsSection_.m_data = repairedSection;
    boundaryAdapter.modelerTyped_.dataStorageData = header31;
    headerBoundary = headerBoundary
        && boundaryWriter.write(&boundaryAdapter, DRW::AC1027, true);
    if (headerBoundary) {
        dwgRW boundaryReader(boundaryPath.string().c_str());
        LocalRawReplayInterface boundaryRead;
        headerBoundary = boundaryReader.read(&boundaryRead, true)
            && boundaryRead.data_.dataStorageSections.size() == 1u;
        if (headerBoundary) {
            const auto* record = boundaryRead.data_.dataStorageSections.front()
                .findRecordByHandle(0x708u);
            headerBoundary = record && record->payload == header31;
        }
    }
    if (!missingSearchRejected || !wrongSearchHandleRejected || !wrongSearchIndexRejected
        || !swappedSearchRejected || !duplicatedSearchRejected || !reorderedDataIndexRejected
        || !malformedSearchRejected || !missingSectionRejected || !wrongPayloadRejected
        || !wrongHandleRejected || !wrongSchemaRejected
        || !orphanMarkerRejected || !duplicateHandleRejected
        || !decoyMarkerRejected || !headerBoundary)
        std::cerr << "AcDs negatives: missing=" << missingSectionRejected
                  << " payload=" << wrongPayloadRejected
                  << " handle=" << wrongHandleRejected
                  << " schema=" << wrongSchemaRejected
                  << " orphan=" << orphanMarkerRejected
                  << " duplicate=" << duplicateHandleRejected
                  << " decoy=" << decoyMarkerRejected << "\n";
    return missingSearchRejected && wrongSearchHandleRejected && wrongSearchIndexRejected
        && swappedSearchRejected && duplicatedSearchRejected && reorderedDataIndexRejected
        && malformedSearchRejected && missingSectionRejected && wrongPayloadRejected
        && wrongHandleRejected && wrongSchemaRejected
        && orphanMarkerRejected && duplicateHandleRejected
        && decoyMarkerRejected && headerBoundary
        ? true : fail("negative binding controls");
}

bool runRawModelerDataStorageBlobReplayContract() {
    using namespace DRW_DataStorageConst;
    constexpr std::size_t firstBlobPageSize = 0x20000u;
    constexpr std::uint32_t markerOffset =
        static_cast<std::uint32_t>(firstBlobPageSize - 7u);
    static constexpr char marker[] = "ACIS BinaryFile";

    std::vector<std::uint8_t> inlinePayload(DATA_RECORD_INLINE_MAX_SIZE,
                                            0x29u);
    std::vector<std::uint8_t> blobPayload(DATA_RECORD_INLINE_MAX_SIZE + 1u,
                                          0x53u);
    std::copy(marker, marker + sizeof(marker) - 1u,
              blobPayload.begin() + markerOffset);
    LocalDataStorageBlobVector fixture =
        makeLocalDataStorageThresholdBlobVector(inlinePayload, blobPayload);
    if (fixture.bytes.empty())
        return false;

    // The threshold builder assigns the second (blob) record handle 0x701.
    // Bind that record to the existing generated 3DSOLID handle 0x708.
    constexpr std::size_t dataIndexOffset = 192u;
    constexpr std::size_t dataSegmentOffset = 320u;
    constexpr std::size_t blobRecordHeaderOffset = dataSegmentOffset + 68u;
    const auto putU32 = [&fixture](std::size_t offset, std::uint32_t value) {
        if (offset > fixture.bytes.size()
            || fixture.bytes.size() - offset < 4u)
            return false;
        for (unsigned byte = 0; byte < 4u; ++byte)
            fixture.bytes[offset + byte] = static_cast<std::uint8_t>(
                value >> (byte * 8u));
        return true;
    };
    const auto putU64 = [&fixture](std::size_t offset, std::uint64_t value) {
        if (offset > fixture.bytes.size()
            || fixture.bytes.size() - offset < 8u)
            return false;
        for (unsigned byte = 0; byte < 8u; ++byte)
            fixture.bytes[offset + byte] = static_cast<std::uint8_t>(
                value >> (byte * 8u));
        return true;
    };
    if (!putU64(blobRecordHeaderOffset + 8u, 0x708u)
        || !putU32(dataIndexOffset + 56u + 8u, 7u))
        return false;

    fixture.bytes = withLocalDataStorageSearch(fixture.bytes);
    if (fixture.bytes.empty()) return false;
    const DRW_DataStorageSection metadata =
        DRW_parseDataStorage(fixture.bytes, DRW::AC1027, false);
    const DRW_DataStorageRecord* blobRecord =
        metadata.findRecordByHandle(0x708u);
    if (metadata.parseFailed || !metadata.structurallyValid
        || !metadata.replayAllowed || metadata.payloadsRetained
        || blobRecord == nullptr || !blobRecord->isBlobReference
        || blobRecord->blobPages.size() != 2u
        || !blobRecord->payload.empty())
        return false;

    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / "libdxfrw-acds-blob-finalize-comparison.dwg";
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};
    { std::ofstream sentinel(output, std::ios::binary); sentinel << "prior destination"; }

    dwgRW writer(output.string().c_str());
    if (!writer.reserveHandle(0x708u))
        return false;
    LocalRawReplayInterface writeIface(
        &writer, false, fixture.bytes, true, blobPayload, {}, false,
        markerOffset);
    // The cross-page marker is valid opaque payload data but is not a SAB
    // prefix. Reject that modeler association before publishing its frame.
    if (writer.write(&writeIface, DRW::AC1027, true))
        return false;
    { std::ifstream previous(output, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>{previous}, {}) != "prior destination")
          return false; }
    if (blobRecord->blobPages.empty()) return false;
    const auto& firstPage = metadata.segments.at(blobRecord->blobPages.front().segmentIndex);
    const std::size_t firstByte = static_cast<std::size_t>(firstPage.offset)
        + SEGMENT_HEADER_SIZE + DATA_BLOB_PAGE_HEADER_SIZE;
    if (firstByte > fixture.bytes.size() || fixture.bytes.size() - firstByte < sizeof(marker) - 1u)
        return false;
    std::copy(marker, marker + sizeof(marker) - 1u, blobPayload.begin());
    std::copy(marker, marker + sizeof(marker) - 1u, fixture.bytes.begin() + firstByte);
    writeIface.acdsSection_.m_data = fixture.bytes;
    writeIface.modelerTyped_.dataStorageData = blobPayload;
    writeIface.modelerTyped_.dataStoragePayloadMarkerOffset = 0u;
    if (!writer.write(&writeIface, DRW::AC1027, true)
        || !writeIface.replayedModeler_ || !writeIface.replayedAcdsSection_) {
        std::cerr << "AcDs blob writer failure: error=" << writer.getError()
                  << " modeler=" << writeIface.replayedModeler_
                  << " section=" << writeIface.replayedAcdsSection_ << '\n';
        return false;
    }

    dwgRW reader(output.string().c_str());
    LocalRawReplayInterface readIface;
    if (!reader.read(&readIface, true)
        || readIface.data_.dataStorageSections.size() != 1u) {
        std::cerr << "AcDs blob read failure: error=" << reader.getError()
                  << " sections="
                  << readIface.data_.dataStorageSections.size() << '\n';
        return false;
    }
    const DRW_DataStorageSection& readStorage =
        readIface.data_.dataStorageSections.front();
    const DRW_DataStorageRecord* readRecord =
        readStorage.findRecordByHandle(0x708u);
    const auto rawSection = std::find_if(
        readIface.readSections_.cbegin(), readIface.readSections_.cend(),
        [](const DRW_RawDwgSection& section) {
            return section.m_name == "AcDb:AcDsPrototype_1b";
        });
    const DRW_ModelerGeometry* modeler = nullptr;
    if (readIface.data_.mBlock != nullptr) {
        for (const DRW_Entity* entity : readIface.data_.mBlock->ent) {
            const auto* candidate =
                dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (candidate != nullptr && candidate->handle == 0x708u)
                modeler = candidate;
        }
    }

    const bool passed = readStorage.structurallyValid && readStorage.replayAllowed
        && readRecord != nullptr && readRecord->isBlobReference
        && readRecord->blobPages.size() == 2u
        && readRecord->payload == blobPayload
        && readRecord->hasPayloadMarker
        && readRecord->payloadMarkerOffset == 0u
        && modeler != nullptr && modeler->hasDataStorageRecord
        && modeler->dataStorageHandle == 0x708u
        && modeler->dataStorageData == blobPayload
        && rawSection != readIface.readSections_.cend()
        && rawSection->m_data == fixture.bytes;
    if (!passed)
        std::cerr << "AcDs blob readback mismatch: valid="
                  << readStorage.structurallyValid
                  << " replay=" << readStorage.replayAllowed
                  << " record=" << (readRecord != nullptr)
                  << " marker=" << (readRecord != nullptr
                      && readRecord->hasPayloadMarker)
                  << " modeler=" << (modeler != nullptr)
                  << " raw=" << (rawSection != readIface.readSections_.cend())
                  << '\n';
    if (!passed)
        return false;

    const std::filesystem::path orphanOutput =
        std::filesystem::temp_directory_path()
        / "libdxfrw-acds-blob-orphan-marker.dwg";
    struct OrphanCleanup {
        std::filesystem::path path;
        ~OrphanCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } orphanCleanup{orphanOutput};
    std::error_code orphanRemoveError;
    std::filesystem::remove(orphanOutput, orphanRemoveError);
    dwgRW orphanWriter(orphanOutput.string().c_str());
    if (!orphanWriter.reserveHandle(0x708u))
        return false;
    LocalRawReplayInterface orphanIface(
        &orphanWriter, false, fixture.bytes);
    const bool orphanMarkerRefused =
        !orphanWriter.write(&orphanIface, DRW::AC1027, true)
        && orphanIface.replayedModeler_ && orphanIface.replayedAcdsSection_;
    if (!orphanMarkerRefused)
        std::cerr << "AcDs blob orphan marker was not refused: error="
                  << orphanWriter.getError()
                  << " modeler=" << orphanIface.replayedModeler_
                  << " section=" << orphanIface.replayedAcdsSection_ << '\n';
    return orphanMarkerRefused;
}

class LocalXRecordReplayInterface final : public dx_iface {
public:
    explicit LocalXRecordReplayInterface(dwgRW* writer = nullptr,
                                         const DRW_XRecord* record = nullptr)
        : writer_(writer), record_(record) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeObjects() override {
        if (writer_ == nullptr || record_ == nullptr)
            return;
        DRW_XRecord copy = *record_;
        wrote = writer_->writeXRecord(&copy);
        if (!wrote)
            writer_->markDwgWriteFailure();
    }
    void addXRecord(const DRW_XRecord& record) override {
        records.push_back(record);
    }
    bool wrote = false;
    std::vector<DRW_XRecord> records;

private:
    dwgRW* writer_ = nullptr;
    const DRW_XRecord* record_ = nullptr;
    dx_data data_;
};

bool runXRecordRawReplayVersionContract() {
    const auto directory = std::filesystem::temp_directory_path();
    const auto output = directory / "libdxfrw-xrecord-replay-contract.dwg";
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};
    const auto readBytes = [&]() {
        std::ifstream stream(output, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>{stream},
                           std::istreambuf_iterator<char>{});
    };
    for (const auto sourceVersion : {DRW::AC1018, DRW::AC1021}) {
        DRW_TextCodec codec;
        codec.setVersion(sourceVersion, false);
        auto frame = xrecord_test::frame(sourceVersion);
        dwgBuffer input(frame.data(), frame.size(), &codec);
        xrecord_test::CodecProbe opaque;
        if (!opaque.parseDwg(sourceVersion, &input) || !opaque.m_rawDataValid)
            return false;
        dwgRW replayWriter(output.string().c_str());
        LocalXRecordReplayInterface replay(&replayWriter, &opaque);
        if (!replayWriter.write(&replay, sourceVersion, true) || !replay.wrote)
            return false;
        dwgRW replayReader(output.string().c_str());
        LocalXRecordReplayInterface reread;
        if (!replayReader.read(&reread, false) || reread.records.size() != 1u
            || !reread.records.front().m_rawDataValid
            || reread.records.front().m_rawData != opaque.m_rawData
            || reread.records.front().dwgRawDataVersion() != sourceVersion)
            return false;

        const auto targetVersion = sourceVersion == DRW::AC1018
            ? DRW::AC1021 : DRW::AC1018;
        const std::string sentinel = "keep existing XRECORD destination";
        {
            std::ofstream previous(output, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }
        dwgRW rejectWriter(output.string().c_str());
        LocalXRecordReplayInterface rejected(&rejectWriter, &opaque);
        if (rejectWriter.write(&rejected, targetVersion, true) || rejected.wrote
            || rejectWriter.getWriteSkipCounters().objectWrites != 1u
            || readBytes() != sentinel)
            return false;

        auto typedFrame = xrecord_test::frame(sourceVersion, false);
        dwgBuffer typedInput(typedFrame.data(), typedFrame.size(), &codec);
        xrecord_test::CodecProbe typed;
        if (!typed.parseDwg(sourceVersion, &typedInput) || typed.m_rawDataValid)
            return false;
        dwgRW typedWriter(output.string().c_str());
        LocalXRecordReplayInterface converted(&typedWriter, &typed);
        if (!typedWriter.write(&converted, targetVersion, true) || !converted.wrote)
            return false;
        dwgRW typedReader(output.string().c_str());
        LocalXRecordReplayInterface typedRead;
        if (!typedReader.read(&typedRead, false) || typedRead.records.size() != 1u
            || typedRead.records.front().m_rawDataValid
            || typedRead.records.front().m_dataEntries.size() != 2u
            || typedRead.records.front().m_dataEntries.front().type()
                   != DRW_Variant::STRING
            || std::string(typedRead.records.front().m_dataEntries.front().c_str())
                   != "seed")
            return false;
    }
    return true;
}

bool runRawDwgReplayContract() {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path() / "libdxfrw-s110-raw-replay.dwg";
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dwgRW writer(output.string().c_str());
    LocalRawReplayInterface writeIface(&writer);
    const bool writeOk = writer.write(&writeIface, DRW::AC1027, true);
    const dwgRW::WriteSkipCounters skips = writer.getWriteSkipCounters();
    if (!writeOk
        || !writeIface.registeredFirst_ || !writeIface.registeredSecond_
        || !writeIface.registeredThird_
        || !writeIface.rejectedNullClass_ || !writeIface.replayedFirst_
        || !writeIface.rejectedUnpairedModeler_
        || !writeIface.rejectedModelerHandleRemap_
        || !writeIface.rejectedModelerRawFrameEdit_
        || !writeIface.rejectedModelerTypedEdit_
        || !writeIface.rejectedModelerBodyEdit_
        || !writeIface.rejectedModelerHistoryLink_
        || !writeIface.rejectedModelerOwnerEdit_
        || !writeIface.rejectedModelerDataStorage_
        || !writeIface.rejectedMalformed_ || !writeIface.rejectedNullObject_
        || !writeIface.rejectedEmptyObject_ || !writeIface.rejectedWrongVersion_
        || !writeIface.rejectedWrongSectionVersion_
        || !writeIface.rejectedInvalidEncoding_ || !writeIface.rejectedEncrypted_
        || !writeIface.rejectedOversized_ || !writeIface.rejectedEmptySectionName_
        || !writeIface.rejectedMalformedAcdsSection_
        || !writeIface.replayedAcdsSection_
        || !writeIface.replayedSecond_
        || !writeIface.rejectedDuplicateHandle_ || !writeIface.replayedThird_
        || !writeIface.replayedSection_ || !writeIface.rejectedDuplicateSection_) {
        std::cerr << "raw replay writer contract failed: write=" << writeOk
                  << " modeler=" << writeIface.replayedModeler_
                  << " modeler-remap-refused="
                  << writeIface.rejectedModelerHandleRemap_
                  << " modeler-raw-frame-edit-refused="
                  << writeIface.rejectedModelerRawFrameEdit_
                  << " modeler-edit-refused="
                  << writeIface.rejectedModelerTypedEdit_
                  << " modeler-body-refused="
                  << writeIface.rejectedModelerBodyEdit_
                  << " modeler-history-refused="
                  << writeIface.rejectedModelerHistoryLink_
                  << " modeler-owner-refused="
                  << writeIface.rejectedModelerOwnerEdit_
                  << " modeler-acds-refused="
                  << writeIface.rejectedModelerDataStorage_
                  << " raw-skips=" << skips.rawObjectWrites
                  << " section-skips=" << skips.rawSectionWrites << '\n';
        std::filesystem::remove(output, ec);
        return false;
    }
    if (skips.rawObjectWrites < 5 || skips.rawSectionWrites < 6
        || skips.classRegistrations < 1) {
        std::filesystem::remove(output, ec);
        return false;
    }

    dwgRW reader(output.string().c_str());
    LocalRawReplayInterface readIface;
    const bool readOk = reader.read(&readIface, true);
    const auto findObject = [&readIface](std::uint32_t handle)
        -> const DRW_UnsupportedObject* {
        for (const DRW_UnsupportedObject& object : readIface.readObjects_) {
            if (object.m_handle == handle)
                return &object;
        }
        return nullptr;
    };
    const DRW_UnsupportedObject* first = findObject(0x700u);
    const DRW_UnsupportedObject* second = findObject(0x702u);
    const DRW_UnsupportedObject* third = findObject(0x706u);
    const DRW_UnsupportedObject* modelerRaw = findObject(0x708u);
    const DRW_ModelerGeometry* modelerTyped = nullptr;
    if (readIface.data_.mBlock != nullptr
        && readIface.data_.mBlock->ent.size() == 1u) {
        modelerTyped = dynamic_cast<const DRW_ModelerGeometry*>(
            readIface.data_.mBlock->ent.front());
    }
    const std::vector<std::string> expectedWriteEvents {
        "O:1800", "O:1792", "S:AcDb:AcDsPrototype_1b",
        "O:1794", "O:1798", "S:LocalRawS110"};
    const std::vector<std::string> expectedReadEvents {
        "O:1794", "O:1792", "O:1798",
        "S:AcDb:AcDsPrototype_1b", "S:LocalRawS110"};
    const bool rawObjectFramesMatch = first != nullptr && second != nullptr
        && third != nullptr && modelerRaw != nullptr
        && findObject(0x709u) == nullptr
        && first->m_handle == 0x700u && second->m_handle == 0x702u
        && first->m_className == "AcDbLocalRawReplay"
        && second->m_className == "AcDbLocalRawReplay"
        && third->m_className == "AcDbLocalRawReplayAlt"
        && modelerRaw->m_rawBytes == writeIface.modelerRaw_.m_rawBytes;
    const bool typedModelerMatches = readIface.data_.mBlock != nullptr
        && readIface.data_.mBlock->ent.size() == 1u
        && readIface.data_.mBlock->ent.front()->eType == DRW::E3DSOLID
        && readIface.data_.mBlock->ent.front()->handle == 0x708u
        && modelerTyped != nullptr
        && !modelerTyped->hasDataStorageBinaryData()
        && !modelerTyped->hasDataStorageRecord
        && modelerTyped->dataStorageData.empty()
        && modelerTyped->m_rawBytes == writeIface.modelerRaw_.m_rawBytes
        && modelerStorageFlagMatchesWireBit(
            writeIface.modelerRaw_.m_rawBytes, 0x708u, DRW::NoHandle, false);
    const bool readSectionMatch = readIface.readSections_.size() == 2
        && readIface.readSections_[0].m_name == "AcDb:AcDsPrototype_1b"
        && readIface.readSections_[0].m_data
               == writeIface.acdsSection_.m_data
        && readIface.readSections_[1].m_name == "LocalRawS110"
        && readIface.readSections_[1].m_data == writeIface.section_.m_data;
    const bool readContract = readOk && rawObjectFramesMatch
        && typedModelerMatches && readSectionMatch;
    const auto rawEvents = [](const std::vector<std::string>& events) {
        std::vector<std::string> result;
        for (const std::string& event : events) {
            if (event == "O:1792" || event == "O:1794"
                || event == "O:1798"
                || event == "S:AcDb:AcDsPrototype_1b"
                || event == "S:LocalRawS110")
                result.push_back(event);
        }
        return result;
    };
    const bool eventContract = writeIface.writeEvents_ == expectedWriteEvents
        && rawEvents(readIface.readEvents_) == expectedReadEvents;
    bool rejectedMutation = false;
    std::ifstream encoded(output, std::ios::binary);
    std::vector<std::uint8_t> encodedBytes(
        (std::istreambuf_iterator<char>(encoded)),
        std::istreambuf_iterator<char>());
    constexpr std::array<std::uint8_t, 4> payloadMarker {
        0x78u, 0x56u, 0x34u, 0x12u};
    const auto marker = std::search(encodedBytes.begin(), encodedBytes.end(),
                                    payloadMarker.begin(), payloadMarker.end());
    bool validBufferRead = false;
    if (marker != encodedBytes.end()) {
        dwgRW bufferReader(output.string().c_str());
        LocalRawReplayInterface bufferIface;
        const auto hasBufferHandle = [&bufferIface](std::uint32_t handle) {
            return std::any_of(bufferIface.readObjects_.begin(),
                               bufferIface.readObjects_.end(),
                               [handle](const DRW_UnsupportedObject& object) {
                                   return object.m_handle == handle;
                               });
        };
        validBufferRead = bufferReader.readBuffer(
            encodedBytes.data(), encodedBytes.size(), &bufferIface, true)
            && hasBufferHandle(0x700u) && hasBufferHandle(0x702u)
            && hasBufferHandle(0x706u)
            && bufferIface.readSections_.size() == 2
            && bufferIface.readSections_[0].m_name
                   == "AcDb:AcDsPrototype_1b"
            && bufferIface.readSections_[0].m_data
                   == writeIface.acdsSection_.m_data
            && bufferIface.readSections_[1].m_name == "LocalRawS110";
        *marker ^= 0x01u;
        dwgRW corruptedReader(output.string().c_str());
        LocalRawReplayInterface corruptedIface;
        const bool rejectedBufferMutation = !corruptedReader.readBuffer(
            encodedBytes.data(), encodedBytes.size(), &corruptedIface, true)
            && corruptedIface.readObjects_.empty();
        const DRW::error bufferMutationError = corruptedReader.getError();
        const DRW_OperationDiagnostic bufferDiagnostic =
            corruptedReader.getLastDiagnostic();
        const std::filesystem::path corruptedPath =
            std::filesystem::temp_directory_path()
            / "libdxfrw-s116-corrupted-replay.dwg";
        std::ofstream corruptedOutput(corruptedPath, std::ios::binary);
        corruptedOutput.write(
            reinterpret_cast<const char*>(encodedBytes.data()),
            static_cast<std::streamsize>(encodedBytes.size()));
        corruptedOutput.close();
        dwgRW corruptedFileReader(corruptedPath.string().c_str());
        LocalRawReplayInterface corruptedFileIface;
        const bool rejectedFileMutation = !corruptedFileReader.read(
            &corruptedFileIface, true) && corruptedFileIface.readObjects_.empty();
        const DRW::error fileMutationError = corruptedFileReader.getError();
        const DRW_OperationDiagnostic fileDiagnostic =
            corruptedFileReader.getLastDiagnostic();
        std::filesystem::remove(corruptedPath, ec);
        const bool equivalentDiagnostic =
            bufferDiagnostic.operation == fileDiagnostic.operation
            && bufferDiagnostic.phase == fileDiagnostic.phase
            && bufferDiagnostic.cause == fileDiagnostic.cause
            && bufferDiagnostic.code == fileDiagnostic.code
            && bufferDiagnostic.secondary.size() == fileDiagnostic.secondary.size();
        rejectedMutation = rejectedBufferMutation && rejectedFileMutation
            && bufferMutationError == fileMutationError && equivalentDiagnostic;
    }
    std::filesystem::remove(output, ec);

    const std::filesystem::path staleOutput =
        std::filesystem::temp_directory_path()
        / "libdxfrw-stale-modeler-owner-replay.dwg";
    struct StaleOutputCleanup {
        std::filesystem::path path;
        ~StaleOutputCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } staleCleanup{staleOutput};
    const std::string staleDestination = "preserve stale-owner destination";
    {
        std::ofstream previous(staleOutput, std::ios::binary | std::ios::trunc);
        previous << staleDestination;
        if (!previous)
            return false;
    }
    dwgRW staleWriter(staleOutput.string().c_str());
    LocalRawReplayInterface staleIface(&staleWriter, true);
    const bool rejectedStaleOwner =
        !staleWriter.write(&staleIface, DRW::AC1027, true)
        && !staleIface.replayedModeler_;
    std::ifstream staleRead(staleOutput, std::ios::binary);
    const std::string staleBytes(
        std::istreambuf_iterator<char>{staleRead},
        std::istreambuf_iterator<char>{});
    const bool staleDestinationPreserved = staleBytes == staleDestination;

    const bool result = readContract && eventContract && validBufferRead
        && rejectedMutation && rejectedStaleOwner
        && runNonemptyRawAcdsSectionRoundTrip()
        && runRawModelerDataStorageReplayContract()
        && runRawModelerDataStorageBlobReplayContract()
        && staleDestinationPreserved && writeIface.replayedModeler_
        && writeIface.capturedFirstFrame_
        && writeIface.firstFrame_.objectHandle == 0x700u
        && writeIface.firstFrame_.classNumber >= 500
        && writeIface.capturedSecondFrame_
        && writeIface.secondFrame_.objectHandle == 0x702u
        && writeIface.secondFrame_.classNumber >= 500
        && writeIface.capturedThirdFrame_
        && writeIface.thirdFrame_.objectHandle == 0x706u
        && writeIface.thirdFrame_.classNumber >= 500
        && writeIface.thirdFrame_.classNumber != writeIface.firstFrame_.classNumber;
    if (!result) {
        std::cerr << "raw replay detail: read=" << readContract
                  << " read-ok=" << readOk
                  << " raw-objects=" << rawObjectFramesMatch
                  << " typed-modeler=" << typedModelerMatches
                  << " sections=" << readSectionMatch
                  << " events=" << eventContract
                  << " buffer=" << validBufferRead
                  << " mutation=" << rejectedMutation
                  << " stale-owner=" << rejectedStaleOwner
                  << " stale-preserved=" << staleDestinationPreserved
                  << " modeler-remap-refused="
                  << writeIface.rejectedModelerHandleRemap_
                  << " modeler=" << writeIface.replayedModeler_
                  << " modeler-raw=" << (modelerRaw != nullptr)
                  << " typed-count=" << (readIface.data_.mBlock == nullptr
                        ? 0u : readIface.data_.mBlock->ent.size()) << '\n';
        for (const std::string& event : writeIface.writeEvents_)
            std::cerr << "  write-event " << event << '\n';
        for (const std::string& event : readIface.readEvents_)
            std::cerr << "  read-event " << event << '\n';
    }
    return result;
}
}
