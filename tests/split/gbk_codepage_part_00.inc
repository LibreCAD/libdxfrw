#line 1 "tests/gbk_codepage_tests.cpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <chrono>
#include <charconv>
#include <clocale>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <string>
#include <vector>

#include "drw_base.h"
#include "drw_header.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgreader18.h"
#include "intern/dwgreader21.h"
#include "intern/dwgreader15.h"
#include "intern/dwgreaderR11.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "libdwgr.h"
#include "dwg2dxf/dx_data.h"
#include "dwg2dxf/dx_iface.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"

namespace {
bool failImportObservationAllocations = false;
std::size_t standardPayloadFailAt = 0u;
std::size_t standardPayloadAllocations = 0u;

struct StandardOutputAllocationState {
    enum class Phase { None, Inspection, Finalization, GroupPlan, TableInspection, LayerRows, AppIdRows };
    Phase phase{Phase::None};
    std::size_t failAt{0u}, measured{0u};
    bool entered{false};
};

class StandardOutputAllocationScope {
public:
    explicit StandardOutputAllocationScope(StandardOutputAllocationState& state) noexcept
        : state_(state) {
        state_.entered = true;
        standardPayloadAllocations = 0u;
        standardPayloadFailAt = state_.failAt;
    }
    ~StandardOutputAllocationScope() {
        state_.measured = standardPayloadAllocations;
        standardPayloadFailAt = 0u;
    }
private:
    StandardOutputAllocationState& state_;
};
}

// Only armed after a test callback throws a nonallocating sentinel. Exercise
// diagnostic-copy failure during unwind without changing production allocators.
void* operator new(std::size_t size) {
    if (standardPayloadFailAt != 0u
        && ++standardPayloadAllocations == standardPayloadFailAt)
        throw std::bad_alloc();
    if (!failImportObservationAllocations) {
        if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
    }
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

class DxIfaceStandardDwgCaptureTestAccess {
public:
    static void wrapInspector(dxfRW& writer, StandardOutputAllocationState& state) {
        auto inspect = std::move(writer.m_dxfObjectsWriteInspector);
        writer.m_dxfObjectsWriteInspector = [inspect = std::move(inspect), &state](const auto& view) {
            StandardOutputAllocationScope inject(state);
            return inspect && inspect(view);
        };
    }
    static void wrapTableInspector(dxfRW& writer, StandardOutputAllocationState& state) {
        auto inspect = std::move(writer.m_dxfTablesWriteInspector);
        writer.m_dxfTablesWriteInspector = [inspect = std::move(inspect), &state](const auto& view) {
            StandardOutputAllocationScope inject(state);
            return inspect && inspect(view);
        };
    }
    static bool planGroups(dxfRW& writer, StandardOutputAllocationState& state) {
        StandardOutputAllocationScope inject(state);
        return writer.planDxfGroupHandles();
    }
    static bool output(const dx_iface& iface, std::size_t count, bool published) {
        return iface.m_standardDwgOutputProofs.size() == count
            && iface.m_standardDwgOutputPublished == published
            && (!published || (iface.m_standardDwgOutputInspected && iface.m_standardDwgOutputFinalized));
    }
    static std::size_t acdsBaselines(const dx_data& data) {
        return data.m_acdsRawDxfSectionBaselines.size();
    }
    static void finish(dx_iface& iface) {
        iface.finishStandardDwgObjectCapture(true);
    }
    static void validate(dx_iface& iface, std::size_t first = 0u) {
        iface.validateStandardDwgObjectPayloads({0u, 0u, first, 0u, 0u});
    }
    static bool matched(const dx_data& data, std::uint64_t generation,
                        std::uint32_t handle, std::uint16_t codePage) {
        const auto& frame = data.m_standardDwgObjectFrames.at({generation, handle});
        return frame.payloadMatched && frame.sourceCodePageId == codePage;
    }
    static bool unchanged(const dx_iface& iface) {
        return iface.hasUnchangedStandardDwgObjectSources();
    }
};

// Test-only access to the reader's primary codec and version.  The production
// API exposes only the source-code-page snapshot; no test seam is exported.
class DwgCodePageTestAccess {
public:
    static void setVersion(dwgReader& reader, DRW::Version version) {
        reader.version = version;
        reader.decoder.setVersion(version, false);
    }

    static std::string primaryCodePage(dwgReader& reader) {
        return reader.decoder.getCodePage();
    }

    static bool record(dwgReader& reader, std::uint16_t id, bool present,
                       bool applyPrimaryCodec) {
        return reader.recordSourceCodePage(id, present, applyPrimaryCodec);
    }

    static bool hasField(const dwgReader& reader) {
        return reader.hasSourceCodePageField();
    }

    static bool recognized(const dwgReader& reader) {
        return reader.hasSourceCodePage();
    }

    static std::string sourceName(const dwgReader& reader) {
        return reader.getSourceCodePageName();
    }

    static std::uint16_t sourceId(const dwgReader& reader) {
        return reader.getSourceCodePageId();
    }

    static std::string decodeByteText(dwgReader& reader,
                                      const std::string& value) {
        return reader.decoder.toUtf8CP8(value);
    }

    static bool capturePublicSnapshot(dwgRW& facade, std::uint16_t id,
                                      bool present, bool applyPrimaryCodec) {
        facade.version = DRW::AC1018;
        facade.reader = std::make_unique<dwgReader18>(
            std::unique_ptr<dwgBuffer>{}, &facade);
        setVersion(*facade.reader, DRW::AC1018);
        if (!record(*facade.reader, id, present, applyPrimaryCodec))
            return false;
        facade.captureReaderDiagnostics(true);
        facade.reader.reset();
        return true;
    }
};

class PreparedDxInterface final : public dx_iface {
public:
    void attach(dx_data* data) {
        cData = data;
        currentBlock = data != nullptr ? data->mBlock : nullptr;
    }
    void attachWriter(dxfRW* writer) { dxfW = writer; }

    void addMLine(const DRW_MLine* data) override {
        mlineStyleName = data == nullptr ? std::string{} : data->styleName;
    }

    void writeEntities() override {
        for (DRW_Entity* entity : cData->mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::MLINE)
                dxfW->writeMLine(static_cast<DRW_MLine*>(entity));
            else
                writeEntity(entity);
        }
    }

    std::string mlineStyleName;
};

namespace {

struct TestContext {
    int failures {0};

    void expect(bool condition, const char* label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

std::string headerString(const DRW_Header& header, const char* key) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::STRING
        ? std::string(found->second->c_str()) : std::string{};
}

std::string makeMalformedBytes(std::initializer_list<unsigned int> values) {
    std::string result;
    result.reserve(values.size());
    for (unsigned int value : values)
        result.push_back(static_cast<char>(value));
    return result;
}

bool validateAsciiDxfStructure(const std::string& bytes) {
    std::istringstream input(bytes);
    std::string codeLine;
    std::string valueLine;
    bool sawEof = false;
    while (std::getline(input, codeLine)) {
        if (!codeLine.empty() && codeLine.back() == '\r')
            codeLine.pop_back();
        if (!std::getline(input, valueLine))
            return false;
        if (!valueLine.empty() && valueLine.back() == '\r')
            valueLine.pop_back();
        if (codeLine.empty())
            return false;
        const auto first = codeLine.find_first_not_of(" \t");
        const auto last = codeLine.find_last_not_of(" \t");
        if (first == std::string::npos)
            return false;
        codeLine = codeLine.substr(first, last - first + 1);
        int code = 0;
        const auto parsed = std::from_chars(codeLine.data(),
                                            codeLine.data() + codeLine.size(),
                                            code);
        if (parsed.ec != std::errc{} || parsed.ptr != codeLine.data()
            + codeLine.size())
            return false;
        if (code == 0 && valueLine == "EOF") {
            sawEof = true;
            break;
        }
    }
    if (!sawEof)
        return false;
    std::string trailing;
    while (std::getline(input, trailing)) {
        if (!trailing.empty() && trailing != "\r")
            return false;
    }
    return true;
}

bool validateBinaryDxfStructure(const std::string& bytes) {
    static constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
    return bytes.size() >= sizeof(signature) - 1
        && bytes.compare(0, sizeof(signature) - 1,
                        signature, sizeof(signature) - 1) == 0
        && bytes.find("EOF") != std::string::npos;
}

struct MTextWireChunk {
    int code;
    std::string value;
};

bool readMTextWireChunks(const std::filesystem::path& path, bool binary,
                        std::vector<MTextWireChunk>& chunks) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        static constexpr char sentinel[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::string signature(sizeof(sentinel) - 1, '\0');
        input.read(signature.data(), static_cast<std::streamsize>(signature.size()));
        if (!input || signature != std::string(sentinel, sizeof(sentinel) - 1))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&input);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&input);
    }
    bool inMText = false;
    unsigned int mtextCount = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string type = reader->getString();
            if (type == "EOF")
                return mtextCount == 1;
            inMText = type == "MTEXT";
            if (inMText)
                ++mtextCount;
        } else if (inMText && (code == 3 || code == 1)) {
            // Read the physical string payload without semantic MIF decoding.
            chunks.push_back({code, reader->getString()});
        }
    }
    return false;
}

void testCodePageAliases(TestContext& t) {
    t.expect(std::string(dwgCodePageName(31)) == "ANSI_936",
             "DWG codepage id 31 maps to ANSI_936");
    t.expect(std::string(dwgCodePageName(39)) == "ANSI_936",
             "DWG codepage id 39 maps to ANSI_936");
    t.expect(dwgCodePageId("ANSI_936") == 39,
             "ANSI_936 uses canonical writer id 39");

    for (const char* alias : {"GBK", "GB2312", "CP936", "ANSI_936", "GB18030"}) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, false);
        codec.setCodePage(alias, false);
        const std::string decoded = codec.toUtf8(makeMalformedBytes({0xD6, 0xD0}));
        t.expect(codec.getCodePage() == "ANSI_936",
                 "GBK-family alias normalizes to ANSI_936");
        t.expect(decoded == "中",
                 "CP936 alias decodes representative CJK");
        t.expect(dwgCodePageId(codec.getCodePage().c_str()) == 39,
                 "normalized GBK-family alias uses canonical writer id 39");
    }

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1015, false);
    codec.setCodePage("ANSI_936", false);
    t.expect(codec.fromUtf8("中文A") == makeMalformedBytes({0xD6, 0xD0,
                                                               0xCE, 0xC4,
                                                               0x41}),
             "CP936 encodes mixed CJK and ASCII exactly");
    t.expect(codec.toUtf8(makeMalformedBytes({0xD6, 0xD0, 0xCE, 0xC4}))
                 == "中文",
             "CP936 decodes mixed CJK exactly");
    t.expect(codec.toUtf8("\\U+4E2D") == "中",
             "CP936 decodes a four-digit Unicode escape");
    t.expect(codec.toUtf8("\\M+5D6D0") == "中",
             "CP936 decodes a GBK MIF escape");
    t.expect(codec.toUtf8(makeMalformedBytes({0x81, 0x30, 0x81, 0x30}))
                 == "??",
             "CP936 rejects a four-byte GB18030 sequence as out of scope");
    t.expect(codec.toUtf8(makeMalformedBytes({0xD6})) == "?",
             "truncated CP936 lead byte is bounded");
    t.expect(codec.fromUtf8("\xF0\xA0\x80\xA1") == "?",
             "valid supplementary codepoint keeps documented fallback");
}

void testCifEscapePolicy(TestContext& t) {
    struct Row {
        const char* codePage;
        DRW::Version version;
        bool dxfFormat;
        const char* source;
        const char* expected;
    };
    const Row rows[] = {
        {"ANSI_936", DRW::AC1015, false, "\\U+abcdZ", "\xEA\xAF\x8DZ"},
        {"ANSI_1252", DRW::AC1015, false, "\\U+0041B", "AB"},
        {"ANSI_936", DRW::AC1015, false, "\\U+0041\\U+0042", "AB"},
        {"ANSI_932", DRW::AC1015, false, "ordinary \\path", "ordinary \\path"},
        {"ANSI_1252", DRW::AC1024, true, "\\U+0041B", "AB"},
    };
    for (const auto& row : rows) {
        DRW_TextCodec codec;
        codec.setVersion(row.version, row.dxfFormat);
        codec.setCodePage(row.codePage, row.dxfFormat);
        t.expect(codec.toUtf8(row.source) == row.expected
                     && codec.lastDecodeObservation().issues == 0,
                 "CIF consumes exactly four hex digits across single-byte, DBCS and modern routes");
    }
}

