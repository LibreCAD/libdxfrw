// SPDX-License-Identifier: GPL-2.0-or-later
// This consumer uses only installed public libdxfrw headers.
#include "drw_dwg_physical_source.h"
#include "libdwgr.h"
#include "lc3_compat_check.cpp"
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace {
class PublicPhysicalConsumer final : public LC3CompatCheck,
                                     public DRW_DwgPhysicalSourceEvidenceHandler {
public:
    bool enabled{false}, throwSelect{false}, throwDelivery{false};
    bool sawPublication{false}, sawRelated{false}, valid{true};
    unsigned calls{0u};
    DRW_DwgFramePublication publication, related;
    bool selectDwgPhysicalSourceEvidence(std::uint16_t schema, std::uint16_t kind) const override {
        if (throwSelect) throw std::runtime_error("selector");
        return enabled && schema == DRW_DWG_PHYSICAL_SOURCE_SCHEMA_1
            && kind == DRW_DWG_PHYSICAL_SOURCE_AC1024_LTYPE_CONTROL;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_recordName == "LTYPE_CONTROL") { sawPublication = true; publication = value; }
        if (value.m_handle == 0x0fu) { sawRelated = true; related = value; }
    }
    void addDwgPhysicalSourceEvidence(const DRW_DwgPhysicalSourceEvidence& evidence) override {
        if (throwDelivery) throw std::runtime_error("delivery");
        ++calls;
        valid = valid && sawPublication && sawRelated && evidence.schema == DRW_DWG_PHYSICAL_SOURCE_SCHEMA_1
            && evidence.kind == DRW_DWG_PHYSICAL_SOURCE_AC1024_LTYPE_CONTROL
            && evidence.version == static_cast<std::uint16_t>(DRW::AC1024)
            && evidence.handle == publication.m_handle && evidence.offset == publication.m_sourceOffset
            && evidence.ordinal == publication.m_sourceMapOrdinal
            && evidence.offsetSpace == static_cast<std::uint8_t>(DRW_DwgFrameOffsetSpace::DecodedBuffer)
            && evidence.offsetSpace == static_cast<std::uint8_t>(publication.m_sourceOffsetSpace)
            && evidence.relatedHandle == 0x0fu && evidence.relatedOffset == evidence.offset + 19u
            && related.m_handle == evidence.relatedHandle && related.m_sourceOffset == evidence.relatedOffset
            && static_cast<std::uint8_t>(related.m_sourceOffsetSpace) == evidence.offsetSpace
            && publication.m_carrier == DRW_DwgFramePublication::Carrier::Control
            && evidence.reserved[0] == 0u && evidence.reserved[1] == 0u
            && evidence.reserved[2] == 0u && evidence.reserved[3] == 0u;
    }
};
}

bool checkPublicPhysicalSourceConsumer(const char* path) {
    std::ifstream input(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.empty()) return false;
    dwgRW reader(path);
    PublicPhysicalConsumer consumer;
    const auto read = [&] { consumer.sawPublication = false; consumer.sawRelated = false; return reader.readBuffer(bytes.data(), bytes.size(), &consumer, false); };
    if (!read() || consumer.calls != 0u) return false;
    consumer.enabled = true;
    consumer.throwSelect = true;
    if (!read() || consumer.calls != 0u) return false;
    consumer.throwSelect = false;
    consumer.throwDelivery = true;
    if (!read() || consumer.calls != 0u) return false;
    consumer.throwDelivery = false;
    if (!read() || consumer.calls != 1u || !consumer.valid) return false;
    if (reader.readBuffer(nullptr, 0u, &consumer, false) || consumer.calls != 1u) return false;
    return read() && consumer.calls == 2u && consumer.valid;
}

bool checkPublicPhysicalSourceFileRetry(const char* originalPath, const char* mutatedPath) {
    const auto load = [](const char* path) {
        std::ifstream input(path, std::ios::binary);
        return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(input)), {});
    };
    const auto original = load(originalPath);
    const auto mutated = load(mutatedPath);
    if (original.empty() || mutated.empty() || original == mutated) return false;
    dwgRW reader(originalPath);
    PublicPhysicalConsumer consumer;
    consumer.enabled = true;
    const auto read = [&](const std::vector<std::uint8_t>& bytes) {
        consumer.sawPublication = false;
        consumer.sawRelated = false;
        return reader.readBuffer(bytes.data(), bytes.size(), &consumer, false);
    };
    return read(original) && consumer.calls == 1u && consumer.valid
        && read(mutated) && consumer.calls == 1u && consumer.valid
        && read(original) && consumer.calls == 2u && consumer.valid;
}
