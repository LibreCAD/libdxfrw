// SPDX-License-Identifier: GPL-2.0-or-later
#line 2094 "tests/dwg_ac1024_layer_binding_tests.cpp"
static bool checkBlockNameWitnesses() {
    using Profile = dwgEvidenceTests::Ac1024BlockNameProfile;
    struct Witness {
        const char* hex;
        const char* name;
        std::uint32_t handle, handleBits, dataEnd, stringStart;
        Profile profile;
    };
    // Bounded body vectors recorded in the independent LibreDWG/ODA source
    // receipt. They are not complete DWG files or producer-identity proofs.
    const Witness witnesses[] = {
        {"0c4045e90101a802800869500268037803200328036002f80298038003080318032800000501c80141013050311b3136311c50",
         "*Model_Space", 0x17u, 88u, 320u, 75u, Profile::TerminatedSixZeroTail},
        {"0c40462902a802800869500280030803800328039002f80298038003080318032800000501c80141013050311d311e50",
         "*Paper_Space", 0x18u, 72u, 312u, 67u, Profile::TerminatedSixZeroTail},
        {"0c4045eb0101a802800861500268037803200328036002f8029803800308031803280567005040540c46ccac81cc4714ac8e00",
         "*Model_Space", 0x17u, 110u, 298u, 75u, Profile::UnterminatedNoTail},
        {"0c40462b02a802800861500280030803800328039002f8029803800308031803280567005040540c474c4794ac8e40",
         "*Paper_Space", 0x18u, 86u, 290u, 67u, Profile::UnterminatedNoTail},
        {"0c4045e90101a802800861500268037803200328036002f80298038003080318032805670050404c140c46cc4d8c471400",
         "*Model_Space", 0x17u, 94u, 298u, 75u, Profile::UnterminatedNoTail},
        {"0c40462902a802800861500280030803800328039002f80298038003080318032805670050404c140c474c479400",
         "*Paper_Space", 0x18u, 78u, 290u, 67u, Profile::UnterminatedNoTail}
    };
    const auto nibble = [](char c) -> unsigned {
        return c <= '9' ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(c - 'a' + 10);
    };
    for (const auto& witness : witnesses) {
        struct WitnessTrace {
            const Witness& witness;
            int stage{0};
            bool success{false};
            ~WitnessTrace() { if (!success) std::cerr << "block witness=" << witness.name
                << " profile=" << static_cast<int>(witness.profile) << " stage=" << stage << '\n'; }
        } trace{witness};
        std::vector<std::uint8_t> body;
        const std::string hex = witness.hex;
        for (std::size_t i = 0; i < hex.size(); i += 2u)
            body.push_back(static_cast<std::uint8_t>((nibble(hex[i]) << 4u) | nibble(hex[i + 1u])));
        DRW_Block_Record record;
        trace.stage = 1;
        if (!DRW_DwgBlockRecordTestAccess::parse(record, body, witness.handleBits) ||
            record.handle != witness.handle || record.name != witness.name) return false;
        const bool model = witness.handle == 0x17u;
        const bool terminated = witness.profile == Profile::TerminatedSixZeroTail;
        const bool explicitXdict = terminated || witness.handleBits == (model ? 94u : 78u);
        if (record.parentHandle != 1u || record.flags != 64 || record.reactorCount() != 0 ||
            record.extensionDictionaryFlag() != (explicitXdict ? 0u : 1u) || record.xDictHandle != 0u ||
            record.xrefBlockHandle.rawCode != DRW::DwgHardPointer || record.xrefBlockHandle.ref != 0u ||
            record.xrefBlockHandle.size != 0u || record.basePoint.x != 0.0 || record.basePoint.y != 0.0 ||
            record.basePoint.z != 0.0 || record.insUnits != 0 || record.canExplode || record.blockScaling != 0u ||
            DRW_DwgBlockRecordTestAccess::block(record) != (model ? 0x1bu : 0x1du) ||
            DRW_DwgBlockRecordTestAccess::end(record) != (model ? 0x1cu : 0x1eu) ||
            record.entityMapCount() != (model ? 1u : 0u) ||
            DRW_DwgBlockRecordTestAccess::entity(record) != (model ? (explicitXdict ? 0x36u : 0xb207u) : 0u) ||
            record.layoutHandle != (explicitXdict ? 0u : (model ? 0xb238u : 0xb239u))) return false;
        DRW_DwgFramePublication publication;
        publication.m_version = DRW::AC1024;
        publication.m_handle = witness.handle;
        publication.m_hasSourceLocation = true;
        publication.m_sourceOffset = 123u;
        publication.m_sourceMapOrdinal = 9u;
        publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        publication.m_encodedType = publication.m_resolvedType = DRW::DwgBlockRecordObjectType;
        publication.m_recordName = "block record";
        publication.m_carrier = DRW_DwgFramePublication::Carrier::Typed;
        publication.m_commonHandleDataValidated = true;
        publication.m_commonLinkEvidence = DRW_DwgCommonLinkEvidence::Validated;
        publication.m_parentHandle = record.parentHandle;
        publication.m_numReactors = record.reactorCount();
        publication.m_reactorHandles = record.reactorHandles;
        publication.m_xDictFlag = record.extensionDictionaryFlag();
        publication.m_xDictHandle = record.xDictHandle;
        DRW_DwgAc1024PlanarSource source{DRW_DwgAc1024PlanarSource::Kind::BlockRecord,
            witness.handle, 123u, 9u, DRW_DwgFrameOffsetSpace::DecodedBuffer,
            witness.handleBits, &body, nullptr, &record};
        const auto inspect = [&] { return dwgEvidenceTests::inspectAc1024DwgSourceName(record,source, publication); };
        const auto observed = [&] { return dwgEvidenceTests::matchesAc1024DwgObservedRecord(record,source, publication); };
        trace.stage = 2;
        if (inspect() != witness.profile || !observed()) return false;
        for (std::uint32_t bit = 0u; bit < witness.stringStart; ++bit) {
            trace.stage = 3;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            if (inspect() != Profile::Unmatched || observed()) return false;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        }
        for (const auto bit : {witness.stringStart, witness.stringStart + 10u,
                               witness.dataEnd - 17u, witness.dataEnd - 1u}) {
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            if (inspect() != Profile::Unmatched) return false;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        }
        const std::uint32_t tailBit = witness.dataEnd - 18u;
        trace.stage = 4;
        body[tailBit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (tailBit % 8u));
        if (inspect() != Profile::Unmatched) return false;
        body[tailBit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (tailBit % 8u));
        for (std::uint32_t bit = witness.dataEnd; bit < body.size() * 8u; ++bit) {
            trace.stage = 5;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            // The separate name-only proof intentionally ignores handle bytes.
            if (inspect() != witness.profile || observed()) return false;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        }
        ++source.ordinal;
        trace.stage = 6;
        if (inspect() != Profile::Unmatched) return false;
        --source.ordinal;
        ++source.offset;
        if (inspect() != Profile::Unmatched) return false;
        --source.offset;
        ++source.handle;
        if (inspect() != Profile::Unmatched) return false;
        --source.handle;
        source.offsetSpace = DRW_DwgFrameOffsetSpace::Unknown;
        if (inspect() != Profile::Unmatched) return false;
        source.offsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        ++source.bodyBitSize;
        if (inspect() != Profile::Unmatched) return false;
        --source.bodyBitSize;
        publication.m_version = DRW::AC1027;
        if (inspect() != Profile::Unmatched) return false;
        publication.m_version = DRW::AC1024;
        publication.m_encodedType = DRW::DwgLayerObjectType;
        if (inspect() != Profile::Unmatched) return false;
        publication.m_encodedType = DRW::DwgBlockRecordObjectType;
        publication.m_isCustomClass = true;
        if (inspect() != Profile::Unmatched) return false;
        publication.m_isCustomClass = false;
        record.name[1] = static_cast<char>(record.name[1] + ('a' - 'A'));
        if (inspect() != Profile::Unmatched) return false;
        record.name = witness.name;
        ++record.flags;
        trace.stage = 7;
        if (observed()) return false;
        --record.flags;
        record.basePoint.x = -0.0;
        if (observed()) return false;
        record.basePoint.x = 0.0;
        ++record.insUnits;
        if (observed()) return false;
        --record.insUnits;
        record.previewData.push_back(0u);
        if (observed()) return false;
        record.previewData.clear();
        DRW_DwgBlockRecordTestAccess::changeBlockHandle(record);
        if (observed()) return false;
        if (!DRW_DwgBlockRecordTestAccess::parse(record, body, witness.handleBits)) return false;
        DRW_DwgBlockRecordTestAccess::changeEndHandle(record);
        if (observed()) return false;
        // Reset by reparsing after destructive test-only mutations.
        if (!DRW_DwgBlockRecordTestAccess::parse(record, body, witness.handleBits)) return false;
        if (record.entityMapCount() != 0u) {
            DRW_DwgBlockRecordTestAccess::changeEntityHandle(record);
            if (observed()) return false;
            if (!DRW_DwgBlockRecordTestAccess::parse(record, body, witness.handleBits)) return false;
        }
        const auto last = body.back();
        body.pop_back();
        if (inspect() != Profile::Unmatched) return false;
        body.push_back(last);
        captureAllocationFailed = false;
        trace.stage = 8;
        captureAllocationCountdown = 0;
        const auto failed = inspect();
        captureAllocationCountdown = -1;
        if (!captureAllocationFailed || failed != Profile::Unmatched || inspect() != witness.profile)
            return false;
        trace.stage = 9;
        for (long offset : {0L, 1L, 2L, 4L, 8L, 16L, 32L}) {
            captureAllocationFailed = false;
            captureAllocationCountdown = offset;
            const bool accepted = observed();
            captureAllocationCountdown = -1;
            if (!captureAllocationFailed || accepted || !observed()) {
                std::cerr << "block observed allocation offset=" << offset
                          << " accepted=" << accepted << '\n';
                return false;
            }
        }
        trace.success = true;
    }
    return true;
}

