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

using drw_detail::isSpaceBlockRecordName;

bool dwgReader::restoreStagedFrame(DwgStagedFrame &frame) {
  if (!frame.lease.has_value()) {
    if (frame.publication.has_value())
      return reportDwgFrameTransitionFailure(
          DwgSourceFrameId{frame.publication->m_handle});
    return true;
  }
  if (!frame.hasDetachedLease())
    return reportDwgFrameTransitionFailure(frame.lease->source,
                                           frame.lease->object.loc, true);
  if (frame.hasDetachedLease() && !restoreDwgSourceFrame(*frame.lease)) {
    return false;
  }
  frame.lease.reset();
  frame.publication.reset();
  return true;
}

bool dwgReader::abandonStagedFrame(DwgStagedFrame &frame) {
  if (!frame.lease.has_value()) {
    if (frame.publication.has_value())
      return reportDwgFrameTransitionFailure(
          DwgSourceFrameId{frame.publication->m_handle});
    return true;
  }
  if (!frame.hasDetachedLease())
    return reportDwgFrameTransitionFailure(frame.lease->source,
                                           frame.lease->object.loc, true);
  if (frame.hasDetachedLease()) {
    DwgFrameMapLease &lease = *frame.lease;
    if (lease.hasCoverage) {
      const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size()) {
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
      const DRW_DwgFrameDisposition disposition =
          m_dwgSourceFrameLedger[sourceIt->second].m_disposition;
      if (disposition == DRW_DwgFrameDisposition::Staged &&
          !markDwgFrameOutcome(lease.source,
                               DRW_DwgFrameDisposition::Quarantined)) {
        return false;
      }
      if (disposition != DRW_DwgFrameDisposition::Staged &&
          disposition != DRW_DwgFrameDisposition::Failed &&
          disposition != DRW_DwgFrameDisposition::Quarantined) {
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
      if (!discardDetachedDwgSourceFrame(lease)) {
        return false;
      }
    } else {
      try {
        m_quarantinedEntityHandles.insert(lease.object.handle);
      } catch (...) {
        // Source-less duplicate suppression is best effort.
      }
      lease.node.reset();
      lease.origin = DwgFrameMapLease::Origin::None;
    }
  }
  frame.lease.reset();
  frame.publication.reset();
  return true;
}

bool dwgReader::markDwgFrameOutcome(
    std::uint32_t handle, DRW_DwgFrameDisposition disposition,
    DRW_DwgFrameCoverageReason reason) noexcept {
  return markDwgFrameOutcome(sourceFrameIdForHandle(handle), disposition,
                             reason);
}

bool dwgReader::markDwgFrameOutcome(
    const DwgSourceFrameId &source, DRW_DwgFrameDisposition disposition,
    DRW_DwgFrameCoverageReason reason) noexcept {
  const auto it = m_dwgSourceFrameIndexes.find(source.handle);
  if (it == m_dwgSourceFrameIndexes.end() ||
      it->second >= m_dwgSourceFrameLedger.size()) {
    return reportDwgFrameTransitionFailure(source);
  }
  DRW_DwgFrameCoverageEntry &entry = m_dwgSourceFrameLedger[it->second];
  const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                  entry.m_sourceMapOrdinal,
                                  entry.m_sourceOffsetSpace};
  if (!(source == expected)) {
    return reportDwgFrameTransitionFailure(source, entry.m_sourceOffset, true);
  }
  if (reason == DRW_DwgFrameCoverageReason::None) {
    switch (disposition) {
    case DRW_DwgFrameDisposition::Published:
      reason = DRW_DwgFrameCoverageReason::ReceiptPublished;
      break;
    case DRW_DwgFrameDisposition::Deferred:
      reason = DRW_DwgFrameCoverageReason::CompoundDeferred;
      break;
    case DRW_DwgFrameDisposition::Staged:
      reason = DRW_DwgFrameCoverageReason::CompoundStaged;
      break;
    case DRW_DwgFrameDisposition::Quarantined:
      reason = DRW_DwgFrameCoverageReason::Quarantined;
      break;
    case DRW_DwgFrameDisposition::Failed:
      reason = DRW_DwgFrameCoverageReason::ParseFailure;
      break;
    case DRW_DwgFrameDisposition::Unresolved:
      reason = DRW_DwgFrameCoverageReason::FinalizationUnresolved;
      break;
    case DRW_DwgFrameDisposition::Pending:
    default:
      break;
    }
  }

  const DRW_DwgFrameDisposition current = entry.m_disposition;
  if (current == disposition) {
    if (disposition == DRW_DwgFrameDisposition::Published &&
        entry.m_publicationCount != 1) {
      return reportDwgFrameTransitionFailure(source, entry.m_sourceOffset,
                                             true);
    }
    return true;
  }

  const bool allowed =
      current == DRW_DwgFrameDisposition::Pending
          ? disposition == DRW_DwgFrameDisposition::Deferred ||
                disposition == DRW_DwgFrameDisposition::Staged ||
                disposition == DRW_DwgFrameDisposition::Published ||
                disposition == DRW_DwgFrameDisposition::Quarantined ||
                disposition == DRW_DwgFrameDisposition::Failed
          : (current == DRW_DwgFrameDisposition::Deferred ||
             current == DRW_DwgFrameDisposition::Staged) &&
                (disposition == DRW_DwgFrameDisposition::Published ||
                 disposition == DRW_DwgFrameDisposition::Quarantined ||
                 disposition == DRW_DwgFrameDisposition::Failed);
  if (!allowed)
    return reportDwgFrameTransitionFailure(source, entry.m_sourceOffset, true);

  if (disposition == DRW_DwgFrameDisposition::Published) {
    if (entry.m_publicationCount != 0)
      return reportDwgFrameTransitionFailure(source, entry.m_sourceOffset,
                                             true);
    entry.m_publicationCount = 1;
  }
  entry.m_disposition = disposition;
  entry.m_reason = reason;
  return true;
}

bool dwgReader::quarantineDwgFrame(std::uint32_t handle) {
  if (handle == DRW::NoHandle)
    return false;
  return quarantineDwgFrame(sourceFrameIdForHandle(handle));
}

bool dwgReader::quarantineDwgFrame(const DwgSourceFrameId &source) {
  if (source.handle == DRW::NoHandle)
    return false;
  const auto sourceIt = m_dwgSourceFrameIndexes.find(source.handle);
  if (sourceIt == m_dwgSourceFrameIndexes.end() ||
      sourceIt->second >= m_dwgSourceFrameLedger.size()) {
    (void)reportDwgFrameTransitionFailure(source);
    return false;
  }

  const DRW_DwgFrameDisposition disposition =
      m_dwgSourceFrameLedger[sourceIt->second].m_disposition;
  if (disposition == DRW_DwgFrameDisposition::Published ||
      disposition == DRW_DwgFrameDisposition::Unresolved) {
    (void)reportDwgFrameTransitionFailure(
        source, m_dwgSourceFrameLedger[sourceIt->second].m_sourceOffset, true);
    return false;
  }
  if (disposition != DRW_DwgFrameDisposition::Failed &&
      disposition != DRW_DwgFrameDisposition::Quarantined &&
      !markDwgFrameOutcome(source, DRW_DwgFrameDisposition::Quarantined)) {
    return false;
  }
  try {
    m_quarantinedEntityHandles.insert(source.handle);
  } catch (...) {
    // The ledger state remains authoritative if optional parser cleanup
    // cannot allocate its duplicate-suppression marker.
  }
  return true;
}

bool dwgReader::suppressDwgFrame(const DwgSourceFrameId &source,
                                 bool hasCoverage) {
  if (source.handle == DRW::NoHandle)
    return false;
  if (hasCoverage)
    return quarantineDwgFrame(source);
  try {
    m_quarantinedEntityHandles.insert(source.handle);
  } catch (...) {
    // Source-less recovery has no coverage state to corrupt. The marker
    // is best effort and only prevents a later sweep from republishing it.
  }
  return true;
}

bool dwgReader::suppressDwgFramePublication(
    const DRW_DwgFramePublication &publication) {
  const DwgSourceFrameId source{
      publication.m_handle, publication.m_sourceOffset,
      publication.m_sourceMapOrdinal, publication.m_sourceOffsetSpace};
  const bool hasCoverage =
      m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable;
  if (hasCoverage && !publication.m_hasSourceLocation)
    return reportDwgFrameTransitionFailure(source);
  return suppressDwgFrame(source, hasCoverage);
}

void dwgReader::normalizeDwgFramePublication(
    DRW_DwgFramePublication &publication) const {
  if (!publication.m_isCustomClass ||
      publication.m_classStreamOrdinal.has_value()) {
    return;
  }
  const auto classOrdinal = m_dwgClassNumberOrdinals.find(
      static_cast<std::uint32_t>(publication.m_encodedType));
  if (classOrdinal != m_dwgClassNumberOrdinals.end())
    publication.m_classStreamOrdinal = classOrdinal->second;
}

