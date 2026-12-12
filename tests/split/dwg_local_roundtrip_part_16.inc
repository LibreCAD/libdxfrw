namespace {
bool runBlockRecordXrefMetadataRoundTrip(
    const std::filesystem::path& parent) {
    const auto scratch = parent / ("libdxfrw-xref-metadata-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error))
        return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    for (const DRW::Version version : versions) {
     for (const bool overlay : {false, true}) {
      for (const bool unloaded : {false, true}) {
        const std::string suffix = std::to_string(static_cast<int>(version))
            + (overlay ? "-overlay" : "-reference")
            + (unloaded ? "-unloaded" : "-loaded");
        const auto output = scratch / ("xref-" + suffix + ".dwg");
        DRW_Block_Record sourceRecord = generatedXrefBlockRecord(
            version, overlay, !unloaded);
        if (!independentBlockRecordXrefBitsMatch(version, sourceRecord)) {
            std::cerr << "independent BLOCK_RECORD bit-walk mismatch for "
                      << suffix << '\n';
            return false;
        }
        dwgRW writer(output.string().c_str());
        XrefMetadataDwgWriter adapter(
            writer, std::move(sourceRecord), true,
            version > DRW::AC1014);
        if (!writer.write(&adapter, version, false) || !adapter.succeeded()
            || !adapter.rejectedXrefContentScope()) {
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            std::cerr << "XREF metadata writer failed for " << suffix
                      << " (error " << static_cast<int>(writer.getError())
                      << ", " << diagnostic.code << ": "
                      << diagnostic.message << ")\n";
            return false;
        }

        dx_data readback;
        XrefInsertCaptureReader reader;
        if (!reader.fileImport(output.string(), &readback, false)) {
            std::cerr << "XREF metadata read-back failed for " << suffix
                      << " (error "
                      << static_cast<int>(readback.dwgReadOutcome.error)
                      << ")\n";
            return false;
        }
        const DRW_Block_Record* xref = nullptr;
        const DRW_Block_Record* following = nullptr;
        const dx_ifaceBlock* xrefBlock = nullptr;
        const dx_ifaceBlock* followingBlock = nullptr;
        for (const DRW_Block_Record& record : readback.blockRecords) {
            if (record.name == "GENERATED_XREF")
                xref = &record;
            else if (record.name == "FOLLOWING_BLOCK")
                following = &record;
        }
        for (const dx_ifaceBlock* block : readback.blocks) {
            if (block != nullptr && block->name == "GENERATED_XREF") {
                xrefBlock = block;
            } else if (block != nullptr && block->name == "FOLLOWING_BLOCK")
                followingBlock = block;
        }
        const bool modern = version > DRW::AC1018;
        const int expectedFlags = 4 | 16 | 64
            | (overlay ? 8 : 0);
        const std::int32_t expectedIndex = version == DRW::AC1015
            ? 41 : version == DRW::AC1018 ? 32768 : -1;
        const std::string expectedPath = version == DRW::AC1015
            ? std::string{} : "refs/generated-source.dwg";
        if (xref == nullptr || following == nullptr
            || xrefBlock == nullptr || followingBlock == nullptr
            || reader.inserts.size()
                   != (version > DRW::AC1014 ? 1u : 0u)
            || !xrefBlock->ent.empty() || followingBlock->ent.size() != 1u
            || xref->insertHandles
                   != (version > DRW::AC1014
                           ? std::vector<std::uint32_t>{0xA123u}
                           : std::vector<std::uint32_t>{})
            || xref->layoutHandle != 0 || following->layoutHandle != 0
            || xref->xrefIndex != expectedIndex
            || xref->flags != expectedFlags
            || xref->xrefUnloaded != unloaded
            || xrefBlock->xrefUnloaded != unloaded
            || xref->xrefPath != expectedPath
            || xref->description != "generated XREF metadata"
            || xref->previewData != std::vector<std::uint8_t>{0xA5u, 0x5Au}
            || xref->xrefBlockHandle.ref != 0
            || xref->basePoint.x != 4.0 || xref->basePoint.y != 5.0
            || xref->basePoint.z != 6.0
            || xref->canExplode != (modern ? false : true)
            || xref->blockScaling != (modern ? 2u : 0u)
            || xref->insUnits != (modern ? 4 : 0)) {
            std::cerr << "XREF metadata mismatch for " << suffix << '\n';
            return false;
        }
        const auto* followingLine = dynamic_cast<const DRW_Line*>(
            followingBlock->ent.front());
        if (followingLine == nullptr
            || followingLine->parentHandle != following->handle
            || followingLine->basePoint.x != 10.0
            || followingLine->basePoint.y != 20.0
            || followingLine->secPoint.x != 30.0
            || followingLine->secPoint.y != 40.0) {
            std::cerr << "following geometry escaped ordinary block for " << suffix << '\n';
            return false;
        }
        if (version > DRW::AC1014) {
            const auto& xrefInsert = reader.inserts.front();
            if (xrefInsert.handle != 0xA123u
                || xrefInsert.space != DRW::ModelSpace
                || xrefInsert.parentHandle != DRW::NoHandle
                || xrefInsert.blockRecH.ref != xref->handle) {
                std::cerr << "XREF INSERT did not close the BLOCK_RECORD reverse list for "
                          << suffix << '\n';
                return false;
            }
        }
      }
     }
    }

    for (const auto version : versions) {
      for (unsigned fault = 0u;
           fault < (version > DRW::AC1014 ? 5u : 4u); ++fault) {
        const auto output = scratch / ("xref-refusal-"
            + std::to_string(static_cast<int>(version)) + "-"
            + std::to_string(fault) + ".dwg");
        auto invalid = generatedXrefBlockRecord(version, true);
        if (fault == 0u) invalid.xrefBlockHandle.ref = 0xDEADu;
        else if (fault == 1u) invalid.flags &= ~4;
        else if (fault == 2u) invalid.layoutHandle = 0xDEADu;
        else if (fault == 3u)
            invalid.xrefBlockHandle.ref64 = std::uint64_t{1} << 40u;
        const bool mismatchInsertMembership = fault == 4u;
        dwgRW writer(output.string().c_str());
        XrefMetadataDwgWriter absent(
            writer, invalid, false, mismatchInsertMembership, 0xA123u,
            mismatchInsertMembership ? 0xA124u : 0xA123u);
        const bool absentResult = writer.write(&absent, version, false);
        if (absentResult
            || (mismatchInsertMembership
                ? !absent.succeeded()
                : absent.succeeded() || absent.xrefRecordHandle() != 0u
                    || writer.getLastDiagnostic().code
                           != "dwg-block-callback")
            || std::filesystem::exists(output)) {
            std::cerr << "invalid XREF unexpectedly published a new destination\n";
            return false;
        }
        const std::string sentinel = "existing scratch-authored destination";
        {
            std::ofstream stream(output, std::ios::binary);
            stream << sentinel;
            if (!stream.good()) return false;
        }
        XrefMetadataDwgWriter existing(
            writer, invalid, false, mismatchInsertMembership, 0xA123u,
            mismatchInsertMembership ? 0xA124u : 0xA123u);
        if (writer.write(&existing, version, false)
            || (mismatchInsertMembership ? !existing.succeeded()
                                         : existing.succeeded()))
            return false;
        {
            std::ifstream stream(output, std::ios::binary);
            const std::string contents((std::istreambuf_iterator<char>(stream)),
                                       std::istreambuf_iterator<char>());
            if (contents != sentinel) {
                std::cerr << "failed XREF transaction changed existing destination\n";
                return false;
            }
        }
        XrefMetadataDwgWriter corrected(
            writer, generatedXrefBlockRecord(version, true), true,
            mismatchInsertMembership);
        if (!writer.write(&corrected, version, false) || !corrected.succeeded()
            || !corrected.rejectedXrefContentScope()) {
            std::cerr << "corrected XREF transaction failed on same facade\n";
            return false;
        }
        dx_data readback;
        XrefInsertCaptureReader reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || std::count_if(readback.blockRecords.begin(), readback.blockRecords.end(),
                [](const auto& record) {
                    return record.name == "GENERATED_XREF"
                        && record.layoutHandle == 0u && (record.flags & 12) == 12;
                }) != 1) {
            std::cerr << "corrected XREF destination did not read back uniquely\n";
            return false;
        }
        if (mismatchInsertMembership) {
            const auto record = std::find_if(
                readback.blockRecords.begin(), readback.blockRecords.end(),
                [](const DRW_Block_Record& value) {
                    return value.name == "GENERATED_XREF";
                });
            if (record == readback.blockRecords.end()
                || record->insertHandles
                       != std::vector<std::uint32_t>{0xA123u}
                || reader.inserts.size() != 1u
                || reader.inserts.front().handle != 0xA123u
                || reader.inserts.front().space != DRW::ModelSpace
                || reader.inserts.front().parentHandle != DRW::NoHandle
                || reader.inserts.front().blockRecH.ref != record->handle) {
                std::cerr << "corrected XREF membership retry did not close\n";
                return false;
            }
        }
      }
    }
    return true;
}

class PhysicalTableReadback final : public DRW_Table {
public:
    using DRW_Table::parseDwg;
};

class PhysicalStyleEedObserver final : public dx_iface,
                                      public DRW_DwgStyleEedSourceHandler {
public:
    bool wantsDwgStyleEedSource(
        std::uint32_t styleHandle) const noexcept override {
        return styleHandle == 0x11u;
    }
    void addDwgStyleEedSource(
        DRW::Version version, std::uint32_t styleHandle,
        const std::vector<DRW_TableEntry::PendingHandleRef>& appIds,
        bool allAppIdsResolve) noexcept override {
        ++observations;
        sourceVersion = version;
        observedStyleHandle = styleHandle;
        targetsResolve = allAppIdsResolve;
        try {
            appIdReferences = appIds;
        } catch (...) {
            captureFailed = true;
        }
    }
    bool wantsVerifiedTableCandidate(std::uint32_t handle) const noexcept override {
        return handle == 0x3u;
    }
    void verifiedTableCandidate(
        const DwgVerifiedTableCandidateTicket& ticket) noexcept override {
        ++styleControlTickets;
        styleControlTicketValid = ticket.kind()
                == DwgVerifiedTableCandidateKind::StyleControl
            && ticket.version() == DRW::AC1018
            && ticket.classNumber() == DRW::DwgStyleControlObjectType
            && ticket.handle() == 0x3u && ticket.offset() == 46u
            && ticket.ordinal() == 2u
            && ticket.space() == DRW_DwgFrameOffsetSpace::DecodedBuffer
            && ticket.frame().body().size() == 13u;
        const auto& body = ticket.frame().body();
        dwgBuffer buffer(body.data(), body.size(), nullptr);
        DRW_ObjControl control;
        const bool parsed = control.parseDwg(
            ticket.version(), &buffer, ticket.frame().bodyBitSize());
        styleControlTicketValid = styleControlTicketValid && parsed
            && buffer.isGood() && control.handle == 0x3u
            && control.orderedHandleSlots == std::vector<std::uint32_t>{0x11u}
            && control.orderedHandleRoles == std::vector<std::uint8_t>{2u};
    }

    std::size_t observations{0u};
    std::size_t styleControlTickets{0u};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    std::uint32_t observedStyleHandle{0u};
    std::vector<DRW_TableEntry::PendingHandleRef> appIdReferences;
    bool targetsResolve{false};
    bool captureFailed{false};
    bool styleControlTicketValid{false};
};

bool inspectPhysicalStyleEedAppIdBinding(
    const std::filesystem::path& inputPath) {
    PhysicalStyleEedObserver reader;
    dx_data data;
    if (!reader.fileImport(inputPath.string(), &data, false)) {
        std::cerr << "physical STYLE EED source import failed: " << inputPath
                  << '\n';
        return false;
    }
    const auto style = std::find_if(
        data.textStyles.begin(), data.textStyles.end(),
        [](const DRW_Textstyle& item) { return item.handle == 0x11u; });
    const auto appId = std::find_if(
        data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& item) { return item.handle == 0x12u; });
    const auto dimstyleAppId = std::find_if(
        data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& item) { return item.handle == 0xcdu; });
    const auto mleaderAppId = std::find_if(
        data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& item) { return item.handle == 0xd7u; });
    const bool extDataResolved = style != data.textStyles.end()
        && std::any_of(style->extData.begin(), style->extData.end(),
            [](const DRW_Variant* item) {
                return item && item->code() == 1001
                    && item->stringEquals("ACAD");
            })
        && std::any_of(style->extData.begin(), style->extData.end(),
            [](const DRW_Variant* item) {
                return item && item->code() == 1000
                    && item->stringEquals("Arial");
            });
    const bool passed = data.sourceVersion == DRW::AC1018
        && reader.observations == 1u && !reader.captureFailed
        && reader.styleControlTickets == 1u
        && reader.styleControlTicketValid
        && reader.sourceVersion == DRW::AC1018
        && reader.observedStyleHandle == 0x11u
        && reader.targetsResolve && reader.appIdReferences.size() == 1u
        && reader.appIdReferences.front().handleRef == 0x12u
        && appId != data.appIds.end() && appId->name == "ACAD"
        && dimstyleAppId != data.appIds.end()
        && dimstyleAppId->name == "ACAD_DSTYLE_DIMJOGGED_JOGANGLE_SYMBOL"
        && dimstyleAppId->hasUnchangedDwgSourceName()
        && mleaderAppId != data.appIds.end()
        && mleaderAppId->name == "ACAD_MLEADERVER"
        && mleaderAppId->hasUnchangedDwgSourceName()
        && style != data.textStyles.end() && style->font == "arial.ttf"
        && extDataResolved;
    std::cout << "physical STYLE EED APPID binding version="
              << static_cast<int>(data.sourceVersion)
              << " observations=" << reader.observations
              << " styleHandle=0x" << std::hex << reader.observedStyleHandle
              << " appidRefs=" << std::dec << reader.appIdReferences.size()
              << " targetsResolve=" << reader.targetsResolve
              << " styleControlTickets=" << reader.styleControlTickets
              << " styleControlTicketValid=" << reader.styleControlTicketValid
              << " typedAppid=" << (appId != data.appIds.end())
              << " typedSiblings=" << (dimstyleAppId != data.appIds.end())
              << '/' << (mleaderAppId != data.appIds.end())
              << " resolvedExtData=" << extDataResolved
              << " result=" << (passed ? "PASS" : "FAIL") << '\n';
    return passed;
}

