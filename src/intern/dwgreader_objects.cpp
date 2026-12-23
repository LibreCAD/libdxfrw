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
#include "dwgwriter_helpers.h"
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

using drw_detail::RawObjectShell;
using drw_detail::maxVerifiedTableCandidateCount;



bool dwgReader::readDwgObjects(DRW_Interface &intfa, dwgBuffer *dbuf,
                               DwgIntegrityAddressSpace offsetSpace) {
  std::uint32_t i = 0;
  bool structuralFailure = false;
  // BLOCKS has returned successfully before this phase. The private ledger is
  // authoritative even if public callbacks were spoofed or partially replayed.
  auto* tableSink=dynamic_cast<DwgVerifiedTableCandidateSink*>(&intfa);
  const auto selectedEntity=tableSink?tableSink->verifiedTableEntitySelection():0u;
  if(selectedEntity) {
    try {
      constexpr std::size_t maxBody=65536u,maxTotal=2u*1024u*1024u;
      const auto index=m_dwgSourceFrameIndexes.find(selectedEntity);
      if(version!=DRW::AC1018 || !dbuf || index==m_dwgSourceFrameIndexes.end()
          || index->second>=m_dwgSourceFrameLedger.size())m_verifiedTableCandidateFailed=true;
      else {
        const auto& entry=m_dwgSourceFrameLedger[index->second];
        dwgBuffer sizeProbe=dbuf->forkIndependent();
        const bool positioned=sizeProbe.setPosition(entry.m_sourceOffset);
        const std::int32_t size=positioned?sizeProbe.getModularShort():-1;
        const bool duplicate=std::any_of(m_verifiedTableCandidates.cbegin(),m_verifiedTableCandidates.cend(),
            [&](const VerifiedTableCandidatePending& p) {
              return p.kind==DwgVerifiedTableCandidateKind::TableEntity || p.handle==entry.m_handle
                  || p.ordinal==entry.m_sourceMapOrdinal || (p.space==entry.m_sourceOffsetSpace && p.offset==entry.m_sourceOffset);
            });
        if(m_verifiedTableCandidateFailed || duplicate || m_verifiedTableCandidates.size()>=maxVerifiedTableCandidateCount
            || entry.m_handle!=selectedEntity || entry.m_sourceOffsetSpace!=DRW_DwgFrameOffsetSpace::DecodedBuffer
            || entry.m_disposition!=DRW_DwgFrameDisposition::Published || entry.m_publicationCount!=1u
            || !sizeProbe.isGood() || size<0 || static_cast<std::size_t>(size)>maxBody
            || m_verifiedXRecordPendingBytes>maxTotal || m_verifiedTableCandidateBytes>maxTotal-m_verifiedXRecordPendingBytes
            || static_cast<std::size_t>(size)>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidateBytes)
          m_verifiedTableCandidateFailed=true;
        else {
          dwgBuffer probe=dbuf->forkIndependent();DwgObjectFrame frame;
          if(!frame.readAt(probe,version,entry.m_sourceOffset))m_verifiedTableCandidateFailed=true;
          else {
            dwgBuffer body(frame.body().data(),frame.body().size(),&decoder);
            const auto encoded=body.getObjType(version);const auto cls=classesmap.find(encoded);
            if(!body.isGood() || encoded<500 || cls==classesmap.end() || !cls->second
                || cls->second->entityFlag==0 || cls->second->recName!="ACAD_TABLE"
                || cls->second->className!="AcDbTable"
                || (cls->second->dwgType!=0 && cls->second->dwgType!=encoded))m_verifiedTableCandidateFailed=true;
            else {
              VerifiedTableCandidatePending pending;pending.kind=DwgVerifiedTableCandidateKind::TableEntity;
              pending.version=version;pending.classNumber=static_cast<std::uint16_t>(encoded);
              pending.handle=entry.m_handle;pending.offset=entry.m_sourceOffset;
              pending.ordinal=entry.m_sourceMapOrdinal;pending.space=entry.m_sourceOffsetSpace;
              if(tableSink->wantsVerifiedTableEntityModel()) {
                if(!m_verifiedTableParsedModel || m_verifiedTableParsedHandle!=entry.m_handle
                    || m_verifiedTableParsedOffset!=entry.m_sourceOffset || m_verifiedTableParsedOrdinal!=entry.m_sourceMapOrdinal
                    || m_verifiedTableParsedSpace!=entry.m_sourceOffsetSpace || m_verifiedTableParsedClass!=static_cast<std::uint16_t>(encoded)
                    || m_verifiedTableParsedBody!=frame.body())m_verifiedTableCandidateFailed=true;
                else pending.tableModel=m_verifiedTableParsedModel;
              }
              if(!m_verifiedTableCandidateFailed) {
                pending.frame=std::move(frame);m_verifiedTableCandidates.push_back(std::move(pending));
              }
              m_verifiedTableCandidateBytes+=static_cast<std::size_t>(size);
            }
          }
        }
      }
    } catch(...) {m_verifiedTableCandidateFailed=true;}
    if(m_verifiedTableCandidateFailed){m_verifiedTableCandidates.clear();m_verifiedTableCandidateBytes=0u;}
  }
  DRW_DBG("\nentities map total size= ");
  DRW_DBG(ObjectMap.size());
  DRW_DBG("\nobjects map total size= ");
  DRW_DBG(objObjectMap.size());
  std::vector<DRW_UnsupportedObject> deferredRawObjects;
  deferredRawObjects.swap(m_deferredRawObjects);
  // Per-object parseDwg failures are warnings, not section failures —
  // each object is read from its own ObjectMap location, so one bad
  // record cannot corrupt the next. Mirrors readDwgEntities resilience.
  size_t failures = 0;
  struct ObjectPublicationOrderKey {
    bool customClass{false};
    std::string className;
    std::uint64_t sourceOrdinal{0};
    std::uint32_t loc{0};
    std::uint32_t handle{0};
  };
  const auto objectPublicationOrderKey = [&](const objHandle &object) {
    ObjectPublicationOrderKey key;
    key.sourceOrdinal = object.sourceOrdinal;
    key.loc = object.loc;
    key.handle = object.handle;
    DwgFrameClassification classification;
    if (classifyDwgSourceFrame(dbuf, object, classification) &&
        classification.resolvedClass != nullptr &&
        classification.resolvedType > dwgObjType::PROXY_OBJECT &&
        !classification.fixedObjectShell) {
      key.customClass = true;
      key.className = classification.resolvedClass->className;
    }
    return key;
  };
  const auto isEarlierObject = [&](const ObjectPublicationOrderKey &lhs,
                                   const ObjectPublicationOrderKey &rhs) {
    if (lhs.customClass != rhs.customClass)
      return !lhs.customClass;
    if (lhs.customClass && lhs.className != rhs.className)
      return lhs.className < rhs.className;
    if (lhs.customClass && lhs.sourceOrdinal != rhs.sourceOrdinal)
      return lhs.sourceOrdinal > rhs.sourceOrdinal;
    if (lhs.sourceOrdinal != rhs.sourceOrdinal)
      return lhs.sourceOrdinal < rhs.sourceOrdinal;
    if (lhs.loc != rhs.loc)
      return lhs.loc < rhs.loc;
    return lhs.handle < rhs.handle;
  };
  std::vector<ObjectPublicationOrderKey> publicationOrder;
  try {
    publicationOrder.reserve(objObjectMap.size());
    for (const auto &entry : objObjectMap)
      publicationOrder.push_back(objectPublicationOrderKey(entry.second));
    std::sort(publicationOrder.begin(), publicationOrder.end(),
              isEarlierObject);
  } catch (...) {
    return false;
  }
  for (const ObjectPublicationOrderKey &selectedKey : publicationOrder) {
    auto itB = objObjectMap.find(selectedKey.handle);
    if (itB == objObjectMap.end())
      continue;
    if (m_quarantinedEntityHandles.find(itB->first) !=
        m_quarantinedEntityHandles.end()) {
      if (!discardDwgSourceFrame(objObjectMap, itB)) {
        structuralFailure = true;
        break;
      }
      continue;
    }
    DwgFrameMapLease lease;
    if (!detachDwgSourceFrame(objObjectMap, itB, lease)) {
      structuralFailure = true;
      break;
    }
    bool frameFailure = false;
    bool read = true;
    if (lease.classification.has_value()) {
      DwgFrameClassification observed;
      read = classifyDwgSourceFrame(dbuf, lease.object, observed) &&
             classificationsMatch(*lease.classification, observed);
      if (!read) {
        recordObjectFrameFailure(lease.object, offsetSpace);
        frameFailure = true;
      }
    }
    if (read &&
        !readDwgObject(dbuf, lease.object, intfa, &frameFailure, offsetSpace)) {
      read = false;
    }
    if (!read) {
      ++failures;
      if (DRW_DBGGL == DRW_dbg::Level::Debug) {
        DRW_DBG("readDwgObjects: failed frame handle/loc/type/ordinal=");
        DRW_DBG(lease.object.handle); DRW_DBG("/");
        DRW_DBG(lease.object.loc); DRW_DBG("/");
        DRW_DBG(lease.object.type); DRW_DBG("/");
        DRW_DBG(lease.object.sourceOrdinal);
        if (lease.classification.has_value()) {
          const DwgFrameClassification& failed = *lease.classification;
          DRW_DBG(" encoded/resolved="); DRW_DBG(failed.encodedType);
          DRW_DBG("/"); DRW_DBG(failed.resolvedType);
          if (failed.resolvedClass != nullptr) {
            DRW_DBG(" record=");
            DRW_DBG(failed.resolvedClass->recName.c_str());
            DRW_DBG(" class=");
            DRW_DBG(failed.resolvedClass->className.c_str());
          }
        }
        DRW_DBG("\n");
      }
      if (lease.hasCoverage &&
          !markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Failed)) {
        structuralFailure = true;
      }
    }
    if (lease.hasCoverage && lease.classification.has_value()) {
      const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size()) {
        structuralFailure = true;
      } else {
        DRW_DwgFrameDisposition disposition =
            m_dwgSourceFrameLedger[sourceIt->second].m_disposition;
        DwgFramePhaseSnapshot::Destination destination;
        bool terminalDisposition = true;
        switch (disposition) {
        case DRW_DwgFrameDisposition::Published:
          destination = DwgFramePhaseSnapshot::Destination::Published;
          break;
        case DRW_DwgFrameDisposition::Failed:
          destination = DwgFramePhaseSnapshot::Destination::Failed;
          break;
        case DRW_DwgFrameDisposition::Quarantined:
          destination = DwgFramePhaseSnapshot::Destination::Quarantined;
          break;
        case DRW_DwgFrameDisposition::Unresolved:
          destination = DwgFramePhaseSnapshot::Destination::Unresolved;
          break;
        default:
          terminalDisposition = markDwgFrameOutcome(
              lease.source, DRW_DwgFrameDisposition::Failed);
          structuralFailure = structuralFailure || !terminalDisposition;
          if (terminalDisposition) {
            disposition = DRW_DwgFrameDisposition::Failed;
            destination = DwgFramePhaseSnapshot::Destination::Failed;
          }
          break;
        }
        if (terminalDisposition) {
          recordDwgFramePhaseSnapshot(lease, destination, disposition);
        }
      }
    }
    const auto verifiedHandle = lease.object.handle;
    const auto verifiedOffset = lease.object.loc;
    const auto verifiedOrdinal = lease.object.sourceOrdinal;
    const auto verifiedSpace = lease.object.sourceOffsetSpace;
    const bool verifiedXRecord = read && !frameFailure
        && lease.object.type == dwgObjType::XRECORD;
    std::optional<DwgVerifiedTableCandidateKind> verifiedTableKind;
    std::uint16_t verifiedTableClass=0u;
    // Class identity comes from the reader's matched lease classification,
    // never from a consumer callback or a caller-provided raw carrier.
    const auto* candidateSink=dynamic_cast<DwgVerifiedTableCandidateSink*>(&intfa);
    const bool legacyVersion=version==DRW::AC1012 || version==DRW::AC1014;
    const bool legacyCellStyleSelected=legacyVersion && candidateSink
        && candidateSink->wantsVerifiedLegacyCellStyleMap();
    const bool legacyTableStyleSelected=legacyVersion && candidateSink
        && candidateSink->wantsVerifiedLegacyTableStyle();
    const bool legacyStyleXRecordSelected=legacyVersion && candidateSink
        && candidateSink->wantsVerifiedLegacyStyleXRecord();
    if (read && !frameFailure && (version==DRW::AC1018 || legacyCellStyleSelected || legacyTableStyleSelected || legacyStyleXRecordSelected)
        && lease.classification && lease.classification->resolvedClass
        && lease.classification->route==DwgFrameClassification::Route::Object
        && lease.classification->encodedType>=500
        && lease.classification->encodedType==lease.classification->resolvedType) {
      const auto& cls=*lease.classification->resolvedClass;
      if (version==DRW::AC1018 && cls.recName=="TABLECONTENT" && cls.className=="AcDbTableContent")
        verifiedTableKind=DwgVerifiedTableCandidateKind::TableContent;
      else if (version==DRW::AC1018 && cls.recName=="DATATABLE" && cls.className=="AcDbDataTable")
        verifiedTableKind=DwgVerifiedTableCandidateKind::DataTable;
      else if (version==DRW::AC1018 && cls.recName=="TABLEGEOMETRY" && cls.className=="AcDbTableGeometry")
        verifiedTableKind=DwgVerifiedTableCandidateKind::TableGeometry;
      else if ((version==DRW::AC1018 || legacyTableStyleSelected) && cls.recName=="TABLESTYLE" && cls.className=="AcDbTableStyle")
        verifiedTableKind=DwgVerifiedTableCandidateKind::TableStyle;
      else if ((version==DRW::AC1018 || legacyCellStyleSelected) && cls.recName=="CELLSTYLEMAP" && cls.className=="AcDbCellStyleMap")
        verifiedTableKind=DwgVerifiedTableCandidateKind::CellStyleMap;
      else if (legacyStyleXRecordSelected && cls.recName=="XRECORD" && cls.className=="AcDbXrecord")
        verifiedTableKind=DwgVerifiedTableCandidateKind::StyleRoundtripXRecord;
      if (verifiedTableKind)
        verifiedTableClass=static_cast<std::uint16_t>(lease.classification->encodedType);
    }
    // A selected fixed DICTIONARY uses the same reader-owned frame lease;
    // its class number is a fixed type, not caller-provided class metadata.
    if (read && !frameFailure && lease.object.type==dwgObjType::DICTIONARY) {
      const auto* sink=dynamic_cast<DwgVerifiedTableCandidateSink*>(&intfa);
      const bool selectedStyle=sink && sink->verifiedStyleExtensionDictionarySelection()==verifiedHandle;
      if(version==DRW::AC1018 || ((version==DRW::AC1012 || version==DRW::AC1014)
          && selectedStyle && sink->wantsVerifiedLegacyStyleDictionary())) {
        verifiedTableKind=selectedStyle ? DwgVerifiedTableCandidateKind::StyleExtensionDictionary
                                        : DwgVerifiedTableCandidateKind::ExtensionDictionary;
        verifiedTableClass=dwgObjType::DICTIONARY;
      }
    }
    const bool discarded = discardDetachedDwgSourceFrame(lease);
    if (!discarded) {
      structuralFailure = true;
    }
    // OBJECTS runs after block transactions. After the source lease commits,
    // stage bounded candidates. Tickets are delivered only after the
    // complete reader operation has succeeded, not at this provisional point.
    auto* verifiedSink = dynamic_cast<DwgVerifiedXRecordSink*>(&intfa);
    if (discarded && verifiedXRecord && !structuralFailure && verifiedSink
        && verifiedSink->wantsVerifiedXRecord(verifiedHandle)) {
      try {
        dwgBuffer sizeProbe = dbuf->forkIndependent();
        const bool positioned = sizeProbe.setPosition(verifiedOffset);
        const std::int32_t candidateSize = positioned ? sizeProbe.getModularShort() : -1;
        constexpr std::size_t maxBody=1024u*1024u, maxTotal=2u*maxBody, maxCount=64u;
        const bool duplicate=std::any_of(m_verifiedXRecordPending.cbegin(),
            m_verifiedXRecordPending.cend(), [&](const VerifiedXRecordPending& p) {
              return p.handle==verifiedHandle || p.ordinal==verifiedOrdinal
                  || (p.space==verifiedSpace && p.offset==verifiedOffset);
            });
        if (m_verifiedXRecordPendingFailed || duplicate
            || m_verifiedXRecordPending.size()>=maxCount || !sizeProbe.isGood()
            || candidateSize<0 || static_cast<std::size_t>(candidateSize)>maxBody
            || m_verifiedXRecordPendingBytes>maxTotal || m_verifiedTableCandidateBytes>maxTotal-m_verifiedXRecordPendingBytes
            || static_cast<std::size_t>(candidateSize)>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidateBytes) {
          m_verifiedXRecordPending.clear(); m_verifiedXRecordPendingFailed=true;
        } else {
          dwgBuffer probe=dbuf->forkIndependent();
          DwgObjectFrame verifiedFrame;
          if (!verifiedFrame.readAt(probe,version,verifiedOffset)) {
            m_verifiedXRecordPending.clear(); m_verifiedXRecordPendingFailed=true;
          } else {
            VerifiedXRecordPending pending;
            pending.version=version; pending.handle=verifiedHandle;
            pending.offset=verifiedOffset; pending.ordinal=verifiedOrdinal;
            pending.space=verifiedSpace; pending.frame=std::move(verifiedFrame);
            m_verifiedXRecordPending.push_back(std::move(pending));
            m_verifiedXRecordPendingBytes+=static_cast<std::size_t>(candidateSize);
          }
        }
      } catch (...) { m_verifiedXRecordPending.clear(); m_verifiedXRecordPendingFailed=true; }
    }
    auto* tableSink=dynamic_cast<DwgVerifiedTableCandidateSink*>(&intfa);
    if (discarded && verifiedTableKind && !structuralFailure && tableSink
        && tableSink->wantsVerifiedTableCandidate(verifiedHandle)) {
      try {
        constexpr std::size_t maxTotal=2u*1024u*1024u;
        const std::size_t maxBody=*verifiedTableKind==DwgVerifiedTableCandidateKind::TableContent
            ?65536u:(*verifiedTableKind==DwgVerifiedTableCandidateKind::TableGeometry
                || *verifiedTableKind==DwgVerifiedTableCandidateKind::ExtensionDictionary
                || *verifiedTableKind==DwgVerifiedTableCandidateKind::StyleExtensionDictionary
                || *verifiedTableKind==DwgVerifiedTableCandidateKind::TableStyle
                || *verifiedTableKind==DwgVerifiedTableCandidateKind::CellStyleMap
                || *verifiedTableKind==DwgVerifiedTableCandidateKind::StyleRoundtripXRecord)?4096u:1024u*1024u;
        dwgBuffer sizeProbe=dbuf->forkIndependent();
        const bool positioned=sizeProbe.setPosition(verifiedOffset);
        const std::int32_t size=positioned?sizeProbe.getModularShort():-1;
        const bool duplicate=std::any_of(m_verifiedTableCandidates.cbegin(),m_verifiedTableCandidates.cend(),
            [&](const VerifiedTableCandidatePending& p) {
              return p.kind==*verifiedTableKind || p.handle==verifiedHandle
                  || p.ordinal==verifiedOrdinal || (p.space==verifiedSpace && p.offset==verifiedOffset);
            });
        if (m_verifiedTableCandidateFailed || duplicate || m_verifiedTableCandidates.size()>=maxVerifiedTableCandidateCount
            || !sizeProbe.isGood() || size<0 || static_cast<std::size_t>(size)>maxBody
            || m_verifiedXRecordPendingBytes>maxTotal
            || m_verifiedTableCandidateBytes>maxTotal-m_verifiedXRecordPendingBytes
            || static_cast<std::size_t>(size)>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidateBytes) {
          m_verifiedTableCandidates.clear();m_verifiedTableCandidateFailed=true;
        } else {
          dwgBuffer probe=dbuf->forkIndependent();DwgObjectFrame frame;
          if (!frame.readAt(probe,version,verifiedOffset)) {
            m_verifiedTableCandidates.clear();m_verifiedTableCandidateFailed=true;
          } else {
            VerifiedTableCandidatePending pending;
            pending.kind=*verifiedTableKind;pending.version=version;pending.classNumber=verifiedTableClass;
            pending.handle=verifiedHandle;pending.offset=verifiedOffset;pending.ordinal=verifiedOrdinal;
            pending.space=verifiedSpace;pending.frame=std::move(frame);
            m_verifiedTableCandidates.push_back(std::move(pending));
            m_verifiedTableCandidateBytes+=static_cast<std::size_t>(size);
          }
        }
      } catch (...) {m_verifiedTableCandidates.clear();m_verifiedTableCandidateFailed=true;}
    }
    structuralFailure = structuralFailure || frameFailure;
  }
  if (failures > 0) {
    DRW_DBG("readDwgObjects: ");
    DRW_DBG(failures);
    DRW_DBG(" objects failed to parse (warnings, not section failure)\n");
    m_objectParseFailures += failures;
  }
  if (DRW_DBGGL == DRW_dbg::Level::Debug) {
    for (auto it = remainingMap.begin(); it != remainingMap.end(); ++it) {
      DRW_DBG("\nnum.# ");
      DRW_DBG(i++);
      DRW_DBG(" Remaining object Handle, loc, type= ");
      DRW_DBG(it->first);
      DRW_DBG(" ");
      DRW_DBG(it->second.loc);
      DRW_DBG(" ");
      DRW_DBG(it->second.type);
    }
    DRW_DBG("\n");
  }
  validateDwgHeaderMLineStyle();
  finalizeDataStorageLinks();
  if (!structuralFailure) {
    structuralFailure = !publishDeferredRawObjects(intfa, deferredRawObjects);
  }
  if (hasUsableDwgNodReference() && m_dwgNodReference->ref64 != 0u
      && !m_dwgNodPublished && !m_dwgNodFailureReported)
    warnDwgNodReference(dwgObjType::DICTIONARY, 0u);
  // A bounded object body that a typed parser cannot decode is retained as
  // a warning, but a missing/truncated object frame invalidates the OBJECTS
  // section. The frame reader is the only authority for this distinction.
  return !structuralFailure;
}