bool dwgReader::validateDwgFramePublicationStaticArtifacts(
    const DRW_DwgFramePublication &publication,
    DwgFramePublicationArtifacts artifacts) const noexcept {
  const DRW_DwgDictionaryMembership *const dictionaryMembership =
      artifacts.dictionaryMembership;
  if (dictionaryMembership != nullptr &&
      (!dictionaryMembership->m_complete ||
       !dictionaryMembership->m_hasSourceLocation ||
       dictionaryMembership->m_version != publication.m_version ||
       dictionaryMembership->m_dictionaryHandle != publication.m_handle ||
       dictionaryMembership->m_sourceOffset != publication.m_sourceOffset ||
       dictionaryMembership->m_sourceMapOrdinal !=
           publication.m_sourceMapOrdinal ||
       dictionaryMembership->m_sourceOffsetSpace !=
           publication.m_sourceOffsetSpace ||
       publication.m_resolvedType != dwgObjType::DICTIONARY)) {
    return false;
  }

  const DRW_DwgGroupMembership *const groupMembership =
      artifacts.groupMembership;
  if (groupMembership != nullptr) {
    if (!groupMembership->m_complete || !groupMembership->m_hasSourceLocation ||
        groupMembership->m_version != publication.m_version ||
        groupMembership->m_groupHandle != publication.m_handle ||
        groupMembership->m_sourceOffset != publication.m_sourceOffset ||
        groupMembership->m_sourceMapOrdinal != publication.m_sourceMapOrdinal ||
        groupMembership->m_sourceOffsetSpace !=
            publication.m_sourceOffsetSpace ||
        publication.m_resolvedType != DRW_Group::kDwgFixedType ||
        publication.m_isEntity ||
        groupMembership->m_entries.size() > DRW_Group::kMaxEntityHandles) {
      return false;
    }
    for (std::size_t index = 0; index < groupMembership->m_entries.size();
         ++index) {
      const DRW_DwgGroupMembership::Entry &entry =
          groupMembership->m_entries[index];
      if (entry.m_handle == DRW::NoHandle ||
          entry.m_ordinal != static_cast<std::uint32_t>(index)) {
        return false;
      }
    }
  }

  const DRW_DwgSortEntsMembership *const sortEntsMembership =
      artifacts.sortEntsMembership;
  const bool sortEntsTable = publication.m_isCustomClass &&
                             (publication.m_recordName == "SORTENTSTABLE" ||
                              publication.m_className == "AcDbSortentsTable");
  if (sortEntsMembership != nullptr) {
    if (!sortEntsMembership->m_complete ||
        !sortEntsMembership->m_hasSourceLocation ||
        sortEntsMembership->m_version != publication.m_version ||
        sortEntsMembership->m_tableHandle != publication.m_handle ||
        sortEntsMembership->m_sourceOffset != publication.m_sourceOffset ||
        sortEntsMembership->m_sourceMapOrdinal !=
            publication.m_sourceMapOrdinal ||
        sortEntsMembership->m_sourceOffsetSpace !=
            publication.m_sourceOffsetSpace ||
        sortEntsMembership->m_encodedType != publication.m_encodedType ||
        sortEntsMembership->m_resolvedType != publication.m_resolvedType ||
        sortEntsMembership->m_recordName != publication.m_recordName ||
        sortEntsMembership->m_className != publication.m_className ||
        !sortEntsMembership->m_classStreamOrdinal.has_value() ||
        !publication.m_classStreamOrdinal.has_value() ||
        sortEntsMembership->m_classStreamOrdinal !=
            publication.m_classStreamOrdinal ||
        sortEntsMembership->m_blockOwnerHandle == DRW::NoHandle ||
        sortEntsMembership->m_entries.size() > DRW_SortEntsTable::kMaxEntries ||
        publication.m_isEntity || !sortEntsTable) {
      return false;
    }
    for (std::size_t index = 0; index < sortEntsMembership->m_entries.size();
         ++index) {
      const DRW_DwgSortEntsMembership::Entry &entry =
          sortEntsMembership->m_entries[index];
      if (entry.m_ordinal != static_cast<std::uint32_t>(index) ||
          entry.m_sortFallsBackToEntity !=
              (entry.m_sortHandle == DRW::NoHandle)) {
        return false;
      }
    }
  }

  const DRW_DwgFieldListMembership *const fieldListMembership =
      artifacts.fieldListMembership;
  const bool fieldList = publication.m_isCustomClass &&
                         !publication.m_isEntity &&
                         (publication.m_recordName == "FIELDLIST" ||
                          publication.m_className == "AcDbFieldList");
  if (fieldListMembership != nullptr) {
    if (!fieldListMembership->m_complete ||
        !fieldListMembership->m_hasSourceLocation ||
        fieldListMembership->m_version != publication.m_version ||
        fieldListMembership->m_listHandle != publication.m_handle ||
        fieldListMembership->m_sourceOffset != publication.m_sourceOffset ||
        fieldListMembership->m_sourceMapOrdinal !=
            publication.m_sourceMapOrdinal ||
        fieldListMembership->m_sourceOffsetSpace !=
            publication.m_sourceOffsetSpace ||
        fieldListMembership->m_encodedType != publication.m_encodedType ||
        fieldListMembership->m_resolvedType != publication.m_resolvedType ||
        fieldListMembership->m_recordName != publication.m_recordName ||
        fieldListMembership->m_className != publication.m_className ||
        !fieldListMembership->m_classStreamOrdinal.has_value() ||
        !publication.m_classStreamOrdinal.has_value() ||
        fieldListMembership->m_classStreamOrdinal !=
            publication.m_classStreamOrdinal ||
        fieldListMembership->m_entries.size() > DRW_Field::kMaxItems ||
        publication.m_version < DRW::AC1015 || !fieldList) {
      return false;
    }
    for (std::size_t index = 0; index < fieldListMembership->m_entries.size();
         ++index) {
      if (fieldListMembership->m_entries[index].m_ordinal !=
          static_cast<std::uint32_t>(index)) {
        return false;
      }
    }
  }

  const bool dictionaryWithDefault =
      publication.m_isCustomClass && !publication.m_isEntity &&
      publication.m_className == "AcDbDictionaryWithDefault";
  const DRW_DwgDictionaryWithDefaultMembership *const
      dictionaryWithDefaultMembership =
          artifacts.dictionaryWithDefaultMembership;
  if (dictionaryWithDefaultMembership != nullptr) {
    if (!dictionaryWithDefaultMembership->m_complete ||
        !dictionaryWithDefaultMembership->m_hasSourceLocation ||
        dictionaryWithDefaultMembership->m_version != publication.m_version ||
        dictionaryWithDefaultMembership->m_dictionaryHandle !=
            publication.m_handle ||
        dictionaryWithDefaultMembership->m_sourceOffset !=
            publication.m_sourceOffset ||
        dictionaryWithDefaultMembership->m_sourceMapOrdinal !=
            publication.m_sourceMapOrdinal ||
        dictionaryWithDefaultMembership->m_sourceOffsetSpace !=
            publication.m_sourceOffsetSpace ||
        dictionaryWithDefaultMembership->m_encodedType !=
            publication.m_encodedType ||
        dictionaryWithDefaultMembership->m_resolvedType !=
            publication.m_resolvedType ||
        dictionaryWithDefaultMembership->m_recordName !=
            publication.m_recordName ||
        dictionaryWithDefaultMembership->m_className !=
            publication.m_className ||
        !dictionaryWithDefaultMembership->m_classStreamOrdinal.has_value() ||
        !publication.m_classStreamOrdinal.has_value() ||
        dictionaryWithDefaultMembership->m_classStreamOrdinal !=
            publication.m_classStreamOrdinal ||
        dictionaryWithDefaultMembership->m_hardOwner < 0 ||
        dictionaryWithDefaultMembership->m_hardOwner > 1 ||
        dictionaryWithDefaultMembership->m_defaultEntryHandle ==
            DRW::NoHandle ||
        dictionaryWithDefaultMembership->m_entries.size() >
            DRW_Dictionary::kMaxEntries ||
        publication.m_version < DRW::AC1012 || !dictionaryWithDefault) {
      return false;
    }
    for (const DRW_DwgDictionaryWithDefaultMembership::Entry &entry :
         dictionaryWithDefaultMembership->m_entries) {
      // DICTIONARY item references can be null (ODA §20.4.44); the separate
      // DICTIONARYWDFLT default-entry handle is required and checked above.
      if (entry.m_name.empty())
        return false;
    }
  }

  const DRW_DwgFieldPayloadReceipt *const fieldPayloadReceipt =
      artifacts.fieldPayloadReceipt;
  if (fieldPayloadReceipt != nullptr) {
    const DRW_Field &field = fieldPayloadReceipt->m_field;
    const bool fieldObject = publication.m_isCustomClass &&
                             !publication.m_isEntity &&
                             publication.m_recordName == "FIELD" &&
                             publication.m_className == "AcDbField";
    if (!fieldPayloadReceipt->m_complete ||
        !fieldPayloadReceipt->m_hasSourceLocation ||
        fieldPayloadReceipt->m_version != publication.m_version ||
        fieldPayloadReceipt->m_fieldHandle != publication.m_handle ||
        fieldPayloadReceipt->m_sourceOffset != publication.m_sourceOffset ||
        fieldPayloadReceipt->m_sourceMapOrdinal !=
            publication.m_sourceMapOrdinal ||
        fieldPayloadReceipt->m_sourceOffsetSpace !=
            publication.m_sourceOffsetSpace ||
        fieldPayloadReceipt->m_encodedType != publication.m_encodedType ||
        fieldPayloadReceipt->m_resolvedType != publication.m_resolvedType ||
        fieldPayloadReceipt->m_recordName != publication.m_recordName ||
        fieldPayloadReceipt->m_className != publication.m_className ||
        !fieldPayloadReceipt->m_classStreamOrdinal.has_value() ||
        !publication.m_classStreamOrdinal.has_value() ||
        fieldPayloadReceipt->m_classStreamOrdinal !=
            publication.m_classStreamOrdinal ||
        field.handle != publication.m_handle ||
        !field.hasCompleteDwgPayload() ||
        !field.isDwgPayloadValid(publication.m_version) ||
        publication.m_version < DRW::AC1015 || !fieldObject) {
      return false;
    }
  }

  const DRW_DwgTypedReference *const typedReference = artifacts.typedReference;
  return typedReference == nullptr ||
         (typedReference->m_complete && typedReference->m_hasSourceLocation &&
          typedReference->m_version == publication.m_version &&
          typedReference->m_sourceHandle == publication.m_handle &&
          typedReference->m_sourceOffset == publication.m_sourceOffset &&
          typedReference->m_sourceMapOrdinal ==
              publication.m_sourceMapOrdinal &&
          typedReference->m_sourceOffsetSpace ==
              publication.m_sourceOffsetSpace &&
          typedReference->m_encodedType == publication.m_encodedType &&
          typedReference->m_resolvedType == publication.m_resolvedType &&
          typedReference->m_classStreamOrdinal.has_value() &&
          publication.m_classStreamOrdinal.has_value() &&
          typedReference->m_classStreamOrdinal ==
              publication.m_classStreamOrdinal &&
          typedReference->m_field ==
              DRW_DwgTypedReferenceField::DictionaryDefault &&
          typedReference->m_referenceCode == DRW::DwgHardPointer &&
          typedReference->m_targetHandle != DRW::NoHandle &&
          (dictionaryWithDefaultMembership == nullptr ||
           typedReference->m_targetHandle ==
               dictionaryWithDefaultMembership->m_defaultEntryHandle) &&
          dictionaryWithDefault);
}