bool inspectPhysicalStyleResourceAdapterBinding(
    const std::filesystem::path& inputPath) {
    dx_iface reader;
    dx_data data;
    const bool selected = reader.enableVerifiedStyleResourceSource(0x3u, 0x11u);
    const bool imported = selected
        && reader.fileImport(inputPath.string(), &data, false);
    const bool sourceBound = imported
        && dx_iface::hasUnchangedVerifiedStyleResourceSource(data, 0x3u, 0x11u);
    auto style = std::find_if(data.textStyles.begin(), data.textStyles.end(),
        [](const DRW_Textstyle& value) { return value.handle == 0x11u; });
    auto appId = std::find_if(data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& value) { return value.handle == 0x12u; });
    const bool haveStyle = style != data.textStyles.end();
    const bool haveAppId = appId != data.appIds.end();
    bool styleMutationRefused = false;
    bool styleRetryRestored = false;
    bool appIdMutationRefused = false;
    bool appIdRetryRestored = false;
    bool appIdMetadataMutationRefused = false;
    bool appIdMetadataRetryRestored = false;
    bool partialImportWithheld = false;
    bool restoredImportRetry = false;
    if (sourceBound && style != data.textStyles.end()) {
        const double originalHeight = style->height;
        style->height = originalHeight + 0.125;
        styleMutationRefused =
            !dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
        style->height = originalHeight;
        styleRetryRestored =
            dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
    }
    if (styleRetryRestored && appId != data.appIds.end()) {
        const std::string originalName = appId->name;
        appId->name += "_MUTATED";
        appIdMutationRefused =
            !dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
        appId->name = originalName;
        appIdRetryRestored =
            dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
    }
    if (appIdRetryRestored && appId != data.appIds.end()) {
        const auto originalUnknown71 = appId->unknown71;
        appId->unknown71 = static_cast<std::int16_t>(originalUnknown71 ^ 1);
        appIdMetadataMutationRefused =
            !dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
        appId->unknown71 = originalUnknown71;
        appIdMetadataRetryRestored =
            dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
    }

    std::ifstream sourceStream(inputPath, std::ios::binary);
    const std::string sourceBytes(
        (std::istreambuf_iterator<char>(sourceStream)),
        std::istreambuf_iterator<char>());
    const auto scratchPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-style-resource-truncated-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count())
           + ".dwg");
    bool scratchWritten = false;
    if (sourceStream.is_open() && sourceBytes.size() > 12u) {
        std::ofstream scratch(scratchPath, std::ios::binary);
        const auto prefixBytes = sourceBytes.size() / 2u;
        scratch.write(sourceBytes.data(),
                      static_cast<std::streamsize>(prefixBytes));
        scratchWritten = scratch.good();
    }
    if (scratchWritten) {
        const bool partialImport =
            reader.fileImport(scratchPath.string(), &data, false);
        partialImportWithheld = !partialImport
            && !dx_iface::hasUnchangedVerifiedStyleResourceSource(
                data, 0x3u, 0x11u);
    }
    std::error_code cleanupError;
    std::filesystem::remove(scratchPath, cleanupError);
    if (partialImportWithheld) {
        dx_data retryData;
        const bool retryImport =
            reader.fileImport(inputPath.string(), &retryData, false);
        restoredImportRetry = retryImport
            && dx_iface::hasUnchangedVerifiedStyleResourceSource(
                retryData, 0x3u, 0x11u);
    }
    bool sourceBoundExportSucceeded = false;
    bool sourceBoundStyleReadback = false;
    if (restoredImportRetry) {
        dx_data outputSource;
        const bool outputSourceImported =
            reader.fileImport(inputPath.string(), &outputSource, false);
        const auto outputPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-style-resource-output-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + ".dxf");
        sourceBoundExportSucceeded = outputSourceImported
            && reader.fileExport(outputPath.string(), DRW::AC1018, false,
                                 &outputSource, true);
        if (outputSourceImported) {
            const auto sunOwnerCount = [](const auto& rows) {
                return std::count_if(rows.begin(), rows.end(),
                    [](const auto& row) { return row.m_sunHandle != 0u; });
            };
            std::size_t namedSunRoots = 0u;
            if (outputSource.hasNamedObjectDictionary) {
                namedSunRoots = static_cast<std::size_t>(std::count_if(
                    outputSource.namedObjectDictionary.m_entries.begin(),
                    outputSource.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_SUN";
                    }));
            }
            std::size_t viewportSunOwners = 0u;
            const auto countViewportSunOwners =
                [&viewportSunOwners](const std::list<DRW_Entity*>& entities) {
                    viewportSunOwners += static_cast<std::size_t>(
                        std::count_if(entities.begin(), entities.end(),
                            [](const DRW_Entity* entity) {
                                const auto* viewport =
                                    dynamic_cast<const DRW_Viewport*>(entity);
                                return viewport != nullptr
                                    && viewport->m_sunHandle != 0u;
                            }));
                };
            if (outputSource.mBlock != nullptr)
                countViewportSunOwners(outputSource.mBlock->ent);
            for (const dx_ifaceBlock* block : outputSource.blocks) {
                if (block != nullptr)
                    countViewportSunOwners(block->ent);
            }
            std::cerr << "AC1018 SUN preflight graph: typed="
                      << outputSource.suns.size()
                      << " raw=" << outputSource.rawSunObjects.size()
                      << " vportOwners=" << sunOwnerCount(outputSource.VPorts)
                      << " viewOwners=" << sunOwnerCount(outputSource.views)
                      << " viewportOwners=" << viewportSunOwners
                      << " namedRoots=" << namedSunRoots << '\n';
            for (const DRW_Sun& sun : outputSource.suns) {
                std::cerr << "AC1018 SUN row handle=0x" << std::hex
                          << sun.handle << " parent=0x" << sun.parentHandle
                          << std::dec << " on=" << sun.m_isOn
                          << " classVersion=" << sun.m_classVersion
                          << " intensity=" << sun.m_intensity
                          << " shadow=" << sun.m_hasShadow << '\n';
            }
        }
        if (sourceBoundExportSucceeded) {
            dx_iface outputReader;
            dx_data outputData;
            const bool outputImported = outputReader.fileImport(
                outputPath.string(), &outputData, false);
            const auto sourceStyle = std::find_if(
                outputSource.textStyles.begin(), outputSource.textStyles.end(),
                [](const DRW_Textstyle& value) {
                    return value.handle == 0x11u;
                });
            sourceBoundStyleReadback = outputImported
                && sourceStyle != outputSource.textStyles.end()
                && std::any_of(outputData.textStyles.begin(),
                               outputData.textStyles.end(),
                    [&sourceStyle](const DRW_Textstyle& value) {
                        return value.name == sourceStyle->name
                            && value.font == sourceStyle->font;
                    });
        }
        std::error_code outputCleanupError;
        std::filesystem::remove(outputPath, outputCleanupError);
    }
    bool generatedGuardPrepared = false;
    bool generatedMutationRefused = false;
    bool generatedDestinationPreserved = false;
    bool generatedAsciiRetry = false;
    bool generatedAsciiReadback = false;
    bool generatedBinaryRetry = false;
    bool generatedBinaryReadback = false;
    const auto styleAppIdEedClosed = [](const DRW_Textstyle& style,
                                        const dx_data& owner) {
        bool sawAppId = false;
        for (const DRW_Variant* value : style.extData) {
            if (value == nullptr || value->code() != 1001)
                continue;
            sawAppId = true;
            std::size_t matches = 0u;
            for (const DRW_AppId& appId : owner.appIds) {
                if (value->stringEquals(appId.name))
                    ++matches;
            }
            if (matches != 1u)
                return false;
        }
        return sawAppId;
    };
    if (restoredImportRetry) {
        dx_iface generatedWriter;
        dx_data generatedImported;
        dx_data generatedOutput;
        const bool generatedSourceImported = reader.fileImport(
            inputPath.string(), &generatedImported, false);
        generatedGuardPrepared = generatedSourceImported
            && DxIfaceStyleResourceTestAccess::prepareBoundStyleOutput(
                generatedImported, generatedWriter, generatedOutput);
        auto generatedStyle = std::find_if(
            generatedOutput.textStyles.begin(), generatedOutput.textStyles.end(),
            [](const DRW_Textstyle& value) { return value.handle == 0x11u; });
        if (generatedGuardPrepared
            && generatedStyle != generatedOutput.textStyles.end()) {
            const double originalHeight = generatedStyle->height;
            const auto asciiPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-style-resource-bound-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            const std::string sentinel = "preserve-existing-style-output\n";
            {
                std::ofstream destination(asciiPath, std::ios::binary);
                destination.write(sentinel.data(),
                                  static_cast<std::streamsize>(sentinel.size()));
            }
            generatedStyle->height = originalHeight + 0.125;
            generatedMutationRefused = !generatedWriter.fileExport(
                asciiPath.string(), DRW::AC1018, false, &generatedOutput, true);
            std::ifstream afterRefusal(asciiPath, std::ios::binary);
            const std::string retained(
                (std::istreambuf_iterator<char>(afterRefusal)),
                std::istreambuf_iterator<char>());
            generatedDestinationPreserved = retained == sentinel;
            generatedStyle->height = originalHeight;
            generatedAsciiRetry = generatedWriter.fileExport(
                asciiPath.string(), DRW::AC1018, false, &generatedOutput, true);
            if (generatedAsciiRetry) {
                dx_iface readback;
                dx_data outputData;
                const bool imported = readback.fileImport(
                    asciiPath.string(), &outputData, false);
                generatedAsciiReadback = imported
                    && std::any_of(outputData.textStyles.begin(),
                                   outputData.textStyles.end(),
                        [&](const DRW_Textstyle& value) {
                            return value.name == generatedStyle->name
                                && value.font == generatedStyle->font
                                && value.height == generatedStyle->height
                                && styleAppIdEedClosed(value, outputData);
                        });
            }
            std::error_code cleanupError;
            std::filesystem::remove(asciiPath, cleanupError);

            const auto binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-style-resource-bound-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            generatedBinaryRetry = generatedWriter.fileExport(
                binaryPath.string(), DRW::AC1018, true, &generatedOutput, true);
            if (generatedBinaryRetry) {
                dx_iface readback;
                dx_data outputData;
                const bool imported = readback.fileImport(
                    binaryPath.string(), &outputData, false);
                generatedBinaryReadback = imported
                    && std::any_of(outputData.textStyles.begin(),
                                   outputData.textStyles.end(),
                        [&](const DRW_Textstyle& value) {
                            return value.name == generatedStyle->name
                                && value.font == generatedStyle->font
                                && value.height == generatedStyle->height
                                && styleAppIdEedClosed(value, outputData);
                        });
            }
            std::filesystem::remove(binaryPath, cleanupError);
        }
    }
    const bool passed = sourceBound && haveStyle && haveAppId
        && styleMutationRefused
        && styleRetryRestored && appIdMutationRefused && appIdRetryRestored
        && appIdMetadataMutationRefused && appIdMetadataRetryRestored
        && scratchWritten && partialImportWithheld && restoredImportRetry
        && generatedGuardPrepared && generatedMutationRefused
        && generatedDestinationPreserved && generatedAsciiRetry
        && generatedAsciiReadback && generatedBinaryRetry
        && generatedBinaryReadback;
    std::cout << "physical STYLE resource adapter binding selected=" << selected
              << " imported=" << imported << " sourceBound=" << sourceBound
              << " styleMutationRefused=" << styleMutationRefused
              << " styleRetryRestored=" << styleRetryRestored
              << " appIdMutationRefused=" << appIdMutationRefused
              << " appIdRetryRestored=" << appIdRetryRestored
              << " appIdMetadataMutationRefused="
              << appIdMetadataMutationRefused
              << " appIdMetadataRetryRestored="
              << appIdMetadataRetryRestored
              << " scratchWritten=" << scratchWritten
              << " partialImportWithheld=" << partialImportWithheld
              << " restoredImportRetry=" << restoredImportRetry
              << " sourceBoundExportSucceeded=" << sourceBoundExportSucceeded
              << " sourceBoundStyleReadback=" << sourceBoundStyleReadback
              << " generatedGuardPrepared=" << generatedGuardPrepared
              << " generatedMutationRefused=" << generatedMutationRefused
              << " generatedDestinationPreserved="
              << generatedDestinationPreserved
              << " generatedAsciiRetry=" << generatedAsciiRetry
              << " generatedAsciiReadback=" << generatedAsciiReadback
              << " generatedBinaryRetry=" << generatedBinaryRetry
              << " generatedBinaryReadback=" << generatedBinaryReadback
              << " result=" << (passed ? "PASS" : "FAIL") << '\n';
    return passed;
}

