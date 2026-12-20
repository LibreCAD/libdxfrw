namespace {
bool runDxfAcdsHistoryClosureRejectsMalformedEdges(
    const std::filesystem::path& directory) {
    static const std::array<const char*, 12> cases = {
        "missing-history", "wrong-class", "wrong-owner", "wrong-reference",
        "missing-material", "wrong-subclass", "proxy-bit-size",
        "proxy-padding", "missing-class-report", "duplicate-class-binding",
        "wrong-class-name", "history-cycle"};
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const std::filesystem::path output = directory /
            (std::string("libdxfrw-ac1027-acds-edge-") + cases[index]
             + ".dxf");
        std::error_code ec;
        std::filesystem::remove(output, ec);
        dx_data source;
        addLocalAcdsDataStorageModeler(source, 0xFC20u, payload);
        switch (index) {
        case 0:
            source.proxyObjects.pop_front();
            break;
        case 1:
            source.proxyObjects.front().m_proxyClassId = 520;
            break;
        case 2:
            source.proxyObjects.front().parentHandle = 0x1234u;
            break;
        case 3:
            source.proxyObjects.front().m_objectIdRefs.front().m_dxfCode = 340;
            break;
        case 4:
            source.materials.remove_if([](const DRW_Material& material) {
                return material.handle == 0x96u;
            });
            break;
        case 5:
            source.proxyObjects.front().m_proxySubclass = "cn:Other";
            break;
        case 6:
            ++source.proxyObjects.front().m_objectDataBitSize;
            break;
        case 7:
            source.proxyObjects.back().m_objectData.back() |= 1u;
            break;
        case 8:
            source.dwgClassCoverage.m_complete = false;
            break;
        case 9:
            source.dwgClassCoverage.m_entries.push_back(
                source.dwgClassCoverage.m_entries.front());
            break;
        case 10:
            source.dwgClassCoverage.m_entries.front().m_className = "Other";
            break;
        case 11:
            source.proxyObjects.front().m_objectIdRefs.front().m_handle =
                source.proxyObjects.front().handle;
            source.proxyObjects.front().m_objectIdRefs.front().m_rawHandle =
                source.proxyObjects.front().handle;
            break;
        }

        dx_iface exporter;
        const bool exportOk = exporter.fileExport(
            output.string(), DRW::AC1027, false, &source, false);
        const bool rejectedWithoutPublication = !exportOk
            && !std::filesystem::exists(output);
        std::filesystem::remove(output, ec);
        if (!rejectedWithoutPublication)
            return false;
    }
    return true;
}

bool findAcdsRecordOwner(const DRW_RawDxfSection& section,
                         const std::string& recordPayloadName,
                         std::string& ownerHandle) {
    const auto equalsAsciiCaseInsensitive = [](const std::string& lhs,
                                                const char* rhs) {
        if (rhs == nullptr || lhs.size() != std::strlen(rhs))
            return false;
        for (std::size_t index = 0; index < lhs.size(); ++index) {
            if (std::toupper(static_cast<unsigned char>(lhs[index]))
                != std::toupper(static_cast<unsigned char>(rhs[index])))
                return false;
        }
        return true;
    };
    const auto& groups = section.m_groups;
    for (std::size_t recordStart = 0; recordStart < groups.size();) {
        if (groups[recordStart].code() != 0
            || groups[recordStart].type() != DRW_Variant::STRING
            || groups[recordStart].c_str() == nullptr) {
            ++recordStart;
            continue;
        }
        std::size_t recordEnd = recordStart + 1;
        while (recordEnd < groups.size() && groups[recordEnd].code() != 0)
            ++recordEnd;
        if (equalsAsciiCaseInsensitive(groups[recordStart].c_str(),
                                       "ACDSRECORD")) {
            bool inId = false;
            bool hasPayload = false;
            std::size_t ownerCount = 0;
            std::string candidate;
            for (std::size_t index = recordStart + 1; index < recordEnd;
                 ++index) {
                const DRW_Variant& group = groups[index];
                if (group.code() == 2
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    inId = equalsAsciiCaseInsensitive(group.c_str(),
                                                      "AcDbDs::ID");
                    if (equalsAsciiCaseInsensitive(group.c_str(),
                                                   recordPayloadName.c_str()))
                        hasPayload = true;
                } else if (group.code() == 320
                           && (recordPayloadName != "ASM_Data" || inId)) {
                    ++ownerCount;
                    if (group.type() == DRW_Variant::STRING
                        && group.c_str() != nullptr)
                        candidate = group.c_str();
                }
            }
            if (hasPayload) {
                if (ownerCount != 1 || candidate.empty())
                    return false;
                ownerHandle = candidate;
                return true;
            }
        }
        recordStart = recordEnd;
    }
    return false;
}

bool runDxfDimstyleRejectsInvalidBooleans(
    const std::filesystem::path& directory) {
    for (bool binary : {false, true}) {
        for (int code : {290, 295}) {
            for (int value : {-1, 2}) {
                const std::filesystem::path output = directory /
                    ("libdxfrw-invalid-dimstyle-bool-"
                     + std::to_string(code) + "-" + std::to_string(value)
                     + (binary ? "-binary.dxf" : "-ascii.dxf"));
                std::error_code ec;
                std::filesystem::remove(output, ec);

                dx_data source;
                DRW_Dimstyle style;
                style.name = "LOCAL_INVALID_DIMSTYLE";
                if (code == 290)
                    style.dimfxlon = value;
                else
                    style.add("$DIMTXTDIRECTION", code, value);
                source.dimStyles.push_back(style);

                dx_iface exporter;
                const bool exported = exporter.fileExport(
                    output.string(), DRW::AC1027, binary, &source, false);
                const bool outputAbsent = !std::filesystem::exists(output);
                std::filesystem::remove(output, ec);
                if (exported || !outputAbsent)
                    return false;
            }
        }
    }
    return true;
}

bool runDxfViewportLightingRoundTrip(
    bool binary, const std::filesystem::path& directory) {
    const std::filesystem::path output = directory /
        (binary ? "libdxfrw-viewport-lighting-binary.dxf"
                : "libdxfrw-viewport-lighting-ascii.dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* viewport = new DRW_Viewport();
    viewport->basePoint = DRW_Coord(10.0, 20.0, 30.0);
    viewport->vpID = 7;
    viewport->useDefaultLighting = false;
    viewport->defaultLightingType = 2;
    viewport->brightness = 0.25;
    viewport->contrast = 0.75;
    source.mBlock->ent.push_back(viewport);

    dx_iface exporter;
    // Group 282 permits only 0 or 1 (Autodesk VIEWPORT DXF reference).
    // Preserve the destination and retry on the same exporter after repair.
    { std::ofstream sentinel(output, std::ios::binary); sentinel << "prior viewport destination"; }
    const bool invalidAccepted = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::ifstream prior(output, std::ios::binary);
    const std::string priorContents{std::istreambuf_iterator<char>{prior}, {}};
    prior.close();
    if (invalidAccepted || priorContents != "prior viewport destination") {
        std::filesystem::remove(output, ec);
        return false;
    }
    viewport->defaultLightingType = 1;
    const bool exportOk = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    dx_data imported;
    dx_iface importer;
    const bool importOk = exportOk
        && importer.fileImport(output.string(), &imported, false);
    const DRW_Viewport* roundTripped = nullptr;
    if (importOk) {
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::VIEWPORT) {
                roundTripped = static_cast<const DRW_Viewport*>(entity);
                break;
            }
        }
    }
    const bool result = roundTripped != nullptr
        && roundTripped->basePoint.x == 10.0
        && roundTripped->basePoint.y == 20.0
        && roundTripped->basePoint.z == 30.0
        && roundTripped->vpID == 7
        && !roundTripped->useDefaultLighting
        && roundTripped->defaultLightingType == 1
        && roundTripped->brightness == 0.25
        && roundTripped->contrast == 0.75;
    std::filesystem::remove(output, ec);
    return result;
}

bool runDxfRayXlineRoundTrip(
    bool binary, const std::filesystem::path& directory) {
    const std::filesystem::path output = directory /
        (binary ? "libdxfrw-ray-xline-binary.dxf"
                : "libdxfrw-ray-xline-ascii.dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* ray = new DRW_Ray();
    ray->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    ray->secPoint = DRW_Coord(0.0, 0.0, 1.0);
    source.mBlock->ent.push_back(ray);
    auto* xline = new DRW_Xline();
    xline->basePoint = DRW_Coord(4.0, 5.0, 6.0);
    xline->secPoint = DRW_Coord(0.0, 0.6, 0.8);
    source.mBlock->ent.push_back(xline);

    dx_iface exporter;
    const bool exportOk = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    dx_data imported;
    dx_iface importer;
    const bool importOk = exportOk
        && importer.fileImport(output.string(), &imported, false);
    const DRW_Ray* roundTrippedRay = nullptr;
    const DRW_Xline* roundTrippedXline = nullptr;
    if (importOk) {
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity == nullptr)
                continue;
            if (entity->eType == DRW::RAY)
                roundTrippedRay = static_cast<const DRW_Ray*>(entity);
            else if (entity->eType == DRW::XLINE)
                roundTrippedXline = static_cast<const DRW_Xline*>(entity);
        }
    }
    const bool result = roundTrippedRay != nullptr
        && roundTrippedXline != nullptr
        && roundTrippedRay->basePoint.x == 1.0
        && roundTrippedRay->basePoint.y == 2.0
        && roundTrippedRay->basePoint.z == 3.0
        && roundTrippedRay->secPoint.x == 0.0
        && roundTrippedRay->secPoint.y == 0.0
        && roundTrippedRay->secPoint.z == 1.0
        && roundTrippedXline->basePoint.x == 4.0
        && roundTrippedXline->basePoint.y == 5.0
        && roundTrippedXline->basePoint.z == 6.0
        && roundTrippedXline->secPoint.x == 0.0
        // Overflow-safe normalization may round an already-unit component
        // by one ULP. Keep exact anchors/zero axes and a tight unit check.
        && std::abs(roundTrippedXline->secPoint.y - 0.6)
            <= 4.0 * std::numeric_limits<double>::epsilon()
        && std::abs(roundTrippedXline->secPoint.z - 0.8)
            <= 4.0 * std::numeric_limits<double>::epsilon()
        && std::abs(roundTrippedXline->secPoint.y * roundTrippedXline->secPoint.y
                    + roundTrippedXline->secPoint.z * roundTrippedXline->secPoint.z
                    - 1.0) <= 8.0 * std::numeric_limits<double>::epsilon();
    std::filesystem::remove(output, ec);
    return result;
}

bool runDxfAcdsModelerOwnerRemap(bool binary,
                                 const std::filesystem::path& directory,
                                 bool keepOutputs) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory
        / ("libdxfrw-ac1027-acds-owner-" + encoding + ".dxf");
    const std::filesystem::path output2 = directory
        / ("libdxfrw-ac1027-acds-owner-second-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(output2, ec);

    dx_data source;
    auto* modeler = new DRW_ModelerGeometry(DRW::E3DSOLID);
    modeler->handle = 0xFC20u;
    source.mBlock->ent.push_back(modeler);
    auto* line = new DRW_Line();
    line->handle = 0xFC21u;
    line->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    line->secPoint = DRW_Coord(4.0, 5.0, 6.0);
    source.mBlock->ent.push_back(line);
    source.rawDxfSections.push_back(makeLocalAcdsDataSection("FC20"));

    dx_iface exporter;
    std::string originalLinkedHandle;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary,
                             &source, false)
        || !findAcdsRecordOwner(source.rawDxfSections.front(), "ASM_Data",
                                originalLinkedHandle)
        || originalLinkedHandle != "FC20") {
        if (!keepOutputs) {
            std::filesystem::remove(output, ec);
            std::filesystem::remove(output2, ec);
        }
        return false;
    }

    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        if (!keepOutputs) {
            std::filesystem::remove(output, ec);
            std::filesystem::remove(output2, ec);
        }
        return false;
    }
    const DRW_ModelerGeometry* importedModeler = nullptr;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
            importedModeler =
                static_cast<const DRW_ModelerGeometry*>(entity);
            break;
        }
    }
    std::string linkedHandle;
    std::string opaqueHandle;
    const bool firstPassValid = importedModeler != nullptr
        && importedModeler->handle != 0xFC20u
        && !imported.rawDxfSections.empty()
        && findAcdsRecordOwner(imported.rawDxfSections.front(), "ASM_Data",
                               linkedHandle)
        && findAcdsRecordOwner(imported.rawDxfSections.front(), "OpaqueRecord",
                               opaqueHandle)
        && std::stoul(linkedHandle, nullptr, 16) == importedModeler->handle
        && opaqueHandle == "FC21";
    if (!firstPassValid) {
        if (!keepOutputs) {
            std::filesystem::remove(output, ec);
            std::filesystem::remove(output2, ec);
        }
        return false;
    }

    dx_iface secondExporter;
    dx_data secondImported;
    dx_iface secondImporter;
    const bool secondPassValid =
        secondExporter.fileExport(output2.string(), DRW::AC1027, binary,
                                  &imported, false)
        && secondImporter.fileImport(output2.string(), &secondImported,
                                     false);
    const DRW_ModelerGeometry* secondModeler = nullptr;
    if (secondPassValid) {
        for (const DRW_Entity* entity : secondImported.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
                secondModeler =
                    static_cast<const DRW_ModelerGeometry*>(entity);
                break;
            }
        }
    }
    linkedHandle.clear();
    opaqueHandle.clear();
    const bool result = secondModeler != nullptr
        && !secondImported.rawDxfSections.empty()
        && findAcdsRecordOwner(secondImported.rawDxfSections.front(),
                               "ASM_Data", linkedHandle)
        && findAcdsRecordOwner(secondImported.rawDxfSections.front(),
                               "OpaqueRecord", opaqueHandle)
        && std::stoul(linkedHandle, nullptr, 16) == secondModeler->handle
        && opaqueHandle == "FC21";
    if (!keepOutputs) {
        std::filesystem::remove(output, ec);
        std::filesystem::remove(output2, ec);
    }
    return result;
}