bool dwgReader::publishDwgFramePublication(
    DRW_Interface &intfa, DRW_DwgFramePublication publication,
    DwgFramePublicationArtifacts artifacts,
    DwgFieldFamilyPublicationOutputs fieldOutputs) {
  if (m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::NotAvailable) {
    try {
      if (fieldOutputs.field != nullptr)
        intfa.addField(*fieldOutputs.field);
      if (fieldOutputs.fieldList != nullptr)
        intfa.addFieldList(*fieldOutputs.fieldList);
      if (fieldOutputs.rawObject != nullptr)
        intfa.addUnsupportedObject(*fieldOutputs.rawObject);
    } catch (...) {
      return false;
    }
    return true;
  }
  if (!publication.m_hasSourceLocation) {
    return reportDwgFrameTransitionFailure(
        DwgSourceFrameId{publication.m_handle});
  }
  const DwgSourceFrameId frameSource{
      publication.m_handle, publication.m_sourceOffset,
      publication.m_sourceMapOrdinal, publication.m_sourceOffsetSpace};
  const auto sourceIt = m_dwgSourceFrameIndexes.find(publication.m_handle);
  if (sourceIt == m_dwgSourceFrameIndexes.end() ||
      sourceIt->second >= m_dwgSourceFrameLedger.size()) {
    return reportDwgFrameTransitionFailure(frameSource);
  }
  const DRW_DwgFrameCoverageEntry &entry =
      m_dwgSourceFrameLedger[sourceIt->second];
  const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                  entry.m_sourceMapOrdinal,
                                  entry.m_sourceOffsetSpace};
  if (!(frameSource == expected) ||
      (entry.m_disposition != DRW_DwgFrameDisposition::Pending &&
       entry.m_disposition != DRW_DwgFrameDisposition::Deferred &&
       entry.m_disposition != DRW_DwgFrameDisposition::Staged) ||
      entry.m_publicationCount != 0) {
    return reportDwgFrameTransitionFailure(frameSource, entry.m_sourceOffset,
                                           true);
  }
  normalizeDwgFramePublication(publication);
  const DRW_DwgDictionaryMembership *const dictionaryMembership =
      artifacts.dictionaryMembership;
  const DRW_DwgTypedReference *const typedReference = artifacts.typedReference;
  const DRW_DwgGroupMembership *const groupMembership =
      artifacts.groupMembership;
  const DRW_DwgSortEntsMembership *const sortEntsMembership =
      artifacts.sortEntsMembership;
  const DRW_DwgFieldListMembership *const fieldListMembership =
      artifacts.fieldListMembership;
  const DRW_DwgDictionaryWithDefaultMembership *const
      dictionaryWithDefaultMembership =
          artifacts.dictionaryWithDefaultMembership;
  const DRW_DwgFieldPayloadReceipt *const fieldPayloadReceipt =
      artifacts.fieldPayloadReceipt;
  if (!validateDwgFramePublicationStaticArtifacts(publication, artifacts)) {
    (void)markDwgFrameOutcome(frameSource, DRW_DwgFrameDisposition::Failed,
                              DRW_DwgFrameCoverageReason::ReceiptFailure);
    return false;
  }
  const auto matchesFieldListOutput = [&]() {
    if ((fieldOutputs.fieldList == nullptr) !=
        (fieldListMembership == nullptr)) {
      return false;
    }
    if (fieldOutputs.fieldList == nullptr)
      return true;
    const DRW_FieldList &fieldList = *fieldOutputs.fieldList;
    if (fieldList.handle != publication.m_handle ||
        !fieldList.hasCompleteDwgEntries() ||
        !fieldList.isDwgPayloadValid(publication.m_version) ||
        fieldList.m_fieldHandles.size() != fieldListMembership->m_entries.size()) {
      return false;
    }
    for (std::size_t index = 0; index < fieldList.m_fieldHandles.size();
         ++index) {
      const DRW_DwgFieldListMembership::Entry &entry =
          fieldListMembership->m_entries[index];
      if (entry.m_ordinal != static_cast<std::uint32_t>(index) ||
          entry.m_fieldHandle != fieldList.m_fieldHandles[index]) {
        return false;
      }
    }
    return true;
  };
  if ((fieldOutputs.field != nullptr &&
       (fieldPayloadReceipt == nullptr ||
        fieldOutputs.field->handle != publication.m_handle ||
        fieldOutputs.field->handle != fieldPayloadReceipt->m_field.handle)) ||
      !matchesFieldListOutput() ||
      (fieldOutputs.rawObject != nullptr &&
       (fieldOutputs.rawObject->m_version != publication.m_version ||
        fieldOutputs.rawObject->m_handle != publication.m_handle ||
        fieldOutputs.rawObject->m_objectType != publication.m_resolvedType ||
        !fieldOutputs.rawObject->m_isCustomClass ||
        fieldOutputs.rawObject->m_recordName != publication.m_recordName ||
        fieldOutputs.rawObject->m_className != publication.m_className))) {
    (void)markDwgFrameOutcome(frameSource, DRW_DwgFrameDisposition::Failed,
                              DRW_DwgFrameCoverageReason::ReceiptFailure);
    return false;
  }
  const DRW_DwgBlockReachability *const blockReachability =
      artifacts.blockReachability;
  const auto matchesLedgerSource =
      [this](const DRW_DwgSourceFrame &receiptSource) {
        if (receiptSource.m_handle == DRW::NoHandle ||
            !receiptSource.m_hasSourceLocation) {
          return false;
        }
        const auto source =
            m_dwgSourceFrameIndexes.find(receiptSource.m_handle);
        if (source == m_dwgSourceFrameIndexes.cend() ||
            source->second >= m_dwgSourceFrameLedger.size()) {
          return false;
        }
        const DRW_DwgFrameCoverageEntry &ledger =
            m_dwgSourceFrameLedger[source->second];
        return ledger.m_handle == receiptSource.m_handle &&
               ledger.m_sourceOffset == receiptSource.m_sourceOffset &&
               ledger.m_sourceMapOrdinal == receiptSource.m_sourceMapOrdinal &&
               ledger.m_sourceOffsetSpace == receiptSource.m_sourceOffsetSpace;
      };
  const auto sameReceiptSource = [](const DRW_DwgSourceFrame &source,
                                    const DRW_DwgFramePublication &receipt) {
    return source.m_handle == receipt.m_handle &&
           source.m_sourceOffset == receipt.m_sourceOffset &&
           source.m_sourceMapOrdinal == receipt.m_sourceMapOrdinal &&
           source.m_sourceOffsetSpace == receipt.m_sourceOffsetSpace &&
           source.m_hasSourceLocation == receipt.m_hasSourceLocation;
  };
  const auto receiptDisposition =
      [this](const DRW_DwgSourceFrame &receiptSource)
      -> std::optional<DRW_DwgFrameDisposition> {
    const auto source = m_dwgSourceFrameIndexes.find(receiptSource.m_handle);
    if (source == m_dwgSourceFrameIndexes.cend() ||
        source->second >= m_dwgSourceFrameLedger.size()) {
      return std::nullopt;
    }
    return m_dwgSourceFrameLedger[source->second].m_disposition;
  };
  const auto receiptPublished = [this](
                                    const DRW_DwgSourceFrame &receiptSource) {
    const auto source = m_dwgSourceFrameIndexes.find(receiptSource.m_handle);
    return source != m_dwgSourceFrameIndexes.cend() &&
           source->second < m_dwgSourceFrameLedger.size() &&
           m_dwgSourceFrameLedger[source->second].m_disposition ==
               DRW_DwgFrameDisposition::Published &&
           m_dwgSourceFrameLedger[source->second].m_publicationCount == 1u;
  };
  if (blockReachability != nullptr) {
    bool validReachability =
        blockReachability->m_complete &&
        blockReachability->m_version == publication.m_version &&
        publication.m_version >= DRW::AC1018 &&
        publication.m_resolvedType == dwgType::BLOCK &&
        publication.m_isEntity &&
        sameReceiptSource(blockReachability->m_block, publication) &&
        matchesLedgerSource(blockReachability->m_blockRecord) &&
        matchesLedgerSource(blockReachability->m_block) &&
        matchesLedgerSource(blockReachability->m_endBlock) &&
        receiptPublished(blockReachability->m_blockRecord) &&
        receiptDisposition(blockReachability->m_block) ==
            DRW_DwgFrameDisposition::Staged &&
        receiptDisposition(blockReachability->m_endBlock) ==
            DRW_DwgFrameDisposition::Staged &&
        blockReachability->m_blockRecord.m_handle != publication.m_handle &&
        blockReachability->m_endBlock.m_handle != publication.m_handle &&
        blockReachability->m_endBlock.m_handle !=
            blockReachability->m_blockRecord.m_handle;
    std::unordered_set<std::uint32_t> entityHandles;
    if (validReachability) {
      try {
        entityHandles.reserve(blockReachability->m_entities.size());
        for (const DRW_DwgSourceFrame &entity : blockReachability->m_entities) {
          if (!matchesLedgerSource(entity) || !receiptPublished(entity) ||
              entity.m_handle == publication.m_handle ||
              entity.m_handle == blockReachability->m_blockRecord.m_handle ||
              entity.m_handle == blockReachability->m_endBlock.m_handle ||
              !entityHandles.insert(entity.m_handle).second) {
            validReachability = false;
            break;
          }
        }
      } catch (...) {
        validReachability = false;
      }
    }
    if (!validReachability) {
      (void)markDwgFrameOutcome(frameSource, DRW_DwgFrameDisposition::Failed,
                                DRW_DwgFrameCoverageReason::ReceiptFailure);
      return false;
    }
  }
  try {
    intfa.addDwgFramePublication(publication);
    if (dictionaryMembership != nullptr)
      intfa.addDwgDictionaryMembership(*dictionaryMembership);
    if (dictionaryWithDefaultMembership != nullptr)
      intfa.addDwgDictionaryWithDefaultMembership(
          *dictionaryWithDefaultMembership);
    if (typedReference != nullptr)
      intfa.addDwgTypedReference(*typedReference);
    if (blockReachability != nullptr)
      intfa.addDwgBlockReachability(*blockReachability);
    if (groupMembership != nullptr)
      intfa.addDwgGroupMembership(*groupMembership);
    if (sortEntsMembership != nullptr)
      intfa.addDwgSortEntsMembership(*sortEntsMembership);
    if (fieldListMembership != nullptr)
      intfa.addDwgFieldListMembership(*fieldListMembership);
    if (fieldPayloadReceipt != nullptr)
      intfa.addDwgFieldPayloadReceipt(*fieldPayloadReceipt);
    if (fieldOutputs.field != nullptr)
      intfa.addField(*fieldOutputs.field);
    if (fieldOutputs.fieldList != nullptr)
      intfa.addFieldList(*fieldOutputs.fieldList);
    if (fieldOutputs.rawObject != nullptr)
      intfa.addUnsupportedObject(*fieldOutputs.rawObject);
  } catch (...) {
    (void)markDwgFrameOutcome(frameSource, DRW_DwgFrameDisposition::Failed,
                              DRW_DwgFrameCoverageReason::CallbackException);
    return false;
  }
  return markDwgFrameOutcome(frameSource, DRW_DwgFrameDisposition::Published,
                             DRW_DwgFrameCoverageReason::ReceiptPublished);
}

