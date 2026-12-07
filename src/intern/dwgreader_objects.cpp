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

using drw_detail::RawObjectShell;
using drw_detail::maxVerifiedTableCandidateCount;

namespace {

std::string normalizeDwgClassToken(const std::string &value) {
  std::string token;
  token.reserve(value.size());
  for (unsigned char ch : value) {
    if (std::isalnum(ch))
      token.push_back(static_cast<char>(std::toupper(ch)));
  }
  if (token.rfind("ACDB", 0) == 0)
    token.erase(0, 4);
  const std::string suffix = "CLASS";
  if (token.size() >= suffix.size() &&
      token.compare(token.size() - suffix.size(), suffix.size(), suffix) == 0) {
    token.erase(token.size() - suffix.size());
  }
  return token;
}

bool isValidatedRawCustomObjectShell(const DRW_Class *objectClass) {
  if (objectClass == nullptr)
    return false;
  const std::string recordName = normalizeDwgClassToken(objectClass->recName);
  const std::string className = normalizeDwgClassToken(objectClass->className);
  return recordName == "LINERES" || recordName == "CIRCARCRES" ||
         recordName == "TABLETEMPLATE" || className == "LINERES" ||
         className == "CIRCARCRES" || className == "TABLETEMPLATE";
}

bool isCenterLineActionBodyClass(const DRW_Class *objectClass) {
  if (objectClass == nullptr)
    return false;
  return normalizeDwgClassToken(objectClass->recName) ==
             "CENTERLINEACTIONBODY" ||
         normalizeDwgClassToken(objectClass->className) ==
             "CENTERLINEACTIONBODY";
}

bool isAssociativeDimensionDependencyBodyClass(
    const DRW_Class *objectClass) {
  if (objectClass == nullptr)
    return false;
  return normalizeDwgClassToken(objectClass->recName) ==
             "ASSOCDIMDEPENDENCYBODY" ||
         normalizeDwgClassToken(objectClass->className) ==
             "ASSOCDIMDEPENDENCYBODY";
}

bool objectContextKindFromClassNames(const std::string &recName,
                                     const std::string &className,
                                     DRW_ObjectContextData::Kind &kind) {
  const std::string rn = normalizeDwgClassToken(recName);
  const std::string cn = normalizeDwgClassToken(className);
  const auto matches = [&](const char *compact, const char *verbose = nullptr) {
    return rn == compact || cn == compact ||
           (verbose != nullptr && (rn == verbose || cn == verbose));
  };

  if (matches("ANNOTSCALEOBJECTCONTEXTDATA",
              "ANNOTATIONSCALEOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::AnnotScale;
    return true;
  }
  if (matches("TEXTOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::Text;
    return true;
  }
  if (matches("MTEXTOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::MText;
    return true;
  }
  if (matches("MTEXTATTRIBUTEOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::MTextAttribute;
    return true;
  }
  if (matches("ORDDIMOBJECTCONTEXTDATA",
              "ORDINATEDIMENSIONOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::OrdinateDimension;
    return true;
  }
  if (matches("ALDIMOBJECTCONTEXTDATA", "ALIGNEDDIMENSIONOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::AlignedDimension;
    return true;
  }
  if (matches("ANGDIMOBJECTCONTEXTDATA", "ANGULARDIMENSIONOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::AngularDimension;
    return true;
  }
  if (matches("RADIMOBJECTCONTEXTDATA", "RADIALDIMENSIONOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::RadialDimension;
    return true;
  }
  if (matches("RADIMLGOBJECTCONTEXTDATA",
              "LARGERADIALDIMENSIONOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::LargeRadialDimension;
    return true;
  }
  if (matches("DMDIMOBJECTCONTEXTDATA",
              "DIAMETRICDIMENSIONOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::DiameterDimension;
    return true;
  }
  if (matches("LEADEROBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::Leader;
    return true;
  }
  if (matches("BLKREFOBJECTCONTEXTDATA", "BLOCKREFERENCEOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::BlockReference;
    return true;
  }
  if (matches("FCFOBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::Fcf;
    return true;
  }
  if (matches("MLEADEROBJECTCONTEXTDATA")) {
    kind = DRW_ObjectContextData::Kind::MLeader;
    return true;
  }

  return false;
}

} // namespace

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

bool dwgReader::publishDeferredRawObjects(
    DRW_Interface &intfa, std::vector<DRW_UnsupportedObject> &objects) {
  for (const DRW_UnsupportedObject &raw : objects) {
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

bool dwgReader::readDwgObject(dwgBuffer *dbuf, objHandle &obj,
                              DRW_Interface &intfa, bool *frameFailure,
                              DwgIntegrityAddressSpace offsetSpace) {
  bool ret = true;
  const auto failStructural = [frameFailure]() {
    if (frameFailure)
      *frameFailure = true;
    return false;
  };
  if (frameFailure)
    *frameFailure = false;

  if (dbuf == nullptr) {
    recordObjectFrameFailure(obj, offsetSpace);
    return failStructural();
  }

  try {
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, obj.loc)) {
      recordObjectFrameFailure(obj, offsetSpace);
      if (frameFailure)
        *frameFailure = true;
      DRW_DBG(" Warning: readDwgObject, invalid object frame\n");
      return false;
    }
    DwgFrameClassification classification;
    if (!classifyDwgSourceFrame(dbuf, obj, classification)) {
      recordObjectFrameFailure(obj, offsetSpace);
      DRW_DBG(" Warning: readDwgObject, missing object type\n");
      return failStructural();
    }
    if (classification.route == DwgFrameClassification::Route::BlockDelimiter) {
      recordObjectFrameFailure(obj, offsetSpace);
      DRW_DBG(" Warning: readDwgObject, misplaced block delimiter\n");
      return failStructural();
    }
    if (classification.route != DwgFrameClassification::Route::Object) {
      recordObjectFrameFailure(obj, offsetSpace);
      DRW_DBG(" Warning: readDwgObject, object frame routed as entity\n");
      return failStructural();
    }

    const std::uint32_t bs = frame.bodyBitSize();
    auto &tmpByteStr = frame.body();
    const std::size_t size = tmpByteStr.size();
    dwgBuffer buff(tmpByteStr.data(), size, &decoder);
    const std::int16_t encodedType = classification.encodedType;
    const std::int16_t oType = classification.resolvedType;
    const bool namedObjectRoot = hasUsableDwgNodReference()
        && m_dwgNodReference->ref64 != 0u
        && m_dwgNodReference->ref64 == obj.handle;
    if (namedObjectRoot && oType != dwgObjType::DICTIONARY)
      warnDwgNodReference(dwgObjType::DICTIONARY,
                          static_cast<std::uint16_t>(oType), &obj, offsetSpace);
    const DRW_Class *resolvedClass = classification.resolvedClass;
    const bool fixedObjectShell = classification.fixedObjectShell;
    const bool rawCustomObjectShell =
        isValidatedRawCustomObjectShell(resolvedClass);
    const bool centerLineActionBody =
        isCenterLineActionBodyClass(resolvedClass);
    std::optional<DRW_DwgDictionaryMembership> dictionaryMembership;
    std::optional<DRW_DwgGroupMembership> groupMembership;
    std::optional<DRW_DwgSortEntsMembership> sortEntsMembership;
    std::optional<DRW_DwgFieldListMembership> fieldListMembership;
    std::optional<DRW_DwgFieldPayloadReceipt> fieldPayloadReceipt;
    std::optional<DRW_Field> fieldOutput;
    std::optional<DRW_FieldList> fieldListOutput;
    std::optional<DRW_UnsupportedObject> fieldRawOutput;
    std::optional<DRW_DwgDictionaryWithDefaultMembership>
        dictionaryWithDefaultMembership;
    std::optional<DRW_DwgTypedReference> typedReference;
    obj.type = static_cast<std::uint32_t>(oType);
    // Validate the shared OBJECTS prologue before dispatch. Every typed table
    // object consumes this same common handle before its class-specific body;
    // checking it on an independent cursor prevents a map entry from
    // publishing a valid-looking object under a different handle.
    dwgBuffer commonBuffer = buff.forkIndependent();
    dwgBuffer commonStringBuffer = buff.forkIndependent();
    DRW_Dictionary commonObject;
    const bool commonParsed = commonObject.DRW_TableEntry::parseDwg(
        version, &commonBuffer,
        version > DRW::AC1018 ? &commonStringBuffer : nullptr, bs);
    if (!commonParsed || !commonBuffer.isGood() ||
        (version > DRW::AC1018 && !commonStringBuffer.isGood()) ||
        commonObject.handle != obj.handle) {
      recordObjectFrameFailure(obj, offsetSpace);
      DRW_DBG(" Warning: readDwgObject, invalid common prologue or handle\n");
      // The object-map entry and outer size-delimited frame are already
      // bounded. Treat a malformed record prologue as one failed object and
      // continue at the next independent object-map location; callers still
      // receive a failed-frame disposition and strict output remains closed.
      return false;
    }
    if (version > DRW::AC1018 &&
        !commonObject.DRW_TableEntry::parseDwgCommonHandleData(version,
            &commonBuffer, false,
            oType == dwgObjType::IMAGEDEF)) {
      recordObjectFrameFailure(obj, offsetSpace);
      DRW_DBG(" Warning: readDwgObject, invalid common handle tail\n");
      // As with a bad common prologue, this failure is bounded to the current
      // size-delimited object. Mark this frame failed but leave independent
      // object-map records readable; strict output and integrity-sensitive
      // partial output still reject the source.
      return false;
    }
    DRW_DwgFramePublication publication;
    publication.m_version = version;
    publication.m_handle = obj.handle;
    publication.m_sourceOffset = obj.loc;
    publication.m_sourceMapOrdinal = obj.sourceOrdinal;
    publication.m_sourceOffsetSpace = obj.sourceOffsetSpace;
    publication.m_hasSourceLocation = true;
    publication.m_encodedType = encodedType;
    publication.m_resolvedType = oType;
    publication.m_isCustomClass = resolvedClass != nullptr;
    if (resolvedClass != nullptr) {
      publication.m_recordName = resolvedClass->recName;
      publication.m_className = resolvedClass->className;
    }
    publication.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
        commonObject.hasDwgCommonLinkTail(), commonObject.parentHandle,
        commonObject.reactorHandles, commonObject.reactorCount(),
        commonObject.xDictHandle));
    publication.m_parentHandle = commonObject.parentHandle;
    publication.m_reactorHandles = commonObject.reactorHandles;
    publication.m_xDictHandle = commonObject.xDictHandle;
    publication.m_numReactors = commonObject.reactorCount();
    publication.m_xDictFlag = commonObject.extensionDictionaryFlag();
    const auto failReceiptPreflight = [this, &obj]() {
      if (m_dwgFrameCoverageStatus !=
          DRW_DwgFrameCoverageStatus::NotAvailable) {
        (void)markDwgFrameOutcome(sourceFrameId(obj),
                                  DRW_DwgFrameDisposition::Failed,
                                  DRW_DwgFrameCoverageReason::ReceiptFailure);
      }
      return false;
    };
    bool rawViewIssued = false;
    bool rawViewHasTypedPeer = false;
    auto makeRawObject = [&](int rawType, const DRW_Class *cls = nullptr,
                             bool typedPeer = true) {
      rawViewIssued = true;
      rawViewHasTypedPeer = rawViewHasTypedPeer || typedPeer;
      DRW_UnsupportedObject raw;
      raw.m_version = version;
      raw.m_objectType = rawType;
      raw.m_handle = obj.handle;
      raw.m_parentHandle = DRW::NoHandle;
      raw.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
          commonObject.hasDwgCommonLinkTail(), commonObject.parentHandle,
          commonObject.reactorHandles, commonObject.reactorCount(),
          commonObject.xDictHandle));
      if (raw.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Unknown) {
        raw.m_parentHandle = commonObject.parentHandle;
        raw.m_reactorHandles = commonObject.reactorHandles;
        raw.m_xDictHandle = commonObject.xDictHandle;
        raw.m_numReactors = commonObject.reactorCount();
        raw.m_xDictFlag = commonObject.extensionDictionaryFlag();
      }
      raw.m_bodyBitSize = bs;
      raw.m_objectOffset = obj.loc;
      raw.m_objectSize = static_cast<std::uint32_t>(size);
      raw.m_isEntity = false;
      raw.m_isCustomClass = cls != nullptr;
      if (cls != nullptr) {
        raw.m_hasClassDefinition = true;
        raw.m_classProxyFlag = static_cast<std::uint16_t>(cls->proxyFlag);
        raw.m_classAppName = cls->appName;
        raw.m_classWasProxy = cls->wasaProxyFlag != 0;
        raw.m_classEntityFlagRaw = cls->entityFlagRaw;
        raw.m_classDwgVersion = cls->dwgVersion;
        raw.m_classMaintenanceVersion = cls->maintenanceVersion;
        raw.m_classUnknown1 = cls->unknown1;
        raw.m_classUnknown2 = cls->unknown2;
        raw.m_recordName = cls->recName;
        raw.m_className = cls->className;
      }
      raw.m_hasDataStorage = commonObject.hasDataStorageBinaryData();
      raw.m_rawBytes = tmpByteStr;
      return raw;
    };
    // OBJECTS are parsed only after the APPID and layer tables are complete.
    const auto parseDwgEntry = [this, &buff, bs](auto &entry) {
      return entry.parseDwg(version, &buff, bs) && buff.isGood();
    };
    // Resolve deferred references before the typed callback, as for table
    // records and entities.
    const auto parseTableEntry = [this, &parseDwgEntry](auto &entry) {
      if (!parseDwgEntry(entry))
        return false;
      parseAttribs(&entry);
      return true;
    };
    const auto parseDbColorEntry = [this, &intfa, &parseDwgEntry](DRW_DbColor &entry) {
      if (!parseDwgEntry(entry))
        return false;
      // The opt-in source observer sees the original roles before parseAttribs
      // resolves their names and clears the deferred vectors.
      auto *source = dynamic_cast<DRW_DwgDbColorEedSourceHandler*>(&intfa);
      if (source != nullptr && source->wantsDwgDbColorEedSource())
        source->addDwgDbColorEedSource(
            version, entry.handle, entry.pendingAppIdResolutions,
            entry.pendingLayerRefResolutions);
      parseAttribs(&entry);
      return true;
    };
    const DRW::Version sourceVersion = version;
    const auto publishValidatedCommonLinks =
        [sourceVersion, &commonObject, &publication, &obj](
            const DRW_TableEntry& entry, bool qualifyR2000Group = false) {
          const bool legacyInline = sourceVersion == DRW::AC1012
              || sourceVersion == DRW::AC1014
              || (sourceVersion == DRW::AC1015 && qualifyR2000Group
                  && entry.hasDwgCommonLinkTail());
          const bool modernBound = sourceVersion > DRW::AC1018;
          if (!legacyInline && !modernBound)
            return true;
          if (!entry.hasDwgCommonLinkTail() || entry.handle != obj.handle
              || entry.reactorCount() != commonObject.reactorCount()
              || entry.extensionDictionaryFlag()
                  != commonObject.extensionDictionaryFlag())
            return false;
          if (modernBound
              && (entry.parentHandle != commonObject.parentHandle
                  || entry.reactorHandles != commonObject.reactorHandles
                  || entry.xDictHandle != commonObject.xDictHandle))
            return false;

          // In legacy inline profiles, the typed parser checks the inline common-handle
          // sequence as part of their typed payload. R2007+ exposes the
          // common links in the shared handle stream as well as in the typed
          // record; require exact agreement before publishing either view.
          // In both cases, wait until the typed parser has validated its
          // complete payload and handle roles.
          commonObject.parentHandle = entry.parentHandle;
          commonObject.reactorHandles = entry.reactorHandles;
          commonObject.xDictHandle = entry.xDictHandle;
          commonObject.setDwgCommonLinkTailValidated(true);
          publication.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
              true, entry.parentHandle, entry.reactorHandles,
              entry.reactorCount(), entry.xDictHandle));
          publication.m_parentHandle = entry.parentHandle;
          publication.m_reactorHandles = entry.reactorHandles;
          publication.m_xDictHandle = entry.xDictHandle;
          DRW_DBG("Typed object common links qualified for handle ");
          DRW_DBGH(entry.handle);
          DRW_DBG(" reactors=");
          DRW_DBG(entry.reactorCount());
          DRW_DBG(" parent=");
          DRW_DBGH(entry.parentHandle);
          DRW_DBG(" xdict=");
          DRW_DBGH(entry.xDictHandle);
          DRW_DBG("\n");
          return true;
        };

    if (fixedObjectShell) {
      RawObjectShell shell;
      ret = shell.parseDwg(version, &buff, bs) && buff.isGood();
      if (ret) {
        DRW_UnsupportedObject raw = makeRawObject(oType, nullptr, false);
        raw.m_recordName = DRW_UnsupportedObject::fixedObjectShellName(oType);
        intfa.addUnsupportedObject(raw);
      }
    } else if (rawCustomObjectShell) {
      RawObjectShell shell;
      ret = shell.parseDwg(version, &buff, bs) && buff.isGood();
      if (ret)
        intfa.addUnsupportedObject(makeRawObject(oType, resolvedClass, false));
    } else
      switch (oType) {
      case dwgObjType::DICTIONARY: {
        DRW_Dictionary e;
        ret = parseTableEntry(e);
        if (ret)
          ret = publishValidatedCommonLinks(e);
        if (ret) {
          if (e.hasCompleteDwgEntries()) {
            DRW_DwgDictionaryMembership receipt;
            receipt.m_version = version;
            receipt.m_dictionaryHandle = obj.handle;
            receipt.m_sourceOffset = obj.loc;
            receipt.m_sourceMapOrdinal = obj.sourceOrdinal;
            receipt.m_sourceOffsetSpace = obj.sourceOffsetSpace;
            receipt.m_hasSourceLocation = true;
            receipt.m_complete = true;
            receipt.m_entries.reserve(e.m_entries.size());
            for (const DRW_Dictionary::Entry &entry : e.m_entries) {
              receipt.m_entries.push_back({entry.m_name, entry.m_handle});
            }
            dictionaryMembership = std::move(receipt);
          }
          if (namedObjectRoot && e.hasCompleteDwgEntries()
              && e.parentHandle == DRW::NoHandle && !m_dwgNodPublished) {
            intfa.addNamedObjectDictionary(e);
            m_dwgNodPublished = true;
          } else {
            if (namedObjectRoot) {
              if (!e.hasCompleteDwgEntries())
                warnDwgNodReference(1u, 0u, &obj, offsetSpace);
              else if (e.parentHandle != DRW::NoHandle)
                warnDwgNodReference(0u, e.parentHandle, &obj, offsetSpace);
              else {
                warnDwgNodReference(1u, 2u, &obj, offsetSpace);
                ret = false;
                break;
              }
            }
            intfa.addDictionary(e);
          }
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::GROUP: {
        DRW_Group e;
        ret = parseTableEntry(e);
        if (ret && !e.hasCompleteDwgEntityHandles()) {
          // A structurally readable GROUP with an unqualified member role
          // keeps its original frame without typed membership; any common
          // links come only from the independently parsed common shell.
          ++m_skippedUnsupportedObjects["GROUP"];
          intfa.addUnsupportedObject(makeRawObject(oType, nullptr, false));
          break;
        }
        if (ret)
          ret = publishValidatedCommonLinks(e, /*qualifyR2000Group=*/true);
        if (ret) {
          if (!e.hasCompleteDwgEntityHandles()) {
            ret = failReceiptPreflight();
            break;
          }
          DRW_DwgGroupMembership receipt;
          receipt.m_version = version;
          receipt.m_groupHandle = obj.handle;
          receipt.m_sourceOffset = obj.loc;
          receipt.m_sourceMapOrdinal = obj.sourceOrdinal;
          receipt.m_sourceOffsetSpace = obj.sourceOffsetSpace;
          receipt.m_hasSourceLocation = true;
          receipt.m_complete = true;
          receipt.m_entries.reserve(e.m_entityHandles.size());
          for (std::size_t index = 0; index < e.m_entityHandles.size();
               ++index) {
            receipt.m_entries.push_back(
                {e.m_entityHandles[index], static_cast<std::uint32_t>(index)});
          }
          groupMembership = std::move(receipt);
          normalizeDwgFramePublication(publication);
          if (m_dwgFrameCoverageStatus !=
                  DRW_DwgFrameCoverageStatus::NotAvailable &&
              !validateDwgFramePublicationStaticArtifacts(
                  publication,
                  {nullptr, nullptr, nullptr, &*groupMembership})) {
            ret = failReceiptPreflight();
            break;
          }
          intfa.addGroup(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::MLINESTYLE: {
        DRW_MLineStyle e;
        ret = parseTableEntry(e);
        if (ret) {
          mlineStyleNameMap[obj.handle] = e.name;
          intfa.addMLineStyle(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::XRECORD: {
        DRW_XRecord e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.addXRecord(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::ACDBPLACEHOLDER: {
        DRW_AcDbPlaceholder e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.addAcDbPlaceholder(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::VBA_PROJECT: {
        DRW_VbaProject e;
        ret = parseTableEntry(e);
        if (ret) {
          DRW_UnsupportedObject raw = makeRawObject(oType);
          raw.m_recordName = "VBA_PROJECT";
          raw.m_className = "AcDbVbaProject";
          intfa.addVbaProject(e);
          intfa.addUnsupportedObject(raw);
        }
        break;
      }
      case dwgObjType::VX_CONTROL: {
        DRW_VxControl e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.addVxControl(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::PROXY_OBJECT: {
        DRW_ProxyObject e;
        // A failed proxy-object body is not a lossless raw carrier: its
        // metadata parser has already established that the declared
        // object layout is truncated or invalid.
        ret = parseTableEntry(e);
        if (ret) {
          DRW_UnsupportedObject raw = makeRawObject(oType);
          raw.m_recordName = "ACAD_PROXY_OBJECT";
          raw.m_className = "AcDbProxyObject";
          intfa.addProxyObject(e);
          intfa.addUnsupportedObject(raw);
        }
        break;
      }
      case dwgObjType::LAYOUT: {
        DRW_Layout e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.addLayout(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::IMAGEDEF: {
        DRW_ImageDef e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.linkImage(&e);
          // IMAGEDEF may use a file-local CLASSES ordinal. Preserve that
          // encoded identity and its class envelope, not only resolved102.
          intfa.addUnsupportedObject(makeRawObject(encodedType, resolvedClass));
        }
        break;
      }
      case dwgObjType::DBCOLOR: {
        DRW_DbColor e;
        ret = parseDbColorEntry(e);
        if (ret) {
          std::string formatted =
              e.bookName.empty() ? e.name : (e.bookName + "$" + e.name);
          dbColorMap[obj.handle] = {e.rgb, formatted};
          intfa.addDbColor(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::VPORT_ENTITY_HEADER: {
        DRW_ViewportEntityHeader e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.addViewportEntityHeader(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::BLOCKREPRESENTATION: {
        DRW_BlockRepresentationData e;
        ret = parseTableEntry(e);
        if (ret) {
          intfa.addBlockRepresentationData(e);
          intfa.addUnsupportedObject(makeRawObject(oType));
        }
        break;
      }
      case dwgObjType::UNKNOWN_9:
      case dwgObjType::UNKNOWN_36:
      case dwgObjType::UNKNOWN_37:
      case dwgObjType::UNKNOWN_3A:
      case dwgObjType::UNKNOWN_3B:
      case dwgObjType::DUMMY:
      case dwgObjType::LONG_TRANSACTION: {
        // These fixed OBJECTS types are intentionally opaque in the
        // cross-reader oracles. The validated frame is the contract:
        // retain its exact bytes without guessing a version-specific
        // body layout or leaving it in the deferred/skipped maps.
        const char *recordName = nullptr;
        switch (oType) {
        case dwgObjType::UNKNOWN_9:
          recordName = "UNKNOWN_9";
          break;
        case dwgObjType::UNKNOWN_36:
          recordName = "UNKNOWN_36";
          break;
        case dwgObjType::UNKNOWN_37:
          recordName = "UNKNOWN_37";
          break;
        case dwgObjType::UNKNOWN_3A:
          recordName = "UNKNOWN_3A";
          break;
        case dwgObjType::UNKNOWN_3B:
          recordName = "UNKNOWN_3B";
          break;
        case dwgObjType::DUMMY:
          recordName = "DUMMY";
          break;
        case dwgObjType::LONG_TRANSACTION:
          recordName = "LONG_TRANSACTION";
          break;
        default:
          break;
        }
        DRW_UnsupportedObject raw = makeRawObject(oType, nullptr, false);
        raw.m_recordName = recordName;
        ret = buff.isGood();
        if (ret)
          intfa.addUnsupportedObject(raw);
        break;
      }
      default:
        // Custom-class objects (oType >= 500) — look up by classesmap
        // recName.  MLEADERSTYLE lives here (ODA spec §20.4.87) and
        // mirrors the WIPEOUT-from-entity dispatch pattern added in
        // commit a05908400 / 8e6730e5b.
        if (oType >= 500) {
          auto cit = classesmap.find(oType);
          if (cit != classesmap.end() && cit->second) {
            const std::string &rn = cit->second->recName;
            if (rn == "DBCOLOR" || rn == "ACDBCOLOR" ||
                cit->second->className == "AcDbColor") {
              DRW_DbColor e;
              ret = parseDbColorEntry(e);
              if (ret) {
                std::string formatted =
                    e.bookName.empty() ? e.name : (e.bookName + "$" + e.name);
                dbColorMap[obj.handle] = {e.rgb, formatted};
                intfa.addDbColor(e);
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
              }
              break;
            }
            if (rn == "VXCONTROL" || rn == "VX_CONTROL" ||
                cit->second->className == "AcDbVxControl") {
              DRW_VxControl e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addVxControl(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "VXTABLERECORD" || rn == "VX_TABLE_RECORD" ||
                cit->second->className == "AcDbVxTableRecord") {
              DRW_VxTableRecord e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addVxTableRecord(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "TVDEVICEPROPERTIES" ||
                cit->second->className == "AcDbTvDeviceProperties") {
              DRW_TvDeviceProperties e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addTvDeviceProperties(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "CSACDOCUMENTOPTIONS") {
              DRW_CsacDocumentOptions e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addCsacDocumentOptions(e);
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
              }
              break;
            }
            if (rn == "CONTEXTDATAMANAGER" ||
                cit->second->className == "AcDbContextDataManager") {
              DRW_ContextDataManager e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addContextDataManager(e);
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
              }
              break;
            }
            if (rn == "SUNSTUDY" || rn == "ACDBSUNSTUDY" ||
                cit->second->className == "AcDbSunStudy") {
              DRW_SunStudy e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSunStudy(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "MOTIONPATH" || rn == "ACDBMOTIONPATH" ||
                cit->second->className == "AcDbMotionPath") {
              DRW_MotionPath e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addMotionPath(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "CURVEPATH" || rn == "ACDBCURVEPATH" ||
                cit->second->className == "AcDbCurvePath") {
              DRW_CurvePath e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addCurvePath(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "POINTPATH" || rn == "ACDBPOINTPATH" ||
                cit->second->className == "AcDbPointPath") {
              DRW_PointPath e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addPointPath(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "OBJECT_PTR" || rn == "OBJECTPTR" ||
                rn == "ACDBOBJECTPTR" ||
                cit->second->className == "AcDbObjectPtr") {
              DRW_ObjectPtr e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addObjectPtr(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "PARTIAL_VIEWING_INDEX" || rn == "PARTIALVIEWINGINDEX" ||
                rn == "ACDBPARTIALVIEWINGINDEX" ||
                cit->second->className == "AcDbPartialViewingIndex") {
              DRW_PartialViewingIndex e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addPartialViewingIndex(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "RENDERSETTINGS" || rn == "ACDBRENDERSETTINGS" ||
                cit->second->className == "AcDbRenderSettings" ||
                rn == "RAPIDRTRENDERSETTINGS" ||
                rn == "ACDBRAPIDRTRENDERSETTINGS" ||
                cit->second->className == "AcDbRapidRTRenderSettings" ||
                rn == "MENTALRAYRENDERSETTINGS" ||
                rn == "ACDBMENTALRAYRENDERSETTINGS" ||
                cit->second->className == "AcDbMentalRayRenderSettings" ||
                rn == "RENDERENTRY" ||
                cit->second->className == "AcDbRenderEntry" ||
                rn == "RENDERENVIRONMENT" ||
                cit->second->className == "AcDbRenderEnvironment" ||
                rn == "RENDERGLOBAL" ||
                cit->second->className == "AcDbRenderGlobal") {
              DRW_RenderSettings settings;
              if (rn == "RENDERSETTINGS" || rn == "ACDBRENDERSETTINGS" ||
                  cit->second->className == "AcDbRenderSettings")
                settings.m_kind = DRW_RenderSettings::Settings;
              else if (rn == "RAPIDRTRENDERSETTINGS" ||
                       rn == "ACDBRAPIDRTRENDERSETTINGS" ||
                       cit->second->className == "AcDbRapidRTRenderSettings")
                settings.m_kind = DRW_RenderSettings::RapidRT;
              else if (rn == "MENTALRAYRENDERSETTINGS" ||
                       rn == "ACDBMENTALRAYRENDERSETTINGS" ||
                       cit->second->className == "AcDbMentalRayRenderSettings")
                settings.m_kind = DRW_RenderSettings::MentalRay;
              else if (rn == "RENDERENTRY" ||
                       cit->second->className == "AcDbRenderEntry")
                settings.m_kind = DRW_RenderSettings::Entry;
              else if (rn == "RENDERENVIRONMENT" ||
                       cit->second->className == "AcDbRenderEnvironment")
                settings.m_kind = DRW_RenderSettings::Environment;
              else
                settings.m_kind = DRW_RenderSettings::Global;
              ret = parseTableEntry(settings);
              if (ret) {
                intfa.addRenderSettings(settings);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (dwgReaderDetail::isR14RenderRawOnlyProfile(
                             version, cit->second)) {
                // The frame, CRC, common prologue and handle were validated
                // independently before the typed parser ran. These R14
                // bodies are not established; retain the original bytes only
                // and keep output gated by the unmodeled-source counters.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                ++m_skippedCustomClasses[cit->second->className];
                ++m_skippedUnsupportedObjects[rn];
                ret = true;
                DRW_DBG("[r14-render-raw-only class=");
                DRW_DBG(cit->second->className.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(obj.handle);
                DRW_DBG("]\n");
              }
              break;
            }
            if (rn == "SOLIDBACKGROUND" || rn == "SOLID_BACKGROUND" ||
                cit->second->className == "AcDbSolidBackground" ||
                rn == "GRADIENTBACKGROUND" || rn == "GRADIENT_BACKGROUND" ||
                cit->second->className == "AcDbGradientBackground" ||
                rn == "GROUNDPLANEBACKGROUND" ||
                rn == "GROUND_PLANE_BACKGROUND" ||
                cit->second->className == "AcDbGroundPlaneBackground" ||
                rn == "IMAGEBACKGROUND" || rn == "IMAGE_BACKGROUND" ||
                cit->second->className == "AcDbImageBackground" ||
                rn == "IBLBACKGROUND" || rn == "IBL_BACKGROUND" ||
                rn == "RAPIDRTRENDERENVIRONMENT" ||
                cit->second->className == "AcDbIBLBackground" ||
                rn == "SKYLIGHTBACKGROUND" || rn == "SKYLIGHT_BACKGROUND" ||
                cit->second->className == "AcDbSkyBackground") {
              DRW_Background e;
              if (rn == "GRADIENTBACKGROUND" || rn == "GRADIENT_BACKGROUND" ||
                  cit->second->className == "AcDbGradientBackground")
                e.m_kind = DRW_Background::Gradient;
              else if (rn == "GROUNDPLANEBACKGROUND" ||
                       rn == "GROUND_PLANE_BACKGROUND" ||
                       cit->second->className == "AcDbGroundPlaneBackground")
                e.m_kind = DRW_Background::GroundPlane;
              else if (rn == "IMAGEBACKGROUND" || rn == "IMAGE_BACKGROUND" ||
                       cit->second->className == "AcDbImageBackground")
                e.m_kind = DRW_Background::Image;
              else if (rn == "IBLBACKGROUND" || rn == "IBL_BACKGROUND" ||
                       rn == "RAPIDRTRENDERENVIRONMENT" ||
                       cit->second->className == "AcDbIBLBackground")
                e.m_kind = DRW_Background::Ibl;
              else if (rn == "SKYLIGHTBACKGROUND" ||
                       rn == "SKYLIGHT_BACKGROUND" ||
                       cit->second->className == "AcDbSkyBackground")
                e.m_kind = DRW_Background::Skylight;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addBackground(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "SECTION_MANAGER" || rn == "SECTIONMANAGER" ||
                cit->second->className == "AcDbSectionManager") {
              DRW_Section e;
              e.m_kind = DRW_Section::Manager;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSection(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "SECTION_SETTINGS" || rn == "SECTIONSETTINGS" ||
                cit->second->className == "AcDbSectionSettings") {
              DRW_Section e;
              e.m_kind = DRW_Section::Settings;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSection(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "DICTIONARYVAR" ||
                cit->second->className == "AcDbDictionaryVar") {
              DRW_DictionaryVar e;
              ret = parseTableEntry(e);
              if (ret && version == DRW::AC1014)
                ret = publishValidatedCommonLinks(e);
              if (ret) {
                intfa.addDictionaryVar(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "ACDBDICTIONARYWDFLT" || rn == "DICTIONARYWDFLT" ||
                cit->second->className == "AcDbDictionaryWithDefault") {
              const bool legacyRawOnly =
                  dwgReaderDetail::isLegacyDictionaryWithDefaultRawOnlyProfile(
                      version, cit->second);
              dwgBuffer legacyShellProbe = buff.forkIndependent();
              DRW_DictionaryWithDefault e;
              ret = parseTableEntry(e);
              if (!ret && legacyRawOnly) {
                // If the typed body is not recognized, keep only a bounded
                // common shell and raw frame, never a partial typed model.
                RawObjectShell shell;
                ret = shell.parseDwg(version, &legacyShellProbe, bs)
                    && legacyShellProbe.isGood();
                if (ret) {
                  intfa.addUnsupportedObject(
                      makeRawObject(oType, cit->second, false));
                  ++m_skippedCustomClasses[cit->second->className.c_str()];
                  ++m_skippedUnsupportedObjects[cit->second->recName];
                  DRW_DBG("[legacy-dictionary-default-raw-only handle=");
                  DRW_DBG(obj.handle);
                  DRW_DBG("]\n");
                }
                break;
              }
              if (ret) {
                if (!e.hasCompleteDwgEntries() ||
                    !e.isDwgPayloadValid(version)) {
                  ret = failReceiptPreflight();
                  break;
                }
                DRW_DwgTypedReference receipt;
                receipt.m_version = version;
                receipt.m_sourceHandle = obj.handle;
                receipt.m_sourceOffset = obj.loc;
                receipt.m_sourceMapOrdinal = obj.sourceOrdinal;
                receipt.m_sourceOffsetSpace = obj.sourceOffsetSpace;
                receipt.m_hasSourceLocation = true;
                receipt.m_complete = true;
                receipt.m_encodedType = encodedType;
                receipt.m_resolvedType = oType;
                const auto classOrdinal = m_dwgClassNumberOrdinals.find(
                    static_cast<std::uint32_t>(encodedType));
                if (classOrdinal != m_dwgClassNumberOrdinals.end()) {
                  receipt.m_classStreamOrdinal = classOrdinal->second;
                }
                receipt.m_field = DRW_DwgTypedReferenceField::DictionaryDefault;
                receipt.m_referenceCode = DRW::DwgHardPointer;
                receipt.m_targetHandle = e.m_defaultEntryHandle;
                typedReference = std::move(receipt);
                normalizeDwgFramePublication(publication);
                DRW_DwgDictionaryWithDefaultMembership membership;
                membership.m_version = publication.m_version;
                membership.m_dictionaryHandle = publication.m_handle;
                membership.m_sourceOffset = publication.m_sourceOffset;
                membership.m_sourceMapOrdinal = publication.m_sourceMapOrdinal;
                membership.m_sourceOffsetSpace =
                    publication.m_sourceOffsetSpace;
                membership.m_hasSourceLocation =
                    publication.m_hasSourceLocation;
                membership.m_complete = true;
                membership.m_encodedType = publication.m_encodedType;
                membership.m_resolvedType = publication.m_resolvedType;
                membership.m_recordName = publication.m_recordName;
                membership.m_className = publication.m_className;
                membership.m_classStreamOrdinal =
                    publication.m_classStreamOrdinal;
                membership.m_cloning = e.cloning;
                membership.m_hardOwner = e.hardOwner;
                membership.m_defaultEntryHandle = e.m_defaultEntryHandle;
                membership.m_entries.reserve(e.m_entries.size());
                for (const DRW_Dictionary::Entry &entry : e.m_entries) {
                  membership.m_entries.push_back(
                      {entry.m_name, entry.m_handle});
                }
                dictionaryWithDefaultMembership = std::move(membership);
                if (m_dwgFrameCoverageStatus !=
                        DRW_DwgFrameCoverageStatus::NotAvailable &&
                    !validateDwgFramePublicationStaticArtifacts(
                        publication,
                        {nullptr, &*typedReference, nullptr, nullptr, nullptr,
                         nullptr, &*dictionaryWithDefaultMembership})) {
                  ret = failReceiptPreflight();
                  break;
                }
                intfa.addDictionaryWithDefault(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "XRECORD" || cit->second->className == "AcDbXrecord") {
              DRW_XRecord e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addXRecord(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "FIELD" || cit->second->className == "AcDbField") {
              DRW_Field e;
              ret = parseTableEntry(e);
              if (ret) {
                if (e.hasCompleteDwgPayload()) {
                  normalizeDwgFramePublication(publication);
                  DRW_DwgFieldPayloadReceipt receipt;
                  receipt.m_version = version;
                  receipt.m_fieldHandle = obj.handle;
                  receipt.m_sourceOffset = obj.loc;
                  receipt.m_sourceMapOrdinal = obj.sourceOrdinal;
                  receipt.m_sourceOffsetSpace = obj.sourceOffsetSpace;
                  receipt.m_hasSourceLocation = true;
                  receipt.m_complete = true;
                  receipt.m_encodedType = encodedType;
                  receipt.m_resolvedType = oType;
                  receipt.m_recordName = publication.m_recordName;
                  receipt.m_className = publication.m_className;
                  receipt.m_classStreamOrdinal =
                      publication.m_classStreamOrdinal;
                  receipt.m_field = e;
                  fieldPayloadReceipt = std::move(receipt);
                  if (m_dwgFrameCoverageStatus !=
                          DRW_DwgFrameCoverageStatus::NotAvailable &&
                      !validateDwgFramePublicationStaticArtifacts(
                          publication,
                          {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                           nullptr, &*fieldPayloadReceipt})) {
                    ret = failReceiptPreflight();
                    break;
                  }
                  fieldOutput = std::move(e);
                  fieldRawOutput = makeRawObject(oType, cit->second);
                } else {
                  fieldRawOutput = makeRawObject(oType, cit->second, false);
                }
              }
              break;
            }
            if (rn == "FIELDLIST" ||
                cit->second->className == "AcDbFieldList") {
              DRW_FieldList e;
              ret = parseTableEntry(e);
              if (ret) {
                if (!e.hasCompleteDwgEntries()) {
                  ret = failReceiptPreflight();
                  break;
                }
                normalizeDwgFramePublication(publication);
                DRW_DwgFieldListMembership receipt;
                receipt.m_version = version;
                receipt.m_listHandle = obj.handle;
                receipt.m_sourceOffset = obj.loc;
                receipt.m_sourceMapOrdinal = obj.sourceOrdinal;
                receipt.m_sourceOffsetSpace = obj.sourceOffsetSpace;
                receipt.m_hasSourceLocation = true;
                receipt.m_complete = true;
                receipt.m_encodedType = encodedType;
                receipt.m_resolvedType = oType;
                receipt.m_recordName = publication.m_recordName;
                receipt.m_className = publication.m_className;
                receipt.m_classStreamOrdinal = publication.m_classStreamOrdinal;
                receipt.m_entries.reserve(e.m_fieldHandles.size());
                for (std::size_t index = 0; index < e.m_fieldHandles.size();
                     ++index) {
                  receipt.m_entries.push_back(
                      {e.m_fieldHandles[index],
                       static_cast<std::uint32_t>(index)});
                }
                fieldListMembership = std::move(receipt);
                if (m_dwgFrameCoverageStatus !=
                        DRW_DwgFrameCoverageStatus::NotAvailable &&
                    !validateDwgFramePublicationStaticArtifacts(
                        publication, {nullptr, nullptr, nullptr, nullptr,
                                      nullptr, &*fieldListMembership})) {
                  ret = failReceiptPreflight();
                  break;
                }
                fieldListOutput = std::move(e);
                fieldRawOutput = makeRawObject(oType, cit->second);
              }
              break;
            }
            if (rn == "DATATABLE" ||
                cit->second->className == "AcDbDataTable") {
              DRW_DataTable e;
              const bool legacyDataTableRawOnlyProfile =
                  version == DRW::AC1018
                  && rn == "DATATABLE"
                  && cit->second->className == "AcDbDataTable";
              dwgBuffer dataTableShellProbe = buff.forkIndependent();
              ret = parseTableEntry(e);
              // DATATABLE's body is a DEBUG_CLASS ("(varies)") whose
              // cell walk may drift; parseDwg graceful-degrades to the
              // decoded prefix, and the raw shelf preserves the exact
              // bytes so the round-trip stays faithful regardless.
              if (ret) {
                intfa.addDataTable(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (legacyDataTableRawOnlyProfile
                         && RawObjectShell().parseDwg(
                             version, &dataTableShellProbe, bs)
                         && dataTableShellProbe.isGood()) {
                // Preserve this R2004 compatibility occurrence without
                // interpreting its class-specific variable body.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                const std::string &className = cit->second->className;
                const std::string &recordName = cit->second->recName;
                const std::string objectName =
                    recordName.empty() ? className : recordName;
                ++m_skippedCustomClasses[className.empty()
                    ? recordName.c_str() : className.c_str()];
                ++m_skippedUnsupportedObjects[objectName];
                ret = true;
                DRW_DBG("[data-table-raw-only class=");
                DRW_DBG(className.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(obj.handle);
                DRW_DBG("]\n");
              }
              break;
            }
            if (rn == "RASTERVARIABLES" ||
                cit->second->className == "AcDbRasterVariables") {
              DRW_RasterVariables e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addRasterVariables(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "WIPEOUTVARIABLES" ||
                cit->second->className == "AcDbWipeoutVariables") {
              DRW_WipeoutVariables e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addWipeoutVariables(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "SORTENTSTABLE" ||
                cit->second->className == "AcDbSortentsTable") {
              DRW_SortEntsTable e;
              ret = parseTableEntry(e);
              if (ret) {
                if (!e.hasCompleteDwgEntries()) {
                  ret = failReceiptPreflight();
                  break;
                }
                normalizeDwgFramePublication(publication);
                DRW_DwgSortEntsMembership receipt;
                receipt.m_version = version;
                receipt.m_tableHandle = obj.handle;
                receipt.m_sourceOffset = obj.loc;
                receipt.m_sourceMapOrdinal = obj.sourceOrdinal;
                receipt.m_sourceOffsetSpace = obj.sourceOffsetSpace;
                receipt.m_hasSourceLocation = true;
                receipt.m_complete = true;
                receipt.m_encodedType = encodedType;
                receipt.m_resolvedType = oType;
                receipt.m_recordName = publication.m_recordName;
                receipt.m_className = publication.m_className;
                receipt.m_classStreamOrdinal = publication.m_classStreamOrdinal;
                receipt.m_blockOwnerHandle = e.m_blockOwnerHandle;
                receipt.m_entries.reserve(e.m_entityHandles.size());
                for (std::size_t index = 0; index < e.m_entityHandles.size();
                     ++index) {
                  const std::uint32_t sort = e.m_sortHandles[index];
                  receipt.m_entries.push_back(
                      {e.m_entityHandles[index], sort,
                       static_cast<std::uint32_t>(index),
                       sort == DRW::NoHandle});
                }
                sortEntsMembership = std::move(receipt);
                if (m_dwgFrameCoverageStatus !=
                        DRW_DwgFrameCoverageStatus::NotAvailable &&
                    !validateDwgFramePublicationStaticArtifacts(
                        publication, {nullptr, nullptr, nullptr, nullptr,
                                      &*sortEntsMembership})) {
                  ret = failReceiptPreflight();
                  break;
                }
                intfa.addSortEntsTable(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "MATERIAL" || cit->second->className == "AcDbMaterial") {
              DRW_Material e;
              ret = parseTableEntry(e);
              // MATERIAL's parser is truncated (name + description
              // only); raw replay captures the full byte image so
              // the round-trip stays faithful regardless. (Phase 2b.1)
              if (ret) {
                intfa.addMaterial(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "TABLESTYLE" ||
                cit->second->className == "AcDbTableStyle") {
              DRW_TableStyle e;
              ret = parseTableEntry(e);
              // Raw replay preserves the full byte image; native
              // table writer (when active) claims the handle and
              // suppresses double-emit. (Phase 2b.2)
              if (ret) {
                intfa.addTableStyle(e);
                // AC1018 TABLESTYLE bodies are not fully typed by
                // this parser, but the validated frame remains
                // available through the raw representation.
                DRW_UnsupportedObject raw = makeRawObject(oType, cit->second);
                raw.m_typedPayloadValidated = true;
                intfa.addUnsupportedObject(raw);
              }
              break;
            }
            if (rn == "TABLECONTENT" ||
                cit->second->className == "AcDbTableContent") {
              DRW_TableContentObject e;
              const bool tableContentRawOnlyProfile =
                  (version == DRW::AC1018 || version == DRW::AC1021
                   || version == DRW::AC1024
                   || version == DRW::AC1027 || version == DRW::AC1032)
                  && rn == "TABLECONTENT"
                  && cit->second->className == "AcDbTableContent";
              // Preserve a pristine cursor for the versioned raw-only
              // fallback if this body fails typed decoding.
              dwgBuffer tableContentShellProbe = buff.forkIndependent();
              ret = parseTableEntry(e);
              // A bounded parser success may still leave semantic fields
              // unmodeled. Keep those versioned raw-only profiles on the
              // raw shelf until the TABLECONTENT value model is complete;
              // see ODA v5.4.1 §20.4.97 for the standalone object fields.
              const bool publishTypedTableContent = ret
                  && (!tableContentRawOnlyProfile
                      || e.m_semanticContentComplete);
              if (publishTypedTableContent) {
                intfa.addTableContent(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (tableContentRawOnlyProfile
                         && RawObjectShell().parseDwg(
                             version, &tableContentShellProbe, bs)
                         && tableContentShellProbe.isGood()) {
                // Preserve a validated frame even when its typed
                // TABLECONTENT body is incomplete or unrecognized. Publish
                // only the common shell and exact raw frame; do not expose a
                // partial typed table or qualify DXF output from this fallback.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                const std::string &className = cit->second->className;
                const std::string &recordName = cit->second->recName;
                const std::string objectName =
                    recordName.empty() ? className : recordName;
                ++m_skippedCustomClasses[className.empty()
                    ? recordName.c_str() : className.c_str()];
                ++m_skippedUnsupportedObjects[objectName];
                ret = true;
                DRW_DBG("[table-content-raw-only class=");
                DRW_DBG(className.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(obj.handle);
                DRW_DBG("]\n");
              } else if (version < DRW::AC1018 && commonParsed
                         && commonObject.handle == obj.handle) {
                // Legacy R13/R14/R2000 TABLECONTENT bodies remain opaque.
                // The typed attempt may leave `buff` bad, so use the
                // independently validated common prologue from the start of
                // readDwgObject and retain only the bounded raw frame. Never
                // publish partial typed content or qualify DXF output.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                const std::string &className = cit->second->className;
                const std::string &recordName = cit->second->recName;
                const std::string objectName =
                    recordName.empty() ? className : recordName;
                ++m_skippedCustomClasses[className.empty()
                    ? recordName.c_str() : className.c_str()];
                ++m_skippedUnsupportedObjects[objectName];
                ret = true;
                DRW_DBG("[table-content-legacy-raw-only class=");
                DRW_DBG(className.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(obj.handle);
                DRW_DBG("]\n");
              }
              break;
            }
            if (rn == "CELLSTYLEMAP" ||
                cit->second->className == "AcDbCellStyleMap") {
              DRW_CellStyleMap e;
              const bool cellStyleMapRawOnlyProfile =
                  dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                      version, cit->second);
              dwgBuffer cellStyleMapShellProbe = buff.forkIndependent();
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addCellStyleMap(e);
                // Preserve the complete validated object frame
                // alongside the typed metadata.
                DRW_UnsupportedObject raw = makeRawObject(oType, cit->second);
                raw.m_typedPayloadValidated = true;
                intfa.addUnsupportedObject(raw);
              } else if (cellStyleMapRawOnlyProfile
                         && RawObjectShell().parseDwg(
                             version, &cellStyleMapShellProbe, bs)
                         && cellStyleMapShellProbe.isGood()) {
                // These observed AC1012/AC1014/AC1015/AC1018 compatibility profiles
                // carry an AcDbCellStyleMap class, but their body schemas are
                // not independently established. ODA v5.4.1 §20.4.102 says
                // CELLSTYLEMAP was introduced in AutoCAD 2008; these
                // occurrences are therefore out-of-version. Preserve only the
                // validated common shell and exact source frame. Do not
                // publish partial typed state or authorize DXF replay.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                const std::string &className = cit->second->className;
                const std::string &recordName = cit->second->recName;
                const std::string objectName =
                    recordName.empty() ? className : recordName;
                ++m_skippedCustomClasses[className.empty()
                    ? recordName.c_str() : className.c_str()];
                ++m_skippedUnsupportedObjects[objectName];
                ret = true;
                DRW_DBG("[cell-style-map-raw-only class=");
                DRW_DBG(className.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(obj.handle);
                DRW_DBG("]\n");
              }
              break;
            }
            if (rn == "DIMASSOC" || cit->second->className == "AcDbDimAssoc") {
              DRW_DimensionAssociation e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addDimensionAssociation(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (version <= DRW::AC1018 && buff.isGood()) {
                // DIMASSOC first appears in legacy files, while
                // this typed body starts at R2007. Keep the older
                // bounded frame raw until a legacy decoder exists.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                ret = true;
              }
              break;
            }
            if (rn == "ACAD_EVALUATION_GRAPH" ||
                cit->second->className == "AcDbEvalGraph") {
              DRW_EvaluationGraph e;
              ret = parseTableEntry(e);
              // parseDwg now decodes the typed body at every version
              // (R2000/R2004 handles inline, R2007+ separate stream).
              // Raw replay preserves the full byte image alongside
              // the validated typed record.
              if (ret) {
                intfa.addEvaluationGraph(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "SUN" || cit->second->className == "AcDbSun") {
              DRW_Sun e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSun(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (isAssociativeDimensionDependencyBodyClass(cit->second) ||
                rn.rfind("ACDBASSOC", 0) == 0 ||
                rn == "ACDBPERSSUBENTMANAGER" || centerLineActionBody) {
              // Every ACDBASSOC* associativity class (plus the bare
              // PERSSUBENTMANAGER) routes to the shell parser. The selected
              // ACDBASSOCDIMDEPENDENCYBODY profile has a typed four-field
              // body; unmodeled subclasses retain their source body raw:
              // ACTION/NETWORK/DEPENDENCY/GEOMDEPENDENCY/PERSSUBENT
              // and the action-param variants decode structured
              // fields. The AC1024 2d-constraint group has a typed fixed
              // header/action prefix; unqualified node payloads remain
              // explicitly partial and raw-preserved. Other
              // subclasses (surface/array action bodies, generic action
              // params, value/variable deps) run the shared prefix and are
              // preserved byte-for-byte by the raw shelf below.
              DRW_AssociativeObject e(rn);
              const bool barePersistentManagerRawOnlyProfile =
                  (version == DRW::AC1024 || version == DRW::AC1027
                   || version == DRW::AC1032)
                  && rn == "ACDBPERSSUBENTMANAGER"
                  && cit->second->className == "AcDbPersSubentManager";
              const bool osnapActionParamRawOnlyProfile =
                  (version == DRW::AC1027 || version == DRW::AC1032)
                  && rn == "ACDBASSOCOSNAPPOINTREFACTIONPARAM"
                  && cit->second->className
                      == "AcDbAssocOsnapPointRefActionParam";
              // Keep a pristine cursor for the narrow raw-shell recovery.
              // parseDwg invalidates its input when a class-specific body
              // fails, so the shell must be checked on an independent cursor.
              dwgBuffer persistentManagerShellProbe = buff.forkIndependent();
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addAssociativeObject(e);
                // A validated outer frame can retain a typed prefix whose
                // class-specific tail is incomplete. Keep that raw carrier
                // explicitly unvalidated so the prefix callback does not
                // imply semantic completeness.
                const bool incompletePersistentPrefix = rn == "ACDBPERSSUBENTMANAGER"
                    && std::any_of(e.m_prefixStatuses.begin(), e.m_prefixStatuses.end(),
                        [](const DRW_AssociativePrefixStatus& status) {
                          return status.m_status
                              != DRW_AssociativePrefixStatus::ParseStatus::Complete;
                        });
                const bool partialConstraintGroupBody =
                    rn == "ACDBASSOC2DCONSTRAINTGROUP"
                    && std::any_of(e.m_prefixStatuses.begin(),
                        e.m_prefixStatuses.end(),
                        [](const DRW_AssociativePrefixStatus& status) {
                          return status.m_kind
                                  == DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup
                              && status.m_status
                                  != DRW_AssociativePrefixStatus::ParseStatus::Complete;
                        });
                intfa.addUnsupportedObject(makeRawObject(
                    oType, cit->second,
                    !incompletePersistentPrefix && !partialConstraintGroupBody));
              } else {
                const bool persistentManagerShellValid =
                    barePersistentManagerRawOnlyProfile
                    && RawObjectShell().parseDwg(
                        version, &persistentManagerShellProbe, bs)
                    && persistentManagerShellProbe.isGood();
                const bool osnapActionParamShellValid =
                    osnapActionParamRawOnlyProfile
                    && RawObjectShell().parseDwg(
                        version, &persistentManagerShellProbe, bs)
                    && persistentManagerShellProbe.isGood();
                // The AC1024/AC1027/AC1032 bare manager body layout remains
                // disputed. If only its class-specific body fails, publish
                // the exact source frame through the validated raw shell.
                // This is not typed-body success: the raw carrier is
                // explicitly unvalidated and strict output continues to
                // refuse it.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                if (persistentManagerShellValid) {
                  ret = true;
                  const std::string &className = cit->second->className;
                  const std::string &recordName = cit->second->recName;
                  const std::string objectName =
                      recordName.empty() ? className : recordName;
                  ++m_skippedCustomClasses[className.empty()
                      ? recordName.c_str() : className.c_str()];
                  ++m_skippedUnsupportedObjects[objectName];
                  DRW_DBG("[persistent-manager-raw-only class=");
                  DRW_DBG(cit->second->className.c_str());
                  DRW_DBG(" handle=");
                  DRW_DBG(obj.handle);
                  DRW_DBG("]\n");
                } else if (osnapActionParamShellValid) {
                  ret = true;
                  const std::string &className = cit->second->className;
                  const std::string &recordName = cit->second->recName;
                  const std::string objectName =
                      recordName.empty() ? className : recordName;
                  ++m_skippedCustomClasses[className.empty()
                      ? recordName.c_str() : className.c_str()];
                  ++m_skippedUnsupportedObjects[objectName];
                  DRW_DBG("[assoc-action-param-raw-only class=");
                  DRW_DBG(cit->second->className.c_str());
                  DRW_DBG(" handle=");
                  DRW_DBG(obj.handle);
                  DRW_DBG("]\n");
                } else if (version <= DRW::AC1018 && buff.isGood()) {
                  // Legacy associativity subclasses may have opaque
                  // suffixes and no addressable modern object-data boundary.
                  // Keep the historical soft fallback only when the bounded
                  // parser itself did not invalidate its input.
                  ret = true;
                }
              }
              break;
            }
            if (rn.rfind("ACSH_", 0) == 0) {
              // Every ACSH_* solid-history class routes to the shell
              // parser and is delivered through addAcShHistoryObject.
              // Structured field decode covers HISTORY, SWEEP/EXTRUSION,
              // BOX/WEDGE/SPHERE/CYLINDER/CONE, and (dwgTs parity)
              // BOOLEAN/CHAMFER/FILLET/TORUS/REVOLVE/LOFT. BREP and the
              // remaining classes run the shared prefix (or nothing) and
              // are preserved byte-for-byte by the raw shelf below.
              DRW_AcShHistoryObject e(rn);
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addAcShHistoryObject(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else {
                // A failed typed history-body decode is still useful as an
                // opaque, version-bound source frame. Keep ret=false so the
                // parser failure visible. AC1024 LOFT and REVOLVE frames
                // have a separately qualified ODA proxy transport, so
                // publish those exact bodies as raw carriers while retaining
                // the failure count. The strict writer still validates the
                // complete source graph and bounded proxy profile before
                // output.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                const bool ac1024OpaqueBodyProfile =
                    version == DRW::AC1024
                    && ((rn == "ACSH_REVOLVE_CLASS"
                         && cit->second->className == "AcDbShRevolve")
                        || (rn == "ACSH_LOFT_CLASS"
                            && cit->second->className == "AcDbShLoft"));
                const bool r14OpaqueRevolve = version == DRW::AC1014
                    && rn == "ACSH_REVOLVE_CLASS"
                    && cit->second->className == "AcDbShRevolve";
                if (ac1024OpaqueBodyProfile || r14OpaqueRevolve) {
                  ++m_objectParseFailures;
                  if (r14OpaqueRevolve) {
                    ++m_skippedCustomClasses[cit->second->className];
                    ++m_skippedUnsupportedObjects[rn];
                  }
                  ret = true;
                  DRW_DBG(r14OpaqueRevolve
                      ? "R14 ACSH REVOLVE retained raw after typed body failure\n"
                      : "AC1024 ACSH LOFT/REVOLVE retained as a qualified opaque source frame after typed body parse failure\n");
                }
              }
              break;
            }
            if (rn == "ACDB_BLOCKREPRESENTATION_DATA"
                && cit->second->className
                    == "AcDbBlockRepresentationData") {
              // Some AC1024 files store the fixed BLOCKREPRESENTATION body
              // under its CLASSES ordinal (e.g. type 520) instead of fixed
              // type 1120. The class identity is source-observed; decode with
              // the existing typed body parser and keep its raw companion for
              // source correlation.
              DRW_BlockRepresentationData e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addBlockRepresentationData(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else {
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
              }
              break;
            }
            if (DRW_DynamicBlockObject::isDynamicBlockRecName(rn)) {
              // The dynamic-block object family (BLOCK*PARAMETER /
              // BLOCK*ACTION / BLOCK*GRIP / BLOCKGRIPLOCATIONCOMPONENT /
              // DYNAMICBLOCK* + singletons) — the largest custom-class
              // family.  Every recName routes to the shell parser: the
              // shared AcDbEvalExpr (+ AcDbBlockElement/BlockParameter)
              // prefix decodes typed, BLOCKVISIBILITYPARAMETER /
              // the verified BLOCK*ACTION subclasses decode fully,
              // and the rest are preserved byte-for-byte by the raw
              // shelf below.  parseDwg
              // graceful-degrades so a drift never drops the object.
              DRW_DynamicBlockObject e(rn);
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addDynamicBlockObject(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else {
                // Preserve the bounded source frame for opaque consumers even
                // when a class-specific dynamic-block decoder cannot complete.
                // The failed typed parse remains visible to strict readers.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
              }
              break;
            }
            if (rn == "ACDBDETAILVIEWSTYLE" || rn == "DETAILVIEWSTYLE" ||
                cit->second->className == "AcDbDetailViewStyle") {
              DRW_DetailViewStyle e;
              ret = parseTableEntry(e);
              // Raw replay preserves the full byte image (version
              // guard blocks cross-version replay). (Phase 2b.3)
              if (ret) {
                intfa.addDetailViewStyle(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "ACDBSECTIONVIEWSTYLE" || rn == "SECTIONVIEWSTYLE" ||
                cit->second->className == "AcDbSectionViewStyle") {
              DRW_SectionViewStyle e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSectionViewStyle(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "BREAKDATA" ||
                cit->second->className == "AcDbBreakData") {
              DRW_BreakData e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addBreakData(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "BREAKPOINTREF" ||
                cit->second->className == "AcDbBreakPointRef") {
              DRW_BreakPointRef e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addBreakPointRef(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "GEODATA" || cit->second->className == "AcDbGeoData") {
              DRW_GeoData e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addGeoData(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "IMAGEDEF_REACTOR" ||
                cit->second->className == "AcDbRasterImageDefReactor") {
              DRW_ImageDefinitionReactor e;
              ret = parseTableEntry(e);
              // Preserving the reactor object keeps each raster
              // IMAGE entity's reactor handle non-dangling. (Phase 2b.4)
              if (ret) {
                intfa.addImageDefinitionReactor(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "SPATIAL_FILTER" ||
                cit->second->className == "AcDbSpatialFilter") {
              DRW_SpatialFilter e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSpatialFilter(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // INDEX (AcDbIndex) — ODA dwg.spec: TIMEBLL body followed
            // by the common object handle stream.
            if (rn == "INDEX" || cit->second->className == "AcDbIndex") {
              DRW_Index e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addIndex(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // IDBUFFER (AcDbIdBuffer) — ODA §20.4.79. List of object
            // handles, used by selection filters (LAYER_INDEX entries
            // point to one of these for the per-layer entity set).
            if (rn == "IDBUFFER" || cit->second->className == "AcDbIdBuffer") {
              DRW_IDBuffer e;
              bool typedComplete = false;
              ret = e.parseDwgWithDisposition(version, &buff, bs, typedComplete)
                  && buff.isGood();
              if (ret && typedComplete) {
                parseAttribs(&e);
                intfa.addIDBuffer(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (ret) {
                ++m_skippedCustomClasses[cit->second->className.empty()
                    ? rn : cit->second->className];
                ++m_skippedUnsupportedObjects["IDBUFFER"];
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second, false));
              }
              break;
            }
            // LAYER_INDEX (AcDbLayerIndex) — ODA §20.4.83. Per-layer
            // entity index, used for partial-load drawings.
            if (rn == "LAYER_INDEX" ||
                cit->second->className == "AcDbLayerIndex") {
              DRW_LayerIndex e;
              bool typedComplete = false;
              ret = e.parseDwgWithDisposition(version, &buff, bs, typedComplete)
                  && buff.isGood();
              if (ret && typedComplete) {
                parseAttribs(&e);
                intfa.addLayerIndex(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (ret) {
                ++m_skippedCustomClasses[cit->second->className.empty()
                    ? rn : cit->second->className];
                ++m_skippedUnsupportedObjects["LAYER_INDEX"];
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second, false));
              }
              break;
            }
            // SPATIAL_INDEX (AcDbSpatialIndex) — ODA §20.4.95.
            // Spatial entity index; only timestamps are parsed
            // (body beyond is opaque per ODA spec).
            if (rn == "SPATIAL_INDEX" ||
                cit->second->className == "AcDbSpatialIndex") {
              DRW_SpatialIndex e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addSpatialIndex(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "TABLEGEOMETRY" ||
                cit->second->className == "AcDbTableGeometry") {
              DRW_TableGeometry e;
              const bool legacyTableGeometryRawOnlyProfile =
                  version == DRW::AC1018
                  && rn == "TABLEGEOMETRY"
                  && cit->second->className == "AcDbTableGeometry";
              dwgBuffer tableGeometryShellProbe = buff.forkIndependent();
              ret = parseTableEntry(e);
              // Raw replay preserves the full byte image. (Phase 2b.4)
              if (ret) {
                intfa.addTableGeometry(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              } else if (legacyTableGeometryRawOnlyProfile
                         && RawObjectShell().parseDwg(
                             version, &tableGeometryShellProbe, bs)
                         && tableGeometryShellProbe.isGood()) {
                // TABLEGEOMETRY postdates R2004. Preserve only its exact
                // frame and validated AC1018 common shell for this
                // out-of-version compatibility occurrence.
                intfa.addUnsupportedObject(
                    makeRawObject(oType, cit->second, false));
                const std::string &className = cit->second->className;
                const std::string &recordName = cit->second->recName;
                const std::string objectName =
                    recordName.empty() ? className : recordName;
                ++m_skippedCustomClasses[className.empty()
                    ? recordName.c_str() : className.c_str()];
                ++m_skippedUnsupportedObjects[objectName];
                ret = true;
                DRW_DBG("[table-geometry-raw-only class=");
                DRW_DBG(className.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(obj.handle);
                DRW_DBG("]\n");
              }
              break;
            }
            if (rn == "MLEADERSTYLE") {
              DRW_MLeaderStyle e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addMLeaderStyle(&e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // recName is the DXF CLASSES section record name (code 1),
            // not the C++ className (code 2 = "AcDbColor").  Match the
            // DXF spelling "DBCOLOR" — same convention as MLEADERSTYLE
            // above.  Populate dbColorMap so entity-side resolution in
            // entryParse (dwgreader.h) can patch color24 + colorName
            // onto entities referencing this DBCOLOR via the ENC flag
            // 0x40 handle.
            if (rn == "DBCOLOR" || cit->second->className == "AcDbColor") {
              DRW_DbColor e;
              ret = parseDbColorEntry(e);
              if (ret) {
                std::string formatted =
                    e.bookName.empty() ? e.name : (e.bookName + "$" + e.name);
                dbColorMap[obj.handle] = {e.rgb, formatted};
                intfa.addDbColor(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // PLOTSETTINGS — plot configuration object (paper size,
            // margins, plotter name, etc.). DXF dispatches via
            // libdxfrw.cpp; the DWG path used to drop these into
            // remainingMap. libreDWG dwg.spec:5627 confirms
            // `DWG_OBJECT (PLOTSETTINGS)`; objects.in:321 marks the
            // dxfname as "PLOTSETTINGS".  RS_FilterDXFRW already
            // implements addPlotSettings (margins → m_graphic).
            if (rn == "PLOTSETTINGS" ||
                cit->second->className == "AcDbPlotSettings") {
              DRW_PlotSettings e;
              ret = parseDwgEntry(e);
              if (ret) {
                // Keep the original roles on the typed snapshot for
                // source-to-output proof before resolving the EED names.
                e.dwgEedAppIdReferences = e.pendingAppIdResolutions;
                e.dwgEedLayerReferences = e.pendingLayerRefResolutions;
                parseAttribs(&e);
                // AC1015 keeps common links inline after the typed body. The
                // typed parser qualifies them only after exact body/tail and
                // role checks; attach that same bounded evidence to this raw
                // view and its frame publication without promoting the body.
                if (version == DRW::AC1015 && e.hasDwgCommonLinkTail()
                    && e.handle == obj.handle
                    && e.reactorCount() == commonObject.reactorCount()
                    && e.extensionDictionaryFlag()
                           == commonObject.extensionDictionaryFlag()) {
                  commonObject.parentHandle = e.parentHandle;
                  commonObject.reactorHandles = e.reactorHandles;
                  commonObject.xDictHandle = e.xDictHandle;
                  commonObject.setDwgCommonLinkTailValidated(true);
                  publication.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
                      true, e.parentHandle, e.reactorHandles, e.reactorCount(),
                      e.xDictHandle));
                  publication.m_parentHandle = e.parentHandle;
                  publication.m_reactorHandles = e.reactorHandles;
                  publication.m_xDictHandle = e.xDictHandle;
                }
                intfa.addPlotSettings(&e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // OBJECTCONTEXTDATA (annotative per-object context) -
            // metadata-only shell. Text/MTEXT, dimension-family, leader,
            // block-reference and FCF contexts are typed for corpus
            // coverage, but raw DWG bytes are still emitted for lossless
            // replay. MLeader keeps its version-specific body raw.
            {
              DRW_ObjectContextData::Kind contextKind =
                  DRW_ObjectContextData::Kind::Unknown;
              if (objectContextKindFromClassNames(rn, cit->second->className,
                                                  contextKind)) {
                DRW_ObjectContextData e(
                    rn.empty() ? cit->second->className : rn, contextKind);
                ret = parseTableEntry(e);
                if (ret) {
                  intfa.addObjectContextData(e);
                  // Context-data suffixes vary by owning entity and
                  // DWG version. A structurally valid frame can be
                  // preserved even when this decoder cannot type
                  // its version-specific body.
                  intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
                }
                break;
              }
            }
            // SCALE (AcDbScale) — annotation-scale entry, ODA §20.4.92.
            // Lives under ACAD_SCALELIST in the named-object dictionary.
            // libreDWG dwg2.spec:1195 (DWG_OBJECT (SCALE)).  recName
            // "SCALE" or className "AcDbScale".  RS_FilterDXFRW currently
            // discards (no annotation-scale-aware viewport) but the
            // parser foundation lands so future per-scale resolution
            // can build on a populated handle map.
            if (rn == "SCALE" || cit->second->className == "AcDbScale") {
              DRW_Scale e;
              ret = parseTableEntry(e);
              if (ret) {
                scaleMap[obj.handle] = e;
                intfa.addScale(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // VISUALSTYLE — AcDbVisualStyle; ODA v5.4.1 has no complete
            // class-specific body layout for this object.
            // Typed fields are decoded for metadata consumers; the
            // raw shelf remains the lossless replay representation.
            // LibreCAD has no 3D consumer. recName "ACDB_VISUALSTYLE_CLASS"
            // per spec; className fallback for files using the
            // C++ class spelling.
            if (rn == "ACDB_VISUALSTYLE_CLASS" ||
                cit->second->className == "AcDbVisualStyle") {
              DRW_VisualStyle e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addVisualStyle(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            // UNDERLAYDEFINITION — AcDb{Pdf,Dgn,Dwf}Definition.
            // Three flavors share one parser; routed by recName.
            // Object lives in OBJECTS section AFTER entities are
            // parsed; LibreCAD filter caches by handle for matching.
            {
              const std::string &cn = cit->second->className;
              if (rn == "PDFDEFINITION" || rn == "DGNDEFINITION" ||
                  rn == "DWFDEFINITION" || cn == "AcDbPdfDefinition" ||
                  cn == "AcDbDgnDefinition" || cn == "AcDbDwfDefinition") {
                DRW_UnderlayDefinition e;
                if (rn == "DGNDEFINITION" || cn == "AcDbDgnDefinition")
                  e.kind = DRW_UnderlayDefinition::DGN;
                else if (rn == "DWFDEFINITION" || cn == "AcDbDwfDefinition")
                  e.kind = DRW_UnderlayDefinition::DWF;
                ret = parseTableEntry(e);
                if (ret) {
                  intfa.linkUnderlay(&e);
                  intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
                }
                break;
              }
            }
            if (rn == "POINTCLOUDDEFINITION" ||
                rn == "POINTCLOUDDEFINITIONEX" ||
                rn == "POINTCLOUDDEFREACTOR" ||
                rn == "POINTCLOUDDEFREACTOREX" ||
                cit->second->className == "AcDbPointCloudDef" ||
                cit->second->className == "AcDbPointCloudDefEx" ||
                cit->second->className == "AcDbPointCloudDefReactor" ||
                cit->second->className == "AcDbPointCloudDefReactorEx") {
              DRW_PointCloudDef e;
              if (rn == "POINTCLOUDDEFINITIONEX" ||
                  cit->second->className == "AcDbPointCloudDefEx") {
                e.m_kind = DRW_PointCloudDef::DefinitionEx;
              } else if (rn == "POINTCLOUDDEFREACTOREX" ||
                         cit->second->className ==
                             "AcDbPointCloudDefReactorEx") {
                e.m_kind = DRW_PointCloudDef::ReactorEx;
              } else if (rn == "POINTCLOUDDEFREACTOR" ||
                         cit->second->className == "AcDbPointCloudDefReactor") {
                e.m_kind = DRW_PointCloudDef::Reactor;
              }
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addPointCloudDef(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "NAVISWORKSMODELDEF" ||
                cit->second->className == "AcDbNavisworksModelDef") {
              DRW_NavisworksModelDef e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addNavisworksModelDef(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "POINTCLOUDCOLORMAP" ||
                cit->second->className == "AcDbPointCloudColorMap") {
              DRW_PointCloudColorMap e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addPointCloudColorMap(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "LIGHTLIST" || rn == "ACDBLIGHTLIST" ||
                cit->second->className == "AcDbLightList") {
              DRW_LightList e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addLightList(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "LAYERFILTER" ||
                cit->second->className == "AcDbLayerFilter") {
              DRW_LayerFilter e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addLayerFilter(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "DATALINK" || cit->second->className == "AcDbDataLink") {
              DRW_DataLink e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addDataLink(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
            if (rn == "GEOMAPIMAGE" || rn == "ACDBGEOMAPIMAGE" ||
                cit->second->className == "AcDbGeomapImage") {
              DRW_GeoMapImage e;
              ret = parseTableEntry(e);
              if (ret) {
                intfa.addGeoMapImage(e);
                intfa.addUnsupportedObject(makeRawObject(oType, cit->second));
              }
              break;
            }
          }
        }
        // not supported object or entity add to remaining map for debug
        {
          // R2007+ object frames expose the detached common-handle
          // stream. An unrecognized custom class is safe to preserve
          // only after that stream validates; otherwise a truncated
          // owner/reactor/xdictionary tail would become a public raw
          // callback. R2000/R2004 opaque bodies have no generic safe
          // boundary, so retain their existing frame-bounded fallback.
          if (version > DRW::AC1018 && resolvedClass != nullptr) {
            RawObjectShell shell;
            ret = shell.parseDwg(version, &buff, bs) && buff.isGood();
            if (ret) {
              const std::string &recordName = resolvedClass->recName;
              const std::string &className = resolvedClass->className;
              const std::string &objectName =
                  recordName.empty() ? className : recordName;
              ++m_skippedCustomClasses[className.empty() ? recordName.c_str()
                                                         : className];
              ++m_skippedUnsupportedObjects[objectName];
              intfa.addUnsupportedObject(
                  makeRawObject(oType, resolvedClass, false));
              remainingMap[obj.handle] = obj;
              DRW_DBG("[custom-object-skipped ");
              DRW_DBG(objectName.c_str());
              DRW_DBG("]\n");
            }
            break;
          }
          std::string objectName;
          std::string recordName;
          std::string className;
          if (oType >= 500) {
            auto cit = classesmap.find(oType);
            if (cit != classesmap.end() && cit->second) {
              recordName = cit->second->recName;
              className = cit->second->className;
              objectName = recordName.empty() ? className : recordName;
              const char *clsName =
                  className.empty() ? recordName.c_str() : className.c_str();
              ++m_skippedCustomClasses[clsName];
            }
          }
          if (objectName.empty())
            objectName = "type-" + std::to_string(oType);
          ++m_skippedUnsupportedObjects[objectName];
          DRW_UnsupportedObject raw = makeRawObject(
              oType,
              (oType >= 500 && classesmap.find(oType) != classesmap.end())
                  ? classesmap.find(oType)->second
                  : nullptr,
              false);
          raw.m_recordName = recordName;
          raw.m_className = className;
          intfa.addUnsupportedObject(raw);
          DRW_DBG("[unsupported-object-skipped ");
          DRW_DBG(objectName.c_str());
          DRW_DBG("]\n");
        }
        remainingMap[obj.handle] = obj;
        break;
      }
    if (!ret) {
      // As with entities, a failed typed OBJECTS parser is not a raw
      // preservation success. Valid opaque fixed/custom shell routes
      // publish from their successful dispatch arms above.
      DRW_DBG("Warning: Object type ");
      DRW_DBG(oType);
      DRW_DBG("has failed, handle: ");
      DRW_DBG(obj.handle);
      DRW_DBG("\n");
    }
    if (ret) {
      publication.m_carrier =
          rawViewIssued ? (rawViewHasTypedPeer
                               ? DRW_DwgFramePublication::Carrier::TypedAndRaw
                               : DRW_DwgFramePublication::Carrier::Raw)
                        : DRW_DwgFramePublication::Carrier::Typed;
      if (!publishDwgFramePublication(
              intfa, publication,
              {dictionaryMembership ? &*dictionaryMembership : nullptr,
               typedReference ? &*typedReference : nullptr, nullptr,
               groupMembership ? &*groupMembership : nullptr,
               sortEntsMembership ? &*sortEntsMembership : nullptr,
               fieldListMembership ? &*fieldListMembership : nullptr,
               dictionaryWithDefaultMembership
                   ? &*dictionaryWithDefaultMembership
                   : nullptr,
               fieldPayloadReceipt ? &*fieldPayloadReceipt : nullptr},
              {fieldOutput ? &*fieldOutput : nullptr,
               fieldListOutput ? &*fieldListOutput : nullptr,
               fieldRawOutput ? &*fieldRawOutput : nullptr}))
        ret = false;
    }
    return ret;
  } catch (...) {
    // A decoder or consumer failure must not escape the per-object
    // recovery loop. A HANDLE-map source can distinguish the latter
    // from an ordinary unsuccessful body parse in the final report.
    if (m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable) {
      (void)markDwgFrameOutcome(sourceFrameId(obj),
                                DRW_DwgFrameDisposition::Failed,
                                DRW_DwgFrameCoverageReason::CallbackException);
    }
    return failStructural();
  }
}
