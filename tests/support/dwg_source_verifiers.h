// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_TEST_DWG_SOURCE_VERIFIERS_H
#define LIBDXFRW_TEST_DWG_SOURCE_VERIFIERS_H

#include "drw_entities.h"
#include "drw_objects.h"

namespace dwgEvidenceTests {

enum class Ac1024BlockNameProfile {
    Unmatched,
    UnterminatedNoTail,
    TerminatedSixZeroTail
};

bool matchesAc1024PlanarDwgSourceExact(
    const DRW_Line &line, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
Ac1024BlockNameProfile inspectAc1024DwgSourceName(
    const DRW_Block_Record &record, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1024DwgObservedRecord(
    const DRW_Block_Record &record, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1024LayerControlFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1024LayerControlWithoutDictionaryFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1015RawNoEed(const DRW_PlotSettings &settings,
                           const DRW_UnsupportedObject &raw) noexcept;
bool matchesAc1024DwgFrame(
    const DRW_Dictionary &dictionary, const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication,
    const DRW_DwgDictionaryMembership &membership) noexcept;
bool matchesAc1024EmptyDwgFrameExact(
    const DRW_Dictionary &dictionary, const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication,
    const DRW_DwgDictionaryMembership &membership) noexcept;
bool matchesAc1024EmptyDwgFrame(
    const DRW_XRecord &record, const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1024EmptyDwgFrame(
    const DRW_SortEntsTable &table, const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication,
    const DRW_DwgSortEntsMembership &membership) noexcept;

} // namespace dwgEvidenceTests

class DRW_DwgBlockRecordTestAccess {
public:
    static bool parse(DRW_Block_Record &record,
                      const std::vector<std::uint8_t> &bytes,
                      std::uint32_t handleBits);
    static bool sameFrameLayout(const DRW_Block_Record &left,
                                const DRW_Block_Record &right) noexcept;
    static void changeBlockHandle(DRW_Block_Record &record);
    static void changeEndHandle(DRW_Block_Record &record);
    static void changeEntityHandle(DRW_Block_Record &record);
    static std::uint32_t block(const DRW_Block_Record &record);
    static std::uint32_t end(const DRW_Block_Record &record);
    static std::uint32_t entity(const DRW_Block_Record &record);
    static std::uint32_t firstEntity(const DRW_Block_Record &record);
    static std::uint32_t lastEntity(const DRW_Block_Record &record);
    static const std::vector<std::uint32_t> &entities(
        const DRW_Block_Record &record);
    static const std::vector<DRW_DwgSubrecordRange> &handleSpans(
        const DRW_Block_Record &record);
};

#endif