void dwgReader::finalizeDwgFrameCoverage(DRW_Interface &intfa,
                                         bool readCompleted) {
  if (m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::NotAvailable ||
      m_dwgFrameCoveragePublished) {
    return;
  }

  for (DRW_DwgFrameCoverageEntry &entry : m_dwgSourceFrameLedger) {
    if (entry.m_disposition == DRW_DwgFrameDisposition::Pending ||
        entry.m_disposition == DRW_DwgFrameDisposition::Deferred ||
        entry.m_disposition == DRW_DwgFrameDisposition::Staged) {
      entry.m_disposition = DRW_DwgFrameDisposition::Unresolved;
      entry.m_reason = readCompleted
                           ? DRW_DwgFrameCoverageReason::FinalizationUnresolved
                           : DRW_DwgFrameCoverageReason::PhaseAborted;
    }
  }

  DRW_DwgFrameCoverageReport report;
  report.m_entries = m_dwgSourceFrameLedger;
  report.m_complete =
      readCompleted && !m_dwgFrameCoverageIntegrityViolation &&
      std::all_of(report.m_entries.cbegin(), report.m_entries.cend(),
                  [](const DRW_DwgFrameCoverageEntry &entry) {
                    return entry.m_disposition ==
                               DRW_DwgFrameDisposition::Published &&
                           entry.m_publicationCount == 1;
                  });
  report.m_status = report.m_complete
                        ? DRW_DwgFrameCoverageStatus::FinalizedComplete
                        : DRW_DwgFrameCoverageStatus::FinalizedPartial;
  m_dwgFrameCoverageStatus = report.m_status;
  m_dwgFrameCoveragePublished = true;
  intfa.addDwgFrameCoverageReport(report);
}

void dwgReader::finalizeDwgFrameCoverageNoThrow(DRW_Interface &intfa,
                                                bool readCompleted) noexcept {
  try {
    finalizeDwgFrameCoverage(intfa, readCompleted);
  } catch (...) {
    if (m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable) {
      m_dwgFrameCoverageIntegrityViolation = true;
      m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::FinalizedPartial;
      m_dwgFrameCoveragePublished = true;
    }
  }
}

namespace {

DRW_DwgFrameOffsetSpace
frameOffsetSpace(DwgIntegrityAddressSpace offsetSpace) noexcept {
  switch (offsetSpace) {
  case DwgIntegrityAddressSpace::PhysicalFile:
    return DRW_DwgFrameOffsetSpace::PhysicalFile;
  case DwgIntegrityAddressSpace::DecodedBuffer:
    return DRW_DwgFrameOffsetSpace::DecodedBuffer;
  case DwgIntegrityAddressSpace::None:
  default:
    return DRW_DwgFrameOffsetSpace::Unknown;
  }
}

bool asciiCaseEqualsAt(const std::string &value, std::size_t offset,
                       const char *expected, std::size_t length) noexcept {
  if (offset > value.size() || length > value.size() - offset)
    return false;
  for (std::size_t index = 0; index < length; ++index) {
    unsigned char actual =
        static_cast<unsigned char>(value[offset + index]);
    unsigned char wanted = static_cast<unsigned char>(expected[index]);
    if (actual >= static_cast<unsigned char>('a') &&
        actual <= static_cast<unsigned char>('z'))
      actual = static_cast<unsigned char>(actual - 'a' + 'A');
    if (wanted >= static_cast<unsigned char>('a') &&
        wanted <= static_cast<unsigned char>('z'))
      wanted = static_cast<unsigned char>(wanted - 'a' + 'A');
    if (actual != wanted)
      return false;
  }
  return true;
}

bool isModelSpaceBlockRecordName(const std::string &name) {
  constexpr char modelSpaceName[] = "*MODEL_SPACE";
  return name.size() == sizeof(modelSpaceName) - 1u &&
         asciiCaseEqualsAt(name, 0u, modelSpaceName,
                           sizeof(modelSpaceName) - 1u);
}

bool isPaperSpaceBlockRecordName(const std::string &name) {
  constexpr char paperSpaceName[] = "*PAPER_SPACE";
  constexpr std::size_t paperSpaceNameLength = sizeof(paperSpaceName) - 1u;
  if (name.size() == paperSpaceNameLength)
    return asciiCaseEqualsAt(name, 0u, paperSpaceName,
                             paperSpaceNameLength);

  // AutoCAD names subsequent paper-space layouts *PAPER_SPACE0,
  // *PAPER_SPACE1, and so on.
  if (name.size() <= paperSpaceNameLength ||
      !asciiCaseEqualsAt(name, 0u, paperSpaceName, paperSpaceNameLength))
    return false;
  for (std::size_t index = paperSpaceNameLength; index < name.size(); ++index) {
    const unsigned char digit = static_cast<unsigned char>(name[index]);
    if (digit < static_cast<unsigned char>('0') ||
        digit > static_cast<unsigned char>('9'))
      return false;
  }
  return true;
}

// Run only the common OBJECTS header parser for an opaque carrier.  The
// AC1027 DataStorage bit belongs to that header, so keeping this probe on
// DRW_TableEntry avoids a second, drift-prone bit layout implementation.
struct RawObjectHeaderProbe final : public DRW_TableEntry {
  bool parseCommon(DRW::Version version, dwgBuffer *buffer,
                   std::uint32_t bodyBitSize) {
    return DRW_TableEntry::parseDwg(version, buffer, nullptr, bodyBitSize);
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buffer,
                std::uint32_t bodyBitSize = 0) override {
    return parseCommon(version, buffer, bodyBitSize);
  }
};

[[maybe_unused]] bool rawObjectHasDataStorage(DRW::Version version,
                             std::vector<std::uint8_t> &bytes,
                             std::uint32_t bodyBitSize,
                             DRW_TextCodec *decoder) {
  if (version <= DRW::AC1024 || bytes.empty() || decoder == nullptr)
    return false;

  dwgBuffer probeBuffer(bytes.data(), bytes.size(), decoder);
  RawObjectHeaderProbe probe;
  if (!probe.parseCommon(version, &probeBuffer, bodyBitSize) ||
      !probeBuffer.isGood())
    return false;
  return probe.hasDataStorageBinaryData();
}

} // namespace

bool drw_detail::isSpaceBlockRecordName(const std::string &name) {
  return isModelSpaceBlockRecordName(name) ||
         isPaperSpaceBlockRecordName(name);
}

void dwgReader::normalizeEntitySpaceFromCurrentBlock(DRW_Entity &entity) {
  const bool ordinaryBlockEntity =
      entity.eType != DRW::ATTRIB && entity.eType != DRW::SEQEND &&
      entity.eType != DRW::VERTEX;
  if (!ordinaryBlockEntity || rawBlockEntityOwner == DRW::NoHandle)
    return;

  const bool ownerMatchesCurrentScope =
      expectedBlockEntityOwner != DRW::NoHandle
          ? entity.parentHandle == expectedBlockEntityOwner
          : ownerlessSpaceWalk && entity.parentHandle == DRW::NoHandle;
  if (!ownerMatchesCurrentScope)
    return;

  const auto record = blockRecordmap.find(rawBlockEntityOwner);
  if (record == blockRecordmap.end() || record->second == nullptr)
    return;

  const std::string &blockName = record->second->name;
  if (isPaperSpaceBlockRecordName(blockName))
    entity.space = DRW::PaperSpace;
  else if (isModelSpaceBlockRecordName(blockName))
    entity.space = DRW::ModelSpace;
}

void dwgReader::inheritCompoundEntitySpace(
    DRW_Entity &child, const DRW_Entity &parentEntity) noexcept {
  const bool insertAttribute = child.eType == DRW::ATTRIB &&
                               parentEntity.eType == DRW::INSERT;
  const bool polylineVertex = child.eType == DRW::VERTEX &&
                              parentEntity.eType == DRW::POLYLINE;
  if (insertAttribute || polylineVertex)
    child.space = parentEntity.space;
}

bool dwgReader::hasPendingCompoundStateForBlock(
    const DRW_Block_Record &block) const {
  const auto containsEntity = [&block](std::uint32_t handle) {
    return std::find(block.entMap.cbegin(), block.entMap.cend(), handle) !=
           block.entMap.cend();
  };
  const auto belongsToBlock = [&block](const DRW_Entity &entity) {
    return std::find(block.entMap.cbegin(), block.entMap.cend(),
                     entity.handle) != block.entMap.cend() ||
           entity.parentHandle == block.handle ||
           (entity.parentHandle == DRW::NoHandle &&
            isSpaceBlockRecordName(block.name));
  };
  return std::any_of(m_pendingInsertStates.cbegin(),
                     m_pendingInsertStates.cend(),
                     [&belongsToBlock](const auto &item) {
                       return belongsToBlock(item.second.entity);
                     }) ||
         std::any_of(m_pendingPolylineStates.cbegin(),
                     m_pendingPolylineStates.cend(),
                     [&belongsToBlock](const auto &item) {
                       return belongsToBlock(item.second.entity);
                     }) ||
         std::any_of(
             m_orphanAttribStates.cbegin(), m_orphanAttribStates.cend(),
             [&containsEntity](const auto &item) {
               return std::any_of(
                   item.second.attributes.cbegin(),
                   item.second.attributes.cend(),
                   [&containsEntity](const StagedAttribState &attribute) {
                     return attribute.entity != nullptr &&
                            containsEntity(attribute.entity->handle);
                   });
             }) ||
         std::any_of(m_orphanPolylineVertexStates.cbegin(),
                     m_orphanPolylineVertexStates.cend(),
                     [&containsEntity](const auto &item) {
                       return std::any_of(
                           item.second.vertices.cbegin(),
                           item.second.vertices.cend(),
                           [&containsEntity](const StagedVertexState &vertex) {
                             return containsEntity(vertex.entity.handle);
                           });
                     }) ||
         std::any_of(m_stagedSeqEnds.cbegin(), m_stagedSeqEnds.cend(),
                     [&containsEntity](const auto &item) {
                       return containsEntity(item.first);
                     });
}

