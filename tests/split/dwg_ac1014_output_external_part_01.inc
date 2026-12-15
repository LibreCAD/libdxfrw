// SPDX-License-Identifier: GPL-2.0-or-later
#line 2191 "tests/dwg_ac1014_output_external_tests.cpp"
namespace {
bool strictOutputRefuses(dx_iface& reader, dx_data& data) {
    std::error_code error;
    const auto scratch = libdxfrw_test::reserveTestScratch(
        std::filesystem::temp_directory_path(), "libdxfrw-legacy-raw-output", error);
    if (error || scratch.empty()) return false;
    const auto destination = scratch / "out.dxf";
    const std::string sentinel = "unqualified legacy source destination preserved\n";
    bool preserved = true;
    for (bool binary : {false, true}) {
        { std::ofstream out(destination, std::ios::binary | std::ios::trunc); out << sentinel; }
        if (write(reader, data, destination.string(), binary)
            || bytes(destination) != sentinel) preserved = false;
    }
    std::filesystem::remove_all(scratch, error);
    return preserved && !error;
}

bool legacyTableStyleDictionarySource(const std::string& input) {
    dx_data data;
    const auto source = bytes(input);
    const auto version = source.compare(0u, 6u, "AC1012") == 0 ? DRW::AC1012 : DRW::AC1014;
    LegacyStyleJoinAdapter reader(data, version);
    if (!reader.fileImport(input, &data, false)
        || !reader.joined()
        || !DxIfaceStandardDwgCaptureTestAccess::legacyRootTableStyleSource(data)
        || !DxIfaceStandardDwgCaptureTestAccess::legacyTableStyleDictionarySource(data)
        || !strictOutputRefuses(reader, data)) return false;
    dx_data withoutResource;
    LegacyStyleJoinAdapter ordinary(withoutResource, version, false);
    return ordinary.fileImport(input, &withoutResource, false)
        && ordinary.joined()
        && DxIfaceStandardDwgCaptureTestAccess::legacyRootTableStyleSource(withoutResource)
        && DxIfaceStandardDwgCaptureTestAccess::legacyTableStyleDictionarySource(withoutResource);
}

bool checkLegacyMalformed(const std::string& input, const std::string& corrected,
                          const std::string& damaged) {
    if (damaged != "dictionary" && damaged != "cellmap") return false;
    dx_iface reader;
    dx_data bad;
    if (!reader.fileImport(input, &bad, false) || bad.sourceVersion != DRW::AC1014
        || bad.dwgReadOutcome.observations.objectParseFailures != 1u) return false;
    const auto badHandle = damaged == "dictionary" ? 0x12u : 0xc1u;
    if (DxIfaceStandardDwgCaptureTestAccess::hasOpaqueSource(bad, badHandle)) return false;
    const auto source = bytes(input);
    const bool otherRetained = damaged == "dictionary"
        ? DxIfaceStandardDwgCaptureTestAccess::legacyRawFrame(
              bad, 0xc1u, source, 17516u, 708u, "CELLSTYLEMAP", "AcDbCellStyleMap")
        : DxIfaceStandardDwgCaptureTestAccess::legacyRawFrame(
              bad, 0x12u, source, 5221u, 28u, "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault");
    if (!otherRetained || !strictOutputRefuses(reader, bad)) return false;
    dx_data retry;
    return reader.fileImport(corrected, &retry, false)
        && retry.dwgReadOutcome.observations.objectParseFailures == 0u
        && DxIfaceStandardDwgCaptureTestAccess::legacyRawPair(
            retry, bytes(corrected), 0xc1u, 17516u, 5221u, 28u);
}

bool checkLegacyDefaultRoleFallback(const std::string& input, const std::string& corrected) {
    dx_iface reader;
    dx_data bad;
    if (!reader.fileImport(input, &bad, false) || bad.sourceVersion != DRW::AC1014
        || bad.dwgReadOutcome.observations.objectParseFailures != 0u
        || !DxIfaceStandardDwgCaptureTestAccess::legacyRawFrame(
            bad, 0x12u, bytes(input), 5221u, 28u,
            "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault")
        || std::any_of(bad.dictionaryWithDefaults.begin(), bad.dictionaryWithDefaults.end(),
            [](const DRW_DictionaryWithDefault& item) { return item.handle == 0x12u; })
        || !strictOutputRefuses(reader, bad)) return false;
    dx_data retry;
    return reader.fileImport(corrected, &retry, false)
        && retry.dwgReadOutcome.observations.objectParseFailures == 0u
        && DxIfaceStandardDwgCaptureTestAccess::legacyRawPair(
            retry, bytes(corrected), 0xc1u, 17516u, 5221u, 28u);
}

bool checkLegacyEedUtf8Source(const std::string& input) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(input, &data, false)
        || (data.sourceVersion != DRW::AC1012 && data.sourceVersion != DRW::AC1014)
        || data.dwgReadOutcome.observations.objectParseFailures != 0u) return false;
    if (data.sourceVersion == DRW::AC1014
        && !DxIfaceStandardDwgCaptureTestAccess::legacyRawPair(
            data, bytes(input), 0xc1u, 17516u, 5221u, 28u)) return false;
    const auto dictionary = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
        [](const DRW_Dictionary& item) { return item.handle == 0x31u; });
    if (dictionary == data.dictionaries.end() || dictionary->extData.size() < 4u
        || !DxIfaceStandardDwgCaptureTestAccess::cleanDictionaryText(data, 0x31u)) return false;
    const auto text = [](const DRW_Variant* value, int code, const char* expected) {
        return value && value->code() == code && value->type() == DRW_Variant::STRING
            && value->content.s && *value->content.s == expected;
    };
    if (!data.mBlock) return false;
    const auto line = std::find_if(data.mBlock->ent.begin(), data.mBlock->ent.end(),
        [](const DRW_Entity* entity) { return entity && entity->handle == 0x30u; });
    if (line == data.mBlock->ent.end() || !dynamic_cast<const DRW_Line*>(*line)
        || (*line)->extData.size() != 5u) return false;
    const auto& entityEed = (*line)->extData;
    const bool decoded = text(entityEed[0].get(), 1001, "CODEPAGE_TEST")
        && text(entityEed[1].get(), 1000, "ASCII")
        && text(entityEed[2].get(), 1000, "caf\xC3\xA9")
        && text(entityEed[3].get(), 1000, "\xE2\x82\xAC\xE6\xBC\xA2")
        && entityEed[4] && entityEed[4]->code() == 1070
        && entityEed[4]->type() == DRW_Variant::INTEGER && entityEed[4]->i_val() == 42
        && text(dictionary->extData[0], 1001, "CODEPAGE_TEST")
        && text(dictionary->extData[1], 1000, "caf\xC3\xA9")
        && text(dictionary->extData[2], 1000, "\xE2\x82\xAC\xE6\xBC\xA2")
        && dictionary->extData[3] && dictionary->extData[3]->code() == 1070
        && dictionary->extData[3]->type() == DRW_Variant::INTEGER
        && dictionary->extData[3]->i_val() == -42;
    if (!decoded || !DxIfaceStandardDwgCaptureTestAccess::legacyUtf8EedSource(data)) return false;
    auto& frameBytes = DxIfaceStandardDwgCaptureTestAccess::legacyUtf8EedBytes(data);
    const std::size_t padding = data.sourceVersion == DRW::AC1012 ? 4u : 6u;
    if (frameBytes.size() != (data.sourceVersion == DRW::AC1012 ? 60u : 38u)) return false;
    for (std::size_t bit = 0; bit < frameBytes.size() * 8u; ++bit) {
        frameBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        const bool accepted = DxIfaceStandardDwgCaptureTestAccess::legacyUtf8EedSource(data);
        frameBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        if (accepted != (bit >= frameBytes.size() * 8u - padding)) return false;
    }
    auto app = std::find_if(data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& item) { return item.handle == 0x2fu; });
    if (app == data.appIds.end()) return false;
    const std::string originalName = app->name;
    app->name += "X";
    const bool changedAccepted = DxIfaceStandardDwgCaptureTestAccess::legacyUtf8EedSource(data);
    app->name = originalName;
    if (changedAccepted || !DxIfaceStandardDwgCaptureTestAccess::legacyUtf8EedSource(data)) return false;
    return strictOutputRefuses(reader, data)
        && (data.sourceVersion != DRW::AC1014
            || DxIfaceStandardDwgCaptureTestAccess::legacyRawPair(
                data, bytes(input), 0xc1u, 17516u, 5221u, 28u));
}