bool runDxfAcdsModelerOwnerRejectsMalformed(
    bool includeOwnerHandle, bool duplicateOwnerHandle,
    const std::string& ownerHandle,
    bool duplicateModelerSourceHandle = false) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / "libdxfrw-acds-owner-malformed.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    dx_data source;
    auto* modeler = new DRW_ModelerGeometry(DRW::E3DSOLID);
    modeler->handle = 0xFC20u;
    source.mBlock->ent.push_back(modeler);
    if (duplicateModelerSourceHandle) {
        auto* duplicate = new DRW_ModelerGeometry(DRW::REGION);
        duplicate->handle = 0xFC20u;
        source.mBlock->ent.push_back(duplicate);
    }
    source.rawDxfSections.push_back(makeLocalAcdsDataSection(
        ownerHandle, includeOwnerHandle, duplicateOwnerHandle));
    dx_iface exporter;
    const bool exported = exporter.fileExport(output.string(), DRW::AC1027,
                                               false, &source, false);
    const bool outputAbsent = !std::filesystem::exists(output);
    std::filesystem::remove(output, ec);
    return !exported && outputAbsent;
}

bool runDxfMalformedModelerCarrier(const char* chunk) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path() / "libdxfrw-modeler-malformed.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::ofstream stream(output);
    stream << "0\nSECTION\n2\nENTITIES\n"
              "0\n3DSOLID\n5\n4A\n330\n1F\n100\nAcDbEntity\n"
              "100\nAcDbModelerGeometry\n100\nAcDb3dSolid\n70\n1\n"
           << "310\n" << chunk << "\n"
              "0\nENDSEC\n0\nEOF\n";
    stream.close();
    dx_data imported;
    dx_iface importer;
    const bool importOk = importer.fileImport(output.string(), &imported, false);
    std::filesystem::remove(output, ec);
    return !importOk && imported.mBlock->ent.empty();
}

bool runDxfViewportGroup46Isolation() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path input =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-viewport-group46-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{input};
    {
        std::ofstream stream(input, std::ios::binary | std::ios::trunc);
        stream << "0\nSECTION\n2\nENTITIES\n"
                  "0\nVIEWPORT\n5\n4A\n330\n1F\n"
                  "100\nAcDbEntity\n8\n0\n"
                  "100\nAcDbViewport\n"
                  "10\n0.0\n20\n0.0\n40\n20.0\n41\n10.0\n"
                  "68\n1\n69\n1\n72\n725\n46\n2500\n"
                  "0\nENDSEC\n0\nEOF\n";
        if (!stream)
            return false;
    }

    dx_data imported;
    dx_iface reader;
    if (!reader.fileImport(input.string(), &imported, false)
        || imported.mBlock == nullptr
        || imported.mBlock->ent.size() != 1u)
        return false;
    const auto* viewport = dynamic_cast<const DRW_Viewport*>(
        imported.mBlock->ent.front());
    // Group 72 is the documented circle-zoom field. Group 46 is not part of
    // VIEWPORT and must not overwrite it during tolerant input.
    return viewport != nullptr && viewport->circleZoom == 725.0;
}

bool runDxfModelerRejectsUnassociatedSab(
    const std::vector<std::uint8_t>& payload) {
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-unassociated-sab.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    const std::string sentinel = "preserve destination for orphaned SAB";
    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream << sentinel;
        if (!stream)
            return false;
    }
    dx_data source;
    auto* modeler = new DRW_ModelerGeometry(DRW::E3DSOLID);
    modeler->handle = 0xFC01u;
    modeler->m_rawBytes = payload;
    source.mBlock->ent.push_back(modeler);
    dx_iface exporter;
    const bool exportOk = exporter.fileExport(output.string(), DRW::AC1027,
                                               false, &source, false);
    std::ifstream saved(output, std::ios::binary);
    const std::string after(std::istreambuf_iterator<char>{saved},
                            std::istreambuf_iterator<char>{});
    std::filesystem::remove(output, ec);
    return !exportOk && after == sentinel;
}

bool runDxfAc1027BodyAcdsProfileRefusal(
    const std::filesystem::path& directory, bool binary) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto output = directory
        / ("ac1027-body-acds-profile-refusal-"
           + std::to_string(nonce) + (binary ? "-binary.dxf" : "-ascii.dxf"));
    const std::string sentinel = "preserve destination for unqualified BODY AcDs";
    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream << sentinel;
        if (!stream)
            return false;
    }

    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken();
    dx_data source;
    DRW_ModelerGeometry* body = addLocalAcdsDataStorageModeler(
        source, 0xFC2Bu, payload, DRW::BODY, false);
    if (body == nullptr) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return false;
    }
    dx_iface exporter;
    const bool exported = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::ifstream saved(output, std::ios::binary);
    const std::string after(std::istreambuf_iterator<char>{saved},
                            std::istreambuf_iterator<char>{});
    const bool bodyUnchanged = body->eType == DRW::BODY
        && body->handle == 0xFC2Bu
        && body->m_dwgSourceVersion == DRW::AC1027
        && body->hasDataStorageRecord
        && body->hasDataStorageBinaryData()
        && body->dataStorageHandle == body->handle
        && body->dataStorageHandleKey == "FC2B"
        && body->dataStorageData == payload;
    saved.close();
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    return !exported && after == sentinel && bodyUnchanged;
}

bool runModelerPayloadStatusTests() {
    using Status = DRW_ModelerGeometry::PayloadStatus;

    DRW_ModelerGeometry unknown(DRW::E3DSOLID);
    if (unknown.modelerPayloadStatus() != Status::Unknown
        || std::string(unknown.modelerPayloadStatusName()) != "unknown")
        return false;

    DRW_ModelerGeometry empty(DRW::E3DSOLID);
    empty.m_isEmpty = true;
    if (empty.modelerPayloadStatus() != Status::ExplicitlyEmpty
        || std::string(empty.modelerPayloadStatusName()) != "explicitly-empty")
        return false;

    DRW_ModelerGeometry dxfPayload(DRW::E3DSOLID);
    dxfPayload.m_rawBytes = {'A', 'B', 'C', 'D'};
    dxfPayload.m_dxfPayloadChunks.emplace_back(310, 1, 2);
    if (dxfPayload.modelerPayloadStatus() != Status::CarrierBytesPresent)
        return false;

    DRW_ModelerGeometry outOfBoundsChunk(DRW::E3DSOLID);
    outOfBoundsChunk.m_rawBytes = {'A', 'B'};
    outOfBoundsChunk.m_dxfPayloadChunks.emplace_back(310, 1, 2);
    if (outOfBoundsChunk.modelerPayloadStatus() != Status::Unknown)
        return false;

    DRW_ModelerGeometry inlinePayload(DRW::E3DSOLID);
    inlinePayload.m_dwgAcisPayload = {'S', 'A', 'B'};
    if (inlinePayload.modelerPayloadStatus() != Status::CarrierBytesPresent)
        return false;

    DRW_ModelerGeometry linkedPayload(DRW::E3DSOLID);
    linkedPayload.hasDataStorageRecord = true;
    linkedPayload.dataStorageData = {'A', 'C', 'D', 'S'};
    if (linkedPayload.modelerPayloadStatus() != Status::CarrierBytesPresent)
        return false;

    DRW_ModelerGeometry missingPayload(DRW::E3DSOLID);
    missingPayload.m_hasModelerData = true;
    missingPayload.m_bodyBitSize = 24;
    missingPayload.m_objectSize = 3;
    missingPayload.m_rawBytes = {0x44, 0x57, 0x47};
    if (missingPayload.modelerPayloadStatus() != Status::ExpectedButUnavailable)
        return false;

    DRW_ModelerGeometry missingDataStorage(DRW::E3DSOLID);
    missingDataStorage.setHasDataStorageBinaryData(true);
    if (missingDataStorage.modelerPayloadStatus()
        != Status::ExpectedButUnavailable)
        return false;

    DRW_ModelerGeometry contradictory(DRW::E3DSOLID);
    contradictory.m_isEmpty = true;
    contradictory.m_dwgAcisPayload = {'S', 'A', 'B'};
    if (contradictory.modelerPayloadStatus() != Status::Contradictory
        || std::string(contradictory.modelerPayloadStatusName())
            != "contradictory")
        return false;
    return true;
}

bool runDxfModelerRejectsDwgFramePayload() {
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-dwg-frame.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    const std::string sentinel = "preserve destination for unqualified modeler";
    const auto seedDestination = [&]() {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream << sentinel;
        return static_cast<bool>(stream);
    };
    const auto destinationIsPreserved = [&]() {
        std::ifstream saved(output, std::ios::binary);
        const std::string after(std::istreambuf_iterator<char>{saved},
                                std::istreambuf_iterator<char>{});
        return after == sentinel;
    };
    dx_data source;
    auto* modeler = new DRW_ModelerGeometry(DRW::E3DSOLID);
    modeler->handle = 0xFC02u;
    modeler->m_rawBytes = {'A', 'B', 'C'};
    modeler->m_bodyBitSize = 24;
    modeler->m_objectSize = 3;
    source.mBlock->ent.push_back(modeler);
    if (!seedDestination())
        return false;
    dx_iface exporter;
    const bool exportOk = exporter.fileExport(output.string(), DRW::AC1024,
                                               false, &source, false);
    const bool frameDestinationPreserved = destinationIsPreserved();
    std::filesystem::remove(output, ec);
    if (exportOk || !frameDestinationPreserved)
        return false;

    dx_data extractedSource;
    auto* extracted = new DRW_ModelerGeometry(DRW::E3DSOLID);
    extracted->handle = 0xFC03u;
    extracted->m_dwgAcisPayload = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    extractedSource.mBlock->ent.push_back(extracted);
    if (!seedDestination())
        return false;
    dx_iface extractedExporter;
    const bool extractedExportOk = extractedExporter.fileExport(
        output.string(), DRW::AC1024, false, &extractedSource, false);
    const bool extractedDestinationPreserved = destinationIsPreserved();
    std::filesystem::remove(output, ec);
    if (extractedExportOk || !extractedDestinationPreserved)
        return false;

    dx_data missingPayloadSource;
    auto* missingPayload = new DRW_ModelerGeometry(DRW::E3DSOLID);
    missingPayload->handle = 0xFC04u;
    missingPayload->m_dwgSourceVersion = DRW::AC1027;
    missingPayload->m_modelerVersion = 2;
    missingPayload->m_hasModelerData = true;
    missingPayloadSource.mBlock->ent.push_back(missingPayload);
    if (!seedDestination())
        return false;
    dx_iface missingPayloadExporter;
    const bool missingPayloadExportOk = missingPayloadExporter.fileExport(
        output.string(), DRW::AC1027, false, &missingPayloadSource, false);
    const bool missingPayloadDestinationPreserved = destinationIsPreserved();
    std::filesystem::remove(output, ec);
    return !missingPayloadExportOk && missingPayloadDestinationPreserved;
}

bool runDxfSurfaceSatCarrierRoundTrip() {
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / "libdxfrw-surface-sat-carrier.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    const std::vector<std::uint8_t> payload{
        'A', 'C', 'I', 'S', ' ', 'S', 'A', 'T'};
    dx_data source;
    auto* surface = new DRW_PlaneSurface();
    surface->handle = 0xFB10u;
    surface->rawAcisData = payload;
    source.mBlock->ent.push_back(surface);
    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1024, false,
                             &source, false)) {
        std::filesystem::remove(output, ec);
        return false;
    }
    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        std::filesystem::remove(output, ec);
        return false;
    }
    std::filesystem::remove(output, ec);
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr || entity->eType != DRW::PLANESURFACE)
            continue;
        const auto* decoded = static_cast<const DRW_PlaneSurface*>(entity);
        return decoded->rawAcisData == payload
            && !decoded->dxfPayloadChunks.empty()
            && std::all_of(decoded->dxfPayloadChunks.begin(),
                           decoded->dxfPayloadChunks.end(),
                           [](const DRW_ModelerPayloadChunk& chunk) {
                               return chunk.m_groupCode == 1 || chunk.m_groupCode == 3;
                           });
    }
    return false;
}