bool readDwgClassStringFooter(dwgBuffer &buffer, std::uint64_t footerEndBit,
                              std::uint64_t &stringStartBit,
                              std::uint64_t &stringSize) {
  const std::uint64_t savedPosition = buffer.getPosition();
  const std::uint8_t savedBitPos = buffer.getBitPos();
  std::uint64_t totalBits = 0;
  if (!dwgSafety::multiply(buffer.size(), 8, totalBits) ||
      footerEndBit >= totalBits)
    return false;

  auto restore = [&]() {
    buffer.setPosition(savedPosition);
    buffer.setBitPos(savedBitPos);
  };
  auto seekBits = [&](std::uint64_t bitPosition) {
    if (bitPosition >= totalBits || !buffer.setPosition(bitPosition >> 3))
      return false;
    const auto bitPos = static_cast<std::uint8_t>(bitPosition & 7);
    buffer.setBitPos(bitPos);
    return buffer.isGood() && buffer.getPosition() == (bitPosition >> 3) &&
           buffer.getBitPos() == bitPos;
  };

  std::uint64_t cursor = footerEndBit;
  if (!seekBits(cursor)) {
    restore();
    return false;
  }
  buffer.getBit(); // String stream presence bit.
  if (!buffer.isGood() || cursor < 16) {
    restore();
    return false;
  }
  cursor -= 16;
  if (!seekBits(cursor)) {
    restore();
    return false;
  }
  std::uint64_t encodedSize = buffer.getRawShort16();
  if (!buffer.isGood()) {
    restore();
    return false;
  }
  if ((encodedSize & 0x8000U) != 0) {
    encodedSize &= 0x7FFFU;
    if (cursor < 16) {
      restore();
      return false;
    }
    cursor -= 16;
    if (!seekBits(cursor)) {
      restore();
      return false;
    }
    const std::uint64_t highSize = buffer.getRawShort16();
    if (!buffer.isGood()) {
      restore();
      return false;
    }
    encodedSize |= highSize << 15;
  }
  if (encodedSize > cursor) {
    restore();
    return false;
  }
  cursor -= encodedSize;
  if (!seekBits(cursor)) {
    restore();
    return false;
  }
  stringStartBit = cursor;
  stringSize = encodedSize;
  return true;
}

bool dwgReader::recordSourceCodePage(std::uint16_t id, bool present,
                                     bool applyPrimaryCodec) {
  DwgSourceCodePage staged;
  staged.present = present;
  staged.rawId = present ? id : 0;
  staged.primaryText = applyPrimaryCodec;

  const auto resetToVersionDefault = [this, applyPrimaryCodec]() {
    try {
      DRW_TextCodec candidate;
      candidate.setVersion(version, false);
      if (applyPrimaryCodec)
        candidate.setCodePage("ANSI_1252", false);
      candidate.swap(decoder);
      return true;
    } catch (...) {
      return false;
    }
  };

  if (!present || id == 0 || id == 0xff) {
    // A reader instance is normally single-use, but keeping this explicit
    // makes retries and test probes fail-safe: an undefined envelope must not
    // reuse a byte codec captured from an earlier document.
    if (!resetToVersionDefault())
      return false;
    m_sourceCodePage = std::move(staged);
    return true;
  }

  const char *name = dwgCodePageName(id);
  if (name == nullptr) {
    // Keep the version-selected decoder for unknown code pages. The raw id is
    // preserved for callers, but is not a codec support claim and cannot be
    // emitted as $DWGCODEPAGE.
    DRW_DBG("unsupported DWG source codepage id= ");
    DRW_DBG(id);
    DRW_DBG("; using version-selected decoder\n");
    if (!resetToVersionDefault())
      return false;
    m_sourceCodePage = std::move(staged);
    return true;
  }

  try {
    // Configure a complete candidate first.  This keeps both decoder state
    // and source metadata unchanged if a codec allocation fails halfway
    // through configuration.
    DRW_TextCodec candidate;
    candidate.setVersion(version, false);
    candidate.setByteCodePage(name);
    if (applyPrimaryCodec)
      candidate.setCodePage(name, false);
    candidate.swap(decoder);
  } catch (...) {
    return false;
  }

  staged.name = name;
  staged.recognized = true;
  m_sourceCodePage = std::move(staged);
  DRW_DBG("source codepage id= ");
  DRW_DBG(id);
  DRW_DBG(" name= ");
  DRW_DBG(name);
  DRW_DBG("\n");
  return true;
}

// DWG file-header codepage id -> DRW_TextCodec ANSI name (libreDWG
// codepages.h:35-82). Only codec-recognized names are mapped; unknown/rare ids
// (UTF-16, Johab, CP866, US-ASCII, ...) return nullptr so the caller keeps the
// ANSI_1252 default. 31 (GB2312) maps to its CP936 superset.
const char *dwgCodePageName(std::uint16_t cp) {
  switch (cp) {
  case dwgCP::ANSI_1250:
    return "ANSI_1250";
  case dwgCP::ANSI_1251:
    return "ANSI_1251";
  case dwgCP::ANSI_1252:
    return "ANSI_1252";
  case dwgCP::GBK_CP936:
    return "ANSI_936";
  case dwgCP::ANSI_1253:
    return "ANSI_1253";
  case dwgCP::ANSI_1254:
    return "ANSI_1254";
  case dwgCP::ANSI_1255:
    return "ANSI_1255";
  case dwgCP::ANSI_1256:
    return "ANSI_1256";
  case dwgCP::ANSI_1257:
    return "ANSI_1257";
  case dwgCP::ANSI_874:
    return "ANSI_874";
  case dwgCP::SHIFT_JIS:
    return "ANSI_932";
  case dwgCP::GBK:
    return "ANSI_936";
  case dwgCP::KOREAN_WANSUNG:
    return "ANSI_949";
  case dwgCP::BIG5:
    return "ANSI_950";
  case dwgCP::ANSI_1258:
    return "ANSI_1258";
  default:
    return nullptr;
  }
}

std::uint16_t dwgCodePageId(const char *name) {
  if (name == nullptr)
    return 30;
  // Round-trip set: map back exactly the names dwgCodePageName() emits.
  // 31 (GB2312) and 39 both resolve to "ANSI_936"; pick 39 (Simplified
  // Chinese / GBK superset) for the inverse direction.
  const std::string n(name);
  if (n == "ANSI_1250")
    return 28;
  if (n == "ANSI_1251")
    return 29;
  if (n == "ANSI_1252")
    return 30;
  if (n == "ANSI_1253")
    return 32;
  if (n == "ANSI_1254")
    return 33;
  if (n == "ANSI_1255")
    return 34;
  if (n == "ANSI_1256")
    return 35;
  if (n == "ANSI_1257")
    return 36;
  if (n == "ANSI_874")
    return 37;
  if (n == "ANSI_932")
    return 38;
  if (n == "ANSI_936")
    return 39;
  if (n == "ANSI_949")
    return 40;
  if (n == "ANSI_950")
    return 41;
  if (n == "ANSI_1258")
    return 44;
  return 30; // fallback
}

std::string decodeEedString(std::uint16_t cp, const std::string &raw,
                            DRW_TextCodec *fallback, DRW::Version eedVersion) {
  // ODA-produced R13/R14 EED controls contain codepage 45 with UTF-8 bytes,
  // including non-ASCII characters confirmed after producer reopen. Restrict
  // this to common EED on those revisions; header and XRECORD mappings are
  // separate profiles. Malformed UTF-8 retains the codec's loss observations.
  if (cp == 45u && (eedVersion == DRW::AC1012 || eedVersion == DRW::AC1014)) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1015, false);
    codec.setCodePage("UTF-8", false);
    std::string result = codec.toUtf8(raw);
    if (fallback != nullptr)
      fallback->mergeDecodeIssues(codec.accumulatedDecodeIssues());
    return result;
  }
  const char *name = dwgCodePageName(cp);
  // Keep the established tolerant decoder/result. A declared per-value
  // profile that is unknown or maps many-to-one cannot become an exact
  // source-text certificate merely because its result looks legitimate.
  const std::uint32_t profileIssue = name == nullptr
      ? DRW::dxfTextIssueMask(DRW::DxfTextIssue::UnknownCodePage)
      : dwgCodePageId(name) != cp
          ? DRW::dxfTextIssueMask(DRW::DxfTextIssue::CompatibilityCodePage)
          : 0u;
  if (raw.empty()) {
    if (fallback != nullptr)
      fallback->mergeDecodeIssues(profileIssue);
    return std::string{};
  }
  if (name != nullptr) {
    // Build an AC1015-bound codec so setCodePage() selects the table
    // converter for `name` (the AC1021+ branch would pick UTF-16 instead).
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1015, /*dxfFormat=*/false);
    codec.setCodePage(name, /*dxfFormat=*/false);
    std::string result = codec.toUtf8(raw);
    if (fallback != nullptr)
      fallback->mergeDecodeIssues(profileIssue | codec.accumulatedDecodeIssues());
    return result;
  }
  if (fallback != nullptr)
    fallback->mergeDecodeIssues(profileIssue);
  return fallback ? fallback->toUtf8(raw) : raw;
}