bool inspectPhysicalTableDirectCodec(const std::filesystem::path& inputPath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(inputPath.string(), &data, false)) {
        std::cerr << "physical TABLE probe import failed: "
                  << inputPath << '\n';
        return false;
    }
    std::cout << "physical TABLE probe revision="
              << static_cast<int>(data.sourceVersion)
              << " tables=" << data.tables.size() << '\n';
    bool diagnosedOneTable = false;
    for (DRW_Table& table : data.tables) {
        dwgBufferW body;
        dwgBufferW handles;
        const bool encoded = table.encodeDwg(
            DRW::AC1018, &body, 0u, nullptr, &handles);
        DRW_Table withoutRanges = table;
        withoutRanges.m_content.m_subrecordRanges.clear();
        dwgBufferW withoutRangeBody;
        dwgBufferW withoutRangeHandles;
        const bool withoutRangeEncoded = withoutRanges.encodeDwg(
            DRW::AC1018, &withoutRangeBody, 0u, nullptr,
            &withoutRangeHandles);
        DRW_Table zeroValueFlag = table;
        zeroValueFlag.m_valueFlag = 0;
        dwgBufferW zeroFlagBody;
        dwgBufferW zeroFlagHandles;
        const bool zeroFlagEncoded = zeroValueFlag.encodeDwg(
            DRW::AC1018, &zeroFlagBody, 0u, nullptr, &zeroFlagHandles);
        DRW_Table authorizedProxy = table;
        const bool proxyAuthorized =
            authorizedProxy.authorizeParsedDwgProxyGraphicsReplay();
        dwgBufferW authorizedProxyBody;
        dwgBufferW authorizedProxyHandles;
        const bool authorizedProxyEncoded = proxyAuthorized
            && authorizedProxy.encodeDwg(
                DRW::AC1018, &authorizedProxyBody, 0u, nullptr,
                &authorizedProxyHandles);
        DRW_Table withoutExtensionDictionary = authorizedProxy;
        withoutExtensionDictionary.xDictHandle = 0u;
        dwgBufferW withoutExtensionBody;
        dwgBufferW withoutExtensionHandles;
        const bool withoutExtensionEncoded =
            withoutExtensionDictionary.encodeDwg(
                DRW::AC1018, &withoutExtensionBody, 0u, nullptr,
                &withoutExtensionHandles);
        const bool directExtensionGate = table.xDictHandle != 0u
            && !encoded && proxyAuthorized && !authorizedProxyEncoded
            && withoutExtensionEncoded;
        bool authorizedProxyReadback = false;
        if (authorizedProxyEncoded) {
            dwgBufferW frame = authorizedProxyBody;
            const std::uint64_t contentEndBit = frame.bitCount();
            constexpr std::int32_t sentinel = 0xA1018;
            frame.putBitLong(sentinel);
            dwgBufferW typePrefix;
            typePrefix.putObjType(DRW::AC1018,
                static_cast<std::uint16_t>(table.getDwgClassNum()));
            frame.patchRawLong32AtBit(typePrefix.bitCount(),
                                      frame.bitCount());
            std::vector<std::uint8_t> frameBytes = frame.data();
            std::uint64_t frameBitCount = frame.bitCount();
            const bool handlesAppended = appendWireBits(
                frameBytes, frameBitCount, authorizedProxyHandles.data(),
                authorizedProxyHandles.bitCount());
            dwgBuffer frameInput(frameBytes.data(), frameBytes.size());
            PhysicalTableReadback decoded;
            authorizedProxyReadback = handlesAppended
                && decoded.parseDwg(DRW::AC1018, &frameInput)
                && frameInput.isGood()
                && frameInput.getPosition() * 8u + frameInput.getBitPos()
                    == contentEndBit
                && frameInput.getBitLong() == sentinel
                && frameInput.isGood()
                && decoded.proxyGraphics == table.proxyGraphics
                && decoded.numProxyGraph == table.numProxyGraph
                && decoded.blockRecH.ref == table.blockRecH.ref
                && decoded.m_content.m_rows.size()
                    == table.m_content.m_rows.size();
        }
        std::size_t nonemptyTextCells = 0u;
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                if (cell.m_contents.size() == 1u
                    && !cell.m_contents.front().m_text.empty())
                    ++nonemptyTextCells;
            }
        }
        std::cout << "TABLE handle=0x" << std::hex << table.handle
                  << std::dec << " class=" << table.getDwgClassNum()
                  << " grid=" << table.m_content.m_rows.size() << 'x'
                  << table.m_content.m_columns.size()
                  << " semantic=" << table.m_hasSemanticContent << '/'
                  << table.m_semanticContentComplete
                  << " textCells=" << nonemptyTextCells
                  << " ranges=" << table.m_content.m_subrecordRanges.size()
                  << " encoded=" << encoded
                  << " withoutRanges=" << withoutRangeEncoded
                  << " zeroFlag=" << zeroFlagEncoded
                  << " proxyAuthorized=" << proxyAuthorized
                  << " authorizedProxyEncoded=" << authorizedProxyEncoded
                  << " authorizedProxyReadback=" << authorizedProxyReadback
                  << " bodyBits=" << body.bitCount()
                  << " handleBits=" << handles.bitCount()
                  << " dataVersion=" << table.m_dataVersion
                  << " valueFlag=" << table.m_valueFlag
                  << " styleHandle=0x" << std::hex
                  << table.m_tableStyleHandle << " blockRecord=0x"
                  << table.blockRecH.ref << " ownerBlockRecord=0x"
                  << table.m_ownerBlockRecordHandle << std::dec
                  << " xDictHandle=0x" << std::hex << table.xDictHandle
                  << std::dec
                  << " blockHandleRole="
                  << static_cast<unsigned>(table.blockRecH.code) << '/'
                  << static_cast<unsigned>(table.blockRecH.rawCode) << '/'
                  << static_cast<unsigned>(table.blockRecH.size) << '/'
                  << table.blockRecH.ref64
                  << " layerHandle=" << table.dwgLayerHandle()
                  << " space=" << static_cast<int>(table.space)
                  << " linetypeHandle=" << table.dwgLinetypeHandle()
                  << " lineType='" << table.lineType << "'"
                  << " ltypeScale=" << table.ltypeScale
                  << " lineWeight=" << static_cast<int>(table.lWeight)
                  << " plotStyle=" << static_cast<int>(table.plotStyle)
                  << " color=" << table.color << " color24=" << table.color24
                  << " tableOverrideFlags=" << table.m_tableOverrideFlags
                  << " withoutExtensionEncoded=" << withoutExtensionEncoded
                  << " withoutExtensionBodyBits="
                  << withoutExtensionBody.bitCount()
                  << " withoutExtensionHandleBits="
                  << withoutExtensionHandles.bitCount()
                  << " directExtensionGate=" << directExtensionGate
                  << " borderFlags=" << table.m_borderColorOverrideFlags
                  << '/' << table.m_borderLineweightOverrideFlags << '/'
                  << table.m_borderVisibilityOverrideFlags
                  << " fields=" << table.m_content.m_fieldHandles.size()
                  << " merges=" << table.m_content.m_mergedRanges.size()
                  << " styleType=" << table.m_content.m_overrideStyleType
                  << " proxy=" << table.proxyGraphics.size() << '/'
                  << table.numProxyGraph
                  << " dataStorage=" << table.hasDataStorageRecord << '/'
                  << table.dataStorageHandle << '/'
                  << table.hasDataStoragePayloadMarker
                  << " extData=" << table.extData.size()
                  << " appData=" << table.appData.size()
                  << '\n';
        for (const DRW_TableColumn& column : table.m_content.m_columns) {
            std::cout << "  column width=" << column.m_width
                      << " style=" << column.m_styleId
                      << " overrideStyle=" << column.m_overrideStyleType
                      << " name='" << column.m_name << "'\n";
        }
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            std::cout << "  row height=" << row.m_height
                      << " style=" << row.m_styleId
                      << " overrideStyle=" << row.m_overrideStyleType
                      << " cells=" << row.m_cells.size() << '\n';
            for (const DRW_TableCell& cell : row.m_cells) {
                std::cout << "  cell type=" << cell.m_type
                          << " edge=" << cell.m_edgeFlags
                          << " virtual=" << static_cast<unsigned>(cell.m_virtualEdgeFlags)
                          << " merge=" << cell.m_isMerged << ':'
                          << cell.m_mergedWidth << 'x' << cell.m_mergedHeight
                          << " overrides=" << cell.m_overrideFlags
                          << " style=" << cell.m_styleId
                          << " overrideStyle=" << cell.m_overrideStyleType
                          << " autoFit=" << cell.m_autoFit
                          << " rotation=" << cell.m_rotation
                          << " dimensions=" << cell.m_width << 'x'
                          << cell.m_height
                          << " geometry=" << cell.m_geometryFlags << '/'
                          << cell.m_geometryHandle << '/'
                          << cell.m_geometryRecordFlags
                          << " contentSize=" << cell.m_contentWidth << 'x'
                          << cell.m_contentHeight
                          << " content=" << cell.m_contents.size();
                if (cell.m_contents.size() == 1u) {
                    const DRW_CadValue& value =
                        cell.m_contents.front().m_value;
                    std::cout << " text='" << cell.m_contents.front().m_text
                              << "' valueType=" << value.m_value.type()
                              << " dataType=" << value.m_dataType
                              << " dataSize=" << value.m_dataSize
                              << " formatFlags=" << value.m_formatFlags
                              << " unit=" << value.m_unitType
                              << " valueText='" << value.m_valueString
                              << "' format='" << value.m_formatString
                              << "' raw=" << value.m_rawData.size();
                }
                std::cout << '\n';
            }
        }
        for (const DRW_DwgSubrecordRange& range :
             table.m_content.m_subrecordRanges) {
            std::cout << "  range=" << range.m_name
                      << " start=" << range.m_startBit
                      << " bits=" << range.m_bitSize
                      << " version=" << range.m_version
                      << " count=" << range.m_count
                      << " rawHandleCode="
                      << static_cast<unsigned>(range.m_rawHandleCode)
                      << " complete=" << range.m_parseComplete << '\n';
        }
        diagnosedOneTable = diagnosedOneTable || directExtensionGate;
    }
    return data.sourceVersion == DRW::AC1018 && data.tables.size() == 1u
        && diagnosedOneTable;
}

} // namespace