void dwgReader::deliverVerifiedXRecord(DRW_Interface& target) noexcept {
  if (m_verifiedXRecordPending.empty() || m_verifiedXRecordPendingFailed
      || m_objectParseFailures != 0u || m_entityParseFailures != 0u
      || m_dwgFrameCoverageIntegrityViolation
      || m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::FinalizedComplete)
    return;
  auto* sink = dynamic_cast<DwgVerifiedXRecordSink*>(&target);
  if (!sink) return;
  auto pending = std::move(m_verifiedXRecordPending);
  m_verifiedXRecordPendingBytes=0u;
  for (const auto& candidate:pending) {
    if (!sink->wantsVerifiedXRecord(candidate.handle)) return;
    DwgVerifiedXRecordTicket ticket(candidate.version,candidate.handle,candidate.offset,
        candidate.ordinal,candidate.space,candidate.frame);
    sink->verifiedXRecord(ticket);
  }
}

void dwgReader::deliverContinuousLtypeEvidence(DRW_Interface& target) noexcept {
  if (!m_continuousLtypeEvidencePresent || m_continuousLtypeEvidenceFailed
      || m_objectParseFailures != 0u || m_entityParseFailures != 0u
      || m_dwgFrameCoverageIntegrityViolation
      || m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::FinalizedComplete) return;
  auto* sink = dynamic_cast<dwg_ac1024_ltype_member_wire::LiveSink*>(&target);
  const auto& evidence = m_continuousLtypeEvidence;
  if (!sink || sink->selectedContinuousLtype() != evidence.edge.member) return;
  const auto published = [&](std::uint32_t handle, std::uint32_t offset,
                             std::uint64_t ordinal) {
    const auto it = m_dwgSourceFrameIndexes.find(handle);
    if (it == m_dwgSourceFrameIndexes.end() || it->second >= m_dwgSourceFrameLedger.size())
      return false;
    const auto& entry = m_dwgSourceFrameLedger[it->second];
    return entry.m_handle == handle && entry.m_sourceOffset == offset
        && entry.m_sourceMapOrdinal == ordinal && entry.m_sourceOffsetSpace == evidence.offsetSpace
        && entry.m_disposition == DRW_DwgFrameDisposition::Published && entry.m_publicationCount == 1u;
  };
  const auto model = ltypemap.find(evidence.edge.member);
  if (!published(evidence.edge.control, evidence.controlOffset, evidence.controlOrdinal)
      || !published(evidence.edge.member, evidence.memberOffset, evidence.memberOrdinal)
      || model == ltypemap.end() || !model->second || !model->second->hasDwgCommonLinkTail()
      || !dwg_ac1024_ltype_member_wire::matchesContinuousModel(*model->second, evidence.edge)) return;
  sink->verifiedContinuousLtype(evidence);
  m_continuousLtypeEvidence = {};
  m_continuousLtypeEvidencePresent = false;
}