namespace {

void appendUtf8(std::uint32_t codePoint, std::string &output) {
  if (codePoint <= 0x7FU) {
    output.push_back(static_cast<char>(codePoint));
  } else if (codePoint <= 0x7FFU) {
    output.push_back(static_cast<char>(0xC0U | (codePoint >> 6)));
    output.push_back(static_cast<char>(0x80U | (codePoint & 0x3FU)));
  } else if (codePoint <= 0xFFFFU) {
    output.push_back(static_cast<char>(0xE0U | (codePoint >> 12)));
    output.push_back(static_cast<char>(0x80U | ((codePoint >> 6) & 0x3FU)));
    output.push_back(static_cast<char>(0x80U | (codePoint & 0x3FU)));
  } else {
    output.push_back(static_cast<char>(0xF0U | (codePoint >> 18)));
    output.push_back(static_cast<char>(0x80U | ((codePoint >> 12) & 0x3FU)));
    output.push_back(static_cast<char>(0x80U | ((codePoint >> 6) & 0x3FU)));
    output.push_back(static_cast<char>(0x80U | (codePoint & 0x3FU)));
  }
}

bool decodeEedUtf16(const std::vector<std::uint8_t> &bytes,
                    std::string &output) {
  if ((bytes.size() & 1U) != 0)
    return false;

  std::string decoded;
  if (bytes.size() >
          static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
      !DRW::reserve(decoded, static_cast<int>(bytes.size())))
    return false;
  for (std::size_t i = 0; i < bytes.size(); i += 2) {
    const std::uint16_t unit = static_cast<std::uint16_t>(bytes[i]) |
                               (static_cast<std::uint16_t>(bytes[i + 1]) << 8);
    std::uint32_t codePoint = unit;
    if (unit >= 0xD800U && unit <= 0xDBFFU) {
      if (i + 3 >= bytes.size())
        return false;
      const std::uint16_t low = static_cast<std::uint16_t>(bytes[i + 2]) |
                                (static_cast<std::uint16_t>(bytes[i + 3]) << 8);
      if (low < 0xDC00U || low > 0xDFFFU)
        return false;
      codePoint = 0x10000U +
                  ((static_cast<std::uint32_t>(unit) - 0xD800U) << 10) +
                  (static_cast<std::uint32_t>(low) - 0xDC00U);
      i += 2;
    } else if (unit >= 0xDC00U && unit <= 0xDFFFU) {
      return false;
    }
    appendUtf8(codePoint, decoded);
  }
  output = std::move(decoded);
  return true;
}

bool readEedRawHandle(dwgBuffer &buffer, std::uint64_t &ref) {
  std::uint8_t bytes[8]{};
  if (!buffer.getBytes(bytes, sizeof(bytes)))
    return false;
  ref = 0;
  for (const std::uint8_t byte : bytes)
    ref = (ref << 8) | byte;
  return true;
}

bool readEedRawHandleLE(dwgBuffer &buffer, std::uint64_t &ref) {
  std::uint8_t bytes[8]{};
  if (!buffer.getBytes(bytes, sizeof(bytes)))
    return false;
  ref = 0;
  for (std::size_t index = 0; index < sizeof(bytes); ++index)
    ref |= static_cast<std::uint64_t>(bytes[index]) << (index * 8U);
  return true;
}

bool eedCurrentBit(const dwgBuffer &buffer, std::uint64_t &bitPosition) {
  return dwgSafety::bitPosition(buffer.getPosition(), buffer.getBitPos(),
                                bitPosition);
}

bool eedHasBits(const dwgBuffer &buffer, std::uint64_t endBit,
                std::uint64_t count) {
  std::uint64_t current = 0;
  return eedCurrentBit(buffer, current) && current <= endBit
      && count <= endBit - current;
}

bool readEedBitShort(dwgBuffer &buffer, std::uint64_t endBit,
                     std::uint16_t &value) {
  if (!eedHasBits(buffer, endBit, 2))
    return false;
  dwgBuffer probe = buffer.forkIndependent();
  const std::uint8_t selector = probe.get2Bits();
  if (!probe.isGood())
    return false;
  const std::uint64_t bits = selector == 0 ? 18u : selector == 1 ? 10u : 2u;
  if (!eedHasBits(buffer, endBit, bits))
    return false;
  value = buffer.getBitShort();
  return buffer.isGood();
}

bool readEedHandle(dwgBuffer &buffer, std::uint64_t endBit, dwgHandle &value) {
  if (!eedHasBits(buffer, endBit, 8))
    return false;
  dwgBuffer probe = buffer.forkIndependent();
  const dwgHandle parsed = probe.getHandle();
  std::uint64_t current = 0;
  if (!probe.isGood() || !eedCurrentBit(probe, current)
      || current > endBit)
    return false;
  buffer = probe;
  value = parsed;
  return true;
}

bool readEedBytes(dwgBuffer &buffer, std::uint64_t endBit, std::uint8_t *data,
                  std::size_t size) {
  std::uint64_t bits = 0;
  if (!dwgSafety::multiply(static_cast<std::uint64_t>(size), 8, bits) ||
      !eedHasBits(buffer, endBit, bits))
    return false;
  return size == 0 || (buffer.getBytes(data, size) && buffer.isGood());
}

} // namespace

// Inspect only the selected single physical EED chunk, independently of the
// live parser cursor. The caller supplies the same CRC-checked LINE frame.
// No item payload is allocated or interpreted and no source cursor is moved.
bool drw_detail::singleLineEedAppId(dwgBuffer &source, std::uint64_t endBit,
                        std::uint32_t expectedHandle,
                        std::uint32_t &appId) {
  dwgBuffer probe = source.forkIndependent();
  if (probe.getObjType(DRW::AC1024) != dwgType::LINE || !probe.isGood())
    return false;
  dwgHandle entity;
  if (!readEedHandle(probe, endBit, entity) || entity.ref64 != expectedHandle)
    return false;
  std::uint16_t bytes = 0;
  if (!readEedBitShort(probe, endBit, bytes) || bytes == 0u)
    return false;
  dwgHandle reference;
  if (!readEedHandle(probe, endBit, reference) || reference.rawCode != DRW::DwgHardPointer
      || reference.size != 1u || reference.ref == 0u
      || reference.ref64 != reference.ref)
    return false;
  const std::uint64_t bits = static_cast<std::uint64_t>(bytes) * 8u;
  if (!eedHasBits(probe, endBit, bits)
      || !probe.moveBitPos(static_cast<std::int32_t>(bits)))
    return false;
  std::uint16_t terminator = 0;
  if (!readEedBitShort(probe, endBit, terminator) || terminator != 0u)
    return false;
  appId = reference.ref;
  return true;
}

namespace {

template <typename... Args>
bool appendEedItem(DwgEedChunk &chunk, std::uint32_t &totalItems,
                   Args &&...args) {
  if (chunk.items.size() >= dwgSafety::MaxEedItems ||
      totalItems >= dwgSafety::MaxEedTotalItems)
    return false;
  try {
    chunk.items.emplace_back(std::forward<Args>(args)...);
  } catch (...) {
    return false;
  }
  ++totalItems;
  return true;
}

} // namespace

bool readDwgEed(DRW::Version version, dwgBuffer &buffer,
                std::vector<DwgEedChunk> &chunks, std::uint64_t endBit) {
  try {
    std::vector<DwgEedChunk> staged;
    std::uint32_t totalItems = 0;
    while (true) {
      std::uint16_t dataSize = 0;
      if (!readEedBitShort(buffer, endBit, dataSize)) {
        DRW_DBG("readDwgEed: invalid or truncated size at bit ");
        DRW_DBG(buffer.getPosition() * 8u + buffer.getBitPos());
        DRW_DBG(" end="); DRW_DBG(endBit); DRW_DBG("\n");
        return false;
      }
      if (dataSize == 0)
        break;
      if (staged.size() >= dwgSafety::MaxEedChunks)
        return false;

      dwgHandle appHandle;
      if (!readEedHandle(buffer, endBit, appHandle)) {
        DRW_DBG("readDwgEed: invalid or truncated APPID handle at bit ");
        DRW_DBG(buffer.getPosition() * 8u + buffer.getBitPos());
        DRW_DBG(" end="); DRW_DBG(endBit); DRW_DBG("\n");
        return false;
      }
      std::vector<std::uint8_t> data;
      if (!DRW::resize(data, static_cast<int>(dataSize)))
        return false;
      if (!readEedBytes(buffer, endBit, data.data(), data.size())) {
        DRW_DBG("readDwgEed: item bytes exceed stream at bit ");
        DRW_DBG(buffer.getPosition() * 8u + buffer.getBitPos());
        DRW_DBG(" dataSize="); DRW_DBG(dataSize);
        DRW_DBG(" end="); DRW_DBG(endBit); DRW_DBG("\n");
        return false;
      }

      DwgEedChunk chunk;
      chunk.appHandle = appHandle.ref;
      dwgBuffer itemBuffer(data.data(), data.size(), buffer.decoder);
      while (itemBuffer.numRemainingBytes() > 0) {
        const std::uint8_t code = itemBuffer.getRawChar8();
        if (!itemBuffer.isGood())
          return false;

        DRW_DBG("readDwgEed: item code="); DRW_DBG(static_cast<int>(code));
        DRW_DBG(" remaining="); DRW_DBG(itemBuffer.numRemainingBytes());
        DRW_DBG("\n");

        switch (code) {
        case 0: {
          std::string value;
          if (version > DRW::AC1018) {
            if (itemBuffer.numRemainingBytes() < 2)
              return false;
            const std::uint16_t charCount = itemBuffer.getRawShort16();
            const std::uint64_t byteCount =
                static_cast<std::uint64_t>(charCount) * 2U;
            if (!itemBuffer.isGood() ||
                byteCount >
                    static_cast<std::uint64_t>(itemBuffer.numRemainingBytes()))
              return false;
            std::vector<std::uint8_t> bytes;
            if (!DRW::resize(bytes, static_cast<int>(byteCount)))
              return false;
            if (!itemBuffer.getBytes(bytes.data(), bytes.size()) ||
                !decodeEedUtf16(bytes, value))
              return false;
          } else {
            if (itemBuffer.numRemainingBytes() < 3)
              return false;
            const std::uint8_t length = itemBuffer.getRawChar8();
            const std::uint16_t codePage = itemBuffer.getBERawShort16();
            if (!itemBuffer.isGood() || length > itemBuffer.numRemainingBytes())
              return false;
            std::string raw;
            if (!DRW::resize(raw, static_cast<int>(length)))
              return false;
            if (length > 0 &&
                !itemBuffer.getBytes(
                    reinterpret_cast<std::uint8_t *>(raw.data()), length))
              return false;
            value = decodeEedString(codePage, raw, itemBuffer.decoder, version);
          }
          if (!appendEedItem(chunk, totalItems, 1000, std::move(value)))
            return false;
          break;
        }
        case 2: {
          if (itemBuffer.numRemainingBytes() < 1)
            return false;
          const std::uint8_t control = itemBuffer.getRawChar8();
          if (!itemBuffer.isGood() || control > 1)
            return false;
          if (!appendEedItem(chunk, totalItems, 1002,
                             std::string(control == 0 ? "{" : "}")))
            return false;
          break;
        }
        case 3: {
          if (itemBuffer.numRemainingBytes() < 8)
            return false;
          std::uint64_t ref = 0;
          if (!readEedRawHandleLE(itemBuffer, ref))
            return false;
          const std::size_t index = chunk.items.size();
          char text[24]{};
          std::snprintf(text, sizeof(text), "%llX",
                        static_cast<unsigned long long>(ref));
          if (!appendEedItem(chunk, totalItems, 1003, std::string{text}, true))
            return false;
          chunk.items.back().setDwgRawLayerReference(ref, version);
          // EED layer references are always eight bytes on disk. Keep
          // a valid wide reference even though the in-memory layer map
          // is currently keyed by 32-bit DWG handles.
          if (ref <= std::numeric_limits<std::uint32_t>::max())
            chunk.layerRefs.push_back({index, static_cast<std::uint32_t>(ref)});
          break;
        }
        case 4: {
          if (itemBuffer.numRemainingBytes() < 1)
            return false;
          const std::uint8_t length = itemBuffer.getRawChar8();
          if (!itemBuffer.isGood() || length > itemBuffer.numRemainingBytes())
            return false;
          std::vector<std::uint8_t> value;
          if (!DRW::resize(value, static_cast<int>(length)))
            return false;
          if (length > 0 && !itemBuffer.getBytes(value.data(), value.size()))
            return false;
          if (!appendEedItem(chunk, totalItems, 1004, std::move(value)))
            return false;
          break;
        }
        case 5: {
          if (itemBuffer.numRemainingBytes() < 8)
            return false;
          std::uint64_t ref = 0;
          if (!readEedRawHandle(itemBuffer, ref))
            return false;
          char text[24]{};
          std::snprintf(text, sizeof(text), "%llX",
                        static_cast<unsigned long long>(ref));
          if (!appendEedItem(chunk, totalItems, 1005, std::string{text}))
            return false;
          break;
        }
        case 10:
        case 11:
        case 12:
        case 13: {
          if (itemBuffer.numRemainingBytes() < 24)
            return false;
          DRW_Coord value;
          value.x = itemBuffer.getRawDouble();
          value.y = itemBuffer.getRawDouble();
          value.z = itemBuffer.getRawDouble();
          if (!itemBuffer.isGood())
            return false;
          if (!appendEedItem(chunk, totalItems, 1000 + code, value))
            return false;
          break;
        }
        case 40:
        case 41:
        case 42: {
          if (itemBuffer.numRemainingBytes() < 8)
            return false;
          const double value = itemBuffer.getRawDouble();
          if (!itemBuffer.isGood())
            return false;
          if (!appendEedItem(chunk, totalItems, 1000 + code, value))
            return false;
          break;
        }
        case 70: {
          if (itemBuffer.numRemainingBytes() < 2)
            return false;
          const auto value =
              static_cast<std::int16_t>(itemBuffer.getRawShort16());
          if (!itemBuffer.isGood())
            return false;
          if (!appendEedItem(chunk, totalItems, 1070,
                             static_cast<std::int32_t>(value)))
            return false;
          break;
        }
        case 71: {
          if (itemBuffer.numRemainingBytes() < 4)
            return false;
          const auto value =
              static_cast<std::int32_t>(itemBuffer.getRawLong32());
          if (!itemBuffer.isGood())
            return false;
          if (!appendEedItem(chunk, totalItems, 1071, value))
            return false;
          break;
        }
        default:
          DRW_DBG("readDwgEed: unsupported item code=");
          DRW_DBG(static_cast<int>(code)); DRW_DBG("\n");
          return false;
        }
      }
      if (!itemBuffer.isGood() || itemBuffer.numRemainingBytes() != 0)
        return false;
      staged.push_back(std::move(chunk));
    }
    chunks = std::move(staged);
    return true;
  } catch (...) {
    return false;
  }
}

