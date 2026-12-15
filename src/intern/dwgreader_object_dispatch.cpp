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
    // Publish the typed view before its raw peer, and only after parsing and
    // resolving references. Some custom classes deliberately have no typed peer.
    const auto publishTypedObject = [&](auto &entry, auto callback,
                                        const DRW_Class *cls = nullptr,
                                        bool typedPeer = true) {
      if (!parseTableEntry(entry))
        return false;
      (intfa.*callback)(entry);
      intfa.addUnsupportedObject(makeRawObject(oType, cls, typedPeer));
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
        ret = publishTypedObject(e, &DRW_Interface::addXRecord);
        break;
      }
      case dwgObjType::ACDBPLACEHOLDER: {
        DRW_AcDbPlaceholder e;
        ret = publishTypedObject(e, &DRW_Interface::addAcDbPlaceholder);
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
        ret = publishTypedObject(e, &DRW_Interface::addVxControl);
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
        ret = publishTypedObject(e, &DRW_Interface::addLayout);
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
        ret = publishTypedObject(e, &DRW_Interface::addViewportEntityHeader);
        break;
      }
      case dwgObjType::BLOCKREPRESENTATION: {
        DRW_BlockRepresentationData e;
        ret = publishTypedObject(e, &DRW_Interface::addBlockRepresentationData);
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
              ret = publishTypedObject(e, &DRW_Interface::addVxControl, cit->second);
              break;
            }
            if (rn == "VXTABLERECORD" || rn == "VX_TABLE_RECORD" ||
                cit->second->className == "AcDbVxTableRecord") {
              DRW_VxTableRecord e;
              ret = publishTypedObject(e, &DRW_Interface::addVxTableRecord, cit->second);
              break;
            }
            if (rn == "TVDEVICEPROPERTIES" ||
                cit->second->className == "AcDbTvDeviceProperties") {
              DRW_TvDeviceProperties e;
              ret = publishTypedObject(e, &DRW_Interface::addTvDeviceProperties, cit->second);
              break;
            }
            if (rn == "CSACDOCUMENTOPTIONS") {
              DRW_CsacDocumentOptions e;
              ret = publishTypedObject(e, &DRW_Interface::addCsacDocumentOptions, cit->second, false);
              break;
            }
            if (rn == "CONTEXTDATAMANAGER" ||
                cit->second->className == "AcDbContextDataManager") {
              DRW_ContextDataManager e;
              ret = publishTypedObject(e, &DRW_Interface::addContextDataManager, cit->second, false);
              break;
            }
            if (rn == "SUNSTUDY" || rn == "ACDBSUNSTUDY" ||
                cit->second->className == "AcDbSunStudy") {
              DRW_SunStudy e;
              ret = publishTypedObject(e, &DRW_Interface::addSunStudy, cit->second);
              break;
            }
            if (rn == "MOTIONPATH" || rn == "ACDBMOTIONPATH" ||
                cit->second->className == "AcDbMotionPath") {
              DRW_MotionPath e;
              ret = publishTypedObject(e, &DRW_Interface::addMotionPath, cit->second);
              break;
            }
            if (rn == "CURVEPATH" || rn == "ACDBCURVEPATH" ||
                cit->second->className == "AcDbCurvePath") {
              DRW_CurvePath e;
              ret = publishTypedObject(e, &DRW_Interface::addCurvePath, cit->second);
              break;
            }
            if (rn == "POINTPATH" || rn == "ACDBPOINTPATH" ||
                cit->second->className == "AcDbPointPath") {
              DRW_PointPath e;
              ret = publishTypedObject(e, &DRW_Interface::addPointPath, cit->second);
              break;
            }
            if (rn == "OBJECT_PTR" || rn == "OBJECTPTR" ||
                rn == "ACDBOBJECTPTR" ||
                cit->second->className == "AcDbObjectPtr") {
              DRW_ObjectPtr e;
              ret = publishTypedObject(e, &DRW_Interface::addObjectPtr, cit->second);
              break;
            }
            if (rn == "PARTIAL_VIEWING_INDEX" || rn == "PARTIALVIEWINGINDEX" ||
                rn == "ACDBPARTIALVIEWINGINDEX" ||
                cit->second->className == "AcDbPartialViewingIndex") {
              DRW_PartialViewingIndex e;
              ret = publishTypedObject(e, &DRW_Interface::addPartialViewingIndex, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addXRecord, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addRasterVariables, cit->second);
              break;
            }
            if (rn == "WIPEOUTVARIABLES" ||
                cit->second->className == "AcDbWipeoutVariables") {
              DRW_WipeoutVariables e;
              ret = publishTypedObject(e, &DRW_Interface::addWipeoutVariables, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addSun, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addSectionViewStyle, cit->second);
              break;
            }
            if (rn == "BREAKDATA" ||
                cit->second->className == "AcDbBreakData") {
              DRW_BreakData e;
              ret = publishTypedObject(e, &DRW_Interface::addBreakData, cit->second);
              break;
            }
            if (rn == "BREAKPOINTREF" ||
                cit->second->className == "AcDbBreakPointRef") {
              DRW_BreakPointRef e;
              ret = publishTypedObject(e, &DRW_Interface::addBreakPointRef, cit->second);
              break;
            }
            if (rn == "GEODATA" || cit->second->className == "AcDbGeoData") {
              DRW_GeoData e;
              ret = publishTypedObject(e, &DRW_Interface::addGeoData, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addSpatialFilter, cit->second);
              break;
            }
            // INDEX (AcDbIndex) — ODA dwg.spec: TIMEBLL body followed
            // by the common object handle stream.
            if (rn == "INDEX" || cit->second->className == "AcDbIndex") {
              DRW_Index e;
              ret = publishTypedObject(e, &DRW_Interface::addIndex, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addSpatialIndex, cit->second);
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
            // DXF writer; the DWG path used to drop these into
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
              ret = publishTypedObject(e, &DRW_Interface::addVisualStyle, cit->second);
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
              ret = publishTypedObject(e, &DRW_Interface::addNavisworksModelDef, cit->second);
              break;
            }
            if (rn == "POINTCLOUDCOLORMAP" ||
                cit->second->className == "AcDbPointCloudColorMap") {
              DRW_PointCloudColorMap e;
              ret = publishTypedObject(e, &DRW_Interface::addPointCloudColorMap, cit->second);
              break;
            }
            if (rn == "LIGHTLIST" || rn == "ACDBLIGHTLIST" ||
                cit->second->className == "AcDbLightList") {
              DRW_LightList e;
              ret = publishTypedObject(e, &DRW_Interface::addLightList, cit->second);
              break;
            }
            if (rn == "LAYERFILTER" ||
                cit->second->className == "AcDbLayerFilter") {
              DRW_LayerFilter e;
              ret = publishTypedObject(e, &DRW_Interface::addLayerFilter, cit->second);
              break;
            }
            if (rn == "DATALINK" || cit->second->className == "AcDbDataLink") {
              DRW_DataLink e;
              ret = publishTypedObject(e, &DRW_Interface::addDataLink, cit->second);
              break;
            }
            if (rn == "GEOMAPIMAGE" || rn == "ACDBGEOMAPIMAGE" ||
                cit->second->className == "AcDbGeomapImage") {
              DRW_GeoMapImage e;
              ret = publishTypedObject(e, &DRW_Interface::addGeoMapImage, cit->second);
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