bool runDxfSurfaceRejectsUnassociatedSab(
    const std::vector<std::uint8_t>& payload) {
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / "libdxfrw-surface-unassociated-sab.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    dx_data source;
    auto* surface = new DRW_PlaneSurface();
    surface->handle = 0xFB11u;
    surface->rawAcisData = payload;
    source.mBlock->ent.push_back(surface);
    dx_iface exporter;
    const bool exportOk = exporter.fileExport(output.string(), DRW::AC1027,
                                               false, &source, false);
    std::filesystem::remove(output, ec);
    return !exportOk;
}

bool runDxfMixedModelerCarrierChunks() {
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-mixed-carrier.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::ofstream stream(output);
    stream << "0\nSECTION\n2\nENTITIES\n"
              "0\n3DSOLID\n5\n4A\n330\n1F\n100\nAcDbEntity\n"
              "100\nAcDbModelerGeometry\n100\nAcDb3dSolid\n70\n1\n"
              "1\nabc\n310\n4142\n"
              "0\nENDSEC\n0\nEOF\n";
    stream.close();

    dx_data imported;
    dx_iface importer;
    const bool importOk = importer.fileImport(output.string(), &imported, false);
    std::filesystem::remove(output, ec);
    if (!importOk)
        return false;

    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr || entity->eType != DRW::E3DSOLID)
            continue;
        const auto* decoded = static_cast<const DRW_ModelerGeometry*>(entity);
        const bool chunksPreserved =
            decoded->m_rawBytes == std::vector<std::uint8_t>{'a', 'b', 'c', 0x41, 0x42}
            && decoded->m_dxfPayloadChunks.size() == 2
            && decoded->m_dxfPayloadChunks[0].m_groupCode == 1
            && decoded->m_dxfPayloadChunks[0].m_offset == 0
            && decoded->m_dxfPayloadChunks[0].m_length == 3
            && decoded->m_dxfPayloadChunks[1].m_groupCode == 310
            && decoded->m_dxfPayloadChunks[1].m_offset == 3
            && decoded->m_dxfPayloadChunks[1].m_length == 2;
        if (!chunksPreserved)
            return false;
        const std::filesystem::path rejectedOutput =
            std::filesystem::temp_directory_path()
            / "libdxfrw-modeler-mixed-carrier-reject.dxf";
        std::filesystem::remove(rejectedOutput, ec);
        dx_iface exporter;
        const bool exportOk = exporter.fileExport(rejectedOutput.string(),
            DRW::AC1024, false, &imported, false);
        std::filesystem::remove(rejectedOutput, ec);
        return !exportOk;
    }
    return false;
}

class LocalModelerGeometry final : public DRW_ModelerGeometry {
public:
    using DRW_ModelerGeometry::DRW_ModelerGeometry;
    using DRW_ModelerGeometry::parseDwg;
    using DRW_Entity::encodeDwgCommon;
    using DRW_Entity::encodeDwgEntHandle;

    void setDwgType(std::uint16_t type) { oType = type; }
};

bool patchModelerObjectSize(std::vector<std::uint8_t>& bytes,
                            std::uint64_t sizeFieldBit,
                            std::uint32_t objectSizeBits) {
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(bytes.size()) * 8u;
    if (sizeFieldBit > totalBits || totalBits - sizeFieldBit < 32u)
        return false;

    // RL fields use little-endian bytes whose bits are stored most-significant
    // bit first, including when the field begins at a non-byte boundary.
    for (std::uint32_t byteIndex = 0; byteIndex < 4; ++byteIndex) {
        const std::uint8_t rawByte = static_cast<std::uint8_t>(
            objectSizeBits >> (byteIndex * 8u));
        for (std::uint32_t bitIndex = 0; bitIndex < 8; ++bitIndex) {
            const std::uint64_t destinationBit = sizeFieldBit
                + byteIndex * 8u + bitIndex;
            const std::uint8_t mask = static_cast<std::uint8_t>(
                1u << (7u - static_cast<unsigned>(destinationBit & 7u)));
            const std::uint8_t value = static_cast<std::uint8_t>(
                (rawByte >> (7u - bitIndex)) & 1u);
            std::uint8_t& destination =
                bytes[static_cast<std::size_t>(destinationBit >> 3)];
            destination = static_cast<std::uint8_t>(
                (destination & static_cast<std::uint8_t>(~mask))
                | (value != 0 ? mask : 0));
        }
    }
    return true;
}

template<class T> class ObliqueCodecProbe final : public T {
public:
    using T::parseCode;
    using T::parseDwg;
    using T::encodeDwg;
    using T::encodeDwgCommon;
    using T::encodeDwgEntHandle;
    void prepare(int type) {
        this->oType = type;
        this->handle = 0x120;
        this->parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        this->layerH.ref = 0x12;
        this->basePoint = {1, 2, 3};
        this->secPoint = {1, 2, 3};
        this->height = 2.5;
        this->widthscale = 1.25;
        this->angle = 45;
        this->text = "OBLIQUE";
    }
};

class ObliqueStyleProbe final : public DRW_Textstyle {
public:
    using DRW_Textstyle::parseCode;
    using DRW_Textstyle::parseDwg;
};

class ObliqueShapeProbe final : public DRW_Shape {
public:
    using DRW_Shape::parseCode;
};

struct ObliqueLiteralFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits = 0;
    std::uint64_t obliqueBit = 0;
};

void putObliqueHandle(dwgBufferW& buffer, int code, std::uint32_t reference) {
    dwgHandle value;
    value.code = code;
    value.ref = reference;
    buffer.putHandle(value);
}

// ODA20.4.3–5 and20.4.56. The semantic bodies below are independently
// authored: no production text/STYLE encoder generates the input angle.
// R2007+ detached strings use the documented short-size footer, with a
// bounded, byte-aligned data portion and seven padding bits in its size.
bool finishObliqueLiteral(DRW::Version version, dwgBufferW& body,
                          dwgBufferW& strings, dwgBufferW& handles,
                          std::uint64_t sizeBit, ObliqueLiteralFrame& result) {
    if (version > DRW::AC1018) {
        body.alignToByte();
        body.putBytes(strings.data().data(), strings.size());
        for (int bit = 0; bit < 7; ++bit) body.putBit(0);
        body.putRawShort16(static_cast<std::uint16_t>(strings.size() * 8u + 7u));
        body.putBit(1);
    }
    const auto bodyBits = body.bitCount();
    if (version >= DRW::AC1024) {
        result.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
        result.bytes = body.data();
        result.bytes.insert(result.bytes.end(), handles.data().begin(), handles.data().end());
    } else {
        for (std::uint64_t index = 0; index < handles.bitCount(); ++index)
            body.putBit(static_cast<std::uint8_t>((handles.data()[index / 8u]
                >> (7u - (index & 7u))) & 1u));
        result.bytes = body.data();
    }
    if (version < DRW::AC1024
        && !patchModelerObjectSize(result.bytes, sizeBit,
                                  static_cast<std::uint32_t>(bodyBits)))
        return false;
    return body.isGood() && strings.isGood() && handles.isGood();
}

template<class T> bool makeObliqueTextLiteral(DRW::Version version, int type,
                                             double radians, bool omitted,
                                             ObliqueLiteralFrame& result) {
    ObliqueCodecProbe<T> source;
    source.prepare(type);
    dwgBufferW body, strings, handles;
    std::uint64_t sizeBit = 0;
    if (version < DRW::AC1015) {
        body.putObjType(version, static_cast<std::uint16_t>(type));
        putObliqueHandle(body, 0, source.handle);
        body.putBitShort(0); // no EED
        body.putBit(0); // no graphic
        sizeBit = body.bitCount(); body.putRawLong32(0);
        body.put2Bits(2); // fixed model space; no owner handle
        body.putBitLong(0); body.putBit(1); body.putBit(1); // reactors/bylayer/nolinks
        body.putBitShort(256); body.putBitDouble(1); body.putBitShort(0);
        putObliqueHandle(handles, 3, 0); // xdictionary
        putObliqueHandle(handles, 5, 0x12); // layer
    } else {
        if (!source.encodeDwgCommon(version, &body)
            || !source.encodeDwgEntHandle(version, &body, &handles)) return false;
        dwgBuffer prefix(body.data().data(), body.size());
        if (prefix.getObjType(version) != type) return false;
        sizeBit = prefix.getPosition() * 8u + prefix.getBitPos();
    }
    if (version >= DRW::AC1015) body.putRawChar8(omitted ? 0x04 : 0);
    if (version < DRW::AC1015) body.putBitDouble(3); else body.putRawDouble(3);
    body.putRawDouble(1); body.putRawDouble(2);
    if (version < DRW::AC1015) {
        body.putRawDouble(1); body.putRawDouble(2);
        body.put3BitDouble({0, 0, 1}); body.putBitDouble(0);
    } else {
        body.putDefaultDouble(1, 1); body.putDefaultDouble(2, 2);
        body.putExtrusion({0, 0, 1}, true); body.putThickness(0, true);
    }
    result.obliqueBit = body.bitCount();
    if (version < DRW::AC1015) {
        body.putBitDouble(radians); body.putBitDouble(M_PI / 4);
        body.putBitDouble(2.5); body.putBitDouble(1.25);
    } else {
        if (!omitted) body.putRawDouble(radians);
        body.putRawDouble(M_PI / 4); body.putRawDouble(2.5); body.putRawDouble(1.25);
    }
    dwgBufferW& text = version > DRW::AC1018 ? strings : body;
    text.putVariableText(version, "OBLIQUE");
    body.putBitShort(6); body.putBitShort(0); body.putBitShort(0);
    if (type != 1) {
        if (version >= DRW::AC1024) body.putRawChar8(0);
        if (version >= DRW::AC1032) body.putRawChar8(1);
        text.putVariableText(version, "TAG");
        body.putBitShort(0); body.putRawChar8(0);
        if (version >= DRW::AC1021) body.putBit(0);
        if (type == 3) text.putVariableText(version, "PROMPT");
    }
    putObliqueHandle(handles, 5, 0x13);
    return finishObliqueLiteral(version, body, strings, handles, sizeBit, result);
}

bool makeObliqueStyleLiteral(DRW::Version version, double radians,
                             ObliqueLiteralFrame& result, int styleFlags = 0) {
    dwgBufferW body, strings, handles;
    body.putObjType(version, 53);
    std::uint64_t sizeBit = 0;
    if (version >= DRW::AC1015 && version < DRW::AC1024) {
        sizeBit = body.bitCount(); body.putRawLong32(0);
    }
    putObliqueHandle(body, 0, 0x130);
    body.putBitShort(0);
    if (version < DRW::AC1015) { sizeBit = body.bitCount(); body.putRawLong32(0); }
    body.putBitLong(0);
    if (version > DRW::AC1015) body.putBit(1);
    if (version > DRW::AC1024) body.putBit(0);
    dwgBufferW& text = version > DRW::AC1018 ? strings : body;
    text.putVariableText(version, "OBLIQUE_STYLE");
    if (version > DRW::AC1018) body.putBitShort(0x40);
    else { body.putBit(0); body.putBitShort(0); body.putBit(0); }
    body.putBit(styleFlags == 1); body.putBit(styleFlags == 4); // shape, vertical
    body.putBitDouble(2.5); body.putBitDouble(1.25);
    result.obliqueBit = body.bitCount();
    body.putBitDouble(radians); body.putRawChar8(6); body.putBitDouble(3.5);
    text.putVariableText(version, "txt.shx"); text.putVariableText(version, "big.shx");
    putObliqueHandle(handles, 4, 3);
    if (version <= DRW::AC1015) putObliqueHandle(handles, 3, 0);
    putObliqueHandle(handles, 5, 0);
    return finishObliqueLiteral(version, body, strings, handles, sizeBit, result);
}

bool obliqueNear(double actual, double expected) {
    return std::abs(actual - expected) <= 4 * std::numeric_limits<double>::epsilon()
        * std::max(1.0, std::abs(expected));
}

