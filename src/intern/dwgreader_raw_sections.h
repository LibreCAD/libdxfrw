// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_READER_RAW_SECTIONS_H
#define DWG_READER_RAW_SECTIONS_H

#include "../drw_objects.h"
#include "../drw_datastorage.h"
#include "dwgutil.h"
#include "dwgsafety.h"
#include "drw_dbg.h"
#include <algorithm>
#include <limits>
#include <unordered_map>

namespace dwgReaderDetail {

// Both page formats publish the same bounded section records. Only the
// physical page decoding differs between the two readers.
template <typename ReadBytes, typename ReadSummary>
bool captureRawSections(
    DRW::Version version, const std::unordered_map<int, dwgSectionInfo>& sections,
    const std::vector<dwgSectionInfo>& unknownSections, ReadBytes readBytes,
    ReadSummary readSummary, bool detailedDiagnostics,
    std::vector<DRW_RawDwgSection>& rawOutput,
    std::vector<DRW_DataStorageSection>& storageOutput) {
    std::vector<DRW_RawDwgSection> raw;
    std::vector<DRW_DataStorageSection> storage;
    const auto captureSection = [&](const dwgSectionInfo& si,
                                    const char* fallbackName,
                                    bool parseDataStorage) {
        if (si.size > dwgSafety::MaxBufferSize
            || si.size > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
            return false;
        DRW_RawDwgSection section;
        section.m_name = si.name.empty() && fallbackName ? fallbackName : si.name;
        if (section.m_name.empty()) return false;
        section.m_version = version;
        section.m_encoding = si.compressed;
        section.m_encrypted = si.encrypted;
        section.m_maxSize = si.maxSize;
        if (si.size && (!DRW::resize(section.m_data, static_cast<int>(si.size))
                        || !readBytes(si, section.m_data)))
            return false;

        if (parseDataStorage) {
            // An empty prototype has no header or records to index.
            DRW_DataStorageSection typed;
            if (section.m_data.empty()) {
                typed.m_version = version;
                typed.sectionByteLength = 0;
            } else {
                typed = DRW_parseDataStorage(section.m_data, version);
            }
            typed.m_name = section.m_name;
            typed.m_version = version;
            // Never publish a partial index with dangling owner links.
            if (typed.parseFailed || !typed.structurallyValid || !typed.replayAllowed) {
                if (detailedDiagnostics) {
                    DRW_DBG("DataStorage section rejected: ");
                    DRW_DBG(section.m_name);
                    DRW_DBG(" parseFailed="); DRW_DBG(static_cast<int>(typed.parseFailed));
                    DRW_DBG(" structurallyValid="); DRW_DBG(static_cast<int>(typed.structurallyValid));
                    DRW_DBG(" replayAllowed="); DRW_DBG(static_cast<int>(typed.replayAllowed));
                    DRW_DBG(" diagnostics=");
                    DRW_DBG(static_cast<unsigned long>(typed.diagnostics.size()));
                    const auto count = std::min<std::size_t>(typed.diagnostics.size(), 4u);
                    for (std::size_t i = 0; i < count; ++i) {
                        const auto& diagnostic = typed.diagnostics[i];
                        DRW_DBG(" "); DRW_DBG(diagnostic.code);
                        if (diagnostic.hasOffset) {
                            DRW_DBG("@");
                            DRW_DBG(static_cast<unsigned long long>(diagnostic.offset));
                        }
                    }
                    DRW_DBG("\n");
                }
                return false;
            }
            if (detailedDiagnostics) {
                for (const auto& diagnostic : typed.diagnostics) {
                    if (diagnostic.code != "datastorage-ac1027-schema-table-role-compatibility")
                        continue;
                    DRW_DBG("DataStorage alternate AC1027 schema-table profile accepted: schemas=");
                    DRW_DBG(static_cast<unsigned long>(typed.schemas.size()));
                    DRW_DBG(" unknown-properties=");
                    DRW_DBG(static_cast<unsigned long>(typed.schemaUnknownProperties.size()));
                    DRW_DBG("\n");
                    break;
                }
            }
            storage.push_back(std::move(typed));
        }
        populateVbaProjectSectionView(section);
        if (section.m_name == "AcDb:VBAProject" && !section.m_hasVbaProjectView)
            return false;
        raw.push_back(std::move(section));
        return true;
    };
    const auto capture = [&](secEnum::DWGSection kind, const char* name, bool parseStorage) {
        const auto it = sections.find(kind);
        return it == sections.end() || it->second.Id < 0
            || captureSection(it->second, name, parseStorage);
    };
    const auto summary = sections.find(secEnum::SUMARYINFO);
    if (summary != sections.end() && summary->second.Id >= 0
        && summary->second.encrypted == 0 && summary->second.size != 0) {
        DRW_RawDwgSection section;
        // Optional metadata has no object-graph links.
        if (readSummary(section)) raw.push_back(std::move(section));
        else DRW_DBG("Warning: unable to capture optional SummaryInfo section\n");
    }
    // FileDepList commonly carries descriptor value 2 (ODA section 17).
    // Preserve that value with the decoded bytes; value 1 denotes encryption.
    const auto dependencies = sections.find(secEnum::FILEDEP);
    if (dependencies != sections.end() && dependencies->second.Id >= 0
        && (dependencies->second.encrypted == 0 || dependencies->second.encrypted == 2)
        && !captureSection(dependencies->second, "AcDb:FileDepList", false))
        DRW_DBG("Warning: unable to capture optional FileDepList section\n");
    if (!capture(secEnum::PROTOTYPE, "AcDb:AcDsPrototype_1b", true)
        || !capture(secEnum::VBAPROY, "AcDb:VBAProject", false))
        return false;
    for (const auto& section : unknownSections)
        if (!captureSection(section, nullptr, false)) return false;
    rawOutput = std::move(raw);
    storageOutput = std::move(storage);
    return true;
}

} // namespace dwgReaderDetail
#endif
