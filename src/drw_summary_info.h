// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DRW_SUMMARY_INFO_H
#define DRW_SUMMARY_INFO_H

#include "drw_objects.h"

// The two 32-bit words used by each DWG time field.
struct DRW_DwgSummaryTime {
    std::uint32_t days = 0;
    std::uint32_t milliseconds = 0;
};

// Text fields and property pairs are UTF-8. Property order and duplicates
// are retained. Unknown footer words and trailing bytes are preserved.
struct DRW_DwgSummaryInfo {
    DRW::Version version = DRW::UNKNOWNV;
    std::string codePage;
    std::uint64_t maxPageSize = 0;
    std::string title, subject, author, keywords, comments, lastSavedBy;
    std::string revision, hyperlinkBase;
    DRW_DwgSummaryTime editingTime, created, modified;
    std::vector<std::pair<std::string, std::string>> properties;
    std::array<std::uint32_t, 2> footer{{0, 0}};
    std::vector<std::uint8_t> trailing;
private:
    // A decoded model cannot be re-encoded under another version.
    DRW::Version sourceVersion = DRW::UNKNOWNV;
    friend bool DRW_decodeDwgSummaryInfo(const DRW_RawDwgSection&,
                                         const std::string&, DRW_DwgSummaryInfo&);
    friend bool DRW_encodeDwgSummaryInfo(const DRW_DwgSummaryInfo&,
                                         DRW_RawDwgSection&);
};

// Decode only supported, unencrypted SummaryInfo sections. For AC1018,
// codePage must name an available exact mapping. Outputs stay unchanged on
// failure. The raw section API remains available for byte-exact replay.
bool DRW_decodeDwgSummaryInfo(const DRW_RawDwgSection& section,
                              const std::string& codePage,
                              DRW_DwgSummaryInfo& output);

// Encode the version and code page recorded in the model. This does not
// translate the unknown footer or trailing data across versions.
bool DRW_encodeDwgSummaryInfo(const DRW_DwgSummaryInfo& info,
                              DRW_RawDwgSection& output);

#endif
