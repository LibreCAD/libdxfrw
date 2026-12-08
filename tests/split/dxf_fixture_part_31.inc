namespace {
void testDxfOriginTableContentFieldReplay(TestContext& t) {
    class HandleMappingInterface final : public dx_iface {
    public:
        std::map<std::uint32_t, std::uint32_t> remap;
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setHandleRemap(remap);
        }
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-field-source-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const auto replayPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-field-replay-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const auto reverseReplayPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-field-reverse-replay-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path source;
            std::filesystem::path replay;
            std::filesystem::path reverseReplay;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(source, error);
                std::filesystem::remove(replay, error);
                std::filesystem::remove(reverseReplay, error);
            }
        } cleanup{sourcePath, replayPath, reverseReplayPath};

        dx_data authored;
        DRW_Field field;
        field.handle = 0x740u;
        field.m_evaluatorId = "AcExpr";
        field.m_fieldCode = "%<test-expression>%";
        field.m_value.m_dataType = 4;
        field.m_value.m_value.addString(1, "42");
        authored.fields.push_back(field);
        DRW_Field secondField;
        secondField.handle = 0x741u;
        secondField.m_evaluatorId = "AcExpr";
        secondField.m_fieldCode = "%<second-test-expression>%";
        secondField.m_value.m_dataType = 4;
        secondField.m_value.m_value.addString(1, "84");
        authored.fields.push_back(secondField);

        DRW_TableContentObject tableContent;
        tableContent.handle = 0x724u;
        tableContent.m_parseComplete = true;
        tableContent.m_semanticContentComplete = true;
        tableContent.m_content.m_name = "field content";
        tableContent.m_content.m_description = "one field reference";
        tableContent.m_content.m_columns.emplace_back();
        tableContent.m_content.m_columns.front().m_name = "Field";
        DRW_TableCellContent scalar;
        scalar.m_type = 1;
        scalar.m_text = "scalar before field";
        scalar.m_value.m_dataType = 4;
        scalar.m_value.m_value.addString(1, scalar.m_text);
        DRW_TableCellContent reference;
        reference.m_type = 2;
        reference.m_handle = field.handle;
        DRW_TableCellContent secondReference;
        secondReference.m_type = 2;
        secondReference.m_handle = secondField.handle;
        DRW_TableColumn secondColumn;
        secondColumn.m_name = "Second field";
        tableContent.m_content.m_columns.push_back(secondColumn);
        for (std::size_t rowIndex = 0u; rowIndex < 2u; ++rowIndex) {
            DRW_TableRow row;
            for (std::size_t columnIndex = 0u; columnIndex < 2u;
                 ++columnIndex) {
                DRW_TableCell cell;
                if (rowIndex == 0u && columnIndex == 0u) {
                    cell.m_contents.push_back(scalar);
                    cell.m_contents.push_back(reference);
                } else if (rowIndex == 0u && columnIndex == 1u) {
                    cell.m_contents.push_back(secondReference);
                } else if (rowIndex == 1u && columnIndex == 0u) {
                    cell.m_contents.push_back(reference);
                    DRW_TableCellContent middleScalar = scalar;
                    middleScalar.m_text = "inside cell";
                    middleScalar.m_value.m_value.addString(
                        1, middleScalar.m_text);
                    cell.m_contents.push_back(middleScalar);
                    cell.m_contents.push_back(secondReference);
                    cell.m_contents.push_back(reference);
                } else {
                    DRW_TableCellContent lastScalar = scalar;
                    lastScalar.m_text = "last cell";
                    lastScalar.m_value.m_value.addString(1, lastScalar.m_text);
                    cell.m_contents.push_back(lastScalar);
                }
                row.m_cells.push_back(std::move(cell));
            }
            tableContent.m_content.m_rows.push_back(std::move(row));
        }
        auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
        metadata->m_columns.resize(2u);
        for (auto& column : metadata->m_columns)
            column.m_style.m_type = 3;
        metadata->m_rows.resize(2u);
        for (std::size_t rowIndex = 0u; rowIndex < 2u; ++rowIndex) {
            auto& metadataRow = metadata->m_rows[rowIndex];
            metadataRow.m_scope.m_style.m_type = 2;
            metadataRow.m_cells.resize(2u);
            for (std::size_t columnIndex = 0u; columnIndex < 2u;
                 ++columnIndex) {
                auto& metadataCell = metadataRow.m_cells[columnIndex];
                metadataCell.m_scope.m_style.m_type = 1;
                metadataCell.m_contentFormats.resize(
                    tableContent.m_content.m_rows[rowIndex]
                        .m_cells[columnIndex].m_contents.size());
            }
        }
        metadata->m_tableStyle.m_type = 4;
        tableContent.m_dxfMetadata = std::move(metadata);
        authored.tableContents.push_back(std::move(tableContent));
        DRW_TableContentObject standaloneTableContent;
        standaloneTableContent.handle = 0x726u;
        standaloneTableContent.m_parseComplete = true;
        standaloneTableContent.m_semanticContentComplete = true;
        standaloneTableContent.m_content.m_name = "standalone field content";
        standaloneTableContent.m_content.m_description =
            "multiple references in one cell";
        standaloneTableContent.m_content.m_columns.emplace_back();
        standaloneTableContent.m_content.m_columns.front().m_name = "Fields";
        DRW_TableRow standaloneRow;
        DRW_TableCell standaloneCell;
        standaloneCell.m_contents.push_back(reference);
        DRW_TableCellContent standaloneMiddleScalar = scalar;
        standaloneMiddleScalar.m_text = "standalone middle";
        standaloneMiddleScalar.m_value.m_value.addString(
            1, standaloneMiddleScalar.m_text);
        standaloneCell.m_contents.push_back(standaloneMiddleScalar);
        standaloneCell.m_contents.push_back(secondReference);
        standaloneCell.m_contents.push_back(reference);
        standaloneRow.m_cells.push_back(std::move(standaloneCell));
        standaloneTableContent.m_content.m_rows.push_back(
            std::move(standaloneRow));
        auto standaloneMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        standaloneMetadata->m_columns.resize(1u);
        standaloneMetadata->m_columns.front().m_style.m_type = 3;
        standaloneMetadata->m_rows.resize(1u);
        standaloneMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        standaloneMetadata->m_rows.front().m_cells.resize(1u);
        standaloneMetadata->m_rows.front().m_cells.front()
            .m_scope.m_style.m_type = 1;
        standaloneMetadata->m_rows.front().m_cells.front()
            .m_contentFormats.resize(4u);
        standaloneMetadata->m_tableStyle.m_type = 4;
        standaloneTableContent.m_dxfMetadata = std::move(standaloneMetadata);
        authored.tableContents.push_back(std::move(standaloneTableContent));
        authored.standaloneTableContentPresent = true;
        authored.tableContentRetainedRecords = 2u;

        HandleMappingInterface sourceWriter;
        sourceWriter.remap = {{0x724u, 0x1724u}, {0x726u, 0x1726u},
                              {0x740u, 0x1740u}, {0x741u, 0x1741u}};
        const bool sourceWritten = sourceWriter.fileExport(
            sourcePath.string(), DRW::AC1027, binary, &authored, false);
        dx_iface sourceReader;
        dx_data imported;
        const bool sourceImported = sourceWritten
            && sourceReader.fileImport(sourcePath.string(), &imported, false);
        static constexpr std::array<int, 24> simpleFieldRawCodes{{
            5, 330, 100, 1, 2, 90, 97, 91, 92, 94, 95, 96,
            300, 93, 7, 93, 90, 1, 94, 300, 302, 304, 301, 98}};
        bool pairedRawProfile = sourceImported
            && imported.sourceFormat == dx_source_format::DXF
            && imported.sourceVersion == DRW::AC1027
            && imported.hasSingleSuccessfulFieldCarrierImport()
            && !imported.hasCompleteAutoCadFieldGraph()
            && imported.hasNamedObjectDictionary
            && imported.namedObjectDictionary.handle
                == DRW::DwgNamedObjectsDictionaryHandle
            && imported.tableContents.size() == 2u
            && imported.fields.size() == 2u
            && std::all_of(imported.fields.begin(), imported.fields.end(),
                [&imported](const DRW_Field& value) {
                    return value.parentHandle
                        == imported.namedObjectDictionary.handle;
                })
            && imported.fieldLists.empty() && imported.rawFields.size() == 2u
            && imported.rawFieldLists.empty()
            && imported.rawFields.front().handle == 0x1740u
            && imported.rawFields.front().parentHandle
                == imported.fields.front().parentHandle
            && imported.rawFields.front().m_version == DRW::AC1027
            && imported.rawFields.front().groups.size()
                == simpleFieldRawCodes.size();
        if (pairedRawProfile) {
            for (std::size_t index = 0u;
                 index < simpleFieldRawCodes.size(); ++index) {
                if (imported.rawFields.front().groups[index].code()
                    != simpleFieldRawCodes[index]) {
                    pairedRawProfile = false;
                    break;
                }
            }
        }
        t.expect(pairedRawProfile,
                 binary
                     ? "binary DXF FIELD has paired raw/typed identity and the selected childless schema"
                     : "ASCII DXF FIELD has paired raw/typed identity and the selected childless schema");
        const DRW_TableCell* importedCell = nullptr;
        for (const DRW_TableContentObject& content : imported.tableContents) {
            if (content.handle != 0x1724u
                || content.m_content.m_rows.size() != 2u
                || content.m_content.m_rows.front().m_cells.size() != 2u)
                continue;
            importedCell = &content.m_content.m_rows.front().m_cells.front();
        }
        const bool importedOrderedCellProfile = importedCell != nullptr
            && importedCell->m_contents.size() == 2u
            && importedCell->m_contents[0].m_type == 1
            && importedCell->m_contents[0].m_text == "scalar before field"
            && importedCell->m_contents[1].m_type == 2
            && importedCell->m_contents[1].m_handle == 0x1740u
            && imported.tableContents.front().m_content.m_rows[0]
                .m_cells[1].m_contents.front().m_handle == 0x1741u
            && imported.tableContents.front().m_content.m_rows[1]
                .m_cells[0].m_contents.size() == 4u
            && imported.tableContents.front().m_content.m_rows[1]
                .m_cells[0].m_contents[0].m_handle == 0x1740u
            && imported.tableContents.front().m_content.m_rows[1]
                .m_cells[0].m_contents[2].m_handle == 0x1741u
            && imported.tableContents.front().m_content.m_rows[1]
                .m_cells[0].m_contents[3].m_handle == 0x1740u;
        t.expect(importedOrderedCellProfile,
                 binary
                     ? "binary source TABLECONTENT preserves scalar-then-FIELD input order and identity"
                     : "ASCII source TABLECONTENT preserves scalar-then-FIELD input order and identity");
        DRW_TableContentObject* importedStandaloneContent = nullptr;
        for (DRW_TableContentObject& content : imported.tableContents) {
            if (content.handle == 0x1726u)
                importedStandaloneContent = &content;
        }
        bool importedStandaloneFieldProfile =
            importedStandaloneContent != nullptr
            && importedStandaloneContent->m_content.m_columns.size() == 1u
            && importedStandaloneContent->m_content.m_rows.size() == 1u
            && importedStandaloneContent->m_content.m_rows.front()
                .m_cells.size() == 1u;
        if (importedStandaloneFieldProfile) {
            const auto& contents = importedStandaloneContent->m_content
                .m_rows.front().m_cells.front().m_contents;
            importedStandaloneFieldProfile = contents.size() == 4u
                && contents[0].m_type == 2
                && contents[0].m_handle == 0x1740u
                && contents[1].m_type == 1
                && contents[1].m_text == "standalone middle"
                && contents[2].m_type == 2
                && contents[2].m_handle == 0x1741u
                && contents[3].m_type == 2
                && contents[3].m_handle == 0x1740u;
        }
        t.expect(importedStandaloneFieldProfile,
                 binary
                     ? "binary DXF-origin standalone TABLECONTENT preserves multiple FIELD identities"
                     : "ASCII DXF-origin standalone TABLECONTENT preserves multiple FIELD identities");

        HandleMappingInterface replayWriter;
        replayWriter.remap = {{0x1724u, 0x2724u}, {0x1726u, 0x2726u},
                              {0x1740u, 0x2740u}, {0x1741u, 0x2741u}};
        const std::string sentinel = "preserve FIELD replay destination";
        {
            std::ofstream output(replayPath, std::ios::binary);
            output.write(sentinel.data(),
                         static_cast<std::streamsize>(sentinel.size()));
        }
        bool sourceIdentityMutationRefused = false;
        if (!imported.fields.empty()) {
            imported.fields.front().handle = 0x1741u;
            sourceIdentityMutationRefused = !replayWriter.fileExport(
                replayPath.string(), DRW::AC1027, binary, &imported, false);
            imported.fields.front().handle = 0x1740u;
        }
        std::ifstream refusedInput(replayPath, std::ios::binary);
        const std::string refusedOutput(
            (std::istreambuf_iterator<char>(refusedInput)),
            std::istreambuf_iterator<char>());
        t.expect(sourceIdentityMutationRefused && refusedOutput == sentinel,
                 "DXF-origin FIELD identity mutation refuses atomically");

        bool missingStandaloneTargetRefused = false;
        if (importedStandaloneContent != nullptr) {
            DRW_TableCellContent& target = importedStandaloneContent
                ->m_content.m_rows.front().m_cells.front().m_contents[2];
            target.m_handle = 0x7FFFu;
            missingStandaloneTargetRefused = !replayWriter.fileExport(
                replayPath.string(), DRW::AC1027, binary, &imported, false);
            target.m_handle = 0x1741u;
        }
        std::ifstream missingStandaloneInput(replayPath, std::ios::binary);
        const std::string missingStandaloneOutput(
            (std::istreambuf_iterator<char>(missingStandaloneInput)), {});
        t.expect(missingStandaloneTargetRefused
                     && missingStandaloneOutput == sentinel,
                 "DXF-origin standalone missing FIELD target refuses without replacing the destination");

        const bool replayWritten = replayWriter.fileExport(
            replayPath.string(), DRW::AC1027, binary, &imported, false);
        FixtureInterface replayReader;
        dx_data replayed;
        const bool replayImported = replayWritten
            && replayReader.fileImport(replayPath.string(), &replayed, false);
        const DRW_TableContentObject* emittedContent = nullptr;
        for (const DRW_TableContentObject& content : replayed.tableContents) {
            if (content.handle == 0x2724u)
                emittedContent = &content;
        }
        bool typedLink = replayImported && replayed.fields.size() == 2u
            && emittedContent != nullptr
            && emittedContent->m_content.m_rows.size() == 2u
            && emittedContent->m_content.m_rows.front().m_cells.size() == 2u;
        if (typedLink) {
            const auto& contents = emittedContent->m_content.m_rows.front()
                .m_cells.front().m_contents;
            const auto& repeatedContents = emittedContent->m_content.m_rows[1]
                .m_cells.front().m_contents;
            typedLink = contents.size() == 2u
                && contents[0].m_type == 1
                && contents[0].m_text == "scalar before field"
                && contents[1].m_type == 2
                && contents[1].m_handle == 0x2740u
                && emittedContent->m_content.m_rows.front()
                    .m_cells[1].m_contents.front().m_handle == 0x2741u
                && repeatedContents.size() == 4u
                && repeatedContents[0].m_handle == 0x2740u
                && repeatedContents[2].m_handle == 0x2741u
                && repeatedContents[3].m_handle == 0x2740u;
        }
        const DRW_TableContentObject* emittedStandaloneContent = nullptr;
        for (const DRW_TableContentObject& content : replayed.tableContents) {
            if (content.handle == 0x2726u)
                emittedStandaloneContent = &content;
        }
        bool typedStandaloneLink = replayImported
            && emittedStandaloneContent != nullptr
            && emittedStandaloneContent->m_content.m_columns.size() == 1u
            && emittedStandaloneContent->m_content.m_rows.size() == 1u
            && emittedStandaloneContent->m_content.m_rows.front()
                .m_cells.size() == 1u;
        if (typedStandaloneLink) {
            const auto& contents = emittedStandaloneContent->m_content
                .m_rows.front().m_cells.front().m_contents;
            typedStandaloneLink = contents.size() == 4u
                && contents[0].m_type == 2
                && contents[0].m_handle == 0x2740u
                && contents[1].m_type == 1
                && contents[1].m_text == "standalone middle"
                && contents[2].m_type == 2
                && contents[2].m_handle == 0x2741u
                && contents[3].m_type == 2
                && contents[3].m_handle == 0x2740u;
        }
        const auto tags = materialBodyControls::physicalTags(replayPath, binary);
        std::size_t fieldIndex = tags.size();
        std::size_t tableContentIndex = tags.size();
        for (std::size_t index = 0u; index + 1u < tags.size(); ++index) {
            if (tags[index] == std::make_pair(0, std::string("FIELD"))
                && tags[index + 1u]
                    == std::make_pair(5, std::string("2740")))
                fieldIndex = index;
            if (tags[index]
                    == std::make_pair(0, std::string("TABLECONTENT"))
                && tags[index + 1u]
                    == std::make_pair(5, std::string("2724")))
                tableContentIndex = index;
        }
        bool exactWireReference = fieldIndex < tableContentIndex;
        if (exactWireReference) {
            std::size_t firstContent = tags.size();
            std::size_t secondContent = tags.size();
            std::size_t contentEnd = tableContentIndex + 1u;
            while (contentEnd < tags.size() && tags[contentEnd].first != 0)
                ++contentEnd;
            for (std::size_t index = tableContentIndex + 1u;
                 index + 2u < contentEnd; ++index) {
                if (tags[index]
                    != std::make_pair(302, std::string("CONTENT")))
                    continue;
                if (firstContent == tags.size())
                    firstContent = index;
                else {
                    secondContent = index;
                    break;
                }
            }
            const auto integerEquals = [&tags](std::size_t index,
                    int code, int expected) {
                if (index >= tags.size() || tags[index].first != code)
                    return false;
                try {
                    return std::stoi(tags[index].second) == expected;
                } catch (...) {
                    return false;
                }
            };
            const auto scalarValue = std::find(
                tags.begin() + static_cast<std::ptrdiff_t>(firstContent),
                tags.begin() + static_cast<std::ptrdiff_t>(secondContent),
                std::make_pair(1, std::string("scalar before field")));
            exactWireReference = firstContent < secondContent
                && firstContent + 2u < secondContent
                && integerEquals(firstContent + 2u, 90, 1)
                && scalarValue
                    != tags.begin() + static_cast<std::ptrdiff_t>(secondContent)
                && secondContent + 4u < contentEnd
                && integerEquals(secondContent + 2u, 90, 2)
                && tags[secondContent + 3u]
                    == std::make_pair(340, std::string("2740"));
        }
        t.expect(replayWritten,
                 "DXF-origin simple FIELD replay passes export preflight");
        t.expect(replayImported,
                 "DXF-origin simple FIELD replay output imports");
        t.expect(typedLink && exactWireReference,
                 binary
                     ? "binary DXF-origin FIELD replays with exact remapped reference and typed readback"
                     : "ASCII DXF-origin FIELD replays with exact remapped reference and typed readback");
        t.expect(typedStandaloneLink,
                 binary
                     ? "binary DXF-origin standalone FIELD references replay with remapped typed order"
                     : "ASCII DXF-origin standalone FIELD references replay with remapped typed order");

        auto& reverseContents = imported.tableContents.front().m_content
            .m_rows.front().m_cells.front().m_contents;
        std::swap(reverseContents[0], reverseContents[1]);
        const bool reverseWritten = replayWriter.fileExport(
            reverseReplayPath.string(), DRW::AC1027, binary, &imported,
            false);
        FixtureInterface reverseReader;
        dx_data reverseReadback;
        const bool reverseImported = reverseWritten
            && reverseReader.fileImport(reverseReplayPath.string(),
                                        &reverseReadback, false);
        const DRW_TableContentObject* reverseContent = nullptr;
        for (const DRW_TableContentObject& content : reverseReadback.tableContents) {
            if (content.handle == 0x2724u)
                reverseContent = &content;
        }
        bool reverseTypedOrder = reverseImported
            && reverseReadback.fields.size() == 2u
            && reverseContent != nullptr
            && reverseContent->m_content.m_rows.size() == 2u
            && reverseContent->m_content.m_rows.front().m_cells.size() == 2u;
        if (reverseTypedOrder) {
            const auto& contents = reverseContent->m_content.m_rows.front()
                .m_cells.front().m_contents;
            reverseTypedOrder = contents.size() == 2u
                && contents[0].m_type == 2
                && contents[0].m_handle == 0x2740u
                && contents[1].m_type == 1
                && contents[1].m_text == "scalar before field";
        }
        const auto reverseTags = materialBodyControls::physicalTags(
            reverseReplayPath, binary);
        std::size_t reverseFieldIndex = reverseTags.size();
        std::size_t reverseTableContentIndex = reverseTags.size();
        for (std::size_t index = 0u; index + 1u < reverseTags.size(); ++index) {
            if (reverseTags[index] == std::make_pair(0, std::string("FIELD"))
                && reverseTags[index + 1u]
                    == std::make_pair(5, std::string("2740")))
                reverseFieldIndex = index;
            if (reverseTags[index]
                    == std::make_pair(0, std::string("TABLECONTENT"))
                && reverseTags[index + 1u]
                    == std::make_pair(5, std::string("2724")))
                reverseTableContentIndex = index;
        }
        bool reverseWireOrder = reverseFieldIndex < reverseTableContentIndex;
        if (reverseWireOrder) {
            std::size_t firstContent = reverseTags.size();
            std::size_t secondContent = reverseTags.size();
            std::size_t contentEnd = reverseTableContentIndex + 1u;
            while (contentEnd < reverseTags.size()
                   && reverseTags[contentEnd].first != 0)
                ++contentEnd;
            for (std::size_t index = reverseTableContentIndex + 1u;
                 index + 2u < contentEnd; ++index) {
                if (reverseTags[index]
                    != std::make_pair(302, std::string("CONTENT")))
                    continue;
                if (firstContent == reverseTags.size())
                    firstContent = index;
                else {
                    secondContent = index;
                    break;
                }
            }
            const auto integerEquals = [&reverseTags](std::size_t index,
                    int code, int expected) {
                if (index >= reverseTags.size()
                    || reverseTags[index].first != code)
                    return false;
                try {
                    return std::stoi(reverseTags[index].second) == expected;
                } catch (...) {
                    return false;
                }
            };
            const auto scalarValue = std::find(
                reverseTags.begin()
                    + static_cast<std::ptrdiff_t>(secondContent),
                reverseTags.begin() + static_cast<std::ptrdiff_t>(contentEnd),
                std::make_pair(1, std::string("scalar before field")));
            reverseWireOrder = firstContent < secondContent
                && firstContent + 3u < secondContent
                && integerEquals(firstContent + 2u, 90, 2)
                && reverseTags[firstContent + 3u]
                    == std::make_pair(340, std::string("2740"))
                && secondContent + 2u < contentEnd
                && integerEquals(secondContent + 2u, 90, 1)
                && scalarValue
                    != reverseTags.begin()
                        + static_cast<std::ptrdiff_t>(contentEnd);
        }
        t.expect(reverseWritten && reverseImported,
                 "DXF-origin FIELD-then-scalar replay passes and imports");
        t.expect(reverseTypedOrder && reverseWireOrder,
                 binary
                     ? "binary DXF-origin FIELD-then-scalar preserves remapped reference and physical/readback order"
                     : "ASCII DXF-origin FIELD-then-scalar preserves remapped reference and physical/readback order");
    }
}