static bool checkMechanicalCurrentMaterial(const std::array<const char*, 4>& sources,
                                           const std::filesystem::path& directory) {
    if (!std::filesystem::is_directory(directory)) return false;
    const auto read = [](dx_iface& adapter, const char* path, dx_data& data) {
        return adapter.fileImport(path, &data, false)
            && data.sourceFormat == dx_source_format::DWG && data.sourceVersion == DRW::AC1024;
    };
    const auto write = [](dx_iface& adapter, dx_data& data, const std::filesystem::path& path,
                          bool binary) {
        return adapter.fileExport(path.string(), DRW::AC1024, binary, &data, false, true,
                                  dx_dxfSourceTextPolicy::RequireValidSource,
                                  DRW::DxfTextWritePolicy::RequireLossless,
                                  dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                                  dx_dwgReadCompletenessPolicy::RequireComplete);
    };
    const std::array<std::string, 3> labels{{"original", "global", "byblock"}};
    const std::string sentinel = "preserve current-material destination";
    for (const bool binary : {false, true}) {
        const char* suffix = binary ? "-binary.dxf" : "-ascii.dxf";
        for (std::size_t i = 0; i < labels.size(); ++i) {
            dx_data data;
            dx_iface adapter;
            if (!adapter.enableDxfWideGraphProjection() || !read(adapter, sources[i], data)
                || !write(adapter, data, directory / (labels[i] + suffix), binary)) {
                std::cerr << "Strict mechanical HEADER export failed for " << labels[i] << suffix << '\n';
                return false;
            }
        }

        const auto output = directory / (std::string("retry") + suffix);
        dx_data wrongKind, corrected;
        dx_iface adapter;
        if (!adapter.enableDxfWideGraphProjection() || !read(adapter, sources[3], wrongKind))
            return false;
        const auto refuses = [&](dx_data& data) {
            {
                std::ofstream file(output, std::ios::binary | std::ios::trunc);
                file << sentinel;
                if (!file) return false;
            }
            if (write(adapter, data, output, binary)) return false;
            std::ifstream file(output, std::ios::binary);
            const std::string saved{std::istreambuf_iterator<char>(file), {}};
            return saved == sentinel;
        };
        if (!refuses(wrongKind) || !read(adapter, sources[1], corrected)
            || !write(adapter, corrected, output, binary)) {
            std::cerr << "Mechanical HEADER material refusal or retry failed" << suffix << '\n';
            return false;
        }

        const auto center = std::find_if(corrected.layers.begin(), corrected.layers.end(),
            [](const DRW_Layer& layer) { return layer.name == "Center"; });
        if (center == corrected.layers.end()) return false;
        const auto sourceHandle = center->materialHandle;
        const auto sourceText = center->handleMaterialS;
        for (const auto target : {0x15u, 0x97u}) {
            center->materialHandle.ref = target;
            center->materialHandle.ref64 = target;
            center->handleMaterialS = DRW::toHexStr(target);
            const bool refused = refuses(corrected);
            center->materialHandle = sourceHandle;
            center->handleMaterialS = sourceText;
            if (!refused || !write(adapter, corrected, output, binary)) {
                std::cerr << "Mechanical LAYER material refusal or retry failed" << suffix
                          << " target=" << DRW::toHexStr(target) << '\n';
                return false;
            }
        }
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc == 5 && std::string(argv[1]) == "--native-observation-shapes") {
        for (int i=2; i<argc; ++i) {
            dx_iface adapter;
            dx_data data;
            if (!adapter.fileImport(argv[i], &data, false) || !data.mBlock) return 1;
            const std::size_t expected = static_cast<std::size_t>(i-2);
            const bool selected = expected == 2u;
            if (data.mBlock->ent.size()!=expected
                || data.dwgReadOutcome.firstLineLayerSourceSelected != selected
                || data.dwgReadOutcome.firstLineLayerSourceVerified != selected
                || DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(data)) return 1;
            std::cout << argv[i] << " entities=" << data.mBlock->ent.size()
                      << " lineSelected=" << data.dwgReadOutcome.firstLineLayerSourceSelected
                      << " lineVerified=" << data.dwgReadOutcome.firstLineLayerSourceVerified << '\n';
        }
        return 0;
    }
    if (argc >= 4 && std::string(argv[1]) == "--native-block-mutants") {
        dx_iface adapter;
        dx_data initial;
        if (!adapter.fileImport(argv[2], &initial, false)
            || !DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(initial)) return 1;
        for (int i = 3; i < argc; ++i) {
            dx_data altered;
            (void)adapter.fileImport(argv[i], &altered, false);
            const bool proof = DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(altered);
            std::cout << argv[i] << " proof=" << proof << " generic="
                      << altered.hasCompleteDwgBlockRecordControlMembership() << '\n';
            if (proof) return 1;
            dx_data retry;
            if (!adapter.fileImport(argv[2], &retry, false)
                || !DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(retry)) return 1;
        }
        return 0;
    }
    if (argc == 6 && std::string(argv[1]) == "--native-clayer") {
        const auto load = [](const char* path) {
            std::ifstream input(path, std::ios::binary);
            return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(input)), {});
        };
        const auto source = load(argv[2]);
        if (source.empty()) return 1;
        dwgRW reader("");
        const auto correct = [&](GeneratedLineReaderCapture& sink) {
            return reader.readBuffer(source.data(),source.size(),&sink,false)
                && sink.complete && sink.tickets == 1u && sink.readToken
                && sink.readToken->headerLayerWitness().present
                && sink.readToken->headerLayerWitness().bitOffset == 739u * 8u
                && sink.readToken->headerLayerWitness().target == 0x27u
                && sink.readToken->headerLayerWitness().envelopeCrc == 0x3a94u;
        };
        GeneratedLineReaderCapture original;
        if (!correct(original)) return 1;
        const auto old = original.readToken;
        dx_iface adapter; dx_data selected;
        if (!adapter.fileImport(argv[2],&selected,false)
            || !DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,selected)) return 1;
        for (int index = 3; index < 6; ++index) {
            const auto damaged = load(argv[index]);
            if (damaged.empty()) return 1;
            GeneratedLineReaderCapture changed;
            (void)reader.readBuffer(damaged.data(),damaged.size(),&changed,false);
            if (changed.readToken && changed.readToken->headerLayerWitness().present) return 1;
            const auto diagnostics = reader.getIntegrityDiagnostics();
            const auto expectedKind = index == 5 ? DwgIntegrityCheckKind::HeaderSectionBounds
                : DwgIntegrityCheckKind::HeaderCurrentLayerReference;
            if (std::none_of(diagnostics.begin(), diagnostics.end(),
                    [expectedKind](const auto& item) { return item.kind == expectedKind; })) {
                std::cerr << "CLAYER negative diagnostic mismatch index=" << index;
                for (const auto& row : diagnostics) std::cerr << " kind=" << int(row.kind);
                std::cerr << '\n';
                return 1;
            }
            dx_data altered;
            (void)adapter.fileImport(argv[index],&altered,false);
            if (DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,altered)
                || DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,selected)) return 1;
            GeneratedLineReaderCapture retry;
            if (!correct(retry) || retry.readToken == old
                || !old->headerLayerWitness().present) return 1;
            dx_data corrected;
            if (!adapter.fileImport(argv[2],&corrected,false)
                || !DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,corrected)) return 1;
        }
        return 0;
    }
    if (argc == 5 && std::string(argv[1]) == "--native-bound-line") {
        static_assert(!std::is_default_constructible<DwgVerifiedLineLayerRead>::value,
                      "reader identity is not constructible by consumers");
        static_assert(!std::is_copy_constructible<DwgVerifiedLineLayerRead>::value
                      && !std::is_move_constructible<DwgVerifiedLineLayerRead>::value
                      && !std::is_copy_assignable<DwgVerifiedLineLayerRead>::value
                      && !std::is_move_assignable<DwgVerifiedLineLayerRead>::value,
                      "reader identity cannot be replicated by consumers");
        static_assert(!std::is_copy_constructible<DwgVerifiedLineLayerTicket>::value
                      && !std::is_move_constructible<DwgVerifiedLineLayerTicket>::value,
                      "reader ticket cannot escape by copy or move");
        static_assert(!std::is_constructible<DwgVerifiedLineLayerTicket,
                      DRW_DwgFrameCoverageEntry, DRW_DwgFrameCoverageEntry,
                      DRW_DwgFrameCoverageEntry,
                      std::shared_ptr<const DwgVerifiedLineLayerRead>>::value,
                      "consumer cannot create a reader ticket");
        BlockCaptureAllocationAdapter failedCapture;
        dx_data failedCaptureData;
        captureAllocationFailed = false;
        if (!failedCapture.fileImport(argv[2], &failedCaptureData, false)
            || !captureAllocationFailed || failedCapture.inject
            || DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(failedCaptureData)) return 1;
        dx_iface correctedCapture;
        dx_data correctedCaptureData;
        if (!correctedCapture.fileImport(argv[2], &correctedCaptureData, false)
            || !DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(correctedCaptureData)) return 1;
        dx_iface guardedAdapter;
        dx_data guarded;
        guarded.importGeneration = (std::numeric_limits<std::uint64_t>::max)();
        guarded.dwgReadOutcome.firstLineLayerSourceSelected = true;
        guarded.dwgReadOutcome.firstLineLayerSourceVerified = true;
        if (guardedAdapter.fileImport(argv[2], &guarded, true)
            || guarded.dwgReadOutcome.firstLineLayerSourceSelected
            || guarded.dwgReadOutcome.firstLineLayerSourceVerified) return 1;
        guarded.importGeneration = 0u;
        if (!guardedAdapter.fileImport(argv[2], &guarded, true)
            || !guarded.dwgReadOutcome.firstLineLayerSourceVerified) return 1;
        dx_iface adapter;
        dx_data original;
        if (!adapter.fileImport(argv[2], &original, true)
            || !original.dwgReadOutcome.firstLineLayerSourceSelected
            || !original.dwgReadOutcome.firstLineLayerSourceVerified
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayerMutations(adapter, original)
            || !DxIfaceStandardDwgCaptureTestAccess::selectedBlockMutations(original)) return 1;
        dx_iface quietAdapter;
        dx_data quiet;
        if (!quietAdapter.fileImport(argv[2], &quiet, false)
            || !quiet.dwgReadOutcome.firstLineLayerSourceSelected
            || !quiet.dwgReadOutcome.firstLineLayerSourceVerified
            || !DxIfaceStandardDwgCaptureTestAccess::selectedBlockMutations(quiet)) return 1;
        for (int index = 3; index < 5; ++index) {
            dx_data changed;
            (void)adapter.fileImport(argv[index], &changed, true);
            if (!changed.dwgReadOutcome.firstLineLayerSourceSelected
                || changed.dwgReadOutcome.firstLineLayerSourceVerified
                || DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, changed)
                || DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, original)) return 1;
            dx_data retry;
            if (!adapter.fileImport(argv[2], &retry, true)
                || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, retry)) return 1;
        }
        dx_data beforeOpenFailure;
        if (!adapter.fileImport(argv[2], &beforeOpenFailure, true)
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, beforeOpenFailure)) return 1;
        dx_data badPath;
        if (adapter.fileImport(std::string(argv[2]) + ".missing.dwg", &badPath, true)
            || DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, beforeOpenFailure)) return 1;
        dx_data afterOpenFailure;
        if (!adapter.fileImport(argv[2], &afterOpenFailure, true)
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, afterOpenFailure)) return 1;
        alignas(dx_data) unsigned char storage[sizeof(dx_data)];
        auto* first = new (storage) dx_data;
        if (!adapter.fileImport(argv[2], first, true)
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, *first)) {
            first->~dx_data(); return 1;
        }
        const auto previousToken=DxIfaceStandardDwgCaptureTestAccess::blockToken(*first);
        first->~dx_data();
        auto* second = new (storage) dx_data;
        dx_iface other;
        const bool safe = other.fileImport(argv[2], second, true)
            && DxIfaceStandardDwgCaptureTestAccess::lineLayer(other, *second)
            && !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, *second)
            && DxIfaceStandardDwgCaptureTestAccess::rejectsStaleBlockToken(*second, previousToken);
        second->~dx_data();
        if (!safe) return 1;
        std::cout << "native same-read LINE/LAYER/CONTROL binding and retries passed\n";
        return 0;
    }
    if (argc == 7 && std::string(argv[1]) == "--mechanical-current-material")
        return checkMechanicalCurrentMaterial({{argv[2], argv[3], argv[4], argv[5]}}, argv[6]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--planar-capture")
        return checkPlanarCapture(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--physical")
        return checkFile(argv[2], true) ? 0 : 1;
    if (argc == 4 && std::string(argv[1]) == "--physical-output") {
        const std::filesystem::path directory = argv[3];
        std::filesystem::create_directories(directory);
        return checkOutput(argv[2], directory / "layers-ascii.dxf", false)
            && checkOutput(argv[2], directory / "layers-binary.dxf", true) ? 0 : 1;
    }
    const bool keep = (argc >= 3 && argc <= 5) && std::string(argv[1]) == "--keep";
    if ((argc != 2 && !keep) || (argc == 5 && std::string(argv[4]) != "explicit-bylayer")) return 2;
    if (!checkBlockNameWitnesses()) {
        std::cerr << "AC1024 block name witness failure\n";
        return 1;
    }
    const std::string mode = argc >= 4 ? argv[3] : "3";
    if (mode.size() != 1u || mode[0] < '0' || mode[0] > '3') return 2;
    const int layerShape = mode[0] - '0';
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory = argv[keep ? 2 : 1];
    std::filesystem::create_directories(directory);
    const auto scratch = directory / ("layer-binding-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error)) return 1;
    if (!checkLinetypeWrites(scratch, keep)) {
        std::cerr << "DWG entity linetype write/readback failed\n";
        return 1;
    }
    if (!checkEntityLayerReferences(scratch, keep)) {
        std::cerr << "DWG entity layer reference write/readback failed\n";
        return 1;
    }
    if (!checkDimStyleVersions(scratch, keep)) return 1;
    const auto path = scratch / "generated.dwg";
    const auto materialPath = scratch / "material.dwg";
    const auto extraPath = scratch / "extra-layer.dwg";
    const auto singlePath = scratch / "single-layer.dwg";
    const auto reactorPath = scratch / "single-layer-reactors.dwg";
    const auto asciiPath = scratch / "layers-ascii.dxf";
    const auto binaryPath = scratch / "layers-binary.dxf";
    struct Cleanup { std::filesystem::path file,materialFile,extra,single,reactor,ascii,binary,dir; bool keep; ~Cleanup() {
        if (keep) return;
        std::error_code e; std::filesystem::remove(file,e);
        std::filesystem::remove(materialFile,e); std::filesystem::remove(extra,e); std::filesystem::remove(single,e); std::filesystem::remove(reactor,e); std::filesystem::remove(ascii,e);
        std::filesystem::remove(binary,e); std::filesystem::remove(dir,e);
    }} cleanup{path,materialPath,extraPath,singlePath,reactorPath,asciiPath,binaryPath,scratch,keep};
    dwgRW writer(path.string().c_str());
    BindingAuthor author(writer);
    const std::string sentinel = "preserve empty-group destination\n";
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << sentinel; }
    author.failAfterLtypeControlFrame = true;
    if (writer.write(&author, DRW::AC1024, false)) return 1;
    { std::ifstream f(path, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
    author.failAfterLtypeControlFrame = false;
    if (!writer.write(&author, DRW::AC1024, false) || !checkFile(path, false)) return 1;
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << sentinel; }
    author.failAfterEmptyGroupFrame = true;
    if (writer.write(&author, DRW::AC1024, false)) return 1;
    { std::ifstream f(path, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
    author.failAfterEmptyGroupFrame = false;
    if (!writer.write(&author, DRW::AC1024, false) || !author.added
        || !checkFile(path, false) || !checkEmptyGroupFrame(path)) return 1;
    dwgRW materialWriter(materialPath.string().c_str());
    BindingAuthor materialAuthor(materialWriter, true, layerShape);
    if (!materialWriter.reserveHandle(0xA11u)) return 1;
    if (layerShape == 3) {
        const std::string sentinel = "keep canonical layer destination\n";
        for (int failure = 1; failure <= 8; ++failure) {
            { std::ofstream f(materialPath, std::ios::binary | std::ios::trunc); f << sentinel; }
            materialAuthor.incompatible = failure;
            const auto calls = materialAuthor.canonicalCalls;
            if (materialWriter.write(&materialAuthor, DRW::AC1024, false)
                || materialAuthor.canonicalCalls == calls || !materialAuthor.callerUnchanged) return 1;
            { std::ifstream f(materialPath, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
        }
        materialAuthor.incompatible = 0;
        { std::ofstream f(materialPath, std::ios::binary | std::ios::trunc); f << sentinel; }
        const auto calls = materialAuthor.canonicalCalls;
        if (materialWriter.write(&materialAuthor, DRW::AC1021, false)
            || materialAuthor.canonicalCalls == calls || !materialAuthor.callerUnchanged) return 1;
        { std::ifstream f(materialPath, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
        for (int failure : {1, 2, 3, 4, 5, 6, 7, 8, 11, 12}) {
            { std::ofstream f(materialPath, std::ios::binary | std::ios::trunc); f << sentinel; }
            materialAuthor.graphFailure = failure;
            const auto calls = materialAuthor.objectCalls;
            if (materialWriter.write(&materialAuthor, DRW::AC1024, false)
                || materialAuthor.objectCalls == calls) return 1;
            { std::ifstream f(materialPath, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
        }
        for (int retry = 9; retry <= 10; ++retry) {
            materialAuthor.graphFailure = retry;
            if (!materialWriter.write(&materialAuthor, DRW::AC1024, false)
                || !materialAuthor.objects_) return 1;
        }
        materialAuthor.graphFailure = 0;
    }
    const bool materialWritten = materialWriter.write(&materialAuthor, DRW::AC1024, false);
    if (!materialWritten || !materialAuthor.added || !materialAuthor.registered_ || !materialAuthor.objects_
        || (layerShape == 3 && !materialAuthor.callerUnchanged)) {
        std::cerr << "material author failed: write=" << materialWritten << " layers=" << materialAuthor.added
            << " class=" << materialAuthor.registered_ << " objects=" << materialAuthor.objects_
            << " diagnostic=" << materialWriter.getLastDiagnostic().code << '\n';
        return 1;
    }
    if (!checkFile(materialPath, true) || !checkOutput(materialPath, asciiPath, false)
        || !checkOutput(materialPath, binaryPath, true)) return 1;
    dwgRW extraWriter(extraPath.string().c_str());
    BindingAuthor extraAuthor(extraWriter, true, 3, 1);
    if (!extraWriter.reserveHandle(0xA11u) || !extraWriter.write(&extraAuthor, DRW::AC1024, false)
        || !extraAuthor.added || !extraAuthor.registered_ || !extraAuthor.objects_
        || !extraAuthor.textStyleAdded_ || !extraAuthor.dimStyleAdded_
        || !checkFile(extraPath, true, true) || !checkOutput(extraPath, asciiPath, false, 3u)
        || !checkOutput(extraPath, binaryPath, true, 3u)) return 1;
    dwgRW singleWriter(singlePath.string().c_str());
    BindingAuthor singleAuthor(singleWriter, true, 3, -1);
    if (!singleWriter.reserveHandle(0xA11u) || !singleWriter.write(&singleAuthor, DRW::AC1024, false)
        || !singleAuthor.added || !singleAuthor.registered_ || !singleAuthor.objects_
        || !checkFile(singlePath, true) || !checkOutput(singlePath, asciiPath, false, 1u)
        || !checkOutput(singlePath, binaryPath, true, 1u)) return 1;
    dwgRW reactorWriter(reactorPath.string().c_str());
    BindingAuthor reactorAuthor(reactorWriter, true, 3, -1, true);
    if (argc == 5) reactorAuthor.linePresetHandle = DRW::DwgLtypeByLayerHandle;
    const std::string lineSentinel = "preserve selected-line destination\n";
    { std::ofstream f(reactorPath, std::ios::binary | std::ios::trunc); f << lineSentinel; }
    reactorAuthor.failAfterPlanarLineFrame = true;
    if (reactorWriter.write(&reactorAuthor, DRW::AC1024, false)
        || !reactorAuthor.lineLinetypeUnchanged) return 1;
    { std::ifstream f(reactorPath, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != lineSentinel) return 1; }
    reactorAuthor.failAfterPlanarLineFrame = false;
    reactorAuthor.failAfterBlockRecordFrame = true;
    if (reactorWriter.write(&reactorAuthor, DRW::AC1024, false)) return 1;
    { std::ifstream f(reactorPath, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != lineSentinel) return 1; }
    reactorAuthor.failAfterBlockRecordFrame = false;
    if (!reactorWriter.write(&reactorAuthor, DRW::AC1024, false)
        || !reactorAuthor.added || !reactorAuthor.registered_ || !reactorAuthor.objects_ || !reactorAuthor.lineWritten_
        || !reactorAuthor.lineLinetypeUnchanged
        || !checkFile(reactorPath, true) || !checkOutput(reactorPath, asciiPath, false, 1u, true)
        || !checkOutput(reactorPath, binaryPath, true, 1u, true)
        || !checkPlanarCapture(reactorPath) || !checkGeneratedLineCapabilityCollision(reactorPath) || !checkLtypeControlCapture(reactorPath)
        || !checkPublicPhysicalSourceConsumer(reactorPath.string().c_str())) return 1;
    if (keep && !std::filesystem::copy_file(reactorPath, scratch / "selected-block-record.dwg", error)) return 1;
    reactorAuthor.lineCount = 17;
    if (!reactorWriter.write(&reactorAuthor, DRW::AC1024, false)
        || !checkPlanarQuota(reactorPath)) return 1;
    const auto multiAscii=scratch/"multi-ascii.dxf", multiBinary=scratch/"multi-binary.dxf";
    if (!checkMultiLineDefaultExport(reactorPath,multiAscii,false)
        || !checkMultiLineDefaultExport(reactorPath,multiBinary,true)) return 1;
    if (!keep) { std::filesystem::remove(multiAscii,error); std::filesystem::remove(multiBinary,error); }
    if (keep) std::cout << "AC1024_OUTPUT " << scratch.string() << '\n';
    return 0;
}