bool coalesceDwgEedChunksByApp(std::vector<DwgEedChunk> &chunks) {
  try {
    std::vector<DwgEedChunk> logicalGroups;
    logicalGroups.reserve(chunks.size());
    std::unordered_map<std::uint32_t, std::size_t> groupByAppHandle;
    groupByAppHandle.reserve(chunks.size());

    for (DwgEedChunk &chunk : chunks) {
      for (const DwgEedHandleRef &ref : chunk.layerRefs) {
        if (ref.itemIndex >= chunk.items.size())
          return false;
      }

      const auto existing = groupByAppHandle.find(chunk.appHandle);
      if (existing == groupByAppHandle.end()) {
        const std::size_t index = logicalGroups.size();
        logicalGroups.push_back(std::move(chunk));
        groupByAppHandle.emplace(logicalGroups.back().appHandle, index);
        continue;
      }

      DwgEedChunk &logical = logicalGroups[existing->second];
      const std::size_t itemOffset = logical.items.size();
      if (itemOffset > dwgSafety::MaxEedTotalItems
          || chunk.items.size()
              > dwgSafety::MaxEedTotalItems - itemOffset
          || chunk.layerRefs.size()
              > logical.layerRefs.max_size() - logical.layerRefs.size())
        return false;
      logical.items.reserve(itemOffset + chunk.items.size());
      logical.layerRefs.reserve(logical.layerRefs.size()
                                + chunk.layerRefs.size());
      for (const DwgEedHandleRef &ref : chunk.layerRefs) {
        if (ref.itemIndex
            > (std::numeric_limits<std::size_t>::max)() - itemOffset)
          return false;
        logical.layerRefs.push_back({itemOffset + ref.itemIndex,
                                     ref.handleRef});
      }
      for (DRW_Variant &item : chunk.items)
        logical.items.push_back(std::move(item));
    }

    chunks = std::move(logicalGroups);
    return true;
  } catch (...) {
    return false;
  }
}

bool readDwgHandleChecked(dwgBuffer &buffer, std::uint32_t baseHandle,
                          bool offset, dwgHandle &handle) {
  if (!buffer.isGood())
    return false;
  const dwgHandle value =
      offset ? buffer.getOffsetHandle(baseHandle) : buffer.getHandle();
  if (!buffer.isGood())
    return false;
  handle = value;
  return true;
}

bool readDwgHandleList(dwgBuffer &buffer, std::uint32_t baseHandle,
                       std::int32_t count, bool offset,
                       std::vector<std::uint32_t> *refs) {
  if (!dwgSafety::validReactorCount(count)) {
    buffer.invalidate();
    return false;
  }
  const int remaining = buffer.numRemainingBytes();
  if (remaining < 0 || static_cast<std::uint32_t>(count) >
                           static_cast<std::uint32_t>(remaining)) {
    buffer.invalidate();
    return false;
  }

  std::vector<std::uint32_t> staged;
  if (refs != nullptr && !DRW::reserve(staged, count))
    return false;
  for (std::int32_t i = 0; i < count; ++i) {
    dwgHandle value;
    if (!readDwgHandleChecked(buffer, baseHandle, offset, value))
      return false;
    if (refs != nullptr)
      staged.push_back(value.ref);
  }
  if (refs != nullptr)
    *refs = std::move(staged);
  return true;
}

bool dwgReader::checkSentinel(dwgBuffer *buf, enum secEnum::DWGSection sec,
                              bool start) {
  if (buf == nullptr || !buf->isGood())
    return false;
  std::uint8_t readBytes[16];
  for (int i = 0; i < 16; i++) {
    readBytes[i] = buf->getRawChar8();
    DRW_DBGH(readBytes[i]);
    DRW_DBG(" ");
  }
  if (!buf->isGood())
    return false;
  const std::uint8_t *expected = nullptr;
  switch (sec) {
  case secEnum::FILEHEADER:
    if (!start)
      expected = dwgSentinels::FILE_HEADER_END;
    break;
  case secEnum::HEADER:
    expected = start ? dwgSentinels::HEADER_BEGIN : dwgSentinels::HEADER_END;
    break;
  case secEnum::CLASSES:
    expected = start ? dwgSentinels::CLASSES_BEGIN : dwgSentinels::CLASSES_END;
    break;
  default:
    break;
  }
  if (expected != nullptr) {
    for (int i = 0; i < 16; i++) {
      if (readBytes[i] != expected[i]) {
        DRW_DBG("\ncheckSentinel: mismatch at byte ");
        DRW_DBG(i);
        DRW_DBG(" got ");
        DRW_DBGH(readBytes[i]);
        DRW_DBG(" expected ");
        DRW_DBGH(expected[i]);
        DRW_DBG("\n");
        return false;
      }
    }
  }
  return true;
}

bool dwgReader::readDwgClassesTail(dwgBuffer &buffer,
                                   bool &hasCompleteSentinel) {
  hasCompleteSentinel = false;
  const std::uint64_t start = buffer.getPosition();
  if (start > buffer.size())
    return false;

  // Prefer the current eight-byte form, then the two-byte and empirically
  // observed one-byte forms, and finally the R2004 no-tail form. The tracked
  // ordinary_enc_AC1027 source has one byte between its matched CRC and END
  // sentinel. Its meaning is not inferred here. Probe each candidate without
  // poisoning the publishing cursor when a candidate is not the file's
  // actual trailer layout.
  constexpr std::array<std::size_t, 4> candidateSizes = {8, 2, 1, 0};
  for (const std::size_t tailSize : candidateSizes) {
    if (tailSize > buffer.size() - start ||
        buffer.size() - start - tailSize < 16)
      continue;
    dwgBuffer probe = buffer.forkIndependent();
    if (!probe.setPosition(start + tailSize))
      continue;
    probe.setBitPos(0);
    if (!checkSentinel(&probe, secEnum::CLASSES, false) || !probe.isGood())
      continue;
    if (!buffer.setPosition(start + tailSize))
      return false;
    buffer.setBitPos(0);
    hasCompleteSentinel = true;
    return true;
  }

  // Preserve the historical warn-only end-sentinel policy for a malformed or
  // truncated but bounded trailer. The caller skips sentinel inspection when
  // no complete sentinel was found, so a short page cannot poison the cursor.
  if (!buffer.setPosition(start))
    return false;
  buffer.setBitPos(0);
  recordIntegrityDiagnostic(
      DwgIntegritySeverity::Warning,
      DwgIntegrityAddressSpace::DecodedBuffer,
      DwgIntegrityPhase::SectionParser,
      DwgIntegrityCheckKind::PageRange,
      secEnum::CLASSES, -1, "AcDb:Classes");
  return true;
}

/*********** objects map ************************/
/** Note: object map are split in sections with max size 2035?
 *  heach section are 2 bytes size + data bytes + 2 bytes crc
 *  size value are data bytes + 2 and to calculate crc are used
 *  2 bytes size + data bytes
 *  last section are 2 bytes size + 2 bytes crc (size value always 2)
 **/