bool generateGeneratedObjectCommonCarriers(const std::filesystem::path& output,
                                           DRW::Version version, bool binary) {
    class GeneratedCommonInterface final : public dx_iface {
    public:
        bool emitted{true};
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setRootDictEntries({{"COMMON_NAMED", "800"}});
            // The caller explicitly supplies these translations. GROUP's
            // generated identity is not assumed by the extension owner graph.
            dxfW->setHandleRemap({{0x1110u, 0x800u}, {0x1111u, 0xDu},
                                  {0x2110u, 0x802u}});
            const auto common = [](auto& entry, const std::string& reactor) {
                entry.reactorHandles = {static_cast<std::uint32_t>(
                    std::stoul(reactor, nullptr, 16))};
                entry.appData.push_back({{102, std::string("{GENERATED_META")},
                    {1, std::string("alpha")}, {70, 7},
                    {330, reactor}, {320, std::string("DEAD")},
                    {102, std::string("}")}});
                entry.appData.push_back({{102, std::string("ACAD_REACTORS")},
                    {330, reactor}, {102, std::string("}")}});
                return entry.addExtData(std::make_unique<DRW_Variant>(
                           1001, std::string("GENERATED_META_APP")))
                    && entry.addExtData(std::make_unique<DRW_Variant>(
                           1000, std::string("trailing")));
            };
            DRW_Dictionary dictionary;
            dictionary.handle = 0x800u;
            dictionary.parentHandle = 0xCu;
            dictionary.cloning = 2;
            dictionary.m_entries.push_back({"CHILD", 0x804u});
            dictionary.xDictHandle = 0x2110u;
            emitted = common(dictionary, "1111") && emitted;
            dictionary.appData.push_back({{102, std::string("ACAD_XDICTIONARY")},
                {360, std::string("2110")}, {102, std::string("}")}});
            dxfW->setNamedDictObjects({dictionary});
            DRW_Group group;
            group.handle = 0x600u;
            group.name = "GENERATED_GROUP";
            group.m_description = "retained generated group";
            // Carrier-only control. GROUP identities are planned before
            // ENTITIES; reciprocal references have a separate physical
            // source-identity matrix, not a guessed future handle.
            emitted = common(group, "1110") && emitted;
            dxfW->setGroups({group});
        }
        void writeEntities() override {
            DRW_Line line;
            line.handle = 0x900u;
            line.basePoint = DRW_Coord(1.0, 2.0, 3.0);
            line.secPoint = DRW_Coord(4.0, 6.0, 8.0);
            emitted = dxfW->writeLine(&line) && emitted;
        }
        void writeObjects() override {
            DRW_Dictionary extension;
            extension.handle = 0x802u;
            extension.parentHandle = 0x800u;
            extension.hardOwner = 1;
            extension.m_entries.push_back({"SENTINEL", 0x803u});
            emitted = dxfW->writeDictionary(&extension) && emitted;
            DRW_XRecord record;
            record.handle = 0x803u;
            record.parentHandle = 0x802u;
            record.m_dataEntries = {{102, std::string("EXTNAMES")},
                {1, std::string("ordered-body")}, {320, std::string("DEAD")}};
            emitted = dxfW->writeXRecord(&record) && emitted;
            record.handle = 0x804u;
            record.parentHandle = 0x800u;
            record.m_dataEntries = {{1, std::string("named-child")}};
            emitted = dxfW->writeXRecord(&record) && emitted;
        }
    } interface_;
    dx_data source;
    DRW_AppId application;
    application.name = "GENERATED_META_APP";
    source.appIds.push_back(application);
    return interface_.fileExport(output.string(), version, binary, &source, false)
        && interface_.emitted;
}

