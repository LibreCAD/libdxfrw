namespace {
template <typename Profile>
void verifyAuthorizedProxySizes(
        TestContext& t, const Profile (&profiles)[2],
        const std::size_t (&byteCounts)[5], const std::filesystem::path& directory) {
    for (const Profile& profile : profiles) {
        for (const bool binary : {false, true}) {
            for (const std::size_t byteCount : byteCounts) {
                const std::string generated =
                    makeProxyCircleRecipeOfSize(byteCount);
                dx_data authored;
                auto* cachedLine = new DRW_Line();
                cachedLine->basePoint = DRW_Coord(1.0, 2.0, 0.0);
                cachedLine->secPoint = DRW_Coord(3.0, 4.0, 0.0);
                cachedLine->numProxyGraph = static_cast<int>(byteCount);
                cachedLine->proxyGraphics = generated;
                const bool authorizationOk = byteCount == 0u
                    || (generated.size() == byteCount
                        && cachedLine->authorizeProxyGraphicsReplay(
                            profile.version, "ANSI_1252"));
                authored.mBlock->ent.push_back(cachedLine);
                auto* sentinel = new DRW_Line();
                sentinel->basePoint = DRW_Coord(90.0, 91.0, 0.0);
                sentinel->secPoint = DRW_Coord(92.0, 93.0, 0.0);
                authored.mBlock->ent.push_back(sentinel);

                const std::string suffix = binary ? "binary" : "ascii";
                const auto output = directory
                    / (std::string("authorized-") + profile.name + "-"
                       + suffix + "-" + std::to_string(byteCount) + ".dxf");
                dx_iface strictWriter;
                const bool exported = authorizationOk
                    && strictWriter.fileExport(
                        output.string(), profile.version, binary, &authored,
                        false, false,
                        dx_dxfSourceTextPolicy::Compatible,
                        DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);

                dx_data readback;
                dx_iface reader;
                const bool imported = exported
                    && reader.fileImport(output.string(), &readback, false);
                const DRW_Line* roundTripLine = nullptr;
                const DRW_Line* roundTripSentinel = nullptr;
                if (imported && readback.mBlock->ent.size() == 2u) {
                    auto entity = readback.mBlock->ent.cbegin();
                    roundTripLine = dynamic_cast<const DRW_Line*>(*entity++);
                    roundTripSentinel =
                        dynamic_cast<const DRW_Line*>(*entity);
                }
                ProxyWireSnapshot wire;
                const bool wireRead = exported
                    && readProxyWireSnapshot(output, binary, wire);

                std::vector<std::size_t> expectedChunkBytes;
                for (std::size_t remaining = byteCount; remaining > 0u;) {
                    const std::size_t chunk = std::min<std::size_t>(127u,
                                                                    remaining);
                    expectedChunkBytes.push_back(chunk);
                    remaining -= chunk;
                }
                const bool parsedBytesMatch = byteCount == 0u
                    ? roundTripLine != nullptr
                        && roundTripLine->numProxyGraph == 0
                        && roundTripLine->proxyGraphics.empty()
                    : roundTripLine != nullptr
                        && roundTripLine->numProxyGraph
                            == static_cast<int>(byteCount)
                        && roundTripLine->proxyGraphics == generated
                        && roundTripLine->proxyGraphicsProvenance().sourceVersion
                            == profile.version
                        && roundTripLine->proxyGraphicsProvenance().countCode
                            == profile.countCode
                        && !roundTripLine->proxyGraphicsProvenance()
                                .replayAuthorized;
                const bool wireMatches = wireRead
                    && wire.nextEntity == "LINE"
                    && (byteCount == 0u
                        ? wire.countCode == 0
                            && wire.declaredByteCount == 0u
                            && wire.payload.empty()
                            && wire.chunkByteCounts.empty()
                        : wire.countCode == profile.countCode
                            && wire.declaredByteCount == byteCount
                            && wire.payload == generated
                            && wire.chunkByteCounts == expectedChunkBytes);
                const bool sentinelMatches = roundTripSentinel != nullptr
                    && roundTripSentinel->basePoint.x == 90.0
                    && roundTripSentinel->basePoint.y == 91.0
                    && roundTripSentinel->secPoint.x == 92.0
                    && roundTripSentinel->secPoint.y == 93.0;
                const std::string label = std::string(binary ? "Binary " : "ASCII ")
                    + profile.name + " proxy cache length "
                    + std::to_string(byteCount)
                    + " writes exact count/chunks and preserves next entity";
                t.expect(authorizationOk && exported && parsedBytesMatch
                             && wireMatches && sentinelMatches,
                         label.c_str());
                t.expect(cachedLine->proxyGraphics == generated
                             && cachedLine->numProxyGraph
                                 == static_cast<int>(byteCount),
                         "proxy-cache emission leaves caller-owned bytes and count unchanged");
            }
        }
    }

}

void verifyStrictProxyRefusals(TestContext& t, const std::string& proxy,
        const std::filesystem::path& directory) {
    const auto makeAuthorizedSource = [](DRW::Version sourceVersion,
                                         const std::string& codePage,
                                         const std::string& bytes) {
        auto data = std::make_unique<dx_data>();
        auto* entity = new DRW_Line();
        entity->numProxyGraph = static_cast<int>(bytes.size());
        entity->proxyGraphics = bytes;
        if (!bytes.empty())
            (void)entity->authorizeProxyGraphicsReplay(sourceVersion, codePage);
        data->mBlock->ent.push_back(entity);
        return data;
    };
    const auto expectStrictRefusal = [&](const std::string& name,
                                         DRW::Version targetVersion,
                                         const std::string& outputCodePage,
                                         const std::string& bytes,
                                         bool corruptDeclaredCount) {
        auto data = makeAuthorizedSource(DRW::AC1021, "ANSI_1252", bytes);
        if (!outputCodePage.empty())
            data->headerC.addStr("$DWGCODEPAGE", outputCodePage, 3);
        if (corruptDeclaredCount && !data->mBlock->ent.empty())
            data->mBlock->ent.front()->numProxyGraph -= 1;
        const auto output = directory / ("strict-reject-" + name + ".dxf");
        dx_iface strictWriter;
        const bool exported = strictWriter.fileExport(
            output.string(), targetVersion, false, data.get(), false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
        t.expect(!exported && !std::filesystem::exists(output),
                 "strict proxy replay refusal is atomic before destination publication");
    };
    expectStrictRefusal("wrong-version", DRW::AC1024, {}, proxy, false);
    expectStrictRefusal("wrong-codepage", DRW::AC1021, "ANSI_932", proxy,
                        false);
    expectStrictRefusal("stale-count", DRW::AC1021, {}, proxy, true);
    expectStrictRefusal("indexed-layer", DRW::AC1021, {},
                        makeProxyCircleRecipeWithControl(16u), false);
    expectStrictRefusal("indexed-linetype", DRW::AC1021, {},
                        makeProxyCircleRecipeWithControl(18u), false);
    expectStrictRefusal("color-control", DRW::AC1021, {},
                        makeProxyCircleRecipeWithControl(14u), false);

    // Exercise the generic codec route directly: an indexed stream must
    // refuse atomically, and correcting the same caller permits a retry.
    for (const bool binary : {false, true}) {
        auto data = makeAuthorizedSource(DRW::AC1021, "ANSI_1252",
                                         makeProxyCircleRecipeWithControl(16u));
        DRW_Entity* entity = data->mBlock->ent.front();
        const std::string original = entity->proxyGraphics;
        const auto output = directory / (binary ? "proxy-control-retry-binary.dxf"
                                                : "proxy-control-retry-ascii.dxf");
        const std::string sentinel = "prior indexed proxy destination\n";
        { std::ofstream file(output, std::ios::binary); file << sentinel; }
        class DirectProxyWriter final : public dx_iface {
        public:
            bool finalizeDxfWrite() override { return true; }
        } adapter;
        dxfRW codec(output.string().c_str());
        adapter.dxfW = &codec;
        adapter.cData = data.get();
        adapter.currentBlock = data->mBlock;
        const bool refused = !codec.write(&adapter, DRW::AC1021, binary);
        std::ifstream existing(output, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(existing), {}};
        t.expect(refused && retained == sentinel && entity->proxyGraphics == original
                     && entity->numProxyGraph == static_cast<int>(original.size()),
                 "indexed proxy control refuses without changing destination or caller");
        existing.close();
        entity->proxyGraphics = proxy;
        entity->numProxyGraph = static_cast<int>(proxy.size());
        const bool authorized = entity->authorizeProxyGraphicsReplay(DRW::AC1021, "ANSI_1252");
        const bool written = authorized && codec.write(&adapter, DRW::AC1021, binary);
        dx_iface reader;
        dx_data readback;
        const bool imported = written && reader.fileImport(output.string(), &readback, false);
        t.expect(imported && !readback.mBlock->ent.empty()
                     && readback.mBlock->ent.front()->proxyGraphics == proxy,
                 "corrected primitive-only proxy retries and reads back unchanged");
    }

    const auto expectClassScopeRefusal = [&](const std::string& typeName,
                                             const auto& createEntity,
                                             const auto& fieldsUnchanged) {
        for (const bool binary : {false, true}) {
            for (const bool destinationExists : {false, true}) {
                dx_data authored;
                DRW_Entity* entity = createEntity();
                entity->numProxyGraph = static_cast<int>(proxy.size());
                entity->proxyGraphics = proxy;
                const bool authorized = entity->authorizeProxyGraphicsReplay(
                    DRW::AC1021, "ANSI_1252");
                authored.mBlock->ent.push_back(entity);
                const std::string suffix = binary ? "binary" : "ascii";
                const auto output = directory
                    / ("strict-class-scope-" + typeName + "-" + suffix
                       + (destinationExists ? "-existing.dxf" : "-absent.dxf"));
                const std::string sentinel = "class-scope destination sentinel\n";
                if (destinationExists) {
                    std::ofstream outputFile(
                        output, std::ios::binary | std::ios::trunc);
                    outputFile << sentinel;
                }
                dx_iface strictWriter;
                const bool exported = strictWriter.fileExport(
                    output.string(), DRW::AC1021, binary, &authored, false,
                    false, dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
                const bool destinationUnchanged = destinationExists
                    ? readWholeFile(output) == sentinel
                    : !std::filesystem::exists(output);
                const bool entityUnchanged = entity->numProxyGraph
                        == static_cast<int>(proxy.size())
                    && entity->proxyGraphics == proxy
                    && fieldsUnchanged(entity);
                const std::string refusalLabel =
                    "strict generic proxy replay refuses unqualified "
                    + typeName + " without publishing output";
                const std::string unchangedLabel = typeName
                    + " class fields and caller proxy cache stay unchanged on refusal";
                t.expect(authorized && !exported && destinationUnchanged,
                         refusalLabel.c_str());
                t.expect(entityUnchanged, unchangedLabel.c_str());
            }
        }
    };
    expectClassScopeRefusal(
        "MLEADER",
        []() -> DRW_Entity* {
            auto* entity = new DRW_MLeader();
            entity->styleTextColor = 7;
            return entity;
        },
        [](DRW_Entity* base) {
            const auto* entity = dynamic_cast<const DRW_MLeader*>(base);
            return entity != nullptr && entity->styleTextColor == 7;
        });
    expectClassScopeRefusal(
        "OLE2FRAME",
        [&]() -> DRW_Entity* {
            auto* entity = new DRW_Ole2Frame();
            entity->m_payloadBytes = {0x4f, 0x4c, 0x45};
            entity->m_declaredPayloadLength = 3u;
            entity->m_payloadPresent = true;
            return entity;
        },
        [](DRW_Entity* base) {
            const auto* entity = dynamic_cast<const DRW_Ole2Frame*>(base);
            return entity != nullptr && entity->m_payloadPresent
                && entity->m_declaredPayloadLength == 3u
                && entity->m_payloadBytes
                    == std::vector<std::uint8_t>{0x4f, 0x4c, 0x45};
        });
    expectClassScopeRefusal(
        "OLEFRAME",
        [&]() -> DRW_Entity* {
            auto* entity = new DRW_OleFrame();
            entity->m_payloadBytes = {0x4f, 0x4c, 0x45};
            entity->m_declaredPayloadLength = 3u;
            entity->m_payloadPresent = true;
            return entity;
        },
        [](DRW_Entity* base) {
            const auto* entity = dynamic_cast<const DRW_OleFrame*>(base);
            return entity != nullptr && entity->m_payloadPresent
                && entity->m_declaredPayloadLength == 3u
                && entity->m_payloadBytes
                    == std::vector<std::uint8_t>{0x4f, 0x4c, 0x45};
        });

    auto duplicateRawAndTyped = makeAuthorizedSource(
        DRW::AC1021, "ANSI_1252", proxy);
    auto* duplicateTyped = dynamic_cast<DRW_Line*>(
        duplicateRawAndTyped->mBlock->ent.front());
    duplicateTyped->handle = 0xA0u;
    DRW_RawDxfObject duplicateRaw;
    duplicateRaw.name = "LINE";
    duplicateRaw.handle = duplicateTyped->handle;
    duplicateRaw.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
    duplicateRaw.m_version = DRW::AC1021;
    duplicateRaw.groups = {
        {5, std::string("A0")},
        {330, std::string("1F")},
        {100, std::string("AcDbEntity")},
        {8, std::string("0")},
        {100, std::string("AcDbLine")},
        {10, 10.0}, {20, 20.0}, {30, 0.0},
        {11, 15.0}, {21, 25.0}, {31, 0.0}};
    duplicateRawAndTyped->mBlock->rawEntities.push_back(
        {1u, duplicateRaw});
    const auto duplicateOutput =
        directory / "strict-reject-duplicate-raw-and-typed.dxf";
    dx_iface duplicateWriter;
    const bool duplicateExported = duplicateWriter.fileExport(
        duplicateOutput.string(), DRW::AC1021, false,
        duplicateRawAndTyped.get(), false, false,
        dx_dxfSourceTextPolicy::Compatible,
        DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
    t.expect(!duplicateExported && !std::filesystem::exists(duplicateOutput),
             "strict export refuses a same-handle raw-plus-typed entity before publication");
}

template <typename Profile, typename Encode, typename Next>
void verifyScopedProxyPayloads(TestContext& t, const Profile (&profiles)[2],
        const std::string& proxy, const Encode& encodeHex, const Next& next) {
    const auto writeScopedProxyRecords = [&](dxfWriter& writer,
                                               const Profile& profile,
                                               const std::string& subclass,
                                               const std::string& classPayload,
                                               int classLengthCode) {
        return writer.writeString(100, "AcDbEntity")
            && (profile.countCode == 92
                ? writer.writeInt32(92, static_cast<int>(proxy.size()))
                : writer.writeInt64(160,
                    static_cast<std::int64_t>(proxy.size())))
            && writer.writeString(310, encodeHex(proxy))
            && writer.writeString(100, subclass)
            && writer.writeInt32(classLengthCode,
                                 static_cast<int>(classPayload.size()))
            && writer.writeString(310, encodeHex(classPayload))
            && !writer.hasWriteError();
    };
    const std::string olePayload("OLE\x01\x02", 5u);
    for (const Profile& profile : profiles) {
        for (const bool binary : {false, true}) {
            std::ostringstream mleaderBytes(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> mleaderWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&mleaderBytes))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&mleaderBytes));
            mleaderWriter->setVersion(profile.name, true);
            mleaderWriter->setCodePage("ANSI_1252");
            const bool mleaderWritten =
                mleaderWriter->writeString(100, "AcDbEntity")
                && (profile.countCode == 92
                    ? mleaderWriter->writeInt32(
                        92, static_cast<int>(proxy.size()))
                    : mleaderWriter->writeInt64(
                        160, static_cast<std::int64_t>(proxy.size())))
                && mleaderWriter->writeString(310, encodeHex(proxy))
                && mleaderWriter->writeString(100, "AcDbMLeader")
                && mleaderWriter->writeInt32(92, 7)
                && !mleaderWriter->hasWriteError();
            std::istringstream mleaderInput(
                mleaderBytes.str(), std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> mleaderReader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&mleaderInput))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&mleaderInput));
            mleaderReader->setVersion(profile.name, true);
            mleaderReader->setCodePage("ANSI_1252");
            ProxyMLeaderCapture parsedMLeader;
            bool mleaderParsed = mleaderWritten;
            while (mleaderParsed) {
                int code = 0;
                if (!mleaderReader->readRec(&code))
                    break;
                mleaderParsed = parsedMLeader.parseRecord(code, mleaderReader);
            }
            t.expect(mleaderWritten && mleaderParsed
                         && parsedMLeader.numProxyGraph
                             == static_cast<int>(proxy.size())
                         && parsedMLeader.proxyGraphics == proxy
                         && parsedMLeader.styleTextColor == 7,
                     "MLEADER common proxy count and subclass text color stay in distinct group-92 scopes");

            std::ostringstream ole2Bytes(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> ole2Writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&ole2Bytes))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&ole2Bytes));
            ole2Writer->setVersion(profile.name, true);
            ole2Writer->setCodePage("ANSI_1252");
            const bool ole2Written =
                writeScopedProxyRecords(*ole2Writer, profile,
                    "AcDbOle2Frame", olePayload, 90);
            std::istringstream ole2Input(ole2Bytes.str(),
                                         std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> ole2Reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&ole2Input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&ole2Input));
            ole2Reader->setVersion(profile.name, true);
            ole2Reader->setCodePage("ANSI_1252");
            ProxyOle2FrameCapture parsedOle2;
            bool ole2Parsed = ole2Written;
            while (ole2Parsed) {
                int code = 0;
                if (!ole2Reader->readRec(&code))
                    break;
                ole2Parsed = parsedOle2.parseRecord(code, ole2Reader);
            }
            t.expect(ole2Written && ole2Parsed
                         && parsedOle2.numProxyGraph
                             == static_cast<int>(proxy.size())
                         && parsedOle2.proxyGraphics == proxy
                         && parsedOle2.m_payloadBytes
                             == std::vector<std::uint8_t>(
                                 olePayload.begin(), olePayload.end()),
                     "OLE2FRAME common proxy chunks stay separate from class group-310 payload");

            std::ostringstream oleBytes(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> oleWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&oleBytes))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&oleBytes));
            oleWriter->setVersion(profile.name, true);
            oleWriter->setCodePage("ANSI_1252");
            const bool oleWritten =
                writeScopedProxyRecords(*oleWriter, profile,
                    "AcDbOleFrame", olePayload, 90);
            std::istringstream oleInput(oleBytes.str(),
                                        std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> oleReader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&oleInput))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&oleInput));
            oleReader->setVersion(profile.name, true);
            oleReader->setCodePage("ANSI_1252");
            ProxyOleFrameCapture parsedOle;
            bool oleParsed = oleWritten;
            while (oleParsed) {
                int code = 0;
                if (!oleReader->readRec(&code))
                    break;
                oleParsed = parsedOle.parseRecord(code, oleReader);
            }
            t.expect(oleWritten && oleParsed
                         && parsedOle.numProxyGraph
                             == static_cast<int>(proxy.size())
                         && parsedOle.proxyGraphics == proxy
                         && parsedOle.m_payloadBytes
                             == std::vector<std::uint8_t>(
                                 olePayload.begin(), olePayload.end()),
                     "OLEFRAME common proxy chunks stay separate from class group-310 payload");
        }
    }

    next();
}