template<class T> bool checkObliqueTextUnits(DRW::Version version, int type) {
    bool okay = true;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    for (double degrees : {-30.0, 0.0, 30.0}) {
        ObliqueLiteralFrame literal;
        if (!makeObliqueTextLiteral<T>(version, type, degrees / ARAD, false, literal)) return false;
        dwgBuffer buffer(literal.bytes.data(), literal.bytes.size(), &codec);
        ObliqueCodecProbe<T> parsed;
        const bool read = parsed.parseDwg(version, &buffer, literal.handleBits);
        okay = okay && read && obliqueNear(parsed.oblique, degrees)
            && obliqueNear(parsed.angle, 45) && parsed.height == 2.5
            && parsed.widthscale == 1.25 && parsed.basePoint.z == 3
            && parsed.extPoint.z == 1 && parsed.text == "OBLIQUE" && parsed.textgen == 6;
        if (!read) {
            std::cerr << "Oblique literal read failed version=" << version << " type=" << type << '\n';
            return false;
        }
        const ObliqueCodecProbe<T> copied(parsed);
        ObliqueCodecProbe<T> assigned; assigned = copied;
        okay = okay && assigned.oblique == parsed.oblique;
        std::array<std::uint8_t, 1> invalid{0};
        dwgBuffer bad(invalid.data(), invalid.size(), &codec);
        okay = !parsed.parseDwg(version, &bad, literal.handleBits) && parsed.oblique == 0 && okay;
        dwgBuffer retry(literal.bytes.data(), literal.bytes.size(), &codec);
        okay = parsed.parseDwg(version, &retry, literal.handleBits)
            && obliqueNear(parsed.oblique, degrees) && okay;
        if (version >= DRW::AC1015) {
            ObliqueCodecProbe<T> source;
            source.prepare(type); source.oblique = degrees;
            dwgBufferW body, strings, handles;
            if (!source.encodeDwg(version, &body, 0,
                    version > DRW::AC1018 ? &strings : nullptr, &handles)) return false;
            IndependentBitReader wire(body.data(), literal.obliqueBit);
            double angle = 0, rotation = 0;
            okay = wire.readRawDouble(angle) && wire.readRawDouble(rotation)
                && obliqueNear(angle, degrees / ARAD) && obliqueNear(rotation, M_PI / 4)
                && source.oblique == degrees && okay;
        }
    }
    if (version >= DRW::AC1015) {
        ObliqueLiteralFrame omitted;
        if (!makeObliqueTextLiteral<T>(version, type, M_PI / 6, true, omitted)) return false;
        dwgBuffer buffer(omitted.bytes.data(), omitted.bytes.size(), &codec);
        ObliqueCodecProbe<T> parsed;
        okay = parsed.parseDwg(version, &buffer, omitted.handleBits)
            && parsed.oblique == 0 && obliqueNear(parsed.angle, 45) && okay;
    }
    return okay;
}

bool checkObliqueStyleUnits(DRW::Version version, int styleFlags) {
    bool okay = true;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    for (double degrees : {-15.0, 0.0, 15.0}) {
        ObliqueLiteralFrame literal;
        if (!makeObliqueStyleLiteral(version, degrees / ARAD, literal, styleFlags)) return false;
        dwgBuffer buffer(literal.bytes.data(), literal.bytes.size(), &codec);
        ObliqueStyleProbe parsed;
        const bool read = parsed.parseDwg(version, &buffer, literal.handleBits);
        okay = read && obliqueNear(parsed.oblique, degrees) && parsed.font == "txt.shx"
            && parsed.bigFont == "big.shx" && parsed.height == 2.5 && parsed.width == 1.25
            && (parsed.flags & 5) == styleFlags && parsed.genFlag == 6 && parsed.lastHeight == 3.5 && okay;
        if (!read) {
            std::cerr << "Oblique STYLE literal read failed version=" << version << '\n';
            return false;
        }
        ObliqueStyleProbe copy(parsed), assigned; assigned = copy;
        okay = assigned.oblique == parsed.oblique && okay;
        parsed.reset();
        okay = parsed.oblique == 0 && okay;
        dwgBuffer retry(literal.bytes.data(), literal.bytes.size(), &codec);
        okay = parsed.parseDwg(version, &retry, literal.handleBits)
            && obliqueNear(parsed.oblique, degrees) && okay;
        if (version >= DRW::AC1015) {
            DRW_Textstyle source;
            source.name = "OBLIQUE_STYLE"; source.height = 2.5; source.width = 1.25;
            source.oblique = degrees; source.flags = styleFlags;
            dwgBufferW body, strings, handles, prefix;
            if (!source.encodeDwg(version, &body, &strings, &handles)) return false;
            if (version <= DRW::AC1018) prefix.putVariableText(version, source.name);
            if (version > DRW::AC1018) prefix.putBitShort(0);
            else { prefix.putBit(0); prefix.putBitShort(0); prefix.putBit(0); }
            IndependentBitReader bits(body.data(), prefix.bitCount());
            std::uint8_t shape = 0, vertical = 0;
            okay = bits.readBit(shape) && bits.readBit(vertical)
                && shape + 4 * vertical == styleFlags && okay;
            prefix.putBit(0); prefix.putBit(0);
            prefix.putBitDouble(2.5); prefix.putBitDouble(1.25);
            IndependentBitReader wire(body.data(), prefix.bitCount());
            double angle = 0;
            okay = wire.readBitDouble(angle) && obliqueNear(angle, degrees / ARAD)
                && source.oblique == degrees && okay;
        }
    }
    ObliqueLiteralFrame overflow;
    if (!makeObliqueStyleLiteral(version, std::numeric_limits<double>::max(), overflow))
        return false;
    dwgBuffer overflowBuffer(overflow.bytes.data(), overflow.bytes.size(), &codec);
    ObliqueStyleProbe rejected;
    okay = !rejected.parseDwg(version, &overflowBuffer, overflow.handleBits)
        && rejected.oblique == 0 && !overflowBuffer.isGood() && okay;
    return okay;
}

template<class T> bool parseObliqueDxfAngle(T& value, int code, double degrees) {
    std::ostringstream tags;
    tags << code << '\n' << degrees << '\n';
    std::istringstream input(tags.str());
    std::unique_ptr<dxfReader> reader = std::make_unique<dxfReaderAscii>(&input);
    int actualCode = 0;
    return reader->readRec(&actualCode) && actualCode == code
        && value.parseCode(actualCode, reader);
}

bool checkObliqueDxfPublicUnits() {
    ObliqueCodecProbe<DRW_Text> text;
    ObliqueCodecProbe<DRW_Attrib> attrib;
    ObliqueCodecProbe<DRW_Attdef> attdef;
    ObliqueStyleProbe style;
    ObliqueShapeProbe shape;
    return parseObliqueDxfAngle(text, 51, 30) && text.oblique == 30
        && parseObliqueDxfAngle(text, 50, 45) && text.angle == 45
        && parseObliqueDxfAngle(attrib, 51, -30) && attrib.oblique == -30
        && parseObliqueDxfAngle(attdef, 51, 30) && attdef.oblique == 30
        && parseObliqueDxfAngle(style, 50, 15) && style.oblique == 15
        && parseObliqueDxfAngle(shape, 50, 45) && obliqueNear(shape.m_rotation, M_PI / 4)
        && parseObliqueDxfAngle(shape, 51, 30) && obliqueNear(shape.m_oblique, M_PI / 6);
}