void testGeneratedObjectCommonCarriers(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-generated-common-" + std::to_string(nonce) + "-"
                   + std::to_string(static_cast<int>(version))
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};
            t.expect(generateGeneratedObjectCommonCarriers(path, version, binary),
                     "generated named-dictionary and GROUP carriers export");
            std::vector<TableOwnerRecord> rawRecords;
            const bool rawFraming = readTableOwnerRecords(
                path, binary, rawRecords, false, false, true, false, version, true);
            const auto namedWire = std::find_if(rawRecords.begin(), rawRecords.end(),
                [](const TableOwnerRecord& record) {
                    return record.kind == "DICTIONARY"
                        && groupValue(record.groups, 5) == "800";
                });
            t.expect(rawFraming,
                     "generated named-dictionary raw framing reaches EOF");
            t.expect(namedWire != rawRecords.end(),
                     "generated named-dictionary wire identity is present");
            if (namedWire != rawRecords.end()) {
                t.expect(groupValue(namedWire->groups, 280) == "0"
                             && std::count_if(namedWire->groups.begin(), namedWire->groups.end(),
                                 [](const auto& group) { return group.first == 3; }) == 1
                             && groupValue(namedWire->groups, 350) == "804",
                         "generated soft-owned named dictionary emits code 280 and code 350 literally");
            }
            FixtureInterface reader;
            dx_data readback;
            t.expect(reader.fileImport(path.string(), &readback, false),
                     "generated common carriers import through public callbacks");
            const auto named = std::find_if(reader.dictionaries.begin(),
                reader.dictionaries.end(), [](const auto& d) { return d.handle == 0x800u; });
            const auto extension = std::find_if(reader.dictionaries.begin(),
                reader.dictionaries.end(), [](const auto& d) { return d.handle == 0x802u; });
            t.expect(named != reader.dictionaries.end() && named->parentHandle == 0xCu
                         && named->hardOwner == 0 && named->cloning == 2
                         && named->m_entries.size() == 1
                         && named->m_entries.front().m_handle == 0x804u,
                     "generated soft-owned named dictionary keeps ownership cloning and child");
            t.expect(extension != reader.dictionaries.end()
                         && extension->parentHandle == 0x800u
                         && extension->m_entries.size() == 1
                         && extension->m_entries.front().m_handle == 0x803u,
                     "named dictionary extension resolves to owned sentinel");
            const auto checkCommon = [&t](const auto& entry, std::uint32_t reactor,
                                          std::uint32_t xdict, std::size_t groupCount) {
                t.expect(entry.reactorHandles == std::vector<std::uint32_t>{reactor}
                             && entry.xDictHandle == xdict && entry.appData.size() == groupCount,
                         "generated route emits translated common carriers exactly once");
                t.expect(entry.extData.size() == 2 && entry.extData[0]->code() == 1001
                             && std::string(entry.extData[0]->c_str()) == "GENERATED_META_APP"
                             && entry.extData[1]->code() == 1000
                             && std::string(entry.extData[1]->c_str()) == "trailing",
                         "generated route preserves trailing registered XDATA");
            };
            if (named != reader.dictionaries.end())
                checkCommon(*named, 0xDu, 0x802u, 3);
            t.expect(reader.groups.size() == 1,
                     "generated GROUP reaches typed callback exactly once");
            if (reader.groups.size() == 1) {
                const auto& group = reader.groups.front();
                checkCommon(group, 0x800u, 0u, 2);
                t.expect(group.parentHandle == 0xDu && group.m_entityHandles.empty()
                             && readback.mBlock != nullptr && readback.mBlock->ent.size() == 1
                             && readback.mBlock->ent.front()->eType == DRW::LINE,
                         "carrier-only GROUP is empty and leaves unrelated LINE intact");
            }
            const auto sentinel = std::find_if(reader.xrecords.begin(), reader.xrecords.end(),
                [](const auto& r) { return r.handle == 0x803u; });
            const auto child = std::find_if(reader.xrecords.begin(), reader.xrecords.end(),
                [](const auto& r) { return r.handle == 0x804u; });
            t.expect(sentinel != reader.xrecords.end() && sentinel->parentHandle == 0x802u
                         && sentinel->m_dataEntries.size() == 3
                         && sentinel->m_dataEntries[0].code() == 102
                         && sentinel->m_dataEntries[1].code() == 1
                         && sentinel->m_dataEntries[2].code() == 320,
                     "generated common graph leaves XRECORD body102 ordering untouched");
            t.expect(child != reader.xrecords.end() && child->parentHandle == 0x800u
                         && child->m_dataEntries.size() == 1
                         && std::string(child->m_dataEntries.front().c_str()) == "named-child",
                     "generated named dictionary body child resolves");
        }
    }
}

void testIncompleteLinetypeExtensionGraphRejected(TestContext& t) {
    dx_data source;
    DRW_LType lineType;
    lineType.handle = 0x101u;
    lineType.name = "ByLayer";
    lineType.xDictHandle = 0x201u;
    source.lineTypes.push_back(lineType);
    DRW_Dictionary dictionary;
    dictionary.handle = 0x201u;
    dictionary.parentHandle = lineType.handle;
    DRW_Dictionary::Entry entry;
    entry.m_name = "MISSING";
    entry.m_handle = 0x202u;
    dictionary.m_entries.push_back(entry);
    source.dictionaries.push_back(dictionary);

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-incomplete-extension-" + std::to_string(nonce) + ".dxf");
    std::error_code error;
    std::filesystem::remove(output, error);
    dx_iface writerInterface;
    t.expect(!writerInterface.fileExport(output.string(), DRW::AC1014, false,
                                         &source, false),
             "incomplete linetype extension graph is rejected");
    t.expect(!std::filesystem::exists(output),
             "rejected extension graph publishes no partial DXF");
    std::filesystem::remove(output, error);
}

void expectExtensionGraphRejected(TestContext& t, dx_data& source,
                                  const char* caseName,
                                  const char* rejectedLabel,
                                  const char* noOutputLabel) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / (std::string("libdxfrw-invalid-extension-") + caseName + "-"
           + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};

    dx_iface writerInterface;
    t.expect(!writerInterface.fileExport(output.string(), DRW::AC1014, false,
                                         &source, false),
             rejectedLabel);
    t.expect(!std::filesystem::exists(output),
             noOutputLabel);
}

