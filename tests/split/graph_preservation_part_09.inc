namespace {
template <typename OverwriteU32>
void testDataStorageInvalidSchemaTypes(
        TestContext& t, const std::vector<std::uint8_t>& bytes,
        const std::vector<std::size_t>& schemaPropertyTypeOffsets,
        const OverwriteU32& overwriteU32) {
    const auto reportsInvalidSchemaType = [](
        const DRW_DataStorageSection& section, std::uint64_t offset) {
        return std::any_of(
            section.diagnostics.cbegin(), section.diagnostics.cend(),
            [offset](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code
                           == "datastorage-schema-property-type-invalid"
                    && diagnostic.hasOffset && diagnostic.offset == offset;
            });
    };
    t.expect(schemaPropertyTypeOffsets.size() == 6u
                 && bytes[schemaPropertyTypeOffsets[1]]
                        == static_cast<std::uint8_t>(15u),
             "DataStorage generated profile identifies legal type-15 boundary");
    if (schemaPropertyTypeOffsets.size() == 6u) {
        const std::array<std::uint32_t, 2> invalidTypes{{
            16u, std::numeric_limits<std::uint32_t>::max()}};
        for (const std::uint32_t invalidType : invalidTypes) {
            std::vector<std::uint8_t> invalidSchemaType = bytes;
            overwriteU32(invalidSchemaType, schemaPropertyTypeOffsets[1],
                         invalidType);
            const DRW_DataStorageSection rejectedType =
                DRW_parseDataStorage(invalidSchemaType, DRW::AC1027);
            const bool laterSchemaRetained =
                rejectedType.schemas.size() == 4u
                && rejectedType.schemas.back().index == 4u
                && rejectedType.schemas.back().properties.size() == 1u
                && rejectedType.schemas.back().properties[0].type == 7u;
            t.expect(!rejectedType.structurallyValid
                         && !rejectedType.replayAllowed
                         && reportsInvalidSchemaType(
                             rejectedType,
                             schemaPropertyTypeOffsets[1])
                         && laterSchemaRetained,
                     "DataStorage rejects out-of-range schema property type "
                     + std::to_string(invalidType)
                     + " before type-size lookup and continues bounded parsing");
        }
    }

}

void testDataStorageMultiSegmentRoles(TestContext& t) {
    // A second AC1032 producer profile splits schema roots and unknown-
    // property headers across two schdat segments. Keep the exact role and
    // per-segment offset checks while proving this bounded layout is accepted.
    constexpr std::size_t multiIndexOffset = 64u;
    constexpr std::size_t multiIndexSize = 128u;
    constexpr std::size_t multiSchidxOffset = 192u;
    constexpr std::size_t multiSchidxSize = 192u;
    constexpr std::size_t multiSchdatAOffset = 384u;
    constexpr std::size_t multiSchdatBOffset = 512u;
    constexpr std::size_t multiSchdatSize = 128u;
    constexpr std::size_t multiSearchOffset = 640u;
    constexpr std::size_t multiSearchSize = 128u;
    constexpr std::size_t multiSectionSize = 768u;
    std::vector<std::uint8_t> multiSegmentRoles(multiSectionSize, 0u);
    const auto putMultiU16 = [&multiSegmentRoles](std::size_t offset,
                                                  std::uint16_t value) {
        multiSegmentRoles[offset] = static_cast<std::uint8_t>(value);
        multiSegmentRoles[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putMultiU32 = [&multiSegmentRoles](std::size_t offset,
                                                  std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            multiSegmentRoles[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putMultiU64 = [&putMultiU32](std::size_t offset,
                                            std::uint64_t value) {
        putMultiU32(offset, static_cast<std::uint32_t>(value));
        putMultiU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    const auto putMultiSegment = [&multiSegmentRoles, &putMultiU16,
                                  &putMultiU32](std::size_t offset,
                                                const char* name,
                                                std::uint32_t index,
                                                std::size_t size,
                                                std::uint32_t systemOffset) {
        putMultiU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            multiSegmentRoles[offset + 2u + byte] =
                static_cast<std::uint8_t>(name[byte]);
        putMultiU32(offset + 8u, index);
        putMultiU32(offset + 16u, static_cast<std::uint32_t>(size));
        putMultiU32(offset + 24u, 1u);
        putMultiU32(offset + 32u, systemOffset);
    };

    putMultiU32(0u, 1u);
    putMultiU32(4u, DRW_DataStorageConst::HEADER_SIZE);
    putMultiU32(12u, 1u);
    putMultiU32(20u, 1u);
    putMultiU32(24u, static_cast<std::uint32_t>(multiIndexOffset));
    putMultiU32(32u, 5u);
    putMultiU32(36u, 1u);
    putMultiU32(40u, UINT32_MAX);
    putMultiU32(44u, 4u);
    putMultiU32(48u, UINT32_MAX);
    putMultiU32(52u, static_cast<std::uint32_t>(multiSectionSize));
    const std::array<std::pair<std::size_t, std::size_t>, 5> multiSegments{{
        {multiIndexOffset, multiIndexSize},
        {multiSchidxOffset, multiSchidxSize},
        {multiSchdatAOffset, multiSchdatSize},
        {multiSchdatBOffset, multiSchdatSize},
        {multiSearchOffset, multiSearchSize}}};
    const std::array<const char*, 5> multiNames{{
        "segidx", "schidx", "schdat", "schdat", "search"}};
    for (std::size_t index = 0; index < multiSegments.size(); ++index) {
        const std::uint32_t systemOffset = index == 2u || index == 3u
            ? 5u : 0u;
        putMultiSegment(multiSegments[index].first, multiNames[index],
                        static_cast<std::uint32_t>(index),
                        multiSegments[index].second, systemOffset);
        const std::size_t entry = multiIndexOffset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE
            + index * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE;
        putMultiU64(entry, multiSegments[index].first);
        putMultiU32(entry + 8u,
                    static_cast<std::uint32_t>(multiSegments[index].second));
    }

    const std::size_t multiSchemaIndexPayload = multiSchidxOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    putMultiU32(multiSchemaIndexPayload, 2u);
    putMultiU32(multiSchemaIndexPayload + 4u, 0u);
    const std::array<std::size_t, 2> multiSchdatOffsets{{
        multiSchdatAOffset, multiSchdatBOffset}};
    for (std::size_t index = 0; index < 2u; ++index) {
        const std::size_t entry = multiSchemaIndexPayload + 8u + index * 12u;
        putMultiU32(entry, static_cast<std::uint32_t>(index));
        putMultiU32(entry + 4u, static_cast<std::uint32_t>(index + 2u));
        putMultiU32(entry + 8u, 8u);

        const std::size_t payload = multiSchdatOffsets[index]
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
        putMultiU32(payload, 8u);
        putMultiU32(payload + 4u, 1u);
        const std::size_t schema = payload + 8u;
        putMultiU16(schema, 0u);
        putMultiU16(schema + 2u, 1u);
        putMultiU32(schema + 4u, 0u);
        putMultiU32(schema + 8u,
                    DRW_DataStorageConst::SCHEMA_PROPERTY_NO_NAME);
        putMultiU32(schema + 12u, 1u);
        putMultiU16(schema + 16u, 0u);
        putMultiU32(multiSchdatOffsets[index] + 80u, 0u);
    }

    const std::size_t multiPropertiesHeader = multiSchemaIndexPayload
        + 8u + 2u * DRW_DataStorageConst::SCHEMA_INDEX_ENTRY_SIZE;
    putMultiU64(multiPropertiesHeader, 0x00000000000af10cull);
    putMultiU32(multiPropertiesHeader + 8u, 2u);
    putMultiU32(multiPropertiesHeader + 12u, 0u);
    for (std::size_t index = 0; index < 2u; ++index) {
        const std::size_t entry = multiPropertiesHeader + 16u + index * 12u;
        putMultiU32(entry, static_cast<std::uint32_t>(index + 2u));
        putMultiU32(entry + 4u, 0u);
        putMultiU32(entry + 8u, static_cast<std::uint32_t>(index));
    }

    const DRW_DataStorageSection parsedMultiSegmentRoles =
        DRW_parseDataStorage(multiSegmentRoles, DRW::AC1032);
    const bool multiSegmentProfile =
        parsedMultiSegmentRoles.structurallyValid
        && parsedMultiSegmentRoles.replayAllowed
        && parsedMultiSegmentRoles.schemaCount == 2u
        && parsedMultiSegmentRoles.schemas.size() == 2u
        && parsedMultiSegmentRoles.schemas[0].index == 0u
        && parsedMultiSegmentRoles.schemas[1].index == 1u
        && parsedMultiSegmentRoles.schemaUnknownProperties.size() == 2u
        && parsedMultiSegmentRoles.schemaUnknownProperties[0].segmentIndex
            == 2u
        && parsedMultiSegmentRoles.schemaUnknownProperties[0].localOffset
            == 0u
        && parsedMultiSegmentRoles.schemaUnknownProperties[1].segmentIndex
            == 3u
        && parsedMultiSegmentRoles.schemaUnknownProperties[1].localOffset
            == 0u;
    t.expect(multiSegmentProfile,
             "DataStorage accepts reversed schema-table roles partitioned across two schdat segments");

    const DRW_DataStorageSection acceptedAc1027MultiSegmentRoles =
        DRW_parseDataStorage(multiSegmentRoles, DRW::AC1027);
    const bool selectedAc1027Compatibility = std::any_of(
        acceptedAc1027MultiSegmentRoles.diagnostics.cbegin(),
        acceptedAc1027MultiSegmentRoles.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code
                == "datastorage-ac1027-schema-table-role-compatibility";
        });
    t.expect(acceptedAc1027MultiSegmentRoles.structurallyValid
                 && acceptedAc1027MultiSegmentRoles.replayAllowed
                 && acceptedAc1027MultiSegmentRoles.schemaCount == 2u
                 && acceptedAc1027MultiSegmentRoles.schemas.size() == 2u
                 && acceptedAc1027MultiSegmentRoles.schemaUnknownProperties.size()
                     == 2u
                 && selectedAc1027Compatibility,
             "DataStorage accepts the source-bound AC1027 multi-schdat role profile");

    std::vector<std::uint8_t> malformedMultiSegmentRoles = multiSegmentRoles;
    for (unsigned byte = 0; byte < 4u; ++byte)
        malformedMultiSegmentRoles[multiSchemaIndexPayload + 8u + 8u + byte]
            = static_cast<std::uint8_t>(127u >> (byte * 8u));
    const DRW_DataStorageSection rejectedMultiSegmentRoles =
        DRW_parseDataStorage(malformedMultiSegmentRoles, DRW::AC1027);
    const bool selectedMultiSegmentCompatibility = std::any_of(
        rejectedMultiSegmentRoles.diagnostics.cbegin(),
        rejectedMultiSegmentRoles.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code
                == "datastorage-ac1027-schema-table-role-compatibility";
        });
    t.expect(!rejectedMultiSegmentRoles.structurallyValid
                 && !rejectedMultiSegmentRoles.replayAllowed
                 && !selectedMultiSegmentCompatibility,
             "DataStorage rejects an out-of-segment multi-schdat schema root without selecting the compatibility profile");
    const DRW_DataStorageSection correctedAc1027MultiSegmentRetry =
        DRW_parseDataStorage(multiSegmentRoles, DRW::AC1027);
    t.expect(correctedAc1027MultiSegmentRetry.structurallyValid
                 && correctedAc1027MultiSegmentRetry.replayAllowed
                 && correctedAc1027MultiSegmentRetry.schemaCount == 2u
                 && correctedAc1027MultiSegmentRetry.schemas.size() == 2u
                 && correctedAc1027MultiSegmentRetry.schemaUnknownProperties.size()
                     == 2u,
             "DataStorage accepts corrected AC1027 multi-schdat input after a malformed-profile refusal");
    const DRW_DataStorageSection rejectedMultiSegmentRolesAc1032 =
        DRW_parseDataStorage(malformedMultiSegmentRoles, DRW::AC1032);
    const bool selectedAc1032MultiSegmentCompatibility = std::any_of(
        rejectedMultiSegmentRolesAc1032.diagnostics.cbegin(),
        rejectedMultiSegmentRolesAc1032.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code
                == "datastorage-ac1027-schema-table-role-compatibility";
        });
    t.expect(!rejectedMultiSegmentRolesAc1032.structurallyValid
                 && !rejectedMultiSegmentRolesAc1032.replayAllowed
                 && !selectedAc1032MultiSegmentCompatibility,
             "DataStorage rejects malformed multi-schdat references for AC1032 as well");
}

void testDataStorageDefaultSchemaOnlySection(TestContext& t) {
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t segmentIndexSize = 128u;
    constexpr std::size_t schemaIndexOffset =
        segmentIndexOffset + segmentIndexSize;
    constexpr std::size_t schemaIndexSize = 192u;
    constexpr std::size_t schemaDataOffset =
        schemaIndexOffset + schemaIndexSize;
    constexpr std::size_t schemaDataSize = 256u;
    constexpr std::size_t searchOffset = schemaDataOffset + schemaDataSize;
    constexpr std::size_t searchSize = 128u;
    constexpr std::size_t sectionSize = searchOffset + searchSize;
    constexpr std::size_t schemaPayloadOffset =
        schemaDataOffset + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    constexpr std::size_t schemaNamesRelativeOffset = 224u;

    std::vector<std::uint8_t> bytes(sectionSize, 0u);
    const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value & 0xffu);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            bytes[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
        putU32(offset, static_cast<std::uint32_t>(value));
        putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    const auto putSegment = [&bytes, &putU16, &putU32](
        std::size_t offset, const char* name, std::uint32_t index,
        std::size_t size, std::uint32_t systemDataAlignmentOffset) {
        putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            bytes[offset + 2u + byte] =
                static_cast<std::uint8_t>(name[byte]);
        putU32(offset + 8u, index);
        putU32(offset + 16u, static_cast<std::uint32_t>(size));
        putU32(offset + 24u, 1u);
        putU32(offset + 32u, systemDataAlignmentOffset);
    };

    putU32(0u, 1u);
    putU32(4u, DRW_DataStorageConst::HEADER_SIZE);
    putU32(12u, 1u);
    putU32(20u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(32u, 4u);
    putU32(36u, 1u); // schidx
    putU32(40u, UINT32_MAX); // no datidx/data records
    putU32(44u, 3u); // search
    putU32(48u, UINT32_MAX); // no previous-save segment
    putU32(52u, static_cast<std::uint32_t>(sectionSize));

    const std::array<std::pair<std::size_t, std::size_t>, 4> segments{{
        {segmentIndexOffset, segmentIndexSize},
        {schemaIndexOffset, schemaIndexSize},
        {schemaDataOffset, schemaDataSize},
        {searchOffset, searchSize}}};
    const std::array<const char*, 4> names{{
        "segidx", "schidx", "schdat", "search"}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        putSegment(segments[index].first, names[index],
                   static_cast<std::uint32_t>(index), segments[index].second,
                   index == 2u
                       ? static_cast<std::uint32_t>(
                             schemaNamesRelativeOffset / 16u)
                       : 0u);
        const std::size_t entry = segmentIndexOffset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE
            + index * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE;
        putU64(entry, segments[index].first);
        putU32(entry + 8u, static_cast<std::uint32_t>(segments[index].second));
    }

    // ODA §24.3's default schema-data segment starts with four opaque
    // eight-byte property headers before the five schema entries.
    const std::array<std::uint32_t, 4> unknownPropertyFlags{{1u, 1u, 1u, 0u}};
    for (std::size_t index = 0; index < unknownPropertyFlags.size(); ++index) {
        const std::size_t property = schemaPayloadOffset + index * 8u;
        putU32(property, 8u);
        putU32(property + 4u, unknownPropertyFlags[index]);
    }

    const std::size_t schemaIndexPayload =
        schemaIndexOffset + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    putU32(schemaIndexPayload, 4u);
    putU32(schemaIndexPayload + 4u, 0u);
    for (std::size_t index = 0; index < unknownPropertyFlags.size(); ++index) {
        const std::size_t entry = schemaIndexPayload + 8u + index * 12u;
        putU32(entry, static_cast<std::uint32_t>(index));
        putU32(entry + 4u, 2u); // schdat segment index
        putU32(entry + 8u, static_cast<std::uint32_t>(index * 8u));
    }
    const std::size_t schemaPropertiesHeader =
        schemaIndexPayload + 8u
        + unknownPropertyFlags.size()
            * DRW_DataStorageConst::SCHEMA_INDEX_ENTRY_SIZE;
    putU64(schemaPropertiesHeader, 0x00000000000af10cull);
    putU32(schemaPropertiesHeader + 8u, 5u);
    putU32(schemaPropertiesHeader + 12u, 0u);

    std::array<std::uint32_t, 5> schemaOffsets{};
    std::vector<std::size_t> schemaPropertyTypeOffsets;
    std::size_t schemaCursor = 32u;
    const auto beginSchema = [&](std::size_t index, std::uint16_t indexCount) {
        schemaOffsets[index] = static_cast<std::uint32_t>(schemaCursor);
        putU16(schemaPayloadOffset + schemaCursor, indexCount);
        schemaCursor += 2u;
    };
    const auto writeProperty = [&](std::uint32_t flags,
                                   std::uint32_t type,
                                   std::uint32_t unknown2,
                                   const std::vector<std::uint64_t>& values) {
        const std::size_t property = schemaPayloadOffset + schemaCursor;
        putU32(property, flags);
        putU32(property + 4u, DRW_DataStorageConst::SCHEMA_PROPERTY_NO_NAME);
        putU32(property + 8u, type);
        schemaPropertyTypeOffsets.push_back(property + 8u);
        schemaCursor += 12u;
        if (flags == 8u) {
            putU32(schemaPayloadOffset + schemaCursor, unknown2);
            schemaCursor += 4u;
        }
        putU16(schemaPayloadOffset + schemaCursor,
               static_cast<std::uint16_t>(values.size()));
        schemaCursor += 2u;
        for (const std::uint64_t value : values) {
            if (type == 10u) {
                putU64(schemaPayloadOffset + schemaCursor, value);
                schemaCursor += 8u;
            } else {
                bytes[schemaPayloadOffset + schemaCursor] =
                    static_cast<std::uint8_t>(value);
                ++schemaCursor;
            }
        }
    };

    beginSchema(0u, 2u);
    putU64(schemaPayloadOffset + schemaCursor, 0u);
    putU64(schemaPayloadOffset + schemaCursor + 8u, 1u);
    schemaCursor += 16u;
    putU16(schemaPayloadOffset + schemaCursor, 2u);
    schemaCursor += 2u;
    writeProperty(0u, 10u, 0u, {2u, 3u}); // AcDbDs::ID values
    writeProperty(0u, 15u, 0u, {}); // ASM_Data has no typed value

    for (std::size_t index = 1u; index <= 3u; ++index) {
        beginSchema(index, 0u);
        putU16(schemaPayloadOffset + schemaCursor, 1u);
        schemaCursor += 2u;
        writeProperty(0u, 1u, 0u, {});
    }
    beginSchema(4u, 0u);
    putU16(schemaPayloadOffset + schemaCursor, 1u);
    schemaCursor += 2u;
    writeProperty(8u, 7u, 1u, {0u}); // HandleAttribute schema

    putU32(schemaDataOffset + schemaNamesRelativeOffset, 0u);
    for (std::size_t index = 0; index < schemaOffsets.size(); ++index) {
        const std::size_t entry = schemaPropertiesHeader + 16u + index * 12u;
        putU32(entry, 2u); // schdat segment index
        putU32(entry + 4u, schemaOffsets[index]);
        putU32(entry + 8u, static_cast<std::uint32_t>(index));
    }

    // The default search section has one empty schema-search record.
    const std::size_t searchPayload =
        searchOffset + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    putU32(searchPayload, 1u);
    putU32(searchPayload + 4u, 0u);
    putU64(searchPayload + 8u, 0u);
    putU32(searchPayload + 16u, 0u);

    const DRW_DataStorageSection parsed =
        DRW_parseDataStorage(bytes, DRW::AC1027);
    const std::vector<std::uint8_t> idTwo{
        2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    const std::vector<std::uint8_t> idThree{
        3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    const bool segmentProfile = parsed.segments.size() == 4u
        && parsed.segments[1].kind == DRW_DataStorageSegmentKind::SchemaIndex
        && parsed.segments[2].kind == DRW_DataStorageSegmentKind::SchemaData
        && parsed.segments[3].kind == DRW_DataStorageSegmentKind::Search
        && parsed.searchSegmentIndex == 3
        && parsed.dataIndexSegmentIndex == -1;
    const bool solidSchema = parsed.schemas.size() == 5u
        && parsed.schemas[0].index == 0u
        && parsed.schemas[0].indexes == std::vector<std::uint64_t>{0u, 1u}
        && parsed.schemas[0].properties.size() == 2u
        && parsed.schemas[0].properties[0].type == 10u
        && parsed.schemas[0].properties[0].typeSize == 8u
        && parsed.schemas[0].properties[0].values
            == std::vector<std::vector<std::uint8_t>>{idTwo, idThree}
        && parsed.schemas[0].properties[1].type == 15u
        && parsed.schemas[0].properties[1].typeSize == 0u
        && parsed.schemas[0].properties[1].values.empty();
    const bool markerSchemas = parsed.schemas[1].properties.size() == 1u
        && parsed.schemas[1].properties[0].type == 1u
        && parsed.schemas[2].properties.size() == 1u
        && parsed.schemas[2].properties[0].type == 1u
        && parsed.schemas[3].properties.size() == 1u
        && parsed.schemas[3].properties[0].type == 1u
        && parsed.schemas[4].properties.size() == 1u
        && parsed.schemas[4].properties[0].flags == 8u
        && parsed.schemas[4].properties[0].type == 7u
        && parsed.schemas[4].properties[0].unknown2 == 1u
        && parsed.schemas[4].properties[0].values
            == std::vector<std::vector<std::uint8_t>>{{0u}};
    const bool unknownPropertyHeaders =
        parsed.schemaUnknownProperties.size() == 4u
        && parsed.schemaUnknownProperties[0].dataSize == 8u
        && parsed.schemaUnknownProperties[0].flags == 1u
        && parsed.schemaUnknownProperties[1].flags == 1u
        && parsed.schemaUnknownProperties[2].flags == 1u
        && parsed.schemaUnknownProperties[3].flags == 0u;
    t.expect(!parsed.parseFailed && parsed.structurallyValid
                 && parsed.replayAllowed,
             "DataStorage default schema-only profile is structurally replayable");
    t.expect(segmentProfile && parsed.schemaCount == 5u,
             "DataStorage default profile locates its schema/search segments");
    t.expect(solidSchema,
             "DataStorage default profile preserves the ASM schema indexes and properties");
    t.expect(markerSchemas,
             "DataStorage default profile preserves the four marker schemas");
    t.expect(unknownPropertyHeaders,
             "DataStorage default profile preserves schema unknown-property headers");
    t.expect(parsed.records.empty() && parsed.dataIndexEntries.empty(),
             "DataStorage default schema-only profile contains no data records");

    const auto reportsCountCap = [](
        const DRW_DataStorageSection& section) {
        return std::any_of(
            section.diagnostics.cbegin(), section.diagnostics.cend(),
            [](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code == "datastorage-count-capped";
            });
    };
    const auto overwriteU32 = [](std::vector<std::uint8_t>& target,
                                 std::size_t offset,
                                 std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            target[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    std::vector<std::uint8_t> oversizedUnknownPropertyCount = bytes;
    overwriteU32(oversizedUnknownPropertyCount, schemaIndexPayload,
                 std::numeric_limits<std::uint32_t>::max());
    const DRW_DataStorageSection boundedUnknownProperties =
        DRW_parseDataStorage(oversizedUnknownPropertyCount, DRW::AC1027);
    t.expect(!boundedUnknownProperties.structurallyValid
                 && !boundedUnknownProperties.replayAllowed
                 && reportsCountCap(boundedUnknownProperties)
                 && boundedUnknownProperties.schemaPropertyEntries.size()
                     <= (schemaIndexSize - 56u) / 12u,
             "DataStorage bounds an oversized first schidx table count");

    std::vector<std::uint8_t> oversizedSchemaEntryCount = bytes;
    overwriteU32(oversizedSchemaEntryCount, schemaPropertiesHeader + 8u,
                 std::numeric_limits<std::uint32_t>::max());
    const DRW_DataStorageSection boundedSchemas =
        DRW_parseDataStorage(oversizedSchemaEntryCount, DRW::AC1027);
    t.expect(!boundedSchemas.structurallyValid
                 && !boundedSchemas.replayAllowed
                 && reportsCountCap(boundedSchemas)
                 && boundedSchemas.schemaIndexEntries.size()
                     <= (schemaIndexSize - 120u) / 12u,
             "DataStorage bounds an oversized second schidx table count");

    testDataStorageInvalidSchemaTypes(
        t, bytes, schemaPropertyTypeOffsets, overwriteU32);

    std::vector<std::uint8_t> alternateTableRoles = bytes;
    const auto putAlternateU32 = [&alternateTableRoles](
        std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            alternateTableRoles[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putAlternateU64 = [&putAlternateU32](
        std::size_t offset, std::uint64_t value) {
        putAlternateU32(offset, static_cast<std::uint32_t>(value));
        putAlternateU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    const std::size_t alternateIndexPayload = schemaIndexOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    putAlternateU32(alternateIndexPayload, 5u);
    putAlternateU32(alternateIndexPayload + 4u, 0u);
    for (std::size_t index = 0; index < schemaOffsets.size(); ++index) {
        const std::size_t entry = alternateIndexPayload + 8u + index * 12u;
        putAlternateU32(entry, static_cast<std::uint32_t>(index));
        putAlternateU32(entry + 4u, 2u); // schdat segment index
        putAlternateU32(entry + 8u, schemaOffsets[index]);
    }
    const std::size_t alternatePropertiesHeader =
        alternateIndexPayload + 8u + schemaOffsets.size() * 12u;
    putAlternateU64(alternatePropertiesHeader, 0x00000000000af10cull);
    putAlternateU32(alternatePropertiesHeader + 8u,
                    static_cast<std::uint32_t>(unknownPropertyFlags.size()));
    putAlternateU32(alternatePropertiesHeader + 12u, 0u);
    for (std::size_t index = 0;
         index < unknownPropertyFlags.size(); ++index) {
        const std::size_t entry = alternatePropertiesHeader + 16u
            + index * 12u;
        putAlternateU32(entry, 2u); // schdat segment index
        putAlternateU32(entry + 4u, static_cast<std::uint32_t>(index * 8u));
        putAlternateU32(entry + 8u, static_cast<std::uint32_t>(index));
    }

    const auto acceptsAlternateTableRoleProfile =
        [&schemaOffsets, &unknownPropertyFlags](
            const DRW_DataStorageSection& parsed, DRW::Version version) {
            const bool identifiesAlternateTableRoles = std::any_of(
                parsed.diagnostics.cbegin(), parsed.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                               == "datastorage-ac1027-schema-table-role-compatibility"
                        && diagnostic.kind
                            == DRW_DataStorageDiagnostic::Kind::SupportedOpaque;
                });
            return parsed.m_version == version
                && parsed.structurallyValid && parsed.replayAllowed
                && parsed.schemaCount == schemaOffsets.size()
                && parsed.schemaUnknownProperties.size()
                    == unknownPropertyFlags.size()
                && !parsed.schemas.empty()
                && parsed.schemas.front().index == 0u
                && parsed.schemas.front().indexes
                    == std::vector<std::uint64_t>{0u, 1u}
                && !parsed.schemaUnknownProperties.empty()
                && parsed.schemaUnknownProperties.front().localOffset == 0u
                && identifiesAlternateTableRoles;
        };
    const DRW_DataStorageSection alternateParsedAc1027 =
        DRW_parseDataStorage(alternateTableRoles, DRW::AC1027);
    t.expect(acceptsAlternateTableRoleProfile(alternateParsedAc1027,
                                              DRW::AC1027),
             "DataStorage accepts the bounded AC1027 alternate table-role profile");

    const DRW_DataStorageSection alternateParsedAc1032 =
        DRW_parseDataStorage(alternateTableRoles, DRW::AC1032);
    t.expect(acceptsAlternateTableRoleProfile(alternateParsedAc1032,
                                              DRW::AC1032),
             "DataStorage accepts the bounded AC1027 table-role profile retained by AC1032");

    std::vector<std::uint8_t> malformedAlternateRoles = alternateTableRoles;
    overwriteU32(malformedAlternateRoles,
                 alternatePropertiesHeader + 16u + 12u + 4u, 12u);
    const DRW_DataStorageSection rejectedAlternateRolesAc1027 =
        DRW_parseDataStorage(malformedAlternateRoles, DRW::AC1027);
    const DRW_DataStorageSection rejectedAlternateRolesAc1032 =
        DRW_parseDataStorage(malformedAlternateRoles, DRW::AC1032);
    const auto rejectsMalformedAlternateTableRoles = [](
        const DRW_DataStorageSection& parsed) {
        const bool didNotSelectAlternateRoles = std::none_of(
            parsed.diagnostics.cbegin(), parsed.diagnostics.cend(),
            [](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code
                    == "datastorage-ac1027-schema-table-role-compatibility";
            });
        return !parsed.structurallyValid && !parsed.replayAllowed
            && didNotSelectAlternateRoles;
    };
    t.expect(rejectsMalformedAlternateTableRoles(
                 rejectedAlternateRolesAc1027),
             "DataStorage malformed AC1027 alternate references remain fail-closed");
    t.expect(rejectsMalformedAlternateTableRoles(
                 rejectedAlternateRolesAc1032),
             "DataStorage malformed AC1032 retained-profile references remain fail-closed");

    testDataStorageMultiSegmentRoles(t);
}

void testFramePublicationContract(TestContext& t) {
    const auto terminal = [](DRW_DwgFrameDisposition disposition) {
        return disposition == DRW_DwgFrameDisposition::Published
            || disposition == DRW_DwgFrameDisposition::Quarantined
            || disposition == DRW_DwgFrameDisposition::Failed
            || disposition == DRW_DwgFrameDisposition::Unresolved;
    };
    t.expect(terminal(DRW_DwgFrameDisposition::Published)
                 && terminal(DRW_DwgFrameDisposition::Quarantined)
                 && terminal(DRW_DwgFrameDisposition::Failed)
                 && terminal(DRW_DwgFrameDisposition::Unresolved),
             "frame coverage exposes four terminal dispositions");
    t.expect(!terminal(DRW_DwgFrameDisposition::Pending)
                 && !terminal(DRW_DwgFrameDisposition::Deferred)
                 && !terminal(DRW_DwgFrameDisposition::Staged),
             "frame coverage keeps transient dispositions out of final reports");

    DRW_DwgFrameCoverageEntry entry;
    entry.m_handle = 0x42;
    entry.m_sourceOffset = 0x100;
    entry.m_sourceMapOrdinal = 7;
    entry.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile;
    entry.m_disposition = DRW_DwgFrameDisposition::Published;
    entry.m_reason = DRW_DwgFrameCoverageReason::ReceiptPublished;
    entry.m_publicationCount = 1;
    t.expect(entry.m_handle == 0x42 && entry.m_sourceMapOrdinal == 7
                 && entry.m_publicationCount == 1
                 && entry.m_disposition == DRW_DwgFrameDisposition::Published,
             "frame coverage entry retains source identity and one publication");

    const auto carrierValue = [](DRW_DwgFramePublication::Carrier carrier) {
        return static_cast<unsigned int>(carrier);
    };
    t.expect(carrierValue(DRW_DwgFramePublication::Carrier::Typed)
                 != carrierValue(DRW_DwgFramePublication::Carrier::Raw)
                 && carrierValue(DRW_DwgFramePublication::Carrier::Raw)
                        != carrierValue(DRW_DwgFramePublication::Carrier::TypedAndRaw)
                 && carrierValue(DRW_DwgFramePublication::Carrier::TypedAndRaw)
                        != carrierValue(DRW_DwgFramePublication::Carrier::Control),
             "frame publication carrier taxonomy remains one-valued");
}

void testAcisBoundaries(TestContext& t) {
    const std::vector<std::uint8_t> bytes = minimalSab();
    DRW_SabData sab;
    t.expect(drw_parseSab(bytes.data(), bytes.size(), sab),
             "SAB parser accepts local terminal-record vector");
    t.expect(sab.header.signature == "ACIS BinaryFile"
                 && sab.records.size() == 1
                 && sab.records.front().type == "End-of-ACIS-data",
             "SAB parser retains header and terminal marker");
    const DRW_AcisModel model = drw_buildAcisModel(sab);
    t.expect(model.nodes.size() == 1
                 && model.nodesOfType("End-of-ACIS-data").empty(),
             "ACIS graph excludes terminal marker from typed node lookup");

    const std::vector<std::uint8_t> zeroCount21500 =
        zeroCountAcisSab21500();
    DRW_SabData zeroCount21500Sab;
    DRW_SabParseOutcome zeroCount21500Outcome;
    t.expect(drw_parseSabWithOutcome(zeroCount21500.data(),
                                     zeroCount21500.size(),
                                     zeroCount21500Sab,
                                     zeroCount21500Outcome)
                 && zeroCount21500Outcome.complete
                 && zeroCount21500Outcome.terminalRecordSeen
                 && !zeroCount21500Outcome.recordCountKnown
                 && zeroCount21500Sab.header.version == 21500
                 && zeroCount21500Sab.records.size() == 1u
                 && zeroCount21500Sab.records.back().type
                        == "End-of-ACIS-data",
             "ACIS 21500 zero record count requires and accepts terminal framing");

    std::vector<std::uint8_t> truncated = bytes;
    // Removing only RecordEnd is valid for the terminal marker at EOF; cut
    // into the marker itself so the parser must reject the incomplete type.
    truncated.resize(truncated.size() - 2);
    DRW_SabData rejected;
    t.expect(!drw_parseSab(truncated.data(), truncated.size(), rejected)
                 && rejected.records.empty(),
             "SAB parser clears output on truncated record");
    DRW_AcisBrep wire;
    t.expect(!drw_decodeAcisWireframe(truncated, wire) && wire.empty(),
             "ACIS wireframe decoder fails closed on malformed SAB");

    const std::vector<std::uint8_t> asmBytes = minimalSab("ASM BinaryFile4");
    DRW_AcisBrep asmWire;
    DRW_SabHeader asmHeader;
    DRW_SabParseOutcome asmOutcome;
    t.expect(drw_decodeAcisWireframeWithHeader(
                 std::vector<unsigned char>(asmBytes.begin(), asmBytes.end()),
                 asmWire, asmHeader, asmOutcome)
                 && asmOutcome.complete
                 && asmHeader.signature == "ASM BinaryFile4"
                 && asmWire.empty(),
             "linear SAB signature scan retains ASM header decoding");

    const std::vector<std::uint8_t> shiftedAsmBytes =
        shiftSabBits(asmBytes, 5u);
    DRW_AcisBrep shiftedAsmWire;
    DRW_SabHeader shiftedAsmHeader;
    DRW_SabParseOutcome shiftedAsmOutcome;
    t.expect(drw_decodeAcisWireframeWithHeader(
                 std::vector<unsigned char>(shiftedAsmBytes.begin(),
                                            shiftedAsmBytes.end()),
                 shiftedAsmWire, shiftedAsmHeader, shiftedAsmOutcome)
                 && shiftedAsmOutcome.complete
                 && shiftedAsmHeader.signature == "ASM BinaryFile4",
             "linear SAB signature scan retains bit-shifted ASM decoding");

    std::vector<unsigned char> mixedSignatures {
        'A', 'S', 'M', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e', '4', 0
    };
    mixedSignatures.insert(mixedSignatures.end(), bytes.begin(), bytes.end());
    DRW_AcisBrep preferredWire;
    DRW_SabHeader preferredHeader;
    DRW_SabParseOutcome preferredOutcome;
    t.expect(drw_decodeAcisWireframeWithHeader(
                 mixedSignatures, preferredWire, preferredHeader,
                 preferredOutcome)
                 && preferredOutcome.complete
                 && preferredHeader.signature == "ACIS BinaryFile"
                 && preferredOutcome.sourceByteCount == bytes.size(),
             "SAB signature precedence prefers ACIS over an earlier ASM marker");
}

void testAcisWireframeHeaderProjection(TestContext& t) {
    const std::vector<std::uint8_t> mmBytes = vertexSab(21800u, 0u, 0u, 1.0);
    const std::vector<std::uint8_t> inchBytes =
        vertexSab(21800u, 0u, 0u, 25.4);
    DRW_AcisBrep mmProjection;
    DRW_AcisBrep inchProjection;
    DRW_SabHeader mmHeader;
    DRW_SabHeader inchHeader;
    DRW_SabParseOutcome mmOutcome;
    DRW_SabParseOutcome inchOutcome;
    const DRW_SabParseLimits limits;
    const bool decodedMm = drw_decodeAcisWireframeWithHeader(
        std::vector<unsigned char>(mmBytes.begin(), mmBytes.end()),
        mmProjection, mmHeader, mmOutcome, limits);
    const bool decodedInch = drw_decodeAcisWireframeWithHeader(
        std::vector<unsigned char>(inchBytes.begin(), inchBytes.end()),
        inchProjection, inchHeader, inchOutcome, limits);
    t.expect(decodedMm && decodedInch && mmOutcome.complete
                 && inchOutcome.complete
                 && mmHeader.signature == "ACIS BinaryFile"
                 && inchHeader.signature == "ACIS BinaryFile"
                 && mmHeader.version == 21800
                 && inchHeader.version == 21800
                 && mmHeader.unitsInMm == 1.0
                 && inchHeader.unitsInMm == 25.4,
             "ACIS wireframe header API returns the exact source unit metadata");
    t.expect(mmProjection.vertices.size() == 1u
                 && inchProjection.vertices.size() == 1u
                 && mmProjection.vertices[0].valid
                 && inchProjection.vertices[0].valid
                 && mmProjection.vertices[0].point.x == 1.0
                 && mmProjection.vertices[0].point.y == 2.0
                 && mmProjection.vertices[0].point.z == 3.0
                 && inchProjection.vertices[0].point.x == 1.0
                 && inchProjection.vertices[0].point.y == 2.0
                 && inchProjection.vertices[0].point.z == 3.0,
             "ACIS wireframe projection does not scale coordinates from header metadata");

    std::vector<unsigned char> truncated(mmBytes.begin(), mmBytes.end());
    truncated.resize(truncated.size() - 2u);
    DRW_AcisBrep rejectedProjection;
    DRW_SabHeader rejectedHeader;
    rejectedHeader.productId = "stale";
    rejectedHeader.unitsInMm = 25.4;
    DRW_SabParseOutcome rejectedOutcome;
    t.expect(!drw_decodeAcisWireframeWithHeader(
                 truncated, rejectedProjection, rejectedHeader,
                 rejectedOutcome, limits)
                 && rejectedProjection.empty()
                 && rejectedHeader.signature.empty()
                 && rejectedHeader.productId.empty()
                 && rejectedHeader.unitsInMm == 1.0,
             "ACIS header API clears both outputs after malformed input");
}

void testAcis21800ProfileFraming(TestContext& t) {
    const std::vector<std::uint8_t> bytes = vertexSab(21800u, 0u);
    DRW_SabData sab;
    const bool parsed = drw_parseSab(bytes.data(), bytes.size(), sab);
    t.expect(parsed && sab.header.signature == "ACIS BinaryFile"
                 && sab.header.version == 21800
                 && sab.header.numRecords == 0
                 && sab.records.size() == 3u
                 && sab.records.back().type == "End-of-ASM-data",
             "ACIS 21800 count-zero stream is bounded by its terminal record");
    DRW_SabData completeCountless;
    DRW_SabParseOutcome completeOutcome;
    const bool parsedWithOutcome = drw_parseSabWithOutcome(
        bytes.data(), bytes.size(), completeCountless, completeOutcome);
    t.expect(parsedWithOutcome && completeOutcome.complete
                 && completeOutcome.sourceByteCount == bytes.size()
                 && completeOutcome.consumedByteCount == bytes.size()
                 && completeOutcome.trailingByteCount == 0u
                 && completeOutcome.terminalRecordSeen
                 && !completeOutcome.recordCountKnown
                 && !completeOutcome.recordCountMatched,
             "SAB outcome reports complete zero-count stream span");

    DRW_AcisBrep projection;
    t.expect(parsed
                 && drw_decodeAcisWireframe(bytes, projection)
                 && projection.vertices.size() == 1u
                 && projection.vertices.front().valid
                 && acisCoordNear(projection.vertices.front().point, 1, 2, 3),
             "ACIS 21800 count-zero stream reaches the finite local vertex projection");

    const std::vector<std::uint8_t> countedBytes = vertexSab(21800u, 3u);
    DRW_SabData counted;
    t.expect(drw_parseSab(countedBytes.data(), countedBytes.size(), counted)
                 && counted.records.size() == 3u
                 && counted.records.back().type == "End-of-ASM-data",
             "ACIS 21800 positive count matches records through terminal");

    const auto rejects = [&t](const std::vector<std::uint8_t>& malformed,
                              const char* label) {
        DRW_SabData rejected;
        rejected.header.version = 42;
        rejected.records.push_back(acisRecord("stale", {}));
        t.expect(!drw_parseSab(malformed.data(), malformed.size(), rejected)
                     && rejected.records.empty()
                     && rejected.header.signature.empty(),
                 label);
    };
    rejects(vertexSab(21700u, 0u),
            "SAB count-zero exception is not inferred for another profile");
    rejects(vertexSab(21800u, UINT32_MAX),
            "SAB negative record count is rejected");
    rejects(vertexSab(21800u, 2u),
            "SAB nonzero record count must match all parsed records");

    std::vector<std::uint8_t> asmCountZero = vertexSab(21800u, 0u);
    const std::string asmSignature = "ASM BinaryFile4";
    std::copy(asmSignature.begin(), asmSignature.end(), asmCountZero.begin());
    rejects(asmCountZero,
            "ACIS 21800 zero-count exception is not inferred for ASM signature");

    // Remove the complete terminal entity-type record for this negative.
    const std::string terminalMarker = "End-of-ASM-data";
    const std::size_t terminalRecordSize =
        2u + terminalMarker.size() + 1u;
    std::vector<std::uint8_t> unterminated = bytes;
    unterminated.resize(unterminated.size() - terminalRecordSize);
    rejects(unterminated,
            "SAB count-zero profile requires an explicit terminal record");
    DRW_SabData missingTerminalPrefix;
    DRW_SabParseOutcome missingTerminalOutcome;
    t.expect(drw_parseSabWithOutcome(
                 unterminated.data(), unterminated.size(),
                 missingTerminalPrefix, missingTerminalOutcome)
                 && !missingTerminalOutcome.complete
                 && !missingTerminalOutcome.terminalRecordSeen
                 && missingTerminalOutcome.consumedByteCount
                        == unterminated.size()
                 && missingTerminalOutcome.trailingByteCount == 0u
                 && missingTerminalPrefix.records.size() == 2u,
             "SAB prefix API marks unknown-count EOF without terminal incomplete");

    std::vector<std::uint8_t> countedWithoutTerminal =
        vertexSab(21800u, 2u);
    countedWithoutTerminal.resize(
        countedWithoutTerminal.size() - terminalRecordSize);
    DRW_SabData countedWithoutMarker;
    DRW_SabParseOutcome countedWithoutMarkerOutcome;
    t.expect(drw_parseSabWithOutcome(
                 countedWithoutTerminal.data(),
                 countedWithoutTerminal.size(), countedWithoutMarker,
                 countedWithoutMarkerOutcome)
                 && countedWithoutMarkerOutcome.complete
                 && countedWithoutMarkerOutcome.recordCountKnown
                 && countedWithoutMarkerOutcome.recordCountMatched
                 && !countedWithoutMarkerOutcome.terminalRecordSeen,
             "positive exact-count EOF remains admitted pending profile evidence");

    std::vector<std::uint8_t> trailing = bytes;
    trailing.push_back(0xFFu);
    DRW_SabData trailingPrefix;
    DRW_SabParseOutcome trailingOutcome;
    const bool trailingParsed = drw_parseSabWithOutcome(
        trailing.data(), trailing.size(), trailingPrefix, trailingOutcome);
    t.expect(trailingParsed && !trailingOutcome.complete
                 && trailingOutcome.sourceByteCount == trailing.size()
                 && trailingOutcome.consumedByteCount == bytes.size()
                 && trailingOutcome.trailingByteCount == 1u
                 && trailingOutcome.terminalRecordSeen
                 && !trailingOutcome.recordCountKnown
                 && !trailingOutcome.recordCountMatched
                 && trailingPrefix.records.size() == 3u,
             "SAB prefix API reports terminal and exact suffix span");
    rejects(trailing,
            "SAB count-zero profile rejects bytes after its terminal record");
    DRW_AcisBrep trailingProjection;
    DRW_SabParseOutcome projectionOutcome;
    t.expect(drw_decodeAcisWireframeWithOutcome(
                 trailing, trailingProjection, projectionOutcome)
                 && !projectionOutcome.complete
                 && projectionOutcome.trailingByteCount == 1u
                 && trailingProjection.vertices.size() == 1u,
             "SAB prefix projection carries an explicit incomplete span outcome");
    DRW_AcisBrep strictTrailingProjection;
    t.expect(!drw_decodeAcisWireframe(trailing, strictTrailingProjection)
                 && strictTrailingProjection.empty(),
             "legacy SAB projection refuses an unconsumed suffix");

    std::vector<std::uint8_t> countedTrailing = countedBytes;
    countedTrailing.push_back(0xFFu);
    DRW_SabData countedTrailingPrefix;
    DRW_SabParseOutcome countedTrailingOutcome;
    t.expect(drw_parseSabWithOutcome(
                 countedTrailing.data(), countedTrailing.size(),
                 countedTrailingPrefix, countedTrailingOutcome)
                 && !countedTrailingOutcome.complete
                 && countedTrailingOutcome.recordCountKnown
                 && countedTrailingOutcome.recordCountMatched
                 && countedTrailingOutcome.terminalRecordSeen
                 && countedTrailingOutcome.consumedByteCount
                        == countedBytes.size()
                 && countedTrailingOutcome.trailingByteCount == 1u,
             "positive-count SAB reports an unconsumed terminal suffix");
    rejects(countedTrailing,
            "ACIS 21800 positive-count profile rejects trailing bytes");

    std::vector<std::uint8_t> missingRecordEnd = bytes;
    missingRecordEnd.pop_back();
    DRW_SabData terminalAtEof;
    t.expect(drw_parseSab(missingRecordEnd.data(), missingRecordEnd.size(),
                          terminalAtEof)
                 && terminalAtEof.records.size() == 3u
                 && terminalAtEof.records.back().type == "End-of-ASM-data",
             "SAB count-zero profile accepts terminal marker at exact EOF");

    std::vector<std::uint8_t> countedMissingRecordEnd = countedBytes;
    countedMissingRecordEnd.pop_back();
    DRW_SabData countedTerminalAtEof;
    t.expect(drw_parseSab(countedMissingRecordEnd.data(),
                          countedMissingRecordEnd.size(),
                          countedTerminalAtEof)
                 && countedTerminalAtEof.records.size() == 3u
                 && countedTerminalAtEof.records.back().type
                        == "End-of-ASM-data",
             "ACIS 21800 positive-count profile accepts terminal at exact EOF");
}

void testAcis21500PrefixedBodyAndPcurveControls(
    TestContext& t,
    const std::array<double, 12>& expectedBodyTransformComponents) {
    const std::vector<std::uint8_t> body21500Bytes =
        rootedVertexBodySab(1u, false, 21500u);
    DRW_SabData body21500Sab;
    const bool body21500Parsed = drw_parseSab(
        body21500Bytes.data(), body21500Bytes.size(), body21500Sab);
    const DRW_AcisModel body21500Model = drw_buildAcisModel(body21500Sab);
    DRW_AcisBrep unrooted21500;
    const bool unrooted21500Parsed = body21500Parsed
        && drw_extractAcisWireframe(body21500Model, unrooted21500);
    t.expect(unrooted21500Parsed && unrooted21500.faces.size() == 1u
                 && unrooted21500.faces.front().hasSense
                 && !unrooted21500.faces.front().senseReversed
                 && unrooted21500.faces.front().hasDoubleSided
                 && unrooted21500.faces.front().doubleSided
                 && unrooted21500.faces.front().hasContainment
                 && unrooted21500.faces.front().containmentIn,
             "ACIS 21500 generic projection preserves bounded face sense and sidedness flags");
    DRW_AcisModel wrongWidth21500 = body21500Model;
    const auto wrongWidthFace = std::find_if(
        wrongWidth21500.nodes.begin(), wrongWidth21500.nodes.end(),
        [](const DRW_AcisNode& node) { return node.type == "face"; });
    if (wrongWidthFace != wrongWidth21500.nodes.end()
        && !wrongWidthFace->refs.empty())
        wrongWidthFace->refs.pop_back();
    DRW_AcisBrep wrongWidth21500Projection;
    t.expect(wrongWidthFace != wrongWidth21500.nodes.end()
                 && drw_extractAcisWireframe(
                        wrongWidth21500, wrongWidth21500Projection)
                 && !wrongWidth21500Projection.faces.empty()
                 && !wrongWidth21500Projection.faces.front().hasSense
                 && !wrongWidth21500Projection.faces.front().hasDoubleSided,
             "ACIS 21500 generic projection does not apply face flag roles to a different row width");
    std::vector<DRW_AcisBodyProjection> bodies21500;
    DRW_AcisRootedProjectionReport report21500;
    const bool projected21500 = body21500Parsed
        && drw_extractAcisBodyWireframes(
            body21500Model, bodies21500, report21500);
    const auto body21500LumpLink = bodies21500.empty()
        ? std::vector<DRW_AcisBodyGraphLink>::const_iterator()
        : std::find_if(
              bodies21500.front().graphLinks.begin(),
              bodies21500.front().graphLinks.end(),
              [](const DRW_AcisBodyGraphLink& link) {
                  return link.sourceNodeIndex == 0
                      && link.targetNodeIndex == 1;
              });
    t.expect(body21500Parsed && body21500Sab.header.version == 21500
                 && body21500Model.nodes.size() == 15u
                 && body21500Model.nodes.front().refs.size() == 5u
                 && projected21500 && bodies21500.size() == 1u
                 && report21500.bodyCount == 1u
                 && bodies21500.front().bodyGraphProjected
                 && bodies21500.front().bodyNodeIndex == 0
                 && body21500LumpLink
                        != bodies21500.front().graphLinks.end()
                 && body21500LumpLink->pointerOrdinal == 2u
                 && bodies21500.front().bodyTransformNodeIndex == 13
                 && bodies21500.front().report.bodyTransformPresent
                 && bodies21500.front().transform.pointerResolved
                 && bodies21500.front().transform.rawLiteralPresent
                 && bodies21500.front().transform.rawLiteral
                        == "1 0 0 0 1 0 0 0 1 0 0 0"
                 && bodies21500.front().transform.rawLiteralTokenIndex == 3u
                 && bodies21500.front().transform.candidateComponentsPresent
                 && bodies21500.front().transform.candidateComponents
                        == expectedBodyTransformComponents
                 && bodies21500.front().transform.state
                        == DRW_AcisTransformState::ParsedUnapplied
                 && !bodies21500.front().report.bodyTransformsApplied
                 && !bodies21500.front().report.sourceUnitScaleApplied
                 && bodies21500.front().wireframe.vertices.size() == 2u
                 && bodies21500.front().wireframe.faces.size() == 1u
                 && bodies21500.front().wireframe.faces.front().hasSense
                 && !bodies21500.front().wireframe.faces.front().senseReversed
                 && bodies21500.front().wireframe.faces.front().hasDoubleSided
                 && bodies21500.front().wireframe.faces.front().doubleSided
                 && bodies21500.front().wireframe.faces.front().hasContainment
                 && bodies21500.front().wireframe.faces.front().containmentIn
                 && bodies21500.front().wireframe.faces.front().loops.size()
                        == 1u
                 && bodies21500.front().wireframe.faces.front().loops.front()
                        .coedgeRingClosed
                 && bodies21500.front().wireframe.faces.front().loops.front()
                        .coedgeLinksReciprocal
                 && bodies21500.front().wireframe.faces.front().loops.front()
                        .hasCoedgeEndpointChainObservation
                 && !bodies21500.front().wireframe.faces.front().loops.front()
                        .coedgeEndpointChainContinuous
                 && bodies21500.front().wireframe.faces.front().loops.front()
                        .coedgeEndpointDiscontinuityCount == 1u
                 && acisCoordNear(
                        bodies21500.front().wireframe.vertices[0].point,
                        1, 2, 3)
                 && acisCoordNear(
                        bodies21500.front().wireframe.vertices[1].point,
                        4, 5, 6),
             "ACIS 21500 exact prefixed record rows project a bounded rooted body graph");

    const auto with21500PCurve = [](DRW_AcisModel model,
                                    bool includeCurveDependency) {
        const auto coedge = std::find_if(
            model.nodes.begin(), model.nodes.end(),
            [](const DRW_AcisNode& node) { return node.type == "coedge"; });
        if (coedge == model.nodes.end() || coedge->refs.size() != 8u)
            return DRW_AcisModel();
        const int pcurveIndex = static_cast<int>(model.nodes.size() - 1u);
        const int curveIndex = pcurveIndex + 1;
        std::size_t pointerOrdinal = 0u;
        bool coedgePointerUpdated = false;
        for (DRW_SabToken& token : coedge->record.tokens) {
            if (token.tag != DRW_SabTag::Pointer)
                continue;
            if (pointerOrdinal++ == 7u) {
                token.ival = pcurveIndex;
                coedgePointerUpdated = true;
                break;
            }
        }
        if (!coedgePointerUpdated)
            return DRW_AcisModel();
        coedge->refs[7] = pcurveIndex;

        const auto makeRecord = [](const std::string& type, int entityId,
                                   const std::vector<int>& bodyPointers) {
            DRW_AcisNode node;
            node.type = type;
            node.record.type = type;
            DRW_SabToken typeToken;
            typeToken.tag = DRW_SabTag::EntityType;
            typeToken.sval = type;
            node.record.tokens.push_back(typeToken);
            DRW_SabToken attributePointer;
            attributePointer.tag = DRW_SabTag::Pointer;
            attributePointer.ival = -1;
            node.record.tokens.push_back(attributePointer);
            DRW_SabToken idToken;
            idToken.tag = DRW_SabTag::Int;
            idToken.ival = entityId;
            node.record.tokens.push_back(idToken);
            node.refs.push_back(-1);
            for (int pointer : bodyPointers) {
                DRW_SabToken pointerToken;
                pointerToken.tag = DRW_SabTag::Pointer;
                pointerToken.ival = pointer;
                node.record.tokens.push_back(pointerToken);
                node.refs.push_back(pointer);
            }
            return node;
        };
        std::vector<int> pcurveBodyPointers {-1};
        if (includeCurveDependency)
            pcurveBodyPointers.push_back(curveIndex);
        DRW_AcisNode pcurve = makeRecord(
            "pcurve", pcurveIndex + 1, pcurveBodyPointers);
        DRW_AcisNode curve = makeRecord("intcurve-curve", curveIndex + 1,
                                        {-1});
        const auto terminal = model.nodes.end() - 1;
        model.nodes.insert(terminal, std::move(pcurve));
        model.nodes.insert(model.nodes.end() - 1, std::move(curve));
        for (std::size_t index = 0u; index < model.nodes.size(); ++index)
            model.nodes[index].index = static_cast<int>(index);
        return model;
    };
    DRW_AcisModel pcurve21500Model =
        with21500PCurve(body21500Model, true);
    std::vector<DRW_AcisBodyProjection> pcurve21500Bodies;
    DRW_AcisRootedProjectionReport pcurve21500Report;
    const bool pcurve21500Projected = !pcurve21500Model.nodes.empty()
        && drw_extractAcisBodyWireframes(
            pcurve21500Model, pcurve21500Bodies, pcurve21500Report);
    const int pcurve21500Index = static_cast<int>(pcurve21500Model.nodes.size()
                                                  - 3u);
    const int pcurveCurve21500Index = pcurve21500Index + 1;
    const bool pcurveCurveLink = !pcurve21500Bodies.empty()
        && std::find_if(
               pcurve21500Bodies.front().graphLinks.begin(),
               pcurve21500Bodies.front().graphLinks.end(),
               [pcurve21500Index, pcurveCurve21500Index](
                   const DRW_AcisBodyGraphLink& link) {
                   return link.sourceNodeIndex == pcurve21500Index
                       && link.pointerOrdinal == 2u
                       && link.targetNodeIndex == pcurveCurve21500Index;
               }) != pcurve21500Bodies.front().graphLinks.end();
    t.expect(pcurve21500Projected && pcurve21500Bodies.size() == 1u
                 && pcurve21500Bodies.front().report
                        .unsupportedPCurveNodeCount == 1u
                 && pcurve21500Bodies.front().report
                        .unsupportedCurveNodeCount == 1u
                 && pcurveCurveLink,
             "ACIS 21500 rooted projection closes the bounded pcurve-to-intcurve reference while retaining both as unsupported semantics");

    DRW_AcisModel nullPcurveDependency21500 =
        with21500PCurve(body21500Model, false);
    std::vector<DRW_AcisBodyProjection> nullPcurveBodies21500;
    DRW_AcisRootedProjectionReport nullPcurveReport21500;
    const bool nullPcurveProjected21500 =
        !nullPcurveDependency21500.nodes.empty()
        && drw_extractAcisBodyWireframes(
            nullPcurveDependency21500, nullPcurveBodies21500,
            nullPcurveReport21500);
    t.expect(nullPcurveProjected21500
                 && nullPcurveBodies21500.size() == 1u
                 && nullPcurveBodies21500.front().report
                        .unsupportedPCurveNodeCount == 1u
                 && nullPcurveBodies21500.front().report
                        .unsupportedCurveNodeCount == 0u,
             "ACIS 21500 rooted projection accepts a bounded pcurve row with a null optional curve dependency");

    DRW_AcisModel malformedPcurve21500 =
        with21500PCurve(body21500Model, false);
    const auto malformedPcurve = std::find_if(
        malformedPcurve21500.nodes.begin(), malformedPcurve21500.nodes.end(),
        [](const DRW_AcisNode& node) { return node.type == "pcurve"; });
    if (malformedPcurve != malformedPcurve21500.nodes.end()) {
        malformedPcurve->refs.pop_back();
        malformedPcurve->record.tokens.pop_back();
    }
    std::vector<DRW_AcisBodyProjection> rejectedPcurve21500;
    DRW_AcisRootedProjectionReport rejectedPcurve21500Report;
    t.expect(malformedPcurve != malformedPcurve21500.nodes.end()
                 && !drw_extractAcisBodyWireframes(
                     malformedPcurve21500, rejectedPcurve21500,
                     rejectedPcurve21500Report)
                 && rejectedPcurve21500.empty()
                 && rejectedPcurve21500Report.failure
                        == DRW_AcisProjectionFailure::InvalidModel,
             "ACIS 21500 rooted projection refuses a truncated pcurve pointer row atomically");

    DRW_AcisModel wrongPcurveDependency21500 = pcurve21500Model;
    const auto wrongPcurve = std::find_if(
        wrongPcurveDependency21500.nodes.begin(),
        wrongPcurveDependency21500.nodes.end(),
        [](const DRW_AcisNode& node) { return node.type == "pcurve"; });
    if (wrongPcurve != wrongPcurveDependency21500.nodes.end()) {
        wrongPcurve->refs.back() = pcurve21500Model.nodes.front().index;
        wrongPcurve->record.tokens.back().ival =
            pcurve21500Model.nodes.front().index;
    }
    std::vector<DRW_AcisBodyProjection> rejectedPcurveDependency21500;
    DRW_AcisRootedProjectionReport rejectedPcurveDependency21500Report;
    t.expect(wrongPcurve != wrongPcurveDependency21500.nodes.end()
                 && !drw_extractAcisBodyWireframes(
                     wrongPcurveDependency21500,
                     rejectedPcurveDependency21500,
                     rejectedPcurveDependency21500Report)
                 && rejectedPcurveDependency21500.empty()
                 && rejectedPcurveDependency21500Report.failure
                        == DRW_AcisProjectionFailure::InvalidModel,
             "ACIS 21500 rooted projection refuses a pcurve dependency of the wrong record type atomically");

    DRW_AcisModel bad21500Attribute = body21500Model;
    bad21500Attribute.nodes.front().refs.front() = 1;
    std::vector<DRW_AcisBodyProjection> rejected21500;
    DRW_AcisRootedProjectionReport rejected21500Report;
    t.expect(!drw_extractAcisBodyWireframes(
                 bad21500Attribute, rejected21500, rejected21500Report)
                 && rejected21500.empty()
                 && rejected21500Report.failure
                        == DRW_AcisProjectionFailure::InvalidModel,
             "ACIS 21500 rooted projection refuses an attribute-pointer mismatch atomically");

}

void testSab21800RecordHeaderAlignment(TestContext& t) {
    const std::vector<std::uint8_t> nullAttributeBytes =
        vertexSab(21800u, 3u);
    DRW_SabData nullAttributeSab;
    const bool nullAttributeParsed = drw_parseSab(
        nullAttributeBytes.data(), nullAttributeBytes.size(),
        nullAttributeSab);
    const DRW_AcisModel nullAttributeModel =
        drw_buildAcisModel(nullAttributeSab);
    DRW_AcisBrep nullAttributeWireframe;
    t.expect(nullAttributeParsed && nullAttributeSab.records.size() == 3u
                 && nullAttributeSab.records[0].tokens.size() == 4u
                 && nullAttributeSab.records[0].tokens[1].tag
                        == DRW_SabTag::Pointer
                 && nullAttributeSab.records[0].tokens[1].ival == -1
                 && nullAttributeSab.records[0].tokens[2].ival == 101
                 && nullAttributeModel.nodes.size() == 3u
                 && nullAttributeModel.nodes[0].refs.empty()
                 && nullAttributeModel.nodes[1].refs
                        == std::vector<int>({0})
                 && drw_extractAcisWireframe(
                        nullAttributeModel, nullAttributeWireframe)
                 && nullAttributeWireframe.vertices.size() == 1u
                 && acisCoordNear(
                        nullAttributeWireframe.vertices[0].point, 1, 2, 3),
             "SAB 21800 null attribute pointer preserves semantic offset and graph refs");

    const std::vector<std::uint8_t> bytes =
        vertexSab(21800u, 3u, 0u, 1.0, 77, 88);
    DRW_SabData sab;
    const bool parsed = drw_parseSab(bytes.data(), bytes.size(), sab);
    t.expect(parsed && sab.records.size() == 3u
                 && sab.records[0].tokens.size() == 4u
                 && sab.records[0].tokens[0].tag == DRW_SabTag::EntityType
                 && sab.records[0].tokens[0].sval == "point"
                 && sab.records[0].tokens[1].tag == DRW_SabTag::Pointer
                 && sab.records[0].tokens[1].ival == 77
                 && sab.records[0].tokens[2].tag == DRW_SabTag::Int
                 && sab.records[0].tokens[2].ival == 101
                 && sab.records[1].tokens[1].ival == 88
                 && sab.records[1].tokens[2].ival == 202,
             "SAB 21800 parser preserves type, attribute pointer, ID and data offset");

    const DRW_AcisModel model = drw_buildAcisModel(sab);
    t.expect(model.nodes.size() == 3u
                 && model.nodes[0].refs.empty()
                 && model.nodes[1].refs == std::vector<int>({0})
                 && model.nodes[1].record.tokens[1].ival == 88,
             "SAB 21800 model excludes attribute pointer from semantic refs");
    DRW_AcisBrep wireframe;
    t.expect(drw_extractAcisWireframe(model, wireframe)
                 && wireframe.vertices.size() == 1u
                 && wireframe.vertices.front().valid
                 && acisCoordNear(wireframe.vertices.front().point, 1, 2, 3),
             "SAB 21800 wire projection resolves point after shared record prefix");

    const std::vector<std::uint8_t> bodyBytes = rootedVertexBodySab();
    DRW_SabData bodySab;
    const bool bodyParsed = drw_parseSab(
        bodyBytes.data(), bodyBytes.size(), bodySab);
    const DRW_AcisModel bodyModel = drw_buildAcisModel(bodySab);
    std::vector<DRW_AcisBodyProjection> bodies;
    DRW_AcisRootedProjectionReport report;
    const bool projected = drw_extractAcisBodyWireframes(
        bodyModel, bodies, report);
    const std::array<double, 12> expectedBodyTransformComponents = {{
        1.0, 0.0, 0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 1.0, 0.0, 0.0, 0.0
    }};
    t.expect(bodyParsed && projected && bodies.size() == 1u
                 && report.bodyCount == 1u
                 && bodies.front().bodyNodeIndex == 0
                 && bodies.front().bodyGraphProjected
                 && bodies.front().wireframe.vertices.size() == 2u
                 && bodies.front().bodyTransformNodeIndex == 13
                 && bodies.front().transform.rawTokens.size() == 4u
                 && bodies.front().transform.rawTokens[0].tag
                        == DRW_SabTag::EntityType
                 && bodies.front().transform.rawTokens[0].sval == "transform"
                 && bodies.front().transform.rawTokens[1].ival == -1
                 && bodies.front().transform.rawTokens[2].tag
                        == DRW_SabTag::Int
                 && bodies.front().transform.rawTokens[2].ival == 14
                 && bodies.front().transform.rawLiteral
                        == "1 0 0 0 1 0 0 0 1 0 0 0"
                 && bodies.front().transform.rawLiteralTokenIndex == 3u
                 && bodies.front().transform.candidateComponentsPresent
                 && bodies.front().transform.candidateComponents
                        == expectedBodyTransformComponents
                 && bodies.front().transform.state
                        == DRW_AcisTransformState::ParsedUnapplied
                 && acisCoordNear(
                        bodies.front().wireframe.vertices[0].point,
                        1, 2, 3)
                 && acisCoordNear(
                        bodies.front().wireframe.vertices[1].point,
                        4, 5, 6),
             "SAB 21800 rooted body uses type-specific reference ordinals after shared prefix");

    testAcis21500PrefixedBodyAndPcurveControls(
        t, expectedBodyTransformComponents);

    const std::vector<std::uint8_t> twoBodyBytes = rootedVertexBodySab(2u);
    DRW_SabData twoBodySab;
    const bool twoBodyParsed = drw_parseSab(
        twoBodyBytes.data(), twoBodyBytes.size(), twoBodySab);
    const DRW_AcisModel twoBodyModel = drw_buildAcisModel(twoBodySab);
    std::vector<DRW_AcisBodyProjection> twoBodies;
    DRW_AcisRootedProjectionReport twoBodyReport;
    const bool twoBodiesProjected = drw_extractAcisBodyWireframes(
        twoBodyModel, twoBodies, twoBodyReport);
    t.expect(twoBodyParsed && twoBodiesProjected
                 && twoBodies.size() == 2u
                 && twoBodyReport.bodyCount == 2u
                 && twoBodyReport.multiplyRootedNodeCount == 0u
                 && twoBodies[0].bodyNodeIndex == 0u
                 && twoBodies[1].bodyNodeIndex == 14u
                 && twoBodies[0].bodyTransformNodeIndex == 13u
                 && twoBodies[1].bodyTransformNodeIndex == 27u
                 && twoBodies[0].bodyGraphProjected
                 && twoBodies[1].bodyGraphProjected
                 && twoBodies[0].wireframe.vertices.size() == 2u
                 && twoBodies[1].wireframe.vertices.size() == 2u
                 && acisCoordNear(
                        twoBodies[0].wireframe.vertices[0].point, 1, 2, 3)
                 && acisCoordNear(
                        twoBodies[1].wireframe.vertices[0].point, 101, 2, 3)
                 && twoBodies[0].transform.state
                        == DRW_AcisTransformState::ParsedUnapplied
                 && twoBodies[1].transform.state
                        == DRW_AcisTransformState::ParsedUnapplied
                 && twoBodies[0].transform.rawLiteralTokenIndex == 3u
                 && twoBodies[1].transform.rawLiteralTokenIndex == 3u
                 && twoBodies[0].transform.rawLiteral
                        == "1 0 0 0 1 0 0 0 1 0 0 0"
                 && twoBodies[1].transform.rawLiteral
                        == "1 0 0 0 1 0 0 0 1 100 0 0"
                 && twoBodies[0].transform.candidateComponentsPresent
                 && twoBodies[1].transform.candidateComponentsPresent
                 && twoBodies[0].transform.candidateComponents[9] == 0.0
                 && twoBodies[1].transform.candidateComponents[9] == 100.0
                 && !twoBodies[0].report.bodyTransformsApplied
                 && !twoBodies[1].report.bodyTransformsApplied
                 && !twoBodies[0].report.sourceUnitScaleApplied
                 && !twoBodies[1].report.sourceUnitScaleApplied,
             "SAB 21800 wire projection isolates two rooted bodies and preserves independent unapplied transforms");

    const std::vector<std::uint8_t> sharedBodyBytes =
        rootedVertexBodySab(2u, true);
    DRW_SabData sharedBodySab;
    const bool sharedBodyParsed = drw_parseSab(
        sharedBodyBytes.data(), sharedBodyBytes.size(), sharedBodySab);
    const DRW_AcisModel sharedBodyModel = drw_buildAcisModel(sharedBodySab);
    std::vector<DRW_AcisBodyProjection> sharedBodies;
    DRW_AcisRootedProjectionReport sharedBodyReport;
    const bool sharedBodiesProjected = drw_extractAcisBodyWireframes(
        sharedBodyModel, sharedBodies, sharedBodyReport);
    t.expect(sharedBodyParsed && sharedBodiesProjected
                 && sharedBodies.size() == 2u
                 && sharedBodyReport.bodyCount == 2u
                 && sharedBodyReport.multiplyRootedNodeCount == 1u
                 && sharedBodies[0].bodyGraphProjected
                 && sharedBodies[1].bodyGraphProjected
                 && sharedBodies[1].wireframe.vertices.size() == 2u
                 && acisCoordNear(
                        sharedBodies[0].wireframe.vertices[0].point,
                        1, 2, 3)
                 && acisCoordNear(
                        sharedBodies[1].wireframe.vertices[0].point,
                        1, 2, 3)
                 && std::find(sharedBodies[1].reachableNodeIndices.begin(),
                              sharedBodies[1].reachableNodeIndices.end(), 11)
                        != sharedBodies[1].reachableNodeIndices.end()
                 && sharedBodyReport.failure
                        == DRW_AcisProjectionFailure::NoFailure,
             "SAB 21800 parser-fed projection counts one point shared by two body roots");

    std::vector<std::uint8_t> malformed = bytes;
    const std::array<std::uint8_t, 7> pointType {{
        static_cast<std::uint8_t>(DRW_SabTag::EntityType), 5u,
        'p', 'o', 'i', 'n', 't'
    }};
    const auto point = std::search(malformed.begin(), malformed.end(),
                                   pointType.begin(), pointType.end());
    if (point != malformed.end())
        *(point + static_cast<std::ptrdiff_t>(pointType.size())) =
            static_cast<std::uint8_t>(DRW_SabTag::Int);
    DRW_SabData rejected;
    rejected.header.signature = "STALE";
    rejected.records.push_back(acisRecord("stale-record", {}));
    t.expect(point != malformed.end()
                 && !drw_parseSab(malformed.data(), malformed.size(), rejected)
                 && rejected.records.empty()
                 && rejected.header.signature.empty(),
             "SAB 21800 parser rejects malformed shared-header tag without guessing an offset");

    std::vector<std::uint8_t> malformedEntityId = bytes;
    const std::array<std::uint8_t, 8> pointAndAttributeTag {{
        static_cast<std::uint8_t>(DRW_SabTag::EntityType), 5u,
        'p', 'o', 'i', 'n', 't',
        static_cast<std::uint8_t>(DRW_SabTag::Pointer)
    }};
    const auto pointWithAttribute = std::search(
        malformedEntityId.begin(), malformedEntityId.end(),
        pointAndAttributeTag.begin(), pointAndAttributeTag.end());
    if (pointWithAttribute != malformedEntityId.end())
        *(pointWithAttribute + static_cast<std::ptrdiff_t>(
              pointAndAttributeTag.size() + sizeof(std::int32_t))) =
            static_cast<std::uint8_t>(DRW_SabTag::Pointer);
    DRW_SabData rejectedEntityId;
    rejectedEntityId.header.signature = "STALE";
    rejectedEntityId.records.push_back(acisRecord("stale-record", {}));
    t.expect(pointWithAttribute != malformedEntityId.end()
                 && !drw_parseSab(malformedEntityId.data(),
                                  malformedEntityId.size(), rejectedEntityId)
                 && rejectedEntityId.records.empty()
                 && rejectedEntityId.header.signature.empty(),
             "SAB 21800 parser rejects malformed entity-ID tag without guessing an offset");

    DRW_SabData callerBuilt;
    callerBuilt.header.signature = "ACIS BinaryFile";
    callerBuilt.header.version = 21800;
    callerBuilt.records.push_back(acisRecord("vertex", {acisPointer(1)}));
    callerBuilt.records.push_back(
        acisRecord("point", {acisLocation(9, 8, 7)}));
    const DRW_AcisModel callerBuiltModel = drw_buildAcisModel(callerBuilt);
    t.expect(callerBuiltModel.nodes.size() == 2u
                 && callerBuiltModel.nodes[0].refs == std::vector<int>({1}),
             "caller-built ACIS records retain the compatibility default offset zero");
}
}