bool runObliqueUnitVectors() {
    bool okay = checkObliqueDxfPublicUnits();
    for (int flags : {0, 1, 4})
        okay = checkObliqueStyleUnits(DRW::AC1012, flags) && okay;
    for (DRW::Version version : {DRW::AC1014, DRW::AC1015, DRW::AC1018,
                                DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const bool text = checkObliqueTextUnits<DRW_Text>(version, 1);
        const bool attrib = checkObliqueTextUnits<DRW_Attrib>(version, 2);
        const bool attdef = checkObliqueTextUnits<DRW_Attdef>(version, 3);
        bool style = true;
        for (int flags : {0, 1, 4})
            style = checkObliqueStyleUnits(version, flags) && style;
        if (!text || !attrib || !attdef || !style)
            std::cerr << "Oblique units version " << version << " TEXT=" << text
                      << " ATTRIB=" << attrib << " ATTDEF=" << attdef << " STYLE=" << style << '\n';
        okay = text && attrib && attdef && style && okay;
    }
    return okay;
}

bool buildModelerVersionFrame(bool empty, std::uint16_t modelerVersion,
                              std::vector<std::uint8_t>& bytes) {
    constexpr DRW::Version version = DRW::AC1018;
    constexpr std::uint16_t modelerObjectType = 38; // §20.4.41 3DSOLID
    LocalModelerGeometry source(DRW::E3DSOLID);
    source.setDwgType(modelerObjectType);
    source.handle = 0x120u;

    dwgBufferW frame;
    if (!source.encodeDwgCommon(version, &frame))
        return false;

    frame.putBit(empty ? 1u : 0u);
    frame.putBit(0u); // unknown bit
    if (!empty) {
        frame.putBitShort(modelerVersion);
        if (modelerVersion == 1)
            frame.putBitLong(0); // zero-length SAT block terminator
        else if (modelerVersion == 2)
            frame.putRawChar8(0xA5u); // bounded opaque test payload byte
    }
    if (!frame.isGood() || frame.bitCount() >
            std::numeric_limits<std::uint32_t>::max())
        return false;
    const std::uint32_t objectSizeBits = frame.bitCount();

    dwgBuffer typeReader(frame.data().data(), frame.data().size());
    if (typeReader.getObjType(version) != modelerObjectType)
        return false;
    const std::uint64_t sizeFieldBit = typeReader.getPosition() * 8u
        + typeReader.getBitPos();

    if (!source.encodeDwgEntHandle(version, &frame)
        || !frame.isGood())
        return false;
    bytes = frame.data();
    return patchModelerObjectSize(bytes, sizeFieldBit, objectSizeBits);
}

bool buildModelerSatV1Frame(
    DRW::Version version,
    const std::vector<std::vector<std::uint8_t>>& blocks,
    const std::vector<std::uint32_t>& declaredSizes,
    bool includeTerminator, std::vector<std::uint8_t>& bytes) {
    constexpr std::uint16_t modelerObjectType = 38; // §20.4.41 3DSOLID
    if (blocks.size() != declaredSizes.size())
        return false;
    LocalModelerGeometry source(DRW::E3DSOLID);
    source.setDwgType(modelerObjectType);
    source.handle = 0x120u;

    dwgBufferW frame;
    if (!source.encodeDwgCommon(version, &frame))
        return false;
    frame.putBit(0); // non-empty ACIS body
    frame.putBit(1); // opaque ODA “unknown” bit, also present in Cone.dwg
    frame.putBitShort(1);
    for (std::size_t block = 0; block < blocks.size(); ++block) {
        if (declaredSizes[block] >
            static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
            return false;
        frame.putBitLong(static_cast<std::int32_t>(declaredSizes[block]));
        for (std::uint8_t value : blocks[block]) {
            // ODA §20.4.41 SAT v1 character transform: preserve values at or
            // below space; printable characters above space use 0x9F - byte.
            const std::uint8_t encoded = value > 0x20u && value <= 0x7Eu
                ? static_cast<std::uint8_t>(0x9Fu - value) : value;
            frame.putRawChar8(encoded);
        }
    }
    if (includeTerminator)
        frame.putBitLong(0);
    frame.putBit(0); // no DWG wireframe block in this generated control
    frame.putBit(1); // empty wireframe-side ACIS body
    if (!frame.isGood() || frame.bitCount() >
            std::numeric_limits<std::uint32_t>::max())
        return false;
    const std::uint32_t objectSizeBits = frame.bitCount();

    dwgBuffer typeReader(frame.data().data(), frame.data().size());
    if (typeReader.getObjType(version) != modelerObjectType)
        return false;
    const std::uint64_t sizeFieldBit = typeReader.getPosition() * 8u
        + typeReader.getBitPos();
    if (!source.encodeDwgEntHandle(version, &frame) || !frame.isGood())
        return false;
    bytes = frame.data();
    return patchModelerObjectSize(bytes, sizeFieldBit, objectSizeBits);
}

bool runModelerDwgSatV1Extraction() {
    const auto failStage = [](const char *stage) {
        std::cerr << "SAT v1 extraction check failed: " << stage << '\n';
        return false;
    };
    // Keep the product header within one DXF value. Long generated body
    // records use whitespace-delimited tokens and exercise continuation.
    const std::string prefix =
        "400 27 1 0\n11 Scheme AIDE 11 ACIS 4.0 NT 24 Mon Apr 12 13:59:03 1998\n"
        "ACIS SAT\tCONTROL ^X";
    std::vector<std::uint8_t> satText(prefix.begin(), prefix.end());
    satText.insert(satText.end(), 140u, static_cast<std::uint8_t>('Z'));
    satText.push_back(' ');
    satText.insert(satText.end(), 140u, static_cast<std::uint8_t>('Z'));
    satText.push_back('\n');
    // Leave a token boundary after 254 bytes; plaintext 'A' becomes the
    // indivisible two-byte DXF caret escape in the continuation.
    satText.insert(satText.end(), 253u, static_cast<std::uint8_t>('Z'));
    satText.push_back(' ');
    satText.push_back('A');
    satText.push_back('Z');
    satText.push_back('\n');
    const std::vector<std::vector<std::uint8_t>> blocks{
        std::vector<std::uint8_t>(satText.begin(), satText.begin() + 11),
        std::vector<std::uint8_t>(satText.begin() + 11, satText.end())};
    const std::vector<std::uint32_t> declaredSizes{
        static_cast<std::uint32_t>(blocks[0].size()),
        static_cast<std::uint32_t>(blocks[1].size())};
    std::vector<std::uint8_t> frame;
    if (!buildModelerSatV1Frame(DRW::AC1015, blocks, declaredSizes, true,
                                frame))
        return failStage("build AC1015 frame");

    dwgBuffer buffer(frame.data(), frame.size());
    LocalModelerGeometry parsed(DRW::E3DSOLID);
    if (!parsed.parseDwg(DRW::AC1015, &buffer) || !buffer.isGood()
        || parsed.handle != 0x120u || parsed.m_modelerVersion != 1
        || !parsed.m_modelerDataUnknownBit
        || parsed.m_dwgSourceVersion != DRW::AC1015
        || parsed.m_dwgAcisPayload.size() != satText.size()
        || parsed.m_payloadRanges.size() != 2)
        return failStage("parse/qualify AC1015 SAT blocks");
    if (parsed.m_objectSize != frame.size())
        return failStage("complete DWG frame boundary");

    // ODA §20.4.41 gives the same modeler-version-1 block framing for
    // AC1018. This generated peer control keeps the R2004 case bounded and
    // proves extraction without claiming physical-source semantics.
    std::vector<std::uint8_t> ac1018Frame;
    if (!buildModelerSatV1Frame(DRW::AC1018, blocks, declaredSizes, true,
                                ac1018Frame))
        return failStage("build AC1018 frame");
    dwgBuffer ac1018Buffer(ac1018Frame.data(), ac1018Frame.size());
    LocalModelerGeometry ac1018Parsed(DRW::E3DSOLID);
    if (!ac1018Parsed.parseDwg(DRW::AC1018, &ac1018Buffer)
        || !ac1018Buffer.isGood()
        || ac1018Parsed.handle != 0x120u
        || ac1018Parsed.m_modelerVersion != 1
        || !ac1018Parsed.m_modelerDataUnknownBit
        || ac1018Parsed.m_dwgSourceVersion != DRW::AC1018
        || ac1018Parsed.m_dwgAcisPayload.size() != satText.size()
        || ac1018Parsed.m_payloadRanges.size() != 2
        || ac1018Parsed.m_objectSize != ac1018Frame.size())
        return failStage("parse/qualify AC1018 SAT blocks");
    std::vector<std::uint8_t> ac1018ExpectedPayload = satText;
    for (std::uint8_t& value : ac1018ExpectedPayload) {
        if (value == '\t')
            value = ' ';
    }
    if (ac1018Parsed.m_dwgAcisPayload != ac1018ExpectedPayload)
        return failStage("AC1018 de-obfuscated payload bytes");
    std::size_t ac1018RangedBytes = 0;
    for (const DRW_ModelerPayloadRange& range : ac1018Parsed.m_payloadRanges) {
        if (range.m_kind != DRW_ModelerPayloadRange::Kind::Sat
            || range.m_section != DRW_ModelerPayloadRange::Section::Body
            || range.m_consistency !=
                DRW_ModelerPayloadRange::Consistency::Exact
            || range.m_confidence !=
                DRW_ModelerPayloadRange::Confidence::DeclaredSize
            || range.m_declaredByteSize != range.m_length)
            return failStage("AC1018 payload range semantics");
        ac1018RangedBytes += range.m_length;
    }
    if (ac1018RangedBytes != ac1018ExpectedPayload.size()
        || ac1018Parsed.decodeWireframe()
        || !ac1018Parsed.m_wireframe.empty())
        return failStage("AC1018 range coverage or SAT/SAB separation");

    // dwgReader attaches this complete frame after entity parsing so the
    // adapter can preserve it for raw replay while the DXF writer uses only
    // the separately-qualified SAT payload.
    parsed.m_rawBytes = frame;
    std::vector<std::uint8_t> expectedPayload = satText;
    for (std::uint8_t& value : expectedPayload) {
        if (value == '\t')
            value = ' ';
    }
    if (parsed.m_dwgAcisPayload != expectedPayload)
        return failStage("de-obfuscated payload bytes");
    std::vector<std::uint8_t> expectedDxfPayload = expectedPayload;
    for (std::uint8_t& value : expectedDxfPayload) {
        if (value > 0x20u && value <= 0x7Eu)
            value = static_cast<std::uint8_t>(0x9Fu - value);
    }
    std::size_t rangedBytes = 0;
    for (const DRW_ModelerPayloadRange& range : parsed.m_payloadRanges) {
        if (range.m_kind != DRW_ModelerPayloadRange::Kind::Sat
            || range.m_section != DRW_ModelerPayloadRange::Section::Body
            || range.m_consistency !=
                DRW_ModelerPayloadRange::Consistency::Exact
            || range.m_confidence !=
                DRW_ModelerPayloadRange::Confidence::DeclaredSize
            || range.m_declaredByteSize != range.m_length)
            return failStage("payload range semantics");
        rangedBytes += range.m_length;
    }
    if (rangedBytes != expectedPayload.size() || parsed.decodeWireframe()
        || !parsed.m_wireframe.empty())
        return failStage("range coverage or SAT/SAB decoder separation");

    // The newly extracted SAT1 payload is emitted only in the exact source
    // revision's text-carrier lane, then re-read through the public DXF path.
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-ac1015-satv1.dxf";
    const std::filesystem::path rejectedOutput =
        std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-ac1015-satv1-wrong-source.dxf";
    const std::filesystem::path reexportOutput =
        std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-ac1015-satv1-reexport.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(rejectedOutput, ec);
    std::filesystem::remove(reexportOutput, ec);
    dx_data source;
    source.mBlock->ent.push_back(new DRW_ModelerGeometry(parsed));
    dx_iface exporter;
    const bool exportOk = exporter.fileExport(output.string(), DRW::AC1015,
                                               false, &source, false);
    if (!exportOk) {
        std::filesystem::remove(output, ec);
        return failStage("export AC1015 SAT text carrier");
    }
    dx_data imported;
    dx_iface importer;
    const bool importOk = importer.fileImport(output.string(), &imported, false);
    bool found = false;
    if (importOk) {
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::E3DSOLID)
                continue;
            const auto* decoded =
                static_cast<const DRW_ModelerGeometry*>(entity);
            std::size_t textBytes = 0;
            bool validChunks = !decoded->m_dxfPayloadChunks.empty();
            for (const DRW_ModelerPayloadChunk& chunk :
                 decoded->m_dxfPayloadChunks) {
                if (chunk.m_groupCode == 1 && textBytes != 0) {
                    validChunks = validChunks
                        && textBytes < decoded->m_rawBytes.size()
                        && decoded->m_rawBytes[textBytes] == '\n';
                    ++textBytes;
                }
                validChunks = validChunks
                    && (chunk.m_groupCode == 1 || chunk.m_groupCode == 3)
                    && chunk.m_offset == textBytes
                    && chunk.m_offset <= decoded->m_rawBytes.size()
                    && chunk.m_length
                        <= decoded->m_rawBytes.size() - chunk.m_offset;
                textBytes += chunk.m_length;
            }
            found = validChunks && textBytes + 1 == expectedDxfPayload.size()
                && decoded->m_rawBytes.back() == '\n'
                && decoded->m_rawBytes == expectedDxfPayload
                && decoded->m_modelerVersion == 1
                && decoded->m_dwgAcisPayload.empty()
                && decoded->m_dwgSourceVersion == DRW::UNKNOWNV;
            break;
        }
    }
    if (!found) {
        std::cerr << "SAT v1 readback: import=" << importOk
                  << " entities=" << imported.mBlock->ent.size()
                  << " file=" << output.string() << '\n';
        return failStage("DXF public readback semantics");
    }

    // Re-exporting an imported DXF must preserve group-1 SAT line starts,
    // group-3 continuations, and the caret escape rather than flattening them.
    dx_iface reExporter;
    if (!reExporter.fileExport(reexportOutput.string(), DRW::AC1015, false,
                               &imported, false))
        return failStage("re-export grouped SAT DXF carrier");
    dx_data reimported;
    dx_iface reimporter;
    if (!reimporter.fileImport(reexportOutput.string(), &reimported, false))
        return failStage("re-import grouped SAT DXF carrier");
    bool reimportedPayloadMatches = false;
    for (const DRW_Entity* entity : reimported.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
            const auto* decoded =
                static_cast<const DRW_ModelerGeometry*>(entity);
            reimportedPayloadMatches = decoded->m_rawBytes == expectedDxfPayload
                && decoded->m_dxfPayloadChunks.size() == 6
                && decoded->m_dxfPayloadChunks[0].m_groupCode == 1
                && decoded->m_dxfPayloadChunks[1].m_groupCode == 1
                && decoded->m_dxfPayloadChunks[2].m_groupCode == 1
                && decoded->m_dxfPayloadChunks[3].m_groupCode == 3
                && decoded->m_dxfPayloadChunks[4].m_groupCode == 1
                && decoded->m_dxfPayloadChunks[5].m_groupCode == 3
                && decoded->m_dxfPayloadChunks[4].m_length == 254u
                && decoded->m_dxfPayloadChunks[5].m_length == 2u;
            break;
        }
    }
    if (!reimportedPayloadMatches)
        return failStage("re-export/readback SAT text semantics");
    std::filesystem::remove(output, ec);
    std::filesystem::remove(reexportOutput, ec);

    // AC1018 now uses the same source-revision SAT-v1 carrier contract in
    // DXF. Exercise both text encodings and a fresh public readback.
    ac1018Parsed.m_rawBytes = ac1018Frame;
    for (bool binary : {false, true}) {
        const std::filesystem::path ac1018Output =
            std::filesystem::temp_directory_path()
            / (binary ? "libdxfrw-modeler-ac1018-satv1-binary.dxf"
                      : "libdxfrw-modeler-ac1018-satv1-ascii.dxf");
        std::filesystem::remove(ac1018Output, ec);
        dx_data ac1018Source;
        ac1018Source.mBlock->ent.push_back(
            new DRW_ModelerGeometry(ac1018Parsed));
        dx_iface ac1018Exporter;
        if (!ac1018Exporter.fileExport(ac1018Output.string(), DRW::AC1018,
                                       binary, &ac1018Source, false))
            return failStage("export AC1018 SAT-v1 DXF carrier");
        dx_data ac1018Imported;
        dx_iface ac1018Importer;
        if (!ac1018Importer.fileImport(ac1018Output.string(),
                                       &ac1018Imported, false))
            return failStage("import AC1018 SAT-v1 DXF carrier");
        bool ac1018ReadbackMatches = false;
        for (const DRW_Entity* entity : ac1018Imported.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::E3DSOLID)
                continue;
            const auto* decoded =
                static_cast<const DRW_ModelerGeometry*>(entity);
            ac1018ReadbackMatches = decoded->m_rawBytes == expectedDxfPayload
                && decoded->m_dxfPayloadChunks.size() >= 2u
                && decoded->m_modelerVersion == 1
                && decoded->m_dwgAcisPayload.empty()
                && decoded->m_dwgSourceVersion == DRW::UNKNOWNV;
            break;
        }
        std::filesystem::remove(ac1018Output, ec);
        if (!ac1018ReadbackMatches)
            return failStage("AC1018 ASCII/Binary typed SAT readback");
    }

    const std::filesystem::path crossVersionOutput =
        std::filesystem::temp_directory_path()
        / "libdxfrw-modeler-ac1018-satv1-cross-version-refusal.dxf";
    std::filesystem::remove(crossVersionOutput, ec);
    dx_data ac1018CrossVersionSource;
    ac1018CrossVersionSource.mBlock->ent.push_back(
        new DRW_ModelerGeometry(ac1018Parsed));
    dx_iface ac1018CrossVersionExporter;
    const bool ac1018CrossVersionRefused =
        !ac1018CrossVersionExporter.fileExport(
            crossVersionOutput.string(), DRW::AC1015, false,
            &ac1018CrossVersionSource, false)
        && !std::filesystem::exists(crossVersionOutput);
    std::filesystem::remove(crossVersionOutput, ec);
    if (!ac1018CrossVersionRefused)
        return failStage("reject AC1018 SAT-v1 cross-version output");

    DRW_ModelerGeometry mismatched(parsed);
    mismatched.m_dwgSourceVersion = DRW::AC1018;
    dx_data rejectedSource;
    rejectedSource.mBlock->ent.push_back(
        new DRW_ModelerGeometry(mismatched));
    dx_iface rejectedExporter;
    const bool rejected = !rejectedExporter.fileExport(
        rejectedOutput.string(), DRW::AC1015, false, &rejectedSource, false);
    const bool noPartialOutput = !std::filesystem::exists(rejectedOutput);
    std::filesystem::remove(rejectedOutput, ec);
    if (!rejected || !noPartialOutput)
        return failStage("reject source-version mismatch atomically");

    // Incomplete SAT-v1 block sequences stay opaque in both admitted layouts.
    for (DRW::Version version : {DRW::AC1015, DRW::AC1018}) {
        if (!buildModelerSatV1Frame(version, blocks, declaredSizes, false,
                                    frame))
            return failStage("build unterminated SAT v1 frame");
        dwgBuffer incompleteBuffer(frame.data(), frame.size());
        LocalModelerGeometry incomplete(DRW::E3DSOLID);
        if (!incomplete.parseDwg(version, &incompleteBuffer)
            || !incompleteBuffer.isGood()
            || !incomplete.m_dwgAcisPayload.empty()
            || !incomplete.m_payloadRanges.empty()
            || incomplete.m_dwgSourceVersion != DRW::UNKNOWNV)
            return failStage("keep unterminated carrier opaque");
    }
    return true;
}