void testUnsafeLinetypeExtensionGraphsRejected(TestContext& t) {
    dx_data duplicateHandle;
    DRW_LType lineType;
    lineType.handle = 0x101u;
    lineType.name = "ByLayer";
    lineType.xDictHandle = 0x201u;
    duplicateHandle.lineTypes.push_back(lineType);
    DRW_Dictionary firstDictionary;
    firstDictionary.handle = 0x201u;
    firstDictionary.parentHandle = lineType.handle;
    DRW_Dictionary::Entry entry;
    entry.m_name = "CHILD";
    entry.m_handle = 0x301u;
    firstDictionary.m_entries.push_back(entry);
    duplicateHandle.dictionaries.push_back(firstDictionary);
    DRW_Dictionary duplicateDictionary;
    duplicateDictionary.handle = firstDictionary.handle;
    duplicateDictionary.parentHandle = lineType.handle;
    duplicateHandle.dictionaries.push_back(duplicateDictionary);
    DRW_XRecord child;
    child.handle = entry.m_handle;
    child.parentHandle = firstDictionary.handle;
    duplicateHandle.xRecords.push_back(child);
    expectExtensionGraphRejected(
        t, duplicateHandle, "duplicate-handle",
        "duplicate source handles are rejected",
        "duplicate source handles publish no partial DXF");

    dx_data danglingReference;
    lineType.handle = 0x102u;
    lineType.xDictHandle = 0x202u;
    danglingReference.lineTypes.push_back(lineType);
    DRW_Dictionary dictionary;
    dictionary.handle = lineType.xDictHandle;
    dictionary.parentHandle = lineType.handle;
    entry.m_handle = 0x302u;
    dictionary.m_entries.push_back(entry);
    danglingReference.dictionaries.push_back(dictionary);
    DRW_XRecord danglingRecord;
    danglingRecord.handle = entry.m_handle;
    danglingRecord.parentHandle = dictionary.handle;
    danglingRecord.m_dataEntries.emplace_back(330, std::string("DEAD"));
    danglingReference.xRecords.push_back(danglingRecord);
    expectExtensionGraphRejected(t, danglingReference,
                                 "unresolved-object-reference",
                                 "unresolved object references are rejected",
                                 "unresolved references publish no partial DXF");

    dx_data danglingFallbackReference;
    lineType.handle = 0x104u;
    lineType.xDictHandle = 0x204u;
    danglingFallbackReference.lineTypes.push_back(lineType);
    dictionary.handle = lineType.xDictHandle;
    dictionary.parentHandle = lineType.handle;
    entry.m_handle = 0x304u;
    dictionary.m_entries.clear();
    dictionary.m_entries.push_back(entry);
    danglingFallbackReference.dictionaries.push_back(dictionary);
    DRW_XRecord fallbackRecord;
    fallbackRecord.handle = entry.m_handle;
    fallbackRecord.parentHandle = dictionary.handle;
    fallbackRecord.m_handleValues.emplace_back(330, 0xDEADu);
    danglingFallbackReference.xRecords.push_back(fallbackRecord);
    expectExtensionGraphRejected(
        t, danglingFallbackReference, "dangling-fallback-reference",
        "unresolved fallback XRECORD handles are rejected",
        "unresolved fallback handles publish no partial DXF");

    dx_data nullChild;
    lineType.handle = 0x105u;
    lineType.xDictHandle = 0x205u;
    nullChild.lineTypes.push_back(lineType);
    DRW_Dictionary nullChildDictionary;
    nullChildDictionary.handle = lineType.xDictHandle;
    nullChildDictionary.parentHandle = lineType.handle;
    entry.m_handle = DRW::NoHandle;
    nullChildDictionary.m_entries.push_back(entry);
    nullChild.dictionaries.push_back(nullChildDictionary);
    expectExtensionGraphRejected(
        t, nullChild, "null-dictionary-child",
        "null dictionary children are rejected",
        "null children publish no partial DXF");
}
void testClassicVertexXdata(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-vertex-xdata-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};
    const auto xdata = [](DRW_Entity& entity, const std::string& marker) {
        entity.extData.push_back(std::make_shared<DRW_Variant>(1001, "VERTEX_APP"));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1000, marker));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1070, -7));
    };
    const auto populate = [&xdata](dx_data& data, int flags, bool modern) {
        DRW_AppId app;
        app.name = "VERTEX_APP";
        data.appIds.push_back(app);
        auto* poly = new DRW_Polyline;
        poly->flags = flags;
        poly->handle = 0x900u;
        poly->layer = "0";
        xdata(*poly, "parent-xdata");
        const int count = flags == 64 ? 4 : 2;
        for (int index = 0; index < count; ++index) {
            DRW_Vertex vertex;
            vertex.handle = static_cast<std::uint32_t>(0x901u + index);
            vertex.basePoint = DRW_Coord(index + 1.25, index - 2.5, flags == 0 ? 0.0 : index + 3.75);
            vertex.flags = flags == 8 ? 32 : (flags == 64 ? (index == 0 ? 128 : 192) : 0);
            if (flags == 64 && index == 0) {
                vertex.vindex1 = -1;
                vertex.vindex2 = 2;
                vertex.vindex3 = 3;
                vertex.basePoint = DRW_Coord(0, 0, 0);
            }
            const std::string marker = "vertex-xdata-" + std::to_string(index);
            xdata(vertex, marker);
            if (modern) {
                vertex.appData.push_back({{102, std::string("{VERTEX_META")},
                    {1, marker}, {320, std::string("DEADBEEF")}, {102, std::string("}")}});
            }
            poly->addVertex(vertex);
        }
        if (flags == 64) {
            poly->vertexcount = 3;
            poly->facecount = 1;
        }
        data.mBlock->ent.push_back(poly);
        auto* next = new DRW_Line;
        next->basePoint = DRW_Coord(100, 200, 300);
        next->secPoint = DRW_Coord(101, 202, 303);
        xdata(*next, "next-record-xdata");
        data.mBlock->ent.push_back(next);
        return poly;
    };
    const auto marker = [](const DRW_Entity& entity) {
        return entity.extData.size() == 3u && entity.extData[0]
            && entity.extData[0]->code() == 1001
            && std::string(entity.extData[0]->c_str()) == "VERTEX_APP"
            && entity.extData[1] && entity.extData[1]->code() == 1000
            && entity.extData[2] && entity.extData[2]->code() == 1070
            && entity.extData[2]->i_val() == -7
                ? std::string(entity.extData[1]->c_str()) : std::string{};
    };
    for (const DRW::Version version : {DRW::AC1009, DRW::AC1021}) {
        for (const bool binary : {false, true}) {
            for (const int flags : {0, 8, 64}) {
                dx_data source;
                auto* poly = populate(source, flags, version > DRW::AC1009);
                const auto vertices = poly->vertlist;
                const DRW_Polyline before(*poly);
                dxf_identity_test::Exporter writer;
                const bool exported = writer.fileExport(output.string(), version, binary, &source, false);
                t.expect(exported, "classic VERTEX XDATA matrix exports");
                if (flags == 64 && exported) {
                    std::vector<TableOwnerRecord> raw;
                    t.expect(readTableOwnerRecords(output, binary, raw,
                                                   false, false, false, true, version),
                             "polyface raw-wire scan reaches EOF");
                    const auto parent = std::find_if(raw.begin(), raw.end(),
                        [](const TableOwnerRecord& record) { return record.kind == "POLYLINE"; });
                    t.expect(parent != raw.end() && groupValue(parent->groups, 70) == "64",
                             "polyface parent emits the group-70 polyface flag");
                    std::vector<const TableOwnerRecord*> emittedVertices;
                    for (const TableOwnerRecord& record : raw) {
                        if (record.kind == "VERTEX")
                            emittedVertices.push_back(&record);
                    }
                    const std::array<std::string, 4> expectedFlags{{"192", "192", "192", "128"}};
                    t.expect(emittedVertices.size() == expectedFlags.size(),
                             "polyface wire output has three coordinate records then one face record");
                    if (emittedVertices.size() == expectedFlags.size()) {
                        for (std::size_t index = 0; index < expectedFlags.size(); ++index) {
                            t.expect(groupValue(emittedVertices[index]->groups, 70) == expectedFlags[index],
                                     "polyface VERTEX group-70 flags match each emitted record role");
                        }
                        const auto* face = emittedVertices.back();
                        const auto zero = [](const TableOwnerRecord& record, int code) {
                            return hasGroup(record.groups, code)
                                && groupValue(record.groups, code) == std::to_string(0.0);
                        };
                        t.expect(zero(*face, 10) && zero(*face, 20) && zero(*face, 30),
                                 "polyface face VERTEX emits an explicit zero location");
                        t.expect(groupValue(face->groups, 71) == "-1"
                                     && groupValue(face->groups, 72) == "2"
                                     && groupValue(face->groups, 73) == "3"
                                     && !hasGroup(face->groups, 74),
                                 "polyface face emits signed indices and terminates before absent group 74");
                    }
                }
                t.expect(poly->vertlist == vertices && marker(*poly) == "parent-xdata",
                         "VERTEX emission leaves caller vector and parent metadata intact");
                for (std::size_t index = 0; index < vertices.size(); ++index) {
                    t.expect(vertices[index]->handle == before.vertlist[index]->handle
                                 && writer.emittedHandle(vertices[index]->handle) != 0,
                             "converter VERTEX export preserves source identity and records its actual output mapping");
                    t.expect(marker(*vertices[index]) == "vertex-xdata-" + std::to_string(index)
                                 && vertices[index]->basePoint.x == before.vertlist[index]->basePoint.x
                                 && vertices[index]->vindex1 == before.vertlist[index]->vindex1,
                             "VERTEX caller geometry, signed visibility and metadata are not reordered");
                }
                dx_data decoded;
                dx_iface reader;
                t.expect(reader.fileImport(output.string(), &decoded, false),
                         "classic VERTEX ordered XDATA reads back");
                t.expect(decoded.mBlock->ent.size() == 2u,
                         "VERTEX parent and following entity remain separate");
                if (decoded.mBlock->ent.size() != 2u) continue;
                const auto* decodedPoly = dynamic_cast<const DRW_Polyline*>(decoded.mBlock->ent.front());
                t.expect(decodedPoly && marker(*decodedPoly) == "parent-xdata"
                             && marker(*decoded.mBlock->ent.back()) == "next-record-xdata",
                         "parent and next-record XDATA do not absorb child data");
                if (!decodedPoly) continue;
                t.expect(decodedPoly->vertlist.size() == vertices.size(),
                         "VERTEX XDATA does not change child count");
                for (std::size_t wireIndex = 0; wireIndex < decodedPoly->vertlist.size(); ++wireIndex) {
                    const auto& vertex = decodedPoly->vertlist[wireIndex];
                    // Interleaved caller-side polyface order is a robustness
                    // control; canonical output keeps coordinates before faces.
                    const std::size_t sourceIndex = flags == 64
                        ? (wireIndex + 1u) % vertices.size() : wireIndex;
                    t.expect(marker(*vertex) == "vertex-xdata-" + std::to_string(sourceIndex),
                             "each classic VERTEX retains distinct ordered XDATA");
                    t.expect(vertex->handle == writer.emittedHandle(before.vertlist[sourceIndex]->handle),
                             "actual parsed VERTEX identity matches its final source binding");
                    if (version > DRW::AC1009) {
                        t.expect(vertex->parentHandle == decodedPoly->handle && vertex->appData.size() == 1u,
                                 "VERTEX common application group and authoritative parent owner survive");
                    }
                    if (flags == 64 && sourceIndex == 0)
                        t.expect(vertex->flags == 128 && vertex->vindex1 == -1
                                     && vertex->vindex2 == 2 && vertex->vindex3 == 3,
                                 "polyface XDATA preserves signed invisible edges and face role");
                }
                if (version > DRW::AC1009) {
                    std::vector<TableOwnerRecord> raw;
                    t.expect(readTableOwnerRecords(output, binary, raw),
                             "VERTEX XDATA raw framing reaches the next record and EOF");
                    for (const TableOwnerRecord& record : raw) {
                        if (record.kind != "VERTEX") continue;
                        const auto xdataStart = std::find_if(record.groups.begin(), record.groups.end(),
                            [](const auto& tag) { return tag.first == 1001; });
                        t.expect(xdataStart != record.groups.end()
                                     && std::none_of(xdataStart, record.groups.end(), [](const auto& tag) {
                                         return tag.first == 100 || tag.first == 102 || tag.first == 91;
                                     }), "VERTEX XDATA follows subtype and common application groups");
                    }
                }
            }
            dx_data bad;
            auto* poly = populate(bad, 8, version > DRW::AC1009);
            poly->vertlist.back()->extData.back() = std::make_shared<DRW_Variant>(1070, 70001);
            const auto vertices = poly->vertlist;
            const auto originalParent = poly->handle;
            const std::array<std::uint32_t, 2> originalHandles{{vertices[0]->handle, vertices[1]->handle}};
            { std::ofstream original(output); original << "existing vertex destination\n"; }
            dx_iface rejecting;
            rejecting.cData = &bad;
            rejecting.currentBlock = bad.mBlock;
            const std::string fileName = output.string();
            dxfRW codec(fileName.c_str());
            rejecting.dxfW = &codec;
            t.expect(!codec.write(&rejecting, version, binary),
                     "invalid child XDATA write failure propagates to the parent transaction");
            std::ifstream bytes(output, std::ios::binary);
            t.expect(std::string(std::istreambuf_iterator<char>(bytes), {}) == "existing vertex destination\n",
                     "rejected child XDATA preserves the existing destination");
            t.expect(poly->handle == originalParent && poly->vertlist == vertices
                         && vertices[0]->handle == originalHandles[0] && vertices[1]->handle == originalHandles[1]
                         && vertices[1]->extData.back()->i_val() == 70001,
                     "failed parent transaction restores child identities without editing caller metadata");
            t.expect(codec.remapEntityHandle(originalParent) == originalParent
                         && codec.remapEntityHandle(originalHandles[0]) == originalHandles[0]
                         && codec.remapEntityHandle(originalHandles[1]) == originalHandles[1],
                     "failed child XDATA rolls back source-to-emitted handle bindings");
            bytes.close();
            vertices[1]->extData.back() = std::make_shared<DRW_Variant>(1070, -7);
            t.expect(codec.write(&rejecting, version, binary),
                     "same codec succeeds after rejected child XDATA is corrected");
            dx_data reused;
            dx_iface reusedReader;
            t.expect(reusedReader.fileImport(fileName, &reused, false),
                     "failed-then-valid compound output reads back");
            const auto* reusedPoly = reused.mBlock->ent.empty() ? nullptr
                : dynamic_cast<const DRW_Polyline*>(reused.mBlock->ent.front());
            t.expect(reusedPoly && reusedPoly->vertlist.size() == 2u
                         && marker(*reusedPoly->vertlist[0]) == "vertex-xdata-0"
                         && marker(*reusedPoly->vertlist[1]) == "vertex-xdata-1",
                     "failed-then-valid reuse retains both child XDATA scopes");
            rejecting.dxfW = nullptr;
        }
    }
}

