// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DX_PARTIAL_DWG_INTEGRITY_H
#define DX_PARTIAL_DWG_INTEGRITY_H

#include "libdwgr.h"

// A bounded linetype dependency profile may tolerate its documented errors,
// but neither profile may discard an unclassified logical HEADER suffix.
inline bool partialDwgIntegrityRowAllowed(const DwgReadIntegrityObservation& row,
                                          bool boundedLinetypeSubset) noexcept {
    return row.kind != DwgIntegrityCheckKind::HeaderSectionUnclaimedData
        && row.kind != DwgIntegrityCheckKind::MInsertBlockRecordReference
        && row.kind != DwgIntegrityCheckKind::MInsertBlockRecordHandleRole
        && row.kind != DwgIntegrityCheckKind::DimensionBlockRecordHandleRole
        && row.kind != DwgIntegrityCheckKind::TextStyleReference
        && row.kind != DwgIntegrityCheckKind::LineEedAppIdReference
        && (row.severity != DwgIntegritySeverity::Error || boundedLinetypeSubset);
}

#endif