#include "../dwg_ellipse_wcs_test.h"

namespace {

#ifdef LIBDXFRW_TABLE_FACADE_ALLOC_SWEEP
void tableFacadeAllocationBegin(int stage);
void tableFacadeAllocationEnd();
#endif

class TableStyleNodWholeFileAdapter final : public dx_iface {
public:
    class RejectedPoint final : public DRW_Point {
    public:
        bool encodeDwg(DRW::Version, dwgBufferW*, std::uint32_t,
                       dwgBufferW*, dwgBufferW*) override { return false; }
    };
    class ThrowingPoint final : public DRW_Point {
    public:
        bool encodeDwg(DRW::Version, dwgBufferW*, std::uint32_t,
                       dwgBufferW*, dwgBufferW*) override {
            throw std::bad_alloc();
        }
    };
    class DerivedTable final : public DRW_Table {
    public:
        DerivedTable(const DRW_Table& source, bool& called)
            : DRW_Table(source), m_called(called) {}
        bool encodeDwg(DRW::Version, dwgBufferW*, std::uint32_t,
                       dwgBufferW*, dwgBufferW*) override {
            m_called = true;
            return false;
        }
    private:
        bool& m_called;
    };
    explicit TableStyleNodWholeFileAdapter(dwgRW* writer, dx_data* data,
                                           bool emitTable = false,
                                           bool omitTableStyleRoot = false,
                                           bool emitDbColor = false)
        : m_writer(writer), m_data(data), m_emitTable(emitTable),
          m_omitTableStyleRoot(omitTableStyleRoot),
          m_emitDbColor(emitDbColor) {
        cData = data;
        dictionary.handle = kDictionaryHandle;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.cloning = 1;
        dictionary.hardOwner = 1;
        dictionary.m_entries.push_back({"Standard", kStyleHandle});
        style.handle = kStyleHandle;
        style.parentHandle = kDictionaryHandle;
        style.m_name = "Standard";
        for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
            DRW_TableStyleRowStyle row;
            row.m_textHeight = 1.0 + rowIndex;
            row.m_textAlignment = 5;
            row.m_textStyleHandle = DRW::DwgStandardTextStyleHandle;
            if (rowIndex == 2) {
                // The ODA-converted physical AC1018 TABLESTYLE uses CMC
                // method 0xC8 for its fill color. The byte is retained as an
                // opaque packed value; this control does not assign meaning.
                row.m_fillColor = 256;
                row.m_fillColorCmc.m_method = dwgColor::NONE;
                row.m_fillColorCmc.setRawDwgPackedValue(0xC8000000u);
            }
            for (int edgeIndex = 0; edgeIndex < 6; ++edgeIndex) {
                DRW_TableStyleBorder border;
                border.m_edgeFlags = 1 << edgeIndex;
                row.m_borders.push_back(border);
            }
            style.m_rowStyles.push_back(row);
        }
        dbColor.handle = kDbColorHandle;
        dbColor.rgb = 0x123456;
        dbColor.colorMethod = dwgColor::RGB;
        dbColor.name = "LOCAL_TABLE_COLOR";
        initializeTable();
    }

    void writeDwgClasses() override {
        ready = m_writer != nullptr && m_data != nullptr
            && m_writer->registerDwgNamedObjectDictionaryEntry(
                m_omitTableStyleRoot ? "ACAD_TABLESTYLE_WRONG"
                                     : "ACAD_TABLESTYLE",
                kDictionaryHandle);
        if (ready && m_emitTable)
            ready = m_writer->registerTableEntityClass(&table);
        if (ready)
            ready = m_writer->registerTableStyleObjectClass(&style);
        if (ready && m_emitDbColor)
            ready = m_writer->registerDbColorObjectClass(&dbColor);
    }
    void writeBlocks() override {
        if (!m_emitTable)
            return;
        if (m_extensionMode == 10 || m_extensionMode == 12
            || m_extensionMode == 15 || m_extensionMode == 19) {
            DRW_Dictionary early;
            early.handle = kExtensionHandle;
            early.parentHandle = table.handle;
            if (!m_writer->writeDictionary(&early)) {
                ready = false;
                return;
            }
            if (m_extensionMode == 10) {
                (void)m_writer->writeDictionary(&early);
            } else if (m_extensionMode == 12) {
                RejectedPoint collision;
                collision.handle = kExtensionHandle;
                (void)m_writer->writePoint(&collision);
            } else if (m_extensionMode == 15) {
                (void)m_writer->beginBlockContent(0xA741u);
            } else {
                ThrowingPoint collision;
                collision.handle = kExtensionHandle;
                try { (void)m_writer->writePoint(&collision); }
                catch (const std::bad_alloc&) { m_caughtException = true; }
            }
        }
        const std::uint32_t blockRecord = m_writer->defineBlock(
            "*T1", DRW_Coord(0.0, 0.0, 0.0));
        if (blockRecord == 0u || !m_writer->beginBlockContent(blockRecord)) {
            ready = false;
            return;
        }
        table.blockRecH.ref = blockRecord;
        if (m_useParsedBlockRecordMetadata) {
            table.blockRecH.code = DRW::DwgHardPointer;
            table.blockRecH.rawCode = DRW::DwgHardPointer;
            table.blockRecH.ref64 = blockRecord;
            std::uint32_t remaining = blockRecord;
            table.blockRecH.size = 0u;
            while (remaining != 0u) {
                remaining >>= 8u;
                ++table.blockRecH.size;
            }
        }
        if (m_useParsedProxyCache) {
            table.proxyGraphics = m_hasParsedProxyCacheOverride
                ? m_parsedProxyCacheOverride : generatedTableProxyCache();
            table.numProxyGraph = static_cast<int>(table.proxyGraphics.size());
            DrwEntityEncodeTestAccess::markParsedProxyGraphics(
                table, DRW::AC1018);
            ready = table.authorizeParsedDwgProxyGraphicsReplay();
            if (!ready)
                return;
        }
        const std::array<std::array<DRW_Coord, 2>, 8> lines {{
            {{{0, 0, 0}, {456, 0, 0}}},
            {{{0, -11, 0}, {456, -11, 0}}},
            {{{0, -20, 0}, {456, -20, 0}}},
            {{{0, -29, 0}, {456, -29, 0}}},
            {{{0, 0, 0}, {0, -29, 0}}},
            {{{456, 0, 0}, {456, -29, 0}}},
            {{{152, -11, 0}, {152, -29, 0}}},
            {{{304, -11, 0}, {304, -29, 0}}}
        }};
        for (const auto& points : lines) {
            DRW_Line line;
            line.basePoint = points[0];
            line.secPoint = points[1];
            line.lineType = "ByBlock";
            line.color = 0;
            if (!m_writer->writeLine(&line)) {
                ready = false;
                break;
            }
        }
        struct CachedText {
            DRW_Coord insert;
            double width;
            double height;
            int attachment;
            const char* text;
        };
        const std::array<CachedText, 7> texts {{
            {DRW_Coord(228, -5.5, 0), 453, 6, 5, "Title"},
            {DRW_Coord(76, -15.5, 0), 149, 4.5, 5, "1"},
            {DRW_Coord(228, -15.5, 0), 149, 4.5, 5, "2"},
            {DRW_Coord(380, -15.5, 0), 149, 4.5, 5, "3"},
            {DRW_Coord(76, -21.5, 0), 149, 4.5, 2, "4"},
            {DRW_Coord(228, -21.5, 0), 149, 4.5, 2, "5"},
            {DRW_Coord(380, -21.5, 0), 149, 4.5, 2, "6"}
        }};
        for (const CachedText& cached : texts) {
            DRW_MText text;
            text.basePoint = cached.insert;
            text.widthscale = cached.width;
            text.height = cached.height;
            text.textgen = cached.attachment;
            text.alignH = DRW_Text::HFit;
            text.text = cached.text;
            text.style = "STANDARD";
            if (!m_writer->writeMText(&text)) {
                ready = false;
                break;
            }
        }
        if (!m_writer->endBlockContent())
            ready = false;
    }
    void writeBlockRecords() override {}
    void writeEntities() override {
        if (m_extensionMode == 14) {
            DerivedTable derived(table, m_derivedCodecCalled);
            (void)m_writer->writeTable(&derived);
            return;
        }
        if (m_testExtensionRollback && m_emitTable && ready) {
            const std::uint32_t savedExtension = table.xDictHandle;
            const auto token = m_writer->beginDwgWriteTransaction(false, true, false);
            table.xDictHandle = 0xA741u;
            const bool staged = token != 0u && m_writer->writeTable(&table);
            const bool rolledBack = token != 0u
                && m_writer->rollbackDwgWriteTransaction(token);
            table.xDictHandle = savedExtension;
            if (!staged || !rolledBack) {
                ready = false;
                return;
            }
        }
        #ifdef LIBDXFRW_TABLE_FACADE_ALLOC_SWEEP
        struct AllocationScope {
            AllocationScope() { tableFacadeAllocationBegin(0); }
            ~AllocationScope() { tableFacadeAllocationEnd(); }
        } allocationScope;
        #endif
        if (m_emitTable && (!ready || !m_writer->writeTable(&table)))
            ready = false;
    }
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {
        if (rowStyleKindMode == 0)
            return;
        DRW_Textstyle shape;
        shape.name = "TABLE_ROW_SHAPE"; shape.font = "shape.shx"; shape.flags = 1;
        DRW_Textstyle text;
        text.name = "TABLE_ROW_TEXT"; text.font = "text.ttf";
        if (!m_writer->addTextstyle(&shape) || !m_writer->addTextstyle(&text)) {
            ready = false;
            return;
        }
        table.m_tableOverrideFlags |= 0x00020000u;
        table.m_tableRowTextStyleHandles[0] =
            rowStyleKindMode == 1 ? shape.handle : text.handle;
        // The current AC1018 TABLE encoder permits retained handles only.
        table.m_tableRowTextStyleNames[0].clear();
        if (cellStyleKindMode != 0) {
            DRW_TableCell& cell = table.m_content.m_rows[1].m_cells[1];
            cell.m_overrideFlags |= 0x10u;
            cell.m_textStyleOverrideHandle =
                cellStyleKindMode == 1 ? shape.handle : text.handle;
        }
    }
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeObjects() override {
        if (!ready || !m_writer->writeDictionary(&dictionary)
            || !m_writer->writeTableStyle(&style)) {
            ready = false;
        }
        if (ready && m_emitDbColor && !m_writer->writeDbColor(&dbColor))
            ready = false;
        if (!ready || m_extensionMode == 0 || m_extensionMode == 1
            || m_extensionMode == 10 || m_extensionMode == 12
            || m_extensionMode == 15 || m_extensionMode == 19)
            return;
        if (m_extensionMode == 4) {
            DRW_XRecord wrongType;
            wrongType.handle = kExtensionHandle;
            wrongType.parentHandle = table.handle;
            ready = m_writer->writeXRecord(&wrongType);
            return;
        }
        DRW_Dictionary extension;
        extension.handle = kExtensionHandle;
        extension.parentHandle = m_extensionMode == 2 ? 0xA721u : table.handle;
        if (m_extensionMode == 3)
            extension.m_entries.push_back({"UNSUPPORTED", 0xA722u});
        if (m_extensionMode == 17 || m_extensionMode == 18) {
            const auto token = m_extensionMode == 18
                ? m_writer->beginDwgWriteTransaction(true, false, false) : 0u;
            drwThrowNextFixedObjectAfterFrameForTest();
            try { (void)m_writer->writeDictionary(&extension); }
            catch (const std::bad_alloc&) { m_caughtException = true; }
            DRW::DwgObjectFrameReceipt observed;
            m_exceptionFrameObserved = m_writer->getLastDwgObjectFrame(observed)
                && observed.valid && observed.objectHandle == kExtensionHandle;
            if (m_extensionMode == 18) {
                ready = token != 0u && m_caughtException && m_exceptionFrameObserved
                    && m_writer->rollbackDwgWriteTransaction(token)
                    && m_writer->writeDictionary(&extension);
            }
            return;
        }
        ready = m_writer->writeDictionary(&extension);
        #ifdef LIBDXFRW_TABLE_FACADE_ALLOC_SWEEP
        if (ready && (m_extensionMode >= 20 && m_extensionMode <= 23)) {
            DRW_Dictionary duplicate = extension;
            duplicate.m_entries.push_back({std::string(128u, 'x'), 0xA742u});
            DRW_TableStyle genericCollision = style;
            genericCollision.handle = kExtensionHandle;
            const bool explicitRollback = m_extensionMode == 21
                || m_extensionMode == 23;
            const auto token = explicitRollback
                ? m_writer->beginDwgWriteTransaction(true, false, false) : 0u;
            tableFacadeAllocationBegin(1);
            try {
                if (m_extensionMode <= 21)
                    (void)m_writer->writeDictionary(&duplicate);
                else
                    (void)m_writer->writeTableStyle(&genericCollision);
            }
            catch (const std::bad_alloc&) { m_caughtException = true; }
            tableFacadeAllocationEnd();
            if (explicitRollback)
                ready = token != 0u && m_caughtException
                    && m_writer->rollbackDwgWriteTransaction(token);
            return;
        }
        #endif
        if (ready && m_extensionMode == 5)
            ready = m_writer->writeDictionary(&extension);
        if (ready && m_extensionMode == 7)
            (void)m_writer->writeDictionary(&dictionary); // unrelated soft failure
        if (ready && m_extensionMode == 9) {
            DRW_XRecord collision;
            collision.handle = kExtensionHandle;
            collision.parentHandle = table.handle;
            (void)m_writer->writeXRecord(&collision);
        }
        if (ready && m_extensionMode == 11) {
            const auto token = m_writer->beginDwgWriteTransaction(true, false, false);
            const bool rejected = token != 0u && !m_writer->writeDictionary(&extension);
            const bool rolledBack = token != 0u
                && m_writer->rollbackDwgWriteTransaction(token);
            ready = rejected && rolledBack;
        }
        if (ready && m_extensionMode == 13) {
            RejectedPoint collision;
            collision.handle = kExtensionHandle;
            (void)m_writer->writePoint(&collision);
        }
        if (ready && m_extensionMode == 16)
            (void)m_writer->beginBlockContent(0xA741u);
    }