void dwgReader::deliverPhysicalSourceEvidence() noexcept {
  if (!m_physicalSourceSink || !m_physicalSourceEvidence || m_physicalSourceFailed
      || m_objectParseFailures != 0u || m_entityParseFailures != 0u
      || m_dwgFrameCoverageIntegrityViolation
      || m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::FinalizedComplete) return;
  const auto& evidence = *m_physicalSourceEvidence;
  const auto index = m_dwgSourceFrameIndexes.find(evidence.handle);
  if (index == m_dwgSourceFrameIndexes.end() || index->second >= m_dwgSourceFrameLedger.size()) return;
  const auto& entry = m_dwgSourceFrameLedger[index->second];
  if (entry.m_sourceOffset != evidence.offset || entry.m_sourceMapOrdinal != evidence.ordinal
      || static_cast<std::uint8_t>(entry.m_sourceOffsetSpace) != evidence.offsetSpace
      || entry.m_disposition != DRW_DwgFrameDisposition::Published || entry.m_publicationCount != 1u)
    return;
  const auto relatedIndex = m_dwgSourceFrameIndexes.find(evidence.relatedHandle);
  if (relatedIndex == m_dwgSourceFrameIndexes.end()
      || relatedIndex->second >= m_dwgSourceFrameLedger.size()) return;
  const auto& related = m_dwgSourceFrameLedger[relatedIndex->second];
  if (related.m_sourceOffset != evidence.relatedOffset
      || static_cast<std::uint8_t>(related.m_sourceOffsetSpace) != evidence.offsetSpace
      || related.m_disposition != DRW_DwgFrameDisposition::Published
      || related.m_publicationCount != 1u) return;
  try { m_physicalSourceSink->addDwgPhysicalSourceEvidence(evidence); } catch (...) {}
  m_physicalSourceEvidence.reset();
  m_physicalSourceSink = nullptr;
}