bool checkR13EedSource(const std::string& input) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(input, &data, false) || data.sourceVersion != DRW::AC1012
        || data.dwgReadOutcome.observations.objectParseFailures != 0u
        || !DxIfaceStandardDwgCaptureTestAccess::r13EedSource(data)
        || !DxIfaceStandardDwgCaptureTestAccess::legacyRawPair(
            data, bytes(input), 0xbbu, 17278u, 5190u, 51u)) return false;
    auto& frameBytes = DxIfaceStandardDwgCaptureTestAccess::r13EedBytes(data);
    if (frameBytes.size() != 35u) return false;
    for (std::size_t bit = 0; bit < frameBytes.size() * 8u; ++bit) {
        frameBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        const bool accepted = DxIfaceStandardDwgCaptureTestAccess::r13EedSource(data);
        frameBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        if (accepted != (bit >= frameBytes.size() * 8u - 6u)) return false;
    }
    auto app = std::find_if(data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& candidate) { return candidate.handle == 0x2au; });
    if (app == data.appIds.end()) return false;
    const auto original = app->name;
    app->name += "X";
    const bool changedAccepted = DxIfaceStandardDwgCaptureTestAccess::r13EedSource(data);
    app->name = original;
    if (changedAccepted || !DxIfaceStandardDwgCaptureTestAccess::r13EedSource(data)) return false;
    return strictOutputRefuses(reader, data)
        && DxIfaceStandardDwgCaptureTestAccess::legacyRawPair(
            data, bytes(input), 0xbbu, 17278u, 5190u, 51u);
}