void testTypedProxyGraphicLossPolicy(TestContext& t) {
    const std::string proxy = makeProxyCircleRecipe();
    const DRW_ProxyGraphicDecodeResult inspected =
        DRW_ProxyGraphicDecoder::inspect(proxy);
    t.expect(proxy.size() == 72u && inspected.completed()
                 && inspected.recognizedPrimitiveChunkCount == 1u
                 && inspected.consumedByteCount == proxy.size(),
             "source-only 72-byte circle recipe has one complete primitive chunk");

    DRW_Line owner;
    ProxyCircleCapture capture;
    const DRW_ProxyGraphicDecodeResult decoded =
        DRW_ProxyGraphicDecoder::decode(proxy, DRW::AC1027, capture, owner);
    t.expect(decoded.completed() && decoded.emittedPrimitiveCount == 1u
                 && decoded.consumedByteCount == proxy.size()
                 && capture.unexpectedCallbacks == 0u
                 && capture.circles.size() == 1u
                 && capture.circles.front().basePoint.x == 2.0
                 && capture.circles.front().basePoint.y == 3.0
                 && capture.circles.front().basePoint.z == 4.0
                 && capture.circles.front().radious == 5.0
                 && capture.circles.front().extPoint.x == 0.0
                 && capture.circles.front().extPoint.y == 0.0
                 && capture.circles.front().extPoint.z == 1.0,
             "proxy circle callback independently recovers exact center/radius/normal");

    dx_data source;
    auto* line = new DRW_Line();
    line->basePoint = DRW_Coord(10.0, 20.0, 0.0);
    line->secPoint = DRW_Coord(15.0, 25.0, 0.0);
    line->numProxyGraph = static_cast<int>(proxy.size());
    line->proxyGraphics = proxy;
    source.mBlock->ent.push_back(line);

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-proxy-loss-policy-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary proxy-loss-policy directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    for (const bool binary : {false, true}) {
        const std::string suffix = binary ? "binary" : "ascii";
        const auto absent = directory / ("strict-absent-" + suffix + ".dxf");
        dx_iface absentWriter;
        const bool absentWritten = absentWriter.fileExport(
            absent.string(), DRW::AC1027, binary, &source, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
        t.expect(!absentWritten && !std::filesystem::exists(absent),
                 "strict conversion refuses typed proxy loss without creating output");

        const auto sentinel = directory / ("strict-sentinel-" + suffix + ".dxf");
        {
            std::ofstream output(sentinel, std::ios::binary | std::ios::trunc);
            output << "proxy destination sentinel\n";
        }
        dx_iface sentinelWriter;
        const bool sentinelWritten = sentinelWriter.fileExport(
            sentinel.string(), DRW::AC1027, binary, &source, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
        t.expect(!sentinelWritten
                     && readWholeFile(sentinel) == "proxy destination sentinel\n",
                 "strict conversion preserves an existing destination on proxy-loss refusal");

        const auto compatible = directory / ("compatible-" + suffix + ".dxf");
        dx_iface compatibleWriter;
        const bool compatibleWritten = compatibleWriter.fileExport(
            compatible.string(), DRW::AC1027, binary, &source, false);
        dx_data readback;
        dx_iface reader;
        const bool imported = compatibleWritten
            && reader.fileImport(compatible.string(), &readback, false);
        const auto* roundTripLine = imported && readback.mBlock->ent.size() == 1u
            ? dynamic_cast<const DRW_Line*>(readback.mBlock->ent.front()) : nullptr;
        t.expect(imported && roundTripLine != nullptr
                     && roundTripLine->basePoint.x == 10.0
                     && roundTripLine->basePoint.y == 20.0
                     && roundTripLine->secPoint.x == 15.0
                     && roundTripLine->secPoint.y == 25.0
                     && roundTripLine->numProxyGraph == 0
                     && roundTripLine->proxyGraphics.empty(),
                 "compatible library export keeps typed LINE but does not falsely claim proxy-byte preservation");
    }
    t.expect(line->numProxyGraph == static_cast<int>(proxy.size())
                 && line->proxyGraphics == proxy,
             "strict refusal and compatible export leave caller-owned proxy cache unchanged");

    struct Profile {
        const char* name;
        DRW::Version version;
        int countCode;
    };
    const Profile profiles[] = {
        {"AC1021", DRW::AC1021, 92},
        {"AC1024", DRW::AC1024, 160}
    };
    const std::size_t byteCounts[] = {0u, 127u, 128u, 255u, 256u};
    verifyAuthorizedProxySizes(t, profiles, byteCounts, directory);

    const auto encodeHex = [](const std::string& bytes) {
        static const char digits[] = "0123456789ABCDEF";
        std::string hex;
        hex.reserve(bytes.size() * 2u);
        for (const unsigned char byte : bytes) {
            hex.push_back(digits[byte >> 4u]);
            hex.push_back(digits[byte & 0x0fu]);
        }
        return hex;
    };
    const auto writeParsedSource = [&](const std::filesystem::path& path,
                                       const Profile& profile,
                                       bool binary,
                                       const std::string& bytes) {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        if (!output)
            return false;
        if (binary)
            output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion(profile.name, true);
        writer->setCodePage("ANSI_1252");
        const std::string hex = encodeHex(bytes);
        bool written = writer->writeString(0, "SECTION")
            && writer->writeString(2, "HEADER")
            && writer->writeString(9, "$ACADVER")
            && writer->writeString(1, profile.name)
            && writer->writeString(9, "$DWGCODEPAGE")
            && writer->writeString(3, "ANSI_1252")
            && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "SECTION")
            && writer->writeString(2, "ENTITIES")
            && writer->writeString(0, "LINE")
            && writer->writeString(5, "A0")
            && writer->writeString(100, "AcDbEntity")
            && writer->writeString(8, "0");
        if (written) {
            written = profile.countCode == 92
                ? writer->writeInt32(92, static_cast<int>(bytes.size()))
                : writer->writeInt64(160,
                    static_cast<std::int64_t>(bytes.size()));
        }
        written = written && writer->writeString(310, hex)
            && writer->writeString(100, "AcDbLine")
            && writer->writeDouble(10, 10.0)
            && writer->writeDouble(20, 20.0)
            && writer->writeDouble(30, 0.0)
            && writer->writeDouble(11, 15.0)
            && writer->writeDouble(21, 25.0)
            && writer->writeDouble(31, 0.0)
            && writer->writeString(0, "LINE")
            && writer->writeString(5, "A1")
            && writer->writeString(100, "AcDbEntity")
            && writer->writeString(8, "0")
            && writer->writeString(100, "AcDbLine")
            && writer->writeDouble(10, 90.0)
            && writer->writeDouble(20, 91.0)
            && writer->writeDouble(30, 0.0)
            && writer->writeDouble(11, 92.0)
            && writer->writeDouble(21, 93.0)
            && writer->writeDouble(31, 0.0)
            && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "EOF");
        output.flush();
        return written && !writer->hasWriteError() && output.good();
    };
    for (const Profile& profile : profiles) {
        for (const bool binary : {false, true}) {
            const auto input = directory / (std::string("parsed-indexed-")
                + profile.name + (binary ? "-binary.dxf" : "-ascii.dxf"));
            const auto output = directory / (std::string("parsed-indexed-output-")
                + profile.name + (binary ? "-binary.dxf" : "-ascii.dxf"));
            const std::string indexed = makeProxyCircleRecipeWithControl(16u);
            dx_iface sourceReader;
            dx_data data;
            const bool imported = writeParsedSource(input, profile, binary, indexed)
                && sourceReader.fileImport(input.string(), &data, false);
            DRW_Line* line = imported && !data.mBlock->ent.empty()
                ? dynamic_cast<DRW_Line*>(data.mBlock->ent.front()) : nullptr;
            const bool authorized = line && line->authorizeProxyGraphicsReplay();
            const std::string sentinel = "prior parsed indexed proxy destination\n";
            { std::ofstream file(output, std::ios::binary); file << sentinel; }
            dx_iface writer;
            const bool exported = authorized && writer.fileExport(
                output.string(), profile.version, binary, &data, false, false,
                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
            std::ifstream file(output, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(file), {}};
            t.expect(authorized && !exported && bytes == sentinel
                         && line->proxyGraphics == indexed,
                     "parsed indexed proxy refuses atomically without changing caller bytes");
        }
    }
    for (const Profile& profile : profiles) {
        for (const bool sourceBinary : {false, true}) {
            const std::string sourceEncoding = sourceBinary ? "binary" : "ascii";
            const auto input = directory
                / (std::string("parsed-source-") + profile.name + "-"
                   + sourceEncoding + ".dxf");
            const bool sourceWritten = writeParsedSource(
                input, profile, sourceBinary, proxy);
            dx_iface sourceReader;
            dx_data parsed;
            const bool sourceParsed = sourceWritten
                && sourceReader.fileImport(input.string(), &parsed, false);
            DRW_Line* parsedLine = nullptr;
            DRW_Line* parsedSentinel = nullptr;
            if (sourceParsed && parsed.mBlock->ent.size() == 2u) {
                auto entity = parsed.mBlock->ent.begin();
                parsedLine = dynamic_cast<DRW_Line*>(*entity++);
                parsedSentinel = dynamic_cast<DRW_Line*>(*entity);
            }
            const bool parsedProvenance = parsedLine != nullptr
                && parsedLine->proxyGraphics == proxy
                && parsedLine->numProxyGraph == static_cast<int>(proxy.size())
                && parsedLine->proxyGraphicsProvenance().origin
                    == DRW_ProxyGraphicsOrigin::ParsedDxf
                && parsedLine->proxyGraphicsProvenance().encoding
                    == (sourceBinary ? DRW_ProxyGraphicsEncoding::DxfBinary
                                     : DRW_ProxyGraphicsEncoding::DxfAscii)
                && parsedLine->proxyGraphicsProvenance().sourceVersion
                    == profile.version
                && parsedLine->proxyGraphicsProvenance().sourceCodePage
                    == "ANSI_1252"
                && parsedLine->proxyGraphicsProvenance().countCode
                    == profile.countCode
                && !parsedLine->proxyGraphicsProvenance().replayAuthorized;
            const bool authorization = parsedProvenance
                && parsedLine->authorizeProxyGraphicsReplay();

            for (const bool outputBinary : {false, true}) {
                const std::string outputEncoding = outputBinary
                    ? "binary" : "ascii";
                const auto output = directory
                    / (std::string("parsed-replay-") + profile.name + "-"
                       + sourceEncoding + "-" + outputEncoding + ".dxf");
                dx_iface strictWriter;
                const bool exported = authorization
                    && strictWriter.fileExport(
                        output.string(), profile.version, outputBinary,
                        &parsed, false, false,
                        dx_dxfSourceTextPolicy::Compatible,
                        DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
                dx_iface outputReader;
                dx_data readback;
                const bool imported = exported
                    && outputReader.fileImport(output.string(), &readback,
                                               false);
                const DRW_Line* roundTripLine = nullptr;
                const DRW_Line* roundTripSentinel = nullptr;
                if (imported && readback.mBlock->ent.size() == 2u) {
                    auto entity = readback.mBlock->ent.cbegin();
                    roundTripLine = dynamic_cast<const DRW_Line*>(*entity++);
                    roundTripSentinel = dynamic_cast<const DRW_Line*>(*entity);
                }
                ProxyWireSnapshot wire;
                const bool wireRead = exported
                    && readProxyWireSnapshot(output, outputBinary, wire);
                const bool roundTripMatches = roundTripLine != nullptr
                    && roundTripLine->proxyGraphics == proxy
                    && roundTripLine->numProxyGraph
                        == static_cast<int>(proxy.size())
                    && roundTripLine->proxyGraphicsProvenance().sourceVersion
                        == profile.version
                    && roundTripLine->proxyGraphicsProvenance().countCode
                        == profile.countCode
                    && !roundTripLine->proxyGraphicsProvenance()
                            .replayAuthorized;
                const bool sentinelMatches = parsedSentinel != nullptr
                    && roundTripSentinel != nullptr
                    && parsedSentinel->basePoint.x == 90.0
                    && parsedSentinel->basePoint.y == 91.0
                    && roundTripSentinel->basePoint.x == 90.0
                    && roundTripSentinel->basePoint.y == 91.0
                    && roundTripSentinel->secPoint.x == 92.0
                    && roundTripSentinel->secPoint.y == 93.0;
                const std::vector<std::size_t> expectedChunks{proxy.size()};
                const bool wireMatches = wireRead
                    && wire.countCode == profile.countCode
                    && wire.declaredByteCount == proxy.size()
                    && wire.payload == proxy
                    && wire.chunkByteCounts == expectedChunks
                    && wire.nextEntity == "LINE";
                const std::string label = std::string(profile.name) + " "
                    + sourceEncoding + " parsed cache replays to "
                    + outputEncoding + " only after explicit acknowledgment";
                t.expect(sourceParsed && parsedProvenance && authorization
                             && exported && imported && roundTripMatches
                             && sentinelMatches && wireMatches,
                         label.c_str());
                t.expect(parsedLine != nullptr
                             && parsedLine->proxyGraphics == proxy
                             && parsedLine->numProxyGraph
                                 == static_cast<int>(proxy.size())
                             && parsedLine->proxyGraphicsProvenance()
                                    .replayAuthorized,
                         "parsed-cache replay leaves acknowledged source bytes and count unchanged");
            }
        }
    }

    verifyScopedProxyPayloads(t, profiles, proxy, encodeHex, [&]() {
        verifyStrictProxyRefusals(t, proxy, directory);
    });
}

class ProxyProvenanceLine final : public DRW_Line {
public:
    bool parseRecord(int code, const std::unique_ptr<dxfReader>& reader) {
        return DRW_Line::parseCode(code, reader);
    }
};

std::string encodeProxyBytesAsHex(const std::string& bytes) {
    static constexpr char digits[] = "0123456789ABCDEF";
    std::string hex;
    hex.reserve(bytes.size() * 2u);
    for (const unsigned char byte : bytes) {
        hex.push_back(digits[byte >> 4u]);
        hex.push_back(digits[byte & 0x0fu]);
    }
    return hex;
}

void testProxyGraphicsReplayProvenance(TestContext& t) {
    const std::string proxy = makeProxyCircleRecipe();

    DRW_Line callerSupplied;
    callerSupplied.numProxyGraph = static_cast<int>(proxy.size());
    callerSupplied.proxyGraphics = proxy;
    t.expect(callerSupplied.proxyGraphicsProvenance().origin
                 == DRW_ProxyGraphicsOrigin::Unspecified
                 && !callerSupplied.proxyGraphicsProvenance().replayAuthorized
                 && callerSupplied.authorizeProxyGraphicsReplay(
                     DRW::AC1021, "ANSI_1252")
                 && callerSupplied.proxyGraphicsProvenance().origin
                     == DRW_ProxyGraphicsOrigin::CallerSupplied
                 && callerSupplied.proxyGraphicsProvenance().declaredByteCount
                     == proxy.size()
                 && callerSupplied.proxyGraphicsProvenance().replayAuthorized,
             "caller-supplied proxy cache needs explicit exact-length authorization");
    DRW_Line copied(callerSupplied);
    t.expect(copied.proxyGraphicsProvenance().origin
                 == DRW_ProxyGraphicsOrigin::CallerSupplied
                 && copied.proxyGraphicsProvenance().replayAuthorized
                 && copied.proxyGraphics == proxy,
             "proxy-cache provenance and authorization survive entity copy");
    copied.revokeProxyGraphicsReplayAuthorization();
    copied.reset();
    t.expect(copied.proxyGraphicsProvenance().origin
                 == DRW_ProxyGraphicsOrigin::Unspecified
                 && copied.proxyGraphicsProvenance().encoding
                     == DRW_ProxyGraphicsEncoding::Unknown
                 && !copied.proxyGraphicsProvenance().replayAuthorized
                 && copied.numProxyGraph == 0 && copied.proxyGraphics.empty(),
             "entity reset clears proxy-cache provenance and authorization");
    DRW_Line mismatched;
    mismatched.numProxyGraph = static_cast<int>(proxy.size() + 1u);
    mismatched.proxyGraphics = proxy;
    t.expect(!mismatched.authorizeProxyGraphicsReplay(
                     DRW::AC1021, "ANSI_1252")
                 && !mismatched.proxyGraphicsProvenance().replayAuthorized,
             "incomplete caller-supplied proxy cache cannot be authorized");
    DRW_Line callerEdited;
    callerEdited.numProxyGraph = static_cast<int>(proxy.size());
    callerEdited.proxyGraphics = proxy;
    const bool initiallyAuthorized =
        callerEdited.authorizeProxyGraphicsReplay(
            DRW::AC1021, "ANSI_1252");
    callerEdited.revokeProxyGraphicsReplayAuthorization();
    callerEdited.proxyGraphics.push_back('\x7f');
    callerEdited.numProxyGraph = static_cast<int>(callerEdited.proxyGraphics.size());
    t.expect(initiallyAuthorized && callerEdited.authorizeProxyGraphicsReplay(
                 DRW::AC1021, "ANSI_1252")
                 && callerEdited.proxyGraphicsProvenance().origin
                     == DRW_ProxyGraphicsOrigin::CallerSupplied
                 && callerEdited.proxyGraphicsProvenance().declaredByteCount
                     == callerEdited.proxyGraphics.size(),
             "caller-authored byte/count edits require revoke then explicit re-authorization");

    struct Profile {
        const char* version;
        DRW::Version sourceVersion;
        int countCode;
    };
    const Profile profiles[] = {
        {"AC1021", DRW::AC1021, 92},
        {"AC1024", DRW::AC1024, 160}
    };
    const std::string hex = encodeProxyBytesAsHex(proxy);
    for (const Profile& profile : profiles) {
        for (const bool binary : {false, true}) {
            std::ostringstream encoded(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
            writer->setVersion(profile.version, true);
            const bool countWritten = profile.countCode == 92
                ? writer->writeInt32(profile.countCode,
                                     static_cast<int>(proxy.size()))
                : writer->writeInt64(profile.countCode,
                                     static_cast<std::int64_t>(proxy.size()));
            const bool recordsWritten = countWritten
                && writer->writeString(310, hex)
                && !writer->hasWriteError() && encoded.good();

            const std::string wireBytes = encoded.str();
            std::istringstream input(wireBytes,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion(profile.version, true);
            reader->setCodePage("ANSI_1252");
            ProxyProvenanceLine parsed;
            int code = 0;
            bool parseOk = recordsWritten;
            std::size_t recordsRead = 0u;
            while (parseOk && reader->readRec(&code)) {
                ++recordsRead;
                parseOk = parsed.parseRecord(code, reader);
            }
            const DRW_ProxyGraphicsProvenance& provenance =
                parsed.proxyGraphicsProvenance();
            const bool parsedAsExpected = parseOk && recordsRead == 2u
                && parsed.numProxyGraph == static_cast<int>(proxy.size())
                && parsed.proxyGraphics == proxy
                && provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDxf
                && provenance.encoding == (binary
                    ? DRW_ProxyGraphicsEncoding::DxfBinary
                    : DRW_ProxyGraphicsEncoding::DxfAscii)
                && provenance.sourceVersion == profile.sourceVersion
                && provenance.sourceCodePage == "ANSI_1252"
                && provenance.countCode == profile.countCode
                && provenance.declaredByteCount == proxy.size()
                && !provenance.replayAuthorized;
            const std::string label = std::string(binary ? "binary " : "ASCII ")
                + profile.version + " parsed cache retains wire provenance and stays unauthorized";
            t.expect(parsedAsExpected, label.c_str());

            const bool wrongCodePageRejected =
                !parsed.authorizeProxyGraphicsReplay(profile.sourceVersion,
                                                     "ANSI_932");
            parsed.basePoint.x += 1.0;
            t.expect(wrongCodePageRejected
                         && !parsed.proxyGraphicsProvenance().replayAuthorized
                         && parsed.authorizeProxyGraphicsReplay()
                         && parsed.proxyGraphicsProvenance().origin
                             == DRW_ProxyGraphicsOrigin::ParsedDxf
                         && parsed.proxyGraphicsProvenance().sourceVersion
                             == profile.sourceVersion,
                     "read-then-edited proxy cache stays blocked until explicit caller acknowledgment");
            parsed.revokeProxyGraphicsReplayAuthorization();
            t.expect(!parsed.proxyGraphicsProvenance().replayAuthorized,
                     "proxy-cache replay acknowledgment can be revoked");
        }
    }

    struct SimpleEntityProfile {
        const char* typeName;
        const char* dxfName;
    };
    const SimpleEntityProfile simpleEntityProfiles[] = {
        {"POINT", "POINT"},
        {"CIRCLE", "CIRCLE"},
        {"ARC", "ARC"},
        {"ELLIPSE", "ELLIPSE"}
    };
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-proxy-simple-entities-" + std::to_string(nonce));
    std::error_code directoryError;
    if (!std::filesystem::create_directory(directory, directoryError)
        || directoryError) {
        t.expect(false, "temporary proxy simple-entity directory is available");
        return;
    }
    struct SimpleEntityCleanup {
        std::filesystem::path path;
        ~SimpleEntityCleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};
    for (const Profile& profile : profiles) {
        for (const SimpleEntityProfile& entityProfile : simpleEntityProfiles) {
            for (const bool binary : {false, true}) {
                dx_data authored;
                std::unique_ptr<DRW_Entity> entity;
                if (std::string(entityProfile.typeName) == "POINT") {
                    auto point = std::make_unique<DRW_Point>();
                    point->basePoint = DRW_Coord(2.0, 3.0, 4.0);
                    point->xAxisAngle = 0.25;
                    entity = std::move(point);
                } else if (std::string(entityProfile.typeName) == "CIRCLE") {
                    auto circle = std::make_unique<DRW_Circle>();
                    circle->basePoint = DRW_Coord(2.0, 3.0, 4.0);
                    circle->radious = 5.0;
                    entity = std::move(circle);
                } else if (std::string(entityProfile.typeName) == "ARC") {
                    auto arc = std::make_unique<DRW_Arc>();
                    arc->basePoint = DRW_Coord(2.0, 3.0, 4.0);
                    arc->radious = 5.0;
                    arc->staangle = 0.25;
                    arc->endangle = 1.5;
                    entity = std::move(arc);
                } else {
                    auto ellipse = std::make_unique<DRW_Ellipse>();
                    ellipse->basePoint = DRW_Coord(2.0, 3.0, 4.0);
                    // DXF stores the major-axis vector in WCS; it must be
                    // perpendicular to the default +Z extrusion normal.
                    ellipse->secPoint = DRW_Coord(6.0, 8.0, 0.0);
                    ellipse->ratio = 0.5;
                    ellipse->staparam = 0.25;
                    ellipse->endparam = 1.75;
                    entity = std::move(ellipse);
                }
                entity->numProxyGraph = static_cast<int>(proxy.size());
                entity->proxyGraphics = proxy;
                const bool authorized = entity->authorizeProxyGraphicsReplay(
                    profile.sourceVersion, "ANSI_1252");
                authored.mBlock->ent.push_back(entity.release());
                auto* sentinel = new DRW_Line();
                sentinel->basePoint = DRW_Coord(90.0, 91.0, 0.0);
                sentinel->secPoint = DRW_Coord(92.0, 93.0, 0.0);
                authored.mBlock->ent.push_back(sentinel);

                const std::string suffix = binary ? "binary" : "ascii";
                const auto output = directory
                    / (std::string("authorized-simple-") + profile.version + "-"
                       + entityProfile.typeName + "-" + suffix + ".dxf");
                dx_iface strictWriter;
                const bool exported = authorized && strictWriter.fileExport(
                    output.string(), profile.sourceVersion, binary, &authored,
                    false, false,
                    dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
                dx_data readback;
                dx_iface reader;
                const bool imported = exported
                    && reader.fileImport(output.string(), &readback, false);
                const DRW_Entity* roundTrip = nullptr;
                const DRW_Line* roundTripSentinel = nullptr;
                if (imported && readback.mBlock->ent.size() == 2u) {
                    auto item = readback.mBlock->ent.cbegin();
                    roundTrip = *item++;
                    roundTripSentinel = dynamic_cast<const DRW_Line*>(*item);
                }
                bool geometryMatches = false;
                if (roundTrip != nullptr
                    && std::string(entityProfile.typeName) == "POINT") {
                    const auto* point = dynamic_cast<const DRW_Point*>(roundTrip);
                    geometryMatches = point != nullptr
                        && point->basePoint.x == 2.0
                        && point->basePoint.y == 3.0
                        && point->basePoint.z == 4.0
                        && point->xAxisAngle == 0.25;
                } else if (roundTrip != nullptr
                           && std::string(entityProfile.typeName) == "CIRCLE") {
                    const auto* circle = dynamic_cast<const DRW_Circle*>(roundTrip);
                    geometryMatches = circle != nullptr
                        && circle->basePoint.x == 2.0
                        && circle->basePoint.y == 3.0
                        && circle->basePoint.z == 4.0
                        && circle->radious == 5.0;
                } else if (roundTrip != nullptr
                           && std::string(entityProfile.typeName) == "ARC") {
                    const auto* arc = dynamic_cast<const DRW_Arc*>(roundTrip);
                    geometryMatches = arc != nullptr
                        && arc->basePoint.x == 2.0
                        && arc->basePoint.y == 3.0
                        && arc->basePoint.z == 4.0
                        && arc->radious == 5.0
                        && arc->staangle == 0.25
                        && arc->endangle == 1.5;
                } else if (roundTrip != nullptr) {
                    const auto* ellipse =
                        dynamic_cast<const DRW_Ellipse*>(roundTrip);
                    geometryMatches = ellipse != nullptr
                        && ellipse->basePoint.x == 2.0
                        && ellipse->basePoint.y == 3.0
                        && ellipse->basePoint.z == 4.0
                        && ellipse->secPoint.x == 6.0
                        && ellipse->secPoint.y == 8.0
                        && ellipse->secPoint.z == 0.0
                        && ellipse->ratio == 0.5
                        && ellipse->staparam == 0.25
                        && ellipse->endparam == 1.75;
                }
                ProxyWireSnapshot wire;
                const bool wireRead = exported && readProxyWireSnapshot(
                    output, binary, wire, entityProfile.dxfName);
                const std::vector<std::size_t> expectedChunks{proxy.size()};
                const std::string label = std::string(binary ? "Binary " : "ASCII ")
                    + profile.version + " " + entityProfile.typeName
                    + " proxy replay retains payload, geometry, and sentinel";
                if (!exported) {
                    const auto* sourceEntity = authored.mBlock->ent.front();
                    const DRW_ProxyGraphicsProvenance& sourceProvenance =
                        sourceEntity->proxyGraphicsProvenance();
                    std::cerr << label << " source-eType="
                              << static_cast<int>(sourceEntity->eType)
                              << " source-version="
                              << static_cast<int>(sourceProvenance.sourceVersion)
                              << " target-version="
                              << static_cast<int>(profile.sourceVersion)
                              << " count-code=" << sourceProvenance.countCode
                              << " bytes=" << sourceEntity->proxyGraphics.size()
                              << " authorized=" << sourceProvenance.replayAuthorized
                              << '\n';
                }
                t.expect(authorized && exported && imported
                             && roundTrip != nullptr && geometryMatches
                             && roundTrip->numProxyGraph
                                 == static_cast<int>(proxy.size())
                             && roundTrip->proxyGraphics == proxy
                             && roundTrip->proxyGraphicsProvenance()
                                    .sourceVersion == profile.sourceVersion
                             && roundTrip->proxyGraphicsProvenance().countCode
                                 == profile.countCode
                             && roundTripSentinel != nullptr
                             && roundTripSentinel->basePoint.x == 90.0
                             && roundTripSentinel->basePoint.y == 91.0
                             && roundTripSentinel->secPoint.x == 92.0
                             && roundTripSentinel->secPoint.y == 93.0
                             && wireRead && wire.countCode == profile.countCode
                             && wire.declaredByteCount == proxy.size()
                             && wire.payload == proxy
                             && wire.chunkByteCounts == expectedChunks
                             && wire.nextEntity == "LINE",
                         label.c_str());
            }
        }
    }
}
} // namespace

#include "../rendering_projection_controls.h"
#include "../rendering_publication_controls.h"

void DxIfaceMaterialReferenceTestAccess::limitMLineBlockSource(dx_iface& value) {
    DxIfaceTableSourceTestAccess::rendering(*value.cData).maxCompoundBodyBytes=0u;
}
bool DxIfaceMaterialReferenceTestAccess::mlineBlockSourceCaptureFailed(const dx_data& value) {
    return DxIfaceTableSourceTestAccess::rendering(value).compoundBodyCaptureFailed;
}
DxIfaceMaterialReferenceTestAccess::MLineBlockModelSwap
DxIfaceMaterialReferenceTestAccess::replaceMLineBlockModel(dx_data& value) {
    auto& source=DxIfaceTableSourceTestAccess::rendering(value);
    for(auto& block:source.blockSources)for(auto& model:block.second.mlineModels)if(model.second) {
        const auto owner=block.second.mlineModelOwners.find(model.first);
        if(owner==block.second.mlineModelOwners.end()||owner->second.get()!=model.second.get()
            ||owner->second.owner_before(model.second)||model.second.owner_before(owner->second))
            throw std::runtime_error("MLINE source owner anchor mismatch");
        MLineBlockModelSwap saved{block.first,model.first,model.second,owner->second};
        model.second=std::make_shared<const DRW_MLine>(*model.second);return saved;
    }
    throw std::runtime_error("MLINE block model missing");
}
bool DxIfaceMaterialReferenceTestAccess::mlineBlockOwnerUnchanged(const dx_data& value,const MLineBlockModelSwap& saved) {
    const auto& source=DxIfaceTableSourceTestAccess::rendering(value);
    const auto& block=source.blockSources.at(saved.block);
    const auto& model=block.mlineModels.at(saved.dispatch);const auto& anchor=block.mlineModelOwners.at(saved.dispatch);
    return model.get()!=saved.original.get()&&anchor.get()==saved.anchor.get()
        &&!anchor.owner_before(saved.anchor)&&!saved.anchor.owner_before(anchor)
        &&model->handle==saved.original->handle&&model->parentHandle==saved.original->parentHandle
        &&model->styleName==saved.original->styleName&&model->styleHandle==saved.original->styleHandle;
}
bool DxIfaceMaterialReferenceTestAccess::restoreMLineBlockModel(dx_data& value,const MLineBlockModelSwap& saved) {
    if(!mlineBlockOwnerUnchanged(value,saved))return false;
    DxIfaceTableSourceTestAccess::rendering(value).blockSources.at(saved.block).mlineModels.at(saved.dispatch)=saved.original;
    return true;
}
std::function<void()> DxIfaceMaterialReferenceTestAccess::removeMLineLinetypeOrigin(dx_data& value,std::uint32_t handle) {
    auto& source=DxIfaceTableSourceTestAccess::rendering(value);auto& audit=source.resourceOriginAudits.at(handle);
    auto saved=audit;audit.reset();
    return [&value,handle,saved]{DxIfaceTableSourceTestAccess::rendering(value).resourceOriginAudits.at(handle)=saved;};
}
std::function<void()> DxIfaceMaterialReferenceTestAccess::unqualifyMLineLinetypeOrigin(dx_data& value,std::uint32_t handle) {
    auto& source=DxIfaceTableSourceTestAccess::rendering(value);auto& audit=source.resourceOriginAudits.at(handle);
    const auto saved=audit;if(!saved||saved->index>=source.resourceOriginAuditOwners.size()
        ||source.resourceOriginAuditOwners[saved->index]!=saved)return {};
    using Audit=std::remove_cv_t<std::remove_reference_t<decltype(*saved)>>;
    auto replacement=std::make_shared<Audit>(*saved);replacement->originBound=false;
    audit=replacement;source.resourceOriginAuditOwners[saved->index]=replacement;
    return [&value,handle,saved]{auto& current=DxIfaceTableSourceTestAccess::rendering(value);
        current.resourceOriginAudits.at(handle)=saved;current.resourceOriginAuditOwners.at(saved->index)=saved;};
}
std::function<void()> DxIfaceMaterialReferenceTestAccess::removeMLineDictionaryOrigin(dx_data& value,std::uint32_t handle) {
    auto& source=DxIfaceTableSourceTestAccess::rendering(value);auto& audit=source.structuralAudits.at(handle);
    auto saved=audit;audit.reset();
    return [&value,handle,saved]{DxIfaceTableSourceTestAccess::rendering(value).structuralAudits.at(handle)=saved;};
}
std::function<void()> DxIfaceMaterialReferenceTestAccess::removeMLineConsumerEvidence(dx_data& value,bool block) {
    auto& source=DxIfaceTableSourceTestAccess::rendering(value);
    if(!block) {
        for(std::size_t i=0u;i<source.entitiesDeliveries.size();++i)if(source.entitiesDeliveries[i].certificate) {
            auto saved=source.entitiesDeliveries[i].certificate;source.entitiesDeliveries[i].certificate.reset();
            return [&value,i,saved]{DxIfaceTableSourceTestAccess::rendering(value).entitiesDeliveries.at(i).certificate=saved;};
        }
    } else {
        for(const auto& item:source.blockSources)if(!item.second.mlineModels.empty()) {
            const auto found=source.blockOriginAudits.find(item.first);
            if(found==source.blockOriginAudits.end()||!found->second)continue;
            const auto handle=item.first;auto saved=found->second;found->second.reset();
            return [&value,handle,saved]{DxIfaceTableSourceTestAccess::rendering(value).blockOriginAudits.at(handle)=saved;};
        }
    }
    return {};
}
std::function<void()> DxIfaceMaterialReferenceTestAccess::misbindMLineLinetypeName(dx_data& value) {
    auto& source=DxIfaceTableSourceTestAccess::rendering(value);
    std::string key;if(!dx_symbol_output::nameKey("EditDash",key))return {};
    const auto named=source.resourceNames.find({dx_tableResourceFamily::LineType,key});
    if(named==source.resourceNames.end()||named->second!=0x103u){std::cerr<<"original EditDash source index missing\n";return {};}
    const auto saved=named->second;named->second=0x102u;
    return [&value,saved,key]{DxIfaceTableSourceTestAccess::rendering(value).resourceNames.at({dx_tableResourceFamily::LineType,key})=saved;};
}

#include "../rendering_model_controls.h"
#include "../visual_style_property_controls.h"

namespace mlineFlagEditControls {
using materialConsumerControls::Tags;

bool literal(const std::filesystem::path& path, bool binary, int changedFlags) {
    using Row = mlineStyleAuthorityControls::Row;
    const auto rows = mlineStyleAuthorityControls::records(path, binary);
    std::size_t matched = 0u;
    std::map<std::string, const Row*> identities;
    const Row* style = nullptr;
    for (const Row& row : rows) {
        if (!row.id.empty() && !identities.emplace(row.id, &row).second)
            return false;
        if (row.type == "MLINESTYLE") {
            if (style != nullptr || row.owner.empty())
                return false;
            style = &row;
        }
    }
    if (style == nullptr)
        return false;
    for (const Row& row : rows) {
        if (row.type != "MLINE")
            continue;
        const auto values = [](const Row& target, int code) {
            std::vector<std::string> result;
            for (const auto& field : target.fields) {
                if (field.first == code)
                    result.push_back(field.second);
            }
            return result;
        };
        const auto x = values(row, 10);
        if (x.size() != 1u)
            return false;
        const double baseX = std::stod(x.front());
        const int expectedFlags = baseX == 1.0 ? changedFlags
            : baseX == 4.0 ? 1 : -1;
        const auto owner = identities.find(row.owner);
        const auto blockNames = owner == identities.end()
            ? std::vector<std::string>{} : values(*owner->second, 2);
        const bool expectedSpace = baseX == 1.0
            ? row.section == "ENTITIES"
                && blockNames == std::vector<std::string>{"*Model_Space"}
            : baseX == 4.0
                && row.section == "BLOCKS"
                && blockNames == std::vector<std::string>{"AuthorityBlock"};
        const auto oneInteger = [&values, &row](int code, int expected) {
            const auto actual = values(row, code);
            return actual.size() == 1u && std::stoi(actual.front()) == expected;
        };
        if (expectedFlags < 0
            || !expectedSpace
            || owner == identities.end() || owner->second->type != "BLOCK_RECORD"
            || !oneInteger(71, expectedFlags)
            || !oneInteger(72, 2)
            || !oneInteger(73, 2)
            || values(row, 2) != std::vector<std::string>{"OLD_ENTITY_NAME"}
            || values(row, 340) != std::vector<std::string>{style->id})
            return false;
        ++matched;
    }
    return matched == 2u;
}

bool readback(const std::filesystem::path& path, bool binary,
        const std::vector<DRW_MLine>& expected) {
    dx_iface reader;
    dx_data actual;
    if (!reader.fileImport(path.string(), &actual, false))
        return false;
    const auto actualLines = mlineStyleAuthorityControls::consumers(actual);
    if (actualLines.size() != expected.size())
        return false;
    const DRW_MLineStyle* sourceStyle = nullptr;
    for (const DRW_MLineStyle& style : actual.mLineStyles) {
        if (style.name == "OLD_BODY_NAME") {
            if (sourceStyle != nullptr)
                return false;
            sourceStyle = &style;
        }
    }
    if (sourceStyle == nullptr)
        return false;
    for (const DRW_MLine& source : expected) {
        const auto found = std::find_if(actualLines.begin(), actualLines.end(),
            [&source](const DRW_MLine* line) {
                return line != nullptr
                    && line->basePoint.x == source.basePoint.x;
            });
        if (found == actualLines.end()
            || !mlineRetargetControls::sameConsumer(source, **found, false)
            || (*found)->styleHandle != sourceStyle->handle)
            return false;
    }
    const auto changed = std::find_if(expected.begin(), expected.end(),
        [](const DRW_MLine& line) { return line.basePoint.x == 1.0; });
    return changed != expected.end()
        && literal(path, binary, changed->openClosed);
}

std::vector<DRW_MLine> snapshotConsumers(dx_data& data) {
    std::vector<DRW_MLine> result;
    for (const DRW_MLine* line : mlineStyleAuthorityControls::consumers(data)) {
        if (line == nullptr)
            throw std::runtime_error("null MLINE in flag-edit source");
        result.emplace_back(*line);
    }
    return result;
}

bool run(const std::filesystem::path& dir) {
    const auto input = dir / "mline-flag-input.dxf";
    const auto output = dir / "mline-flag-output.dxf";
    std::size_t profiles = 0u;
    std::size_t readbacks = 0u;
    std::size_t refusals = 0u;
    std::size_t retries = 0u;
    const auto fail = [&](int line) {
        std::cerr << "MLINE group-71 flags line=" << line
                  << " profiles=" << profiles
                  << " readbacks=" << readbacks
                  << " refusals=" << refusals
                  << " retries=" << retries << '\n';
        return false;
    };

    // Autodesk's DXF reference defines bits 2, 4 and 8 as closed,
    // suppress-start-cap and suppress-end-cap respectively. Keep bit 1,
    // which records the existing non-empty vertex list, set in every case.
    for (bool sourceBinary : {false, true}) {
        for (bool outputBinary : {false, true}) {
            for (const int edit : {2, 4, 8}) {
                dx_iface adapter;
                dx_data data;
                if (!materialConsumerControls::write(input,
                        mlineStyleAuthorityControls::recipe(sourceBinary),
                        sourceBinary, "AC1027")
                    || !adapter.fileImport(input.string(), &data, false))
                    return fail(__LINE__);
                const auto consumers = mlineStyleAuthorityControls::consumers(data);
                if (consumers.size() != 2u)
                    return fail(__LINE__);
                auto selected = std::find_if(consumers.begin(), consumers.end(),
                    [](const DRW_MLine* line) {
                        return line != nullptr && line->basePoint.x == 1.0;
                    });
                if (selected == consumers.end() || (*selected)->openClosed != 1)
                    return fail(__LINE__);
                std::vector<DRW_MLine> expected = snapshotConsumers(data);
                for (auto& line : expected) {
                    if (line.basePoint.x == 1.0)
                        line.openClosed = 1 | edit;
                }
                (*selected)->openClosed = 1 | edit;
                const mlineRetargetControls::Snapshot caller(data);
                const bool exported = adapter.fileExport(output.string(),
                    DRW::AC1027, outputBinary, &data, false, true);
                const bool callerStable = caller.same(data);
                const bool fieldsMatch = exported
                    && literal(output, outputBinary, 1 | edit);
                const bool readbackMatches = fieldsMatch
                    && readback(output, outputBinary, expected);
                if (!exported || !callerStable || !fieldsMatch
                    || !readbackMatches) {
                    std::cerr << "MLINE flag detail sourceBinary=" << sourceBinary
                              << " outputBinary=" << outputBinary
                              << " edit=" << edit << " exported=" << exported
                              << " callerStable=" << callerStable
                              << " fieldsMatch=" << fieldsMatch
                              << " readbackMatches=" << readbackMatches << '\n';
                    return fail(__LINE__);
                }
                ++profiles;
                ++readbacks;
            }
        }
    }

    // Invalid signed state must leave the prior destination intact; correcting
    // the same model and retrying through the same adapter must then succeed.
    for (bool sourceBinary : {false, true}) {
        for (bool outputBinary : {false, true}) {
            dx_iface adapter;
            dx_data data;
            if (!materialConsumerControls::write(input,
                    mlineStyleAuthorityControls::recipe(sourceBinary),
                    sourceBinary, "AC1027")
                || !adapter.fileImport(input.string(), &data, false))
                return fail(__LINE__);
            const auto consumers = mlineStyleAuthorityControls::consumers(data);
            const auto selected = std::find_if(consumers.begin(), consumers.end(),
                [](const DRW_MLine* line) {
                    return line != nullptr && line->basePoint.x == 1.0;
                });
            if (consumers.size() != 2u || selected == consumers.end())
                return fail(__LINE__);
            (*selected)->openClosed = -1;
            const mlineRetargetControls::Snapshot refusedCaller(data);
            materialConsumerControls::sentinel(output);
            if (adapter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !dictionaryVarTransactionControls::keptWithoutTemporary(output)
                || !refusedCaller.same(data))
                return fail(__LINE__);
            ++refusals;

            (*selected)->openClosed = 1;
            const auto expected = snapshotConsumers(data);
            const mlineRetargetControls::Snapshot retryCaller(data);
            if (!adapter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !retryCaller.same(data)
                || !literal(output, outputBinary, 1)
                || !readback(output, outputBinary, expected))
                return fail(__LINE__);
            ++retries;
            ++readbacks;
        }
    }

    std::cout << "MLINE group-71 flag profiles=" << profiles
              << "; readbacks=" << readbacks
              << "; refusals=" << refusals
              << "; retries=" << retries << '\n';
    return profiles == 12u && readbacks == 16u
        && refusals == 4u && retries == 4u;
}

bool runTemporary() {
    const auto dir = std::filesystem::temp_directory_path()
        / ("libdxfrw-mline-flag-edit-"
            + std::to_string(std::chrono::steady_clock::now()
                                 .time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed = run(dir);
    if (passed) {
        std::error_code error;
        std::filesystem::remove_all(dir, error);
    } else {
        std::cerr << "MLINE group-71 flag evidence: " << dir << '\n';
    }
    return passed;
}
}
