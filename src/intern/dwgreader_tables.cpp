/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include "dwgreader.h"
#include "dwg_fixed_handles.h"
#include "dwgtemplate.h"
#include "drw_dbg.h"
#include "drw_reserve.h"
#include "drw_textcodec.h"
#include "dwgobjectframe.h"
#include "dwg_ac1024_ltype_control_wire.h"
#include "dwg_xrecord_verified_source.h"
#include "dwg_verified_line_layer_source.h"
#include "intern/dwg_table_model.h"
#include "dwgsafety.h"
#include "proxygraphicdecoder.h"
#include "dwgheadersection.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "dwgreader_detail.h"

using drw_detail::DwgTableDescriptor;
using drw_detail::RawObjectShell;
using drw_detail::kBlockTable;
using drw_detail::mapCleanUp;
using drw_detail::maxVerifiedTableCandidateCount;

namespace {

// DWG control-object layouts do not use one common count field.  The
// listed controls encode numEntries as FIELD_BS; the remaining controls
// use FIELD_BL (dwg.spec control-object definitions).
bool controlEntryCountUsesBitShort(std::int16_t objectType) {
  switch (objectType) {
  case DRW::DwgLTypeControlObjectType:
  case DRW::DwgUcsControlObjectType:
  case DRW::DwgVPortControlObjectType:
  case DRW::DwgDimStyleControlObjectType:
    return true;
  default:
    return false;
  }
}

bool controlHasPhantomEntries(std::int16_t objectType) {
  return objectType == DRW::DwgBlockControlObjectType ||
         objectType == DRW::DwgLTypeControlObjectType;
}

constexpr DwgTableDescriptor kLTypeTable{
    DRW::DwgLTypeControlObjectType, DRW::DwgLTypeObjectType, "LTYPE_CONTROL"};
constexpr DwgTableDescriptor kLayerTable{
    DRW::DwgLayerControlObjectType, DRW::DwgLayerObjectType, "LAYER_CONTROL"};
constexpr DwgTableDescriptor kStyleTable{
    DRW::DwgStyleControlObjectType, DRW::DwgStyleObjectType, "STYLE_CONTROL"};
constexpr DwgTableDescriptor kDimStyleTable{DRW::DwgDimStyleControlObjectType,
                                            DRW::DwgDimStyleObjectType,
                                            "DIMSTYLE_CONTROL"};
constexpr DwgTableDescriptor kVPortTable{
    DRW::DwgVPortControlObjectType, DRW::DwgVPortObjectType, "VPORT_CONTROL"};

constexpr DwgTableDescriptor kAppIdTable{
    DRW::DwgAppIdControlObjectType, DRW::DwgAppIdObjectType, "APPID_CONTROL"};
constexpr DwgTableDescriptor kViewTable{DRW::DwgViewControlObjectType,
                                        DRW::DwgViewObjectType, "VIEW_CONTROL"};
constexpr DwgTableDescriptor kUcsTable{DRW::DwgUcsControlObjectType,
                                       DRW::DwgUcsObjectType, "UCS_CONTROL"};

bool controlCurrentBit(const dwgBuffer &buffer, std::uint64_t &value) {
  std::uint64_t byteBits = 0;
  return dwgSafety::multiply(buffer.getPosition(), 8, byteBits) &&
         dwgSafety::add(byteBits, buffer.getBitPos(), value);
}

template <typename Value, typename Reader>
bool readControlValue(dwgBuffer &buffer, std::uint64_t endBit, Reader reader,
                      Value &value) {
  std::uint64_t currentBit = 0;
  if (!buffer.isGood() || !controlCurrentBit(buffer, currentBit) ||
      currentBit > endBit)
    return false;

  dwgBuffer probe = buffer.forkIndependent();
  const Value parsed = reader(probe);
  std::uint64_t parsedBit = 0;
  if (!probe.isGood() || !controlCurrentBit(probe, parsedBit) ||
      parsedBit > endBit)
    return false;
  buffer = probe;
  value = parsed;
  return true;
}

bool readControlBitShort(dwgBuffer &buffer, std::uint64_t endBit,
                         std::int32_t &value) {
  return readControlValue<std::int32_t>(
      buffer, endBit,
      [](dwgBuffer &probe) {
        return static_cast<std::int32_t>(probe.getBitShort());
      },
      value);
}

bool readControlBitLong(dwgBuffer &buffer, std::uint64_t endBit,
                        std::int32_t &value) {
  return readControlValue<std::int32_t>(
      buffer, endBit,
      [](dwgBuffer &probe) {
        return static_cast<std::int32_t>(probe.getBitLong());
      },
      value);
}

bool readControlRawChar(dwgBuffer &buffer, std::uint64_t endBit,
                        std::uint8_t &value) {
  return readControlValue<std::uint8_t>(
      buffer, endBit, [](dwgBuffer &probe) { return probe.getRawChar8(); },
      value);
}

bool readControlBit(dwgBuffer &buffer, std::uint64_t endBit, bool &value) {
  return readControlValue<bool>(
      buffer, endBit, [](dwgBuffer &probe) { return probe.getBit() != 0; },
      value);
}

bool readUcsControlCount(dwgBuffer &buffer, DRW::Version version,
                         std::uint64_t dataEnd, std::int32_t &count) {
  dwgBuffer tagProbe = buffer.forkIndependent();
  const std::uint8_t tag = tagProbe.get2Bits();
  if (!tagProbe.isGood())
    return false;
  // Compact BS and BL spellings are byte-identical. A tag-0 BS can
  // decode the low word of a BL without revealing the width.
  if (tag == 1u || tag == 2u)
    return readControlBitLong(buffer, dataEnd, count);

  // ODA §20.4.61 and the producer count-256 frame use a BL count.
  // Older writers used BS. Choose an extended form only when exactly
  // one candidate ends at the bound declared ahead of the handle stream.
  const auto matchesBoundary = [&](dwgBuffer probe) {
    std::uint64_t end = 0;
    if (!controlCurrentBit(probe, end) || end > dataEnd)
      return false;
    if (version <= DRW::AC1018)
      return end == dataEnd;
    if (end == dataEnd || (end + 1u != dataEnd
        && (version < DRW::AC1024
            || ((end + 8u) & ~std::uint64_t{7}) + 24u != dataEnd)))
      return false;
    // With no strings, the count is followed by an absent flag. The
    // prior R2010+ writer can also have the aligned zero footer.
    for (; end < dataEnd; ++end)
      if (probe.getBit() != 0 || !probe.isGood())
        return false;
    return true;
  };
  dwgBuffer bitLong = buffer.forkIndependent();
  dwgBuffer legacyShort = buffer.forkIndependent();
  std::int32_t longCount = 0, shortCount = 0;
  const bool validLong = tag == 0u && readControlBitLong(bitLong, dataEnd, longCount)
      && longCount >= 0 && matchesBoundary(bitLong);
  const bool validShort = readControlBitShort(legacyShort, dataEnd, shortCount)
      && shortCount >= 256 && matchesBoundary(legacyShort);
  if (validLong == validShort)
    return false;
  buffer = validLong ? bitLong : legacyShort;
  count = validLong ? longCount : shortCount;
  return true;
}

} // namespace

/*********** objects ************************/
/**
 * Reads all the object referenced in the object map section of the DWG file
 * (using their object file offsets)
 */