bool r13GeneratedGuard(const std::string& input, const std::filesystem::path& output) {
    dx_iface adapter;
    dx_data source;
    if (!adapter.fileImport(input, &source, false)
        || !checkR14Generated(source, DRW::AC1012)) return false;
    for (const std::uint32_t handle : {0xcu, 0x17u, 0x19u})
        if (!DxIfaceStandardDwgCaptureTestAccess::dictionaryProof(source, handle)) return false;
    if (!DxIfaceStandardDwgCaptureTestAccess::styleProof(source, 0x18u)) return false;
    for (const int fault : {12, 13}) {
        DxIfaceStandardDwgCaptureTestAccess::sourceBit(source, fault) ^= 1u;
        const bool accepted = fault == 12
            ? DxIfaceStandardDwgCaptureTestAccess::dictionaryProof(source, 0x19u)
            : DxIfaceStandardDwgCaptureTestAccess::styleProof(source, 0x18u);
        DxIfaceStandardDwgCaptureTestAccess::sourceBit(source, fault) ^= 1u;
        if (accepted) return false;
    }
    const std::string sentinel = "AC1012 strict destination preserved\n";
    if (source.mLineStyles.size() != 1u) return false;
    const auto& style = source.mLineStyles.front();
    auto dictionary = std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
        [&style](const DRW_Dictionary& item) { return item.handle == style.parentHandle; });
    if (dictionary == source.dictionaries.end()) return false;
    auto entry = std::find_if(dictionary->m_entries.begin(), dictionary->m_entries.end(),
        [&style](const DRW_Dictionary::Entry& item) { return item.m_handle == style.handle; });
    if (entry == dictionary->m_entries.end() || entry->m_name != style.name) return false;
    const auto originalName = entry->m_name;
    auto caseVariant = originalName;
    std::transform(caseVariant.begin(), caseVariant.end(), caseVariant.begin(),
        [](unsigned char c) { return static_cast<char>(c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c); });
    if (caseVariant == originalName) return false;
    for (const bool binary : {false, true}) {
        entry->m_name = caseVariant;
        { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; }
        std::ostringstream diagnostics;
        auto* previous = std::cerr.rdbuf(diagnostics.rdbuf());
        const bool changedNameAccepted = adapter.fileExport(output.string(), DRW::AC1014,
            binary, &source, true, false, dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::RequireComplete);
        std::cerr.rdbuf(previous);
        if (changedNameAccepted || bytes(output) != sentinel
            || diagnostics.str().find("AC1012 ACAD_MLINESTYLE dictionary duplicate-merge semantics lack native qualification")
                == std::string::npos) return false;
        entry->m_name = originalName;
        { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; }
        if (write(adapter, source, output.string(), binary) || bytes(output) != sentinel
            || !write(adapter, source, output.string(), binary, DRW::AC1014,
                      dx_dwgReadCompletenessPolicy::AllowPartial)) return false;
        dx_iface fresh;
        dx_data readback;
        if (!fresh.fileImport(output.string(), &readback, false)
            || !checkR14Generated(readback)) return false;
    }
    return true;
}