    static constexpr std::uint32_t kDictionaryHandle = 0xA6FFu;
    static constexpr std::uint32_t kStyleHandle = 0xA700u;
    static constexpr std::uint32_t kDbColorHandle = 0xA730u;
    static constexpr std::uint32_t kExtensionHandle = 0xA740u;
    dwgRW* m_writer {nullptr};
    dx_data* m_data {nullptr};
    DRW_Dictionary dictionary;
    DRW_TableStyle style;
    DRW_DbColor dbColor;
    DRW_Table table;
    bool ready {false};
    int rowStyleKindMode {0}; // 0: existing profile; 1: shape; 2: text
    int cellStyleKindMode {0}; // 0: absent; 1: shape; 2: text

    void setOmitTableStyleRoot(bool omit) noexcept {
        m_omitTableStyleRoot = omit;
    }
    void useParsedBlockRecordMetadata(bool use) noexcept {
        m_useParsedBlockRecordMetadata = use;
    }
    void useParsedProxyCache(bool use) noexcept {
        m_useParsedProxyCache = use;
    }
    void useParsedProxyCache(const std::string& cache) {
        m_parsedProxyCacheOverride = cache;
        m_hasParsedProxyCacheOverride = true;
        m_useParsedProxyCache = true;
    }
    void setExtensionMode(int mode) noexcept {
        m_extensionMode = mode;
        m_derivedCodecCalled = false;
        m_caughtException = false;
        m_exceptionFrameObserved = false;
        table.xDictHandle = mode == 0 ? 0u : kExtensionHandle;
    }
    bool derivedCodecCalled() const noexcept { return m_derivedCodecCalled; }
    bool caughtException() const noexcept { return m_caughtException; }
    bool exceptionFrameObserved() const noexcept { return m_exceptionFrameObserved; }
    void testExtensionRollback(bool test) noexcept {
        m_testExtensionRollback = test;
    }
    void setRetainedZeroMaskRanges() {
        table.m_content.m_subrecordRanges.clear();
        std::uint64_t startBit = 0u;
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                if (cell.m_contents.size() != 1u
                    || cell.m_contents.front().m_text.empty())
                    continue;
                DRW_DwgSubrecordRange range;
                range.m_name = "r2007-table-cell-overrides";
                range.m_startBit = startBit;
                range.m_bitSize = 10u;
                range.m_version = DRW::AC1018;
                range.m_count = 0u;
                range.m_rawHandleCode = 0u;
                range.m_parseComplete = true;
                table.m_content.m_subrecordRanges.push_back(range);
                startBit += range.m_bitSize;
            }
        }
        DRW_DwgSubrecordRange tableRange;
        tableRange.m_name = "r2007-table-overrides";
        tableRange.m_startBit = startBit;
        if (table.m_tableOverrideFlags == 0u) {
            tableRange.m_bitSize = 4u;
        } else {
            dwgBufferW expected;
            expected.putBit(true);
            expected.putBitLong(static_cast<std::int32_t>(
                table.m_tableOverrideFlags));
            for (std::size_t i = 0u; i < 3u; ++i) {
                if ((table.m_tableOverrideFlags
                     & (0x00004000u << i)) != 0u)
                    expected.putBitShort(static_cast<std::uint16_t>(
                        table.m_tableRowAlignmentOverrides[i]));
            }
            for (std::size_t i = 0u; i < 3u; ++i) {
                if ((table.m_tableOverrideFlags
                     & (0x00100000u << i)) != 0u)
                    expected.putBitDouble(
                        table.m_tableRowHeightOverrides[i]);
            }
            expected.putBit(false);
            expected.putBit(false);
            expected.putBit(false);
            tableRange.m_bitSize = expected.bitCount();
        }
        tableRange.m_version = DRW::AC1018;
        tableRange.m_count = table.m_tableOverrideFlags == 0u ? 0u : 1u;
        tableRange.m_rawHandleCode = 0u;
        tableRange.m_parseComplete = true;
        table.m_content.m_subrecordRanges.push_back(tableRange);
    }

private:
    void initializeTable() {
        if (!m_emitTable)
            return;
        table.handle = 0xA720u;
        table.parentHandle = DRW::NoHandle;
        table.name = "*T1";
        table.basePoint = DRW_Coord(105.0, 145.0, 0.0);
        table.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        table.m_horizontalDirection = DRW_Coord(0.0, 1.0, 0.0);
        table.colcount = 3;
        table.rowcount = 3;
        table.m_hasSemanticContent = true;
        table.m_semanticContentComplete = true;
        table.m_tableStyleHandle = kStyleHandle;
        table.m_content.m_tableStyleHandle = kStyleHandle;
        if (m_emitDbColor)
            table.setDwgAcDbColorHandle(true, kDbColorHandle);
        for (int column = 0; column < 3; ++column) {
            DRW_TableColumn item;
            item.m_width = 152.0;
            table.m_content.m_columns.push_back(item);
        }
        const std::array<double, 3> heights {{11.0, 9.0, 9.0}};
        const std::array<std::array<const char*, 3>, 3> values {{
            {{"Title", "", ""}}, {{"1", "2", "3"}},
            {{"4", "5", "6"}}
        }};
        for (std::size_t rowIndex = 0; rowIndex < 3u; ++rowIndex) {
            DRW_TableRow row;
            row.m_height = heights[rowIndex];
            for (std::size_t column = 0; column < 3u; ++column) {
                DRW_TableCell cell;
                cell.m_type = 1;
                cell.m_mergedWidth = 1;
                cell.m_mergedHeight = 1;
                if (rowIndex == 0u && column == 0u)
                    cell.m_mergedWidth = 3;
                else if (rowIndex == 0u && column != 0u)
                    cell.m_isMerged = true;
                DRW_TableCellContent content;
                content.m_type = 1;
                content.m_text = values[rowIndex][column];
                cell.m_contents.push_back(content);
                row.m_cells.push_back(cell);
            }
            table.m_content.m_rows.push_back(row);
        }
    }

    bool m_emitTable {false};
    bool m_omitTableStyleRoot {false};
    bool m_emitDbColor {false};
    bool m_useParsedBlockRecordMetadata {false};
    bool m_useParsedProxyCache {false};
    bool m_hasParsedProxyCacheOverride {false};
    std::string m_parsedProxyCacheOverride;
    int m_extensionMode {0};
    bool m_testExtensionRollback {false};
    bool m_derivedCodecCalled {false};
    bool m_caughtException {false};
    bool m_exceptionFrameObserved {false};
};