void testTurkishCodePageRoundTrip(TestContext& t) {
    const char* currentLocale = std::setlocale(LC_CTYPE, nullptr);
    const std::string previousLocale = currentLocale != nullptr
        ? currentLocale : "C";
    const char* selectedLocale = nullptr;
    for (const char* candidate : {"tr_TR.UTF-8", "tr_TR.utf8", "tr_TR",
                                   "Turkish_Turkey.1254"}) {
        selectedLocale = std::setlocale(LC_CTYPE, candidate);
        if (selectedLocale != nullptr)
            break;
    }
    if (selectedLocale == nullptr) {
        std::cout << "Turkish codepage round-trip: SKIP (locale unavailable)\n";
        return;
    }
    const int failuresBefore = t.failures;
    struct LocaleRestore {
        std::string name;
        ~LocaleRestore() { (void)std::setlocale(LC_CTYPE, name.c_str()); }
    } restore{previousLocale};

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path sourcePath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-turkish-codepage-source-" + std::to_string(nonce)
           + ".dxf");
    const std::filesystem::path outputPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-turkish-codepage-output-" + std::to_string(nonce)
           + ".dxf");
    struct FileCleanup {
        std::filesystem::path first;
        std::filesystem::path second;
        ~FileCleanup() {
            std::error_code ignored;
            std::filesystem::remove(first, ignored);
            std::filesystem::remove(second, ignored);
        }
    } cleanup{sourcePath, outputPath};

    {
        std::ofstream output(sourcePath, std::ios::binary);
        if (!output) {
            t.expect(false, "could not create generated Turkish codepage DXF");
            return;
        }
        output << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n"
               << "9\n$DWGCODEPAGE\n3\nansi_1254\n"
               << "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
               << "0\nTEXT\n5\n10\n100\nAcDbEntity\n8\n0\n"
               << "100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n1\n1\n";
        output.put(static_cast<char>(0xD0)); // CP1254 U+011E LATIN CAPITAL G WITH BREVE
        output << "\n0\nENDSEC\n0\nEOF\n";
    }

    dx_data source;
    dx_iface importer;
    const bool readSource = importer.fileImport(sourcePath.string(), &source,
                                                false);
    const DRW_Text* sourceText = nullptr;
    if (source.mBlock != nullptr) {
        for (const DRW_Entity* entity : source.mBlock->ent) {
            sourceText = dynamic_cast<const DRW_Text*>(entity);
            if (sourceText != nullptr)
                break;
        }
    }
    const std::string expectedUtf8("\xC4\x9E", 2u);
    t.expect(readSource && sourceText != nullptr
                 && sourceText->text == expectedUtf8
                 && source.headerC.dxfCodePageDeclaration() == "ansi_1254",
             "Turkish locale resolves lowercase ANSI_1254 and decodes CP1254 U+011E");
    if (!readSource || sourceText == nullptr || sourceText->text != expectedUtf8)
        return;

    dx_iface writer;
    t.expect(writer.fileExport(outputPath.string(), DRW::AC1018, false,
                               &source, false),
             "Turkish legacy-text drawing exports under Turkish locale");
    if (!std::filesystem::exists(outputPath))
        return;
    std::ifstream rawInput(outputPath, std::ios::binary);
    const std::string raw((std::istreambuf_iterator<char>(rawInput)),
                          std::istreambuf_iterator<char>());
    const std::string expectedGroup = std::string("1\n")
        + static_cast<char>(0xD0) + "\n";
    t.expect(raw.find(expectedGroup) != std::string::npos
                 && raw.find("ANSI_1254") != std::string::npos,
             "legacy output uses deterministic CP1254 bytes and canonical codepage declaration");

    dx_data readback;
    dx_iface readbackImporter;
    const bool readOutput = readbackImporter.fileImport(
        outputPath.string(), &readback, false);
    const DRW_Text* readbackText = nullptr;
    if (readback.mBlock != nullptr) {
        for (const DRW_Entity* entity : readback.mBlock->ent) {
            readbackText = dynamic_cast<const DRW_Text*>(entity);
            if (readbackText != nullptr)
                break;
        }
    }
    t.expect(readOutput && readbackText != nullptr
                 && readbackText->text == expectedUtf8
                 && readback.headerC.dxfCodePageDeclaration() == "ANSI_1254",
             "Turkish-locale CP1254 output re-import preserves the exact Unicode scalar");
    std::cout << "Turkish codepage round-trip: "
              << (t.failures == failuresBefore ? "PASS" : "FAIL")
              << " (" << selectedLocale << ")\n";
}


struct CodePageAnchor {
    const char* name;
    const char* bytes;
    const char* utf8;
};

std::string unicodeScalarExpectedUtf8(int scalar);

void testCodePagePolicyAnchors(TestContext& t) {
    // Literal Unicode anchors, independently checked with the standard
    // codecs and Unicode vendor mapping references. No peer fallback or
    // local table is used to derive the expected text.
    const CodePageAnchor canonical[] = {
        {"ANSI_874", "\xA1", "\xE0\xB8\x81"},
        {"ANSI_932", "\x82\xA0", "\xE3\x81\x82"},
        {"ANSI_936", "\xD6\xD0", "\xE4\xB8\xAD"},
        {"ANSI_949", "\xB0\xA1", "\xEA\xB0\x80"},
        {"ANSI_950", "\xA4\xA4", "\xE4\xB8\xAD"},
        {"ANSI_1250", "\xA5", "\xC4\x84"},
        {"ANSI_1251", "\xC0", "\xD0\x90"},
        {"ANSI_1252", "\xE9", "\xC3\xA9"},
        {"ANSI_1253", "\xC1", "\xCE\x91"},
        {"ANSI_1254", "\xD0", "\xC4\x9E"},
        {"ANSI_1255", "\xE0", "\xD7\x90"},
        {"ANSI_1256", "\xC7", "\xD8\xA7"},
        {"ANSI_1257", "\xC0", "\xC4\x84"},
        {"ANSI_1258", "\xD5", "\xC6\xA0"}
    };
    std::size_t canonicalCases = 0, escapeCases = 0, modernCases = 0;
    for (bool dxf : {false, true}) {
        for (const auto& row : canonical) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1015, dxf);
            codec.setCodePage(row.name, dxf);
            const std::string bytes = std::string("L") + row.bytes + "R";
            const std::string utf8 = std::string("L") + row.utf8 + "R";
            const std::string label = std::string("canonical codec byte/scalar/encode anchor: ") + row.name;
            t.expect(codec.getCodePage() == row.name
                         && codec.toUtf8(bytes) == utf8
                         && codec.fromUtf8(utf8) == bytes, label.c_str());
            ++canonicalCases;
        }
        struct EscapeAnchor {
            const char* bytes;
            const char* utf8;
            const char* emitted;
        };
        const EscapeAnchor hkscs[] = {
            {"\x88\x62", "\xC3\x8A\xCC\x84", "\x88\x66" R"(\U+0304)"},
            {"\x88\x64", "\xC3\x8A\xCC\x8C", "\x88\x66" R"(\U+030C)"},
            {"\x88\xA3", "\xC3\xAA\xCC\x84", "\x88\xA7" R"(\U+0304)"},
            {"\x88\xA5", "\xC3\xAA\xCC\x8C", "\x88\xA7" R"(\U+030C)"}
        };
        for (const auto& row : hkscs) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1015, dxf);
            codec.setCodePage("BIG5-HKSCS", dxf);
            const std::string decoded = codec.toUtf8(row.bytes);
            const std::string emitted = codec.fromUtf8(row.utf8);
            t.expect(decoded == row.utf8 && emitted == row.emitted
                         && emitted != row.bytes && codec.toUtf8(emitted) == row.utf8,
                     "HKSCS two-scalar CIF transport preserves meaning without byte identity");
            ++escapeCases;
        }
    }
    for (DRW::Version version : {DRW::AC1021, DRW::AC1032}) {
        for (const char* declaration : {"ANSI_1252", "ANSI_949", "unknown-local-test-codepage"}) {
            DRW_TextCodec codec;
            codec.setVersion(version, true);
            codec.setCodePage(declaration, true);
            const std::string utf8 = "\xC3\xA9\xE4\xB8\xAD";
            t.expect(codec.toUtf8(utf8) == utf8 && codec.fromUtf8(utf8) == utf8,
                     "modern DXF stays UTF8 independently of legacy codepage metadata");
            ++modernCases;
        }
    }
    std::cout << "Codepage policy anchors: canonical=" << canonicalCases
              << ", two-scalar escapes=" << escapeCases
              << ", modern UTF8=" << modernCases << '\n';
}

void testMacRomanCodePage(TestContext& t) {
    // Apple’s Unicode vendor mapping ROMAN.TXT, bytes 0x80..0xFF. These
    // expectations are independent of DRW_TableMacRoman.
    static constexpr int upper[] = {
        0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1,
        0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
        0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3,
        0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
        0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF,
        0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
        0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,
        0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
        0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB,
        0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
        0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA,
        0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
        0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1,
        0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
        0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC,
        0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "MacRoman expected mapping spans every upper byte");

    std::size_t byteScalarPairs = 0;
    for (bool dxf : {false, true}) {
        for (const char* alias : {"MACINTOSH", "APPLE ROMAN"}) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1015, dxf);
            codec.setCodePage(alias, dxf);
            const auto selection = DRW_TextCodec::classifyCodePage(alias);
            const auto resolution = DRW_TextCodec::resolveCodePage(
                alias, DRW_CodePageMappingPolicy::ExactNamed);
            t.expect(codec.getCodePage() == "MACINTOSH"
                         && selection.selectedName != nullptr
                         && std::string(selection.selectedName) == "MACINTOSH"
                         && resolution.status
                                == DRW_CodePageMappingStatus::ExactImplementationAvailable
                         && resolution.decoderName != nullptr
                         && std::string(resolution.decoderName) == "MACINTOSH",
                     "Macintosh labels resolve to the exact MacRoman codec");
            for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
                const std::string wire(
                    1u, static_cast<char>(static_cast<unsigned char>(byte)));
                const std::string expected =
                    unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
                t.expect(codec.toUtf8(wire) == expected
                             && codec.lastDecodeObservation().issues == 0
                             && codec.lastDecodeObservation().nonAsciiBytes
                             && codec.fromUtf8(expected) == wire,
                         "MacRoman upper-byte mapping decodes and inverse-encodes exactly");
                ++byteScalarPairs;
            }
        }
    }
    t.expect(byteScalarPairs == 512,
             "both MacRoman labels cover every upper byte on DWG and DXF codec paths");
    DRW_TextCodec modernDwg;
    modernDwg.setVersion(DRW::AC1021, false);
    modernDwg.setByteCodePage("APPLE ROMAN");
    t.expect(modernDwg.getCodePage() == "UTF-16"
                 && modernDwg.toUtf8(std::string("A\0", 2u)) == "A"
                 && modernDwg.toUtf8CP8("\x80") == "\xC3\x84",
             "R2007+ DWG keeps its UTF16 and separate MacRoman byte-string channels");

    DRW_TextCodec modernDxf;
    modernDxf.setVersion(DRW::AC1021, true);
    modernDxf.setCodePage("APPLE ROMAN", true);
    const std::string utf8 = "\xC3\x84\xE2\x82\xAC";
    t.expect(modernDxf.getCodePage() == "MACINTOSH"
                 && modernDxf.toUtf8(utf8) == utf8
                 && modernDxf.fromUtf8(utf8) == utf8,
             "R2007+ DXF stays UTF8 while preserving MacRoman as inert legacy metadata");
}