bool buildModelerInlineSabFrame(DRW::Version version,
                                const std::vector<std::uint8_t>& payload,
                                std::vector<std::uint8_t>& bytes,
                                std::uint32_t& handleBitSize,
                                std::uint64_t* payloadStartBit = nullptr,
                                std::uint64_t* bodyEndBit = nullptr,
                                const std::vector<std::uint8_t>* history = nullptr) {
    constexpr std::uint16_t modelerObjectType = 38; // §20.4.41 3DSOLID
    LocalModelerGeometry source(DRW::E3DSOLID);
    source.setDwgType(modelerObjectType);
    source.handle = 0x120u;

    dwgBufferW body;
    dwgBufferW handles;
    if (!source.encodeDwgCommon(version, &body))
        return false;
    body.putBit(0); // non-empty ACIS body
    body.putBit(0); // modeler data unknown bit
    body.putBitShort(2);
    if (payloadStartBit != nullptr)
        *payloadStartBit = body.bitCount();
    body.putBytes(payload.data(), payload.size());
    if (version == DRW::AC1018) {
        // ODA §20.4.41 R2004 tail: one generated wireframe point and one
        // silhouette with distinct values, followed by the empty secondary
        // ACIS bit. None of these bytes belongs to the preceding SAB.
        body.putBit(1); // wireframe data present
        body.putBit(1); // wireframe point present
        body.put3BitDouble({1.25, -2.5, 3.75});
        body.putBitLong(0); // num isolines
        body.putBit(0); // isolines absent
        body.putBitLong(0); // num wires
        body.putBitLong(1); // num silhouettes
        body.putBitLong(7); // viewport id
        body.put3BitDouble({11.0, 12.0, 13.0}); // viewport target
        body.put3BitDouble({0.0, 0.0, 1.0}); // direction from target
        body.put3BitDouble({0.0, 1.0, 0.0}); // up direction
        body.putBit(1); // perspective
        body.putBitLong(0); // silhouette num wires
        body.putBit(1); // secondary ACIS body empty
    } else {
        body.putBit(0); // empty R2007+ string stream
        body.alignToByte();
    }
    if (!body.isGood())
        return false;
    if (bodyEndBit != nullptr)
        *bodyEndBit = body.bitCount();

    if (version == DRW::AC1018 || version == DRW::AC1021) {
        if (body.bitCount() > std::numeric_limits<std::uint32_t>::max())
            return false;
        const std::uint32_t objectSizeBits =
            static_cast<std::uint32_t>(body.bitCount());
        dwgBuffer typeReader(body.data().data(), body.data().size());
        if (typeReader.getObjType(version) != modelerObjectType)
            return false;
        const std::uint64_t sizeFieldBit = typeReader.getPosition() * 8u
            + typeReader.getBitPos();
        // R2004/R2007 carry object-data size in the common prefix and append
        // handles in the same frame (R2010 splits them out).
        if (!source.encodeDwgEntHandle(version, &body)
            || !body.isGood())
            return false;
        if (history != nullptr && version == DRW::AC1021) {
            for (const auto byte : *history)
                body.putRawChar8(byte);
        }
        if (version == DRW::AC1018)
            body.putRawChar8(0xD7u); // following-record sentinel
        if (!body.isGood())
            return false;
        bytes = body.data();
        handleBitSize = 0;
        return patchModelerObjectSize(bytes, sizeFieldBit, objectSizeBits);
    }

    if (version != DRW::AC1024
        || !source.encodeDwgEntHandle(version, &body, &handles)
        || !body.isGood() || !handles.isGood()
        || body.size() > std::numeric_limits<std::uint32_t>::max() / 8u
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;

    handleBitSize = static_cast<std::uint32_t>(handles.size() * 8u);
    bytes = body.data();
    bytes.insert(bytes.end(), handles.data().begin(), handles.data().end());
    return true;
}

bool runModelerAc1021HistoryWidth() {
    const std::vector<std::uint8_t> payload{0xa5u};
    const std::vector<std::uint8_t> good{0x35u, 0u, 0u, 0u, 0xcau, 0xfeu};
    std::vector<std::uint8_t> goodFrame;
    std::uint32_t handleBits = 0;
    if (!buildModelerInlineSabFrame(DRW::AC1021, payload, goodFrame,
                                    handleBits, nullptr, nullptr, &good))
        return false;
    LocalModelerGeometry parsed(DRW::E3DSOLID);
    for (const auto& token : {std::vector<std::uint8_t>{0x35u, 1u, 0u, 0u, 0xcau, 0xfeu},
                              std::vector<std::uint8_t>{0x35u, 1u, 0u, 0u, 0u, 0u},
                              good, std::vector<std::uint8_t>{0x30u}}) {
        std::vector<std::uint8_t> frame;
        if (!buildModelerInlineSabFrame(DRW::AC1021, payload, frame,
                                        handleBits, nullptr, nullptr, &token))
            return false;
        dwgBuffer buffer(frame.data(), frame.size());
        const bool expected = token.size() == 1u || token[1] == 0u;
        const bool read = parsed.parseDwg(DRW::AC1021, &buffer, handleBits);
        const std::uint32_t reference = token.size() == 1u ? 0u : 0xcafeu;
        if (read != expected || (!read && (buffer.isGood() || parsed.m_historyHandle != 0u))
            || (read && (!parsed.m_hasDwgHistoryHandleField
                         || parsed.m_historyHandle != reference
                         || parsed.m_dwgHistoryHandleField.ref64 != reference)))
            return false;
        dwgBuffer retry(goodFrame.data(), goodFrame.size());
        if (!parsed.parseDwg(DRW::AC1021, &retry, 0u)
            || parsed.m_historyHandle != 0xcafeu)
            return false;
    }
    return true;
}

bool runModelerAc1021RelativeHistory() {
    const std::vector<std::uint8_t> payload{0xa5u};
    const std::vector<std::uint8_t> good{0x35u, 0u, 0u, 0u, 0xcau, 0xfeu};
    std::vector<std::uint8_t> goodFrame;
    std::uint32_t handleBits = 0;
    if (!buildModelerInlineSabFrame(DRW::AC1021, payload, goodFrame,
                                    handleBits, nullptr, nullptr, &good))
        return false;
    LocalModelerGeometry parsed(DRW::E3DSOLID);
    const std::vector<std::vector<std::uint8_t>> rejected{
        {0x55u}, // truncated absolute H payload
        {0x60u}, {0x80u}, {0xa0u}, {0xa1u, 1u}, {0xc0u}, {0xc1u, 1u},
        {0xe0u}, {0x61u, 0u}, {0x81u, 0u}};
    for (const auto& token : rejected) {
        std::vector<std::uint8_t> frame;
        if (!buildModelerInlineSabFrame(DRW::AC1021, payload, frame,
                                        handleBits, nullptr, nullptr, &token))
            return false;
        parsed.m_historyHandle = 123u;
        parsed.m_hasDwgHistoryHandleField = true;
        dwgBuffer buffer(frame.data(), frame.size());
        if (parsed.parseDwg(DRW::AC1021, &buffer, handleBits)
            || buffer.isGood() || parsed.m_historyHandle != 0u
            || parsed.m_hasDwgHistoryHandleField
            || parsed.m_dwgHistoryHandleFieldSpan.m_parseComplete
            || parsed.m_dwgHistoryHandleFieldSpan.m_bitSize != 0u)
            return false;
        dwgBuffer retry(goodFrame.data(), goodFrame.size());
        if (!parsed.parseDwg(DRW::AC1021, &retry, 0u)
            || parsed.m_historyHandle != 0xcafeu)
            return false;
    }
    for (const auto& token : {std::vector<std::uint8_t>{0x00u},
                               std::vector<std::uint8_t>{0x30u}, good}) {
        std::vector<std::uint8_t> frame;
        if (!buildModelerInlineSabFrame(DRW::AC1021, payload, frame,
                                        handleBits, nullptr, nullptr, &token))
            return false;
        dwgBuffer buffer(frame.data(), frame.size());
        if (!parsed.parseDwg(DRW::AC1021, &buffer, handleBits)
            || !parsed.m_hasDwgHistoryHandleField
            || parsed.m_historyHandle != (token == good ? 0xcafeu : 0u))
            return false;
    }
    return true;
}

bool buildModelerExternalSabFrame(std::uint16_t entityModelerVersion,
                                  bool hasDataStorage,
                                  std::vector<std::uint8_t>& bytes,
                                  std::uint32_t& handleBitSize,
                                  std::uint32_t handle = 0x120u,
                                  std::uint32_t parentHandle = DRW::NoHandle,
                                  DRW::Version version = DRW::AC1027,
                                  DRW::ETYPE entityType = DRW::E3DSOLID,
                                  std::uint32_t layerHandle = 0u) {
    if ((version != DRW::AC1027 && version != DRW::AC1032)
        || (entityType != DRW::REGION && entityType != DRW::E3DSOLID)) return false;
    // ODA 5.4.1 20.4.41 groups REGION/3DSOLID/BODY under one modeler layout.
    // Use the existing dispatcher enum, not a newly guessed class ordinal.
    const std::uint16_t modelerObjectType = entityType == DRW::REGION
        ? dwgType::REGION : dwgType::SOLID3D;
    LocalModelerGeometry source(entityType);
    source.setDwgType(modelerObjectType);
    source.handle = handle;
    source.parentHandle = parentHandle;
    source.setDwgLayerHandle(layerHandle);
    source.setHasDataStorageBinaryData(hasDataStorage);

    dwgBufferW body;
    dwgBufferW handles;
    if (!source.encodeDwgCommon(version, &body))
        return false;
    body.putBit(0); // nonempty ACIS body
    body.putBit(1); // modeler-data unknown bit
    body.putBitShort(entityModelerVersion);
    body.putBit(0); // empty R2007+ string stream
    body.alignToByte();
    if (!body.isGood() || !source.encodeDwgEntHandle(version, &body, &handles)
        || !body.isGood() || !handles.isGood()
        || body.size() > std::numeric_limits<std::uint32_t>::max() / 8u
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;

    handleBitSize = static_cast<std::uint32_t>(handles.size() * 8u);
    bytes = body.data();
    bytes.insert(bytes.end(), handles.data().begin(), handles.data().end());
    return true;
}

// Extend the existing threshold/page fixture with complete schema and search
// segments. These bytes are authored locally, not copied from a producer file.
// ODA 5.4.1 24.2.1, 24.2.2.1/.5/.6/.7 define the segment/index/value fields.
std::vector<std::uint8_t> makeLocalSchemaCarrierAcDsBytes(
    const std::vector<std::uint8_t>& thumbnail,
    const std::vector<std::uint8_t>& payload) {
    const bool paged = payload.size() > DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE;
    auto bytes = paged
        ? makeLocalDataStorageThresholdBlobVector(thumbnail, payload).bytes
        : makeLocalDataStorageRecordsAcDsBytes(
            {{0x700u, 0u, thumbnail}, {0x708u, 1u, payload}}, {1u, 0u}, true);
    if (bytes.empty()) return {};
    const unsigned oldCount = paged ? 5u : 3u;
    const unsigned newCount = oldCount + 3u;
    const std::size_t indexSize = (48u + newCount * 12u + 63u) & ~std::size_t{63u};
    const std::size_t growth = indexSize - 128u;
    // Only the eight-segment paged carrier needs a larger segment index.
    bytes.insert(bytes.begin() + 192u, growth, 0u);
    const auto readU64 = [&](std::size_t at) {
        std::uint64_t value = 0u;
        for (unsigned n = 0; n != 8u; ++n) value |= std::uint64_t(bytes.at(at + n)) << (8u * n);
        return value;
    };
    const auto put = [&](std::size_t at, std::uint64_t value, unsigned width = 4u) {
        for (unsigned n = 0; n != width; ++n) bytes.at(at + n) = static_cast<std::uint8_t>(value >> (8u * n));
    };
    const auto append = [](std::vector<std::uint8_t>& out, std::uint64_t value, unsigned width = 4u) {
        for (unsigned n = 0; n != width; ++n) out.push_back(static_cast<std::uint8_t>(value >> (8u * n)));
    };
    put(64u + 16u, indexSize);
    put(64u + 48u + 8u, indexSize);
    for (unsigned n = 1u; n != oldCount; ++n) {
        const auto at = 64u + 48u + n * 12u;
        put(at, readU64(at) + growth, 8u);
    }
    put(32u, newCount); put(36u, oldCount); put(44u, oldCount + 2u);
    put(8u, 2u); put(12u, 2u); // ODA 24.1's authored header profile.
    if (paged) {
        for (unsigned n : {3u, 4u}) put(static_cast<std::size_t>(readU64(64u + 48u + n * 12u)) + 12u, 1u);
        // The reversed data-index order is inherited: blob first, thumbnail second.
        put(256u + 56u + 12u + 8u, 0u);
        put(384u + 68u + 8u, 0x708u, 8u);
    }
    const auto profile = makeLocalDataStorageSection(0x708u, payload);
    std::vector<std::uint8_t> schemas, schemaIndex, search;
    std::vector<std::uint32_t> offsets;
    for (const auto& schema : profile.schemas) {
        offsets.push_back(static_cast<std::uint32_t>(schemas.size()));
        append(schemas, schema.indexes.size(), 2u);
        for (auto index : schema.indexes) append(schemas, index, 8u);
        append(schemas, schema.properties.size(), 2u);
        for (const auto& property : schema.properties) {
            append(schemas, property.flags); append(schemas, property.nameIndex);
            if (!(property.flags & 2u)) {
                append(schemas, property.type);
                if (property.type == 14u) append(schemas, property.customTypeSize);
            }
            if (property.flags == 1u) append(schemas, property.unknown1);
            if (property.flags == 8u) append(schemas, property.unknown2);
            append(schemas, property.valueCount, 2u);
            for (const auto& value : property.values) schemas.insert(schemas.end(), value.begin(), value.end());
        }
    }
    const auto namesRelative = (48u + schemas.size() + 15u) & ~std::size_t{15u};
    schemas.resize(namesRelative - 48u, 0u);
    append(schemas, profile.schemaPropertyNames.size());
    for (const auto& name : profile.schemaPropertyNames) {
        schemas.insert(schemas.end(), name.begin(), name.end()); schemas.push_back(0u);
    }
    append(schemaIndex, 0u); append(schemaIndex, 0u);
    append(schemaIndex, 0xaf10cu, 8u); append(schemaIndex, offsets.size()); append(schemaIndex, 0u);
    for (std::size_t n = 0; n != offsets.size(); ++n) {
        append(schemaIndex, oldCount + 1u); append(schemaIndex, offsets[n]); append(schemaIndex, n);
    }
    // Include the search joins required by the format, not just data/schema
    // tables that this reader can traverse without a search implementation.
    append(search, 6u);
    for (unsigned n = 0; n != 6u; ++n) {
        append(search, n); append(search, n < 2u ? 1u : 0u, 8u);
        if (n < 2u) append(search, 0u, 8u);
        append(search, n < 2u ? 1u : 0u);
        if (n < 2u) {
            append(search, 0u); append(search, 1u);
            append(search, n ? 0x708u : 0x700u, 8u);
            append(search, 1u, 8u); append(search, 0u, 8u);
        }
    }
    const std::array<std::pair<const char*, const std::vector<std::uint8_t>*>, 3> extra{{
        {"schidx", &schemaIndex}, {"schdat", &schemas}, {"search", &search}}};
    for (unsigned n = 0; n != extra.size(); ++n) {
        const auto at = bytes.size(), size = (48u + extra[n].second->size() + 63u) & ~std::size_t{63u};
        bytes.resize(at + size, 0x70u);
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + 48u), 0u);
        put(at, DRW_DataStorageConst::SEGMENT_SIGNATURE, 2u);
        std::copy_n(extra[n].first, 6u, bytes.begin() + static_cast<std::ptrdiff_t>(at + 2u));
        put(at + 8u, oldCount + n); put(at + 16u, size); put(at + 24u, 1u);
        if (n == 1u) put(at + 32u, namesRelative / 16u);
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(at + 40u), bytes.begin() + static_cast<std::ptrdiff_t>(at + 48u), 0x55u);
        std::copy(extra[n].second->begin(), extra[n].second->end(), bytes.begin() + static_cast<std::ptrdiff_t>(at + 48u));
        put(64u + 48u + (oldCount + n) * 12u, at, 8u);
        put(64u + 48u + (oldCount + n) * 12u + 8u, size);
    }
    // Unlike the decoder's boundary/fuzz fixture, author the unused segment
    // tails with the specification's 0x70 padding (24.2), not zero fill.
    const std::array<std::size_t, 5> used{{48u + newCount * 12u, 48u + 8u + 2u * 12u,
        96u + 4u + thumbnail.size() + 4u + (paged
            ? DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
                + 2u * DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE : payload.size()),
        48u + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE + 0x20000u,
        48u + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE + (paged ? payload.size() - 0x20000u : 0u)}};
    for (unsigned n = 0; n != oldCount; ++n) {
        const auto entry = 64u + 48u + n * 12u;
        const auto at = static_cast<std::size_t>(readU64(entry));
        const auto size = static_cast<std::uint32_t>(readU64(entry + 8u));
        if (used[n] > size) return {};
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(at + used[n]),
                  bytes.begin() + static_cast<std::ptrdiff_t>(at + size), 0x70u);
    }
    put(52u, bytes.size());
    return bytes;
}