bool generatedInsertRetry(const std::string& input, const std::filesystem::path& output) {
    dx_iface adapter;
    dx_data source;
    if (!adapter.fileImport(input, &source, false)
        || source.sourceVersion != DRW::AC1014
        || source.mLineStyles.size() != 1u) return false;
    auto& style = source.mLineStyles.front();
    const double original = style.startAngle;
    const std::string sentinel = "generated INSERT retry destination\n";
    for (const bool binary : {false, true}) {
        { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; }
        style.startAngle = original + 1.0;
        const bool failed = !write(adapter, source, output.string(), binary)
            && bytes(output) == sentinel;
        style.startAngle = original;
        if (!failed || !write(adapter, source, output.string(), binary)) return false;
        dx_iface fresh;
        dx_data reopened;
        if (!fresh.fileImport(output.string(), &reopened, false)
            || reopened.mLineStyles.size() != 1u) return false;
    }
    return true;
}

bool generatedR2000DefaultRetry(const std::string& input, const std::filesystem::path& output) {
    dx_iface adapter;
    dx_data source;
    if (!adapter.fileImport(input, &source, false)
        || source.sourceVersion != DRW::AC1015
        || source.dictionaryWithDefaults.size() != 1u
        || source.placeholders.size() != 1u
        || source.mLineStyles.size() != 1u
        || source.mLineStyles.front().elements.size() != 2u
        || source.layouts.size() != 2u) return false;
    auto& placeholder = source.placeholders.front();
    auto& element = source.mLineStyles.front().elements.front();
    auto& style = source.mLineStyles.front();
    auto& layout = source.layouts.front();
    const auto reactors = placeholder.reactorHandles;
    const auto linetype = element.linetypeIndex;
    const auto layoutOwner = layout.parentHandle;
    const auto angle = style.startAngle;
    auto& styleBytes = DxIfaceStandardDwgCaptureTestAccess::mlineSourceBytes(source, style.handle);
    if (styleBytes.empty()) return false;
    const std::string sentinel = "generated R2000 default graph retry\n";
    for (const DRW::Version target : {DRW::AC1015, DRW::AC1024}) for (const bool binary : {false, true})
    for (const int fault : {0, 1, 2, 3, 4}) {
        if (target != DRW::AC1015 && fault >= 3) continue;
        { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; }
        if (fault == 0) placeholder.reactorHandles = {DRW::NoHandle};
        else if (fault == 1) element.linetypeIndex = 7;
        else if (fault == 2) layout.parentHandle = DRW::NoHandle;
        else if (fault == 3) styleBytes.front() ^= 1u;
        else style.startAngle = angle + 1.0;
        const bool failed = !write(adapter, source, output.string(), binary, target,
                                   dx_dwgReadCompletenessPolicy::RequireComplete)
            && bytes(output) == sentinel;
        placeholder.reactorHandles = reactors;
        element.linetypeIndex = linetype;
        layout.parentHandle = layoutOwner;
        if (fault == 3) styleBytes.front() ^= 1u;
        style.startAngle = angle;
        if (!failed || !write(adapter, source, output.string(), binary, target,
                              dx_dwgReadCompletenessPolicy::RequireComplete)) return false;
        dx_iface fresh;
        dx_data reopened;
        if (!fresh.fileImport(output.string(), &reopened, false)
            || reopened.sourceVersion != target
            || !reopened.hasNamedObjectDictionary
            || reopened.dictionaryWithDefaults.size() != 1u
            || reopened.rawPlaceholders.size() != 1u) return false;
        const auto& dictionary = reopened.dictionaryWithDefaults.front();
        const auto& child = reopened.rawPlaceholders.front();
        const auto root = std::find_if(reopened.namedObjectDictionary.m_entries.begin(),
            reopened.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        if (root == reopened.namedObjectDictionary.m_entries.end()
            || root->m_handle != dictionary.handle
            || dictionary.parentHandle != reopened.namedObjectDictionary.handle
            || dictionary.m_entries.size() != 1u
            || dictionary.m_entries.front().m_name != "Normal"
            || dictionary.m_entries.front().m_handle != child.handle
            || dictionary.m_defaultEntryHandle != child.handle
            || child.parentHandle != dictionary.handle) return false;
    }
    return true;
}
} // namespace