std::size_t auditNamedCodePageAliases(TestContext& t, const std::string& filter) {
    // Opt-in discriminating audit, not a mandatory test or a claim that
    // every historical/extra alias is a supported format declaration.
    // Expected standard-codec meaning is frozen independently of this codec.
    // Keep this mode red until the corresponding mapping/policy is resolved.
    const CodePageAnchor rows[] = {
        {"ANSI_1252", "\x80", "\xE2\x82\xAC"},
        {"LATIN1", "\x80", "\xC2\x80"},
        {"ISO-8859-1", "\x80", "\xC2\x80"},
        {"ISO8859-2", "\xA1", "\xC4\x84"},
        {"ISO8859-3", "\xA1", "\xC4\xA6"},
        {"ISO8859-4", "\xA1", "\xC4\x84"},
        {"ISO8859-5", "\xB0", "\xD0\x90"},
        {"KOI8-R", "\xE1", "\xD0\x90"},
        {"KOI8-U", "\xE1", "\xD0\x90"},
        {"IBM 866", "\x80", "\xD0\x90"},
        {"CP866", "\x80", "\xD0\x90"},
        {"IBM 850", "\x80", "\xC3\x87"},
        {"CP850", "\x80", "\xC3\x87"},
        {"APPLE ROMAN", "\x80", "\xC3\x84"},
        {"MACINTOSH", "\x80", "\xC3\x84"},
        {"ISO8859-6", "\xAC", "\xD8\x8C"},
        {"ISO8859-7", "\xA1", "\xE2\x80\x98"},
        {"ISO8859-8", "\xE0", "\xD7\x90"},
        {"ISO8859-9", "\xD0", "\xC4\x9E"},
        {"ISO8859-10", "\xA1", "\xC4\x84"},
        {"ISO8859-13", "\xA1", "\xE2\x80\x9D"},
        {"ISO8859-15", "\xA4", "\xE2\x82\xAC"},
        {"ISO8859-8", "\xDF", "\xE2\x80\x97"},
        {"ISO8859-9", "\x80", "\xC2\x80"},
        {"EUC-JP", "\xA4\xA2", "\xE3\x81\x82"},
        {"ANSI_932", "\x82\xA0", "\xE3\x81\x82"},
        {"GB18030", "\x81\x30\x81\x30", "\xC2\x80"},
        {"ANSI_936", "\xD6\xD0", "\xE4\xB8\xAD"},
        {"ANSI_949", "\xB0\xA1", "\xEA\xB0\x80"},
        {"ansi_949", "\xB0\xA1", "\xEA\xB0\x80"},
        {"BIG5-HKSCS", "\x88\x62", "\xC3\x8A\xCC\x84"},
        {"ANSI_950", "\xA4\xA4", "\xE4\xB8\xAD"},
        {"BIG5-HKSCS", "\x88\x64", "\xC3\x8A\xCC\x8C"},
        {"BIG5-HKSCS", "\x88\xA3", "\xC3\xAA\xCC\x84"},
        {"BIG5-HKSCS", "\x88\xA5", "\xC3\xAA\xCC\x8C"},
    };
    std::size_t cases = 0, byteStableWrong = 0, empty = 0;
    for (bool dxf : {false, true}) {
        for (const auto& row : rows) {
            if (!filter.empty() && filter != row.name)
                continue;
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1015, dxf);
            codec.setCodePage(row.name, dxf);
            const std::string decoded = codec.toUtf8(row.bytes);
            const std::string label = std::string("named-codec semantics: ") + row.name;
            t.expect(decoded == row.utf8, label.c_str());
            if (decoded != row.utf8 && codec.fromUtf8(decoded) == row.bytes)
                ++byteStableWrong;
            if (decoded.empty())
                ++empty;
            ++cases;
        }
    }
    std::cout << "Named-codec alias audit: cases=" << cases
              << ", mismatches=" << t.failures
              << ", byte-stable wrong=" << byteStableWrong
              << ", empty=" << empty << '\n';
    return cases;
}