void dwgReader::deliverVerifiedTableCandidates(DRW_Interface& target) noexcept {
  if (m_verifiedTableCandidates.empty() || m_verifiedTableCandidateFailed
      || m_objectParseFailures!=0u || m_entityParseFailures!=0u
      || m_dwgFrameCoverageIntegrityViolation
      || m_dwgFrameCoverageStatus!=DRW_DwgFrameCoverageStatus::FinalizedComplete) return;
  auto* sink=dynamic_cast<DwgVerifiedTableCandidateSink*>(&target);
  if (!sink)return;
  std::shared_ptr<const DwgVerifiedTableCandidateBatch> batch;
  try { batch.reset(new DwgVerifiedTableCandidateBatch); }
  catch (...) {
    m_verifiedTableCandidates.clear();m_verifiedTableCandidateBytes=0u;
    m_verifiedTableCandidateFailed=true;return;
  }
  auto pending=std::move(m_verifiedTableCandidates);m_verifiedTableCandidateBytes=0u;
  for(const auto& item:pending) {
    if (!sink->wantsVerifiedTableCandidate(item.handle))continue;
    DwgVerifiedTableCandidateTicket ticket(item.kind,item.version,item.classNumber,
        item.handle,item.offset,item.ordinal,item.space,item.frame,item.tableModel.get(),
        item.ltypeModel.get(),item.styleModel.get(),batch);
    sink->verifiedTableCandidate(ticket);
  }
}