void testPolylineWcsExtrusionLossGuard(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-polyline-wcs-extrusion-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};

    for (const bool binary : {false, true}) {
        dx_data data;
        auto* polyline = new DRW_Polyline;
        polyline->flags = 8; // 3D polyline; its vertices are WCS coordinates.
        polyline->haveExtrusion = true;
        polyline->extPoint = DRW_Coord(1.0, 0.0, 0.0);
        for (const DRW_Coord& point : {DRW_Coord(1.0, 2.0, 3.0),
                                       DRW_Coord(4.0, 6.0, 9.0)}) {
            DRW_Vertex vertex;
            vertex.flags = 32;
            vertex.basePoint = point;
            polyline->addVertex(vertex);
        }
        data.mBlock->ent.push_back(polyline);

        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "polyline destination sentinel\n";
        }
        dxf_identity_test::Exporter writer;
        const bool rejected = !writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        t.expect(rejected,
                 "non-default WCS POLYLINE extrusion refuses typed output");
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string sentinelContents(
            std::istreambuf_iterator<char>(sentinelInput), {});
        t.expect(sentinelContents == "polyline destination sentinel\n",
                 "WCS extrusion refusal preserves the destination");
        t.expect(polyline->haveExtrusion && polyline->extPoint.x == 1.0
                     && polyline->vertlist.size() == 2u
                     && polyline->vertlist[0]->basePoint.z == 3.0
                     && polyline->vertlist[1]->basePoint.z == 9.0,
                 "WCS extrusion refusal leaves caller geometry unchanged");

        // The standard default is equivalent to no extrusion and remains
        // writable. Retry on the same adapter after correcting the source.
        polyline->extPoint = DRW_Coord(0.0, 0.0, 1.0);
        const bool retried = writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        t.expect(retried, "corrected WCS POLYLINE retries on the same adapter");

        dx_data readback;
        dx_iface reader;
        const bool imported = retried
            && reader.fileImport(output.string(), &readback, false);
        const auto* decoded = imported && readback.mBlock->ent.size() == 1u
            ? dynamic_cast<const DRW_Polyline*>(readback.mBlock->ent.front())
            : nullptr;
        t.expect(decoded != nullptr && decoded->flags == 8
                     && decoded->vertlist.size() == 2u
                     && decoded->vertlist[0]->basePoint.x == 1.0
                     && decoded->vertlist[0]->basePoint.y == 2.0
                     && decoded->vertlist[0]->basePoint.z == 3.0
                     && decoded->vertlist[1]->basePoint.x == 4.0
                     && decoded->vertlist[1]->basePoint.y == 6.0
                     && decoded->vertlist[1]->basePoint.z == 9.0,
                 "corrected WCS POLYLINE geometry survives typed readback");
        std::vector<TableOwnerRecord> records;
        const bool framed = retried
            && readTableOwnerRecords(output, binary, records);
        const auto parent = std::find_if(records.begin(), records.end(),
            [](const TableOwnerRecord& record) {
                return record.kind == "POLYLINE";
            });
        t.expect(framed && parent != records.end()
                     && !hasGroup(parent->groups, 210)
                     && !hasGroup(parent->groups, 220)
                     && !hasGroup(parent->groups, 230),
                 "corrected WCS POLYLINE emits no non-default extrusion groups");
        std::error_code error;
        std::filesystem::remove(output, error);
    }
}

void testPolylineVertexRoleClosure(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-polyline-vertex-role-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};

    for (const bool binary : {false, true}) {
        dx_data data;
        auto* polyline = new DRW_Polyline;
        polyline->flags = 8;
        for (const DRW_Coord& point : {DRW_Coord(1.0, 2.0, 3.0),
                                       DRW_Coord(4.0, 6.0, 9.0)}) {
            DRW_Vertex vertex;
            vertex.flags = 64; // Mesh role conflicts with the 3D-polyline parent.
            vertex.basePoint = point;
            polyline->addVertex(vertex);
        }
        data.mBlock->ent.push_back(polyline);

        dxf_identity_test::Exporter writer;
        const auto writeSentinel = [&]() {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "polyline vertex role sentinel\n";
        };
        writeSentinel();
        const bool mismatchedRoleRejected = !writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        std::ifstream mismatchInput(output, std::ios::binary);
        const std::string mismatchContents(
            std::istreambuf_iterator<char>(mismatchInput), {});
        t.expect(mismatchedRoleRejected
                     && mismatchContents == "polyline vertex role sentinel\n",
                 "contradictory VERTEX role refuses without replacing destination");

        for (const auto& vertex : polyline->vertlist)
            vertex->flags = 0;
        const bool roleRetry = writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        t.expect(roleRetry,
                 "missing VERTEX role bits are inferred from the parent and written");

        dx_data readback;
        dx_iface reader;
        const bool imported = roleRetry
            && reader.fileImport(output.string(), &readback, false);
        const auto* decoded = imported && readback.mBlock->ent.size() == 1u
            ? dynamic_cast<const DRW_Polyline*>(readback.mBlock->ent.front())
            : nullptr;
        t.expect(decoded != nullptr && decoded->flags == 8
                     && decoded->vertlist.size() == 2u
                     && (decoded->vertlist[0]->flags & (32 | 64 | 128)) == 32
                     && (decoded->vertlist[1]->flags & (32 | 64 | 128)) == 32,
                 "typed readback assigns the canonical 3D-polyline vertex role");

        std::vector<TableOwnerRecord> records;
        const bool framed = roleRetry
            && readTableOwnerRecords(output, binary, records, false, false,
                                     false, true, DRW::AC1021);
        std::size_t emittedVertices = 0u;
        bool exactRoleWire = true;
        for (const auto& record : records) {
            if (record.kind != "VERTEX")
                continue;
            ++emittedVertices;
            exactRoleWire = exactRoleWire
                && groupValue(record.groups, 70) == "32"
                && std::any_of(record.groups.begin(), record.groups.end(),
                    [](const auto& group) {
                        return group.first == 100
                            && group.second == "AcDb3dPolylineVertex";
                    });
        }
        t.expect(framed && emittedVertices == 2u && exactRoleWire,
                 "raw DXF confirms VERTEX role bits match the 3D subclass");

        writeSentinel();
        polyline->flags = 24; // 3D-polyline and polygon-mesh parent types conflict.
        const bool parentConflictRejected = !writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        std::ifstream parentInput(output, std::ios::binary);
        const std::string parentContents(
            std::istreambuf_iterator<char>(parentInput), {});
        t.expect(parentConflictRejected
                     && parentContents == "polyline vertex role sentinel\n",
                 "conflicting parent topology flags refuse atomically");

        writeSentinel();
        polyline->flags = 32; // Closed-N requires the polygon-mesh flag 16.
        const bool closedNWithoutMeshRejected = !writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        std::ifstream closedNInput(output, std::ios::binary);
        const std::string closedNContents(
            std::istreambuf_iterator<char>(closedNInput), {});
        t.expect(closedNWithoutMeshRejected
                     && closedNContents
                         == "polyline vertex role sentinel\n",
                 "closed-N modifier without polygon-mesh parent refuses atomically");
        polyline->flags = 8;
        t.expect(writer.fileExport(
                     output.string(), DRW::AC1021, binary, &data, false),
                 "valid parent topology retries after both refusals on the same adapter");
        std::error_code error;
        std::filesystem::remove(output, error);
    }

    for (const bool binary : {false, true}) {
        dx_data data;
        auto* mesh = new DRW_Polyline;
        mesh->flags = 48; // Polygon mesh plus closed-N modifier.
        mesh->vertexcount = 2;
        mesh->facecount = 1;
        for (const DRW_Coord& point : {DRW_Coord(1.0, 2.0, 3.0),
                                       DRW_Coord(4.0, 6.0, 9.0)}) {
            DRW_Vertex vertex;
            vertex.basePoint = point;
            mesh->addVertex(vertex);
        }
        data.mBlock->ent.push_back(mesh);

        dxf_identity_test::Exporter writer;
        const bool written = writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        t.expect(written,
                 "polygon-mesh parent supplies omitted mesh VERTEX role bits");

        dx_data readback;
        dx_iface reader;
        const bool imported = written
            && reader.fileImport(output.string(), &readback, false);
        const auto* decoded = imported && readback.mBlock->ent.size() == 1u
            ? dynamic_cast<const DRW_Polyline*>(readback.mBlock->ent.front())
            : nullptr;
        t.expect(decoded != nullptr && decoded->flags == 48
                     && decoded->vertlist.size() == 2u
                     && (decoded->vertlist[0]->flags & (32 | 64 | 128)) == 64
                     && (decoded->vertlist[1]->flags & (32 | 64 | 128)) == 64,
                 "polygon-mesh typed readback has mesh-role vertices");

        std::vector<TableOwnerRecord> records;
        const bool framed = written
            && readTableOwnerRecords(output, binary, records, false, false,
                                     false, true, DRW::AC1021);
        std::size_t emittedVertices = 0u;
        bool exactRoleWire = true;
        for (const auto& record : records) {
            if (record.kind != "VERTEX")
                continue;
            ++emittedVertices;
            exactRoleWire = exactRoleWire
                && groupValue(record.groups, 70) == "64"
                && std::any_of(record.groups.begin(), record.groups.end(),
                    [](const auto& group) {
                        return group.first == 100
                            && group.second == "AcDbPolygonMeshVertex";
                    });
        }
        t.expect(framed && emittedVertices == 2u && exactRoleWire,
                 "raw DXF pairs mesh role bit 64 with mesh subclass");

        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "polygon mesh role sentinel\n";
        }
        mesh->vertlist.front()->flags = 32;
        const bool mismatchRejected = !writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false);
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string sentinelContents(
            std::istreambuf_iterator<char>(sentinelInput), {});
        t.expect(mismatchRejected
                     && sentinelContents == "polygon mesh role sentinel\n",
                 "3D-polyline child role in polygon mesh refuses atomically");
        mesh->vertlist.front()->flags = 0;
        t.expect(writer.fileExport(
                     output.string(), DRW::AC1021, binary, &data, false),
                 "corrected polygon-mesh vertex retries on the same adapter");
        std::error_code error;
        std::filesystem::remove(output, error);
    }
}