void testCodePageSelectionMetadata(TestContext& t) {
    using Kind = DRW_CodePageKind;
    struct Row { const char* source; Kind kind; const char* selected; };
    const Row rows[] = {
        {"ANSI_1252", Kind::Canonical, "ANSI_1252"},
        {"ansi_949", Kind::Canonical, "ANSI_949"},
        {"CP1252", Kind::ExactAlias, "ANSI_1252"},
        {"MACINTOSH", Kind::Canonical, "MACINTOSH"},
        {"APPLE ROMAN", Kind::ExactAlias, "MACINTOSH"},
        {"ISO8859-3", Kind::CompatibilityAlias, "ANSI_1254"},
        {"ISO-8859-3", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-5", Kind::CompatibilityAlias, "ANSI_1251"},
        {"ISO-8859-5", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-6", Kind::CompatibilityAlias, "ANSI_1256"},
        {"ISO-8859-6", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-7", Kind::CompatibilityAlias, "ANSI_1253"},
        {"ISO-8859-7", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-8", Kind::CompatibilityAlias, "ANSI_1255"},
        {"ISO-8859-8", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-9", Kind::CompatibilityAlias, "ANSI_1254"},
        {"ISO-8859-9", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-10", Kind::CompatibilityAlias, "ANSI_1257"},
        {"ISO-8859-10", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-11", Kind::CompatibilityAlias, "ANSI_874"},
        {"ISO-8859-11", Kind::Unknown, "ANSI_1252"},
        {"ISO8859-13", Kind::CompatibilityAlias, "ANSI_1257"},
        {"ISO-8859-13", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-14", Kind::Unavailable, "ANSI_1252"},
        {"ISO8859-15", Kind::CompatibilityAlias, "ANSI_1252"},
        {"ISO-8859-15", Kind::Unavailable, "ANSI_1252"},
        {"gbk", Kind::CompatibilityAlias, "ANSI_936"},
        {"UTF8", Kind::ExactAlias, "UTF-8"},
        {"UTF-16", Kind::Canonical, "UTF-16"},
        {"ISO8859-4", Kind::CompatibilityAlias, "ANSI_1257"},
        {"KOI8-R", Kind::CompatibilityAlias, "ANSI_1251"},
        {"GB18030", Kind::CompatibilityAlias, "ANSI_936"},
        {"EUC-JP", Kind::CompatibilityAlias, "ANSI_932"},
        {"BIG5-HKSCS", Kind::CompatibilityAlias, "ANSI_950"},
        {"CP866", Kind::Unavailable, "ANSI_1252"},
        {"ISO-8859-4", Kind::Unavailable, "ANSI_1252"},
        {"JOHAB", Kind::Unavailable, "ANSI_1252"},
        {"unknown-local-test-codepage", Kind::Unknown, "ANSI_1252"},
        {"", Kind::Unknown, "ANSI_1252"},
        {"ANSI_1252 ", Kind::Unknown, "ANSI_1252"},
        {"\xE9", Kind::Unknown, "ANSI_1252"}
    };
    for (const auto& row : rows) {
        const auto selected = DRW_TextCodec::classifyCodePage(row.source);
        t.expect(selected.kind == row.kind && selected.selectedName != nullptr
                     && std::string(selected.selectedName) == row.selected,
                 "classifier distinguishes canonical/exact/inexact/unavailable/unknown names");
    }
    const std::string nulName("ANSI_1252\0X", 11);
    t.expect(DRW_TextCodec::classifyCodePage(nulName).kind == Kind::Unknown,
             "embedded NUL cannot truncate a declared page to a valid prefix");

    // Frozen pre-change selector transcription for unchanged aliases, not a
    // semantic Unicode oracle. A mapping correction such as APPLE ROMAN is
    // tested separately; never interpret this baseline as named-codec support.
    struct LegacySelection { const char* source; const char* selected; };
    const LegacySelection legacy[] = {
        {"ANSI_874", "ANSI_874"},
        {"CP874", "ANSI_874"},
        {"ISO8859-11", "ANSI_874"},
        {"TIS-620", "ANSI_874"},
        {"ANSI_1250", "ANSI_1250"},
        {"CP1250", "ANSI_1250"},
        {"ISO8859-2", "ANSI_1250"},
        {"ANSI_1251", "ANSI_1251"},
        {"CP1251", "ANSI_1251"},
        {"ISO8859-5", "ANSI_1251"},
        {"KOI8-R", "ANSI_1251"},
        {"KOI8-U", "ANSI_1251"},
        {"IBM 866", "ANSI_1251"},
        {"ANSI_1252", "ANSI_1252"},
        {"CP1252", "ANSI_1252"},
        {"LATIN1", "ANSI_1252"},
        {"ISO-8859-1", "ANSI_1252"},
        {"CP819", "ANSI_1252"},
        {"CSISO", "ANSI_1252"},
        {"IBM819", "ANSI_1252"},
        {"ISO_8859-1", "ANSI_1252"},
        {"ISO8859-1", "ANSI_1252"},
        {"ISO8859-15", "ANSI_1252"},
        {"ISO-IR-100", "ANSI_1252"},
        {"L1", "ANSI_1252"},
        {"IBM 850", "ANSI_1252"},
        {"ANSI_1253", "ANSI_1253"},
        {"CP1253", "ANSI_1253"},
        {"ISO8859-7", "ANSI_1253"},
        {"ISO-8859-7", "ANSI_1252"},
        {"ANSI_1254", "ANSI_1254"},
        {"CP1254", "ANSI_1254"},
        {"ISO8859-9", "ANSI_1254"},
        {"ISO-8859-9", "ANSI_1252"},
        {"ISO8859-10", "ANSI_1257"},
        {"ISO-8859-10", "ANSI_1252"},
        {"ISO8859-3", "ANSI_1254"},
        {"ANSI_1255", "ANSI_1255"},
        {"CP1255", "ANSI_1255"},
        {"ISO8859-8", "ANSI_1255"},
        {"ISO-8859-8", "ANSI_1252"},
        {"ANSI_1256", "ANSI_1256"},
        {"CP1256", "ANSI_1256"},
        {"ISO8859-6", "ANSI_1256"},
        {"ISO-8859-6", "ANSI_1252"},
        {"ANSI_1257", "ANSI_1257"},
        {"CP1257", "ANSI_1257"},
        {"ISO8859-4", "ANSI_1257"},
        {"ISO8859-10", "ANSI_1257"},
        {"ISO8859-13", "ANSI_1257"},
        {"ANSI_1258", "ANSI_1258"},
        {"CP1258", "ANSI_1258"},
        {"ANSI_932", "ANSI_932"},
        {"SHIFT-JIS", "ANSI_932"},
        {"SHIFT_JIS", "ANSI_932"},
        {"CSSHIFTJIS", "ANSI_932"},
        {"CSWINDOWS31J", "ANSI_932"},
        {"MS_KANJI", "ANSI_932"},
        {"X-MS-CP932", "ANSI_932"},
        {"X-SJIS", "ANSI_932"},
        {"EUCJP", "ANSI_932"},
        {"EUC-JP", "ANSI_932"},
        {"CSEUCPKDFMTJAPANESE", "ANSI_932"},
        {"X-EUC", "ANSI_932"},
        {"X-EUC-JP", "ANSI_932"},
        {"JIS7", "ANSI_932"},
        {"ANSI_936", "ANSI_936"},
        {"CP936", "ANSI_936"},
        {"GBK", "ANSI_936"},
        {"GB2312", "ANSI_936"},
        {"CHINESE", "ANSI_936"},
        {"CN-GB", "ANSI_936"},
        {"CSGB2312", "ANSI_936"},
        {"CSGB231280", "ANSI_936"},
        {"CSISO58BG231280", "ANSI_936"},
        {"GB_2312-80", "ANSI_936"},
        {"GB231280", "ANSI_936"},
        {"GB2312-80", "ANSI_936"},
        {"ISO-IR-58", "ANSI_936"},
        {"GB18030", "ANSI_936"},
        {"ANSI_949", "ANSI_949"},
        {"EUCKR", "ANSI_949"},
        {"ANSI_950", "ANSI_950"},
        {"BIG5", "ANSI_950"},
        {"CN-BIG5", "ANSI_950"},
        {"CSBIG5", "ANSI_950"},
        {"X-X-BIG5", "ANSI_950"},
        {"BIG5-HKSCS", "ANSI_950"},
        {"UTF-8", "UTF-8"},
        {"UTF8", "UTF-8"},
        {"UTF8-BIT", "UTF-8"},
        {"UTF-16", "UTF-16"},
        {"UTF16", "UTF-16"},
        {"UTF16-BIT", "UTF-16"},
    };
    std::size_t compatibilityCases = 0;
    for (const auto& row : legacy) for (bool dxf : {false, true}) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, dxf);
        codec.setCodePage(row.source, dxf);
        const char* headerName = std::string(row.selected) == "UTF-8"
            ? "ANSI_1252" : row.selected;
        t.expect(codec.getCodePage() == headerName,
                 "every pre-change accepted alias retains its compatibility selection");
        ++compatibilityCases;
    }

    DRW_TextCodec codec;
    t.expect(codec.declaredCodePageSelection().kind == Kind::Unspecified,
             "unconfigured codec has no explicit declaration");
    codec.setVersion(DRW::AC1015, true);
    t.expect(codec.declaredCodePageSelection().kind == Kind::Unspecified,
             "version-selected default is not a source declaration");
    codec.setCodePage("KOI8-R", true);
    codec.setVersion(DRW::AC1015, true);
    codec.reapplyCodePage("ANSI_1251", true);
    t.expect(codec.declaredCodePageSelection().kind == Kind::CompatibilityAlias
                 && std::string(codec.declaredCodePageSelection().selectedName) == "ANSI_1251"
                 && codec.getCodePage() == "ANSI_1251",
             "version reset and normalized HEADER reapply preserve declaration category");
    codec.setByteCodePage("CP866");
    t.expect(codec.byteCodePageSelection().kind == Kind::Unavailable
                 && codec.declaredCodePageSelection().kind == Kind::CompatibilityAlias,
             "secondary byte selection does not replace primary declaration metadata");
    DRW_TextCodec other;
    other.setVersion(DRW::AC1015, true);
    other.setCodePage("CP936", true);
    other.setByteCodePage("ANSI_936");
    codec.swap(other);
    t.expect(codec.declaredCodePageSelection().kind == Kind::ExactAlias
                 && codec.byteCodePageSelection().kind == Kind::Canonical
                 && other.declaredCodePageSelection().kind == Kind::CompatibilityAlias
                 && other.byteCodePageSelection().kind == Kind::Unavailable
                 && codec.toUtf8CP8("\xD6\xD0") == "\xE4\xB8\xAD",
             "swap transfers primary/byte classification with their converters");
    DRW_TextCodec moved(std::move(other));
    t.expect(moved.declaredCodePageSelection().kind == Kind::CompatibilityAlias
                 && moved.byteCodePageSelection().kind == Kind::Unavailable
                 && moved.getCodePage() == "ANSI_1251",
             "move retains selection metadata without borrowing source strings");
    const auto temporary = DRW_TextCodec::classifyCodePage(std::string("koi8-r"));
    t.expect(std::string(temporary.selectedName) == "ANSI_1251",
             "classification retains only static canonical spelling after source destruction");
    DRW_TextCodec recovery;
    recovery.setDxfTextEncoding(DRW::DxfTextEncoding::LegacyLibreCadUtf8);
    recovery.setCodePage("UTF8", true);
    recovery.setVersion(DRW::AC1015, true);
    recovery.reapplyCodePage("ANSI_1252", true);
    t.expect(recovery.declaredCodePageSelection().kind == Kind::ExactAlias
                 && std::string(recovery.declaredCodePageSelection().selectedName) == "UTF-8"
                 && recovery.getCodePage() == "ANSI_1252"
                 && recovery.toUtf8("\xC3\xA9") == "\xC3\xA9"
                 && recovery.fromUtf8("\xC3\xA9") == "\xE9",
             "normalized UTF8 declaration keeps historical input-only recovery and export encoding");
    std::cout << "Codec selection metadata: legacy selection cases=" << compatibilityCases << '\n';
}

void testExactCodePageResolution(TestContext& t) {
    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    using Kind = DRW_CodePageKind;
    struct Row { const char* spelling; const char* requested; const char* historical; Kind kind; };
    const Row available[] = {
        {"ANSI_1252", "ANSI_1252", "ANSI_1252", Kind::Canonical},
        {"cp1252", "ANSI_1252", "ANSI_1252", Kind::ExactAlias},
        {"ANSI_1257", "ANSI_1257", "ANSI_1257", Kind::Canonical},
        {"CP1257", "ANSI_1257", "ANSI_1257", Kind::ExactAlias},
        {"MACINTOSH", "MACINTOSH", "MACINTOSH", Kind::Canonical},
        {"APPLE ROMAN", "MACINTOSH", "MACINTOSH", Kind::ExactAlias},
        {"ansi_949", "ANSI_949", "ANSI_949", Kind::Canonical},
        {"CSWINDOWS31J", "ANSI_932", "ANSI_932", Kind::ExactAlias},
        {"X-MS-CP932", "ANSI_932", "ANSI_932", Kind::ExactAlias},
        {"UTF8", "UTF-8", "UTF-8", Kind::ExactAlias},
        {"UTF-16", "UTF-16", "UTF-16", Kind::Canonical}
    };
    const Row isoAvailable[] = {
        {"ISO8859-4", "ISO8859-4", "ANSI_1257", Kind::CompatibilityAlias},
        {"iso-8859-4", "ISO8859-4", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso2Available[] = {
        {"ISO8859-2", "ISO8859-2", "ANSI_1250", Kind::CompatibilityAlias},
        {"iso-8859-2", "ISO8859-2", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso3Available[] = {
        {"ISO8859-3", "ISO8859-3", "ANSI_1254", Kind::CompatibilityAlias},
        {"iso-8859-3", "ISO8859-3", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso5Available[] = {
        {"ISO8859-5", "ISO8859-5", "ANSI_1251", Kind::CompatibilityAlias},
        {"iso-8859-5", "ISO8859-5", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso6Available[] = {
        {"ISO8859-6", "ISO8859-6", "ANSI_1256", Kind::CompatibilityAlias},
        {"iso-8859-6", "ISO8859-6", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso7Available[] = {
        {"ISO8859-7", "ISO8859-7", "ANSI_1253", Kind::CompatibilityAlias},
        {"iso-8859-7", "ISO8859-7", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso8Available[] = {
        {"ISO8859-8", "ISO8859-8", "ANSI_1255", Kind::CompatibilityAlias},
        {"iso-8859-8", "ISO8859-8", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso9Available[] = {
        {"ISO8859-9", "ISO8859-9", "ANSI_1254", Kind::CompatibilityAlias},
        {"iso-8859-9", "ISO8859-9", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso10Available[] = {
        {"ISO8859-10", "ISO8859-10", "ANSI_1257", Kind::CompatibilityAlias},
        {"iso-8859-10", "ISO8859-10", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso11Available[] = {
        {"ISO8859-11", "ISO8859-11", "ANSI_874", Kind::CompatibilityAlias},
        {"iso8859-11", "ISO8859-11", "ANSI_874", Kind::CompatibilityAlias},
    };
    const Row iso13Available[] = {
        {"ISO8859-13", "ISO8859-13", "ANSI_1257", Kind::CompatibilityAlias},
        {"iso8859-13", "ISO8859-13", "ANSI_1257", Kind::CompatibilityAlias},
        {"ISO-8859-13", "ISO8859-13", "ANSI_1252", Kind::Unavailable},
        {"iso-8859-13", "ISO8859-13", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso14Available[] = {
        {"ISO8859-14", "ISO8859-14", "ANSI_1252", Kind::Unavailable},
        {"iso8859-14", "ISO8859-14", "ANSI_1252", Kind::Unavailable},
    };
    const Row iso15Available[] = {
        {"ISO8859-15", "ISO8859-15", "ANSI_1252", Kind::CompatibilityAlias},
        {"iso8859-15", "ISO8859-15", "ANSI_1252", Kind::CompatibilityAlias},
        {"ISO-8859-15", "ISO8859-15", "ANSI_1252", Kind::Unavailable},
        {"iso-8859-15", "ISO8859-15", "ANSI_1252", Kind::Unavailable},
    };
    const Row latin1Available[] = {
        {"LATIN1", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"ISO8859-1", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"ISO-8859-1", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"ISO_8859-1", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"CP819", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"IBM819", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"ISO-IR-100", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias},
        {"L1", "ISO8859-1", "ANSI_1252", Kind::CompatibilityAlias}
    };
    const Row unavailable[] = {
        {"TIS-620", "TIS-620", "ANSI_874", Kind::CompatibilityAlias},
        {"KOI8-R", "KOI8-R", "ANSI_1251", Kind::CompatibilityAlias},
        {"KOI8-U", "KOI8-U", "ANSI_1251", Kind::CompatibilityAlias},
        {"IBM 866", "IBM866", "ANSI_1251", Kind::CompatibilityAlias},
        {"CP866", "IBM866", "ANSI_1252", Kind::Unavailable},
        {"IBM 850", "IBM850", "ANSI_1252", Kind::CompatibilityAlias},
        {"CP850", "IBM850", "ANSI_1252", Kind::Unavailable},
        {"EUC-JP", "EUC-JP", "ANSI_932", Kind::CompatibilityAlias},
        {"csEUCPkdFmtJapanese", "EUC-JP", "ANSI_932", Kind::CompatibilityAlias},
        {"SHIFT_JIS", "SHIFT_JIS", "ANSI_932", Kind::CompatibilityAlias},
        {"MS_KANJI", "SHIFT_JIS", "ANSI_932", Kind::CompatibilityAlias},
        {"GB18030", "GB18030", "ANSI_936", Kind::CompatibilityAlias},
        {"GBK", "GBK", "ANSI_936", Kind::CompatibilityAlias},
        {"GB2312", "GB2312", "ANSI_936", Kind::CompatibilityAlias},
        {"EUCKR", "EUC-KR", "ANSI_949", Kind::CompatibilityAlias},
        {"BIG5", "BIG5", "ANSI_950", Kind::CompatibilityAlias},
        {"BIG5-HKSCS", "BIG5-HKSCS", "ANSI_950", Kind::CompatibilityAlias},
        {"ANSI_1361", "JOHAB", "ANSI_1252", Kind::Unavailable},
        {"TSCII", "TSCII", "ANSI_1252", Kind::Unavailable},
        // Historical accepted but ambiguous/vendor-only labels retain their
        // selection without inventing a qualified requested mapping family.
        {"CSISO", nullptr, "ANSI_1252", Kind::CompatibilityAlias},
        {"X-EUC", nullptr, "ANSI_932", Kind::CompatibilityAlias},
        {"X-X-BIG5", nullptr, "ANSI_950", Kind::CompatibilityAlias}
    };
    const auto matches = [](const char* value, const char* expected) {
        return value == nullptr || expected == nullptr ? value == expected
            : std::string_view(value) == expected;
    };
    std::size_t selections = 0;
    const auto check = [&](const Row& row, bool exactAvailable, const char* exactName = nullptr) {
        for (auto policy : {Policy::Compatible, Policy::ExactNamed}) {
            const auto result = DRW_TextCodec::resolveCodePage(row.spelling, policy);
            const auto expectedStatus = policy == Policy::Compatible ? Status::CompatibleSelection
                : exactAvailable ? Status::ExactImplementationAvailable : Status::Unavailable;
            t.expect(matches(result.requestedName, row.requested)
                         && matches(result.declaration.selectedName, row.historical)
                         && result.declaration.kind == row.kind && result.status == expectedStatus
                         && matches(result.decoderName,
                             policy == Policy::Compatible ? row.historical
                                 : exactAvailable ? (exactName == nullptr ? row.historical : exactName) : nullptr),
                     "exact resolution preserves provenance and never substitutes a similar Windows mapping");
            ++selections;
        }
    };
    for (const auto& row : available) check(row, true);
    for (const auto& row : isoAvailable) check(row, true, "ISO8859-4");
    for (const auto& row : iso2Available) check(row, true, "ISO8859-2");
    for (const auto& row : iso3Available) check(row, true, "ISO8859-3");
    for (const auto& row : iso5Available) check(row, true, "ISO8859-5");
    for (const auto& row : iso6Available) check(row, true, "ISO8859-6");
    for (const auto& row : iso7Available) check(row, true, "ISO8859-7");
    for (const auto& row : iso8Available) check(row, true, "ISO8859-8");
    for (const auto& row : iso9Available) check(row, true, "ISO8859-9");
    for (const auto& row : iso10Available) check(row, true, "ISO8859-10");
    for (const auto& row : iso11Available) check(row, true, "ISO8859-11");
    for (const auto& row : iso13Available) check(row, true, "ISO8859-13");
    for (const auto& row : iso14Available) check(row, true, "ISO8859-14");
    for (const auto& row : iso15Available) check(row, true, "ISO8859-15");
    for (const auto& row : latin1Available) check(row, true, "ISO8859-1");
    for (const auto& row : unavailable) check(row, false);
    const std::string names[] = {"", "unknown-authored-page", "ANSI_1252 ",
        "ISO8859-4/UTF8", "\xE9", std::string("ISO8859-4\0X", 11)};
    for (const auto& name : names) {
        const auto result = DRW_TextCodec::resolveCodePage(name, Policy::ExactNamed);
        t.expect(result.status == Status::Unknown && result.requestedName == nullptr
                     && result.decoderName == nullptr && result.declaration.kind == Kind::Unknown
                     && matches(result.declaration.selectedName, "ANSI_1252"),
                 "unknown empty contaminated or NUL-containing declarations cannot become exact prefixes");
    }
    const auto invalidPolicy = DRW_TextCodec::resolveCodePage("ANSI_1252", static_cast<Policy>(255));
    t.expect(invalidPolicy.decoderName == nullptr && invalidPolicy.status == Status::Unknown,
             "an unknown policy cannot silently select a decoder");
    const auto owned = DRW_TextCodec::resolveCodePage(std::string("iso-8859-4"), Policy::ExactNamed);
    t.expect(matches(owned.requestedName, "ISO8859-4") && matches(owned.decoderName, "ISO8859-4"),
             "resolved identity survives destruction of the caller spelling without borrowed storage");
    bool allocationFree = true;
    failImportObservationAllocations = true;
    for (const auto& row : available) for (auto policy : {Policy::Compatible, Policy::ExactNamed})
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, policy).decoderName != nullptr;
    for (const auto& row : isoAvailable)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso2Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso3Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso5Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso6Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso7Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso8Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso11Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso13Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso14Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : iso15Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : latin1Available)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName != nullptr;
    for (const auto& row : unavailable)
        allocationFree &= DRW_TextCodec::resolveCodePage(row.spelling, Policy::ExactNamed).decoderName == nullptr;
    failImportObservationAllocations = false;
    t.expect(allocationFree, "resolution remains allocation-free even under forced allocator failure");
    std::cout << "Exact codepage resolution: selections=" << selections
              << ", unknown controls=6, invalid-policy/ownership/allocation controls=3\n";
}

std::string unicodeScalarExpectedUtf8(int scalar) {
    if (scalar < 0x80) return std::string(1, static_cast<char>(scalar));
    // Every scalar in the independently transcribed ISO8859-4/CP1257
    // expectations fits two/three UTF8 bytes; no production encoder is used.
    if (scalar < 0x800)
        return {static_cast<char>(0xC0 | (scalar >> 6)), static_cast<char>(0x80 | (scalar & 0x3F))};
    return {static_cast<char>(0xE0 | (scalar >> 12)), static_cast<char>(0x80 | ((scalar >> 6) & 0x3F)),
            static_cast<char>(0x80 | (scalar & 0x3F))};
}

void testExactIso8859_4(TestContext& t) {
    // Independent CPython3.9 strict-codec expectations, checked against the
    // pinned Unicode tables by the optional research gate. Do not include or
    // derive expected values from the production generated header.
    static constexpr int graphic[] = {
        0x00A0, 0x0104, 0x0138, 0x0156, 0x00A4, 0x0128, 0x013B, 0x00A7,
        0x00A8, 0x0160, 0x0112, 0x0122, 0x0166, 0x00AD, 0x017D, 0x00AF,
        0x00B0, 0x0105, 0x02DB, 0x0157, 0x00B4, 0x0129, 0x013C, 0x02C7,
        0x00B8, 0x0161, 0x0113, 0x0123, 0x0167, 0x014A, 0x017E, 0x014B,
        0x0100, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x012E,
        0x010C, 0x00C9, 0x0118, 0x00CB, 0x0116, 0x00CD, 0x00CE, 0x012A,
        0x0110, 0x0145, 0x014C, 0x0136, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
        0x00D8, 0x0172, 0x00DA, 0x00DB, 0x00DC, 0x0168, 0x016A, 0x00DF,
        0x0101, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x012F,
        0x010D, 0x00E9, 0x0119, 0x00EB, 0x0117, 0x00ED, 0x00EE, 0x012B,
        0x0111, 0x0146, 0x014D, 0x0137, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
        0x00F8, 0x0173, 0x00FA, 0x00FB, 0x00FC, 0x0169, 0x016B, 0x02D9,
    };
    static constexpr int windows[] = {
        0x20AC, 0x0000, 0x201A, 0x0000, 0x201E, 0x2026, 0x2020, 0x2021,
        0x0000, 0x2030, 0x0000, 0x2039, 0x0000, 0x00A8, 0x02C7, 0x00B8,
        0x0000, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x0000, 0x2122, 0x0000, 0x203A, 0x0000, 0x00AF, 0x02DB, 0x0000,
        0x00A0, 0x0000, 0x00A2, 0x00A3, 0x00A4, 0x0000, 0x00A6, 0x00A7,
        0x00D8, 0x00A9, 0x0156, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00C6,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
        0x00F8, 0x00B9, 0x0157, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00E6,
        0x0104, 0x012E, 0x0100, 0x0106, 0x00C4, 0x00C5, 0x0118, 0x0112,
        0x010C, 0x00C9, 0x0179, 0x0116, 0x0122, 0x0136, 0x012A, 0x013B,
        0x0160, 0x0143, 0x0145, 0x00D3, 0x014C, 0x00D5, 0x00D6, 0x00D7,
        0x0172, 0x0141, 0x015A, 0x016A, 0x00DC, 0x017B, 0x017D, 0x00DF,
        0x0105, 0x012F, 0x0101, 0x0107, 0x00E4, 0x00E5, 0x0119, 0x0113,
        0x010D, 0x00E9, 0x017A, 0x0117, 0x0123, 0x0137, 0x012B, 0x013C,
        0x0161, 0x0144, 0x0146, 0x00F3, 0x014D, 0x00F5, 0x00F6, 0x00F7,
        0x0173, 0x0142, 0x015B, 0x016B, 0x00FC, 0x017C, 0x017E, 0x02D9,
    };
    static_assert(sizeof(graphic) / sizeof(graphic[0]) == 96, "complete ISO graphic expectations");
    static_assert(sizeof(windows) / sizeof(windows[0]) == 128, "complete Windows upper expectations");
    std::size_t pairs = 0;
    for (const char* name : {"ISO8859-4", "ISO-8859-4", "iso8859-4", "iso-8859-4"}) {
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(converter != nullptr, "both exact ISO spellings and case variants have a real converter");
        if (!converter) continue;
        std::string allBytes, allExpected;
        for (int byte = 0; byte < 256; ++byte) {
            const std::string wire(1, static_cast<char>(byte));
            const int scalar = byte < 160 ? byte : graphic[byte - 160];
            const auto expected = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == expected
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes == (byte >= 128)
                         && converter->decodeObservation().legacyBytes,
                     "every defined ISO byte decodes to its independent scalar with truthful observations");
            t.expect(converter->fromUtf8(expected) == wire,
                     "every independent ISO scalar inverse-encodes to the original byte");
            allBytes += wire; allExpected += expected; ++pairs;
        }
        t.expect(converter->toUtf8(allBytes) == allExpected
                     && converter->fromUtf8(allExpected) == allBytes,
                 "mixed full-range ISO input including NUL/C1 preserves all table bytes without record-framing claims");
        t.expect(converter->toUtf8("\xA1\\U+4E2D\xA2Z") == "\xC4\x84\xE4\xB8\xAD\xC4\xB8Z"
                     && converter->fromUtf8("\xE4\xB8\xAD") == "\\U+4E2D",
                 "adjacent ISO byte/CIF and unmapped BMP fallback retain exact scalar/suffix semantics");
        t.expect(converter->fromUtf8("\x80Z") == "?Z",
                 "malformed UTF8 retains existing converter fallback and suffix, not a supported-format pass");
    }
    auto canonical = DRW_TextCodec::createExactCodePageConverter("ANSI_1257");
    t.expect(canonical != nullptr, "existing canonical Windows factory is available independently");
    for (const char* name : {"ANSI_1252", "cp1252", "ANSI_1257", "CP1257", "ansi_949",
             "CSWINDOWS31J", "X-MS-CP932", "UTF8", "UTF-16"}) {
        auto factory = DRW_TextCodec::createExactCodePageConverter(name);
        const bool utf16 = std::string_view(name) == "UTF-16";
        const auto wire = utf16 ? std::string("A\0", 2) : "A";
        t.expect(factory && factory->toUtf8(wire) == "A"
                     && (utf16 ? factory->fromUtf8("A").empty() : factory->fromUtf8("A") == wire),
                 "input-side factory preserves canonical byte grammar and the existing UTF16 read-only boundary");
    }
    std::size_t validWindows = 0, undefinedWindows = 0;
    if (canonical) for (int byte = 0; byte < 256; ++byte) {
        const auto wire = std::string(1, static_cast<char>(byte));
        const int scalar = byte < 128 ? byte : windows[byte - 128];
        const auto decoded = canonical->toUtf8(wire);
        if (byte >= 128 && scalar == 0) {
            const auto expectedIssues = DRW::dxfTextIssueMask(DRW::DxfTextIssue::UndefinedByteSequence)
                | DRW::dxfTextIssueMask(DRW::DxfTextIssue::DiscardedSource);
            t.expect(decoded.empty() && canonical->decodeObservation().issues == expectedIssues,
                     "undefined Windows bytes remain separate from the fully defined ISO table");
            ++undefinedWindows;
        } else {
            const auto expected = unicodeScalarExpectedUtf8(scalar);
            t.expect(decoded == expected && canonical->decodeObservation().issues == 0
                         && canonical->fromUtf8(expected) == wire,
                     "all defined canonical Windows bytes and inverse mappings remain unchanged");
            ++validWindows;
        }
    }
    for (const char* unsupported : {"EUC-JP", "GB18030",
             "BIG5-HKSCS", "CSISO", "unknown-authored-page", ""})
        t.expect(DRW_TextCodec::createExactCodePageConverter(unsupported) == nullptr,
                 "unimplemented exact families never acquire the neighboring Windows converter");
    auto retained = DRW_TextCodec::createExactCodePageConverter("ISO8859-4");
    bool allocationFailed = false;
    failImportObservationAllocations = true;
    try { auto rejected = DRW_TextCodec::createExactCodePageConverter("ISO8859-4"); }
    catch (const std::bad_alloc&) { allocationFailed = true; }
    failImportObservationAllocations = false;
    t.expect(allocationFailed && retained && retained->toUtf8("\xA1") == "\xC4\x84"
                 && DRW_TextCodec::createExactCodePageConverter("ISO8859-4") != nullptr,
             "failed factory allocation preserves an existing converter and a later retry");
    t.expect(DRW_TextCodec::createExactCodePageConverter(std::string("ISO8859-4\0X", 11)) == nullptr,
             "factory does not truncate an exact mapping name at embedded NUL");
    DRW_TextCodec compatible;
    compatible.setVersion(DRW::AC1015, true); compatible.setCodePage("ISO8859-4", true);
    auto exact = DRW_TextCodec::createExactCodePageConverter("ISO8859-4");
    t.expect(exact && exact->toUtf8("\xA1\xA2\xFF") == "\xC4\x84\xC4\xB8\xCB\x99"
                 && compatible.getCodePage() == "ANSI_1257" && compatible.toUtf8("\xA1").empty(),
             "literal independent ISO anchors do not change the caller's historical codec/metadata");
    std::cout << "Exact ISO8859-4: byte/inverse pairs=" << pairs << ", aliases=4, Windows defined="
              << validWindows << ", Windows undefined=" << undefinedWindows
              << "; batch/CIF/malformed/factory lifecycle controls pass\n";
}

void testExactIso8859_1(TestContext& t) {
    const char* aliases[] = {"ISO8859-1", "ISO-8859-1", "iso8859-1", "iso-8859-1",
        "LATIN1", "ISO_8859-1", "CP819", "IBM819", "ISO-IR-100", "L1"};
    std::size_t pairs = 0;
    for (const char* name : aliases) {
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(converter != nullptr, "exact ISO-8859-1 spelling resolves to its own decoder");
        if (!converter) continue;
        std::string allBytes, allExpected;
        for (int byte = 0; byte < 256; ++byte) {
            const std::string wire(1, static_cast<char>(byte));
            const auto expected = unicodeScalarExpectedUtf8(byte);
            t.expect(converter->toUtf8(wire) == expected
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes == (byte >= 128)
                         && converter->decodeObservation().legacyBytes,
                     "every ISO-8859-1 byte decodes to its same-number Unicode scalar");
            t.expect(converter->fromUtf8(expected) == wire,
                     "every ISO-8859-1 scalar inverse-encodes to its source byte");
            allBytes += wire;
            allExpected += expected;
            ++pairs;
        }
        t.expect(converter->toUtf8(allBytes) == allExpected
                     && converter->fromUtf8(allExpected) == allBytes,
                 "mixed full-range ISO-8859-1 batch preserves ASCII, C1 controls and graphic bytes");
    }

    auto windows = DRW_TextCodec::createExactCodePageConverter("ANSI_1252");
    auto latin1 = DRW_TextCodec::createExactCodePageConverter("LATIN1");
    t.expect(windows && latin1 && windows->toUtf8("\x80") == "\xE2\x82\xAC"
                 && latin1->toUtf8("\x80") == "\xC2\x80",
             "explicit Latin-1 keeps C1 identity distinct from historical Windows-1252 selection");
    DRW_TextCodec compatible;
    compatible.setVersion(DRW::AC1015, true);
    compatible.setCodePage("LATIN1", true);
    t.expect(compatible.getCodePage() == "ANSI_1252"
                 && compatible.toUtf8("\x80") == "\xE2\x82\xAC",
             "ordinary Compatible decoding remains unchanged for Latin-1 aliases");
    std::cout << "Exact ISO8859-1: byte/inverse pairs=" << pairs
              << ", aliases=" << (sizeof(aliases) / sizeof(aliases[0]))
              << "; CP1252 compatibility remains unchanged\n";
}

void testExactIso8859_2(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-2.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0104, 0x02D8, 0x0141, 0x00A4, 0x013D, 0x015A, 0x00A7,
        0x00A8, 0x0160, 0x015E, 0x0164, 0x0179, 0x00AD, 0x017D, 0x017B,
        0x00B0, 0x0105, 0x02DB, 0x0142, 0x00B4, 0x013E, 0x015B, 0x02C7,
        0x00B8, 0x0161, 0x015F, 0x0165, 0x017A, 0x02DD, 0x017E, 0x017C,
        0x0154, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7,
        0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
        0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7,
        0x0158, 0x016E, 0x00DA, 0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF,
        0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
        0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F,
        0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x00F7,
        0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-2 mapping spans every upper byte");

    const char* aliases[] = {"ISO8859-2", "ISO-8859-2"};
    std::size_t pairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, DRW_CodePageMappingPolicy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status
                         == DRW_CodePageMappingStatus::ExactImplementationAvailable
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-2"
                     && converter != nullptr,
                 "exact ISO-8859-2 aliases resolve to the distinct Latin-2 decoder");
        if (!converter) continue;
        std::string bytes, expected;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            const auto utf8 = unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every ISO-8859-2 upper byte decodes and inverse-encodes exactly");
            bytes += wire;
            expected += utf8;
            ++pairs;
        }
        t.expect(converter->toUtf8(bytes) == expected
                     && converter->fromUtf8(expected) == bytes,
                 "ISO-8859-2 mixed high-byte batch preserves ordering and roundtrip");
    }
    t.expect(pairs == 256,
             "both exact ISO-8859-2 spellings cover the complete high-byte range");

    DRW_TextCodec compatible;
    compatible.setVersion(DRW::AC1015, true);
    compatible.setCodePage("ISO8859-2", true);
    t.expect(compatible.getCodePage() == "ANSI_1250"
                 && compatible.toUtf8("\x80") == "\xE2\x82\xAC",
             "ordinary Compatible decoding retains the historical Windows-1250 fallback");
}

void testExactIso8859_3(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-3.TXT mapping.
    // Zero marks the seven undefined byte positions; valid C1 controls remain
    // identity mappings rather than being treated as missing table entries.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0126, 0x02D8, 0x00A3, 0x00A4, 0x0000, 0x0124, 0x00A7,
        0x00A8, 0x0130, 0x015E, 0x011E, 0x0134, 0x00AD, 0x0000, 0x017B,
        0x00B0, 0x0127, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x0125, 0x00B7,
        0x00B8, 0x0131, 0x015F, 0x011F, 0x0135, 0x00BD, 0x0000, 0x017C,
        0x00C0, 0x00C1, 0x00C2, 0x0000, 0x00C4, 0x010A, 0x0108, 0x00C7,
        0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
        0x0000, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x0120, 0x00D6, 0x00D7,
        0x011C, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x016C, 0x015C, 0x00DF,
        0x00E0, 0x00E1, 0x00E2, 0x0000, 0x00E4, 0x010B, 0x0109, 0x00E7,
        0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
        0x0000, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x0121, 0x00F6, 0x00F7,
        0x011D, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x016D, 0x015D, 0x02D9
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-3 mapping spans every upper byte");

    constexpr std::uint32_t undefinedIssues =
        DRW::dxfTextIssueMask(DRW::DxfTextIssue::UndefinedByteSequence)
        | DRW::dxfTextIssueMask(DRW::DxfTextIssue::DiscardedSource);
    const char* aliases[] = {"ISO8859-3", "ISO-8859-3", "iso8859-3", "iso-8859-3"};
    std::size_t validPairs = 0, undefinedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, DRW_CodePageMappingPolicy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status
                         == DRW_CodePageMappingStatus::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-3"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-3"
                     && converter != nullptr,
                 "exact ISO-8859-3 aliases resolve to the distinct Latin-3 decoder");
        if (!converter) continue;
        std::string allBytes, allExpected, definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const int scalar = upper[byte - 0x80u];
            if (scalar == 0) {
                const auto decoded = converter->toUtf8(wire);
                t.expect(decoded.empty()
                             && converter->decodeObservation().issues == undefinedIssues
                             && converter->decodeObservation().nonAsciiBytes
                             && converter->decodeObservation().legacyBytes,
                         "each undefined ISO-8859-3 byte is discarded and distinctly observed");
                ++undefinedPairs;
                continue;
            }
            const auto utf8 = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-3 byte decodes and inverse-encodes exactly");
            allExpected += utf8;
            definedBytes += wire;
            ++validPairs;
        }
        t.expect(converter->toUtf8(allBytes) == allExpected
                     && converter->decodeObservation().issues == undefinedIssues
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(allExpected) == definedBytes,
                 "mixed ISO-8859-3 batch preserves order while discarding only undefined slots");
    }
    t.expect(validPairs == 4u * 121u && undefinedPairs == 4u * 7u,
             "all four exact spellings cover defined and undefined upper-half bytes");

    DRW_TextCodec compact;
    compact.setVersion(DRW::AC1015, true);
    compact.setCodePage("ISO8859-3", true);
    DRW_TextCodec hyphenated;
    hyphenated.setVersion(DRW::AC1015, true);
    hyphenated.setCodePage("ISO-8859-3", true);
    t.expect(compact.getCodePage() == "ANSI_1254"
                 && compact.toUtf8("\xA1") == "\xC2\xA1"
                 && hyphenated.getCodePage() == "ANSI_1252"
                 && hyphenated.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO-8859-3 spellings retain their distinct historical Windows fallbacks");
}

void testExactIso8859_5(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-5.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0401, 0x0402, 0x0403, 0x0404, 0x0405, 0x0406, 0x0407,
        0x0408, 0x0409, 0x040A, 0x040B, 0x040C, 0x00AD, 0x040E, 0x040F,
        0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
        0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
        0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
        0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
        0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
        0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
        0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
        0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F,
        0x2116, 0x0451, 0x0452, 0x0453, 0x0454, 0x0455, 0x0456, 0x0457,
        0x0458, 0x0459, 0x045A, 0x045B, 0x045C, 0x00A7, 0x045E, 0x045F
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-5 mapping spans every upper byte");

    const char* aliases[] = {"ISO8859-5", "ISO-8859-5", "iso8859-5", "iso-8859-5"};
    std::size_t pairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, DRW_CodePageMappingPolicy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status
                         == DRW_CodePageMappingStatus::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-5"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-5"
                     && converter != nullptr,
                 "exact ISO-8859-5 aliases resolve to the distinct Cyrillic decoder");
        if (!converter) continue;
        std::string bytes, expected;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            const auto utf8 = unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every ISO-8859-5 upper byte decodes and inverse-encodes exactly");
            bytes += wire;
            expected += utf8;
            ++pairs;
        }
        t.expect(converter->toUtf8(bytes) == expected
                     && converter->decodeObservation().issues == 0
                     && converter->fromUtf8(expected) == bytes,
                 "mixed ISO-8859-5 batch preserves C1 controls and all Cyrillic bytes");
    }
    t.expect(pairs == 512u,
             "all four exact ISO-8859-5 spellings cover the complete upper-byte range");

    DRW_TextCodec compact;
    compact.setVersion(DRW::AC1015, true);
    compact.setCodePage("ISO8859-5", true);
    DRW_TextCodec hyphenated;
    hyphenated.setVersion(DRW::AC1015, true);
    hyphenated.setCodePage("ISO-8859-5", true);
    t.expect(compact.getCodePage() == "ANSI_1251"
                 && compact.toUtf8("\xA1") == "\xD0\x8E"
                 && hyphenated.getCodePage() == "ANSI_1252"
                 && hyphenated.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO-8859-5 spellings retain their Windows-1251/1252 fallbacks");
}

std::string makeCodePageDiagnosticDrawing(const char* declaration, bool modern,
                                          bool pageFirst, bool binary,
                                          int headerRepeats = 1) {
    std::ostringstream output(std::ios::binary);
    if (binary) {
        static constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        output.write(signature, sizeof(signature) - 1);
    }
    std::unique_ptr<dxfWriter> writer;
    if (binary) writer = std::make_unique<dxfWriterBinary>(&output);
    else writer = std::make_unique<dxfWriterAscii>(&output);
    const auto page = [&]() {
        if (declaration != nullptr) {
            writer->writeString(9, "$DWGCODEPAGE");
            writer->writeString(3, declaration);
        }
    };
    for (int i = 0; i < headerRepeats; ++i) {
        writer->writeString(0, "SECTION");
        writer->writeString(2, "HEADER");
        if (pageFirst) page();
        writer->writeString(9, "$ACADVER");
        writer->writeString(1, modern ? "AC1024" : "AC1015");
        if (!pageFirst) page();
        writer->writeString(0, "ENDSEC");
    }
    writer->writeString(0, "SECTION");
    writer->writeString(2, "ENTITIES");
    writer->writeString(0, "TEXT");
    writer->writeString(5, "A");
    writer->writeString(8, "0");
    writer->writeDouble(10, 0);
    writer->writeDouble(20, 0);
    writer->writeDouble(30, 0);
    writer->writeDouble(40, 1);
    writer->writeString(1, modern ? "\xC3\xA9\xE4\xB8\xAD" : "ascii-control");
    writer->writeString(0, "LINE");
    writer->writeString(5, "B");
    writer->writeString(8, "0");
    writer->writeDouble(10, 1);
    writer->writeDouble(20, 2);
    writer->writeDouble(30, 3);
    writer->writeDouble(11, 4);
    writer->writeDouble(21, 5);
    writer->writeDouble(31, 6);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return output.str();
}

void testCodePageDiagnosticHandoff(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-codepage-selection-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    struct Row { const char* source; const char* advisory; };
    const Row rows[] = {
        {nullptr, nullptr}, {"ANSI_1252", nullptr}, {"CP1252", nullptr},
        {"ISO8859-4", "compatibility-codepage-alias"},
        {"CP866", "unavailable-codepage"},
        {"unknown-local-test-codepage", "unknown-codepage"},
        {"UTF8", "reapplied-codepage"}
    };
    std::size_t cases = 0, warnings = 0;
    for (const auto& row : rows) for (bool modern : {false, true})
        for (bool pageFirst : {false, true}) for (int route = 0; route < 3; ++route) {
        const bool binary = route == 2;
        auto bytes = makeCodePageDiagnosticDrawing(row.source, modern, pageFirst, binary);
        const auto path = directory / (std::to_string(cases) + ".dxf");
        if (route != 0) {
            std::ofstream output(path, std::ios::binary);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        dx_data imported;
        PreparedDxInterface capture;
        capture.attach(&imported);
        dxfRW facade(path.string().c_str());
        const bool read = route == 0 ? facade.readAscii(&capture, false, bytes)
                                     : facade.read(&capture, false);
        const auto diagnostic = facade.getLastDiagnostic();
        const char* expected = modern ? nullptr : row.advisory;
        bool correct = read && facade.getError() == DRW::BAD_NONE && !diagnostic.failed()
            && imported.mBlock->ent.size() == 2
            && imported.headerC.hasDxfCodePageDeclaration() == (row.source != nullptr)
            && imported.headerC.dxfCodePageDeclaration() == (row.source != nullptr ? row.source : "");
        if (expected != nullptr) {
            correct = correct && diagnostic.secondary.size() == 1
                && diagnostic.secondary.front().phase == DRW::OperationPhase::Header
                && diagnostic.secondary.front().code == expected;
            ++warnings;
        } else correct = correct && diagnostic.secondary.empty();
        if (correct) {
            const auto* text = dynamic_cast<const DRW_Text*>(imported.mBlock->ent.front());
            const auto* line = dynamic_cast<const DRW_Line*>(imported.mBlock->ent.back());
            correct = text != nullptr && text->text
                == (modern ? "\xC3\xA9\xE4\xB8\xAD" : "ascii-control")
                && line != nullptr && line->basePoint.z == 3 && line->secPoint.z == 6;
        }
        t.expect(correct, "codepage category survives metadata order and ASCII/memory/binary handoff");
        ++cases;
    }
    PreparedDxInterface capture;
    dx_data data;
    capture.attach(&data);
    dxfRW reusable("");
    auto repeated = makeCodePageDiagnosticDrawing("unknown-local-test-codepage", false, false, false, 20);
    t.expect(reusable.readAscii(&capture, false, repeated)
                 && !reusable.getLastDiagnostic().failed()
                 && reusable.getLastDiagnostic().secondary.size()
                        == DRW::OperationDiagnostic::MaxSecondaryEntries,
             "repeated HEADER advisories are bounded without becoming a read failure");
    auto good = makeCodePageDiagnosticDrawing("ANSI_1252", false, false, false);
    const auto retainedSnapshot = reusable.getLastDiagnostic();
    auto malformed = repeated;
    const auto handle = malformed.find("\nA\n");
    if (handle != std::string::npos)
        malformed.replace(handle + 1, 1, "NOT_HEX");
    dx_data failedData;
    capture.attach(&failedData);
    t.expect(handle != std::string::npos
                 && !reusable.readAscii(&capture, false, malformed)
                 && reusable.getLastDiagnostic().failed()
                 && reusable.getLastDiagnostic().code != "unknown-codepage"
                 && reusable.getLastDiagnostic().secondary.size()
                        == DRW::OperationDiagnostic::MaxSecondaryEntries,
             "bounded nonfatal advisories do not hide the later primary handle failure");
    t.expect(!reusable.readAscii(nullptr, false, good)
                 && reusable.getLastDiagnostic().failed()
                 && reusable.getLastDiagnostic().secondary.empty()
                 && retainedSnapshot.secondary.size()
                        == DRW::OperationDiagnostic::MaxSecondaryEntries,
             "null-interface read resets its diagnostic but a copied advisory snapshot survives");
    dx_data retryData;
    capture.attach(&retryData);
    t.expect(reusable.readAscii(&capture, false, good)
                 && reusable.getLastDiagnostic().secondary.empty()
                 && !reusable.getLastDiagnostic().failed(),
             "next admitted read resets advisory metadata and diagnostics");
    std::cout << "Codec HEADER diagnostic handoff: cases=" << cases
              << ", nonfatal advisory cases=" << warnings << '\n';
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Codec selection evidence: " << directory << '\n';
}

class HeaderProvenanceAccess final : public DRW_Header {
public:
    bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
        return parseCode(code, reader);
    }
};

bool parseCodePageValue(HeaderProvenanceAccess& header, const std::string& value,
                        const std::shared_ptr<DxfReadRetainedBudget>& budget) {
    std::istringstream input("9\n$DWGCODEPAGE\n3\n" + value + "\n");
    std::unique_ptr<dxfReader> reader = std::make_unique<dxfReaderAscii>(&input);
    reader->setRetainedByteBudget(budget);
    int code = 0;
    return reader->readRec(&code) && header.parse(code, reader)
        && reader->readRec(&code) && header.parse(code, reader);
}

void testCodePageProvenanceBudget(TestContext& t) {
    const std::string first = "local-codepage-" + std::string(32, 'x');
    const std::string second = "LOCAL-codepage-" + std::string(32, 'y');
    const auto size = first.size();
    std::size_t admitted = 0, refused = 0;
    t.expect(size == second.size(), "provenance budget inputs have equal literal lengths");
    for (bool exact : {false, true}) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(7u * size - (exact ? 0u : 1u));
        HeaderProvenanceAccess header;
        const bool parsed = parseCodePageValue(header, first, budget);
        if (parsed) ++admitted; else ++refused;
        t.expect(parsed == exact && header.hasDxfCodePageDeclaration() == exact
                     && budget->exceeded() == !exact
                     && budget->used() == (exact ? size : 0u),
                 "one added provenance value is admitted at exact logical-byte peak and refused one below");
        if (!exact) continue;
        DRW_Header copied(header), assigned;
        assigned = copied;
        DRW_Header moved(std::move(copied)), moveAssigned;
        moveAssigned = std::move(assigned);
        t.expect(&header.dxfCodePageDeclaration() == &moved.dxfCodePageDeclaration()
                     && &header.dxfCodePageDeclaration() == &moveAssigned.dxfCodePageDeclaration()
                     && !copied.hasDxfCodePageDeclaration() && !assigned.hasDxfCodePageDeclaration()
                     && budget->used() == size,
                 "copy/move headers share one immutable charged physical value without borrowing");
        moved.addStr("$DWGCODEPAGE", "ANSI_936", 3);
        t.expect(moved.dxfCodePageDeclaration() == first,
                 "editing the normalized HEADER value does not rewrite historical source provenance");
        header.clearDxfCodePageDeclaration();
        moved = DRW_Header{};
        t.expect(!header.hasDxfCodePageDeclaration()
                     && header.dxfCodePageDeclaration().empty()
                     && moveAssigned.dxfCodePageDeclaration() == first && budget->used() == size,
                 "clear/reset detach a header while other owning copies keep the value charged");
        moveAssigned.clearDxfCodePageDeclaration();
        t.expect(budget->used() == 0u, "last provenance owner releases the logical charge");
    }
    for (bool exact : {false, true}) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(8u * size - (exact ? 0u : 1u));
        HeaderProvenanceAccess header;
        t.expect(parseCodePageValue(header, first, budget), "replacement starts from an admitted declaration");
        DRW_Header retained(header);
        const bool replaced = parseCodePageValue(header, second, budget);
        if (replaced) ++admitted; else ++refused;
        t.expect(replaced == exact && retained.dxfCodePageDeclaration() == first
                     && header.dxfCodePageDeclaration() == (exact ? second : first)
                     && budget->used() == (exact ? 2u * size : size),
                 "replacement reserves overlapping old/new bytes before publication and keeps old snapshot on refusal");
        header.clearDxfCodePageDeclaration();
        retained.clearDxfCodePageDeclaration();
        t.expect(budget->used() == 0u, "replacement/refusal releases every provenance charge at last ownership");
    }
    t.expect(admitted == 2 && refused == 2, "both exact/one-below provenance admission pairs execute");
    std::cout << "Codepage provenance budget: admitted=" << admitted << ", refused=" << refused << '\n';
}

void testCodePageDeclarationProvenance(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-codepage-provenance-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    struct Row { std::string raw; const char* normalized; };
    const Row rows[] = {
        {"iso8859-4", "ANSI_1257"}, {"gBk", "ANSI_936"}, {"", "ANSI_1252"},
        {"ANSI_1252 ", "ANSI_1252"}, {"local-\xE9-\\U+0041", "ANSI_1252"},
        {"local-long-" + std::string(4096, 'q'), "ANSI_1252"}
    };
    std::size_t cases = 0;
    for (const auto& row : rows) for (bool modern : {false, true})
        for (bool pageFirst : {false, true}) for (int route = 0; route < 3; ++route) {
        auto bytes = makeCodePageDiagnosticDrawing(row.raw.c_str(), modern, pageFirst, route == 2);
        const auto path = directory / (std::to_string(cases) + ".dxf");
        if (route != 0) {
            std::ofstream output(path, std::ios::binary);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        dx_data imported;
        PreparedDxInterface capture;
        capture.attach(&imported);
        bool read = false;
        {
            dxfRW facade(path.string().c_str());
            read = route == 0 ? facade.readAscii(&capture, false, bytes)
                              : facade.read(&capture, false);
        }
        t.expect(read && imported.headerC.hasDxfCodePageDeclaration()
                     && imported.headerC.dxfCodePageDeclaration() == row.raw
                     && headerString(imported.headerC, "$DWGCODEPAGE") == row.normalized
                     && imported.mBlock->ent.size() == 2,
                 "full physical declaration survives reader/facade destruction without changing normalized HEADER");
        ++cases;
    }

    // ASCII CRLF terminates the value; in binary DXF a CR before the NUL is
    // payload and must not be silently trimmed from the source snapshot.
    std::size_t delimiterCases = 0;
    for (int route = 0; route < 3; ++route) {
        const std::string expected = route == 2 ? "gBk\r" : "gBk";
        auto bytes = makeCodePageDiagnosticDrawing(expected.c_str(), false, false, route == 2);
        if (route != 2) {
            std::string crlf;
            crlf.reserve(2u * bytes.size());
            for (char value : bytes) {
                if (value == '\n') crlf += '\r';
                crlf += value;
            }
            bytes = std::move(crlf);
        }
        const auto path = directory / ("delimiters-" + std::to_string(route) + ".dxf");
        if (route != 0) {
            std::ofstream output(path, std::ios::binary);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        dx_data data;
        PreparedDxInterface sink;
        sink.attach(&data);
        bool read = false;
        {
            dxfRW facade(path.string().c_str());
            read = route == 0 ? facade.readAscii(&sink, false, bytes)
                              : facade.read(&sink, false);
        }
        t.expect(read && data.headerC.hasDxfCodePageDeclaration()
                     && data.headerC.dxfCodePageDeclaration() == expected
                     && data.mBlock->ent.size() == 2,
                 "provenance excludes ASCII CRLF framing but preserves binary payload CR");
        ++delimiterCases;
    }

    class HeaderHistory final : public dx_iface {
    public:
        explicit HeaderHistory(dx_data& data) { cData = &data; currentBlock = data.mBlock; }
        void addHeader(const DRW_Header* value) override {
            headers.push_back(*value);
            dx_iface::addHeader(value);
        }
        std::vector<DRW_Header> headers;
    };
    auto repeated = makeCodePageDiagnosticDrawing("CP866", false, false, false, 2);
    const auto first = repeated.find("CP866\n");
    if (first != std::string::npos) repeated.replace(first, 6, "KoI8-r\n");
    dx_data historyData;
    HeaderHistory history(historyData);
    dxfRW reusable("");
    t.expect(first != std::string::npos && reusable.readAscii(&history, false, repeated)
                 && history.headers.size() == 2
                 && history.headers[0].dxfCodePageDeclaration() == "KoI8-r"
                 && history.headers[1].dxfCodePageDeclaration() == "CP866"
                 && historyData.headerC.dxfCodePageDeclaration() == "CP866",
             "repeated HEADER publication keeps each immutable original declaration independently");
    auto plain = makeCodePageDiagnosticDrawing(nullptr, false, false, false);
    dx_data fresh;
    PreparedDxInterface capture;
    capture.attach(&fresh);
    t.expect(reusable.readAscii(&capture, false, plain)
                 && !fresh.headerC.hasDxfCodePageDeclaration()
                 && history.headers.front().dxfCodePageDeclaration() == "KoI8-r",
             "a new read without a declaration does not inherit old provenance or invalidate retained copies");
    auto value = makeCodePageDiagnosticDrawing("gBk", false, false, false);
    reusable.setDxfReadRetainedByteBudget(value.size() - 1u);
    dx_data rejected;
    capture.attach(&rejected);
    t.expect(!reusable.readAscii(&capture, false, value)
                 && reusable.getLastDiagnostic().code == "dxf-retained-byte-budget"
                 && !rejected.headerC.hasDxfCodePageDeclaration(),
             "failed pre-header admission publishes no provenance");
    reusable.setDxfReadRetainedByteBudget(value.size() + 4096u);
    dx_data retry;
    capture.attach(&retry);
    t.expect(reusable.readAscii(&capture, false, value)
                 && retry.headerC.dxfCodePageDeclaration() == "gBk",
             "same facade accepts fresh provenance after corrected read budget");
    auto duplicate = makeCodePageDiagnosticDrawing("CP866", false, false, false);
    const std::string marker = "\nCP866\n";
    const auto duplicateAt = duplicate.find(marker);
    if (duplicateAt != std::string::npos)
        duplicate.insert(duplicateAt + marker.size(), "9\n$DWGCODEPAGE\n3\nansi_1252\n");
    dx_data duplicateData;
    capture.attach(&duplicateData);
    t.expect(duplicateAt != std::string::npos && reusable.readAscii(&capture, false, duplicate)
                 && duplicateData.headerC.dxfCodePageDeclaration() == "ansi_1252"
                 && headerString(duplicateData.headerC, "$DWGCODEPAGE") == "ANSI_1252",
             "repeated declarations retain the last complete physical spelling, not a normalized alias");
    auto partial = makeCodePageDiagnosticDrawing("KoI8-r", false, false, false);
    const auto invalidHandle = partial.find("\nA\n");
    if (invalidHandle != std::string::npos) partial.replace(invalidHandle + 1, 1, "NOT_HEX");
    dx_data partialData;
    capture.attach(&partialData);
    t.expect(invalidHandle != std::string::npos && !reusable.readAscii(&capture, false, partial)
                 && partialData.headerC.dxfCodePageDeclaration() == "KoI8-r",
             "a later entity failure does not invalidate already published source metadata");

    const std::string budgetSource = "local-budget-" + std::string(64, 'r');
    std::size_t facadeAdmitted = 0, facadeRefused = 0;
    for (int route = 0; route < 3; ++route) {
        auto input = makeCodePageDiagnosticDrawing(budgetSource.c_str(), false, false, route == 2);
        const auto path = directory / ("budget-" + std::to_string(route) + ".dxf");
        if (route != 0) {
            std::ofstream output(path, std::ios::binary);
            output.write(input.data(), static_cast<std::streamsize>(input.size()));
        }
        dxfRW facade(path.string().c_str());
        // 1x source spelling + 1x reader value + 4x getter-output headroom
        // + 1x new immutable provenance; memory route also owns the stream.
        const auto peak = (route == 0 ? input.size() : 0u) + 7u * budgetSource.size();
        for (bool exact : {false, true}) {
            facade.setDxfReadRetainedByteBudget(peak - (exact ? 0u : 1u));
            dx_data data;
            capture.attach(&data);
            const bool accepted = route == 0 ? facade.readAscii(&capture, false, input)
                                             : facade.read(&capture, false);
            bool correct = accepted == exact;
            if (accepted) {
                ++facadeAdmitted;
                correct = correct && data.headerC.dxfCodePageDeclaration() == budgetSource
                    && data.mBlock->ent.size() == 2;
            } else {
                ++facadeRefused;
                correct = correct && facade.getLastDiagnostic().code == "dxf-retained-byte-budget"
                    && facade.getLastDiagnostic().cause == DRW::OperationCause::ResourceLimit
                    && !data.headerC.hasDxfCodePageDeclaration() && data.mBlock->ent.empty();
            }
            t.expect(correct, "facade exact/one-below provenance budget controls reject before callback and retry correctly");
        }
    }
    const auto exported = directory / "normalized-output.dxf";
    dx_iface writer;
    t.expect(writer.fileExport(exported.string(), DRW::AC1015, false, &retry, false)
                 && retry.headerC.dxfCodePageDeclaration() == "gBk",
             "export does not rewrite historical source provenance");
    dx_data reimported;
    dx_iface reader;
    t.expect(reader.fileImport(exported.string(), &reimported, false)
                 && reimported.headerC.dxfCodePageDeclaration() == "ANSI_936",
             "writer emits the established normalized declaration, not hidden source replay");
    std::cout << "Codepage declaration provenance: handoffs=" << cases
              << ", delimiter controls=" << delimiterCases
              << ", facade admitted=" << facadeAdmitted << ", facade refused=" << facadeRefused << '\n';
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Codepage provenance evidence: " << directory << '\n';
}

void testMifEscapePolicy(TestContext& t) {
    struct MifCase { const char* source; const char* expected; };
    const std::vector<MifCase> cases{
        {"\\M+193FA", "日"}, {"\\M+2A4A4", "中"},
        {"\\M+3B0A1", "가"}, {"\\M+5D6D0", "中"},
        {"\\M+193fa", "日"}, {"\\M+2a4a4", "中"},
        {"\\M+3b0a1", "가"}, {"\\M+5d6d0", "中"},
        {"\\M+193FAB", "日B"}, {"\\M+193FA\\M+5D6D0", "日中"},
        {"\\M+48861", "\\M+48861"},
        {"X\\M+48861Y", "X\\M+48861Y"},
        {"\\M+48861\\M+48861", "\\M+48861\\M+48861"},
        {"\\M+193FA\\M+48861\\M+5D6D0", "日\\M+48861中"},
        {"\\M+193FG", "\\M+193FG"}, {"\\M+5D6DG", "\\M+5D6DG"},
        {"\\M+193F ", "\\M+193F "}, {"\\M+1 3FA", "\\M+1 3FA"},
        {"\\M+1+3FA", "\\M+1+3FA"}, {"\\M+1-3FA", "\\M+1-3FA"},
        {"\\M+1ZZZZ", "\\M+1ZZZZ"}, {"\\M+5    ", "\\M+5    "},
        {"\\M+4886G", "\\M+4886G"}, {"\\M+10041", "\\M+10041"},
        {"\\M+68861", "\\M+68861"}, {"\\M+08861", "\\M+08861"},
        {"\\M+", "\\M+"}, {"\\M+1", "\\M+1"},
        {"\\M+193F", "\\M+193F"}, {"\\m+193FA", "\\m+193FA"},
        {"ordinary\\path", "ordinary\\path"}, {"", ""}
    };
    // Cover each existing caller family: pass-through, single-byte table,
    // generic DBCS and specialized Shift-JIS. The selector's page is not the
    // outer drawing page. Unavailable Johab remains literal, not CP1252 text.
    for (const char* page : {"ANSI_1252", "ANSI_1251", "ANSI_936", "ANSI_932"}) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1018, true);
        codec.setCodePage(page, true);
        for (const auto& row : cases) {
            const std::string source(row.source);
            t.expect(codec.toUtf8(source) == row.expected,
                     "MIF exact-hex decoding preserves unsupported/malformed spelling in every codec family");
            t.expect(source == row.source, "MIF decoding does not mutate caller text");
        }
    }
    DRW_Converter token(nullptr, 0);
    t.expect(token.encodeMifText("\\M+193FA") == "日"
                 && token.encodeMifText("\\M+193FAB").empty(),
             "the internal MIF helper admits exactly one eight-byte token");
}

void testMifLiteralModelRoundTrip(TestContext& t) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string literal = "before\\M+48861after";
    // The six-byte "before" prefix starts the token at offset247, splitting
    // "\\M+" from "48861" at the MTEXT250-byte chunk boundary. This checks
    // payload preservation and stored command text, not text rendering.
    const std::string multiline = std::string(241, 'A') + literal + "\\Ptail";
    for (const DRW::Version version : {DRW::AC1018, DRW::AC1021}) {
        for (const bool binary : {false, true}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-mif-literal-" + std::to_string(stamp) + "-"
                   + std::to_string(static_cast<int>(version))
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
            } cleanup{path};
            auto source = std::make_unique<dx_data>();
            source->headerC.addStr("$DWGCODEPAGE", "ANSI_1252", 3);
            auto* text = new DRW_Text();
            text->height = 1;
            text->text = literal;
            source->mBlock->ent.push_back(text);
            auto* mtext = new DRW_MText();
            mtext->height = 1;
            mtext->text = multiline;
            source->mBlock->ent.push_back(mtext);
            auto* line = new DRW_Line();
            line->basePoint = {34, 35, 36};
            line->secPoint = {37, 38, 39};
            source->mBlock->ent.push_back(line);
            for (int pass = 0; pass != 2; ++pass) {
                PreparedDxInterface exporter;
                exporter.attach(source.get());
                t.expect(exporter.fileExport(path.string(), version, binary, source.get(), false),
                         "literal unavailable MIF exports in legacy/UTF8 ASCII/binary drawings");
                std::vector<MTextWireChunk> chunks;
                t.expect(readMTextWireChunks(path, binary, chunks) && chunks.size() == 2
                             && chunks[0].code == 3 && chunks[0].value.size() == 250
                             && chunks[0].value == multiline.substr(0, 250)
                             && chunks[0].value.substr(247) == "\\M+"
                             && chunks[1].code == 1 && chunks[1].value == multiline.substr(250)
                             && chunks[1].value.compare(0, 5, "48861") == 0,
                         "actual MTEXT group3/group1 payloads straddle the unavailable MIF token before readback");
                auto imported = std::make_unique<dx_data>();
                PreparedDxInterface reader;
                reader.attach(imported.get());
                const bool read = reader.fileImport(path.string(), imported.get(), false);
                t.expect(read && imported->mBlock != nullptr && imported->mBlock->ent.size() == 3,
                         "repeated MIF handoff retains both text records and the following LINE");
                if (!read || imported->mBlock == nullptr || imported->mBlock->ent.size() != 3)
                    break;
                auto entity = imported->mBlock->ent.begin();
                const auto* decodedText = dynamic_cast<const DRW_Text*>(*entity++);
                const auto* decodedMText = dynamic_cast<const DRW_MText*>(*entity++);
                const auto* decodedLine = dynamic_cast<const DRW_Line*>(*entity);
                t.expect(decodedText != nullptr && decodedText->eType == DRW::TEXT
                             && decodedText->text == literal && decodedMText != nullptr
                             && decodedMText->text == multiline && decodedLine != nullptr
                             && decodedLine->eType == DRW::LINE && decodedLine->basePoint.x == 34
                             && decodedLine->secPoint.z == 39,
                         "literal MIF remains exact through TEXT/MTEXT chunk assembly and successive reads");
                source = std::move(imported);
            }
        }
    }
}

std::uint32_t textIssueMask(std::initializer_list<DRW_DxfTextIssue> issues) {
    std::uint32_t mask = 0;
    for (auto issue : issues) mask |= DRW::dxfTextIssueMask(issue);
    return mask;
}
}