bool dwgReader::readDwgHandles(dwgBuffer *dbuf, std::uint64_t offset,
                               std::uint64_t size, std::uint64_t locationLimit,
                               DwgIntegrityAddressSpace offsetSpace,
                               std::int32_t sectionDescriptorId) {
  DRW_DBG("\ndwgReader::readDwgHandles\n");
  m_dwgSourceFrameLedger.clear();
  m_dwgSourceFrameIndexes.clear();
  m_dwgFramePhaseSnapshots.clear();
  m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::NotAvailable;
  m_dwgFrameCoverageIntegrityViolation = false;
  m_dwgFrameCoveragePublished = false;
  const auto recordFailure =
      [&](DwgIntegrityCheckKind kind, std::uint64_t location = 0,
          bool hasLocation = false, std::uint64_t expected = 0,
          std::uint64_t observed = 0, bool hasValues = false) {
        DwgIntegrityDiagnostic diagnostic;
        diagnostic.severity = DwgIntegritySeverity::Error;
        diagnostic.offsetSpace = offsetSpace;
        diagnostic.phase = DwgIntegrityPhase::ObjectMap;
        diagnostic.kind = kind;
        diagnostic.logicalSectionId = secEnum::HANDLES;
        diagnostic.sectionDescriptorId = sectionDescriptorId;
        if (hasLocation && offsetSpace != DwgIntegrityAddressSpace::None) {
          diagnostic.fileOffset = location;
          diagnostic.hasFileOffset = true;
        }
        if (hasValues) {
          diagnostic.expected = expected;
          diagnostic.observed = observed;
          diagnostic.hasExpected = true;
          diagnostic.hasObserved = true;
        }
        addIntegrityDiagnostic(std::move(diagnostic));
      };
  if (dbuf == nullptr || size > dwgSafety::MaxBufferSize ||
      size > dbuf->size() || offset > dbuf->size() - size ||
      size > std::numeric_limits<std::size_t>::max()) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, offset, true);
    return false;
  }
  if (!dbuf->setPosition(offset)) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, offset, true);
    return false;
  }

  std::uint64_t maxPos = offset + size;
  DRW_DBG("\nSection HANDLES offset= ");
  DRW_DBG(offset);
  DRW_DBG("\nSection HANDLES size= ");
  DRW_DBG(size);
  DRW_DBG("\nSection HANDLES maxPos= ");
  DRW_DBG(maxPos);

  // Each entry is >= 2 bytes (a 1-byte-minimum modular-char handle delta +
  // a 1-byte-minimum modular-char location delta), so size/2 is a safe
  // upper bound on entry count. Cap the reservation by the aggregate work
  // budget as well: a hostile section must not allocate for more entries
  // than the operation is willing to inspect.
  std::unordered_map<std::uint32_t, objHandle> stagedMap;
  std::unordered_set<std::uint32_t> stagedOffsets;
  std::vector<objHandle> stagedEntries;
  const std::uint64_t budget = static_cast<std::uint64_t>(m_readObjectBudget);
  const std::uint64_t reserveCount = std::min(size / 2, budget);
  if (reserveCount > static_cast<std::uint64_t>(std::numeric_limits<int>::max()) ||
      !DRW::reserve(stagedMap, static_cast<int>(reserveCount)) ||
      !DRW::reserve(stagedOffsets, static_cast<int>(reserveCount)) ||
      !DRW::reserve(stagedEntries, static_cast<int>(reserveCount))) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, offset, true);
    return false;
  }

  std::uint64_t startPos = offset;
  bool end = false;
  bool sawDataGroup = false;
  std::uint16_t terminatorCrc = 0;
  std::vector<std::uint8_t> tmpByteStr;
  /* According to Open Design Specification for .dwg files Version 5.4.1
   * chapter 23.1 (page 251), section list is terminated by empty section
   * (section consisting only of the checksum). When we find, we finish
   * reading sections.
   */
  while (!end) {
    // The group size is part of the group and is followed by a two-byte
    // CRC. Keep both reads inside the HANDLES section boundary; the
    // backing buffer can contain later DWG sections.
    if (startPos > maxPos || maxPos - startPos < 2 ||
        !dbuf->setPosition(startPos)) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    DRW_DBG("\nstart handles section buf->curPosition()= ");
    DRW_DBG(dbuf->getPosition());
    DRW_DBG("\n");
    std::uint16_t pageSize = dbuf->getBERawShort16();
    DRW_DBG("object map section size= ");
    DRW_DBG(pageSize);
    DRW_DBG("\n");
    if (!dbuf->isGood() || pageSize < 2 ||
        pageSize > dwgSafety::MaxHandleMapGroupSize ||
        pageSize > maxPos - startPos - 2) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true, 2,
                    pageSize, true);
      DRW_DBG("object map section size out of range\n");
      return false;
    }
    if (!dbuf->setPosition(startPos)) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    if (!DRW::resize(tmpByteStr, pageSize)) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    if (!dbuf->getBytes(tmpByteStr.data(), pageSize)) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    if (!dbuf->isGood()) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    dwgBuffer buff(tmpByteStr.data(), pageSize, &decoder);
    if (pageSize != 2) {
      sawDataGroup = true;
      if (!buff.setPosition(2)) {
        recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
        return false;
      }
      std::uint64_t lastHandle = 0;
      std::int64_t lastLoc = 0;
      // read data
      while (buff.getPosition() < pageSize) {
        std::uint64_t prevPos = buff.getPosition();
        const std::uint64_t encodedHandleDelta = buff.getUModularChar();
        const std::int64_t locationDelta = buff.getModularChar();
        const bool locationOverflow =
            (locationDelta < 0 &&
             lastLoc <
                 std::numeric_limits<std::int64_t>::min() - locationDelta) ||
            (locationDelta > 0 &&
             lastLoc >
                 std::numeric_limits<std::int64_t>::max() - locationDelta);
        if (!buff.isGood() || buff.getPosition() <= prevPos ||
            encodedHandleDelta == 0 ||
            encodedHandleDelta > std::numeric_limits<std::uint32_t>::max() ||
            lastHandle > std::numeric_limits<std::uint32_t>::max() -
                             encodedHandleDelta ||
            locationOverflow) {
          recordFailure(DwgIntegrityCheckKind::ObjectMapProgress,
                        startPos + prevPos, true);
          return false;
        }
        const auto handleDelta = static_cast<std::uint32_t>(encodedHandleDelta);
        lastHandle += handleDelta;
        lastLoc += locationDelta;
        DRW_DBG("object map lastHandle= ");
        DRW_DBGH(static_cast<std::uint32_t>(lastHandle));
        DRW_DBG(" lastLoc= ");
        DRW_DBG(static_cast<long long>(lastLoc));
        DRW_DBG("\n");
        if (!buff.isGood() || buff.getPosition() <= prevPos) {
          recordFailure(DwgIntegrityCheckKind::ObjectMapProgress,
                        startPos + prevPos, true);
          return false;
        }
        if (lastHandle == 0 || lastLoc < 0 ||
            lastLoc > std::numeric_limits<std::uint32_t>::max() ||
            (locationLimit != std::numeric_limits<std::uint64_t>::max() &&
             static_cast<std::uint64_t>(lastLoc) >= locationLimit)) {
          recordFailure(DwgIntegrityCheckKind::ObjectMapProgress,
                        startPos + prevPos, true);
          return false;
        }
        const auto handleKey = static_cast<std::uint32_t>(lastHandle);
        if (ObjectMap.find(handleKey) != ObjectMap.end() ||
            stagedMap.find(handleKey) != stagedMap.end()) {
          recordFailure(DwgIntegrityCheckKind::ObjectMapProgress,
                        startPos + prevPos, true, 0, handleKey, true);
          DRW_DBG("duplicate object-map handle\n");
          return false;
        }
        const auto objectOffset = static_cast<std::uint32_t>(lastLoc);
        if (!stagedOffsets.insert(objectOffset).second) {
          recordFailure(DwgIntegrityCheckKind::ObjectMapDuplicateOffset,
                        startPos + prevPos, true, 0, objectOffset, true);
          DRW_DBG("duplicate object-map offset\n");
          return false;
        }
        if (!consumeReadObjectBudget()) {
          recordFailure(DwgIntegrityCheckKind::ObjectMapProgress,
                        startPos + prevPos, true,
                        static_cast<std::uint64_t>(m_readObjectBudget),
                        static_cast<std::uint64_t>(m_readObjectCount), true);
          DRW_DBG("object map aggregate budget exhausted\n");
          return false;
        }
        const objHandle entry(0, handleKey, objectOffset,
                              static_cast<std::uint64_t>(stagedEntries.size()),
                              frameOffsetSpace(offsetSpace));
        stagedMap.emplace(handleKey, entry);
        stagedEntries.push_back(entry);
      }
    } else {
      end = true;
    }
    // verify crc
    std::uint16_t crcCalc = buff.crc8(0xc0c1, 0, pageSize);
    std::uint16_t crcRead = dbuf->getBERawShort16();
    DRW_DBG("object map section crc8 read= ");
    DRW_DBG(crcRead);
    DRW_DBG("\nobject map section crc8 calculated= ");
    DRW_DBG(crcCalc);
    DRW_DBG("\nobject section buf->curPosition()= ");
    DRW_DBG(dbuf->getPosition());
    DRW_DBG("\n");
    if (!dbuf->isGood()) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    if (crcCalc != crcRead) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapCrc, startPos, true,
                    crcRead, crcCalc, true);
      return false;
    }
    if (end)
      terminatorCrc = crcCalc;
    startPos = dbuf->getPosition();
  }

  if (!end || !sawDataGroup || stagedMap.empty() || !dbuf->isGood()) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
    return false;
  }

  // Some R2010 files retain a duplicate empty-page trailer after the
  // HANDLES terminator, inside the section's declared decompressed size.
  // Accept only a second terminator with the checksum calculated for 00 02;
  // arbitrary trailing bytes remain an error.
  if (maxPos - startPos == 4) {
    const std::array<std::uint8_t, 4> trailer = {
        dbuf->getRawChar8(), dbuf->getRawChar8(), dbuf->getRawChar8(),
        dbuf->getRawChar8()};
    if (!dbuf->isGood()) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
      return false;
    }
    const std::uint16_t trailerCrc =
        static_cast<std::uint16_t>(trailer[2] << 8 | trailer[3]);
    if (trailer[0] == 0 && trailer[1] == 2 && trailerCrc == terminatorCrc) {
      startPos = maxPos;
    } else {
      recordFailure(DwgIntegrityCheckKind::ObjectMapCrc, startPos, true);
      return false;
    }
  }
  if (startPos != maxPos) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true,
                  maxPos, startPos, true);
    return false;
  }
  const auto objectMapSize = ObjectMap.size();
  const auto stagedMapSize = stagedMap.size();
  const auto maxContainerSize =
      static_cast<std::size_t>(std::numeric_limits<int>::max());
  if (objectMapSize > maxContainerSize || stagedMapSize > maxContainerSize ||
      objectMapSize > maxContainerSize - stagedMapSize) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
    return false;
  }
  if (!DRW::reserve(ObjectMap,
                    static_cast<int>(objectMapSize + stagedMapSize))) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
    return false;
  }
  std::unordered_map<std::uint32_t, std::size_t> stagedFrameIndexes;
  std::vector<DRW_DwgFrameCoverageEntry> stagedFrameLedger;
  if (stagedEntries.size() > maxContainerSize ||
      !DRW::reserve(stagedFrameIndexes,
                    static_cast<int>(stagedEntries.size())) ||
      !DRW::reserve(stagedFrameLedger,
                    static_cast<int>(stagedEntries.size()))) {
    recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true);
    return false;
  }
  for (const objHandle &entry : stagedEntries) {
    DRW_DwgFrameCoverageEntry frameEntry;
    frameEntry.m_handle = entry.handle;
    frameEntry.m_sourceOffset = entry.loc;
    frameEntry.m_sourceMapOrdinal = entry.sourceOrdinal;
    frameEntry.m_sourceOffsetSpace = entry.sourceOffsetSpace;
    const std::size_t index = stagedFrameLedger.size();
    if (!stagedFrameIndexes.emplace(entry.handle, index).second) {
      recordFailure(DwgIntegrityCheckKind::ObjectMapProgress, startPos, true, 0,
                    entry.handle, true);
      return false;
    }
    stagedFrameLedger.push_back(frameEntry);
  }
  for (const auto &entry : stagedMap)
    ObjectMap.emplace(entry.first, entry.second);
  m_dwgSourceFrameLedger = std::move(stagedFrameLedger);
  m_dwgSourceFrameIndexes = std::move(stagedFrameIndexes);
  m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
  m_dwgFrameCoveragePublished = false;
  return true;
}