bool nativePagedDataStorageProjection(bool faults = false,
    const std::filesystem::path& keepDirectory = {},
    DRW::ETYPE entityType = DRW::REGION,
    const std::vector<std::uint8_t>& witnessPayload = {}) {
    if (entityType != DRW::REGION && entityType != DRW::E3DSOLID) return false;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = keepDirectory.empty()
        ? std::filesystem::temp_directory_path() / ("libdxfrw-native-modeler-" + std::to_string(nonce))
        : keepDirectory;
    std::error_code ec;
    if (!std::filesystem::create_directory(directory, ec)
        && (ec || keepDirectory.empty() || !std::filesystem::is_directory(directory)
            || !std::filesystem::is_empty(directory))) return false;
    struct Cleanup { std::filesystem::path path; bool active; ~Cleanup() {
        if (active) { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } } cleanup{directory, keepDirectory.empty()};
    // Default SAB/PNG marker controls prove byte transport, not semantics.
    // Optional supplied SAB bytes receive separate parser/geometry observations;
    // this harness cannot qualify a kernel or producer profile.
    const bool paged = witnessPayload.empty();
    std::vector<std::uint8_t> thumbnail(paged ? DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE : 8u, 0x29u);
    const std::array<std::uint8_t, 8> png{{0x89u,0x50u,0x4eu,0x47u,0x0du,0x0au,0x1au,0x0au}};
    std::copy(png.begin(), png.end(), thumbnail.begin());
    std::vector<std::uint8_t> payload(DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE + 1u, 0x53u);
    const std::string marker = "ACIS BinaryFile";
    std::copy(marker.begin(), marker.end(), payload.begin());
    if (!paged) payload = witnessPayload;
    if (payload.size() < marker.size() || !std::equal(marker.begin(), marker.end(), payload.begin())
        || (!paged && payload.size() > DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE)) return false;
    const auto sectionBytes = makeLocalSchemaCarrierAcDsBytes(thumbnail, payload);
    const auto decoded = DRW_parseDataStorage(sectionBytes, DRW::AC1027);
    if (decoded.parseFailed || !decoded.structurallyValid || !decoded.replayAllowed || !decoded.payloadsRetained
        || decoded.schemas.size() != 6u || decoded.schemaPropertyNames.size() != 7u || decoded.records.size() != 2u) {
        for (const auto& diagnostic : decoded.diagnostics) std::cerr << diagnostic.code << ": " << diagnostic.message << '\n';
        return false;
    }
    class Author final : public dx_iface {
    public:
        dwgRW* writer = nullptr;
        DRW_UnsupportedObject raw;
        explicit Author(DRW::ETYPE type) : modeler(type) {}
        LocalModelerGeometry modeler;
        DRW_RawDwgSection section;
        bool wroteModeler = false, wroteSection = false;
        void writeViews() override {}
        void writeUCSs() override {}
        void writeHeader(DRW_Header& h) override { h.vars.clear(); }
        void writeDwgClasses() override {}
        void writeBlockRecords() override {}
        void writeBlocks() override {}
        void writeLayers() override {}
        void writeLTypes() override {}
        void writeTextstyles() override {}
        void writeVports() override {}
        void writeDimstyles() override {}
        void writeAppId() override {}
        void writeEntities() override { wroteModeler = writer->writeRawDwgObject(&raw, &modeler); }
        void writeObjects() override { wroteSection = writer->writeRawDwgSection(&section); }
    } author(entityType);
    class Importer final : public dx_iface {
    public:
        std::vector<DRW_RawDwgSection> rawSections;
        void addRawDwgSection(const DRW_RawDwgSection& section) override {
            rawSections.push_back(section);
        }
    };
    unsigned projections = 0u, retries = 0u, strictRefusals = 0u, reexports = 0u;
    for (const auto version : {DRW::AC1027, DRW::AC1032}) {
        if (!buildModelerExternalSabFrame(2u, true, author.raw.m_rawBytes, author.raw.m_bodyBitSize,
                0x708u, DRW::NoHandle, version, entityType, DRW::DwgLayer0Handle)) return false;
        auto frame = author.raw.m_rawBytes;
        dwgBuffer buffer(frame.data(), frame.size());
        if (!author.modeler.parseDwg(version, &buffer, author.raw.m_bodyBitSize) || !buffer.isGood()) return false;
        author.raw.m_objectType = entityType == DRW::REGION ? dwgType::REGION : dwgType::SOLID3D; author.raw.m_handle = 0x708u;
        author.raw.m_parentHandle = DRW::NoHandle;
        author.raw.m_blockOwnerHandle = DRW::DwgModelSpaceBlockRecordHandle;
        author.raw.m_objectSize = static_cast<std::uint32_t>(author.raw.m_rawBytes.size());
        author.raw.m_isEntity = true; author.raw.m_hasDataStorage = true; author.raw.m_version = version;
        author.raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::ValidatedAbsent);
        author.modeler.m_rawBytes = author.raw.m_rawBytes;
        author.modeler.m_objectSize = author.raw.m_objectSize;
        author.modeler.m_bodyBitSize = author.raw.m_bodyBitSize;
        author.modeler.hasDataStorageRecord = true; author.modeler.dataStorageHandle = 0x708u;
        author.modeler.dataStorageHandleKey = "708"; author.modeler.dataStorageData = payload;
        author.modeler.dataStorageSegmentIndex = 2u; author.modeler.dataStorageSchemaIndex = 1u;
        author.modeler.hasDataStoragePayloadMarker = true; author.modeler.dataStoragePayloadMarkerOffset = 0u;
        author.modeler.dataStoragePayloadMarkerLength = 15u; author.modeler.dataStoragePayloadMarkerSection = "datastore";
        author.modeler.m_dwgSourceVersion = version;
        author.modeler.m_modelerVersion = 2u; author.modeler.m_isEmpty = false; author.modeler.m_hasModelerData = true;
        author.section.m_name = "AcDb:AcDsPrototype_1b"; author.section.m_version = version; author.section.m_data = sectionBytes;
        const std::string revision = version == DRW::AC1027 ? "AC1027" : "AC1032";
        const auto nativePath = directory / ("native-" + revision + ".dwg");
        dwgRW writer(nativePath.string().c_str()); author.writer = &writer;
        if (!writer.reserveHandle(0x708u) || !writer.reserveHandle(0x700u)
            || !writer.write(&author, version, true) || !author.wroteModeler || !author.wroteSection) {
            const auto diagnostic = writer.getLastDiagnostic();
            std::cerr << "Native paged author failed version=" << version << " error=" << writer.getError()
                << " modeler=" << author.wroteModeler << " storage=" << author.wroteSection
                << " code=" << diagnostic.code << " message=" << diagnostic.message << '\n'; return false;
        }
        dx_data source; Importer importer;
        if (!importer.fileImport(nativePath.string(), &source, false) || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != version || source.dataStorageSections.size() != 1u) return false;
        auto& storage = source.dataStorageSections.front();
        const auto* blob = storage.findRecordByHandle(0x708u);
        if (!blob || blob->isBlobReference != paged || (paged && !blob->blobPayloadRetained) || blob->payload != payload
            || storage.schemas.size() != 6u || storage.orphanRecordCount != 1u || storage.segments.size() != (paged ? 8u : 6u)
            || blob->schemaIndex != 1u || blob->segmentIndex != 2u || blob->blobPages.size() != (paged ? 2u : 0u)
            || importer.rawSections.size() != 1u || importer.rawSections.front().m_data != sectionBytes) return false;
        DRW_ModelerGeometry* modeler = nullptr;
        for (auto* entity : source.mBlock->ent) {
            if (entity && entity->eType == entityType && entity->handle == 0x708u)
                modeler = static_cast<DRW_ModelerGeometry*>(entity);
        }
        if (!modeler || !modeler->hasDataStorageRecord || !modeler->hasDataStorageBinaryData()
            || modeler->dataStorageHandle != blob->handle || modeler->dataStorageHandleKey != blob->handleKey
            || modeler->dataStorageSegmentIndex != blob->segmentIndex || modeler->dataStorageSchemaIndex != blob->schemaIndex
            || modeler->dataStorageData != payload || modeler->m_rawBytes.empty() || modeler->m_historyHandle != 0u
            || modeler->dwgLayerHandle() != DRW::DwgLayer0Handle || modeler->layer != "0") return false;
        const auto recordIndex = static_cast<std::size_t>(blob - storage.records.data());
        const auto savedRecord = *blob;
        const auto savedSchemaCount = storage.schemaCount;
        const auto savedFrame = modeler->m_rawBytes;
        if (!keepDirectory.empty() && !paged) {
            std::ofstream sab(directory / ("native-" + revision + ".sab"), std::ios::binary);
            sab.write(reinterpret_cast<const char*>(blob->payload.data()), static_cast<std::streamsize>(blob->payload.size()));
            if (!sab) return false;
        }
        const auto verify = [&](const std::filesystem::path& path) {
            dx_data imported; dx_iface reader;
            if (!reader.fileImport(path.string(), &imported, false) || imported.rawDxfSections.size() != 1u
                || imported.sourceVersion != version || !hasExpectedAcdsSchemaDefinitions(imported.rawDxfSections.front())) return false;
            const DRW_ModelerGeometry* outputModeler = nullptr;
            for (const auto* entity : imported.mBlock->ent) {
                if (entity && entity->eType == entityType) {
                    if (outputModeler) return false;
                    outputModeler = static_cast<const DRW_ModelerGeometry*>(entity);
                }
            }
            if (!outputModeler || outputModeler->handle == 0x708u || outputModeler->m_historyHandle != 0u
                || outputModeler->parentHandle != DRW::DxfModelSpaceBlockRecordHandle || outputModeler->layer != "0"
                || !outputModeler->m_hasDxfModelerFlag || outputModeler->m_dxfModelerFlag
                || !outputModeler->m_hasDxfModelerUid
                || outputModeler->m_dxfModelerUid != "{00000000-0000-0000-0000-000000000000}"
                || !imported.acshHistoryObjects.empty() || !imported.evaluationGraphs.empty()
                || !imported.rawProxyObjects.empty()) return false;
            char key[16]{}; std::snprintf(key, sizeof(key), "%X", outputModeler->handle);
            if (!exactAcdsRecordWire(imported.rawDxfSections.front(), "ASM_Data", key, payload)
                || !exactAcdsRecordWire(imported.rawDxfSections.front(), "Thumbnail_Data", "700", thumbnail)) return false;
            if (!keepDirectory.empty() && !paged) {
                std::string owner; std::vector<std::uint8_t> extracted;
                if (!findAcdsRecordPayload(imported.rawDxfSections.front(), "ASM_Data", owner, extracted)
                    || owner != key || extracted != payload) return false;
                std::ofstream sab(path.string() + ".sab", std::ios::binary);
                sab.write(reinterpret_cast<const char*>(extracted.data()), static_cast<std::streamsize>(extracted.size()));
                if (!sab) return false;
            }
            return true;
        };
        for (bool binary : {false, true}) {
            const auto output = directory / (revision + (binary ? "-binary.dxf" : "-ascii.dxf"));
            dx_iface exporter;
            const auto publish = [&](dx_dwgReadCompletenessPolicy policy) {
                return exporter.fileExport(output.string(), version, binary, &source, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, policy);
            };
            const std::string sentinel = "preserve native paged destination";
            const auto saveSentinel = [&]() { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; return bool(out); };
            const auto preserved = [&]() { std::ifstream in(output, std::ios::binary);
                return std::string(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}) == sentinel; };
            if (!saveSentinel() || publish(dx_dwgReadCompletenessPolicy::RequireComplete) || !preserved()) return false;
            ++strictRefusals;
            if (version == DRW::AC1027) {
                // AC1027 output remains blocked by the global source-reference
                // qualification guard. Keep that boundary observable with a
                // complete modeler payload and preserve the destination.
                modeler->m_dxfModelerFlag = false;
                modeler->m_dxfModelerUid = "{00000000-0000-0000-0000-000000000000}";
                modeler->m_hasDxfModelerFlag = true;
                modeler->m_hasDxfModelerUid = true;
                if (!saveSentinel()
                    || publish(dx_dwgReadCompletenessPolicy::AllowPartial)
                    || !preserved()) return false;
                ++strictRefusals;
                continue;
            }
            // The generated DWG frame does not itself qualify the DXF shell
            // flag or revision UID. Supply those explicitly for this local
            // authoring control only after each missing-field refusal.
            modeler->m_dxfModelerFlag = false;
            modeler->m_dxfModelerUid = "{00000000-0000-0000-0000-000000000000}";
            for (unsigned missing = 0; missing < 3u; ++missing) {
                modeler->m_hasDxfModelerFlag = missing != 0u;
                modeler->m_hasDxfModelerUid = missing != 1u;
                modeler->m_dxfModelerUid = missing == 2u ? ""
                    : "{00000000-0000-0000-0000-000000000000}";
                if (!saveSentinel() || publish(dx_dwgReadCompletenessPolicy::AllowPartial)
                    || !preserved()) return false;
            }
            modeler->m_hasDxfModelerFlag = true;
            modeler->m_hasDxfModelerUid = true;
            modeler->m_dxfModelerUid = "{00000000-0000-0000-0000-000000000000}";
            const unsigned lastFault = entityType == DRW::E3DSOLID ? 11u : 8u;
            for (unsigned fault = faults ? 1u : 0u; fault <= (faults ? lastFault : 0u); ++fault) {
                auto& record = storage.records[recordIndex];
                if (fault) {
                    switch (fault) {
                    case 1: if (paged) record.blobPayloadRetained = false; else storage.payloadsRetained = false; break;
                    case 2: if (paged) --record.blobTotalByteLength; else --record.dataByteLength; break;
                    case 3: if (paged) --record.blobPages.front().byteLength; else record.hasPayloadMarker = false; break;
                    case 4: record.payload.back() ^= 1u; break;
                    case 5: record.handleKey = "709"; break;
                    case 6: record.schemaIndex = 0u; break;
                    case 7: --storage.schemaCount; break;
                    case 8: modeler->dataStorageData.back() ^= 1u; break;
                    case 9: modeler->m_historyHandle = 0x709u; break;
                    case 10: {
                        DRW_ProxyObject unused; unused.handle = 0x709u;
                        source.proxyObjects.push_back(std::move(unused)); break;
                    }
                    case 11: modeler->eType = DRW::BODY; break;
                    }
                    if (!saveSentinel()) return false;
                    const bool refused = !publish(dx_dwgReadCompletenessPolicy::AllowPartial) && preserved();
                    record = savedRecord; storage.schemaCount = savedSchemaCount; modeler->dataStorageData = payload;
                    storage.payloadsRetained = true; modeler->m_historyHandle = 0u; modeler->eType = entityType;
                    if (fault == 10u) source.proxyObjects.pop_back();
                    if (!refused) { std::cerr << "Native paged fault did not refuse: " << fault << '\n'; return false; }
                    ++retries;
                }
                if (!publish(dx_dwgReadCompletenessPolicy::AllowPartial)) {
                    std::cerr << "Native modeler export refused: type=" << entityType
                        << " paged=" << paged << " version=" << version
                        << " fault=" << fault << '\n';
                    return false;
                }
                if (!verify(output)) {
                    std::cerr << "Native modeler readback failed: type=" << entityType
                        << " paged=" << paged << " version=" << version
                        << " fault=" << fault << '\n';
                    return false;
                }
                ++projections;
                dx_data imported; dx_iface reader, replay;
                const auto second = directory / (revision + (binary ? "-replay-ascii.dxf" : "-replay-binary.dxf"));
                if (!reader.fileImport(output.string(), &imported, false)
                    || !replay.fileExport(second.string(), version, !binary, &imported, false)
                    || !verify(second)) return false;
                ++reexports;
            }
        }
        const auto& after = storage.records[recordIndex];
        if (modeler->handle != 0x708u || modeler->m_rawBytes != savedFrame || modeler->dataStorageData != payload
            || after.handle != savedRecord.handle || after.handleKey != savedRecord.handleKey
            || after.payload != savedRecord.payload || after.blobTotalByteLength != savedRecord.blobTotalByteLength
            || after.blobPayloadRetained != savedRecord.blobPayloadRetained || after.schemaIndex != savedRecord.schemaIndex
            || after.blobPages.size() != savedRecord.blobPages.size()
            || (paged && after.blobPages.front().byteLength != savedRecord.blobPages.front().byteLength)
            || storage.schemaCount != savedSchemaCount || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != version) return false;
    }
    std::cout << "Native DataStorage type=" << entityType << " paged=" << paged << " imports=2 projections=" << projections << " reexports=" << reexports
        << " strict-refusals=" << strictRefusals << " restored-retries=" << retries << '\n';
    return true;
}