void dwgReader::stagePlanarSource(const objHandle &object,
                                  const DwgObjectFrame &frame,
                                  const DRW_Line &line) noexcept {
  if (!m_planarSourceSink || m_planarSourceFailed || version != DRW::AC1024) return;
  try {
    const auto kind = DRW_DwgAc1024PlanarSource::Kind::Line;
    if (!m_planarSourceSink->selectDwgAc1024PlanarSource(kind, object.handle)) return;
    const bool duplicate = std::any_of(m_planarSources.cbegin(), m_planarSources.cend(),
        [&](const PlanarSourcePending &item) { return item.source.handle == object.handle; });
    // These per-field caps also bound all model allocations before copying;
    // at most sixteen snapshots (including their frames) are retained.
    if (duplicate || m_planarSources.size() >= 16u || frame.body().size() > 4096u ||
        frame.offset() != object.loc || line.handle != object.handle ||
        object.sourceOffsetSpace == DRW_DwgFrameOffsetSpace::Unknown ||
        line.layer.size() > 256u || line.lineType.size() > 256u ||
        line.colorName.size() > 256u || !line.extData.empty() ||
        !line.appData.empty() || !line.reactorHandles.empty() ||
        !line.proxyGraphics.empty() || !line.pendingAppIdResolutions.empty() ||
        line.proxyGraphicsProvenance().sourceCodePage.size() > 256u ||
        line.m_dxfRetainedStringLease || line.curr ||
        !line.pendingLayerRefResolutions.empty() ||
        !line.dwgEedAppIdWriteRefs.empty() || !line.dwgEedLayerWriteRefs.empty() ||
        !line.dataStorageHandleKey.empty() || !line.dataStorageData.empty() ||
        !line.dataStoragePayloadMarkerSection.empty()) {
      m_planarSourceFailed = true;
      return;
    }
    PlanarSourcePending item;
    item.kind = kind;
    item.source = sourceFrameId(object);
    item.bodyBitSize = frame.bodyBitSize();
    item.body = frame.body();
    item.line = std::make_unique<DRW_Line>(line);
    m_planarSources.push_back(std::move(item));
  } catch (...) { m_planarSourceFailed = true; }
}