void testInsertChildHandleRollback(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-insert-rollback-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};
    const auto addXdata = [](DRW_Entity& entity, const std::string& text) {
        entity.extData.push_back(std::make_shared<DRW_Variant>(1001, "INSERT_APP"));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1000, text));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1070, -7));
    };
    const auto marker = [](const DRW_Entity& entity) {
        return entity.extData.size() == 3u && entity.extData[0]
            && entity.extData[0]->code() == 1001
            && std::string(entity.extData[0]->c_str()) == "INSERT_APP"
            && entity.extData[1] && entity.extData[1]->code() == 1000
                ? std::string(entity.extData[1]->c_str()) : std::string{};
    };
    for (const DRW::Version version : {DRW::AC1015, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            for (const bool alias : {false, true}) {
                for (const bool badXdata : {false, true}) {
                    dx_data data;
                    DRW_AppId app;
                    app.name = "INSERT_APP";
                    data.appIds.push_back(app);
                    auto* block = new dx_ifaceBlock;
                    block->name = "LOCAL_INSERT_ROLLBACK";
                    data.blocks.push_back(block);
                    auto* insert = new DRW_Insert;
                    insert->name = block->name;
                    insert->handle = 0xA100u;
                    insert->basePoint = DRW_Coord(12, 23, 34);
                    insert->xscale = -2;
                    insert->angle = 0.5;
                    insert->color = 3;
                    insert->appData.push_back({{102, std::string("{INSERT_META")},
                        {1, std::string("parent-app")}, {102, std::string("}")}});
                    addXdata(*insert, "parent-xdata");
                    auto first = std::make_shared<DRW_Attrib>();
                    first->handle = 0xA101u;
                    first->tag = "FIRST";
                    first->text = "first attribute";
                    first->height = 2;
                    first->basePoint = DRW_Coord(45, 56, 67);
                    first->color = 4;
                    first->lockPosition = true;
                    first->appData.push_back({{102, std::string("{ATTRIB_META")},
                        {1, std::string("first-app")}, {102, std::string("}")}});
                    addXdata(*first, "first-xdata");
                    auto second = std::make_shared<DRW_Attrib>(*first);
                    second->handle = 0xA102u;
                    second->tag = "SECOND";
                    second->text = "second attribute";
                    second->basePoint = DRW_Coord(78, 89, 90);
                    second->extData.clear();
                    addXdata(*second, "second-xdata");
                    if (badXdata)
                        second->extData.back() = std::make_shared<DRW_Variant>(1070, 70001);
                    else
                        second->appData.front().pop_back(); // late unclosed child group
                    insert->attlist = {first, second};
                    if (alias)
                        insert->attlist.insert(insert->attlist.begin() + 1, first);
                    data.mBlock->ent.push_back(insert);
                    auto* next = new DRW_Line;
                    next->handle = 0xA103u;
                    next->secPoint = DRW_Coord(1, 2, 3);
                    addXdata(*next, "next-xdata");
                    data.mBlock->ent.push_back(next);
                    const auto children = insert->attlist;
                    const auto firstXdata = first->extData;
                    const auto secondXdata = second->extData;
                    const auto secondGroups = second->appData.size();
                    const auto secondGroupTags = second->appData.front().size();
                    { std::ofstream original(output); original << "existing insert destination\n"; }
                    dx_iface adapter;
                    adapter.cData = &data;
                    adapter.currentBlock = data.mBlock;
                    const std::string fileName = output.string();
                    dxfRW codec(fileName.c_str());
                    adapter.dxfW = &codec;
                    t.expect(!codec.write(&adapter, version, binary),
                             "late child appData/XDATA failure rejects the enclosing INSERT");
                    std::ifstream bytes(output, std::ios::binary);
                    t.expect(std::string(std::istreambuf_iterator<char>(bytes), {})
                                 == "existing insert destination\n",
                             "rejected INSERT preserves the destination");
                    bytes.close();
                    t.expect(insert->handle == 0xA100u && first->handle == 0xA101u
                                 && second->handle == 0xA102u && next->handle == 0xA103u,
                             "INSERT rollback restores all caller child identities, including aliases");
                    t.expect(insert->attlist == children && first->extData == firstXdata
                                 && second->extData == secondXdata
                                 && second->appData.size() == secondGroups
                                 && second->appData.front().size() == secondGroupTags
                                 && insert->name == block->name && insert->color == 3
                                 && insert->basePoint.x == 12 && insert->xscale == -2
                                 && insert->angle == 0.5 && insert->appData.size() == 1u
                                 && marker(*insert) == "parent-xdata"
                                 && first->tag == "FIRST" && first->text == "first attribute"
                                 && first->basePoint.z == 67 && first->color == 4
                                 && first->lockPosition && first->appData.size() == 1u
                                 && second->tag == "SECOND" && second->basePoint.z == 90
                                 && marker(*first) == "first-xdata" && marker(*second) == "second-xdata"
                                 && second->extData.back()->i_val() == (badXdata ? 70001 : -7),
                             "failed INSERT leaves caller vectors, geometry and metadata unchanged");
                    t.expect(codec.remapEntityHandle(0xA100u) == 0xA100u
                                 && codec.remapEntityHandle(0xA101u) == 0xA101u
                                 && codec.remapEntityHandle(0xA102u) == 0xA102u
                                 && codec.remapEntityHandle(0xA103u) == 0xA103u,
                             "failed INSERT restores parent and child source-handle journal");
                    if (badXdata)
                        second->extData.back() = std::make_shared<DRW_Variant>(1070, -7);
                    else
                        second->appData.front().push_back(DRW_Variant(102, std::string("}")));
                    t.expect(codec.write(&adapter, version, binary),
                             "same INSERT writer succeeds after correcting only the late child error");
                    t.expect(insert->attlist == children && insert->handle == 0xA100u
                                 && first->handle == 0xA101u && second->handle == 0xA102u
                                 && marker(*first) == "first-xdata" && marker(*second) == "second-xdata",
                             "successful INSERT preserves caller source handles and metadata");
                    adapter.dxfW = nullptr;
                    dx_data decoded;
                    dx_iface reader;
                    t.expect(reader.fileImport(fileName, &decoded, false),
                             "failed-then-valid INSERT output reads back");
                    const auto* readInsert = decoded.mBlock->ent.empty() ? nullptr
                        : dynamic_cast<const DRW_Insert*>(decoded.mBlock->ent.front());
                    t.expect(decoded.mBlock->ent.size() == 2u && readInsert
                                 && readInsert->attlist.size() == children.size()
                                 && marker(*readInsert) == "parent-xdata"
                                 && marker(*decoded.mBlock->ent.back()) == "next-xdata",
                             "INSERT retry retains parent, child count and following record boundaries");
                    if (!readInsert) continue;
                    t.expect(readInsert->handle == codec.remapEntityHandle(0xA100u),
                             "INSERT readback handle matches the emitted source mapping");
                    for (std::size_t index = 0; index < readInsert->attlist.size(); ++index) {
                        const auto& child = readInsert->attlist[index];
                        const bool last = index + 1u == readInsert->attlist.size();
                        t.expect(child && child->parentHandle == readInsert->handle
                                     && child->tag == (last ? "SECOND" : "FIRST")
                                     && marker(*child) == (last ? "second-xdata" : "first-xdata")
                                     && child->extData.back()->i_val() == -7
                                     && child->appData.size() == 1u,
                                 "INSERT retry preserves ordered child owners and distinct metadata");
                        if (!alias && child)
                            t.expect(child->handle == codec.remapEntityHandle(last ? 0xA102u : 0xA101u),
                                     "ATTRIB readback handle matches the emitted source mapping");
                    }
                    // Repeated pointers are rollback robustness controls,
                    // not a valid-source graph qualification denominator.
                }
            }
        }
    }
}

void testInsertAttributeCountBound(TestContext& t) {
    const std::size_t overLimitCount =
        dwgSafety::MaxOwnedObjectCount + 1u;
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-insert-count-bound-"
            + std::to_string(std::chrono::steady_clock::now()
                .time_since_epoch().count()) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string sentinel = "INSERT_COUNT_DESTINATION";
    for (const bool binary : {false, true}) {
        { std::ofstream existing(path, std::ios::binary); existing << sentinel; }
        dx_data data;
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->tag = "COUNT_BOUND";
        attribute->text = "value";
        auto* insert = new DRW_Insert;
        insert->name = "*Model_Space";
        insert->attlist.assign(overLimitCount, attribute);
        data.mBlock->ent.push_back(insert);
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        const bool written = adapter.fileExport(
            path.string(), DRW::AC1032, binary, &data, false);
        std::ifstream saved(path, std::ios::binary);
        const std::string contents{
            std::istreambuf_iterator<char>{saved},
            std::istreambuf_iterator<char>{}};
        t.expect(!written && contents == sentinel,
                 "INSERT attribute chains above the owned-object bound preserve the destination");
    }
}