bool nativeHistorylessSolidWitness(const std::filesystem::path& sabPath,
    const std::filesystem::path& outputDirectory, bool faults) {
    // Optional developer harness only. Bound allocation/reading independently
    // of the supplied file size, and do not admit directories or special files.
    std::error_code ec;
    if (!std::filesystem::is_regular_file(sabPath, ec) || ec) return false;
    const auto size = std::filesystem::file_size(sabPath, ec);
    if (ec || size < 15u || size > DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE) return false;
    std::ifstream input(sabPath, std::ios::binary);
    std::vector<std::uint8_t> payload(static_cast<std::size_t>(size));
    if (!input.read(reinterpret_cast<char*>(payload.data()), static_cast<std::streamsize>(payload.size()))
        || input.peek() != std::char_traits<char>::eof()) return false;
    return nativePagedDataStorageProjection(faults, outputDirectory, DRW::E3DSOLID, payload);
}

bool modelerStorageFlagMatchesWireBit(
    const std::vector<std::uint8_t>& frame, std::uint32_t handle,
    std::uint32_t parentHandle, bool expectedFlag) {
    std::vector<std::uint8_t> clearFrame;
    std::vector<std::uint8_t> setFrame;
    std::uint32_t clearHandleBits = 0;
    std::uint32_t setHandleBits = 0;
    if (!buildModelerExternalSabFrame(2u, false, clearFrame,
                                      clearHandleBits, handle, parentHandle)
        || !buildModelerExternalSabFrame(2u, true, setFrame,
                                        setHandleBits, handle, parentHandle)
        || clearHandleBits != setHandleBits
        || clearFrame.size() != setFrame.size())
        return false;

    // The generated frames differ only in the AC1027+ common-header
    // has_ds_data bit. Identify its physical MSB-first bit position, then
    // check the exact frame handed to the raw-object writer at that bit.
    std::uint64_t flagBit = 0;
    std::size_t differingBits = 0;
    for (std::size_t byteIndex = 0; byteIndex < clearFrame.size(); ++byteIndex) {
        const std::uint8_t difference = static_cast<std::uint8_t>(
            clearFrame[byteIndex] ^ setFrame[byteIndex]);
        for (std::uint8_t bitIndex = 0; bitIndex < 8u; ++bitIndex) {
            const std::uint8_t mask = static_cast<std::uint8_t>(
                1u << (7u - bitIndex));
            if ((difference & mask) == 0u)
                continue;
            ++differingBits;
            flagBit = static_cast<std::uint64_t>(byteIndex) * 8u + bitIndex;
        }
    }
    const std::vector<std::uint8_t>& expectedFrame =
        expectedFlag ? setFrame : clearFrame;
    if (differingBits != 1u || frame != expectedFrame
        || flagBit >= static_cast<std::uint64_t>(frame.size()) * 8u)
        return false;
    const std::uint8_t value = static_cast<std::uint8_t>(
        (frame[static_cast<std::size_t>(flagBit >> 3)]
            >> (7u - static_cast<std::uint8_t>(flagBit & 7u))) & 1u);
    return (value != 0u) == expectedFlag;
}
}
