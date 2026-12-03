// SPDX-License-Identifier: GPL-2.0-or-later
// Reuse the selected writer fixture and its caller-state comparator. The
// renamed upstream entry point is not run here; no TABLE graph is constructed.
#define main tablecontent_allocation_fixture_main
#include "../../tests/tablecontent_objects_allocation_tests.cpp"
#undef main

namespace {
const std::string kName = u8"Café Δ";
const std::string kDescription = u8"Résumé 表";
const std::string kSentinel = "previous destination bytes\n";

class MetadataReader final : public LC3CompatCheck {
public:
    void addTableContent(const DRW_TableContentObject& value) override {
        ++count;
        name = value.m_content.m_name;
        description = value.m_content.m_description;
    }
    unsigned count = 0;
    std::string name, description;
};

bool runMetadata(const std::filesystem::path& path, bool binary) {
    dxfRW codec(path.string().c_str());
    TableContentExport source(codec), expected(codec);
    for (const bool badName : {false, true}) {
        for (const std::string& invalid : {std::string("bad\0text", 8),
                                          std::string("bad\ntext"),
                                          std::string("bad\rtext")}) {
            source.content.m_content.m_name = expected.content.m_content.m_name =
                badName ? invalid : kName;
            source.content.m_content.m_description = expected.content.m_content.m_description =
                badName ? kDescription : invalid;
            {
                std::ofstream destination(path, std::ios::binary | std::ios::trunc);
                if (!destination || !(destination << kSentinel)) return false;
            }
            source.emitted = false;
            if (codec.write(&source, DRW::AC1024, binary)) return false;
            std::string bytes;
            if (!readAll(path, bytes) || bytes != kSentinel
                || !sourceUnchanged(source, expected)) return false;
            source.content.m_content.m_name = expected.content.m_content.m_name = kName;
            source.content.m_content.m_description = expected.content.m_content.m_description = kDescription;
            source.emitted = false;
            if (!codec.write(&source, DRW::AC1024, binary)
                || !source.emitted || !sourceUnchanged(source, expected)) return false;
        }
    }
    // Document the existing Compatible behavior separately: it accepts the
    // ill-formed bytes, so no general malformed-UTF-8 refusal is claimed.
    const std::string invalidUtf8("\xC3\x28", 2);
    source.content.m_content.m_name = expected.content.m_content.m_name = kName;
    source.content.m_content.m_description = expected.content.m_content.m_description = invalidUtf8;
    {
        std::ofstream destination(path, std::ios::binary | std::ios::trunc);
        if (!destination || !(destination << kSentinel)) return false;
    }
    source.emitted = false;
    if (!codec.write(&source, DRW::AC1024, binary) || !source.emitted
        || !sourceUnchanged(source, expected)) return false;
    std::string compatibleBytes;
    if (!readAll(path, compatibleBytes) || compatibleBytes == kSentinel
        || compatibleBytes.find(invalidUtf8) == std::string::npos) return false;

    // Only the explicitly selected lossless policy refuses this byte sequence.
    codec.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
    for (const bool badName : {false, true}) {
        source.content.m_content.m_name = expected.content.m_content.m_name =
            badName ? invalidUtf8 : kName;
        source.content.m_content.m_description = expected.content.m_content.m_description =
            badName ? kDescription : invalidUtf8;
        {
            std::ofstream destination(path, std::ios::binary | std::ios::trunc);
            if (!destination || !(destination << kSentinel)) return false;
        }
        source.emitted = false;
        if (codec.write(&source, DRW::AC1024, binary)) return false;
        std::string bytes;
        if (!readAll(path, bytes) || bytes != kSentinel
            || !sourceUnchanged(source, expected)) return false;
        source.content.m_content.m_name = expected.content.m_content.m_name = kName;
        source.content.m_content.m_description = expected.content.m_content.m_description = kDescription;
        source.emitted = false;
        if (!codec.write(&source, DRW::AC1024, binary)
            || !source.emitted || !sourceUnchanged(source, expected)) return false;
    }
    dxfRW readback(path.string().c_str());
    MetadataReader reader;
    if (!readback.read(&reader, false) || reader.count != 1u
        || reader.name != kName || reader.description != kDescription) return false;
    std::cout << (binary ? "Binary" : "ASCII")
              << ": six malformed cases refused, destination and source preserved, "
                 "same-writer corrected retries and typed readback passed; Compatible accepted invalid UTF-8 description; RequireLossless refused invalid UTF-8 name/description with preserved destination/source and retry passed\n";
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2 || !std::filesystem::is_directory(argv[1])) return 2;
    const auto root = std::filesystem::path(argv[1]);
    return runMetadata(root / "tablecontent-name-ascii.dxf", false)
        && runMetadata(root / "tablecontent-name-binary.dxf", true) ? 0 : 1;
}
