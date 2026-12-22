// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DRW_DWG_PHYSICAL_SOURCE_H
#define DRW_DWG_PHYSICAL_SOURCE_H

#include <cstdint>

//! An identity-only observation of a bounded physical DWG source profile.
//! Schema 1, kind 1 observes the selected AC1024 LTYPE_CONTROL and its
//! immediately following, object-map-bound LTYPE. Neither numeric identity
//! implies a semantic slot name, graph closure, or output authorization.
//! For this schema/kind, offset and relatedOffset are byte offsets in the
//! decoded AcDbObjects section (offsetSpace == 2 (DRW_DwgFrameOffsetSpace::DecodedBuffer)); ordinal is
//! the control's zero-based source object-map ordinal. relatedHandle and
//! relatedOffset identify the adjacent LTYPE frame, not a named slot.
struct DRW_DwgPhysicalSourceEvidence {
  std::uint16_t schema{0u};
  std::uint16_t kind{0u};
  std::uint16_t version{0u};
  std::uint32_t handle{0u};
  std::uint32_t offset{0u};
  std::uint64_t ordinal{0u};
  std::uint8_t offsetSpace{0u};
  std::uint32_t relatedHandle{0u};
  std::uint32_t relatedOffset{0u};
  std::uint32_t reserved[4]{};
};
constexpr std::uint16_t DRW_DWG_PHYSICAL_SOURCE_SCHEMA_1 = 1u;
constexpr std::uint16_t DRW_DWG_PHYSICAL_SOURCE_AC1024_LTYPE_CONTROL = 1u;

//! Separate opt-in facet; existing DRW_Interface vtables are unchanged.
//! Only explicitly selected schema/kind pairs can be delivered. Delivery
//! follows a successful whole read and complete frame coverage; an absent
//! receipt means no proof. The callback reference is borrowed for the call.
//! Reserved fields must be zero. Clear prior state before every read attempt and
//! reject duplicate/conflicting receipts. Bind retained identities to frame
//! publications and validate them again before using the evidence. Observer
//! exceptions are isolated and this interface grants no output authority.
class DRW_DwgPhysicalSourceEvidenceHandler {
public:
  virtual ~DRW_DwgPhysicalSourceEvidenceHandler() = default;
  virtual bool selectDwgPhysicalSourceEvidence(std::uint16_t, std::uint16_t) const {
    return false;
  }
  virtual void addDwgPhysicalSourceEvidence(const DRW_DwgPhysicalSourceEvidence&) {}
};

#endif