bool dwgReader::readDwgTables(DRW_Header &hdr, dwgBuffer *dbuf,
                              DwgIntegrityAddressSpace offsetSpace) {
  DRW_DBG("\ndwgReader::readDwgTables start\n");
  m_mlinePreviewTablesBacking = nullptr;
  m_mlinePreviewTablesSize = 0u;
  m_mlinePreviewLtypeChecks = 0u;
  m_mlinePreviewLtypeSourceBytes = 0u;
  m_mlinePreviewLtypeSources.clear();
  m_mlinePreviewLtypeControl = {};
  m_dwgStyleEedSourceReferences.clear();
  m_verifiedTableCacheSources.clear();
  m_verifiedTableCacheSourceBytes = 0u;
  m_verifiedTableCacheSourceFailed = false;
  m_ac1024LayerControlSource.reset();
  m_planarBlockControl = {};
  m_planarBlockReachability.reset();
  m_planarSources.clear();
  m_planarSourceFailed = false;
  m_ac1024AppIdSource.reset();
  m_ac1024AppIdControlSource.reset();
  m_continuousLtypeEvidence = {};
  m_continuousLtypeEvidencePresent = false;
  m_continuousLtypeEvidenceFailed = false;
  auto* continuousSink = parent && parent->iface
      ? dynamic_cast<dwg_ac1024_ltype_member_wire::LiveSink*>(parent->iface) : nullptr;
  const auto selectedContinuous = continuousSink && version == DRW::AC1024
      ? continuousSink->selectedContinuousLtype() : 0u;
  auto* mlinePreviewSink = parent && parent->iface
      ? dynamic_cast<DRW_DwgMLineStylePreviewHandler*>(parent->iface) : nullptr;
  // Detect the optional facet without querying its mutable opt-in policy:
  // wantsDwgMLineStylePreview() remains a per-MLINE query only.
  const bool captureMlinePreviewLtypes = version == DRW::AC1032
      && mlinePreviewSink != nullptr;
  bool ret = true;
  bool ret2 = true;
  objHandle oc;
  std::vector<DRW_UnsupportedObject> stagedRawControls;
  std::vector<DRW_DwgFramePublication> stagedTableFramePublications;
  std::unordered_set<std::uint32_t> stagedRawControlHandles;
  std::unordered_set<std::uint32_t> claimedTableHandles;
  struct StagedTableMapEntry {
    DwgObjectMap::node_type node;
    DwgSourceFrameId source;
    DRW_DwgFrameDisposition disposition{DRW_DwgFrameDisposition::Pending};
    DRW_DwgFrameCoverageReason reason{DRW_DwgFrameCoverageReason::None};
    std::uint32_t publicationCount{0};
    bool hasCoverage{false};
  };
  std::vector<StagedTableMapEntry> erasedObjectHandles;
  const bool hasFrameCoverage =
      m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable;
  try {
    erasedObjectHandles.reserve(ObjectMap.size());
  } catch (...) {
    return false;
  }
  const auto clearTableState = [&] {
    const auto clearMap = [](auto &table) {
      mapCleanUp(table);
      table.clear();
    };
    clearMap(ltypemap);
    clearMap(layermap);
    clearMap(stylemap);
    clearMap(dimstylemap);
    clearMap(vportmap);
    clearMap(blockRecordmap);
    clearMap(appIdmap);
    clearMap(viewmap);
    clearMap(ucsmap);
    m_layerNameOrder.clear();
    m_ltypeNameOrder.clear();
    m_deferredRawObjects.clear();
    m_deferredTableFramePublications.clear();
    m_ac1024LayerControlSource.reset();
    m_planarBlockControl = {};
    m_planarBlockReachability.reset();
    m_planarSources.clear();
    m_planarSourceFailed = false;
    m_ac1024AppIdSource.reset();
    m_ac1024AppIdControlSource.reset();
    m_danglingBlockRecords.clear();
  };
  const auto eraseObject = [&](DwgObjectMap::iterator it) {
    if (it == ObjectMap.end()) {
      ret = false;
      return;
    }

    DwgSourceFrameLease lease;
    if (!borrowDwgSourceFrame(ObjectMap, it, lease)) {
      ret = false;
      return;
    }
    // Capacity is reserved for every currently mapped handle before the
    // table phase begins, so stage the metadata before detaching the node.
    erasedObjectHandles.emplace_back();
    StagedTableMapEntry &staged = erasedObjectHandles.back();
    staged.source = lease.source;
    staged.hasCoverage = lease.hasCoverage;
    if (hasFrameCoverage) {
      const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size()) {
        erasedObjectHandles.pop_back();
        ret = false;
        return;
      }
      const DRW_DwgFrameCoverageEntry &entry =
          m_dwgSourceFrameLedger[sourceIt->second];
      staged.disposition = entry.m_disposition;
      staged.reason = entry.m_reason;
      staged.publicationCount = entry.m_publicationCount;
    }

    staged.node = ObjectMap.extract(it);

    if (hasFrameCoverage &&
        !markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Deferred,
                             DRW_DwgFrameCoverageReason::TableDeferred)) {
      ObjectMap.insert(std::move(erasedObjectHandles.back().node));
      erasedObjectHandles.pop_back();
      ret = false;
    }
  };
  const auto restoreErasedObjects = [&] {
    bool restored = true;
    for (StagedTableMapEntry &entry : erasedObjectHandles) {
      const auto inserted = ObjectMap.insert(std::move(entry.node));
      if (!inserted.inserted) {
        restored = false;
        continue;
      }
      if (!entry.hasCoverage)
        continue;
      const auto sourceIt = m_dwgSourceFrameIndexes.find(entry.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size()) {
        restored = false;
        continue;
      }
      DRW_DwgFrameCoverageEntry &sourceEntry =
          m_dwgSourceFrameLedger[sourceIt->second];
      const DwgSourceFrameId expected{
          sourceEntry.m_handle, sourceEntry.m_sourceOffset,
          sourceEntry.m_sourceMapOrdinal, sourceEntry.m_sourceOffsetSpace};
      if (!(entry.source == expected) ||
          sourceEntry.m_disposition != DRW_DwgFrameDisposition::Deferred ||
          sourceEntry.m_publicationCount != 0) {
        restored = false;
        continue;
      }
      sourceEntry.m_disposition = entry.disposition;
      sourceEntry.m_reason = entry.reason;
      sourceEntry.m_publicationCount = entry.publicationCount;
    }
    return restored;
  };

  // A reader can be retried after a malformed table phase. Do not let either
  // prior table entries or handles consumed by this failed attempt escape.
  clearTableState();
  const auto abortTablePhase = [&] {
    clearTableState();
    (void)restoreErasedObjects();
    return false;
  };
  const auto parseControl = [&](const objHandle &object,
                                const DwgTableDescriptor &descriptor,
                                DRW_ObjControl &control) {
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, object.loc)) {
      recordObjectFrameFailure(object, offsetSpace);
      return false;
    }
    dwgBuffer buffer(frame.body().data(), frame.body().size(), &decoder);
    if (buffer.getObjType(version) != descriptor.controlType ||
        !buffer.isGood())
      return false;
    buffer.resetPosition();
    if (!control.parseDwg(version, &buffer, frame.bodyBitSize()) ||
        !buffer.isGood() || control.handle != object.handle)
      return false;
    // Bounded optional source capture; it never changes parser acceptance.
    if (m_planarSourceSink && version == DRW::AC1024
        && descriptor.controlType == DRW::DwgBlockControlObjectType
        && ((frame.body().size() == m_planarBlockControl.body.size() && frame.bodyBitSize() == 46u)
            || (frame.body().size() == m_planarBlockControl.generatedBody.size() && frame.bodyBitSize() == 48u))
        && control.orderedHandleSlots.size() == 2u) {
      m_planarBlockControl.source = sourceFrameId(object);
      m_planarBlockControl.generated = frame.body().size() == m_planarBlockControl.generatedBody.size();
      if (m_planarBlockControl.generated)
        std::copy(frame.body().begin(), frame.body().end(), m_planarBlockControl.generatedBody.begin());
      else
        std::copy(frame.body().begin(), frame.body().end(), m_planarBlockControl.body.begin());
      m_planarBlockControl.model = control.orderedHandleSlots[0];
      m_planarBlockControl.paper = control.orderedHandleSlots[1];
      m_planarBlockControl.present = true;
    }
    if (version <= DRW::AC1018)
      return true;

    // Control-object handle lists use their own null/xdictionary/child
    // schema; they are not the standard object owner/reactor tail.
    return true;
  };
  const auto parseRawControl = [&](const objHandle &object,
                                   std::int16_t expectedType,
                                   DRW_ObjControl &control) {
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, object.loc)) {
      recordObjectFrameFailure(object, offsetSpace);
      return false;
    }
    dwgBuffer buffer(frame.body().data(), frame.body().size(), &decoder);
    if (buffer.getObjType(version) != expectedType || !buffer.isGood())
      return false;
    buffer.resetPosition();
    if (!control.parseDwg(version, &buffer, frame.bodyBitSize()) ||
        !buffer.isGood() || control.handle != object.handle)
      return false;
    if (version <= DRW::AC1018)
      return true;

    // Control-object handle lists use their own null/xdictionary/child
    // schema; they are not the standard object owner/reactor tail.
    return true;
  };
  std::vector<std::uint32_t> absentBlockRecords;
  const std::unordered_set<std::uint32_t> controlObjectHandles{
      hdr.linetypeCtrl, hdr.layerCtrl, hdr.styleCtrl, hdr.dimstyleCtrl,
      hdr.vportCtrl, hdr.blockCtrl, hdr.appidCtrl, hdr.viewCtrl, hdr.ucsCtrl,
      hdr.vpEntHeaderCtrl};
  const auto claimControlHandles = [&](const DRW_ObjControl &control,
                                       bool skipAbsent = false) {
    for (const std::uint32_t handle : control.handlesList) {
      if (!claimedTableHandles.insert(handle).second)
        return false;
      if (ObjectMap.find(handle) != ObjectMap.end())
        continue;
      if (!skipAbsent) {
        DRW_DBG("WARNING: control handle not found ");
        DRW_DBGH(handle);
        DRW_DBG("\\n");
        return false;
      }
      if (controlObjectHandles.find(handle) != controlObjectHandles.end()) {
        DRW_DBG("WARNING: block control handle names an already consumed control ");
        DRW_DBGH(handle);
        DRW_DBG("\\n");
        return false;
      }
      if (std::find(control.phantomHandles.cbegin(),
                    control.phantomHandles.cend(), handle) !=
          control.phantomHandles.cend()) {
        DRW_DBG("WARNING: block control lacks a model or paper-space record ");
        DRW_DBGH(handle);
        DRW_DBG("\\n");
        return false;
      }
      try {
        absentBlockRecords.push_back(handle);
      } catch (...) {
        return false;
      }
      recordDanglingControlHandle(control.handle, handle);
    }
    return true;
  };
  const auto recordSoftOwnedControlMemberRoles = [&](const objHandle &source,
                                                     const DwgTableDescriptor &descriptor,
                                                     const DRW_ObjControl &control) {
    // ODA §§20.4.53, 20.4.55, 20.4.59, 20.4.61, 20.4.65 and 20.4.67.
    // Preserve the tolerant table callback and report the first unmatched
    // role so strict output cannot infer ownership from a decoded ID alone.
    for (std::size_t index = 0; index < control.orderedHandleSlots.size(); ++index) {
      const auto member = control.orderedHandleSlots[index];
      const auto role = control.orderedHandleRoles[index];
      if (member == DRW::NoHandle || role == DRW::DwgSoftOwnership)
        continue;
      recordIntegrityDiagnostic(
          DwgIntegritySeverity::Error, offsetSpace,
          DwgIntegrityPhase::SectionParser,
          DwgIntegrityCheckKind::TableControlHandleRole, secEnum::OBJECTS, -1,
          descriptor.controlReceiptName, 0u, false, source.loc, true, member,
          true, DRW::DwgSoftOwnership, role, true);
      break;
    }
  };
  const auto stageControlReceipt = [&](const objHandle &object,
                                       const DwgTableDescriptor &descriptor,
                                       const DRW_ObjControl &control) {
    const auto sourceIt =
        std::find_if(erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
                     [&object](const auto &erased) {
                       return erased.source.handle == object.handle;
                     });
    if (sourceIt == erasedObjectHandles.crend())
      return false;

    try {
      DRW_DwgFramePublication publication;
      publication.m_version = version;
      publication.m_handle = sourceIt->source.handle;
      publication.m_sourceOffset = sourceIt->source.offset;
      publication.m_sourceMapOrdinal = sourceIt->source.ordinal;
      publication.m_sourceOffsetSpace = sourceIt->source.offsetSpace;
      publication.m_hasSourceLocation = true;
      publication.m_encodedType = descriptor.controlType;
      publication.m_resolvedType = descriptor.controlType;
      publication.m_isEntity = false;
      publication.m_recordName = descriptor.controlReceiptName;
      publication.m_xDictHandle = control.xDictHandle;
      publication.m_xDictFlag = control.extensionDictionaryFlag();
      if (version == DRW::AC1021
          && descriptor.controlType == DRW::DwgBlockControlObjectType) {
        publication.m_numReactors = control.reactorCount();
        publication.m_reactorHandles = control.reactorHandles;
      }
      publication.setCommonLinkEvidence(
          DRW_DwgCommonLinkEvidence::NotApplicable);
      if (descriptor.controlType == DRW::DwgLTypeControlObjectType) {
        // LTYPE strict membership needs to distinguish declared null slots
        // from a genuinely complete compact member list.
        publication.m_controlHandles = control.orderedHandleSlots;
      } else {
        publication.m_controlHandles.assign(control.handlesList.cbegin(),
                                            control.handlesList.cend());
      }
      publication.m_carrier = DRW_DwgFramePublication::Carrier::Control;
      stagedTableFramePublications.push_back(std::move(publication));
      // Capture only for a consumer that explicitly opts in. This is an
      // advisory CRC-checked source body; any capture failure leaves the
      // existing table read unchanged and provides no proof.
      if (version == DRW::AC1024
          && descriptor.controlType == DRW::DwgLayerControlObjectType
          && (control.extensionDictionaryFlag() == 0u
              || (control.extensionDictionaryFlag() == 1u && control.xDictHandle == 0u))
          && parent != nullptr && parent->iface != nullptr
          && dynamic_cast<DRW_DwgAc1024LayerControlSourceHandler *>(parent->iface)) {
        try {
          constexpr std::size_t maxSourceBytes = 4096u;
          dwgBuffer probe = dbuf->forkIndependent();
          DwgObjectFrame frame;
          if (sourceIt->source.offset == object.loc
              && frame.readAt(probe, version, object.loc)
              && !frame.body().empty() && frame.body().size() <= maxSourceBytes) {
            DRW_DwgAc1024LayerControlSource candidate;
            candidate.m_sourceOffset = sourceIt->source.offset;
            candidate.m_sourceMapOrdinal = sourceIt->source.ordinal;
            candidate.m_sourceOffsetSpace = sourceIt->source.offsetSpace;
            candidate.m_raw.m_version = version;
            candidate.m_raw.m_objectType = descriptor.controlType;
            candidate.m_raw.m_handle = object.handle;
            candidate.m_raw.m_xDictFlag = control.extensionDictionaryFlag();
            candidate.m_raw.m_xDictHandle = control.xDictHandle;
            candidate.m_raw.m_bodyBitSize = frame.bodyBitSize();
            candidate.m_raw.m_objectOffset = object.loc;
            candidate.m_raw.m_objectSize = static_cast<std::uint32_t>(frame.body().size());
            candidate.m_raw.m_rawBytes = std::move(frame.body());
            m_ac1024LayerControlSource = std::move(candidate);
          }
        } catch (...) {
          m_ac1024LayerControlSource.reset();
        }
      }
      if (version == DRW::AC1024
          && descriptor.controlType == DRW::DwgAppIdControlObjectType
          && parent != nullptr && parent->iface != nullptr) {
        auto *sink = dynamic_cast<DRW_DwgAc1024AppIdSourceHandler *>(
            parent->iface);
        if (sink != nullptr
            && sink->wantsDwgAc1024AppIdControlSource(object.handle)) {
          try {
            constexpr std::size_t maxSourceBytes = 4096u;
            dwgBuffer probe = dbuf->forkIndependent();
            DwgObjectFrame frame;
            if (sourceIt->source.offset == object.loc
                && frame.readAt(probe, version, object.loc)
                && !frame.body().empty()
                && frame.body().size() <= maxSourceBytes) {
              DRW_DwgAc1024AppIdControlSource candidate;
              candidate.m_sourceOffset = sourceIt->source.offset;
              candidate.m_sourceMapOrdinal = sourceIt->source.ordinal;
              candidate.m_sourceOffsetSpace = sourceIt->source.offsetSpace;
              candidate.m_raw.m_version = version;
              candidate.m_raw.m_objectType = descriptor.controlType;
              candidate.m_raw.m_handle = object.handle;
              candidate.m_raw.m_recordName = "APPID_CONTROL";
              candidate.m_raw.m_xDictFlag = control.extensionDictionaryFlag();
              candidate.m_raw.m_xDictHandle = control.xDictHandle;
              candidate.m_raw.m_bodyBitSize = frame.bodyBitSize();
              candidate.m_raw.m_objectOffset = object.loc;
              candidate.m_raw.m_objectSize =
                  static_cast<std::uint32_t>(frame.body().size());
              candidate.m_raw.m_rawBytes = std::move(frame.body());
              m_ac1024AppIdControlSource = std::move(candidate);
            }
          } catch (...) {
            m_ac1024AppIdControlSource.reset();
          }
        }
      }
      const auto* tableSink = m_verifiedTableCandidateSink;
      const bool ac1024LtypeSelected = version == DRW::AC1024 && tableSink
          && descriptor.controlType == DRW::DwgLTypeControlObjectType
          && tableSink->wantsVerifiedAc1024LTypeControl()
          && tableSink->wantsVerifiedTableCandidate(object.handle);
      const auto verifyAc1024LtypeControl = [&](dwg_ac1024_ltype_control_wire::Proof& proof) {
        const auto& source = sourceIt->source;
        const std::array<std::uint32_t, 3> slots{{DRW::DwgLtypeContinuousHandle,
            DRW::DwgLtypeByLayerHandle, DRW::DwgLtypeByBlockHandle}};
        if (version != DRW::AC1024 || source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || source.offset != object.loc
            || object.handle != DRW::DwgLtypeControlHandle || control.handle != object.handle
            || control.reactorCount() != 0 || control.extensionDictionaryFlag() != 0u
            || control.xDictHandle != DRW::NoHandle || control.orderedHandleSlots.size() != slots.size()
            || !std::equal(control.orderedHandleSlots.begin(), control.orderedHandleSlots.end(), slots.begin())
            || !dwg_ac1024_ltype_control_wire::inspect(*dbuf, version, object.loc, proof)) return false;
        const auto following = ObjectMap.find(DRW::DwgLtypeByBlockHandle);
        return following != ObjectMap.end() && following->second.loc == proof.nextOffset;
      };
      if (version == DRW::AC1024 && descriptor.controlType == DRW::DwgLTypeControlObjectType
          && parent && parent->iface) {
        auto* sink = dynamic_cast<DRW_DwgPhysicalSourceEvidenceHandler*>(parent->iface);
        if (sink) {
          try {
            if (sink->selectDwgPhysicalSourceEvidence(DRW_DWG_PHYSICAL_SOURCE_SCHEMA_1,
                    DRW_DWG_PHYSICAL_SOURCE_AC1024_LTYPE_CONTROL)) {
              m_physicalSourceSink = sink;
              dwg_ac1024_ltype_control_wire::Proof proof;
              if (m_physicalSourceFailed || m_physicalSourceEvidence
                  || !verifyAc1024LtypeControl(proof)) {
                m_physicalSourceEvidence.reset();
                m_physicalSourceFailed = true;
              } else {
                const auto& source = sourceIt->source;
                m_physicalSourceEvidence = DRW_DwgPhysicalSourceEvidence{
                    DRW_DWG_PHYSICAL_SOURCE_SCHEMA_1, DRW_DWG_PHYSICAL_SOURCE_AC1024_LTYPE_CONTROL,
                    static_cast<std::uint16_t>(version), object.handle, source.offset,
                    source.ordinal, static_cast<std::uint8_t>(source.offsetSpace), DRW::DwgLtypeByBlockHandle, static_cast<std::uint32_t>(proof.nextOffset)};
              }
            }
          } catch (...) {
            m_physicalSourceEvidence.reset();
            m_physicalSourceFailed = true;
          }
        }
      }
      const bool legacyControlSelected = (version == DRW::AC1012 || version == DRW::AC1014)
          && tableSink && tableSink->wantsVerifiedTableCandidate(object.handle)
          && ((descriptor.controlType == DRW::DwgLTypeControlObjectType
               && tableSink->wantsVerifiedLegacyLTypeResource())
              || (descriptor.controlType == DRW::DwgStyleControlObjectType
                  && tableSink->wantsVerifiedLegacyStyleResource()));
      if ((version == DRW::AC1018 || legacyControlSelected || ac1024LtypeSelected) &&
          (descriptor.controlType == DRW::DwgLTypeControlObjectType ||
           descriptor.controlType == DRW::DwgStyleControlObjectType)) {
        try {
          constexpr std::size_t maxBody = 4096u;
          const auto& source = sourceIt->source;
          const bool duplicate = std::any_of(m_verifiedTableCandidates.cbegin(),
              m_verifiedTableCandidates.cend(), [&](const VerifiedTableCandidatePending& p) {
                return p.handle == object.handle || p.ordinal == source.ordinal
                    || (p.space == source.offsetSpace && p.offset == source.offset);
              });
          dwgBuffer probe = dbuf->forkIndependent();
          DwgObjectFrame frame;
          dwg_ac1024_ltype_control_wire::Proof ac1024Proof;
          bool frameValid = false;
          if (ac1024LtypeSelected) {
            frameValid = verifyAc1024LtypeControl(ac1024Proof);
          } else {
            frameValid = frame.readAt(probe, version, object.loc);
          }
          if (ac1024LtypeSelected && frameValid)
            frame = std::move(ac1024Proof.control);
          if (m_verifiedTableCandidateFailed || duplicate
              || m_verifiedTableCandidates.size() >= maxVerifiedTableCandidateCount
              || m_verifiedTableCandidateBytes > maxBody
              || !frameValid
              || frame.body().size() > maxBody
              || (legacyControlSelected && frame.body().size() > maxBody - m_verifiedTableCandidateBytes)) {
            m_verifiedTableCandidates.clear();
            m_verifiedTableCandidateBytes = 0u;
            m_verifiedTableCandidateFailed = true;
          } else {
            try {
              VerifiedTableCandidatePending pending;
              pending.kind = descriptor.controlType == DRW::DwgLTypeControlObjectType
                  ? DwgVerifiedTableCandidateKind::LTypeControl
                  : DwgVerifiedTableCandidateKind::StyleControl;
              pending.version = version;
              pending.classNumber = static_cast<std::uint16_t>(descriptor.controlType);
              pending.handle = object.handle;
              pending.offset = source.offset;
              pending.ordinal = source.ordinal;
              pending.space = source.offsetSpace;
              pending.frame = std::move(frame);
              m_verifiedTableCandidates.push_back(std::move(pending));
              m_verifiedTableCandidateBytes += m_verifiedTableCandidates.back().frame.body().size();
            } catch (...) {
              m_verifiedTableCandidates.clear();
              m_verifiedTableCandidateBytes = 0u;
              m_verifiedTableCandidateFailed = true;
            }
          }
        } catch (...) {
          if (!ac1024LtypeSelected) throw;
          // This AC1024 source observation is optional; never fail the
          // ordinary TABLES import because its advisory capture failed.
          m_verifiedTableCandidates.clear();
          m_verifiedTableCandidateBytes = 0u;
          m_verifiedTableCandidateFailed = true;
        }
      }
    } catch (...) {
      return false;
    }
    return true;
  };
  std::vector<std::uint32_t> verifiedLtypeRows;
  const auto parseTableRecord = [&](const objHandle &object,
                                    const DwgTableDescriptor &descriptor,
                                    auto &record) {
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, object.loc)) {
      recordObjectFrameFailure(object, offsetSpace);
      return false;
    }
    dwgBuffer typeBuffer(frame.body().data(), frame.body().size(), &decoder);
    if (typeBuffer.getObjType(version) != descriptor.recordType ||
        !typeBuffer.isGood()) {
      return false;
    }
    dwgBuffer buffer(frame.body().data(), frame.body().size(), &decoder);
    if (!record->parseDwg(version, &buffer, frame.bodyBitSize()) ||
        !buffer.isGood() || record->handle != object.handle)
      return false;
    // Optional AC1032 preview identity: retain the exact CRC-validated
    // frame bytes seen during table admission. A capture failure merely
    // leaves this preview unavailable and never changes the table read.
    if (captureMlinePreviewLtypes && descriptor.recordType == DRW::DwgLTypeObjectType) {
      constexpr std::size_t kMaxLtypeFrame = 16384u + 16u;
      constexpr std::size_t kMaxLtypeSources = 512u;
      constexpr std::size_t kMaxLtypeSourceBytes = 2u * 1024u * 1024u;
      try {
        const auto* backing = dbuf->backingMemoryIdentity();
        const auto end = dbuf->getPosition();
        if (backing && end >= object.loc && end <= dbuf->size()
            && end - object.loc <= kMaxLtypeFrame
            && m_mlinePreviewLtypeSources.size() < kMaxLtypeSources
            && m_mlinePreviewLtypeSourceBytes <= kMaxLtypeSourceBytes
            && end - object.loc <= kMaxLtypeSourceBytes - m_mlinePreviewLtypeSourceBytes) {
          const auto* begin = backing + object.loc;
          std::vector<std::uint8_t> bytes(begin, begin + (end - object.loc));
          if (m_mlinePreviewLtypeSources.emplace(object.handle, std::move(bytes)).second)
            m_mlinePreviewLtypeSourceBytes += static_cast<std::size_t>(end - object.loc);
        }
      } catch (...) {
        m_mlinePreviewLtypeSources.clear();
        m_mlinePreviewLtypeControl = {};
        m_mlinePreviewLtypeSourceBytes = 0u;
      }
    }
    const char *backlinkSection = nullptr;
    std::uint32_t expectedControl = DRW::NoHandle;
    bool resolveRelativeBacklink = false;
    if (version == DRW::AC1021 || version == DRW::AC1024) {
      switch (descriptor.recordType) {
      case DRW::DwgLayerObjectType:
        if (version == DRW::AC1024) {
          backlinkSection = "LAYER";
          expectedControl = hdr.layerCtrl;
          resolveRelativeBacklink = true;
        }
        break;
      case DRW::DwgAppIdObjectType:
        if (version == DRW::AC1024) {
          backlinkSection = "APPID";
          expectedControl = hdr.appidCtrl;
          resolveRelativeBacklink = true;
        }
        break;
      case DRW::DwgStyleObjectType:
        if (version == DRW::AC1024) {
          backlinkSection = "STYLE";
          expectedControl = hdr.styleCtrl;
          resolveRelativeBacklink = true;
        }
        break;
      case DRW::DwgDimStyleObjectType:
        if (version == DRW::AC1024) {
          backlinkSection = "DIMSTYLE";
          expectedControl = hdr.dimstyleCtrl;
          resolveRelativeBacklink = true;
        }
        break;
      case DRW::DwgViewObjectType:
        backlinkSection = "VIEW";
        expectedControl = hdr.viewCtrl;
        break;
      case DRW::DwgUcsObjectType:
        backlinkSection = "UCS";
        expectedControl = hdr.ucsCtrl;
        break;
      default:
        break;
      }
    }
    if (backlinkSection != nullptr) {
      // ODA §§20.1, 20.4.54, 20.4.56, 20.4.60, 20.4.62, 20.4.66 and
      // 20.4.68 place the control backlink first in the handle stream.
      // The typed record retains only the low word of the resolved identity.
      const auto handleStart = version == DRW::AC1021
          ? typeBuffer.getRawLong32() : frame.objectDataBitSize();
      if (!typeBuffer.isGood() || !typeBuffer.setPosition(handleStart >> 3u))
        return false;
      typeBuffer.setBitPos(static_cast<std::uint8_t>(handleStart & 7u));
      dwgHandle backlink;
      // Match the relative-handle policy of the typed record parser.
      if (!readDwgHandleChecked(typeBuffer, object.handle,
                                resolveRelativeBacklink, backlink))
        return false;
      if (backlink.ref64 != expectedControl) {
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Error, offsetSpace,
            DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TableControlOwnerReference, secEnum::OBJECTS,
            -1, backlinkSection, 0u, false, object.loc, true,
            object.handle, true, expectedControl, backlink.ref64, true);
      }
    }
    const bool legacyLtypeSelected = (version == DRW::AC1012 || version == DRW::AC1014)
        && m_verifiedTableCandidateSink != nullptr
        && m_verifiedTableCandidateSink->wantsVerifiedLegacyLTypeResource()
        && m_verifiedTableCandidateSink->wantsVerifiedTableCandidate(object.handle);
    if (descriptor.recordType == DRW::DwgLTypeObjectType
        && ((version == DRW::AC1018
             && std::find(verifiedLtypeRows.cbegin(), verifiedLtypeRows.cend(), object.handle)
                 != verifiedLtypeRows.cend()) || legacyLtypeSelected)) {
      const auto sourceIt = std::find_if(erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
          [&object](const auto& e) { return e.source.handle == object.handle; });
      auto* ltype = dynamic_cast<DRW_LType*>(record.get());
      DwgObjectFrame candidateFrame;dwgBuffer candidateBuffer=dbuf->forkIndependent();
      const bool duplicate = legacyLtypeSelected && std::any_of(
          m_verifiedTableCandidates.cbegin(), m_verifiedTableCandidates.cend(),
          [&object](const VerifiedTableCandidatePending& pending) { return pending.handle == object.handle; });
      const bool boundedLegacyModel = !legacyLtypeSelected || (ltype && ltype->name.size() <= 256u
          && ltype->desc.size() <= 256u && ltype->path.empty() && ltype->segments.empty()
          && ltype->shapeHandles.empty() && ltype->synchronizedLengthCount() == 0u
          && ltype->retainedSegmentTextCount() == 0u && ltype->extData.empty() && ltype->appData.empty()
          && ltype->pendingAppIdResolutions.empty() && ltype->pendingLayerRefResolutions.empty());
      if (sourceIt == erasedObjectHandles.crend() || !ltype || duplicate || !boundedLegacyModel
          || !candidateFrame.readAt(candidateBuffer, version, object.loc)
          || candidateFrame.body().size() > 4096u || m_verifiedTableCandidates.size() >= maxVerifiedTableCandidateCount
          || (legacyLtypeSelected && (m_verifiedTableCandidateFailed || m_verifiedTableCandidateBytes > 4096u
              || candidateFrame.body().size() > 4096u - m_verifiedTableCandidateBytes))) {
        m_verifiedTableCandidates.clear();m_verifiedTableCandidateBytes=0u;m_verifiedTableCandidateFailed=true;
      } else {
        try {
          VerifiedTableCandidatePending pending;pending.kind=DwgVerifiedTableCandidateKind::LTypeRecord;
          pending.version=version;pending.classNumber=static_cast<std::uint16_t>(descriptor.recordType);
          pending.handle=object.handle;pending.offset=sourceIt->source.offset;
          pending.ordinal=sourceIt->source.ordinal;pending.space=sourceIt->source.offsetSpace;
          pending.frame=std::move(candidateFrame);pending.ltypeModel=std::make_shared<DRW_LType>(*ltype);
          m_verifiedTableCandidateBytes+=pending.frame.body().size();
          m_verifiedTableCandidates.push_back(std::move(pending));
        } catch (...) {m_verifiedTableCandidates.clear();m_verifiedTableCandidateBytes=0u;m_verifiedTableCandidateFailed=true;}
      }
    }
    const bool legacyStyleSelected = (version == DRW::AC1012 || version == DRW::AC1014)
        && m_verifiedTableCandidateSink != nullptr
        && m_verifiedTableCandidateSink->wantsVerifiedLegacyStyleResource();
    if ((version == DRW::AC1018 || legacyStyleSelected)
        && descriptor.recordType == DRW::DwgStyleObjectType) {
      auto* sink = m_verifiedTableCandidateSink;
      if (sink != nullptr && sink->wantsVerifiedTableCandidate(object.handle)) {
        const auto sourceIt = std::find_if(
            erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
            [&object](const auto& erased) {
              return erased.source.handle == object.handle;
            });
        auto* style = dynamic_cast<DRW_Textstyle*>(record.get());
        constexpr std::size_t maxBody = 4096u;
        const bool duplicate = std::any_of(
            m_verifiedTableCandidates.cbegin(),
            m_verifiedTableCandidates.cend(),
            [&object](const VerifiedTableCandidatePending& pending) {
              return pending.handle == object.handle;
            });
        const bool boundedLegacyModel = !legacyStyleSelected || (style && style->name.size() <= 256u
            && style->font.size() <= 256u && style->bigFont.size() <= 256u
            && style->extData.empty() && style->appData.empty()
            && style->pendingAppIdResolutions.empty() && style->pendingLayerRefResolutions.empty());
        if (sourceIt == erasedObjectHandles.crend() || style == nullptr
            || m_verifiedTableCandidateFailed || duplicate || !boundedLegacyModel
            || m_verifiedTableCandidates.size() >= maxVerifiedTableCandidateCount
            || frame.body().size() > maxBody
            || m_verifiedTableCandidateBytes > maxBody
            || frame.body().size()
                > maxBody - m_verifiedTableCandidateBytes) {
          m_verifiedTableCandidates.clear();
          m_verifiedTableCandidateBytes = 0u;
          m_verifiedTableCandidateFailed = true;
        } else {
          try {
            VerifiedTableCandidatePending pending;
            pending.kind = DwgVerifiedTableCandidateKind::StyleRecord;
            pending.version = version;
            pending.classNumber = static_cast<std::uint16_t>(
                descriptor.recordType);
            pending.handle = object.handle;
            pending.offset = sourceIt->source.offset;
            pending.ordinal = sourceIt->source.ordinal;
            pending.space = sourceIt->source.offsetSpace;
            pending.frame = frame;
            pending.styleModel = std::make_shared<DRW_Textstyle>(*style);
            m_verifiedTableCandidateBytes += pending.frame.body().size();
            m_verifiedTableCandidates.push_back(std::move(pending));
          } catch (...) {
            m_verifiedTableCandidates.clear();
            m_verifiedTableCandidateBytes = 0u;
            m_verifiedTableCandidateFailed = true;
          }
        }
      }
    }
    if (version <= DRW::AC1018)
      return true;

    RawObjectShell links;
    dwgBuffer linkBuffer(frame.body().data(), frame.body().size(), &decoder);
    if (!links.parseDwg(version, &linkBuffer, frame.bodyBitSize()) ||
        !linkBuffer.isGood() || !links.hasDwgCommonLinkTail() ||
        links.handle != object.handle)
      return false;
    record->parentHandle = links.parentHandle;
    record->reactorHandles = links.reactorHandles;
    record->xDictHandle = links.xDictHandle;
    record->setDwgCommonObjectState(links.reactorCount(),
                                    links.extensionDictionaryFlag(),
                                    links.hasDataStorageBinaryData());
    record->setDwgCommonLinkTailValidated(true);
    if (version == DRW::AC1024 && m_planarSourceSink &&
        descriptor.recordType == DRW::DwgBlockRecordObjectType) {
      if (const auto *block = dynamic_cast<const DRW_Block_Record *>(record.get()))
        stagePlanarSource(object, frame, *block);
      else
        m_planarSourceFailed = true;
    }
    if (version == DRW::AC1024
        && descriptor.recordType == DRW::DwgAppIdObjectType
        && parent != nullptr && parent->iface != nullptr) {
      auto *sink = dynamic_cast<DRW_DwgAc1024AppIdSourceHandler *>(
          parent->iface);
      if (sink != nullptr
          && sink->wantsDwgAc1024AppIdSource(record->handle)) {
        const auto sourceIt = std::find_if(
            erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
            [&object](const auto &erased) {
              return erased.source.handle == object.handle;
            });
        try {
          constexpr std::size_t maxSourceBytes = 4096u;
          if (sourceIt != erasedObjectHandles.crend()
              && sourceIt->source.offset == object.loc
              && frame.body().size() <= maxSourceBytes) {
            DRW_DwgAc1024AppIdSource candidate;
            candidate.m_sourceOffset = sourceIt->source.offset;
            candidate.m_sourceMapOrdinal = sourceIt->source.ordinal;
            candidate.m_sourceOffsetSpace = sourceIt->source.offsetSpace;
            candidate.m_raw.m_version = version;
            candidate.m_raw.m_objectType = descriptor.recordType;
            candidate.m_raw.m_handle = record->handle;
            candidate.m_raw.m_parentHandle = record->parentHandle;
            candidate.m_raw.m_reactorHandles = record->reactorHandles;
            candidate.m_raw.m_numReactors = record->reactorCount();
            candidate.m_raw.m_xDictFlag = record->extensionDictionaryFlag();
            candidate.m_raw.m_xDictHandle = record->xDictHandle;
            candidate.m_raw.m_bodyBitSize = frame.bodyBitSize();
            candidate.m_raw.m_objectOffset = object.loc;
            candidate.m_raw.m_objectSize =
                static_cast<std::uint32_t>(frame.body().size());
            candidate.m_raw.m_recordName = "AppId";
            candidate.m_raw.m_rawBytes = frame.body();
            candidate.m_raw.setCommonLinkEvidence(
                drwDwgCommonLinkEvidenceForLinks(
                    record->hasDwgCommonLinkTail(), record->parentHandle,
                    record->reactorHandles, record->reactorCount(),
                    record->xDictHandle));
            candidate.m_raw.m_typedPayloadValidated = true;
            m_ac1024AppIdSource = std::move(candidate);
          }
        } catch (...) {
          m_ac1024AppIdSource.reset();
        }
      }
    }
    return true;
  };
  const auto addRawControl = [&](const objHandle &object,
                                 std::int16_t objectType) {
    if (object.handle == DRW::NoHandle ||
        !stagedRawControlHandles.insert(object.handle).second)
      return false;
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, object.loc)) {
      recordObjectFrameFailure(object, offsetSpace);
      return false;
    }

    dwgBuffer typeBuffer(frame.body().data(), frame.body().size(), &decoder);
    if (typeBuffer.getObjType(version) != objectType || !typeBuffer.isGood())
      return false;

    DRW_UnsupportedObject raw;
    raw.m_version = version;
    raw.m_objectType = objectType;
    raw.m_handle = object.handle;
    raw.m_bodyBitSize = frame.bodyBitSize();
    raw.m_objectOffset = object.loc;
    raw.m_objectSize = static_cast<std::uint32_t>(frame.body().size());
    raw.m_rawBytes = frame.body();
    // This legacy, validated control list has no DXF record counterpart. Tag
    // it so consumers do not confuse the structural control callback with an
    // unsupported semantic object; any referenced type-71 records are emitted
    // independently and retain their own completeness disposition.
    if (objectType == DRW_ViewportEntityHeader::kDwgControlType)
      raw.m_recordName =
          DRW_UnsupportedObject::vportEntityHeaderControlRecordName();
    stagedRawControls.push_back(std::move(raw));
    return true;
  };
  const auto insertTableRecord = [&](auto &map, auto record,
                                     const char *recordName,
                                     std::uint32_t expectedHandle,
                                     std::int16_t recordType) {
    if (record == nullptr || record->handle != expectedHandle) {
      DRW_DBG("mismatched ");
      DRW_DBG(recordName);
      DRW_DBG(" handle: ");
      DRW_DBGH(record == nullptr ? 0 : record->handle);
      DRW_DBG(" expected: ");
      DRW_DBGH(expectedHandle);
      DRW_DBG("\n");
      ret = false;
      return false;
    }
    const auto sourceIt =
        std::find_if(erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
                     [expectedHandle](const auto &erased) {
                       return erased.source.handle == expectedHandle;
                     });
    if (sourceIt == erasedObjectHandles.crend()) {
      ret = false;
      return false;
    }
    const DRW_TableEntry &tableRecord = *record;
    DRW_DwgFramePublication publication;
    publication.m_version = version;
    publication.m_handle = sourceIt->source.handle;
    publication.m_sourceOffset = sourceIt->source.offset;
    publication.m_sourceMapOrdinal = sourceIt->source.ordinal;
    publication.m_sourceOffsetSpace = sourceIt->source.offsetSpace;
    publication.m_hasSourceLocation = true;
    publication.m_encodedType = recordType;
    publication.m_resolvedType = recordType;
    publication.m_isEntity = false;
    publication.m_recordName = recordName;
    publication.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
        tableRecord.hasDwgCommonLinkTail(), tableRecord.parentHandle,
        tableRecord.reactorHandles, tableRecord.reactorCount(),
        tableRecord.xDictHandle));
    publication.m_parentHandle = tableRecord.parentHandle;
    publication.m_reactorHandles = tableRecord.reactorHandles;
    publication.m_xDictHandle = tableRecord.xDictHandle;
    publication.m_numReactors = tableRecord.reactorCount();
    publication.m_xDictFlag = tableRecord.extensionDictionaryFlag();
    publication.m_carrier = DRW_DwgFramePublication::Carrier::Typed;
    try {
      stagedTableFramePublications.push_back(std::move(publication));
    } catch (...) {
      ret = false;
      return false;
    }
    const bool inserted = map.emplace(record->handle, record.get()).second;
    if (!inserted) {
      DRW_DBG("duplicate ");
      DRW_DBG(recordName);
      DRW_DBG(" handle: ");
      DRW_DBGH(record->handle);
      DRW_DBG("\n");
      ret = false;
    } else {
      record.release();
    }
    return inserted;
  };

  // parse linetypes, start with linetype Control
  auto mit = ObjectMap.find(hdr.linetypeCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: LineType control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing LineType control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_ObjControl ltControl;
    ret2 = parseControl(oc, kLTypeTable, ltControl);
    if (ret2)
      recordLtypeControlMemberRoleError(oc, ltControl, offsetSpace);
    ret2 = ret2 && claimControlHandles(ltControl);
    if (version == DRW::AC1018 && ltControl.handlesList.size() <= 8u)
      verifiedLtypeRows.assign(ltControl.handlesList.cbegin(), ltControl.handlesList.cend());
    ret2 = ret2 && stageControlReceipt(oc, kLTypeTable, ltControl);
    // Capture only optional evidence for the selected AC1032 distinct-target
    // preview. An inability to capture or verify it never changes TABLES.
    if (ret2 && captureMlinePreviewLtypes
        && ltControl.orderedHandleSlots.size() >= 2u
        && ltControl.orderedHandleSlots.size() <= 514u
        && ltControl.orderedHandleSlots.size() == ltControl.orderedHandleRoles.size()) {
      try {
        auto probe = dbuf->forkIndependent();
        DwgObjectFrame controlFrame;
        if (probe.setPosition(oc.loc)) {
          const auto controlSize = probe.getModularShort();
          if (probe.isGood() && controlSize > 0 && controlSize <= 16384
              && controlFrame.readAt(probe, version, oc.loc)
              && probe.getPosition() >= oc.loc && probe.getPosition() <= dbuf->size()
              && probe.getPosition() - oc.loc <= 16384u + 16u) {
            dwgBuffer type(controlFrame.body().data(), controlFrame.body().size(), &decoder);
            dwgBuffer body(controlFrame.body().data(), controlFrame.body().size(), &decoder);
            DRW_ObjControl verified;
            const auto* backing = dbuf->backingMemoryIdentity();
            if (backing && type.getObjType(version) == DRW::DwgLTypeControlObjectType
                && type.isGood() && verified.parseDwg(version, &body, controlFrame.bodyBitSize())
                && body.isGood() && verified.handle == hdr.linetypeCtrl
                && verified.handle == oc.handle
                && verified.orderedHandleSlots == ltControl.orderedHandleSlots
                && verified.orderedHandleRoles == ltControl.orderedHandleRoles) {
              MLinePreviewLtypeControl evidence;
              evidence.handle = oc.handle;
              evidence.offset = oc.loc;
              evidence.frame.assign(backing + oc.loc, backing + probe.getPosition());
              evidence.slots = verified.orderedHandleSlots;
              evidence.roles = verified.orderedHandleRoles;
              m_mlinePreviewLtypeControl = std::move(evidence);
            }
          }
        }
      } catch (...) {
        m_mlinePreviewLtypeControl = {};
      }
    }
    if (!ret2) {
      ltControl.handlesList.clear();
      ltControl.orderedHandleSlots.clear();
      DRW_DBG("\nWARNING: LineType control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = ltControl.handlesList.begin();
         it != ltControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: LineType not found\n");
        m_ltypeNameOrder.emplace_back(); // keep proxy index alignment
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("\nLineType Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" loc.: ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto lt = std::make_unique<DRW_LType>();
        ret2 = parseTableRecord(oc, kLTypeTable, lt);
        ret = ret && ret2;
        if (ret2) {
          if (selectedContinuous != 0u && oc.handle == selectedContinuous) {
            const auto controlIt = std::find_if(erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
                [&hdr](const auto& entry) { return entry.source.handle == hdr.linetypeCtrl; });
            const auto memberIt = std::find_if(erasedObjectHandles.crbegin(), erasedObjectHandles.crend(),
                [&oc](const auto& entry) { return entry.source.handle == oc.handle; });
            dwg_ac1024_ltype_member_wire::Proof proof;
            if (m_continuousLtypeEvidencePresent || controlIt == erasedObjectHandles.crend()
                || memberIt == erasedObjectHandles.crend() || !controlIt->hasCoverage
                || !memberIt->hasCoverage || ltControl.orderedHandleSlots.size() != 3u
                || ltControl.orderedHandleSlots[0] != oc.handle
                || controlIt->source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
                || memberIt->source.offsetSpace != controlIt->source.offsetSpace
                || memberIt->source.offset != oc.loc
                || !dwg_ac1024_ltype_member_wire::inspectContinuous(*dbuf, version,
                    controlIt->source.offset, memberIt->source.offset,
                    {hdr.linetypeCtrl, oc.handle, ltControl.orderedHandleSlots[1],
                     ltControl.orderedHandleSlots[2]}, *lt, proof)) {
              m_continuousLtypeEvidence = {};
              m_continuousLtypeEvidencePresent = false;
              m_continuousLtypeEvidenceFailed = true;
            } else {
              m_continuousLtypeEvidence = dwg_ac1024_ltype_member_wire::LiveEvidence{
                  proof, controlIt->source.offset, memberIt->source.offset,
                  controlIt->source.ordinal, memberIt->source.ordinal, controlIt->source.offsetSpace};
              m_continuousLtypeEvidencePresent = true;
            }
          }
          const std::string ltypeName = lt->name;
          if (insertTableRecord(ltypemap, std::move(lt), "linetype", oc.handle,
                                kLTypeTable.recordType))
            m_ltypeNameOrder.push_back(ltypeName); // proxy op18 index space
          else
            m_ltypeNameOrder.emplace_back();
        } else {
          m_ltypeNameOrder.emplace_back(); // keep proxy index alignment
          DRW_DBG(
              "\nWARNING: LineType record parseDwg failed (handle skipped)\n");
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // parse layers, start with layer Control
  m_ac1027DefaultLayerSource.reset();
  m_ac1024LayerSources.clear();
  bool ac1024LayerEvidenceInvalid = false;
  bool ac1024LayerZeroSeen = false;
  bool ac1024DefpointsSeen = false;
  bool ac1024OtherLayerSeen = false;
  bool ac1027LayerZeroSeen = false;
  mit = ObjectMap.find(hdr.layerCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: Layer control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing Layer control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_ObjControl layControl;
    ret2 = parseControl(oc, kLayerTable, layControl);
    if (ret2 && version == DRW::AC1024)
      recordSoftOwnedControlMemberRoles(oc, kLayerTable, layControl);
    ret2 = ret2 && claimControlHandles(layControl);
    ret2 = ret2 && stageControlReceipt(oc, kLayerTable, layControl);
    if (!ret2) {
      layControl.handlesList.clear();
      layControl.orderedHandleSlots.clear();
      DRW_DBG("\nWARNING: Layer control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = layControl.handlesList.begin();
         it != layControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: Layer not found (handle skipped)\n");
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("Layer Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto la = std::make_unique<DRW_Layer>();
        ret2 = parseTableRecord(oc, kLayerTable, la);
        ret = ret && ret2;
        if (ret2) {
          // Optional bounded source evidence. readAt independently checks the
          // entire frame CRC; failure leaves ordinary table decoding unchanged.
          if (version == DRW::AC1027 && la->name == "0") {
            if (ac1027LayerZeroSeen) m_ac1027DefaultLayerSource.reset();
            else {
              ac1027LayerZeroSeen = true;
              try {
                DwgObjectFrame evidence;
                if (evidence.readAt(*dbuf, version, oc.loc)
                    && evidence.body().size() <= 1024u) {
                  DRW_UnsupportedObject raw;
                  raw.m_objectType = kLayerTable.recordType;
                  raw.m_handle = la->handle; raw.m_parentHandle = la->parentHandle;
                  raw.m_bodyBitSize = evidence.bodyBitSize(); raw.m_version = version;
                  raw.m_objectOffset = oc.loc;
                  raw.m_objectSize = static_cast<std::uint32_t>(evidence.body().size());
                  raw.m_numReactors = la->reactorCount();
                  raw.m_reactorHandles = la->reactorHandles;
                  raw.m_xDictFlag = la->extensionDictionaryFlag();
                  raw.m_xDictHandle = la->xDictHandle;
                  raw.m_hasDataStorage = la->hasDataStorageBinaryData();
                  raw.m_rawBytes = evidence.body();
                  DRW_DwgAc1027LayerSource receipt;
                  receipt.m_raw = std::move(raw); receipt.m_sourceOffset = oc.loc;
                  receipt.m_sourceMapOrdinal = oc.sourceOrdinal;
                  receipt.m_sourceOffsetSpace = oc.sourceOffsetSpace;
                  m_ac1027DefaultLayerSource = std::move(receipt);
                }
              } catch (...) { m_ac1027DefaultLayerSource.reset(); }
            }
          }
          // Keep this evidence optional and bounded. It does not change the
          // ordinary table callback or qualify output for other layer sets.
          if (version == DRW::AC1024 && m_ac1024LayerCaptureEnabled
              && !ac1024LayerEvidenceInvalid
              && layControl.handlesList.size() <= DRW_DwgAc1024LayerSource::kMaxCapturedRecords) {
            bool& seen = la->name == "0" ? ac1024LayerZeroSeen
                : (la->name == "Defpoints" ? ac1024DefpointsSeen : ac1024OtherLayerSeen);
            const bool smallDefaultSet = layControl.handlesList.size() <= 3u;
            if (smallDefaultSet && seen) {
              ac1024LayerEvidenceInvalid = true;
              m_ac1024LayerSources.clear();
            } else {
              seen = true;
              try {
                // The optional receipt has a 1 KiB body limit. Read its
                // modular-short prefix with an independent cursor before
                // readAt allocates the body; ordinary parsing is unaffected.
                auto sizeProbe = dbuf->forkIndependent();
                const bool positioned = sizeProbe.setPosition(oc.loc);
                const auto bodySize = positioned ? sizeProbe.getModularShort() : -1;
                DwgObjectFrame evidence;
                if (!positioned || !sizeProbe.isGood() || bodySize <= 0 || bodySize > 1024
                    || !evidence.readAt(*dbuf, version, oc.loc)
                    || evidence.body().size() > 1024u) {
                  ac1024LayerEvidenceInvalid = true;
                  m_ac1024LayerSources.clear();
                } else {
                  DRW_UnsupportedObject raw;
                  raw.m_objectType = kLayerTable.recordType;
                  raw.m_handle = la->handle; raw.m_parentHandle = la->parentHandle;
                  raw.m_bodyBitSize = evidence.bodyBitSize(); raw.m_version = version;
                  raw.m_objectOffset = oc.loc;
                  raw.m_objectSize = static_cast<std::uint32_t>(evidence.body().size());
                  raw.m_numReactors = la->reactorCount();
                  raw.m_reactorHandles = la->reactorHandles;
                  raw.m_xDictFlag = la->extensionDictionaryFlag();
                  raw.m_xDictHandle = la->xDictHandle;
                  raw.m_hasDataStorage = la->hasDataStorageBinaryData();
                  raw.m_rawBytes = evidence.body();
                  DRW_DwgAc1024LayerSource receipt;
                  receipt.m_raw = std::move(raw); receipt.m_sourceOffset = oc.loc;
                  receipt.m_sourceMapOrdinal = oc.sourceOrdinal;
                  receipt.m_sourceOffsetSpace = oc.sourceOffsetSpace;
                  m_ac1024LayerSources.push_back(std::move(receipt));
                }
              } catch (...) {
                ac1024LayerEvidenceInvalid = true;
                m_ac1024LayerSources.clear();
              }
            }
          }
          (void)insertTableRecord(layermap, std::move(la), "layer", oc.handle,
                                  kLayerTable.recordType);
        } else {
          DRW_DBG("\nWARNING: Layer record parseDwg failed (handle skipped)\n");
        }
      }
    }
    m_layerNameOrder.clear();
    if (!DRW::reserve(m_layerNameOrder,
                      static_cast<int>(layControl.orderedHandleSlots.size())))
      return abortTablePhase();
    for (const std::uint32_t layerHandle : layControl.orderedHandleSlots) {
      const auto layer = layermap.find(layerHandle);
      if (layerHandle == 0u || layer == layermap.end() ||
          layer->second == nullptr) {
        m_layerNameOrder.emplace_back();
      } else {
        m_layerNameOrder.push_back(layer->second->name);
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // Resolve LAYER linetype names after the LTYPE map is complete. A missing
  // non-null reference keeps tolerant read behavior but makes strict
  // completeness fail instead of silently retaining the default name.
  for (auto it = layermap.begin(); it != layermap.end(); ++it) {
    resolveLayerLineTypeReference(it->second);
  }

  // parse text styles, start with style Control
  mit = ObjectMap.find(hdr.styleCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: Style control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing Style control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_ObjControl styControl;
    ret2 = parseControl(oc, kStyleTable, styControl);
    if (ret2 && version == DRW::AC1024)
      recordSoftOwnedControlMemberRoles(oc, kStyleTable, styControl);
    ret2 = ret2 && claimControlHandles(styControl);
    ret2 = ret2 && stageControlReceipt(oc, kStyleTable, styControl);
    if (!ret2) {
      styControl.handlesList.clear();
      DRW_DBG("\nWARNING: Text Style control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = styControl.handlesList.begin();
         it != styControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: Style not found (handle skipped)\n");
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("Style Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto sty = std::make_unique<DRW_Textstyle>();
        ret2 = parseTableRecord(oc, kStyleTable, sty);
        ret = ret && ret2;
        if (ret2) {
          insertTableRecord(stylemap, std::move(sty), "text style", oc.handle,
                            kStyleTable.recordType);
        } else {
          DRW_DBG("\nWARNING: Style record parseDwg failed (handle skipped)\n");
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // parse dim styles, start with dimstyle Control
  mit = ObjectMap.find(hdr.dimstyleCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: Dimension Style control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing Dimension Style control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_ObjControl dimstyControl;
    ret2 = parseControl(oc, kDimStyleTable, dimstyControl);
    // The supplemental hard pointers follow the ordinary member slots.
    if (ret2 && version == DRW::AC1024)
      recordSoftOwnedControlMemberRoles(oc, kDimStyleTable, dimstyControl);
    ret2 = ret2 && claimControlHandles(dimstyControl);
    ret2 = ret2 && stageControlReceipt(oc, kDimStyleTable, dimstyControl);
    if (!ret2) {
      dimstyControl.handlesList.clear();
      DRW_DBG("\nWARNING: Dimension Style control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = dimstyControl.handlesList.begin();
         it != dimstyControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: Dimension Style not found (handle skipped)\n");
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("Dimstyle Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto sty = std::make_unique<DRW_Dimstyle>();
        ret2 = parseTableRecord(oc, kDimStyleTable, sty);
        ret = ret && ret2;
        if (ret2) {
          // DIMTXSTY is a hard-pointer handle in DWG, not a stored name.
          // Resolve it only through the STYLE table parsed in this import;
          // an absent target remains unresolved for strict output checks.
          const dwgHandle &textHandle = sty->dimtxstyH;
          if (textHandle.rawCode == DRW::DwgHardPointer
              && textHandle.ref != 0u && textHandle.ref != DRW::NoHandle
              && textHandle.ref64 == textHandle.ref) {
            const auto textStyle = stylemap.find(textHandle.ref);
            if (textStyle != stylemap.end() && textStyle->second != nullptr
                && !textStyle->second->name.empty()) {
              sty->dimtxsty = textStyle->second->name;
              sty->add("$DIMTXSTY", 340, sty->dimtxsty);
            }
          }
          insertTableRecord(dimstylemap, std::move(sty), "dimension style",
                            oc.handle, kDimStyleTable.recordType);
        } else {
          DRW_DBG("\nWARNING: Dimension Style record parseDwg failed (handle "
                  "skipped)\n");
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // parse vports, start with vports Control
  mit = ObjectMap.find(hdr.vportCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: vports control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing vports control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_ObjControl vportControl;
    ret2 = parseControl(oc, kVPortTable, vportControl);
    ret2 = ret2 && claimControlHandles(vportControl);
    ret2 = ret2 && stageControlReceipt(oc, kVPortTable, vportControl);
    if (!ret2) {
      vportControl.handlesList.clear();
      DRW_DBG("\nWARNING: VPorts control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = vportControl.handlesList.begin();
         it != vportControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: vport not found (handle skipped)\n");
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("Vport Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto vp = std::make_unique<DRW_Vport>();
        ret2 = parseTableRecord(oc, kVPortTable, vp);
        ret = ret && ret2;
        if (ret2) {
          insertTableRecord(vportmap, std::move(vp), "viewport", oc.handle,
                            kVPortTable.recordType);
        } else {
          DRW_DBG("\nWARNING: Vport record parseDwg failed (handle skipped)\n");
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // parse Block_records , start with Block_record Control
  mit = ObjectMap.find(hdr.blockCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: Block_record control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing Block_record control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_ObjControl blockControl;
    ret2 = parseControl(oc, kBlockTable, blockControl);
    if (ret2)
      recordBlockControlMemberRoleError(oc, blockControl, offsetSpace);
    ret2 = ret2 && claimControlHandles(blockControl, /*skipAbsent=*/true);
    ret2 = ret2 && stageControlReceipt(oc, kBlockTable, blockControl);
    if (!ret2) {
      blockControl.handlesList.clear();
      DRW_DBG("\nWARNING: Block Record control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = blockControl.handlesList.begin();
         it != blockControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: block record not found (handle skipped)\n");
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("block record Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto br = std::make_unique<DRW_Block_Record>();
        ret2 = parseTableRecord(oc, kBlockTable, br);
        ret = ret && ret2;
        if (ret2) {
          {
            for (const DRW_DwgSubrecordRange& span :
                 br->dwgHandleFieldSpans()) {
              if ((span.m_name == "block"
                   || span.m_name == "ownedEntity"
                   || span.m_name == "endBlock")
                      && span.m_rawHandleCode == DRW::DwgSoftPointer) {
                recordIntegrityDiagnostic(
                    DwgIntegritySeverity::Error, offsetSpace,
                    DwgIntegrityPhase::SectionParser,
                    DwgIntegrityCheckKind::BlockRecordBodyHandleRole,
                    -1, -1, nullptr, 0u, false, oc.loc, true, br->handle,
                    br->handle != DRW::NoHandle, DRW::DwgHardOwnership,
                    span.m_rawHandleCode, true);
              } else if (span.m_name == "layout"
                         && span.m_rawHandleCode
                             == DRW::DwgHardOwnership) {
                recordIntegrityDiagnostic(
                    DwgIntegritySeverity::Error, offsetSpace,
                    DwgIntegrityPhase::SectionParser,
                    DwgIntegrityCheckKind::BlockRecordBodyHandleRole,
                    -1, -1, nullptr, 0u, false, oc.loc, true, br->handle,
                    br->handle != DRW::NoHandle, DRW::DwgHardPointer,
                    span.m_rawHandleCode, true);
              }
            }
          }
          insertTableRecord(blockRecordmap, std::move(br), "block record",
                            oc.handle, kBlockTable.recordType);
        } else {
          DRW_DBG("\nWARNING: Block_record record parseDwg failed (handle "
                  "skipped)\n");
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // parse appId , start with appId Control
  mit = ObjectMap.find(hdr.appidCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: AppId control not found\n");
    ret = false;
  } else {
    DRW_DBG("\n**********Parsing AppId control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_DBG("AppId Control Obj Handle= ");
    DRW_DBGH(oc.handle);
    DRW_DBG(" ");
    DRW_DBG(oc.loc);
    DRW_DBG("\n");
    DRW_ObjControl appIdControl;
    ret2 = parseControl(oc, kAppIdTable, appIdControl);
    if (ret2 && version == DRW::AC1024)
      recordSoftOwnedControlMemberRoles(oc, kAppIdTable, appIdControl);
    if (ret2 && appIdControl.historicalAppIdControlRead
        && appIdControl.unclaimedObjectDataBits != 0u) {
      recordIntegrityDiagnostic(
          DwgIntegritySeverity::Error, offsetSpace,
          DwgIntegrityPhase::SectionParser,
          DwgIntegrityCheckKind::TableControlUnclaimedData, secEnum::OBJECTS,
          -1, "APPID_CONTROL", 0u, false, oc.loc, true, oc.handle, true,
          0u, appIdControl.unclaimedObjectDataBits, true);
    }
    ret2 = ret2 && claimControlHandles(appIdControl);
    ret2 = ret2 && stageControlReceipt(oc, kAppIdTable, appIdControl);
    if (!ret2) {
      appIdControl.handlesList.clear();
      DRW_DBG("\nWARNING: AppId control parse failed\n");
    }
    if (ret)
      ret = ret2;
    for (auto it = appIdControl.handlesList.begin();
         it != appIdControl.handlesList.end(); ++it) {
      mit = ObjectMap.find(*it);
      if (mit == ObjectMap.end()) {
        DRW_DBG("\nWARNING: AppId not found (handle skipped)\n");
      } else {
        oc = mit->second;
        eraseObject(mit);
        DRW_DBG("AppId Handle= ");
        DRW_DBGH(oc.handle);
        DRW_DBG(" ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        auto ai = std::make_unique<DRW_AppId>();
        ret2 = parseTableRecord(oc, kAppIdTable, ai);
        ret = ret && ret2;
        if (ret2) {
          insertTableRecord(appIdmap, std::move(ai), "AppId", oc.handle,
                            kAppIdTable.recordType);
        } else {
          DRW_DBG("\nWARNING: AppId record parseDwg failed (handle skipped)\n");
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  // parse View / UCS / VPortEntHeader controls
  // These controls are optional when their header handle is absent, but a
  // present control must decode completely before its records are used.
  mit = ObjectMap.find(hdr.viewCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: View control not found\n");
  } else {
    DRW_DBG("\n**********Parsing View control*******\n");
    oc = mit->second;
    eraseObject(mit);
    DRW_DBG("View Control Obj Handle= ");
    DRW_DBGH(oc.handle);
    DRW_DBG(" ");
    DRW_DBG(oc.loc);
    DRW_DBG("\n");
    DRW_ObjControl viewControl;
    const bool parsed = parseControl(oc, kViewTable, viewControl);
    if (parsed && (version == DRW::AC1021 || version == DRW::AC1024))
      recordSoftOwnedControlMemberRoles(oc, kViewTable, viewControl);
    const bool claimed = parsed && claimControlHandles(viewControl);
    const bool staged =
        claimed && stageControlReceipt(oc, kViewTable, viewControl);
    if (!staged) {
      DRW_DBG("\nWARNING: View control parse failed\n");
      ret = false;
    } else {
      // per-record loop — populate viewmap so libdwgr.cpp processDwg
      // fires intfa.addView for each named view
      for (auto it = viewControl.handlesList.begin();
           it != viewControl.handlesList.end(); ++it) {
        mit = ObjectMap.find(*it);
        if (mit == ObjectMap.end()) {
          DRW_DBG("\nWARNING: View record not found (handle skipped)\n");
        } else {
          oc = mit->second;
          eraseObject(mit);
          DRW_DBG("View Handle= ");
          DRW_DBGH(oc.handle);
          DRW_DBG(" ");
          DRW_DBG(oc.loc);
          DRW_DBG("\n");
          auto vw = std::make_unique<DRW_View>();
          if (!parseTableRecord(oc, kViewTable, vw)) {
            ret = false;
            DRW_DBG(
                "\nWARNING: View record parseDwg failed (handle skipped)\n");
          } else {
            insertTableRecord(viewmap, std::move(vw), "view", oc.handle,
                              kViewTable.recordType);
          }
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  mit = ObjectMap.find(hdr.ucsCtrl);
  if (mit == ObjectMap.end()) {
    DRW_DBG("\nWARNING: Ucs control not found\n");
  } else {
    oc = mit->second;
    eraseObject(mit);
    DRW_DBG("\n**********Parsing Ucs control*******\n");
    DRW_DBG("Ucs Control Obj Handle= ");
    DRW_DBGH(oc.handle);
    DRW_DBG(" ");
    DRW_DBG(oc.loc);
    DRW_DBG("\n");
    DRW_ObjControl ucsControl;
    const bool parsed = parseControl(oc, kUcsTable, ucsControl);
    if (parsed && (version == DRW::AC1021 || version == DRW::AC1024))
      recordSoftOwnedControlMemberRoles(oc, kUcsTable, ucsControl);
    const bool claimed = parsed && claimControlHandles(ucsControl);
    const bool staged =
        claimed && stageControlReceipt(oc, kUcsTable, ucsControl);
    if (!staged) {
      DRW_DBG("\nWARNING: Ucs control parse failed\n");
      ret = false;
    } else {
      // per-record loop — populate ucsmap so libdwgr.cpp processDwg
      // fires intfa.addUCS for each named UCS
      for (auto it = ucsControl.handlesList.begin();
           it != ucsControl.handlesList.end(); ++it) {
        mit = ObjectMap.find(*it);
        if (mit == ObjectMap.end()) {
          DRW_DBG("\nWARNING: Ucs record not found (handle skipped)\n");
        } else {
          oc = mit->second;
          eraseObject(mit);
          DRW_DBG("Ucs Handle= ");
          DRW_DBGH(oc.handle);
          DRW_DBG(" ");
          DRW_DBG(oc.loc);
          DRW_DBG("\n");
          auto u = std::make_unique<DRW_UCS>();
          if (!parseTableRecord(oc, kUcsTable, u)) {
            ret = false;
            DRW_DBG("\nWARNING: Ucs record parseDwg failed (handle skipped)\n");
          } else {
            insertTableRecord(ucsmap, std::move(u), "UCS", oc.handle,
                              kUcsTable.recordType);
          }
        }
      }
    }
  }

  if (!ret)
    return abortTablePhase();

  if (version < DRW::AC1018) { // r2000-
    mit = ObjectMap.find(hdr.vpEntHeaderCtrl);
    if (mit == ObjectMap.end()) {
      DRW_DBG("\nWARNING: vpEntHeader control not found\n");
    } else {
      DRW_DBG("\n**********Parsing vpEntHeader control*******\n");
      oc = mit->second;
      DRW_DBG("vpEntHeader Control Obj Handle= ");
      DRW_DBGH(oc.handle);
      DRW_DBG(" ");
      DRW_DBG(oc.loc);
      DRW_DBG("\n");
      DRW_ObjControl vpEntHeaderCtrl;
      const bool parsed = parseRawControl(
          oc, DRW_ViewportEntityHeader::kDwgControlType, vpEntHeaderCtrl);
      const bool claimed = parsed && claimControlHandles(vpEntHeaderCtrl);
      if (!claimed) {
        DRW_DBG("\nWARNING: vpEntHeader control parse failed\n");
        ret = false;
      } else if (!addRawControl(oc,
                                DRW_ViewportEntityHeader::kDwgControlType)) {
        DRW_DBG("\nWARNING: vpEntHeader control raw preservation failed\n");
        ret = false;
      }
      // The control is needed here to discover the type-71 records,
      // but it is not itself an OBJECTS record. Remove it after the
      // control list has been consumed so the ordinary object pass does
      // not misclassify the fixed control type as an unsupported object.
      eraseObject(ObjectMap.find(oc.handle));
    }
  }

  if (!ret)
    return abortTablePhase();

  // EED in table records is parsed before APPID is available to every
  // caller. Resolve its deferred APPID/layer handles once all tables have
  // been collected, matching the entity path above.
  for (auto &item : ltypemap)
    parseAttribs(item.second);
  for (auto &item : layermap)
    parseAttribs(item.second);
  for (auto &item : stylemap) {
    DRW_Textstyle *style = item.second;
    if (m_dwgStyleEedSourceHandler != nullptr &&
        m_dwgStyleEedSourceHandler->wantsDwgStyleEedSource(style->handle)) {
      DwgStyleEedSourceReferences source;
      bool allAppIdsResolve = true;
      for (const auto &reference : style->pendingAppIdResolutions) {
        const auto appId = appIdmap.find(reference.handleRef);
        if (appId == appIdmap.end() || appId->second == nullptr ||
            appId->second->handle != reference.handleRef) {
          allAppIdsResolve = false;
          break;
        }
      }
      source.allAppIdsResolve = allAppIdsResolve;
      try {
        source.appIds = style->pendingAppIdResolutions;
        m_dwgStyleEedSourceReferences.emplace(style->handle,
                                               std::move(source));
      } catch (...) {
        // Source observation is optional; retain ordinary read behavior.
      }
    }
    parseAttribs(style);
  }
  for (auto &item : dimstylemap)
    parseAttribs(item.second);
  for (auto &item : vportmap)
    parseAttribs(item.second);
  for (auto &item : blockRecordmap)
    parseAttribs(item.second);
  for (auto &item : appIdmap)
    parseAttribs(item.second);
  for (auto &item : viewmap)
    parseAttribs(item.second);
  for (auto &item : ucsmap)
    parseAttribs(item.second);

  // HEADER is published before OBJECTS. Probe the one referenced MLINESTYLE
  // using the same bounded, CRC-checked frame and parser as object dispatch,
  // without consuming its map entry or publishing an early object callback.
  m_dwgHeaderCurrentMLineStyle.reset();
  if (ret && m_haveDwgHeaderCurrentReferences && dbuf != nullptr) {
    const auto& reference = m_dwgHeaderCurrentReferences[19];
    if (reference.code == DRW::DwgHardPointer && reference.ref != 0u
        && reference.ref64 == reference.ref) {
      const auto source = ObjectMap.find(reference.ref);
      if (source != ObjectMap.end()) {
        DwgFrameClassification classification;
        dwgBuffer probe = dbuf->forkIndependent();
        DwgObjectFrame frame;
        if (classifyDwgSourceFrame(&probe, source->second, classification)
            && classification.route == DwgFrameClassification::Route::Object
            && classification.resolvedType == dwgObjType::MLINESTYLE
            && frame.readAt(probe, version, source->second.loc)) {
          auto style = std::make_unique<DRW_MLineStyle>();
          dwgBuffer body(frame.body().data(), frame.body().size(), &decoder);
          if (style->parseDwg(version, &body, frame.bodyBitSize())
              && body.isGood() && style->handle == reference.ref)
            m_dwgHeaderCurrentMLineStyle = std::move(style);
        }
      }
    }
  }

  if (ret) {
    try {
      m_danglingBlockRecords.clear();
      m_danglingBlockRecords.insert(absentBlockRecords.cbegin(),
                                    absentBlockRecords.cend());
    } catch (...) {
      m_danglingBlockRecords.clear();
      ret = false;
    }
  }

  if (ret) {
    m_deferredRawObjects.clear();
    for (auto &raw : stagedRawControls)
      m_deferredRawObjects.push_back(std::move(raw));
    std::sort(stagedTableFramePublications.begin(),
              stagedTableFramePublications.end(),
              [](const DRW_DwgFramePublication &lhs,
                 const DRW_DwgFramePublication &rhs) {
                return lhs.m_sourceMapOrdinal < rhs.m_sourceMapOrdinal;
              });
    m_deferredTableFramePublications = std::move(stagedTableFramePublications);
  } else {
    clearTableState();
    ret = restoreErasedObjects() && ret;
  }
  if (ret && version == DRW::AC1032 && dbuf != nullptr
      && offsetSpace == DwgIntegrityAddressSpace::DecodedBuffer) {
    try {
      m_mlinePreviewTablesBacking = dbuf->backingMemoryIdentity();
      m_mlinePreviewTablesSize = dbuf->size();
    } catch (...) {
      m_mlinePreviewTablesBacking = nullptr;
      m_mlinePreviewTablesSize = 0u;
      m_mlinePreviewLtypeSources.clear();
      m_mlinePreviewLtypeControl = {};
      m_mlinePreviewLtypeSourceBytes = 0u;
    }
  }
  return ret;
}

bool DRW_ObjControl::parseDwg(DRW::Version version, dwgBuffer *buf,
                              std::uint32_t bs) {
  const auto fail = [this, buf]() {
    if (buf != nullptr)
      buf->invalidate();
    reset();
    return false;
  };
  if (buf == nullptr)
    return fail();
  reset();

  int unkData = 0;
  bool ret = DRW_TableEntry::parseDwg(version, buf, nullptr, bs);
  DRW_DBG("\n***************************** parsing object control entry "
          "*********************************************\n");
  if (!ret)
    return fail();
  dwgBuffer hBuff = *buf;
  dwgBuffer *hBuf = buf;
  const std::uint64_t totalBits = static_cast<std::uint64_t>(buf->size()) * 8u;
  // Older libdxfrw R2007 BLOCK_CONTROL frames put handles inline and patched
  // objSize to the full padded frame. Recognize only that exact old profile;
  // the role, fixed handle identities and trailing padding are checked below.
  const bool legacyR2007InlineBlockControl =
      version == DRW::AC1021 && oType == DRW::DwgBlockControlObjectType
      && handle == DRW::DwgBlockControlHandle && objSize == totalBits
      && xDictFlag == 0 && numReactors == 0 && extData.empty();
  const bool legacyR2007InlineLtypeControl =
      version == DRW::AC1021 && oType == DRW::DwgLTypeControlObjectType
      && handle == DRW::DwgLtypeControlHandle && objSize == totalBits
      && xDictFlag == 0 && numReactors == 0 && extData.empty();
  const bool detachedR2007ControlHandles =
      version == DRW::AC1021 && objSize != 0 && objSize < totalBits
      && !legacyR2007InlineBlockControl
      && !legacyR2007InlineLtypeControl;
  // Historical LibreCAD ENC fixtures carry APPID_CONTROL data in bounded
  // frames whose declared object-data size does not match the modern strict
  // count boundary. Keep the fallback limited to the known root control and
  // its empty common prefix; strict output receives an unclaimed-data error.
  const bool historicalAppIdControlProfile =
      oType == DRW::DwgAppIdControlObjectType
      && handle == DRW::DwgAppIdControlHandle
      && (version == DRW::AC1021 || version == DRW::AC1027)
      && numReactors == 0 && xDictFlag == 0 && extData.empty()
      && !hasDataStorageBinaryData()
      && ((version == DRW::AC1021 && objSize == totalBits)
          || (version == DRW::AC1027 && objSize != 0
              && objSize < totalBits && bs == totalBits - objSize));
  bool usedHistoricalAppIdControlProfile = false;
  if (version > DRW::AC1021) {
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(buf->size()) * 8u;
    if (totalBits < bs || totalBits - bs > UINT32_MAX)
      return fail();
    const std::uint32_t objectBits = static_cast<std::uint32_t>(totalBits - bs);
    if (!hBuff.setPosition(objectBits >> 3))
      return fail();
    hBuff.setBitPos(static_cast<std::uint8_t>(objectBits & 7u));
    hBuf = &hBuff;
  } else if (detachedR2007ControlHandles) {
    // R2007 control objects use the declared pre-handles boundary. Retain
    // only the exact historical inline BLOCK/LTYPE profiles above.
    if (objSize == 0 || objSize >= totalBits
        || !hBuff.setPosition(objSize >> 3))
      return fail();
    hBuff.setBitPos(static_cast<std::uint8_t>(objSize & 7u));
    hBuf = &hBuff;
  }
  const std::uint64_t bodyEndBit = objSize != 0 ? objSize : totalBits;
  if (bodyEndBit > totalBits)
    return fail();
  const dwgBuffer countStart = buf->forkIndependent();
  // last parsed is: XDic Missing Flag 2004+
  std::int32_t rawNumEntries = 0;
  bool countRead = false;
  const bool boundaryCheckedLtype = oType == DRW::DwgLTypeControlObjectType
      && (version == DRW::AC1015 || version == DRW::AC1018
          || version == DRW::AC1021 || version == DRW::AC1024
          || version == DRW::AC1027 || version == DRW::AC1032);
  const bool boundaryCheckedAppId =
      oType == DRW::DwgAppIdControlObjectType && objSize != 0
      && (version == DRW::AC1024 || version == DRW::AC1027
          || version == DRW::AC1032);
  // Share the common prefix check for the exact LibreCAD AC1021 LTYPE and
  // APPID control profiles; callers provide their fixed member graph.
  const auto readLegacyR2007RootControlHandles =
      [&](dwgBuffer& handles, std::uint32_t root, std::int32_t count,
          std::int32_t expectedCount,
          std::initializer_list<std::uint32_t> expectedChildren) {
    if (version != DRW::AC1021 || handle != root
        || count != expectedCount || numReactors != 0
        || !extData.empty() || xDictFlag != 0
        || hasDataStorageBinaryData())
      return false;
    dwgHandle owner, xdict, child;
    if (!readDwgHandleChecked(handles, 0, false, owner)
        || owner.code != DRW::DwgSoftPointer || owner.size != 0
        || owner.ref != 0
        || !readDwgHandleChecked(handles, 0, false, xdict)
        || xdict.code != DRW::DwgHardOwnership || xdict.size != 0
        || xdict.ref != 0)
      return false;
    for (const std::uint32_t expected : expectedChildren) {
      if (!readDwgHandleChecked(handles, 0, false, child)
          || child.code != DRW::DwgSoftOwnership
          || child.size != 1
          || child.ref != expected)
        return false;
    }
    return true;
  };
  if (historicalAppIdControlProfile && version == DRW::AC1021) {
    // Preserve the pre-boundary-check reader for the identified LibreCAD
    // R2007 source profile. The count and each H remain frame-bounded; any
    // object data not explained by the fields we consume is reported below
    // and keeps strict output closed.
    countRead = readControlBitShort(*buf, bodyEndBit, rawNumEntries);
    usedHistoricalAppIdControlProfile = countRead;
  } else if (boundaryCheckedLtype || boundaryCheckedAppId) {
    // ODA §20.4.57 specifies BL. The previous writer used BS; extended
    // forms are accepted only when their complete fixed writer graph agrees.
    const bool detached = version > DRW::AC1021
        || (version == DRW::AC1021 && !legacyR2007InlineLtypeControl);
    const std::uint64_t footerBits = detached ? 1u : 0u;
    if (bodyEndBit < footerBits) return fail();
    const std::uint64_t countLimit = bodyEndBit - footerBits;
    const auto validWriterTail = [&](dwgBuffer legacy, std::int32_t count) {
      if (count < 1 || static_cast<std::uint32_t>(count) > dwgSafety::MaxOwnedObjectCount
          || count > std::numeric_limits<std::int32_t>::max() - 2
          || handle != DRW::DwgLtypeControlHandle || numReactors != 0
          || !extData.empty() || xDictFlag != 0 || hasDataStorageBinaryData())
        return false;
      dwgHandle owner, xdict, child;
      bool valid = readDwgHandleChecked(legacy, 0, false, owner)
          && owner.code == DRW::DwgSoftPointer
          && owner.size == 0 && owner.ref == 0
          && readDwgHandleChecked(legacy, 0, false, xdict)
          && xdict.code == DRW::DwgHardOwnership
          && xdict.size == 0 && xdict.ref == 0;
      // Keep reading the pre-correction libdxfrw writer profile. The current
      // output profile uses N soft-owned table entries followed by the two
      // hard-owned phantom records observed in ODA-produced sources.
      bool legacyWriterOrder = true;
      bool odaOrder = true;
      bool previousCurrentWriterOrder = true;
      std::unordered_set<std::uint32_t> seen;
      try {
        for (std::int32_t i = 0; valid && i < count + 2; ++i) {
          valid = readDwgHandleChecked(legacy, 0, false, child)
              && child.ref != 0
              && child.ref64 <= std::numeric_limits<std::uint32_t>::max()
              && seen.insert(child.ref).second;
          if (valid) {
            if (i < 3) {
              const std::uint32_t oldFixed[] = {
                  DRW::DwgLtypeByBlockHandle,
                  DRW::DwgLtypeByLayerHandle,
                  DRW::DwgLtypeContinuousHandle};
              legacyWriterOrder = legacyWriterOrder
                  && child.code == DRW::DwgSoftOwnership
                  && child.ref == oldFixed[i];
            } else {
              legacyWriterOrder = legacyWriterOrder
                  && child.code == DRW::DwgSoftOwnership;
            }
            if (i < count) {
              odaOrder = odaOrder
                  && child.code == DRW::DwgSoftOwnership
                  && (i != 0 || child.ref == DRW::DwgLtypeContinuousHandle);
              previousCurrentWriterOrder = previousCurrentWriterOrder
                  && child.code == DRW::DwgSoftOwnership
                  && (i != 0 || child.ref == DRW::DwgLtypeContinuousHandle);
            } else {
              const std::uint32_t odaPhantoms[] = {
                  DRW::DwgLtypeByLayerHandle,
                  DRW::DwgLtypeByBlockHandle};
              const std::uint32_t previousWriterPhantoms[] = {
                  DRW::DwgLtypeByBlockHandle,
                  DRW::DwgLtypeByLayerHandle};
              odaOrder = odaOrder
                  && child.code == DRW::DwgHardOwnership
                  && child.ref == odaPhantoms[i - count];
              previousCurrentWriterOrder = previousCurrentWriterOrder
                  && child.code == DRW::DwgHardOwnership
                  && child.ref == previousWriterPhantoms[i - count];
            }
          }
        }
      } catch (...) { return false; }
      valid = valid
          && (legacyWriterOrder || odaOrder || previousCurrentWriterOrder);
      std::uint64_t end = 0;
      valid = valid && controlCurrentBit(legacy, end) && end <= totalBits
          && totalBits - end <= 7u;
      while (valid && end < totalBits) {
        valid = legacy.getBit() == 0 && legacy.isGood();
        ++end;
      }
      return valid;
    };
    // LibreCAD's historical writer (the provenance of the tracked ENC
    // regression fixtures) emitted a distinct control profile: null owner,
    // null hard-owner XDictionary, then BYBLOCK/BYLAYER/CONTINUOUS followed
    // by named entries as code-4 pointers. Keep this compatibility route exact
    // and separate from the ODA and current-writer ownership profiles;
    // readDwgTables records the role mismatch so strict output admission can
    // continue to refuse it.
    const auto validLegacySoftPointerTail = [&](dwgBuffer legacy,
                                                 std::int32_t count) {
      if ((version != DRW::AC1015 && version != DRW::AC1021
           && version != DRW::AC1027)
          || count < 1
          || static_cast<std::uint32_t>(count) > dwgSafety::MaxOwnedObjectCount
          || handle != DRW::DwgLtypeControlHandle || numReactors != 0
          || !extData.empty() || xDictFlag != 0
          || hasDataStorageBinaryData())
        return false;
      dwgHandle owner, xdict, child;
      const auto nullOrRole = [](const dwgHandle& value,
                                 std::uint8_t role) {
        return ((value.code == role
                 || value.code == DRW::DwgNullReference)
                && value.size == 0 && value.ref == 0);
      };
      if (!readDwgHandleChecked(legacy, 0, false, owner)
          || !nullOrRole(owner, DRW::DwgSoftPointer)
          || !readDwgHandleChecked(legacy, 0, false, xdict)
          || !nullOrRole(xdict, DRW::DwgHardOwnership))
        return false;
      const std::uint32_t builtinOrder[] = {
          DRW::DwgLtypeByBlockHandle,
          DRW::DwgLtypeByLayerHandle,
          DRW::DwgLtypeContinuousHandle};
      std::unordered_set<std::uint32_t> seen;
      try {
        for (std::int32_t i = 0; i < count + 2; ++i) {
          if (!readDwgHandleChecked(legacy, 0, false, child)
              || child.code != DRW::DwgSoftPointer || child.ref == 0
              || child.ref64 > std::numeric_limits<std::uint32_t>::max()
              || !seen.insert(child.ref).second
              || (i < 3 && child.ref != builtinOrder[i]))
            return false;
        }
      } catch (...) {
        return false;
      }
      std::uint64_t end = 0;
      if (!controlCurrentBit(legacy, end) || end > totalBits
          || totalBits - end > 7u)
        return false;
      while (end < totalBits) {
        if (legacy.getBit() != 0 || !legacy.isGood())
          return false;
        ++end;
      }
      return true;
    };
    // This historical LTYPE writer emits one counted entry and serializes
    // BYBLOCK/BYLAYER/CONTINUOUS as soft ownership refs. Preserve that exact
    // source route; the normal role audit still blocks strict output.
    const auto validLegacyR2007OwnedLtypeTail = [&](dwgBuffer legacy,
                                                     std::int32_t count) {
      if (oType != DRW::DwgLTypeControlObjectType)
        return false;
      const std::initializer_list<std::uint32_t> builtinOrder = {
          DRW::DwgLtypeByBlockHandle,
          DRW::DwgLtypeByLayerHandle,
          DRW::DwgLtypeContinuousHandle};
      if (!readLegacyR2007RootControlHandles(
              legacy, DRW::DwgLtypeControlHandle, count, 1, builtinOrder))
        return false;
      std::uint64_t end = 0;
      if (!controlCurrentBit(legacy, end) || end > totalBits
          || totalBits - end > 7u)
        return false;
      while (end < totalBits) {
        if (legacy.getBit() != 0 || !legacy.isGood())
          return false;
        ++end;
      }
      return true;
    };
    const auto matchesBoundary = [&](const dwgBuffer &candidate,
                                     std::int32_t count) {
      std::uint64_t end = 0;
      if (!controlCurrentBit(candidate, end) || end > countLimit)
        return false;
      if (end == countLimit) return true;
      if (!detached)
        return validWriterTail(candidate.forkIndependent(), count)
            || validLegacySoftPointerTail(candidate.forkIndependent(),
                                           count);
      // R2007's writer zero-aligns after the immediate absent flag. The
      // R2010+ writer additionally emits a 24-bit zero absent-string footer.
      // Require the exact trailer and complete fixed writer graph.
      if (!detached || end > UINT64_MAX - 8u) return false;
      const std::uint64_t aligned = (end + 8u) & ~std::uint64_t(7u);
      const std::uint64_t extra = version > DRW::AC1021 ? 24u : 0u;
      const bool alignedMatch = aligned <= UINT64_MAX - extra
          && aligned + extra == bodyEndBit;
      // APPID_CONTROL has no phantom members or writer-specific role
      // exceptions. Accept either its exact source end-at-absent-flag boundary
      // or the writer's aligned zero trailer, then use the bounded member
      // handle loop below. Special tail validators are for LTYPE only.
      const bool appIdTail = oType == DRW::DwgAppIdControlObjectType;
      // The LibreCAD R2007 writer profile also emits its empty 24-bit string
      // footer (seven zero alignment bits, a zero 16-bit size, then a zero
      // presence bit). Keep that footer limited to the historical LTYPE
      // control whose detached handle stream matches the validated legacy
      // soft-pointer graph. The generic R2007 control path still requires an
      // exact end-at-flag boundary.
      const bool legacyR2007EmptyStringFooter =
          version == DRW::AC1021
          && oType == DRW::DwgLTypeControlObjectType
          && aligned <= UINT64_MAX - 24u && aligned + 24u == bodyEndBit
          && validLegacyR2007OwnedLtypeTail(hBuff.forkIndependent(), count);
      const bool tailMatch = (alignedMatch
          && (appIdTail
              || validWriterTail(hBuff.forkIndependent(), count)
              || validLegacySoftPointerTail(hBuff.forkIndependent(), count)))
          || legacyR2007EmptyStringFooter;
      if (!tailMatch) return false;
      dwgBuffer trailer = candidate.forkIndependent();
      for (std::uint64_t i = end; i < bodyEndBit; ++i)
        if (trailer.getBit() != 0 || !trailer.isGood()) return false;
      return true;
    };
    if (legacyR2007InlineLtypeControl) {
      // Old R2007 frames put BS and handles inline while objSize describes
      // the entire padded frame. The original bundled LibreCAD writer uses a
      // BL count in this framing; older libdxfrw output used BS. Admit either
      // only with the corresponding complete, byte-bounded handle profile.
      dwgBuffer candidate = buf->forkIndependent();
      bool stringBit = false;
      countRead = readControlBitShort(candidate, countLimit, rawNumEntries);
      dwgBuffer tail = candidate.forkIndependent();
      countRead = countRead && readControlBit(tail, bodyEndBit, stringBit)
          && !stringBit && validWriterTail(tail, rawNumEntries);
      if (countRead) *buf = candidate;
      if (!countRead) {
        candidate = buf->forkIndependent();
        std::int32_t historicalCount = 0;
        const bool historicalCountRead =
            readControlBitLong(candidate, countLimit, historicalCount);
        tail = candidate.forkIndependent();
        stringBit = false;
        countRead = historicalCountRead
            && readControlBit(tail, bodyEndBit, stringBit) && !stringBit
            && validLegacySoftPointerTail(tail, historicalCount);
        if (countRead) {
          rawNumEntries = historicalCount;
          *buf = candidate;
        }
      }
    } else {
      dwgBuffer tagProbe = buf->forkIndependent();
      const std::uint8_t tag = tagProbe.get2Bits();
      if (!tagProbe.isGood()) return fail();
      if (tag == 1u || tag == 2u) {
        countRead = readControlBitLong(*buf, countLimit, rawNumEntries);
        if (countRead && objSize != 0u)
          countRead = matchesBoundary(*buf, rawNumEntries);
      } else if (objSize != 0u) {
        dwgBuffer longProbe = buf->forkIndependent();
        dwgBuffer shortProbe = buf->forkIndependent();
        std::int32_t longCount = 0, shortCount = 0;
        const bool longMatches = tag == 0u
            && readControlBitLong(longProbe, countLimit, longCount)
            && longCount >= 0 && matchesBoundary(longProbe, longCount);
        const bool shortMatches = readControlBitShort(shortProbe, countLimit, shortCount)
            && ((tag == 3u && shortCount == 256)
                || (tag == 0u && shortCount >= 257))
            && matchesBoundary(shortProbe, shortCount);
        if (longMatches && !shortMatches) {
          *buf = longProbe;
          rawNumEntries = longCount;
          countRead = true;
        } else if (shortMatches && !longMatches
                   && (boundaryCheckedAppId
                       || validWriterTail((detached ? hBuff : shortProbe)
                                              .forkIndependent(), shortCount))) {
          *buf = shortProbe;
          rawNumEntries = shortCount;
          countRead = true;
        }
      }
    }
  } else if (oType == DRW::DwgAppIdControlObjectType && objSize != 0
             && version <= DRW::AC1021) {
    // ODA §20.4.65 specifies BL for APPID_CONTROL. Older libdxfrw writers
    // emitted BS. For versions with a declared object-data boundary, preserve
    // that legacy profile only when its complete count field ends exactly at
    // the boundary (before the R2007+ absent-string bit). Prefer normative
    // BL when both encodings are identical, as they are for counts <= 255.
    const std::uint64_t stringFlagBits = version > DRW::AC1018 ? 1u : 0u;
    if (bodyEndBit < stringFlagBits)
      return fail();
    const std::uint64_t countEndBit = bodyEndBit - stringFlagBits;
    const auto matchesCountEnd = [countEndBit](const dwgBuffer &candidate) {
      std::uint64_t end = 0;
      return controlCurrentBit(candidate, end) && end == countEndBit;
    };
    const auto matchesLegacyR2007EmptyFooter =
        [&](const dwgBuffer &candidate, std::int32_t count) {
      const std::initializer_list<std::uint32_t> expectedChildren = {
          DRW::DwgAcadAppIdHandle};
      dwgBuffer handles = hBuff.forkIndependent();
      if (!readLegacyR2007RootControlHandles(
              handles, DRW::DwgAppIdControlHandle, count, 1,
              expectedChildren))
        return false;
      std::uint64_t end = 0;
      if (!controlCurrentBit(candidate, end) || end > UINT64_MAX - 8u)
        return false;
      const std::uint64_t aligned = (end + 8u) & ~std::uint64_t(7u);
      if (aligned > UINT64_MAX - 24u || aligned + 24u != bodyEndBit)
        return false;
      dwgBuffer trailer = candidate.forkIndependent();
      for (std::uint64_t bit = end; bit < bodyEndBit; ++bit) {
        if (trailer.getBit() != 0 || !trailer.isGood())
          return false;
      }
      return true;
    };
    dwgBuffer tagProbe = buf->forkIndependent();
    const std::uint8_t tag = tagProbe.get2Bits();
    if (!tagProbe.isGood()) return fail();
    if (tag == 1u || tag == 2u) {
      // Compact BL and BS values share these encodings; the decoded value is
      // identical, so retain the normative BL interpretation.
      countRead = readControlBitLong(*buf, countEndBit, rawNumEntries)
          && rawNumEntries >= 0
          && (matchesCountEnd(*buf)
              || matchesLegacyR2007EmptyFooter(*buf, rawNumEntries));
    } else if (tag == 3u) {
      // BS selector 3 is the legacy count-256 spelling. BL's selector 3
      // decodes to zero, so do not let its shorter false candidate mask this.
      dwgBuffer shortProbe = buf->forkIndependent();
      std::int32_t shortCount = 0;
      const bool shortMatches = readControlBitShort(shortProbe, countEndBit,
                                                    shortCount)
          && shortCount == 256
          && (matchesCountEnd(shortProbe)
              || matchesLegacyR2007EmptyFooter(shortProbe, shortCount));
      if (shortMatches) {
        *buf = shortProbe;
        rawNumEntries = shortCount;
        countRead = true;
      }
    } else {
      dwgBuffer longProbe = buf->forkIndependent();
      dwgBuffer shortProbe = buf->forkIndependent();
      std::int32_t longCount = 0, shortCount = 0;
      const bool longMatches = readControlBitLong(longProbe, countEndBit,
                                                  longCount)
          && longCount >= 0
          && (matchesCountEnd(longProbe)
              || matchesLegacyR2007EmptyFooter(longProbe, longCount));
      const bool shortMatches = readControlBitShort(shortProbe, countEndBit,
                                                    shortCount)
          && shortCount >= 257
          && (matchesCountEnd(shortProbe)
              || matchesLegacyR2007EmptyFooter(shortProbe, shortCount));
      if (longMatches && !shortMatches) {
        *buf = longProbe;
        rawNumEntries = longCount;
        countRead = true;
      } else if (shortMatches && !longMatches) {
        *buf = shortProbe;
        rawNumEntries = shortCount;
        countRead = true;
      }
    }
  } else if (oType == DRW::DwgUcsControlObjectType
             && version >= DRW::AC1012 && objSize != 0u) {
    countRead = readUcsControlCount(*buf, version, bodyEndBit, rawNumEntries);
  } else {
    countRead = controlEntryCountUsesBitShort(oType)
        ? readControlBitShort(*buf, bodyEndBit, rawNumEntries)
        : readControlBitLong(*buf, bodyEndBit, rawNumEntries);
  }
  if (!countRead && historicalAppIdControlProfile
      && version == DRW::AC1027) {
    // First honor the R2013+ count boundary and writer footer. Only fall back
    // to the historical BS interpretation when that exact bounded profile
    // cannot explain the object data; otherwise a valid 29-bit absent-string
    // footer would be misreported as unclaimed data.
    *buf = countStart;
    countRead = readControlBitShort(*buf, bodyEndBit, rawNumEntries);
    usedHistoricalAppIdControlProfile = countRead;
  }
  if (!countRead || rawNumEntries < 0)
    return fail();
  const std::uint32_t numEntries = static_cast<std::uint32_t>(rawNumEntries);
  const std::uint32_t phantomEntryCount =
      controlHasPhantomEntries(oType) ? 2U : 0U;
  if (numEntries > dwgSafety::MaxOwnedObjectCount ||
      numEntries >
          std::numeric_limits<std::uint32_t>::max() - phantomEntryCount)
    return fail();
  DRW_DBG(" num entries: ");
  DRW_DBG(numEntries);
  DRW_DBG("\n");
  DRW_DBG("Remaining bytes: ");
  DRW_DBG(buf->numRemainingBytes());
  DRW_DBG("\n");

  //    if (oType == 68 && version== DRW::AC1015){//V2000 dimstyle seems have
  //    one unknown byte hard handle counter??
  if (oType == 68 && version > DRW::AC1014) { // dimstyle seems have one unknown
                                              // byte hard handle counter??
    std::uint8_t parsedUnknown = 0;
    if (!readControlRawChar(*buf, bodyEndBit, parsedUnknown))
      return fail();
    unkData = parsedUnknown;
    DRW_DBG(" unknown v2000 byte: ");
    DRW_DBG(unkData);
    DRW_DBG("\n");
  }
  if (version > DRW::AC1018) { // from v2007+ have a bit for strings follows
                               // (ObjControl do not have)
    bool stringBit = false;
    if (!readControlBit(*buf, bodyEndBit, stringBit)
        || ((legacyR2007InlineBlockControl || boundaryCheckedLtype
             || boundaryCheckedAppId || usedHistoricalAppIdControlProfile)
            && stringBit))
      return fail();
    DRW_DBG(" string bit for  v2007+: ");
    DRW_DBG(stringBit);
    DRW_DBG("\n");
  }
  if (!buf->isGood())
    return fail();
  if (version == DRW::AC1021 && oType == DRW::DwgBlockControlObjectType
      && !legacyR2007InlineBlockControl) {
    // BLOCK_CONTROL has no detached strings. The last bit immediately
    // before the declared handle boundary must therefore be the absent flag.
    dwgBuffer footer = *buf;
    if (objSize == 0 || !footer.setPosition((objSize - 1u) >> 3))
      return fail();
    footer.setBitPos(static_cast<std::uint8_t>((objSize - 1u) & 7u));
    if (footer.getBit() != 0 || !footer.isGood())
      return fail();
  }

  dwgHandle objectH;
  if (!readDwgHandleChecked(*hBuf, 0, false, objectH)
      || (legacyR2007InlineBlockControl
          && ((objectH.code != DRW::DwgSoftPointer
               && objectH.code != DRW::DwgNullReference)
              || objectH.size != 0 || objectH.ref != 0)))
    return fail();
  DRW_DBG(" NULL Handle: ");
  DRW_DBGHL(objectH.code, objectH.size, objectH.ref);
  DRW_DBG("\n");
  DRW_DBG("Remaining bytes: ");
  DRW_DBG(buf->numRemainingBytes());
  DRW_DBG("\n");

  // Object-control common handles begin with the null owner, then the
  // persistent reactors declared by numReactors, followed by the optional
  // extension dictionary and the control-specific table entries.  Keep the
  // exact old inline BLOCK_CONTROL compatibility profile separate: it has no
  // common reactor tail and is validated as a complete historical frame.
  std::vector<std::uint32_t> parsedControlReactors;
  if (!legacyR2007InlineBlockControl) {
    // Every H needs at least its 8-bit header, even at an unaligned cursor.
    // Bound allocation by actual remaining bits before reserving a vector.
    const std::uint64_t reactorStartBit =
        hBuf->getPosition() * 8u + hBuf->getBitPos();
    if (reactorStartBit > totalBits
        || static_cast<std::uint64_t>(numReactors)
            > (totalBits - reactorStartBit) / 8u)
      return fail();
    if (!DRW::reserve(parsedControlReactors, numReactors))
      return fail();
    for (std::int32_t i = 0; i < numReactors; ++i) {
      // Relative H6/H8/HA/HC are documented soft pointers. Inspect the
      // original role before getOffsetHandle normalizes relative codes.
      dwgBuffer rawHandle = *hBuf;
      dwgHandle raw;
      dwgHandle reactor;
      if (!readDwgHandleChecked(rawHandle, handle, false, raw)
          || (raw.code != DRW::DwgSoftPointer && raw.code != 6
              && raw.code != 8 && raw.code != 10 && raw.code != 12)
          || !readDwgHandleChecked(*hBuf, handle, true, reactor)
          || reactor.ref64 > std::numeric_limits<std::uint32_t>::max())
        return fail();
      parsedControlReactors.push_back(reactor.ref);
    }
  }

  //    if (oType == 56 && version== DRW::AC1015){//linetype in 2004 seems not
  //    have XDicObjH or NULL handle
  if (xDictFlag !=
      1) { // linetype in 2004 seems not have XDicObjH or NULL handle
    dwgHandle XDicObjH;
    if (!readDwgHandleChecked(*hBuf, 0, false, XDicObjH)
        || (legacyR2007InlineBlockControl
            && (XDicObjH.code != DRW::DwgHardOwnership || XDicObjH.size != 0
                || XDicObjH.ref != 0)))
      return fail();
    xDictHandle = XDicObjH.ref;
    DRW_DBG(" XDicObj control Handle: ");
    DRW_DBGHL(XDicObjH.code, XDicObjH.size, XDicObjH.ref);
    DRW_DBG("\n");
    DRW_DBG("Remaining bytes: ");
    DRW_DBG(buf->numRemainingBytes());
    DRW_DBG("\n");
  }
  // add 2 for modelspace, paperspace blocks & bylayer, byblock linetypes
  const std::uint64_t declaredHandleCount =
      static_cast<std::uint64_t>(numEntries) + phantomEntryCount +
      static_cast<std::uint64_t>(unkData);
  if (declaredHandleCount >
      static_cast<std::uint64_t>(std::max(0, hBuf->numRemainingBytes()))) {
    return fail();
  }

  const std::uint64_t childHandleCount =
      static_cast<std::uint64_t>(numEntries) + phantomEntryCount;
  std::list<std::uint32_t> parsedHandles;
  std::list<std::uint32_t> parsedPhantoms;
  std::vector<std::uint32_t> parsedHandleSlots;
  std::vector<std::uint8_t> parsedHandleRoles;
  if (!DRW::reserve(parsedHandleSlots,
                    static_cast<int>(childHandleCount))
      || !DRW::reserve(parsedHandleRoles,
                       static_cast<int>(childHandleCount)))
    return fail();
  std::unordered_set<std::uint32_t> seenHandles;

  for (std::uint64_t i = 0; i < childHandleCount; i++) {
    if (!readDwgHandleChecked(*hBuf, handle, true, objectH))
      return fail();
    if (legacyR2007InlineBlockControl) {
      const bool phantom = i >= numEntries;
      const std::uint32_t expected = i == numEntries
          ? DRW::DwgModelSpaceBlockRecordHandle
          : DRW::DwgPaperSpaceBlockRecordHandle;
      if (objectH.code != (phantom ? DRW::DwgHardOwnership
                                  : DRW::DwgSoftOwnership)
          && objectH.code != DRW::DwgSoftPointer)
        return fail();
      if (objectH.ref == 0 || (phantom && objectH.ref != expected))
        return fail();
    }
    parsedHandleSlots.push_back(objectH.ref);
    parsedHandleRoles.push_back(objectH.rawCode);
    if (objectH.ref != 0) { // in vports R14  I found some NULL handles
      if (!seenHandles.insert(objectH.ref).second)
        return fail();
      parsedHandles.push_back(objectH.ref);
      if (i >= numEntries)
        parsedPhantoms.push_back(objectH.ref);
    }
    DRW_DBG(" objectH Handle: ");
    DRW_DBGHL(objectH.code, objectH.size, objectH.ref);
    DRW_DBG("\n");
    DRW_DBG("Remaining bytes: ");
    DRW_DBG(buf->numRemainingBytes());
    DRW_DBG("\n");
  }

  for (int i = 0; i < unkData; i++) {
    if (!readDwgHandleChecked(*hBuf, handle, true, objectH))
      return fail();
    DRW_DBG(" unknown Handle: ");
    DRW_DBGHL(objectH.code, objectH.size, objectH.ref);
    DRW_DBG("\n");
    DRW_DBG("Remaining bytes: ");
    DRW_DBG(buf->numRemainingBytes());
    DRW_DBG("\n");
  }
  if (detachedR2007ControlHandles) {
    std::uint64_t handleEndBit = 0;
    if (!controlCurrentBit(*hBuf, handleEndBit) || handleEndBit > totalBits
        || totalBits - handleEndBit > 7u)
      return fail();
    // Object alignment bits fill the final byte; their values are not
    // specified. Keep the length bound without requiring zero padding.
    while (handleEndBit < totalBits) {
      hBuf->getBit();
      if (!hBuf->isGood())
        return fail();
      ++handleEndBit;
    }
  }
  if (version == DRW::AC1021 && oType == DRW::DwgBlockControlObjectType) {
    const std::uint64_t position =
        static_cast<std::uint64_t>(hBuf->getPosition()) * 8u + hBuf->getBitPos();
    if (position > totalBits || totalBits - position > 7u)
      return fail();
  }
  if (legacyR2007InlineBlockControl) {
    while (static_cast<std::uint64_t>(hBuf->getPosition()) * 8u
               + hBuf->getBitPos() < totalBits) {
      if (hBuf->getBit() != 0)
        return fail();
    }
    if (!hBuf->isGood())
      return fail();
  }
  if (usedHistoricalAppIdControlProfile) {
    std::uint64_t dataEndBit = 0;
    if (!controlCurrentBit(*buf, dataEndBit) || dataEndBit > bodyEndBit
        || bodyEndBit - dataEndBit
               > std::numeric_limits<std::uint32_t>::max())
      return fail();
    historicalAppIdControlRead = true;
    unclaimedObjectDataBits = static_cast<std::uint32_t>(
        bodyEndBit - dataEndBit);
  }
  handlesList = std::move(parsedHandles);
  phantomHandles = std::move(parsedPhantoms);
  orderedHandleSlots = std::move(parsedHandleSlots);
  orderedHandleRoles = std::move(parsedHandleRoles);
  reactorHandles = std::move(parsedControlReactors);
  return buf->isGood() && hBuf->isGood() ? true : fail();
}