void dwgReader::stagePlanarSource(const objHandle &object,
                                  const DwgObjectFrame &frame,
                                  const DRW_Block_Record &record) noexcept {
  if (!m_planarSourceSink || m_planarSourceFailed || version != DRW::AC1024) return;
  try {
    const auto kind = DRW_DwgAc1024PlanarSource::Kind::BlockRecord;
    const bool selected = m_planarSourceSink->selectDwgAc1024PlanarSource(kind, object.handle);
    // A private sink may also receive the model record named by this reader's
    // selected BLOCK_CONTROL. Generic public observer selection is unchanged.
    const bool privateModel = dynamic_cast<DwgVerifiedLineLayerSink*>(m_planarSourceSink)
        && m_planarBlockControl.present && object.handle == m_planarBlockControl.model;
    if (!selected && !privateModel) return;
    const bool boundedSpans = record.m_dwgHandleFieldSpans.size() <= 64u &&
        std::all_of(record.m_dwgHandleFieldSpans.begin(), record.m_dwgHandleFieldSpans.end(),
                    [](const DRW_DwgSubrecordRange &span) { return span.m_name.size() <= 64u; });
    const bool duplicate = std::any_of(m_planarSources.cbegin(), m_planarSources.cend(),
        [&](const PlanarSourcePending &item) { return item.source.handle == object.handle; });
    if (duplicate || m_planarSources.size() >= 16u || frame.body().size() > 4096u ||
        frame.offset() != object.loc || record.handle != object.handle ||
        object.sourceOffsetSpace == DRW_DwgFrameOffsetSpace::Unknown ||
        record.name.size() > 256u || record.xrefPath.size() > 256u ||
        record.description.size() > 256u || !record.previewData.empty() ||
        !record.extData.empty() || !record.appData.empty() ||
        !record.reactorHandles.empty() || record.m_dxfRetainedStringLease || record.curr ||
        !record.pendingAppIdResolutions.empty() ||
        !record.pendingLayerRefResolutions.empty() || record.entMap.size() > 64u ||
        record.insertHandles.size() > 64u || !boundedSpans) {
      m_planarSourceFailed = true;
      return;
    }
    PlanarSourcePending item;
    item.kind = kind;
    item.source = sourceFrameId(object);
    item.bodyBitSize = frame.bodyBitSize();
    item.body = frame.body();
    item.blockRecord = std::make_unique<DRW_Block_Record>(record);
    m_planarSources.push_back(std::move(item));
  } catch (...) { m_planarSourceFailed = true; }
}