void testTableAttributeCountBound(TestContext& t) {
    const std::size_t overLimitCount =
        dwgSafety::MaxOwnedObjectCount + 1u;
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-table-count-bound-"
            + std::to_string(std::chrono::steady_clock::now()
                .time_since_epoch().count()) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string sentinel = "TABLE_COUNT_DESTINATION";
    for (const bool binary : {false, true}) {
        dx_data validData;
        auto validAttribute = std::make_shared<DRW_Attrib>();
        validAttribute->tag = "COUNT_BOUND";
        validAttribute->text = "value";
        auto* validTable = new DRW_Table;
        validTable->m_hasSemanticContent = true;
        validTable->m_semanticContentComplete = true;
        validTable->m_content.m_columns.resize(1u);
        validTable->m_content.m_rows.resize(1u);
        DRW_TableCell& validCell =
            validTable->m_content.m_rows.front().m_cells.emplace_back();
        validCell.m_type = 1;
        validCell.m_contents.emplace_back();
        validCell.m_contents.back().m_type = 1;
        validCell.m_contents.back().m_text = "count bound";
        validTable->attlist.push_back(validAttribute);
        validData.mBlock->ent.push_back(validTable);
        dx_iface validAdapter;
        validAdapter.cData = &validData;
        validAdapter.currentBlock = validData.mBlock;
        const bool validWritten = validAdapter.fileExport(
            path.string(), DRW::AC1032, binary, &validData, false);
        t.expect(validWritten,
                 "TABLE with one owned attribute remains writable");

        { std::ofstream existing(path, std::ios::binary); existing << sentinel; }
        dx_data data;
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->tag = "COUNT_BOUND";
        attribute->text = "value";
        auto* table = new DRW_Table;
        table->m_hasSemanticContent = true;
        table->m_semanticContentComplete = true;
        table->m_content.m_columns.resize(1u);
        table->m_content.m_rows.resize(1u);
        DRW_TableCell& cell = table->m_content.m_rows.front().m_cells.emplace_back();
        cell.m_type = 1;
        cell.m_contents.emplace_back();
        cell.m_contents.back().m_type = 1;
        cell.m_contents.back().m_text = "count bound";
        table->attlist.assign(overLimitCount, attribute);
        data.mBlock->ent.push_back(table);
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        const bool written = adapter.fileExport(
            path.string(), DRW::AC1032, binary, &data, false);
        std::ifstream saved(path, std::ios::binary);
        const std::string contents{
            std::istreambuf_iterator<char>{saved},
            std::istreambuf_iterator<char>{}};
        t.expect(!written && contents == sentinel,
                 "TABLE attribute chains above the owned-object bound preserve the destination");
        table->attlist.resize(1u);
        const bool retried = adapter.fileExport(
            path.string(), DRW::AC1032, binary, &data, false);
        t.expect(retried,
                 "TABLE attribute count refusal accepts corrected same-adapter retry");
    }
}

void testGroupSetterBounds(TestContext& t) {
    const std::size_t overLimitCount = DRW_Dictionary::kMaxEntries + 1u;
    std::list<DRW_Group> groups;
    for (std::size_t index = 0u; index < overLimitCount; ++index)
        groups.emplace_back();

    dxfRW rejected("");
    const bool adopted = rejected.adoptGroupsForWrite(groups);
    t.expect(!adopted && groups.size() == overLimitCount
                 && rejected.groupsForWrite().empty(),
             "over-limit GROUP adoption preserves the caller list without staging a vector");

    std::list<DRW_Group> validGroups;
    validGroups.emplace_back();
    validGroups.front().name = "GROUP_ADOPTION_CONTROL";
    dxfRW accepted("");
    const bool validAdopted = accepted.adoptGroupsForWrite(validGroups);
    const bool retained = validAdopted
        && accepted.groupsForWrite().size() == 1u
        && accepted.groupsForWrite().front().name == "GROUP_ADOPTION_CONTROL";
    accepted.returnAdoptedGroupsForWrite(validGroups);
    t.expect(retained && validGroups.size() == 1u
                 && validGroups.front().name == "GROUP_ADOPTION_CONTROL",
             "in-limit GROUP adoption and ownership return remain intact");

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW codec("");
        DxfGroupSetterTestAccess::configureWriter(codec, output, binary);
        const std::string sentinel = "GROUP_SETTER_DESTINATION_SENTINEL";
        output << sentinel;
        std::vector<DRW_Group> oversized(overLimitCount);
        codec.setGroups(oversized);
        const bool rejectedBeforeCopy = codec.groupsForWrite().empty();
        const bool refused = !DxfGroupSetterTestAccess::plan(codec);
        t.expect(rejectedBeforeCopy && refused && output.str() == sentinel,
                 "over-limit GROUP vector setter refuses before copying and preserves destination");

        DRW_Group corrected;
        corrected.name = "GROUP_SETTER_RETRY";
        codec.setGroups({corrected});
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        const bool retried = DxfGroupSetterTestAccess::plan(codec);
        t.expect(retried && codec.groupsForWrite().size() == 1u
                     && codec.groupsForWrite().front().name == corrected.name
                     && output.str() == sentinel,
                 "corrected GROUP setter input replans on the same codec after refusal");
    }

    const std::size_t maxItems = DRW::kMaxDxfTypedTableItems;
    const std::size_t nonHandleItems = 30u;
    const std::size_t expectedOverLastGroupHandles =
        maxItems - nonHandleItems + 1u
        - 9u * DRW_Group::kMaxEntityHandles;
    const auto makeGroupRows = [=](std::size_t totalHandles) {
        std::vector<DRW_Group> result(10u);
        for (DRW_Group& group : result) {
            const std::size_t count = std::min(
                totalHandles, DRW_Group::kMaxEntityHandles);
            group.m_entityHandles.resize(count, 0x30u);
            totalHandles -= count;
        }
        return result;
    };
    std::vector<DRW_Group> smallGroups(1u);
    smallGroups.front().name = "GROUP_BOUND";
    smallGroups.front().m_description = "small description";
    std::size_t smallBytes = 0u;
    std::size_t smallItems = 0u;
    const bool smallMeasured = DxfGroupSetterTestAccess::estimateGroups(
        smallGroups, DRW::kMaxDxfTypedTableRetainedBytes,
        smallBytes, smallItems);
    std::size_t exactSmallBytes = 0u;
    std::size_t exactSmallItems = 0u;
    const bool exactSmallAccepted = smallMeasured
        && DxfGroupSetterTestAccess::estimateGroups(
            smallGroups, smallBytes, exactSmallBytes, exactSmallItems)
        && exactSmallBytes == smallBytes && exactSmallItems == smallItems;
    std::size_t belowSmallBytes = 0u;
    std::size_t belowSmallItems = 0u;
    const bool belowSmallRejected = smallMeasured && smallBytes > 0u
        && !DxfGroupSetterTestAccess::estimateGroups(
            smallGroups, smallBytes - 1u,
            belowSmallBytes, belowSmallItems);

    std::vector<DRW_Group> exactNested =
        makeGroupRows(maxItems - nonHandleItems);
    std::size_t exactNestedBytes = 0u;
    std::size_t exactNestedItems = 0u;
    const bool exactNestedMeasured =
        DxfGroupSetterTestAccess::estimateGroups(
            exactNested, DRW::kMaxDxfTypedTableRetainedBytes,
            exactNestedBytes, exactNestedItems)
        && exactNestedItems == maxItems;
    std::vector<DRW_Group> overNested =
        makeGroupRows(maxItems - nonHandleItems + 1u);
    std::size_t overNestedBytes = 0u;
    std::size_t overNestedItems = 0u;
    const bool overNestedMeasured =
        !DxfGroupSetterTestAccess::estimateGroups(
            overNested, DRW::kMaxDxfTypedTableRetainedBytes,
            overNestedBytes, overNestedItems);
    t.expect(exactSmallAccepted && belowSmallRejected
                 && exactNestedMeasured && overNestedMeasured,
             "GROUP estimator accepts exact byte and aggregate-item boundaries and rejects one byte or one handle over");

    bool exactBytePayloadAccepted = false;
    bool overBytePayloadRejected = false;
    bool overByteSetterCleared = false;
    {
        std::vector<DRW_Group> byteBoundGroups(1u);
        std::size_t emptyBytes = 0u;
        std::size_t emptyItems = 0u;
        const bool emptyMeasured =
            DxfGroupSetterTestAccess::estimateGroups(
                byteBoundGroups, DRW::kMaxDxfTypedTableRetainedBytes,
                emptyBytes, emptyItems);
        if (emptyMeasured
            && emptyBytes < DRW::kMaxDxfTypedTableRetainedBytes) {
            const std::size_t exactDescriptionBytes =
                DRW::kMaxDxfTypedTableRetainedBytes - emptyBytes;
            byteBoundGroups.front().m_description.assign(
                exactDescriptionBytes, 'x');
            std::size_t measuredExactBytes = 0u;
            std::size_t measuredExactItems = 0u;
            exactBytePayloadAccepted =
                DxfGroupSetterTestAccess::estimateGroups(
                    byteBoundGroups,
                    DRW::kMaxDxfTypedTableRetainedBytes,
                    measuredExactBytes, measuredExactItems)
                && measuredExactBytes
                    == DRW::kMaxDxfTypedTableRetainedBytes;
            byteBoundGroups.front().m_description.push_back('x');
            std::size_t measuredOverBytes = 0u;
            std::size_t measuredOverItems = 0u;
            overBytePayloadRejected =
                !DxfGroupSetterTestAccess::estimateGroups(
                    byteBoundGroups,
                    DRW::kMaxDxfTypedTableRetainedBytes,
                    measuredOverBytes, measuredOverItems);
            dxfRW byteBoundSetter("");
            byteBoundSetter.setGroups(smallGroups);
            byteBoundSetter.setGroups(byteBoundGroups);
            overByteSetterCleared =
                DxfGroupSetterTestAccess::groupsRejected(byteBoundSetter)
                && byteBoundSetter.groupsForWrite().empty();
        }
    }
    t.expect(exactBytePayloadAccepted && overBytePayloadRejected
                 && overByteSetterCleared,
             "GROUP setter accepts exactly 64 MiB of accounted payload and rejects one byte over before copying");

    dxfRW nestedSetter("");
    nestedSetter.setGroups(exactNested);
    const bool exactSetterAccepted =
        !DxfGroupSetterTestAccess::groupsRejected(nestedSetter)
        && nestedSetter.groupsForWrite().size() == exactNested.size();
    nestedSetter.setGroups(overNested);
    const bool overSetterCleared =
        DxfGroupSetterTestAccess::groupsRejected(nestedSetter)
        && nestedSetter.groupsForWrite().empty()
        && overNested.size() == 10u
        && overNested.back().m_entityHandles.size()
            == expectedOverLastGroupHandles;
    t.expect(exactSetterAccepted && overSetterCleared,
             "GROUP setter accepts the exact aggregate-work ceiling and clears stale state on pre-copy overflow");

    std::list<DRW_Group> overNestedList;
    for (DRW_Group& group : overNested)
        overNestedList.emplace_back(std::move(group));
    dxfRW nestedAdoption("");
    DRW_Group prior;
    prior.name = "GROUP_ADOPTION_STALE";
    nestedAdoption.setGroups({prior});
    const bool overAdoptionRefused =
        !nestedAdoption.adoptGroupsForWrite(overNestedList);
    const bool overAdoptionPreserved =
        overAdoptionRefused
        && DxfGroupSetterTestAccess::groupsRejected(nestedAdoption)
        && nestedAdoption.groupsForWrite().empty()
        && overNestedList.size() == 10u
        && overNestedList.back().m_entityHandles.size()
            == expectedOverLastGroupHandles;
    std::size_t listBytes = 0u;
    std::size_t listItems = 0u;
    const bool listOverflowMeasured =
        !DxfGroupSetterTestAccess::estimateGroups(
            overNestedList, DRW::kMaxDxfTypedTableRetainedBytes,
            listBytes, listItems);
    t.expect(overAdoptionPreserved && listOverflowMeasured,
             "GROUP list adoption rejects aggregate overflow before moving any member and clears stale state");

    dxfRW allocationCodec("");
    const std::size_t failuresBefore = materialFailedAllocations;
    {
        MaterialAllocationFailure failCopy(0);
        allocationCodec.setGroups(smallGroups);
    }
    const bool allocationFailureRejected =
        materialFailedAllocations > failuresBefore
        && DxfGroupSetterTestAccess::groupsRejected(allocationCodec)
        && allocationCodec.groupsForWrite().empty();
    allocationCodec.setGroups(smallGroups);
    const bool allocationRetry =
        !DxfGroupSetterTestAccess::groupsRejected(allocationCodec)
        && allocationCodec.groupsForWrite().size() == 1u;
    t.expect(allocationFailureRejected && allocationRetry,
             "GROUP setter catches const-copy allocation failure and accepts corrected retry");

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW planner("");
        DRW_Group plannedGroup;
        plannedGroup.handle = 0xD801u;
        plannedGroup.name = "GROUP_PLAN_ALLOCATION_RETRY";
        planner.setGroups({plannedGroup});
        planner.setHandleRemap({{plannedGroup.handle, 0xE001u}});
        DxfGroupSetterTestAccess::configureWriter(planner, output, binary);
        constexpr long allocationProbe = 1000000L;
        materialAllocationCountdown = allocationProbe;
        const bool measuredPlan = DxfGroupSetterTestAccess::plan(planner);
        const long plannedAllocations =
            allocationProbe - materialAllocationCountdown;
        materialAllocationCountdown = -1;
        const bool calibrated = measuredPlan && plannedAllocations > 0L
            && DxfGroupSetterTestAccess::groupPlanFrozen(planner)
            && DxfGroupSetterTestAccess::plannedGroupHandleCount(planner) == 1u;
        DxfGroupSetterTestAccess::resetWriteSession(planner);
        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        for (long allocation = 0;
             calibrated && allocation < plannedAllocations; ++allocation) {
            const std::size_t failuresBefore = materialFailedAllocations;
            bool firstPlan = false;
            {
                MaterialAllocationFailure failure(allocation);
                firstPlan = DxfGroupSetterTestAccess::plan(planner);
            }
            const bool rolledBack = !firstPlan
                && materialFailedAllocations == failuresBefore + 1u
                && !DxfGroupSetterTestAccess::groupPlanFrozen(planner)
                && DxfGroupSetterTestAccess::plannedGroupHandleCount(planner)
                    == 0u;
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;
            DxfGroupSetterTestAccess::resetWriteSession(planner);
            const bool retried = rolledBack
                && DxfGroupSetterTestAccess::plan(planner)
                && DxfGroupSetterTestAccess::groupPlanFrozen(planner)
                && DxfGroupSetterTestAccess::plannedGroupHandleCount(planner)
                    == 1u
                && DxfGroupSetterTestAccess::plannedGroupHandle(planner, 0u)
                    == 0xE001u;
            everyOffsetRetried = everyOffsetRetried && retried;
            DxfGroupSetterTestAccess::resetWriteSession(planner);
        }
        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == plannedAllocations,
                 binary
                     ? "binary GROUP handle planning rolls back every calibrated allocation failure"
                     : "ASCII GROUP handle planning rolls back every calibrated allocation failure");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary GROUP handle planning accepts same-codec retry after every allocation failure"
                     : "ASCII GROUP handle planning accepts same-codec retry after every allocation failure");
    }

    std::list<DRW_Group> allocationGroups(1u);
    allocationGroups.front().name = "GROUP_ADOPTION_ALLOCATION";
    dxfRW allocationAdopter("");
    const std::size_t adoptionFailuresBefore = materialFailedAllocations;
    bool adoptionAllocationFailed = false;
    {
        MaterialAllocationFailure failReserve(0);
        adoptionAllocationFailed =
            !allocationAdopter.adoptGroupsForWrite(allocationGroups);
    }
    const bool adoptionFailurePreservedInput =
        adoptionAllocationFailed
        && materialFailedAllocations > adoptionFailuresBefore
        && DxfGroupSetterTestAccess::groupsRejected(allocationAdopter)
        && allocationAdopter.groupsForWrite().empty()
        && allocationGroups.size() == 1u
        && allocationGroups.front().name == "GROUP_ADOPTION_ALLOCATION";
    const bool adoptionRetry =
        allocationAdopter.adoptGroupsForWrite(allocationGroups)
        && allocationAdopter.groupsForWrite().size() == 1u
        && allocationAdopter.groupsForWrite().front().name
            == "GROUP_ADOPTION_ALLOCATION";
    allocationAdopter.returnAdoptedGroupsForWrite(allocationGroups);
    t.expect(adoptionFailurePreservedInput && adoptionRetry
                 && allocationGroups.size() == 1u
                 && allocationGroups.front().name
                    == "GROUP_ADOPTION_ALLOCATION",
             "GROUP list reserve allocation failure preserves caller data and accepts corrected retry/return");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto outputPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-group-nested-setter-bound-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "GROUP_NESTED_WRITE_SENTINEL\n";
        {
            std::ofstream seed(outputPath,
                               std::ios::binary | std::ios::trunc);
            seed << sentinel;
        }
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(outputPath.string().c_str());
        adapter.dxfW = &writer;
        std::vector<DRW_Group> rejectedRows =
            makeGroupRows(maxItems - nonHandleItems + 1u);
        std::list<DRW_Group> rejectedList;
        for (DRW_Group& group : rejectedRows)
            rejectedList.emplace_back(std::move(group));
        const bool refusedAtAdoption =
            !writer.adoptGroupsForWrite(rejectedList);
        const bool refusedWrite = !writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream preservedInput(outputPath, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        const bool callerPreserved = rejectedList.size() == 10u
            && rejectedList.back().m_entityHandles.size()
                == expectedOverLastGroupHandles;
        writer.setGroups(std::vector<DRW_Group>{});
        const bool retried = writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream outputInput(outputPath, std::ios::binary);
        const std::string output(
            (std::istreambuf_iterator<char>(outputInput)),
            std::istreambuf_iterator<char>());
        t.expect(refusedAtAdoption && refusedWrite
                     && preserved == sentinel && callerPreserved
                     && retried && output != sentinel,
                 binary
                     ? "binary nested GROUP overflow preserves caller/destination and succeeds after corrected retry"
                     : "ASCII nested GROUP overflow preserves caller/destination and succeeds after corrected retry");
        adapter.dxfW = nullptr;
        std::error_code removeError;
        std::filesystem::remove(outputPath, removeError);
    }
}