bool legacyClassFrameCensus(const std::string& source) {
    dx_iface adapter;
    dx_data data;
    if (!adapter.fileImport(source, &data, false)
        || (data.sourceVersion != DRW::AC1012 && data.sourceVersion != DRW::AC1014))
        return false;
    const auto findClass = [&data](const char* name) {
        return std::find_if(data.dwgClassCoverage.m_entries.begin(),
            data.dwgClassCoverage.m_entries.end(), [name](const auto& row) {
                return row.m_recordName == name;
            });
    };
    const auto geodata = findClass("GEODATA");
    const auto raster = findClass("RASTERVARIABLES");
    const auto wipeout = findClass("WIPEOUTVARIABLES");
    const auto layout = findClass("LAYOUT");
    const auto dictionary = findClass("ACDBDICTIONARYWDFLT");
    if (geodata == data.dwgClassCoverage.m_entries.end()
        || raster == data.dwgClassCoverage.m_entries.end()
        || wipeout == data.dwgClassCoverage.m_entries.end()
        || layout == data.dwgClassCoverage.m_entries.end()
        || dictionary == data.dwgClassCoverage.m_entries.end())
        return false;
    std::size_t count = 99u;
    if (!DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(data, geodata->m_classNumber, count)
        || count != 0u
        || !DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(data, raster->m_classNumber, count)
        || count != 0u
        || !DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(data, wipeout->m_classNumber, count)
        || count != 0u
        || !DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(data, layout->m_classNumber, count)
        || count != 2u
        || !DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(data, dictionary->m_classNumber, count)
        || count != 1u)
        return false;
    ++data.importGeneration;
    count = 99u;
    const bool rejected = !DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(
        data, geodata->m_classNumber, count) && count == 99u;
    --data.importGeneration;
    return rejected && DxIfaceStandardDwgCaptureTestAccess::legacyClassCount(
        data, geodata->m_classNumber, count) && count == 0u;
}