void dwgReader::deliverPlanarSources(bool readSucceeded) noexcept {
  auto *sink = m_planarSourceSink;
  if (!sink) {
    m_planarBlockControl = {};
    m_planarBlockReachability.reset();
    m_planarSources.clear();
    m_planarSourceFailed = false;
    return;
  }
  bool complete = readSucceeded && version == DRW::AC1024 && !m_planarSourceFailed &&
      m_entityParseFailures == 0u && m_objectParseFailures == 0u &&
      !m_dwgFrameCoverageIntegrityViolation &&
      m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::FinalizedComplete;
  if (complete) {
    for (const auto &item : m_planarSources) {
      const auto index = m_dwgSourceFrameIndexes.find(item.source.handle);
      if (index == m_dwgSourceFrameIndexes.end() || index->second >= m_dwgSourceFrameLedger.size()) {
        complete = false; break;
      }
      const auto &entry = m_dwgSourceFrameLedger[index->second];
      if (entry.m_sourceOffset != item.source.offset ||
          entry.m_sourceMapOrdinal != item.source.ordinal ||
          entry.m_sourceOffsetSpace != item.source.offsetSpace ||
          entry.m_disposition != DRW_DwgFrameDisposition::Published ||
          entry.m_publicationCount != 1u) { complete = false; break; }
    }
  }
  if (complete) {
    try {
      for (const auto &item : m_planarSources) {
        const DRW_DwgAc1024PlanarSource source{item.kind, item.source.handle,
            item.source.offset, item.source.ordinal, item.source.offsetSpace,
            item.bodyBitSize, &item.body, item.line.get(), item.blockRecord.get()};
        sink->addDwgAc1024PlanarSource(source);
        // Only a private consumer can request this reader-issued source-edge
        // ticket. Look up all three frame identities in this finalized reader
        // ledger; proposed handles alone never establish physical membership.
        auto* verified = dynamic_cast<DwgVerifiedLineLayerSink*>(sink);
        if (verified && item.kind == DRW_DwgAc1024PlanarSource::Kind::Line
            && item.line) {
          const auto layer = item.line->dwgLayerHandle();
          const auto control = verified->dwgLineLayerControl(item.source.handle, layer);
          const auto findPublished = [this](std::uint32_t handle)
              -> const DRW_DwgFrameCoverageEntry* {
            const auto found = m_dwgSourceFrameIndexes.find(handle);
            if (!handle || found == m_dwgSourceFrameIndexes.end()
                || found->second >= m_dwgSourceFrameLedger.size()) return nullptr;
            const auto& row = m_dwgSourceFrameLedger[found->second];
            return row.m_handle == handle
                && row.m_disposition == DRW_DwgFrameDisposition::Published
                && row.m_publicationCount == 1u ? &row : nullptr;
          };
          const auto* lineRow = findPublished(item.source.handle);
          const auto* layerRow = findPublished(layer);
          const auto* controlRow = findPublished(control);
          if (lineRow && layerRow && controlRow && layer && control
              && item.source.handle != layer && item.source.handle != control
              && layer != control && lineRow->m_sourceOffset == item.source.offset
              && lineRow->m_sourceMapOrdinal == item.source.ordinal
              && lineRow->m_sourceOffsetSpace == item.source.offsetSpace) {
            std::shared_ptr<DwgVerifiedLineLayerRead> read(new DwgVerifiedLineLayerRead);
            read->line_ = std::make_unique<const DRW_Line>(*item.line);
            if (item.linePublication) {
              read->lineBody_ = item.body;
              read->lineBodyBitSize_ = item.bodyBitSize;
              read->linePublication_ = *item.linePublication;
            }
            if (m_ac1024HeaderLayerWitness.present
                && m_ac1024HeaderLayerWitness.target == layer)
              read->headerLayer_ = m_ac1024HeaderLayerWitness;
            read->lineSource_ = *lineRow;
            read->layerSource_ = *layerRow;
            read->layerControlSource_ = *controlRow;
            // Enrich this same immutable reader identity only for the narrow
            // one-LINE model-space candidate. Every row is authenticated in
            // the reader's finalized ledger, never by adapter-supplied stamps.
            if (m_planarBlockControl.present && m_planarBlockReachability) {
              const auto& reach = *m_planarBlockReachability;
              const auto model = std::find_if(m_planarSources.begin(), m_planarSources.end(),
                  [&](const PlanarSourcePending& p) {
                    return p.kind == DRW_DwgAc1024PlanarSource::Kind::BlockRecord
                        && p.source.handle == m_planarBlockControl.model;
                  });
              const auto same = [&](const DRW_DwgSourceFrame& id) {
                const auto* row = findPublished(id.m_handle);
                return id.m_hasSourceLocation && row
                    && row->m_sourceOffset == id.m_sourceOffset
                    && row->m_sourceMapOrdinal == id.m_sourceMapOrdinal
                    && row->m_sourceOffsetSpace == id.m_sourceOffsetSpace;
              };
              const auto* controlFrame = findPublished(m_planarBlockControl.source.handle);
              if (model != m_planarSources.end() && model->body.size() == 49u
                  && model->bodyBitSize == 94u && model->blockRecord
                  && reach.m_complete && reach.m_version == DRW::AC1024
                  && reach.m_entities.size() == 1u && reach.m_entities[0].m_handle == item.source.handle
                  && reach.m_blockRecord.m_handle == model->source.handle
                  && reach.m_blockRecord.m_sourceOffset == model->source.offset
                  && reach.m_blockRecord.m_sourceMapOrdinal == model->source.ordinal
                  && reach.m_blockRecord.m_sourceOffsetSpace == model->source.offsetSpace
                  && same(reach.m_blockRecord) && same(reach.m_block)
                  && same(reach.m_endBlock) && same(reach.m_entities[0])
                  && controlFrame && controlFrame->m_sourceOffset == m_planarBlockControl.source.offset
                  && controlFrame->m_sourceMapOrdinal == m_planarBlockControl.source.ordinal
                  && controlFrame->m_sourceOffsetSpace == m_planarBlockControl.source.offsetSpace) {
                auto& witness = read->block_;
                witness.generated = m_planarBlockControl.generated;
                witness.controlBody = m_planarBlockControl.body;
                witness.generatedControlBody = m_planarBlockControl.generatedBody;
                std::copy(model->body.begin(), model->body.end(), witness.recordBody.begin());
                witness.control = {controlFrame->m_handle, controlFrame->m_sourceOffset,
                    controlFrame->m_sourceMapOrdinal, controlFrame->m_sourceOffsetSpace, true};
                witness.record = reach.m_blockRecord;
                witness.block = reach.m_block;
                witness.line = reach.m_entities[0];
                witness.endBlock = reach.m_endBlock;
                witness.paperRecord = m_planarBlockControl.paper;
                witness.present = true;
              }
            }
            const DwgVerifiedLineLayerTicket ticket(*lineRow, *layerRow, *controlRow,
                                                    std::move(read));
            verified->verifiedDwgLineLayer(ticket);
          }
        }
      }
    } catch (...) { complete = false; }
  }
  try { sink->endDwgAc1024PlanarSource(complete); } catch (...) {}
  m_planarSourceSink = nullptr;
  m_planarBlockControl = {};
  m_planarBlockReachability.reset();
  m_planarSources.clear();
  m_planarSourceFailed = false;
}

void dwgReader::deliverVerifiedTableCacheSources(DRW_Interface& target) noexcept {
  if (m_verifiedTableCacheSourceFailed
      || m_verifiedTableCacheSources.size() != 2u
      || m_entityParseFailures != 0u || m_objectParseFailures != 0u
      || m_dwgFrameCoverageIntegrityViolation
      || m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::FinalizedComplete)
    return;
  auto *sink = dynamic_cast<DwgVerifiedTableCacheSourceSink *>(&target);
  if (!sink)
    return;
  const std::uint32_t selectedRecord =
      sink->verifiedTableCacheBlockRecordSelection();
  const std::uint32_t selectedBlock =
      sink->verifiedTableCacheBlockSelection();
  if (selectedRecord == 0u || selectedBlock == 0u
      || selectedRecord == selectedBlock)
    return;
  const auto record = std::find_if(
      m_verifiedTableCacheSources.cbegin(), m_verifiedTableCacheSources.cend(),
      [selectedRecord](const VerifiedTableCacheSourcePending& item) {
        return item.kind == DwgVerifiedTableCacheSourceKind::BlockRecord
            && item.handle == selectedRecord;
      });
  const auto block = std::find_if(
      m_verifiedTableCacheSources.cbegin(), m_verifiedTableCacheSources.cend(),
      [selectedBlock](const VerifiedTableCacheSourcePending& item) {
        return item.kind == DwgVerifiedTableCacheSourceKind::BlockEntity
            && item.handle == selectedBlock;
      });
  if (record == m_verifiedTableCacheSources.cend()
      || block == m_verifiedTableCacheSources.cend()
      || !record->blockRecordModel || !block->blockModel
      || record->version != DRW::AC1018 || block->version != DRW::AC1018)
    return;
  const auto matchesFinalLedger = [this](
          const VerifiedTableCacheSourcePending& item) noexcept {
    const auto index = m_dwgSourceFrameIndexes.find(item.handle);
    if (index == m_dwgSourceFrameIndexes.end()
        || index->second >= m_dwgSourceFrameLedger.size())
      return false;
    const auto& source = m_dwgSourceFrameLedger[index->second];
    return source.m_handle == item.handle
        && source.m_sourceOffset == item.offset
        && source.m_sourceMapOrdinal == item.ordinal
        && source.m_sourceOffsetSpace == item.space
        && source.m_disposition == DRW_DwgFrameDisposition::Published
        && source.m_publicationCount == 1u
        && item.frame.offset() == item.offset;
  };
  if (!matchesFinalLedger(*record) || !matchesFinalLedger(*block))
    return;
  for (const auto *item : {&*record, &*block}) {
    DwgVerifiedTableCacheSourceTicket ticket(
        item->kind, item->version, item->handle, item->offset, item->ordinal,
        item->space, item->frame, item->blockRecordModel.get(),
        item->blockModel.get());
    sink->verifiedTableCacheSource(ticket);
  }
  std::vector<VerifiedTableCacheSourcePending>().swap(
      m_verifiedTableCacheSources);
  m_verifiedTableCacheSourceBytes = 0u;
}