void testGeneratedDictionarySourceAllocationFailure(TestContext& t) {
    using Edge = DRW_Dictionary::Entry::DxfHandleCode;
    struct Candidate {
        std::unique_ptr<DRW_Dictionary> nod;
        std::unique_ptr<DRW_Dictionary> groups;
        std::unique_ptr<DRW_Dictionary> images;
    };
    const auto makeCandidate = [](std::uint32_t base, bool withChildren) {
        Candidate candidate;
        candidate.nod = std::make_unique<DRW_Dictionary>();
        candidate.nod->handle = base;
        if (!withChildren) {
            candidate.nod->m_entries.push_back(
                {"ROOT_ENTRY", base + 1u, Edge::SoftOwner});
            return candidate;
        }

        candidate.groups = std::make_unique<DRW_Dictionary>();
        candidate.groups->handle = base + 1u;
        candidate.groups->parentHandle = base;
        candidate.groups->m_entries.push_back(
            {"GROUP_ENTRY", base + 3u, Edge::SoftOwner});
        candidate.images = std::make_unique<DRW_Dictionary>();
        candidate.images->handle = base + 2u;
        candidate.images->parentHandle = base;
        candidate.images->m_entries.push_back(
            {"IMAGE_ENTRY", base + 4u, Edge::SoftOwner});
        candidate.nod->m_entries.push_back(
            {"ACAD_GROUP", base + 1u, Edge::SoftOwner});
        candidate.nod->m_entries.push_back(
            {"ACAD_IMAGE_DICT", base + 2u, Edge::SoftOwner});
        return candidate;
    };
    const auto install = [](dxfRW& codec, Candidate&& candidate) {
        return codec.setGeneratedDictionarySourceRecords(
            std::move(candidate.nod), std::move(candidate.groups),
            std::move(candidate.images), 7u);
    };
    const auto isPrior = [](const dxfRW& codec) {
        const DRW_Dictionary* nod =
            DxfGroupSetterTestAccess::generatedNodSource(codec);
        return DxfGroupSetterTestAccess::generatedNodSourceHandle(codec)
                == 0xA540u
            && nod != nullptr && nod->m_entries.size() == 1u
            && nod->m_entries.front().m_name == "ROOT_ENTRY"
            && nod->m_entries.front().m_handle == 0xA541u
            && DxfGroupSetterTestAccess::generatedGroupDictionarySource(codec)
                == nullptr
            && DxfGroupSetterTestAccess::generatedImageDictionarySource(codec)
                == nullptr;
    };
    const auto isReplacement = [](const dxfRW& codec, bool withChildren) {
        const DRW_Dictionary* nod =
            DxfGroupSetterTestAccess::generatedNodSource(codec);
        if (DxfGroupSetterTestAccess::generatedNodSourceHandle(codec)
                != 0xA550u
            || nod == nullptr || nod->m_entries.size()
                != (withChildren ? 2u : 1u))
            return false;
        if (!withChildren)
            return nod->m_entries.front().m_name == "ROOT_ENTRY"
                && nod->m_entries.front().m_handle == 0xA551u
                && DxfGroupSetterTestAccess::generatedGroupDictionarySource(
                    codec) == nullptr
                && DxfGroupSetterTestAccess::generatedImageDictionarySource(
                    codec) == nullptr;
        const DRW_Dictionary* groups =
            DxfGroupSetterTestAccess::generatedGroupDictionarySource(codec);
        const DRW_Dictionary* images =
            DxfGroupSetterTestAccess::generatedImageDictionarySource(codec);
        return nod->m_entries[0].m_name == "ACAD_GROUP"
            && nod->m_entries[0].m_handle == 0xA551u
            && nod->m_entries[1].m_name == "ACAD_IMAGE_DICT"
            && nod->m_entries[1].m_handle == 0xA552u
            && groups != nullptr && groups->handle == 0xA551u
            && groups->parentHandle == 0xA550u
            && groups->m_entries.size() == 1u
            && groups->m_entries.front().m_name == "GROUP_ENTRY"
            && images != nullptr && images->handle == 0xA552u
            && images->parentHandle == 0xA550u
            && images->m_entries.size() == 1u
            && images->m_entries.front().m_name == "IMAGE_ENTRY";
    };

    bool allProfilesPassed = true;
    std::size_t totalFaults = 0u;
    for (const bool withChildren : {false, true}) {
        bool reachedPastLastAllocation = false;
        std::size_t faults = 0u;
        for (long offset = 0; offset < 128; ++offset) {
            dxfRW codec("");
            const bool previousInstalled = install(
                codec, makeCandidate(0xA540u, false));
            Candidate candidate = makeCandidate(0xA550u, withChildren);
            const std::size_t failuresBefore = materialFailedAllocations;
            bool accepted = false;
            {
                MaterialAllocationFailure failure(offset);
                accepted = install(codec, std::move(candidate));
            }
            const bool injected = materialFailedAllocations
                == failuresBefore + 1u;
            if (!injected) {
                const bool complete = previousInstalled && accepted
                    && isReplacement(codec, withChildren);
                allProfilesPassed = allProfilesPassed && complete;
                reachedPastLastAllocation = true;
                break;
            }

            ++faults;
            const bool rejectedAtomically = previousInstalled && !accepted
                && candidate.nod == nullptr && isPrior(codec);
            const bool retried = rejectedAtomically
                && install(codec, makeCandidate(0xA550u, withChildren))
                && isReplacement(codec, withChildren);
            allProfilesPassed = allProfilesPassed && rejectedAtomically
                && retried;
        }
        totalFaults += faults;
        allProfilesPassed = allProfilesPassed && reachedPastLastAllocation
            && faults > 0u;
    }
    t.expect(allProfilesPassed && totalFaults > 2u,
             "generated NOD/GROUP/IMAGE dictionary admission sweeps every allocation, preserves prior owned state, and accepts same-codec retry after each injected failure");
}
}