int main(int argc, char** argv) {
    const bool ok = argc == 3 && std::string(argv[1]) == "--legacy-tablestyle-dictionary"
                ? legacyTableStyleDictionarySource(argv[2])
            : argc == 3 && std::string(argv[1]) == "--legacy-xrecord-wire"
                ? checkLegacyXRecordWire(argv[2])
            : argc == 3 && std::string(argv[1]) == "--legacy-viewport-projection"
                ? checkLegacyViewportProjection(argv[2])
            : argc == 4 && std::string(argv[1]) == "--legacy-layout-aggregate-limit"
                ? checkLegacyLayoutAggregateLimit(argv[2], argv[3])
            : argc == 3 && std::string(argv[1]) == "--legacy-class-frame-census"
                ? legacyClassFrameCensus(argv[2])
            : argc == 3 && std::string(argv[1]) == "--legacy-block-pair-wire"
        ? checkLegacyBlockPairWire(argv[2])
        : argc == 3 && std::string(argv[1]) == "--legacy-layout-graph"
        ? checkLegacyLayoutGraph(argv[2])
        : argc == 3 && std::string(argv[1]) == "--legacy-layout-wire"
        ? checkLegacyLayoutWire(argv[2])
        : argc == 4 && std::string(argv[1]) == "--generated-r2000-default-retry"
        ? generatedR2000DefaultRetry(argv[2], argv[3])
        : argc == 4 && std::string(argv[1]) == "--generated-insert-retry"
        ? generatedInsertRetry(argv[2], argv[3])
        : argc == 5 && std::string(argv[1]) == "--legacy-malformed"
        ? checkLegacyMalformed(argv[2], argv[3], argv[4])
        : argc == 5 && std::string(argv[1]) == "--layer-big-partial"
            ? legacyBigLayerPartial(argv[2], argv[3], argv[4])
        : argc == 5 && std::string(argv[1]) == "--layer-big-nod"
            ? legacyBigLayerPartial(argv[2], argv[3], argv[4], 0xcu)
        : argc == 5 && std::string(argv[1]) == "--layer-big-mline"
            ? legacyBigLayerPartial(argv[2], argv[3], argv[4], 0x17u)
        : argc == 4 && std::string(argv[1]) == "--legacy-xrecord-lengths"
            ? legacyXRecordLengthControls(argv[2], argv[3])
        : argc == 3 && std::string(argv[1]) == "--check-layer-dxf"
            ? checkLayerDxf(argv[2])
        : argc == 3 && std::string(argv[1]) == "--check-partial"
        ? checkPartialReadback(argv[2])
        : argc == 3 && std::string(argv[1]) == "--legacy-eed-utf8-source"
            ? checkLegacyEedUtf8Source(argv[2])
        : argc == 3 && std::string(argv[1]) == "--r13-eed-source"
            ? checkR13EedSource(argv[2])
        : argc == 3 && std::string(argv[1]) == "--check-r14-generated"
            ? checkR14GeneratedFile(argv[2])
        : argc == 3 && std::string(argv[1]) == "--check-r13-partial"
            ? checkR13PartialReadback(argv[2])
            : argc == 3 && std::string(argv[1]) == "--layer-policy-little"
                ? legacyLayerEedReadPolicy(argv[2], false)
            : argc == 3 && std::string(argv[1]) == "--layer-policy-big"
                ? legacyLayerEedReadPolicy(argv[2], true)
            : argc == 3 && std::string(argv[1]) == "--layer-policy-missing"
                ? legacyLayerEedReadPolicy(argv[2], true, true)
            : argc == 3 && std::string(argv[1]) == "--layer-policy-oda"
                ? legacyLayerEedReadPolicy(argv[2], true, false, true)
            : argc == 3 && std::string(argv[1]) == "--layer-policy-wide"
                ? legacyLayerEedReadPolicy(argv[2], true, false, false, true)
            : argc == 3 && std::string(argv[1]) == "--layer-policy-zero"
                ? legacyLayerEedReadPolicy(argv[2], true, false, false, false, true)
        : argc == 3 ? run(argv[1], argv[2])
        : argc == 4 && std::string(argv[1]) == "--partial"
            ? partial(argv[2], argv[3])
            : argc == 4 && std::string(argv[1]) == "--legacy-bad-default-role"
                ? checkLegacyDefaultRoleFallback(argv[2], argv[3])
            : argc == 4 && std::string(argv[1]) == "--r14-eed"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO")
            : argc == 4 && std::string(argv[1]) == "--r13-eed"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO")
            : argc == 5 && std::string(argv[1]) == "--r14-eed-dangling"
                ? legacyDanglingEedHandle(argv[2], argv[3], argv[4], DRW::AC1014)
            : argc == 5 && std::string(argv[1]) == "--r13-eed-dangling"
                ? legacyDanglingEedHandle(argv[2], argv[3], argv[4], DRW::AC1012)
            : argc == 4 && std::string(argv[1]) == "--r14-group-handle"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true, false, false, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-handle"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true, false, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-handle"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-group-handle"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true, false, false, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-handle"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true, false, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-handle"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-group-points"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true, false, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-points"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-points"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-group-points"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true, false, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-points"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-points"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-group-binary"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-binary"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-binary"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-group-binary"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true, false, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-binary"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-binary"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-group-groups"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-group-groups"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true, false, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-groups"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-groups"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-groups"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-groups"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-group-reals"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-group-reals"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true, false, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-reals"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-reals"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-reals"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-reals"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-group-int32"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-group-int32"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-int32"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-int32"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-int32"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-int32"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-eed"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x12u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-eed"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x12u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-utf8"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x12u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-utf8"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x12u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-eed-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-eed-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-mline-utf8-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x33u, 0x17u, false, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-mline-utf8-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x33u, 0x17u, false, false, true)
            : argc == 5 && std::string(argv[1]) == "--r14-mline-wide"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1014, 0x17u, false, true)
            : argc == 5 && std::string(argv[1]) == "--r13-mline-wide"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1012, 0x17u, false, true)
            : argc == 5 && std::string(argv[1]) == "--r14-mline-bad-graph"
                ? legacyBadEedGraph(argv[2], argv[3], argv[4], DRW::AC1014, 0x17u)
            : argc == 5 && std::string(argv[1]) == "--r13-mline-bad-graph"
                ? legacyBadEedGraph(argv[2], argv[3], argv[4], DRW::AC1012, 0x17u)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-eed"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x12u, 0xcu, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-eed"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x12u, 0xcu, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-utf8"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x12u, 0xcu, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-utf8"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x12u, 0xcu, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-eed-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x35u, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-eed-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x35u, false, true)
            : argc == 4 && std::string(argv[1]) == "--r14-nod-utf8-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x33u, 0x35u, false, true)
            : argc == 4 && std::string(argv[1]) == "--r13-nod-utf8-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x33u, 0x35u, false, true)
            : argc == 5 && std::string(argv[1]) == "--r14-nod-bad-graph"
                ? legacyBadEedGraph(argv[2], argv[3], argv[4], DRW::AC1014, 0x35u)
            : argc == 5 && std::string(argv[1]) == "--r13-nod-bad-graph"
                ? legacyBadEedGraph(argv[2], argv[3], argv[4], DRW::AC1012, 0x35u)
            : argc == 5 && std::string(argv[1]) == "--r14-nod-wide"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1014, 0xcu, true)
            : argc == 5 && std::string(argv[1]) == "--r13-nod-wide"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1012, 0xcu, true)
            : argc == 5 && std::string(argv[1]) == "--r14-nod-wide-remapped"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1014, 0x35u, true)
            : argc == 5 && std::string(argv[1]) == "--r13-nod-wide-remapped"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1012, 0x35u, true)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-nonempty"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x12u, 0xdu, true)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-nonempty"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x12u, 0xdu, true)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-utf8-nonempty"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x12u, 0xdu, true)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-utf8-nonempty"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x12u, 0xdu, true)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-nonempty-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u, true)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-nonempty-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u, true)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-utf8-nonempty-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x33u, 0x34u, true)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-utf8-nonempty-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x33u, 0x34u, true)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u, 0x34u)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u, 0x34u)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-utf8-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x33u, 0x34u)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-utf8-remapped"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x33u, 0x34u)
            : argc == 5 && std::string(argv[1]) == "--r14-eed-bad-member"
                ? legacyBadGroupMember(argv[2], argv[3], argv[4], DRW::AC1014)
            : argc == 5 && std::string(argv[1]) == "--r13-eed-bad-member"
                ? legacyBadGroupMember(argv[2], argv[3], argv[4], DRW::AC1012)
            : argc == 5 && std::string(argv[1]) == "--r14-eed-bad-graph"
                ? legacyBadEedGraph(argv[2], argv[3], argv[4], DRW::AC1014)
            : argc == 5 && std::string(argv[1]) == "--r13-eed-bad-graph"
                ? legacyBadEedGraph(argv[2], argv[3], argv[4], DRW::AC1012)
            : argc == 5 && std::string(argv[1]) == "--r14-eed-wide-remapped"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1014, 0x34u)
            : argc == 5 && std::string(argv[1]) == "--r13-eed-wide-remapped"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1012, 0x34u)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-alternate-app"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "HELLO", 0x33u)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-alternate-app"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "HELLO", 0x33u)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-utf8-alternate-app"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9", 0x33u)
            : argc == 4 && std::string(argv[1]) == "--r13-eed-utf8-alternate-app"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9", 0x33u)
            : argc == 4 && std::string(argv[1]) == "--r14-eed-utf8"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1014, "caf\xC3\xA9")
            : argc == 4 && std::string(argv[1]) == "--r13-eed-utf8"
                ? legacyDictionaryEedOutput(argv[2], argv[3], DRW::AC1012, "caf\xC3\xA9")
            : argc == 5 && std::string(argv[1]) == "--r14-eed-wide"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1014)
            : argc == 5 && std::string(argv[1]) == "--r13-eed-wide"
                ? legacyWideEedRefusal(argv[2], argv[3], argv[4], DRW::AC1012)
            : argc == 4 && std::string(argv[1]) == "--legacy-little-layer-eed"
                ? legacyLayerEedPartial(argv[2], argv[3])
            : argc == 4 && std::string(argv[1]) == "--r14-generated"
                ? legacyGenerated(argv[2], argv[3], DRW::AC1014)
            : argc == 4 && std::string(argv[1]) == "--r13-generated"
                ? r13GeneratedGuard(argv[2], argv[3])
            : argc == 5 && std::string(argv[1]) == "--r13-ownership-marker"
                ? r13OwnershipMarkerRefusal(argv[2], argv[3], argv[4])
            : argc == 4 && std::string(argv[1]) == "--r13-partial"
                && r13Partial(argv[2], argv[3]);
    if (!ok) {
        std::cerr << "AC1014 external output profile test failed\n";
        return 1;
    }
    return 0;
}