bool dwgReader::publishDeferredRawObject(
    DRW_Interface &intfa, const DRW_UnsupportedObject &raw) {
  const bool hasFrameCoverage =
      m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable;
  DwgSourceFrameId source;
  if (hasFrameCoverage) {
    source = sourceFrameIdForHandle(raw.m_handle);
    if (m_dwgSourceFrameIndexes.find(raw.m_handle) ==
        m_dwgSourceFrameIndexes.end()) {
      return reportDwgFrameTransitionFailure(source);
    }
  }
  try {
    intfa.addUnsupportedObject(raw);
  } catch (...) {
    if (hasFrameCoverage) {
      (void)markDwgFrameOutcome(
          source, DRW_DwgFrameDisposition::Failed,
          DRW_DwgFrameCoverageReason::CallbackException);
    }
    return false;
  }
  if (hasFrameCoverage) {
    DRW_DwgFramePublication publication;
    publication.m_version = raw.m_version;
    publication.m_handle = raw.m_handle;
    publication.m_sourceOffset = source.offset;
    publication.m_sourceMapOrdinal = source.ordinal;
    publication.m_sourceOffsetSpace = source.offsetSpace;
    publication.m_hasSourceLocation = true;
    publication.m_encodedType = raw.m_objectType;
    publication.m_resolvedType = raw.m_objectType;
    publication.m_isEntity = raw.m_isEntity;
    publication.m_isCustomClass = raw.m_isCustomClass;
    publication.m_recordName = raw.m_recordName;
    publication.m_className = raw.m_className;
    publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
    publication.m_parentHandle = raw.m_parentHandle;
    publication.m_reactorHandles = raw.m_reactorHandles;
    publication.m_xDictHandle = raw.m_xDictHandle;
    publication.m_numReactors = raw.m_numReactors;
    publication.m_xDictFlag = raw.m_xDictFlag;
    publication.m_carrier =
        raw.m_recordName
                == DRW_UnsupportedObject::vportEntityHeaderControlRecordName()
            ? DRW_DwgFramePublication::Carrier::Control
            : DRW_DwgFramePublication::Carrier::Raw;
    if (!publishDwgFramePublication(intfa, std::move(publication)))
      return false;
  }
  return true;
}

bool dwgReader::publishDeferredRawObjects(
    DRW_Interface &intfa, std::vector<DRW_UnsupportedObject> &objects) {
  for (const DRW_UnsupportedObject &raw : objects) {
    if (!publishDeferredRawObject(intfa, raw))
      return false;
  }
  objects.clear();
  return true;
}

/**
 * Reads a dwg drawing object (dwg object object) given its offset in the file
 */
bool dwgReader::hasUsableDwgNodReference() const noexcept {
  // Existing authored HEADERs carry an explicit absolute null placeholder.
  // Relative codes6+ with a zero payload are not absolute null references.
  return m_dwgNodReference
      && DRW_Header::isUsableDwgNamedObjectDictionaryReference(*m_dwgNodReference);
}

void dwgReader::warnDwgNodReference(std::uint64_t expected,
                                    std::uint64_t observed,
                                    const objHandle* object,
                                    DwgIntegrityAddressSpace offsetSpace) noexcept {
  m_dwgNodFailureReported = true;
  const auto handle = hasUsableDwgNodReference()
      ? m_dwgNodReference->ref : 0u;
  recordIntegrityDiagnostic(DwgIntegritySeverity::Warning, offsetSpace,
      DwgIntegrityPhase::SectionParser,
      DwgIntegrityCheckKind::NamedObjectDictionaryReference,
      secEnum::OBJECTS, -1, "AcDb:AcDbObjects", 0u, false,
      object != nullptr ? object->loc : 0u, object != nullptr,
      handle, handle != 0u, expected, observed, true);
}

namespace {

// DWG control-object layouts do not use one common count field.  The
// listed controls encode numEntries as FIELD_BS; the remaining controls
// use FIELD_BL (dwg.spec control-object definitions).
bool controlHasPhantomEntries(std::int16_t objectType) {
  return objectType == DRW::DwgBlockControlObjectType ||
         objectType == DRW::DwgLTypeControlObjectType;
}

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
  const Value parsed = (probe.*reader)();
  std::uint64_t parsedBit = 0;
  if (!probe.isGood() || !controlCurrentBit(probe, parsedBit) ||
      parsedBit > endBit)
    return false;
  buffer = probe;
  value = parsed;
  return true;
}

bool readControlBitShort(dwgBuffer &buffer, std::uint64_t endBit, std::int32_t &value) {
  return readControlValue(buffer, endBit, &dwgBuffer::getBitShort, value);
}

bool readControlBitLong(dwgBuffer &buffer, std::uint64_t endBit, std::int32_t &value) {
  return readControlValue(buffer, endBit, &dwgBuffer::getBitLong, value);
}

bool readControlRawChar(dwgBuffer &buffer, std::uint64_t endBit, std::uint8_t &value) {
  return readControlValue(buffer, endBit, &dwgBuffer::getRawChar8, value);
}

bool readControlBit(dwgBuffer &buffer, std::uint64_t endBit, bool &value) {
  return readControlValue(buffer, endBit, &dwgBuffer::getBit, value);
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
  // R2007 controls declare the data/handle split in the object header.
  // Zero cannot identify either stream, including for an otherwise readable
  // inline payload. Historical full-frame profiles still have a nonzero size.
  if (version == DRW::AC1021 && objSize == 0u)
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
    countRead = drw_detail::controlEntryCountUsesBitShort(oType)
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