class TableDbColorWholeFileReadback final : public dx_iface {
public:
    void addDbColor(const DRW_DbColor& data) override {
        dbColors.push_back(data);
        dx_iface::addDbColor(data);
    }

    std::vector<DRW_DbColor> dbColors;
};

bool verifyTableStyleNodGraphRefusals(
    const std::filesystem::path& path, dwgRW& output,
    TableStyleNodWholeFileAdapter& producer, bool emitTable,
    bool emitDbColor, bool emitExtension, bool emitZeroMaskRanges) {
    if (emitTable) {
        const std::string sentinel =
            "preserve destination when TABLE graph is incomplete\n";
        {
            std::ofstream previous(path, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }
        const bool rejected = !output.write(&producer, DRW::AC1018, true)
            && producer.ready;
        std::ifstream previous(path, std::ios::binary);
        const std::string after((std::istreambuf_iterator<char>(previous)),
                                std::istreambuf_iterator<char>());
        if (!rejected || after != sentinel
            || producer.table.getDwgClassNum() != 0u
            || producer.table.blockRecH.ref != 0u
            || producer.table.handle != 0xA720u
            || producer.table.parentHandle != DRW::NoHandle) {
            std::cerr << "TABLE+DBCOLOR rejection/rollback mismatch rejected="
                      << rejected << " destination=" << (after == sentinel)
                      << " class=" << producer.table.getDwgClassNum()
                      << " block=" << producer.table.blockRecH.ref
                      << " handle=" << producer.table.handle << '\n';
            return false;
        }

        producer.setOmitTableStyleRoot(false);
        producer.useParsedBlockRecordMetadata(true);
        producer.useParsedProxyCache(true);
        if (!emitDbColor && !emitExtension && !emitZeroMaskRanges) {
            producer.rowStyleKindMode = 1;
            const bool wrongKindRefused =
                !output.write(&producer, DRW::AC1018, true)
                && output.getLastDiagnostic().code == "dwg-table-graph-closure";
            std::ifstream stream(path, std::ios::binary);
            const std::string preserved((std::istreambuf_iterator<char>(stream)),
                                        std::istreambuf_iterator<char>());
            if (!wrongKindRefused || preserved != sentinel
                || producer.table.blockRecH.ref != 0u
                || producer.table.handle != 0xA720u) {
                std::cerr << "TABLE row shape STYLE refusal was not atomic: refused="
                          << wrongKindRefused << " diagnostic="
                          << output.getLastDiagnostic().code << " preserved="
                          << (preserved == sentinel) << " block="
                          << producer.table.blockRecH.ref << " handle="
                          << producer.table.handle << '\n';
                return false;
            }
            producer.rowStyleKindMode = 2;
            producer.cellStyleKindMode = 1;
            const bool cellRefused =
                !output.write(&producer, DRW::AC1018, true)
                && output.getLastDiagnostic().code == "dwg-table-graph-closure";
            std::ifstream cellStream(path, std::ios::binary);
            const std::string cellPreserved((std::istreambuf_iterator<char>(cellStream)),
                                            std::istreambuf_iterator<char>());
            if (!cellRefused || cellPreserved != sentinel
                || producer.table.blockRecH.ref != 0u
                || producer.table.handle != 0xA720u) {
                std::cerr << "TABLE cell shape STYLE refusal was not atomic\n";
                return false;
            }
            // The ordinary successful write below retries this same facade.
            producer.cellStyleKindMode = 2;
        }
    }
    return true;
}

bool verifyTableStyleNodExtensionRefusals(
    const std::filesystem::path& path, dwgRW& output,
    TableStyleNodWholeFileAdapter& producer, bool emitExtension,
    bool emitZeroMaskRanges, bool emitZeroMaskScalarOverrides) {
    if (emitExtension) {
        const std::string sentinel = "preserve destination during extension refusal\n";
        {
            std::ofstream previous(path, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            previous.close();
            producer.setExtensionMode(6);
            producer.table.m_content.m_subrecordRanges.push_back(
                DRW_DwgSubrecordRange{});
            const bool rejected = !output.write(&producer, DRW::AC1018, true);
            producer.table.m_content.m_subrecordRanges.clear();
            std::ifstream afterStream(path, std::ios::binary);
            const std::string after((std::istreambuf_iterator<char>(afterStream)),
                                    std::istreambuf_iterator<char>());
            if (!rejected || after != sentinel || producer.table.blockRecH.ref != 0u) {
                std::cerr << "TABLE parsed-range extension refusal failed\n";
                return false;
            }
        }
        if (emitZeroMaskScalarOverrides) {
            producer.setRetainedZeroMaskRanges();
            auto& ranges = producer.table.m_content.m_subrecordRanges;
            if (ranges.empty() || ranges.back().m_bitSize <= 4u)
                return false;
            DRW_DwgSubrecordRange& tableRange = ranges.back();
            const std::size_t correctBitSize = tableRange.m_bitSize;
            tableRange.m_bitSize = correctBitSize - 1u;
            {
                std::ofstream previous(path, std::ios::binary | std::ios::trunc);
                previous << sentinel;
                previous.close();
                producer.setExtensionMode(6);
                const bool rejected = !output.write(&producer, DRW::AC1018, true);
                std::ifstream afterStream(path, std::ios::binary);
                const std::string after(
                    (std::istreambuf_iterator<char>(afterStream)),
                    std::istreambuf_iterator<char>());
                if (!rejected || after != sentinel
                    || producer.table.blockRecH.ref != 0u
                    || producer.table.handle != 0xA720u) {
                    std::cerr << "TABLE scalar range span mismatch was not atomic\n";
                    return false;
                }
            }
            tableRange.m_bitSize = correctBitSize;
        }
        for (int mode : {1, 2, 3, 4, 5, 9, 10, 12, 13, 14, 15, 16, 17, 19}) {
            std::ofstream previous(path, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            previous.close();
            producer.setExtensionMode(mode);
            const bool rejected = !output.write(&producer, DRW::AC1018, true);
            std::ifstream afterStream(path, std::ios::binary);
            const std::string after((std::istreambuf_iterator<char>(afterStream)),
                                    std::istreambuf_iterator<char>());
            if (!rejected || after != sentinel || producer.derivedCodecCalled()
                || ((mode == 17 || mode == 19) && !producer.caughtException())
                || (mode == 17 && !producer.exceptionFrameObserved())
                || producer.table.handle != 0xA720u
                || producer.table.blockRecH.ref != 0u) {
                std::cerr << "TABLE extension refusal/rollback failed mode="
                          << mode << " rejected=" << rejected
                          << " destination=" << (after == sentinel)
                          << " handle=" << producer.table.handle
                          << " block=" << producer.table.blockRecH.ref << '\n';
                return false;
            }
        }
        producer.setExtensionMode(7);
        if (!output.write(&producer, DRW::AC1018, true) || !producer.ready) {
            std::cerr << "unrelated dictionary failure changed TABLE latch behavior\n";
            return false;
        }
        producer.setExtensionMode(11);
        if (!output.write(&producer, DRW::AC1018, true) || !producer.ready) {
            std::cerr << "rolled-back duplicate poisoned TABLE extension graph\n";
            return false;
        }
        producer.setExtensionMode(18);
        if (!output.write(&producer, DRW::AC1018, true) || !producer.ready
            || !producer.caughtException() || !producer.exceptionFrameObserved()) {
            std::cerr << "caught post-frame exception did not rollback and retry\n";
            return false;
        }
        producer.setExtensionMode(6);
        producer.testExtensionRollback(true);
        if (emitZeroMaskRanges)
            producer.setRetainedZeroMaskRanges();
    }
    return true;
}

bool testTableStyleNodWholeFileRoundTrip(const char* retainedOutput = nullptr,
                                         bool emitTable = false,
                                         bool emitDbColor = false,
                                         bool emitExtension = false,
                                         bool emitZeroMaskRanges = false,
                                         bool emitZeroMaskScalarOverrides = false) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const auto path = retainedOutput != nullptr
        ? std::filesystem::path(retainedOutput)
        : std::filesystem::temp_directory_path()
            / ("libdxfrw-ac1018-tablestyle-nod-"
               + std::to_string(nonce) + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        bool removeOutput;
        ~Cleanup() {
            if (removeOutput) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{path, retainedOutput == nullptr};

    dx_data writerData;
    dwgRW output(path.string().c_str());
    TableStyleNodWholeFileAdapter producer(
        &output, &writerData, emitTable, emitTable, emitDbColor);
    if (emitExtension && !output.reserveHandle(producer.kExtensionHandle))
        return false;
    if (emitTable) {
        if (emitZeroMaskScalarOverrides) {
            producer.table.m_tableOverrideFlags = 0x0071C000u;
            producer.table.m_tableRowAlignmentOverrides = {{1, 5, 9}};
            producer.table.m_tableRowHeightOverrides = {{0.0, 2.5, 4.75}};
        }
        if (emitZeroMaskRanges) {
            // Exercise the known retained zero-mask spans with the extension
            // dictionary route. The codec reconstructs their exact bit widths
            // from the typed empty-mask profile.
            producer.setRetainedZeroMaskRanges();
        } else {
            // The selected zero is an explicit title text-height override,
            // not an absent override. These are row styles, not physical
            // row heights.
            producer.table.m_tableOverrideFlags = 0x0071C000u;
            producer.table.m_tableRowAlignmentOverrides = {{1, 5, 9}};
            producer.table.m_tableRowHeightOverrides = {{0.0, 2.5, 4.75}};
        }
    }
    DRW_TableStyle missingOpaqueColor = producer.style;
    missingOpaqueColor.m_rowStyles[0].m_textColorCmc.m_method =
        dwgColor::NONE;
    DRW_TableStyle mismatchedOpaqueColor = producer.style;
    mismatchedOpaqueColor.m_rowStyles[2].m_fillColorCmc
        .setRawDwgPackedValue(0xC7000000u);
    DRW_TableStyle crossVersionOpaqueColor = producer.style;
    if (!producer.style.validateDwgPayload(DRW::AC1018)
        || missingOpaqueColor.validateDwgPayload(DRW::AC1018)
        || mismatchedOpaqueColor.validateDwgPayload(DRW::AC1018)
        || crossVersionOpaqueColor.validateDwgPayload(DRW::AC1015))
        return false;
    if (!verifyTableStyleNodGraphRefusals(
            path, output, producer, emitTable, emitDbColor, emitExtension,
            emitZeroMaskRanges))
        return false;
    if (!verifyTableStyleNodExtensionRefusals(
            path, output, producer, emitExtension, emitZeroMaskRanges,
            emitZeroMaskScalarOverrides))
        return false;
    if (!output.write(&producer, DRW::AC1018, true) || !producer.ready) {
        const DRW_OperationDiagnostic diagnostic = output.getLastDiagnostic();
        std::cerr << "TABLE+DBCOLOR write failed code="
                  << diagnostic.code << '\n';
        return false;
    }

    dx_data readData;
    TableDbColorWholeFileReadback freshReader;
    freshReader.cData = &readData;
    dwgRW input(path.string().c_str());
    if (!input.read(&freshReader, false)
        || !readData.hasNamedObjectDictionary) {
        std::cerr << "TABLE readback failed diagnostic="
                  << input.getLastDiagnostic().code << '\n';
        return false;
    }

    const auto sameAsciiSymbol = [](const std::string& lhs,
                                    const std::string& rhs) {
        return lhs.size() == rhs.size()
            && std::equal(lhs.begin(), lhs.end(), rhs.begin(),
                [](unsigned char a, unsigned char b) {
                    const auto fold = [](unsigned char value) {
                        return value >= 'a' && value <= 'z'
                            ? static_cast<unsigned char>(value - 'a' + 'A')
                            : value;
                    };
                    return fold(a) == fold(b);
                });
    };
    const DRW_Dictionary* styleDictionary = nullptr;
    std::size_t rootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         readData.namedObjectDictionary.m_entries) {
        if (!sameAsciiSymbol(entry.m_name, "ACAD_TABLESTYLE"))
            continue;
        ++rootMatches;
        for (const DRW_Dictionary& dictionary : readData.dictionaries) {
            if (dictionary.handle != entry.m_handle)
                continue;
            if (styleDictionary != nullptr)
                return false;
            styleDictionary = &dictionary;
        }
    }
    if (rootMatches != 1u || styleDictionary == nullptr
        || styleDictionary->parentHandle
            != readData.namedObjectDictionary.handle
        || styleDictionary->hardOwner != 1
        || styleDictionary->m_entries.size() != 1u
        || styleDictionary->m_entries.front().m_name != "Standard")
        return false;
    const std::uint32_t emittedStyleHandle =
        styleDictionary->m_entries.front().m_handle;
    std::size_t styleMatches = 0u;
    for (const DRW_TableStyle& style : readData.tableStyles) {
        if (style.handle != emittedStyleHandle)
            continue;
        ++styleMatches;
        if (style.parentHandle != styleDictionary->handle
            || style.m_name != "Standard" || style.m_rowStyles.size() != 3u
            || style.m_rowStyles[0].m_textHeight != 1.0
            || style.m_rowStyles[1].m_textHeight != 2.0
            || style.m_rowStyles[2].m_textHeight != 3.0
            || style.m_rowStyles[2].m_fillColor != 256
            || style.m_rowStyles[2].m_fillColorCmc.m_method != dwgColor::NONE
            || !style.m_rowStyles[2].m_fillColorCmc.hasRawDwgPackedValue()
            || style.m_rowStyles[2].m_fillColorCmc.rawDwgPackedValue()
                != 0xC8000000u)
            return false;
    }
    if (styleMatches != 1u
        || emittedStyleHandle != TableStyleNodWholeFileAdapter::kStyleHandle) {
        std::cerr << "TABLE style readback mismatch matches=" << styleMatches
                  << " handle=" << emittedStyleHandle << '\n';
        return false;
    }
    if (!emitTable)
        return true;

    const DRW_Table* table = nullptr;
    for (const DRW_Table& candidate : readData.tables) {
        if (table != nullptr)
            return false;
        table = &candidate;
    }
    if (table == nullptr || table->handle != 0xA720u
        || table->name != "*T1"
        || table->blockRecH.code != DRW::DwgHardPointer
        || table->blockRecH.rawCode != DRW::DwgHardPointer
        || table->blockRecH.ref64 != table->blockRecH.ref
        || table->blockRecH.size == 0u
        || table->proxyGraphics != generatedTableProxyCache()
        || table->numProxyGraph
            != static_cast<int>(generatedTableProxyCache().size())
        || table->m_tableStyleHandle != emittedStyleHandle
        || !table->m_semanticContentComplete
        || table->m_tableOverrideFlags
            != (emitZeroMaskRanges && !emitZeroMaskScalarOverrides
                    ? 0u : (0x0071C000u
                        | (producer.rowStyleKindMode == 2 ? 0x00020000u : 0u)))
        || table->m_tableRowAlignmentOverrides
            != (emitZeroMaskRanges && !emitZeroMaskScalarOverrides
                    ? std::array<int, 3>{{0, 0, 0}}
                    : std::array<int, 3>{{1, 5, 9}})
        || table->m_tableRowHeightOverrides
            != (emitZeroMaskRanges && !emitZeroMaskScalarOverrides
                    ? std::array<double, 3>{{0.0, 0.0, 0.0}}
                    : std::array<double, 3>{{0.0, 2.5, 4.75}})
        || table->m_content.m_rows.size() != 3u
        || table->m_content.m_columns.size() != 3u
        || table->m_content.m_rows[0].m_cells.size() != 3u
        || table->m_content.m_rows[0].m_cells[0].m_mergedWidth != 3
        || !table->m_content.m_rows[0].m_cells[1].m_isMerged
        || !table->m_content.m_rows[0].m_cells[2].m_isMerged) {
        return false;
    }
    if (producer.rowStyleKindMode == 2) {
        const auto matches = std::count_if(readData.textStyles.cbegin(),
            readData.textStyles.cend(), [&](const DRW_Textstyle& style) {
                return style.name == "TABLE_ROW_TEXT" && (style.flags & 1) == 0
                    && style.handle == table->m_tableRowTextStyleHandles[0];
            });
        if (matches != 1 || table->m_tableRowTextStyleHandles[0] == 0u)
            return false;
        if (producer.cellStyleKindMode == 2) {
            const auto& cell = table->m_content.m_rows[1].m_cells[1];
            if ((cell.m_overrideFlags & 0x10u) == 0u
                || cell.m_textStyleOverrideHandle != table->m_tableRowTextStyleHandles[0])
                return false;
        }
    }
    const std::array<double, 3> expectedTableColumnWidths {{
        152.0, 152.0, 152.0
    }};
    const std::array<double, 3> expectedTableRowHeights {{
        11.0, 9.0, 9.0
    }};
    const std::array<std::array<const char*, 3>, 3> expectedTableCellText {{
        {{"Title", "", ""}}, {{"1", "2", "3"}}, {{"4", "5", "6"}}
    }};
    for (std::size_t column = 0u; column < expectedTableColumnWidths.size();
         ++column) {
        if (table->m_content.m_columns[column].m_width
            != expectedTableColumnWidths[column]) {
            std::cerr << "TABLE typed column width mismatch column="
                      << column << '\n';
            return false;
        }
    }
    for (std::size_t rowIndex = 0u;
         rowIndex < expectedTableRowHeights.size(); ++rowIndex) {
        const DRW_TableRow& row = table->m_content.m_rows[rowIndex];
        if (row.m_height != expectedTableRowHeights[rowIndex]
            || row.m_cells.size() != expectedTableCellText[rowIndex].size()) {
            std::cerr << "TABLE typed row geometry mismatch row="
                      << rowIndex << '\n';
            return false;
        }
        for (std::size_t column = 0u;
             column < expectedTableCellText[rowIndex].size(); ++column) {
            const DRW_TableCell& cell = row.m_cells[column];
            const bool mergedAnchor = rowIndex == 0u && column == 0u;
            const bool mergedCovered = rowIndex == 0u && column != 0u;
            if (cell.m_type != 1 || cell.m_contents.size() != 1u
                || cell.m_contents.front().m_type != 1
                || cell.m_contents.front().m_text
                    != expectedTableCellText[rowIndex][column]
                || cell.m_isMerged != mergedCovered
                || cell.m_mergedWidth != (mergedAnchor ? 3 : 1)
                || cell.m_mergedHeight != 1) {
                std::cerr << "TABLE typed cell readback mismatch row="
                          << rowIndex << " column=" << column << '\n';
                return false;
            }
        }
    }
    if (emitZeroMaskRanges) {
        const auto& ranges = table->m_content.m_subrecordRanges;
        const std::size_t expectedCellRanges = 7u;
        if (ranges.size() != expectedCellRanges + 1u
            || !std::all_of(ranges.cbegin(), ranges.cend(),
                [emitZeroMaskScalarOverrides](
                    const DRW_DwgSubrecordRange& range) {
                    return range.m_version == DRW::AC1018
                        && (range.m_name == "r2007-table-overrides"
                            ? range.m_count
                                == (emitZeroMaskScalarOverrides ? 1u : 0u)
                            : range.m_count == 0u)
                        && range.m_rawHandleCode == 0u
                        && range.m_parseComplete;
                })
            || ranges.back().m_name != "r2007-table-overrides"
            || ranges.back().m_count
                != (emitZeroMaskScalarOverrides ? 1u : 0u)
            || (!emitZeroMaskScalarOverrides
                && ranges.back().m_bitSize != 4u)
            || (emitZeroMaskScalarOverrides
                && ranges.back().m_bitSize <= 4u)
            || !std::all_of(ranges.cbegin(), ranges.end() - 1,
                [](const DRW_DwgSubrecordRange& range) {
                    return range.m_name == "r2007-table-cell-overrides"
                        && range.m_bitSize == 10u;
                })) {
            std::cerr << "TABLE zero-mask range fresh readback mismatch\n";
            return false;
        }
    }
    if (emitExtension) {
        const auto matches = std::count_if(readData.dictionaries.cbegin(),
            readData.dictionaries.cend(), [&](const DRW_Dictionary& entry) {
                return entry.handle == producer.kExtensionHandle
                    && entry.parentHandle == table->handle
                    && entry.m_entries.empty();
            });
        if (table->xDictHandle != producer.kExtensionHandle || matches != 1) {
            std::cerr << "TABLE extension dictionary fresh readback mismatch\n";
            return false;
        }
    }
    if (emitDbColor) {
        if (!table->hasDwgAcDbColorHandle()
            || table->dwgAcDbColorHandle()
                != TableStyleNodWholeFileAdapter::kDbColorHandle
            || freshReader.dbColors.size() != 1u) {
            std::cerr << "TABLE+DBCOLOR link readback mismatch present="
                      << table->hasDwgAcDbColorHandle() << " ref="
                      << table->dwgAcDbColorHandle() << " callbacks="
                      << freshReader.dbColors.size() << '\n';
            return false;
        }
        const DRW_DbColor& retainedColor = freshReader.dbColors.front();
        if (retainedColor.handle
                != TableStyleNodWholeFileAdapter::kDbColorHandle
            || retainedColor.rgb != 0x123456
            || retainedColor.colorMethod != dwgColor::RGB
            || retainedColor.name != "LOCAL_TABLE_COLOR") {
            std::cerr << "TABLE+DBCOLOR payload readback mismatch handle="
                      << retainedColor.handle << " rgb="
                      << retainedColor.rgb << " method="
                      << static_cast<unsigned>(retainedColor.colorMethod)
                      << " name=" << retainedColor.name << '\n';
            return false;
        }
    }
    const dx_ifaceBlock* tableBlock = nullptr;
    for (const dx_ifaceBlock* block : readData.blocks) {
        if (block == nullptr || block->name != "*T1")
            continue;
        if (tableBlock != nullptr)
            return false;
        tableBlock = block;
    }
    if (tableBlock == nullptr || tableBlock->ent.size() != 15u) {
        std::cerr << "TABLE geometry block mismatch found=" << (tableBlock != nullptr)
                  << " entities=" << (tableBlock == nullptr ? 0u : tableBlock->ent.size())
                  << '\n';
        return false;
    }

    std::vector<std::array<double, 6>> observedLines;
    std::vector<std::array<double, 7>> observedTexts;
    std::vector<std::string> observedTextValues;
    for (const DRW_Entity* entity : tableBlock->ent) {
        if (const auto* text = dynamic_cast<const DRW_MText*>(entity)) {
            observedTexts.push_back({text->basePoint.x, text->basePoint.y,
                text->basePoint.z, text->widthscale, text->height,
                static_cast<double>(text->textgen),
                static_cast<double>(text->text.size())});
            observedTextValues.push_back(text->text);
        } else if (const auto* line = dynamic_cast<const DRW_Line*>(entity)) {
            observedLines.push_back({line->basePoint.x, line->basePoint.y,
                line->basePoint.z, line->secPoint.x, line->secPoint.y,
                line->secPoint.z});
        } else {
            return false;
        }
    }
    const std::vector<std::array<double, 6>> expectedLines {
        {0, 0, 0, 456, 0, 0}, {0, -11, 0, 456, -11, 0},
        {0, -20, 0, 456, -20, 0}, {0, -29, 0, 456, -29, 0},
        {0, 0, 0, 0, -29, 0}, {456, 0, 0, 456, -29, 0},
        {152, -11, 0, 152, -29, 0}, {304, -11, 0, 304, -29, 0}
    };
    if (observedLines != expectedLines || observedTexts.size() != 7u) {
        std::cerr << "TABLE child family mismatch lines=" << observedLines.size()
                  << " texts=" << observedTexts.size() << '\n';
        return false;
    }
    const std::array<std::array<double, 6>, 7> expectedTexts {{
        {{228, -5.5, 0, 453, 6, 5}},
        {{76, -15.5, 0, 149, 4.5, 5}},
        {{228, -15.5, 0, 149, 4.5, 5}},
        {{380, -15.5, 0, 149, 4.5, 5}},
        {{76, -21.5, 0, 149, 4.5, 2}},
        {{228, -21.5, 0, 149, 4.5, 2}},
        {{380, -21.5, 0, 149, 4.5, 2}}
    }};
    const std::array<const char*, 7> expectedTextValues {{
        "Title", "1", "2", "3", "4", "5", "6"
    }};
    for (std::size_t i = 0; i < expectedTexts.size(); ++i) {
        const auto& actual = observedTexts[i];
        const auto& expected = expectedTexts[i];
        for (std::size_t field = 0; field < expected.size(); ++field) {
            if (actual[field] != expected[field])
            {
                std::cerr << "TABLE text geometry mismatch index=" << i
                          << " field=" << field << " got=" << actual[field]
                          << " expected=" << expected[field] << '\n';
                return false;
            }
        }
        if (observedTextValues[i] != expectedTextValues[i]) {
            std::cerr << "TABLE text mismatch index=" << i << " got='"
                      << observedTextValues[i] << "' expected='"
                      << expectedTextValues[i] << "'\\n";
            return false;
        }
    }
    return true;
}

bool testPhysicalAc1018TableBodyWholeFileRoundTrip(
    const std::filesystem::path& sourcePath,
    const char* retainedOutput = nullptr) {
    dx_iface sourceReader;
    dx_data sourceData;
    if (!sourceReader.fileImport(sourcePath.string(), &sourceData, false)
        || sourceData.sourceVersion != DRW::AC1018
        || sourceData.tables.size() != 1u) {
        std::cerr << "physical AC1018 TABLE source import/profile mismatch\n";
        return false;
    }
    const DRW_Table sourceTable = sourceData.tables.front();
    if (!sourceTable.m_hasSemanticContent
        || !sourceTable.m_semanticContentComplete
        || sourceTable.proxyGraphics.empty()
        || sourceTable.numProxyGraph
            != static_cast<int>(sourceTable.proxyGraphics.size())
        || sourceTable.m_content.m_rows.size() != 3u
        || sourceTable.m_content.m_columns.size() != 3u
        || sourceTable.m_content.m_subrecordRanges.size() != 8u) {
        std::cerr << "physical AC1018 TABLE selected profile mismatch\n";
        return false;
    }

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const auto outputPath = retainedOutput != nullptr
        ? std::filesystem::path(retainedOutput)
        : std::filesystem::temp_directory_path()
            / ("libdxfrw-ac1018-physical-table-body-"
               + std::to_string(nonce) + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        bool removeOutput;
        ~Cleanup() {
            if (removeOutput) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{outputPath, retainedOutput == nullptr};

    dx_data writerData;
    dwgRW output(outputPath.string().c_str());
    TableStyleNodWholeFileAdapter producer(
        &output, &writerData, true, false, false);
    producer.table = sourceTable;
    producer.table.handle = 0xA720u;
    producer.table.parentHandle = DRW::NoHandle;
    producer.table.xDictHandle = 0u;
    producer.table.blockRecH.ref = 0u;
    producer.table.m_tableStyleHandle =
        TableStyleNodWholeFileAdapter::kStyleHandle;
    producer.table.m_content.m_tableStyleHandle =
        TableStyleNodWholeFileAdapter::kStyleHandle;
    producer.table.setDwgLayerHandle(0u);
    producer.useParsedBlockRecordMetadata(true);
    producer.useParsedProxyCache(sourceTable.proxyGraphics);
    std::cout << "physical TABLE output preflight layer='"
              << producer.table.layer << "' layerHandle="
              << producer.table.dwgLayerHandle() << " ltypeHandle="
              << producer.table.dwgLinetypeHandle() << " styleHandle=0x"
              << std::hex << producer.table.m_tableStyleHandle << std::dec
              << " overrideFlags=" << producer.table.m_tableOverrideFlags
              << " textStyleHandles=";
    for (const std::uint32_t handle :
         producer.table.m_tableRowTextStyleHandles)
        std::cout << handle << ',';
    std::cout << " textStyleNames=";
    for (const std::string& name : producer.table.m_tableRowTextStyleNames)
        std::cout << '[' << name << ']';
    std::cout << " plotStyle=" << producer.table.plotStyle
              << " colorHandle=" << producer.table.dwgAcDbColorHandle()
              << " blockRole="
              << static_cast<unsigned>(producer.table.blockRecH.code) << '/'
              << static_cast<unsigned>(producer.table.blockRecH.rawCode)
              << '/' << static_cast<unsigned>(producer.table.blockRecH.size)
              << '\n';
    const std::string sentinel =
        "preserve destination after malformed physical TABLE range\n";
    {
        std::ofstream previous(outputPath, std::ios::binary | std::ios::trunc);
        previous << sentinel;
        if (!previous)
            return false;
    }
    auto& ranges = producer.table.m_content.m_subrecordRanges;
    const std::size_t tableRangeBitSize = ranges.back().m_bitSize;
    if (tableRangeBitSize == 0u)
        return false;
    ranges.back().m_bitSize = tableRangeBitSize - 1u;
    const bool malformedRangeRefused =
        !output.write(&producer, DRW::AC1018, true);
    ranges.back().m_bitSize = tableRangeBitSize;
    std::ifstream previous(outputPath, std::ios::binary);
    const std::string preserved((std::istreambuf_iterator<char>(previous)),
                                std::istreambuf_iterator<char>());
    const bool rollbackAndRetryReady = malformedRangeRefused
        && preserved == sentinel && producer.table.handle == 0xA720u
        && producer.table.blockRecH.ref == 0u;
    if (!rollbackAndRetryReady) {
        std::cerr << "physical AC1018 TABLE malformed-range rollback failed"
                  << " refused=" << malformedRangeRefused
                  << " destinationPreserved=" << (preserved == sentinel)
                  << " handle=0x" << std::hex << producer.table.handle
                  << " block=0x" << producer.table.blockRecH.ref << std::dec
                  << '\n';
        return false;
    }
    if (!output.write(&producer, DRW::AC1018, true) || !producer.ready) {
        const DRW_OperationDiagnostic diagnostic = output.getLastDiagnostic();
        std::cerr << "physical AC1018 TABLE body output failed code="
                  << diagnostic.code << '\n';
        return false;
    }

    dx_data readData;
    dx_iface freshReader;
    freshReader.cData = &readData;
    dwgRW input(outputPath.string().c_str());
    if (!input.read(&freshReader, false) || readData.tables.size() != 1u) {
        std::cerr << "physical AC1018 TABLE body fresh readback failed code="
                  << input.getLastDiagnostic().code << '\n';
        return false;
    }
    const DRW_Table& emitted = readData.tables.front();
    const auto sameContent = [](const DRW_Table& lhs,
                                const DRW_Table& rhs) {
        if (lhs.m_content.m_rows.size() != rhs.m_content.m_rows.size()
            || lhs.m_content.m_columns.size()
                != rhs.m_content.m_columns.size()
            || lhs.m_content.m_subrecordRanges.size()
                != rhs.m_content.m_subrecordRanges.size())
            return false;
        for (std::size_t i = 0u;
             i < lhs.m_content.m_subrecordRanges.size(); ++i) {
            const DRW_DwgSubrecordRange& a =
                lhs.m_content.m_subrecordRanges[i];
            const DRW_DwgSubrecordRange& b =
                rhs.m_content.m_subrecordRanges[i];
            if (a.m_name != b.m_name || a.m_bitSize != b.m_bitSize
                || a.m_version != b.m_version || a.m_count != b.m_count
                || a.m_rawHandleCode != b.m_rawHandleCode
                || a.m_parseComplete != b.m_parseComplete)
                return false;
        }
        for (std::size_t i = 0u; i < lhs.m_content.m_columns.size(); ++i) {
            if (lhs.m_content.m_columns[i].m_width
                != rhs.m_content.m_columns[i].m_width)
                return false;
        }
        for (std::size_t row = 0u; row < lhs.m_content.m_rows.size(); ++row) {
            const DRW_TableRow& a = lhs.m_content.m_rows[row];
            const DRW_TableRow& b = rhs.m_content.m_rows[row];
            if (a.m_height != b.m_height || a.m_cells.size() != b.m_cells.size())
                return false;
            for (std::size_t column = 0u; column < a.m_cells.size(); ++column) {
                const DRW_TableCell& x = a.m_cells[column];
                const DRW_TableCell& y = b.m_cells[column];
                if (x.m_type != y.m_type || x.m_isMerged != y.m_isMerged
                    || x.m_mergedWidth != y.m_mergedWidth
                    || x.m_mergedHeight != y.m_mergedHeight
                    || x.m_contents.size() != y.m_contents.size())
                    return false;
                for (std::size_t content = 0u;
                     content < x.m_contents.size(); ++content) {
                    if (x.m_contents[content].m_type
                            != y.m_contents[content].m_type
                        || x.m_contents[content].m_text
                            != y.m_contents[content].m_text)
                        return false;
                }
            }
        }
        return true;
    };
    const bool passed = emitted.handle == producer.table.handle
        && emitted.xDictHandle == 0u
        && emitted.m_tableStyleHandle
            == TableStyleNodWholeFileAdapter::kStyleHandle
        && emitted.blockRecH.ref != 0u
        && emitted.proxyGraphics == sourceTable.proxyGraphics
        && emitted.numProxyGraph == sourceTable.numProxyGraph
        && emitted.m_dataVersion == sourceTable.m_dataVersion
        && emitted.m_valueFlag == sourceTable.m_valueFlag
        && emitted.m_content.m_subrecordRanges.size()
            == sourceTable.m_content.m_subrecordRanges.size()
        && emitted.m_semanticContentComplete
        && sameContent(sourceTable, emitted);
    std::cout << "physical AC1018 TABLE body round-trip sourceHandle=0x"
              << std::hex << sourceTable.handle << " outputHandle=0x"
              << emitted.handle << std::dec << " sourceProxyBytes="
              << sourceTable.proxyGraphics.size() << " ranges="
              << sourceTable.m_content.m_subrecordRanges.size()
              << " result=" << (passed ? "PASS" : "FAIL") << '\n';
    return passed;
}

} // namespace

namespace mline_style_wire {
constexpr std::uint32_t styleHandle = 0x1234u;
constexpr std::uint32_t dictionaryHandle = 0x1235u;
constexpr std::uint32_t multilineHandle = 0xC100u;
constexpr std::uint32_t lineHandle = 0xC101u;
enum class StyleWire { HardPointer, SoftPointer, WideHardPointer, Truncated, Absent, WrongKind };
}
