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

#include "dwgreader_preamble.h"
#line 43

using drw_detail::isSpaceBlockRecordName;
using drw_detail::kBlockTable;
using drw_detail::makeTypedEntityFramePublication;
using drw_detail::maxVerifiedTableCacheSourceBytes;

namespace {

bool isCompoundChildType(std::int16_t type) {
  switch (type) {
  case dwgType::ATTRIB:
  case dwgType::SEQEND:
  case dwgType::VERTEX_2D:
  case dwgType::VERTEX_3D:
  case dwgType::VERTEX_MESH:
  case dwgType::VERTEX_PFACE:
  case dwgType::VERTEX_PFACE_FACE:
    return true;
  default:
    return false;
  }
}

bool requiresAggregateDelivery(std::int16_t type) {
  if (isCompoundChildType(type))
    return true;
  switch (type) {
  case dwgType::INSERT:
  case dwgType::MINSERT:
  case dwgType::POLYLINE_2D:
  case dwgType::POLYLINE_3D:
  case dwgType::POLYLINE_PFACE:
  case dwgType::POLYLINE_MESH:
    return true;
  default:
    return false;
  }
}

} // namespace

bool dwgReader::publishDeferredTableFramePublications(DRW_Interface &intfa) {
  // The legacy viewport-entity control is retained as a raw callback, but its
  // frame is a table control and shares the source ordering of table receipts.
  const auto publishControlsBefore = [&](std::uint64_t ordinal, bool all) {
    if (m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::NotAvailable)
      return true;
    for (;;) {
      auto next = m_deferredRawObjects.end();
      std::uint64_t nextOrdinal = 0;
      for (auto it = m_deferredRawObjects.begin(); it != m_deferredRawObjects.end(); ++it) {
        if (it->m_recordName != DRW_UnsupportedObject::vportEntityHeaderControlRecordName())
          continue;
        const auto source = sourceFrameIdForHandle(it->m_handle);
        if (next == m_deferredRawObjects.end() || source.ordinal < nextOrdinal) {
          next = it;
          nextOrdinal = source.ordinal;
        }
      }
      if (next == m_deferredRawObjects.end() || (!all && nextOrdinal >= ordinal))
        return true;
      if (!publishDeferredRawObject(intfa, *next))
        return false;
      m_deferredRawObjects.erase(next);
    }
  };
  for (const DRW_DwgFramePublication &publication :
       m_deferredTableFramePublications) {
    if (!publishControlsBefore(publication.m_sourceMapOrdinal, false)
        || !publishDwgFramePublication(intfa, publication))
      return false;
  }
  if (!publishControlsBefore(0u, true))
    return false;
  m_deferredTableFramePublications.clear();
  if (m_ac1024LayerControlSource) {
    if (auto *sink = dynamic_cast<DRW_DwgAc1024LayerControlSourceHandler *>(&intfa))
      sink->addDwgAc1024LayerControlSource(*m_ac1024LayerControlSource);
    m_ac1024LayerControlSource.reset();
  }
  if (auto *sink = dynamic_cast<DRW_DwgAc1024AppIdSourceHandler *>(&intfa)) {
    if (m_ac1024AppIdSource)
      sink->addDwgAc1024AppIdSource(*m_ac1024AppIdSource);
    if (m_ac1024AppIdControlSource)
      sink->addDwgAc1024AppIdControlSource(*m_ac1024AppIdControlSource);
  }
  m_ac1024AppIdSource.reset();
  m_ac1024AppIdControlSource.reset();
  return true;
}

bool dwgReader::readDwgBlocks(DRW_Interface &intfa, dwgBuffer *dbuf,
                              DwgIntegrityAddressSpace offsetSpace) {
  bool ret = true;
  if (dbuf == nullptr)
    return false;
  DRW_DBG("\nobject map total size= ");
  DRW_DBG(ObjectMap.size());
  m_consumedCompoundChildHandles.clear();

  const auto parseBlock = [this](DRW_Block &block, dwgBuffer &buffer,
                                 std::uint32_t bodyBitSize) {
    try {
      return block.parseDwg(version, &buffer, bodyBitSize) && buffer.isGood();
    } catch (...) {
      buffer.invalidate();
      return false;
    }
  };

  auto quarantineOwnedEntities = [&](const DRW_Block_Record &record) {
    const auto quarantine = [&](std::uint32_t handle) {
      if (handle == DRW::NoHandle)
        return;
      const auto objectIt = ObjectMap.find(handle);
      const auto deferredIt = objObjectMap.find(handle);
      if (objectIt != ObjectMap.end() && deferredIt != objObjectMap.end()) {
        (void)reportDwgFrameTransitionFailure(sourceFrameId(objectIt->second),
                                              objectIt->second.loc, true);
        ret = false;
        return;
      }
      if (objectIt != ObjectMap.end()) {
        (void)discardDwgSourceFrame(ObjectMap, objectIt);
        return;
      }
      if (deferredIt != objObjectMap.end())
        (void)discardDwgSourceFrame(objObjectMap, deferredIt);
    };
    quarantine(record.block);
    quarantine(record.endBlock);
    for (const std::uint32_t handle : record.entMap) {
      quarantine(handle);
    }
  };

  const auto recordBlockFailure =
      [this](const DRW_Block_Record &record, std::uint32_t handle,
             std::int16_t type, DwgEntityFailurePhase phase) {
        objHandle object;
        object.handle = handle;
        recordEntityFailure(object, type, phase, record.handle);
      };

  // BLOCK_RECORD ownership is a global graph, not a per-record property.
  // Preflight all modern claims before publishing any block scope so a
  // duplicate handle cannot emit the first block and fail only at the
  // second one.  Legacy files have no entMap, but their BLOCK/ENDBLK pair
  // still benefits from the same duplicate/missing-handle quarantine.
  std::unordered_map<std::uint32_t, const DRW_Block_Record *> claimedHandles;
  std::unordered_set<const DRW_Block_Record *> invalidOwnershipRecords;
  const auto claimHandle = [&](const DRW_Block_Record *record,
                               std::uint32_t handle) {
    if (handle == DRW::NoHandle) {
      recordBlockFailure(*record, handle, -1,
                         DwgEntityFailurePhase::BlockFinalize);
      invalidOwnershipRecords.insert(record);
      return;
    }
    const auto objectIt = ObjectMap.find(handle);
    const auto deferredIt = objObjectMap.find(handle);
    if (objectIt != ObjectMap.end() && deferredIt != objObjectMap.end()) {
      (void)reportDwgFrameTransitionFailure(sourceFrameId(objectIt->second),
                                            objectIt->second.loc, true);
      recordBlockFailure(*record, handle, -1,
                         DwgEntityFailurePhase::BlockFinalize);
      invalidOwnershipRecords.insert(record);
      return;
    }
    if (objectIt == ObjectMap.end()) {
      recordBlockFailure(*record, handle, -1,
                         DwgEntityFailurePhase::BlockFinalize);
      invalidOwnershipRecords.insert(record);
      return;
    }
    const auto [it, inserted] = claimedHandles.emplace(handle, record);
    if (!inserted) {
      recordBlockFailure(*record, handle, -1,
                         DwgEntityFailurePhase::BlockFinalize);
      invalidOwnershipRecords.insert(record);
      invalidOwnershipRecords.insert(it->second);
    }
  };
  for (const auto &item : blockRecordmap) {
    const DRW_Block_Record *record = item.second;
    claimHandle(record, record->block);
    claimHandle(record, record->endBlock);
    if (version > DRW::AC1015) {
      for (const std::uint32_t handle : record->entMap)
        claimHandle(record, handle);
    }
  }
  if (!invalidOwnershipRecords.empty()) {
    for (const DRW_Block_Record *record : invalidOwnershipRecords) {
      quarantineOwnedEntities(*record);
    }
    ret = false;
  }

  if (version >= DRW::AC1018) {
    try {
      std::vector<const DRW_Block_Record *> records;
      records.reserve(blockRecordmap.size());
      for (const auto &item : blockRecordmap)
        records.push_back(item.second);
      // Run ownership preflight once across every block before walking any
      // block's source frames. Repeating it from the per-block walker would
      // decode the same POLYLINE parents again and could miss cross-block
      // claims after earlier blocks have consumed frames.
      if (!preflightMappedPolylineOwnership(records, dbuf))
        return false;
    } catch (...) {
      return false;
    }
  }

  // A DIMENSION's second common handle points at its anonymous
  // BLOCK_RECORD, but the table record's stored name can be a shortened
  // source spelling. The BLOCK delimiter carries the canonical name. Resolve
  // all valid delimiter names before walking any block entities, since a
  // model-space dimension may be encountered before its picture block in the
  // unordered BLOCK_RECORD map.
  for (auto &item : blockRecordmap) {
    DRW_Block_Record *record = item.second;
    if (record == nullptr || invalidOwnershipRecords.count(record) != 0u)
      continue;
    const auto blockIt = ObjectMap.find(record->block);
    if (blockIt == ObjectMap.end())
      continue;
    try {
      DwgObjectFrame nameFrame;
      if (!nameFrame.readAt(*dbuf, version, blockIt->second.loc))
        continue;
      auto &nameBody = nameFrame.body();
      dwgBuffer nameBuffer(nameBody.data(), nameBody.size(), &decoder);
      dwgBuffer typeBuffer = nameBuffer.forkIndependent();
      if (typeBuffer.getObjType(version) != dwgType::BLOCK
          || !typeBuffer.isGood())
        continue;
      DRW_Block blockName;
      if (!parseBlock(blockName, nameBuffer, nameFrame.bodyBitSize())
          || blockName.handle != blockIt->second.handle
          || blockName.handle != record->block)
        continue;
      record->name = blockName.name;
    } catch (...) {
      // Name resolution is advisory during the tolerant read. The regular
      // block pass below remains responsible for frame failure reporting.
    }
  }

  for (auto it = blockRecordmap.begin(); it != blockRecordmap.end(); ++it) {
    DRW_Block_Record *bkr = it->second;
    if (invalidOwnershipRecords.find(bkr) != invalidOwnershipRecords.end())
      continue;
    DRW_DBG("\nParsing Block, record handle= ");
    DRW_DBGH(it->first);
    DRW_DBG(" Name= ");
    DRW_DBG(bkr->name);
    DRW_DBG("\n");
    auto *cacheSink =
        dynamic_cast<DwgVerifiedTableCacheSourceSink *>(&intfa);
    const std::uint32_t selectedCacheRecord = cacheSink
        ? cacheSink->verifiedTableCacheBlockRecordSelection() : 0u;
    const std::uint32_t selectedCacheBlock = cacheSink
        ? cacheSink->verifiedTableCacheBlockSelection() : 0u;
    if (selectedCacheRecord != 0u && selectedCacheBlock != 0u
        && bkr->handle == selectedCacheRecord) {
      try {
        constexpr std::size_t maxFrame = 64u * 1024u;
        const auto sourceIndex = m_dwgSourceFrameIndexes.find(bkr->handle);
        if (version != DRW::AC1018 || selectedCacheRecord == selectedCacheBlock
            || m_verifiedTableCacheSourceFailed
            || !m_verifiedTableCacheSources.empty()
            || sourceIndex == m_dwgSourceFrameIndexes.end()
            || sourceIndex->second >= m_dwgSourceFrameLedger.size()) {
          m_verifiedTableCacheSourceFailed = true;
        } else {
          const auto& source = m_dwgSourceFrameLedger[sourceIndex->second];
          DwgObjectFrame sourceFrame;
          if (source.m_handle != bkr->handle
              || source.m_disposition != DRW_DwgFrameDisposition::Published
              || source.m_publicationCount != 1u
              || !sourceFrame.readAt(*dbuf, version, source.m_sourceOffset)
              || sourceFrame.body().size() > maxFrame) {
            m_verifiedTableCacheSourceFailed = true;
          } else {
            dwgBuffer type(sourceFrame.body().data(),
                           sourceFrame.body().size(), &decoder);
            if (type.getObjType(version) != kBlockTable.recordType
                || !type.isGood()) {
              m_verifiedTableCacheSourceFailed = true;
            } else {
              VerifiedTableCacheSourcePending pending;
              pending.kind = DwgVerifiedTableCacheSourceKind::BlockRecord;
              pending.version = version;
              pending.handle = source.m_handle;
              pending.offset = source.m_sourceOffset;
              pending.ordinal = source.m_sourceMapOrdinal;
              pending.space = source.m_sourceOffsetSpace;
              pending.frame = std::move(sourceFrame);
              pending.blockRecordModel =
                  std::make_shared<const DRW_Block_Record>(*bkr);
              m_verifiedTableCacheSourceBytes =
                  pending.frame.body().size();
              m_verifiedTableCacheSources.push_back(std::move(pending));
            }
          }
        }
      } catch (...) {
        m_verifiedTableCacheSourceFailed = true;
        m_verifiedTableCacheSources.clear();
        m_verifiedTableCacheSourceBytes = 0u;
      }
    }
    DRW_DBG("\nFinding Block, handle= ");
    DRW_DBGH(bkr->block);
    DRW_DBG("\n");
    auto mit = ObjectMap.find(bkr->block);
    if (mit == ObjectMap.end()) {
      DRW_DBG("\nWARNING: block entity not found\n");
      recordBlockFailure(*bkr, bkr->block, dwgType::BLOCK,
                         DwgEntityFailurePhase::Frame);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    objHandle oc = mit->second;
    DRW_DBG("Block Handle= ");
    DRW_DBGH(oc.handle);
    DRW_DBG(" Location: ");
    DRW_DBG(oc.loc);
    DRW_DBG("\n");
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, oc.loc)) {
      recordObjectFrameFailure(oc, offsetSpace);
      DRW_DBG("Invalid block entity frame\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::BLOCK,
                         DwgEntityFailurePhase::Frame);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    auto &body = frame.body();
    dwgBuffer buff(body.data(), body.size(), &decoder);
    DRW_Block bk;
    dwgBuffer typeBuffer = buff.forkIndependent();
    if (typeBuffer.getObjType(version) != dwgType::BLOCK ||
        !typeBuffer.isGood()) {
      DRW_DBG("Invalid block entity type\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::BLOCK,
                         DwgEntityFailurePhase::TypedBody);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    if (!parseBlock(bk, buff, frame.bodyBitSize())) {
      DRW_DBG("Invalid block entity body\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::BLOCK,
                         DwgEntityFailurePhase::TypedBody);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    if (bk.handle != oc.handle || bk.handle != bkr->block) {
      DRW_DBG("BLOCK handle does not match its BLOCK_RECORD\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::BLOCK,
                         DwgEntityFailurePhase::Identity);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    const objHandle blockObject = oc;
    parseAttribs(&bk);
    // complete block entity with block record data
    bk.basePoint = bkr->basePoint;
    bk.flags = bkr->flags;
    bk.xrefUnloaded = bkr->xrefUnloaded;
    bk.insUnits = bkr->insUnits;
    try {
      bk.xrefPath = bkr->xrefPath;
      // ODA 20.4.52 stores the preview on BLOCK_HEADER. Consumers receive
      // it through the block callback as well as the block-record callback.
      bk.previewData = bkr->previewData;
    } catch (...) {
      recordBlockFailure(*bkr, bkr->handle, dwgType::BLOCK,
                         DwgEntityFailurePhase::BlockFinalize);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }

    if (auto *cacheSink =
            dynamic_cast<DwgVerifiedTableCacheSourceSink *>(&intfa)) {
      const std::uint32_t selectedRecord =
          cacheSink->verifiedTableCacheBlockRecordSelection();
      const std::uint32_t selectedBlock =
          cacheSink->verifiedTableCacheBlockSelection();
      if (selectedRecord != 0u && selectedBlock == bk.handle) {
        try {
          constexpr std::size_t maxFrame = 64u * 1024u;
          const auto record = std::find_if(
              m_verifiedTableCacheSources.begin(),
              m_verifiedTableCacheSources.end(),
              [selectedRecord](const VerifiedTableCacheSourcePending& item) {
                return item.kind == DwgVerifiedTableCacheSourceKind::BlockRecord
                    && item.handle == selectedRecord;
              });
          if (version != DRW::AC1018 || bkr->handle != selectedRecord
              || record == m_verifiedTableCacheSources.end()
              || frame.body().size() > maxFrame
              || m_verifiedTableCacheSources.size() != 1u
              || m_verifiedTableCacheSourceBytes
                     > maxVerifiedTableCacheSourceBytes - frame.body().size()) {
            m_verifiedTableCacheSourceFailed = true;
          } else {
            VerifiedTableCacheSourcePending pending;
            pending.kind = DwgVerifiedTableCacheSourceKind::BlockEntity;
            pending.version = version;
            pending.handle = bk.handle;
            pending.offset = oc.loc;
            pending.ordinal = oc.sourceOrdinal;
            pending.space = oc.sourceOffsetSpace;
            pending.frame = frame;
            pending.blockModel = std::make_shared<const DRW_Block>(bk);
            m_verifiedTableCacheSourceBytes += pending.frame.body().size();
            m_verifiedTableCacheSources.push_back(std::move(pending));
          }
        } catch (...) {
          m_verifiedTableCacheSourceFailed = true;
          m_verifiedTableCacheSources.clear();
          m_verifiedTableCacheSourceBytes = 0u;
        }
      }
    }

    // Validate the ownership graph before publishing any callbacks. The
    // R2004+ BLOCK_HEADER vector is authoritative; a missing, duplicate,
    // or special block/ENDBLK handle would otherwise leave a partial block
    // scope and force the later ObjectMap sweep to guess ownership.
    if (version > DRW::AC1015) {
      std::unordered_set<std::uint32_t> ownedHandles;
      if (bkr->entMap.size() >
              static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
          !DRW::reserve(ownedHandles, static_cast<int>(bkr->entMap.size()))) {
        quarantineOwnedEntities(*bkr);
        ret = false;
        continue;
      }
      bool validOwnership = true;
      std::uint32_t invalidOwnershipHandle = DRW::NoHandle;
      for (const std::uint32_t entityHandle : bkr->entMap) {
        if (entityHandle == DRW::NoHandle || entityHandle == bkr->block ||
            entityHandle == bkr->endBlock ||
            !ownedHandles.insert(entityHandle).second) {
          validOwnership = false;
          invalidOwnershipHandle = entityHandle;
          break;
        }
        if (m_quarantinedEntityHandles.find(entityHandle) ==
                m_quarantinedEntityHandles.end() &&
            ObjectMap.find(entityHandle) == ObjectMap.end()) {
          validOwnership = false;
          invalidOwnershipHandle = entityHandle;
          break;
        }
      }
      if (validOwnership) {
        // BLOCK_RECORD.entMap contains entity handles only. Fixed
        // OBJECTS types and custom classes with entityFlag == 0 must
        // not be allowed into the entity walk, where they would be
        // deferred and later decoded under the wrong ownership.
        for (const std::uint32_t entityHandle : bkr->entMap) {
          if (m_quarantinedEntityHandles.find(entityHandle) !=
              m_quarantinedEntityHandles.end())
            continue;
          const auto entityIt = ObjectMap.find(entityHandle);
          if (entityIt == ObjectMap.end()) {
            validOwnership = false;
            break;
          }
          DwgFrameClassification classification;
          if (!classifyDwgSourceFrame(dbuf, entityIt->second, classification)) {
            recordObjectFrameFailure(entityIt->second, offsetSpace);
            validOwnership = false;
            break;
          }
          if (classification.route != DwgFrameClassification::Route::Entity) {
            validOwnership = false;
            break;
          }
        }
      }
      if (!validOwnership) {
        DRW_DBG("Invalid BLOCK_RECORD owned-entity handle list\n");
        recordBlockFailure(*bkr, invalidOwnershipHandle, -1,
                           DwgEntityFailurePhase::BlockFinalize);
        quarantineOwnedEntities(*bkr);
        ret = false;
        continue;
      }
    }

    auto endIt = ObjectMap.find(bkr->endBlock);
    if (endIt == ObjectMap.end()) {
      DRW_DBG("\nWARNING: end block entity not found\n");
      recordBlockFailure(*bkr, bkr->endBlock, dwgType::ENDBLK,
                         DwgEntityFailurePhase::Frame);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    oc = endIt->second;
    DRW_DBG("End block Handle= ");
    DRW_DBGH(oc.handle);
    DRW_DBG(" Location: ");
    DRW_DBG(oc.loc);
    DRW_DBG("\n");
    DwgObjectFrame endFrame;
    if (!endFrame.readAt(*dbuf, version, oc.loc)) {
      recordObjectFrameFailure(oc, offsetSpace);
      DRW_DBG("Invalid end block entity frame\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::ENDBLK,
                         DwgEntityFailurePhase::Frame);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    auto &endBody = endFrame.body();
    dwgBuffer buff1(endBody.data(), endBody.size(), &decoder);
    DRW_Block end;
    end.isEnd = true;
    dwgBuffer endTypeBuffer = buff1.forkIndependent();
    if (endTypeBuffer.getObjType(version) != dwgType::ENDBLK ||
        !endTypeBuffer.isGood()) {
      DRW_DBG("Invalid end block entity type\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::ENDBLK,
                         DwgEntityFailurePhase::TypedBody);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    if (!parseBlock(end, buff1, endFrame.bodyBitSize())) {
      DRW_DBG("Invalid end block entity body\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::ENDBLK,
                         DwgEntityFailurePhase::TypedBody);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    if (end.handle != oc.handle || end.handle != bkr->endBlock) {
      DRW_DBG("ENDBLK handle does not match its BLOCK_RECORD\n");
      recordBlockFailure(*bkr, oc.handle, dwgType::ENDBLK,
                         DwgEntityFailurePhase::Identity);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    const objHandle endBlockObject = oc;
    parseAttribs(&end);
    // BLOCK and ENDBLK delimit the same BLOCK_RECORD scope. Named blocks and
    // some paper-space records carry that owner in both delimiters; older
    // modelspace/paperspace forms may omit it. Reject a mismatched pair before
    // publishing either scope boundary.
    if (bk.parentHandle != end.parentHandle) {
      DRW_DBG("Mismatched BLOCK/ENDBLK owner handles\n");
      recordBlockFailure(*bkr, bkr->handle, -1,
                         DwgEntityFailurePhase::Identity);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    const bool isSpaceBlockRecord = isSpaceBlockRecordName(bk.name);
    const bool validDelimiterOwner = bk.parentHandle == bkr->handle
        || (isSpaceBlockRecord && bk.parentHandle == DRW::NoHandle);
    if (!validDelimiterOwner) {
      DRW_DBG("BLOCK/ENDBLK owner does not match BLOCK_RECORD\n");
      recordBlockFailure(*bkr, bkr->handle, -1,
                         DwgEntityFailurePhase::Identity);
      quarantineOwnedEntities(*bkr);
      ret = false;
      continue;
    }
    // Keep delimiter receipts private until the complete scope has been
    // accepted. addBlock() necessarily precedes the owned-entity walk,
    // so a later child failure cannot establish a complete BLOCK graph
    // record. Preserve the source parent before the model/paper-space
    // routing below normalizes bk.parentHandle for interface delivery.
    const DRW_DwgFramePublication blockPublication =
        makeTypedEntityFramePublication(version, blockObject, dwgType::BLOCK,
                                        bk);
    const DRW_DwgFramePublication endBlockPublication =
        makeTypedEntityFramePublication(version, endBlockObject,
                                        dwgType::ENDBLK, end);
    const std::size_t entityDiagnosticsBefore =
        m_entityFailureDiagnostics.size();

    // A modern block made solely of independently deliverable entities
    // can be admitted as one callback transaction. Compound and custom
    // entities keep their established staged delivery path below.
    bool journalEligible = version >= DRW::AC1018;
    if (journalEligible) {
      for (const std::uint32_t entityHandle : bkr->entMap) {
        if (m_quarantinedEntityHandles.find(entityHandle) !=
            m_quarantinedEntityHandles.end())
          continue;
        const auto entityIt = ObjectMap.find(entityHandle);
        DwgFrameClassification classification;
        if (entityIt == ObjectMap.end() ||
            !classifyDwgSourceFrame(dbuf, entityIt->second, classification) ||
            classification.route != DwgFrameClassification::Route::Entity) {
          journalEligible = false;
          break;
        }
      }
    }
    if (journalEligible) {
      DwgBlockScopeTransaction transaction(*this);
      const auto discardUnadopted = [this](DwgFrameMapLease &lease) {
        if (!lease.isDetached())
          return;
        if (lease.hasCoverage)
          (void)quarantineDwgFrame(lease.source);
        else
          (void)suppressDwgFrame(lease.source, false);
        (void)discardDetachedDwgSourceFrame(lease);
      };
      const auto stageDelimiter = [this, &transaction, &discardUnadopted](
                                      std::uint32_t handle,
                                      std::uint32_t bodyByteSize) {
        const auto delimiterIt = ObjectMap.find(handle);
        if (delimiterIt == ObjectMap.end())
          return false;
        if (!transaction.reserveAdmission(1u, 2u, bodyByteSize))
          return false;
        DwgFrameMapLease lease;
        if (!detachDwgSourceFrame(ObjectMap, delimiterIt, lease))
          return false;
        lease.bodyByteSize = bodyByteSize;
        if (!stageDetachedDwgSourceFrame(lease) || !transaction.adopt(lease)) {
          discardUnadopted(lease);
          return false;
        }
        return true;
      };

      bool journalled = false;
      try {
        journalled = stageDelimiter(blockObject.handle,
                                    static_cast<std::uint32_t>(body.size())) &&
                     stageDelimiter(endBlockObject.handle,
                                    static_cast<std::uint32_t>(endBody.size()));
        const DwgSourceFrameId blockSource = sourceFrameId(blockObject);
        const DwgSourceFrameId endBlockSource = sourceFrameId(endBlockObject);
        DRW_Block deliveryBlock = bk;
        const bool deferredEntityWalk =
            deliveryBlock.parentHandle == DRW::NoHandle;
        if (deferredEntityWalk)
          deliveryBlock.parentHandle = bkr->handle;
        DRW_Block_Record deliveryRecord = *bkr;
        deliveryRecord.name = bk.name;

        if (journalled) {
          // LAYOUT 330 references a BLOCK_RECORD (ODA §20.4.84). Preserve the
          // parsed table record alongside its BLOCK scope so consumers can
          // close that graph; keep the callback inside the block transaction.
          auto blockScope = transaction.output().bindSource(blockSource);
          transaction.output().appendValue(deliveryRecord,
                                           &DRW_Interface::addBlockRecord);
          transaction.output().appendValue(deliveryBlock,
                                           &DRW_Interface::addBlock);
        }
        if (journalled && deferredEntityWalk) {
          auto endBlockScope = transaction.output().bindSource(endBlockSource);
          journalled = transaction.output().appendEndBlock(end);
        }
        if (journalled) {
          journalled = walkJournalledBlockRecordEntities(
              bkr, dbuf, intfa, transaction,
              deferredEntityWalk
                  ? static_cast<std::uint32_t>(DRW::NoHandle)
                  : bk.parentHandle,
              bkr->handle,
              offsetSpace);
        }
        if (journalled && !deferredEntityWalk) {
          auto endBlockScope = transaction.output().bindSource(endBlockSource);
          journalled = transaction.output().appendEndBlock(end);
        }
        std::optional<DRW_DwgBlockReachability> reachability;
        if (journalled) {
          const auto receiptSource = [this](const DwgSourceFrameId &source)
              -> std::optional<DRW_DwgSourceFrame> {
            const auto sourceIt = m_dwgSourceFrameIndexes.find(source.handle);
            if (source.handle == DRW::NoHandle ||
                sourceIt == m_dwgSourceFrameIndexes.cend() ||
                sourceIt->second >= m_dwgSourceFrameLedger.size()) {
              return std::nullopt;
            }
            const DRW_DwgFrameCoverageEntry &entry =
                m_dwgSourceFrameLedger[sourceIt->second];
            if (entry.m_handle != source.handle ||
                entry.m_sourceOffset != source.offset ||
                entry.m_sourceMapOrdinal != source.ordinal ||
                entry.m_sourceOffsetSpace != source.offsetSpace) {
              return std::nullopt;
            }
            return DRW_DwgSourceFrame{entry.m_handle, entry.m_sourceOffset,
                                      entry.m_sourceMapOrdinal,
                                      entry.m_sourceOffsetSpace, true};
          };
          const auto receiptWasAdmitted =
              [this](const DRW_DwgSourceFrame &source) {
                const auto sourceIt =
                    m_dwgSourceFrameIndexes.find(source.m_handle);
                if (sourceIt == m_dwgSourceFrameIndexes.end() ||
                    sourceIt->second >= m_dwgSourceFrameLedger.size())
                  return false;
                const DRW_DwgFrameCoverageEntry &entry =
                    m_dwgSourceFrameLedger[sourceIt->second];
                return (entry.m_disposition ==
                            DRW_DwgFrameDisposition::Staged &&
                        entry.m_publicationCount == 0u) ||
                       (entry.m_disposition ==
                            DRW_DwgFrameDisposition::Published &&
                        entry.m_publicationCount == 1u);
              };
          const auto recordSource = sourceFrameIdForHandle(bkr->handle);
          const auto recordReceipt = receiptSource(recordSource);
          // Direct reader probes can exercise a block scope without
          // first parsing its BLOCK_RECORD table frame.  Such a
          // scope has no public record source to certify; genuine
          // DWG reads always retain that source in the ledger.
          if (recordReceipt.has_value()) {
            const auto recordIndex = m_dwgSourceFrameIndexes.find(bkr->handle);
            if (recordIndex == m_dwgSourceFrameIndexes.cend() ||
                recordIndex->second >= m_dwgSourceFrameLedger.size() ||
                m_dwgSourceFrameLedger[recordIndex->second].m_disposition !=
                    DRW_DwgFrameDisposition::Published ||
                m_dwgSourceFrameLedger[recordIndex->second]
                        .m_publicationCount != 1u) {
              journalled = false;
            } else {
              const auto blockReceipt = receiptSource(blockSource);
              const auto endBlockReceipt = receiptSource(endBlockSource);
              if (!blockReceipt.has_value() || !endBlockReceipt.has_value()) {
                journalled = false;
              } else {
                DRW_DwgBlockReachability receipt;
                receipt.m_version = version;
                receipt.m_complete = true;
                receipt.m_blockRecord = *recordReceipt;
                receipt.m_block = *blockReceipt;
                receipt.m_endBlock = *endBlockReceipt;
                bool allEntitiesAdmitted = true;
                try {
                  receipt.m_entities.reserve(bkr->entMap.size());
                  for (const std::uint32_t entityHandle : bkr->entMap) {
                    const auto entityReceipt =
                        receiptSource(sourceFrameIdForHandle(entityHandle));
                    if (!entityReceipt.has_value()) {
                      journalled = false;
                      break;
                    }
                    if (!receiptWasAdmitted(*entityReceipt)) {
                      // A malformed typed body is quarantined as a
                      // record-level warning.  It cannot participate in a
                      // complete reachability receipt, but it must not
                      // invalidate the surrounding block transaction.
                      allEntitiesAdmitted = false;
                      continue;
                    }
                    receipt.m_entities.push_back(*entityReceipt);
                  }
                } catch (...) {
                  journalled = false;
                }
                if (journalled && allEntitiesAdmitted)
                  reachability.emplace(std::move(receipt));
              }
            }
          }
        }
        if (journalled) {
          journalled =
              transaction.output().appendFramePublication(
                  *this, blockPublication,
                  {nullptr, nullptr,
                   reachability.has_value() ? &*reachability : nullptr}) &&
              transaction.output().appendFramePublication(*this,
                                                          endBlockPublication);
        }
        if (journalled) {
          journalled = transaction.replay(intfa);
          if (journalled) {
            bkr->name = bk.name;
            if (m_planarBlockControl.present && bkr->handle == m_planarBlockControl.model
                && reachability && reachability->m_entities.size() == 1u) {
              try { m_planarBlockReachability = *reachability; }
              catch (...) { m_planarBlockReachability.reset(); }
            }
          }
        }
      } catch (...) {
        journalled = false;
      }

      if (!journalled) {
        (void)transaction.abort();
        if (hasPendingCompoundStateForBlock(*bkr))
          (void)abandonStagedCompoundState();
        if (m_entityFailureDiagnostics.size() == entityDiagnosticsBefore) {
          recordBlockFailure(*bkr, bkr->handle, -1,
                             DwgEntityFailurePhase::BlockFinalize);
        }
        quarantineOwnedEntities(*bkr);
        ret = false;
      }
      continue;
    }

    /**read & send block entities**/
    // Modelspace / paperspace block_records have no DWG-side parent
    // handle (the legacy "330 not set like dxf in ModelSpace & PaperSpace"
    // case).  Their entities are still walked here, but post-endBlock so
    // they land in the interface's modelspace container rather than in
    // the just-opened addBlock scope.  Walking in entMap / firstEH..lastEH
    // order also guarantees POLYLINE parents precede their VERTEX
    // children, which the staged POLYLINE chain's bounded source lookup
    // requires.
    const bool deferredEntityWalk = (bk.parentHandle == DRW::NoHandle);
    if (deferredEntityWalk) {
      bk.parentHandle = bkr->handle;
    }
    bool blockScopeOpened = false;
    bool blockScopeFailure = false;
    bool blockEntityWalkSucceeded = true;
    try {
      // LAYOUT 330 references this table record, independently of the BLOCK
      // delimiter entity. Deliver it only with the validated block scope.
      bkr->name = bk.name;
      intfa.addBlockRecord(*bkr);
      // Optional source observation must not alter the main read cursor or
      // turn a retention limit into a drawing-read failure. Consumers bind
      // these provisional bytes to the completed import before using them.
      if (auto *sink = dynamic_cast<DwgLegacyBlockRecordSourceSink *>(&intfa)) {
        if (sink->wantsLegacyBlockRecordSource(version)) {
          bool captured = false;
          try {
            const auto index = m_dwgSourceFrameIndexes.find(bkr->handle);
            if (index != m_dwgSourceFrameIndexes.end()
                && index->second < m_dwgSourceFrameLedger.size()) {
              const auto &source = m_dwgSourceFrameLedger[index->second];
              dwgBuffer probe = dbuf->forkIndependent();
              if (source.m_handle == bkr->handle
                  && source.m_disposition == DRW_DwgFrameDisposition::Published
                  && source.m_publicationCount == 1u
                  && source.m_sourceOffsetSpace == DRW_DwgFrameOffsetSpace::PhysicalFile
                  && probe.setPosition(source.m_sourceOffset)) {
                const std::int32_t size = probe.getModularShort();
                if (probe.isGood() && size > 0
                    && static_cast<std::size_t>(size) <= DwgLegacyBlockRecordSourceSink::MaxFrameBytes) {
                  DwgObjectFrame frame;
                  if (frame.readAt(probe, version, source.m_sourceOffset)) {
                    dwgBuffer type(frame.body().data(), frame.body().size());
                    if (type.getObjType(version) == kBlockTable.recordType && type.isGood()) {
                      DwgLegacyBlockRecordSourceTicket ticket(
                          version, source.m_handle, source.m_sourceOffset,
                          source.m_sourceMapOrdinal, source.m_sourceOffsetSpace, frame);
                      sink->legacyBlockRecordSource(ticket);
                      captured = true;
                    }
                  }
                }
              }
            }
          } catch (...) {
            captured = false;
          }
          if (!captured) sink->legacyBlockRecordSourceFailed();
        }
      }
      intfa.addBlock(bk);
      blockScopeOpened = true;

      if (!deferredEntityWalk) {
        const bool walked = walkBlockRecordEntities(
            bkr, dbuf, intfa, bk.parentHandle, bkr->handle, offsetSpace);
        blockEntityWalkSucceeded = walked;
        ret = walked && ret;
        blockScopeFailure = blockScopeFailure || !walked;
      }
    } catch (...) {
      // Interface callbacks are outside the byte parser's control. Do
      // not let one callback exception escape with a half-admitted
      // block; the scope is closed below exactly once when opened.
      ret = false;
      blockScopeFailure = true;
    }

    if (blockScopeOpened) {
      try {
        intfa.addBlockEnd(end);
      } catch (...) {
        ret = false;
        blockScopeFailure = true;
      }
      try {
        intfa.endBlock();
      } catch (...) {
        ret = false;
        blockScopeFailure = true;
      }
    }

    if (deferredEntityWalk && !blockScopeFailure) {
      // currentBlock has just been reset to the interface's modelspace
      // container; dispatched entities flow there.
      try {
        const bool walked = walkBlockRecordEntities(
            bkr, dbuf, intfa, DRW::NoHandle, bkr->handle, offsetSpace);
        blockEntityWalkSucceeded = walked;
        ret = walked && ret;
        blockScopeFailure = blockScopeFailure || !walked;
      } catch (...) {
        ret = false;
        blockScopeFailure = true;
      }
    }

    // A bounded typed-body failure is a record-level warning.  The source
    // frame has already been quarantined by the walker, so it must not turn
    // an otherwise complete BLOCK scope into a section failure.  Structural
    // frame/identity failures and unresolved compound state still set
    // blockEntityWalkSucceeded/blockScopeFailure above.
    blockScopeFailure = blockScopeFailure || !blockEntityWalkSucceeded;

    if (blockScopeOpened && !blockScopeFailure &&
        blockEntityWalkSucceeded
        // An unresolved INSERT delays only the delimiters of the block
        // that owns it; independent scopes can complete normally.
        && !hasPendingCompoundStateForBlock(*bkr)) {
      const auto commitDelimiter = [&](std::uint32_t handle,
                                       DwgSourceFrameLease &lease) {
        const auto delimiterIt = ObjectMap.find(handle);
        return delimiterIt != ObjectMap.end() &&
               borrowDwgSourceFrame(ObjectMap, delimiterIt, lease);
      };
      DwgSourceFrameLease blockLease;
      DwgSourceFrameLease endBlockLease;
      if (!commitDelimiter(blockObject.handle, blockLease) ||
          !commitDelimiter(endBlockObject.handle, endBlockLease)) {
        ret = false;
        blockScopeFailure = true;
      } else {
        const auto blockIt = ObjectMap.find(blockObject.handle);
        const auto endIt = ObjectMap.find(endBlockObject.handle);
        if (blockIt == ObjectMap.end() || endIt == ObjectMap.end()) {
          ret = false;
          blockScopeFailure = true;
        } else {
          // Both entries were borrowed above. Node extraction is
          // allocation-free, so commit the delimiter pair without
          // a state where one delimiter has been removed and the
          // other remains in the source map.
          DwgObjectMap::node_type blockNode = ObjectMap.extract(blockIt);
          DwgObjectMap::node_type endBlockNode = ObjectMap.extract(endIt);
          if (blockNode.empty() || endBlockNode.empty()) {
            if (!blockNode.empty())
              ObjectMap.insert(std::move(blockNode));
            if (!endBlockNode.empty())
              ObjectMap.insert(std::move(endBlockNode));
            ret = false;
            blockScopeFailure = true;
          }
        }
      }
    }

    if (blockScopeOpened && !blockScopeFailure && blockEntityWalkSucceeded &&
        !hasPendingCompoundStateForBlock(*bkr) &&
        m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable) {
      try {
        if (!publishDwgFramePublication(intfa, blockPublication) ||
            !publishDwgFramePublication(intfa, endBlockPublication)) {
          ret = false;
          blockScopeFailure = true;
        }
      } catch (...) {
        ret = false;
        blockScopeFailure = true;
      }
    }

    if (blockScopeFailure) {
      if (m_entityFailureDiagnostics.size() == entityDiagnosticsBefore) {
        recordBlockFailure(*bkr, bkr->handle, -1,
                           DwgEntityFailurePhase::BlockFinalize);
      }
      quarantineOwnedEntities(*bkr);
    }
  }

  return ret;
}

bool dwgReader::walkBlockRecordEntities(DRW_Block_Record *bkr, dwgBuffer *dbuf,
                                        DRW_Interface &intfa,
                                        std::uint32_t expectedOwner,
                                        std::uint32_t rawBlockOwner,
                                        DwgIntegrityAddressSpace offsetSpace) {
  // Per-entity parseDwg failures are warnings, not section failures —
  // we keep walking so a single bad entity doesn't drop the rest of
  // the block. Structural failures (entity-not-found in ObjectMap)
  // remain in `ret` so the caller knows the block walk was incomplete.
  bool ret = true;
  objHandle oc;
  const std::uint32_t previousOwner = expectedBlockEntityOwner;
  const std::uint32_t previousRawOwner = rawBlockEntityOwner;
  const bool previousOwnerlessSpaceWalk = ownerlessSpaceWalk;
  expectedBlockEntityOwner = expectedOwner;
  rawBlockEntityOwner =
      rawBlockOwner != DRW::NoHandle ? rawBlockOwner : expectedOwner;
  ownerlessSpaceWalk =
      expectedOwner == DRW::NoHandle && isSpaceBlockRecordName(bkr->name);
  const auto recordWalkFailure = [this, bkr](const objHandle &object,
                                             std::int16_t type,
                                             DwgEntityFailurePhase phase) {
    recordEntityFailure(object, type, phase, bkr->handle);
  };
  const auto unresolvedCompoundHandle = [this, bkr]() -> std::uint32_t {
    const auto containsEntity = [bkr](std::uint32_t handle) {
      return std::find(bkr->entMap.cbegin(), bkr->entMap.cend(), handle) !=
             bkr->entMap.cend();
    };
    const auto belongsToBlock = [bkr,
                                 &containsEntity](const DRW_Entity &entity) {
      return containsEntity(entity.handle) ||
             entity.parentHandle == bkr->handle ||
             (entity.parentHandle == DRW::NoHandle &&
              isSpaceBlockRecordName(bkr->name));
    };
    for (const auto &item : m_pendingInsertStates) {
      if (belongsToBlock(item.second.entity))
        return item.first;
    }
    for (const auto &item : m_pendingPolylineStates) {
      if (belongsToBlock(item.second.entity))
        return item.first;
    }
    for (const auto &item : m_orphanAttribStates) {
      for (const StagedAttribState &attribute : item.second.attributes) {
        if (attribute.entity != nullptr &&
            containsEntity(attribute.entity->handle)) {
          return attribute.entity->handle;
        }
      }
    }
    for (const auto &item : m_orphanPolylineVertexStates) {
      for (const StagedVertexState &vertex : item.second.vertices) {
        if (containsEntity(vertex.entity.handle))
          return vertex.entity.handle;
      }
    }
    for (const auto &item : m_stagedSeqEnds) {
      if (containsEntity(item.first))
        return item.first;
    }
    return static_cast<std::uint32_t>(DRW::NoHandle);
  };

  const auto restoreState = [this, previousOwner, previousRawOwner,
                             previousOwnerlessSpaceWalk]() noexcept {
    expectedBlockEntityOwner = previousOwner;
    rawBlockEntityOwner = previousRawOwner;
    ownerlessSpaceWalk = previousOwnerlessSpaceWalk;
  };

  if (version >= DRW::AC1018) {
    bool hasDuplicateSource = false;
    std::uint32_t duplicateSourceHandle = DRW::NoHandle;
    std::unordered_set<std::uint32_t> sourceHandles;
    try {
      sourceHandles.reserve(bkr->entMap.size());
      for (const std::uint32_t handle : bkr->entMap) {
        if (!sourceHandles.insert(handle).second) {
          hasDuplicateSource = true;
          duplicateSourceHandle = handle;
        }
      }
    } catch (...) {
      restoreState();
      return false;
    }

    if (hasDuplicateSource) {
      // A BLOCK_RECORD names each physical source frame once. Consumed
      // markers suppress later walks; they never legitimize a duplicate
      // entry in this record after another entity has been published.
      for (const std::uint32_t handle : sourceHandles) {
        auto objectIt = ObjectMap.find(handle);
        if (objectIt != ObjectMap.end()) {
          (void)discardDwgSourceFrame(ObjectMap, objectIt);
          continue;
        }
        auto deferredIt = objObjectMap.find(handle);
        if (deferredIt != objObjectMap.end())
          (void)discardDwgSourceFrame(objObjectMap, deferredIt);
      }
      objHandle duplicate;
      duplicate.handle = duplicateSourceHandle;
      recordWalkFailure(duplicate, -1, DwgEntityFailurePhase::BlockFinalize);
      ++m_entityParseFailures;
      restoreState();
      return false;
    }

  }

  try {
    if (version < DRW::AC1018) { // pre 2004
      std::uint32_t nextH = bkr->firstEH;
      std::unordered_set<std::uint32_t> visitedHandles;
      while (nextH != 0) {
        if (!visitedHandles.insert(nextH).second) {
          // R13-R2000 stores ownership as a next_entity chain.  A
          // corrupt cycle must not hang the reader indefinitely.
          DRW_DBG("\nWARNING: Cyclic entity chain in block ");
          DRW_DBGH(bkr->handle);
          DRW_DBG(" at handle ");
          DRW_DBGH(nextH);
          DRW_DBG("\n");
          objHandle repeated;
          repeated.handle = nextH;
          recordWalkFailure(repeated, -1, DwgEntityFailurePhase::BlockFinalize);
          ret = false;
          ++m_entityParseFailures;
          break;
        }
        auto mit = ObjectMap.find(nextH);
        if (mit == ObjectMap.end()) {
          // A broken/garbage nextEntLink at the chain end (common in real
          // R13–R2000 files) must NOT fail the BLOCKS section: the
          // remaining entities still sit in ObjectMap and are recovered by
          // the subsequent readDwgEntities sweep. Treat as a soft warning
          // (libreDWG parity) — stop chasing this chain but keep ret true.
          DRW_DBG("\nWARNING: Entity of block not found; block ");
          DRW_DBGH(bkr->handle);
          DRW_DBG(" missing handle ");
          DRW_DBGH(nextH);
          DRW_DBG("\n");
          objHandle missing;
          missing.handle = nextH;
          recordWalkFailure(missing, -1, DwgEntityFailurePhase::BlockFinalize);
          ++m_entityParseFailures;
          break;
        }
        bool frameFailure = false;
        bool read = false;
        DwgFrameClassification classification;
        if (requiresLegacyCompoundHandling(dbuf, mit->second,
                                           &classification)) {
          DwgSourceFrameLease lease;
          if (!takeDwgSourceFrame(ObjectMap, mit, lease)) {
            ret = false;
            ++m_entityParseFailures;
            break;
          }
          oc = lease.object;
          read = readDwgEntity(dbuf, oc, intfa, &frameFailure, offsetSpace);
          if (!read) {
            (void)markDwgFrameOutcome(lease.source,
                                      DRW_DwgFrameDisposition::Failed);
          }
        } else {
          DwgFrameMapLease lease;
          if (!detachDwgSourceFrame(ObjectMap, mit, lease)) {
            ret = false;
            ++m_entityParseFailures;
            break;
          }
          lease.classification.emplace(std::move(classification));
          oc = lease.object;
          read = readMappedDwgEntity(dbuf, lease, intfa, &frameFailure,
                                     offsetSpace);
        }
        if (!read) {
          ++m_entityParseFailures;
        }
        const bool identityFailure =
            parsedEntityHandleMismatch || parsedEntityOwnerMismatch;
        ret = !frameFailure && !identityFailure && ret;
        if (nextH == bkr->lastEH)
          nextH = 0; // redundant, but prevent read errors
        else if (nextEntLinkImplicit && nextEntLink > bkr->lastEH)
          // An inferred chain may advance beyond the declared tail
          // when a compound entity consumed its SEQEND.  Equality is
          // still a valid next entity and must be visited.
          nextH = 0;
        else if (nextEntLinkImplicit && nextEntLink == bkr->lastEH &&
                 ObjectMap.find(nextEntLink) == ObjectMap.end())
          // A compound entity may have consumed the declared tail
          // (normally its SEQEND) while advancing the inferred chain.
          nextH = 0;
        else
          nextH = nextEntLink;
      }
    } else { // 2004+
      for (auto it = bkr->entMap.begin(); it != bkr->entMap.end(); ++it) {
        std::uint32_t nextH = *it;
        if (m_quarantinedEntityHandles.find(nextH) !=
            m_quarantinedEntityHandles.end())
          continue;
        auto mit = ObjectMap.find(nextH);
        if (mit == ObjectMap.end()) {
          if (m_consumedCompoundChildHandles.find(nextH) !=
                  m_consumedCompoundChildHandles.end() ||
              m_consumedSeqEndHandles.find(nextH) !=
                  m_consumedSeqEndHandles.end())
            continue;
          // Soft warning, not a section failure (libreDWG parity): a
          // missing entMap handle is recovered by the readDwgEntities
          // sweep. See the pre-2004 branch above for the rationale.
          DRW_DBG("\nWARNING: Entity of block not found\n");
          objHandle missing;
          missing.handle = nextH;
          recordWalkFailure(missing, -1, DwgEntityFailurePhase::BlockFinalize);
          ++m_entityParseFailures;
          continue;
        }
        bool frameFailure = false;
        bool read = false;
        DwgFrameClassification classification;
        if (requiresLegacyCompoundHandling(dbuf, mit->second,
                                           &classification)) {
          DwgSourceFrameLease lease;
          if (!takeDwgSourceFrame(ObjectMap, mit, lease)) {
            ret = false;
            recordWalkFailure(mit->second, classification.resolvedType,
                              DwgEntityFailurePhase::Frame);
            ++m_entityParseFailures;
            continue;
          }
          oc = lease.object;
          read = readDwgEntity(dbuf, oc, intfa, &frameFailure, offsetSpace);
          if (!read) {
            (void)markDwgFrameOutcome(lease.source,
                                      DRW_DwgFrameDisposition::Failed);
          }
        } else {
          DwgFrameMapLease lease;
          if (!detachDwgSourceFrame(ObjectMap, mit, lease)) {
            ret = false;
            recordWalkFailure(mit->second, classification.resolvedType,
                              DwgEntityFailurePhase::Frame);
            ++m_entityParseFailures;
            continue;
          }
          lease.classification.emplace(std::move(classification));
          oc = lease.object;
          read = readMappedDwgEntity(dbuf, lease, intfa, &frameFailure,
                                     offsetSpace);
        }
        DRW_DBG("\nBlocks, parsing entity: ");
        DRW_DBGH(oc.handle);
        DRW_DBG(", pos: ");
        DRW_DBG(oc.loc);
        DRW_DBG("\n");
        if (!read) {
          recordWalkFailure(oc, classification.resolvedType,
                            DwgEntityFailurePhase::TypedBody);
          ++m_entityParseFailures;
        }
        const bool identityFailure =
            parsedEntityHandleMismatch || parsedEntityOwnerMismatch;
        ret = !frameFailure && !identityFailure && ret;
      }
    }
    const bool hasUnresolvedCompound = hasPendingCompoundStateForBlock(*bkr);
    if (hasUnresolvedCompound) {
      ret = false;
      objHandle unresolved;
      unresolved.handle = unresolvedCompoundHandle();
      recordWalkFailure(unresolved, -1, DwgEntityFailurePhase::Aggregate);
      if (!abandonStagedCompoundState())
        ret = false;
    }
    restoreState();
    return ret;
  } catch (...) {
    restoreState();
    return false;
  }
}

bool dwgReader::walkJournalledBlockRecordEntities(
    DRW_Block_Record *bkr, dwgBuffer *dbuf, DRW_Interface &intfa,
    DwgBlockScopeTransaction &transaction, std::uint32_t expectedOwner,
    std::uint32_t rawBlockOwner, DwgIntegrityAddressSpace offsetSpace) {
  if (bkr == nullptr || dbuf == nullptr || version < DRW::AC1018)
    return false;

  const std::uint32_t previousOwner = expectedBlockEntityOwner;
  const std::uint32_t previousRawOwner = rawBlockEntityOwner;
  const bool previousOwnerlessSpaceWalk = ownerlessSpaceWalk;
  expectedBlockEntityOwner = expectedOwner;
  rawBlockEntityOwner =
      rawBlockOwner != DRW::NoHandle ? rawBlockOwner : expectedOwner;
  ownerlessSpaceWalk =
      expectedOwner == DRW::NoHandle && isSpaceBlockRecordName(bkr->name);
  const auto restoreState = [this, previousOwner, previousRawOwner,
                             previousOwnerlessSpaceWalk]() noexcept {
    expectedBlockEntityOwner = previousOwner;
    rawBlockEntityOwner = previousRawOwner;
    ownerlessSpaceWalk = previousOwnerlessSpaceWalk;
  };
  const auto discardUnadopted = [this](DwgFrameMapLease &lease) {
    if (!lease.isDetached())
      return;
    if (lease.hasCoverage)
      (void)quarantineDwgFrame(lease.source);
    else
      (void)suppressDwgFrame(lease.source, false);
    (void)discardDetachedDwgSourceFrame(lease);
  };

  try {
    std::unordered_set<std::uint32_t> handles;
    handles.reserve(bkr->entMap.size());
    // Parents establish ownership and consume their declared children.
    // Defer listed children even when the BLOCK_RECORD lists them first.
    for (const bool childrenOnly : {false, true}) {
      for (const std::uint32_t handle : bkr->entMap) {
        if (!childrenOnly &&
            (handle == DRW::NoHandle || !handles.insert(handle).second)) {
          restoreState();
          return false;
        }
        if (m_quarantinedEntityHandles.find(handle) !=
            m_quarantinedEntityHandles.end())
          continue;
        const auto sourceIt = ObjectMap.find(handle);
        if (sourceIt == ObjectMap.end()) {
          // The first pass validated the source and may have consumed it.
          if (childrenOnly)
            continue;
          if (m_consumedCompoundChildHandles.find(handle) !=
                  m_consumedCompoundChildHandles.end() ||
              m_consumedSeqEndHandles.find(handle) !=
                  m_consumedSeqEndHandles.end()) {
            continue;
          }
          restoreState();
          return false;
        }
        DwgFrameClassification classification;
        if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification) ||
            classification.route != DwgFrameClassification::Route::Entity) {
          restoreState();
          return false;
        }
        if (isCompoundChildType(classification.resolvedType) != childrenOnly)
          continue;
        if (!requiresAggregateDelivery(classification.resolvedType) &&
            !transaction.reserveAdmission(1u, 3u, classification.bodyByteSize)) {
          restoreState();
          return false;
        }

        DwgFrameMapLease lease;
        if (!detachDwgSourceFrame(ObjectMap, sourceIt, lease)) {
          restoreState();
          return false;
        }
        lease.bodyByteSize = classification.bodyByteSize;
        lease.classification.emplace(std::move(classification));
        bool frameFailure = false;
        const bool parsed = readMappedDwgEntity(
            dbuf, lease, intfa, &frameFailure, offsetSpace, &transaction.output(),
            DwgMappedEntityCompletion::Journal, &transaction);
        if (!parsed || frameFailure) {
          discardUnadopted(lease);
          if (m_entityParseFailures != std::numeric_limits<std::size_t>::max()) {
            ++m_entityParseFailures;
          }
          // A failed typed body is isolated to its source frame and is already
          // quarantined by readMappedDwgEntity.  Keep the block transaction
          // alive for the remaining entities; only a frame/identity failure
          // can make the scope structurally unsafe to commit.
          if (frameFailure) {
            restoreState();
            return false;
          }
          continue;
        }
        if (lease.isDetached() && !transaction.adopt(lease)) {
          discardUnadopted(lease);
          restoreState();
          return false;
        }
      }
    }
    if (hasPendingCompoundStateForBlock(*bkr)) {
      restoreState();
      return false;
    }
  } catch (...) {
    restoreState();
    return false;
  }
  restoreState();
  return true;
}

namespace {

struct DataStorageCandidate {
  std::size_t sectionIndex = 0;
  std::size_t recordIndex = 0;
  const DRW_DataStorageRecord *record = nullptr;
};

std::vector<DataStorageCandidate> findDataStorageCandidates(
    const DRW_Entity &entity, DRW::Version version,
    const std::vector<DRW_DataStorageSection> &sections) {
  const bool hasExplicitKey = !entity.dataStorageHandleKey.empty();
  const bool hasExplicitHandle = entity.dataStorageHandle != DRW::NoHandle;

  std::vector<DataStorageCandidate> candidates;

  for (std::size_t sectionIndex = 0;
       sectionIndex < sections.size(); ++sectionIndex) {
    const DRW_DataStorageSection &section = sections[sectionIndex];
    if (section.m_version != DRW::UNKNOWNV && section.m_version != version)
      continue;

    const DRW_DataStorageRecord *record = nullptr;
    if (hasExplicitKey)
      record = section.findRecordByHandleKey(entity.dataStorageHandleKey);
    else if (hasExplicitHandle)
      record = section.findRecordByHandle(entity.dataStorageHandle);
    else if (entity.handle != DRW::NoHandle)
      record = section.findRecordByHandle(entity.handle);

    // An explicit key and numeric handle must identify the same record.
    if (record == nullptr || (hasExplicitKey && hasExplicitHandle &&
        section.findRecordByHandle(entity.dataStorageHandle) != record))
      continue;

    candidates.push_back(
        {sectionIndex,
         static_cast<std::size_t>(record - section.records.data()), record});
  }

  return candidates;
}

} // namespace

void dwgReader::linkDataStorage(DRW_Entity &entity) {
  if (version <= DRW::AC1024 || entity.hasDsData == 0)
    return;

  // Linking is normally called once during entity traversal.  Keep the
  // operation idempotent for callers that replay the traversal, rather than
  // turning a second visit into a duplicate-record claim.
  if (entity.hasDataStorageRecord)
    return;

  const auto candidates =
      findDataStorageCandidates(entity, version, m_dataStorageSections);

  // There must be one section identity and one preferred record.  This is
  // deliberately checked before mutating the entity or link accounting.
  if (candidates.size() != 1u) {
    ++m_dataStorageLinkFailures;
    return;
  }

  const DataStorageCandidate &candidate = candidates.front();
  const std::size_t sectionIndex = candidate.sectionIndex;
  const std::size_t recordIndex = candidate.recordIndex;
  const DRW_DataStorageRecord *record = candidate.record;
  const DRW_DataStorageSection &section = m_dataStorageSections[sectionIndex];
  if (recordIndex >= section.records.size()) {
    ++m_dataStorageLinkFailures;
    return;
  }

  if (m_dataStorageLinkedRecords.find({sectionIndex, recordIndex}) !=
      m_dataStorageLinkedRecords.end()) {
    ++m_dataStorageLinkFailures;
    return;
  }

  if (!dwgReaderDetail::fitsByteBudget(
          m_dataStorageLinkedPayloadBytes, record->payload.size(),
          DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP)) {
    ++m_dataStorageLinkFailures;
    return;
  }

  // Prepare every potentially allocating value and claim the source record
  // before publishing any linked state on the entity. A failed copy/set
  // insertion therefore leaves both the entity and accounting unchanged.
  std::vector<std::uint8_t> linkedPayload;
  std::string linkedHandleKey;
  std::string linkedPayloadMarkerSection;
  try {
    linkedPayload = record->payload;
    linkedHandleKey = record->handleKey;
    linkedPayloadMarkerSection = record->payloadMarkerSection;
    if (!m_dataStorageLinkedRecords.emplace(sectionIndex, recordIndex).second) {
      ++m_dataStorageLinkFailures;
      return;
    }
  } catch (...) {
    ++m_dataStorageLinkFailures;
    return;
  }
  const std::size_t linkedPayloadBytes = linkedPayload.size();

  entity.hasDataStorageRecord = true;
  entity.dataStorageHandle = record->handle;
  entity.dataStorageHandleKey = std::move(linkedHandleKey);
  entity.dataStorageData = std::move(linkedPayload);
  entity.dataStorageSegmentIndex = record->segmentIndex;
  entity.dataStorageSchemaIndex = record->schemaIndex;
  entity.hasDataStoragePayloadMarker = record->hasPayloadMarker;
  entity.dataStoragePayloadMarkerOffset = record->payloadMarkerOffset;
  entity.dataStoragePayloadMarkerLength = record->payloadMarkerLength;
  entity.dataStoragePayloadMarkerSection =
      std::move(linkedPayloadMarkerSection);
  m_dataStorageLinkedPayloadBytes += linkedPayloadBytes;

  // In R2013+ the common has_ds_data bit advertises an out-of-line AcDs
  // carrier. The entity-local ACIS fields do not describe that carrier's
  // format version: a real AC1027 entity can decode its local BS as 168,
  // while LibreDWG associates the SAB record and reports the effective
  // modeler version as 2. Only normalize a modeler entity after the exact
  // handle-linked record has been selected and its SAB signature is present.
  static constexpr std::uint8_t acisSabSignature[] = {
      'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
  // ODA v5.4.1 §24.2.2.3 explicitly assigns DataStorage SAB records to
  // REGION and 3DSOLID. BODY remains a separately parsed ACIS entity under
  // §20.4.41, but the available specification does not establish this
  // external-carrier mapping for it. Preserve an exact handle-linked BODY
  // record as opaque data; do not infer its effective modeler version from
  // the SAB signature alone.
  const bool hasQualifiedAcdsModelerType = entity.eType == DRW::REGION ||
      entity.eType == DRW::E3DSOLID;
  if (hasQualifiedAcdsModelerType &&
      record->payload.size() >= sizeof(acisSabSignature) &&
      std::equal(std::begin(acisSabSignature), std::end(acisSabSignature),
                 record->payload.begin())) {
    auto &modeler = static_cast<DRW_ModelerGeometry &>(entity);
    modeler.m_dwgSourceVersion = version;
    modeler.m_isEmpty = false;
    modeler.m_hasModelerData = true;
    modeler.m_modelerVersion = 2;
  }
}

void dwgReader::finalizeDataStorageLinks() {
  m_dataStorageOrphanRecords = 0;
  for (std::size_t sectionIndex = 0;
       sectionIndex < m_dataStorageSections.size(); ++sectionIndex) {
    DRW_DataStorageSection &section = m_dataStorageSections[sectionIndex];
    section.orphanRecordCount = 0;
    section.unboundRecordCount = 0;
    section.diagnostics.erase(
        std::remove_if(section.diagnostics.begin(), section.diagnostics.end(),
                       [](const DRW_DataStorageDiagnostic &diagnostic) {
                         return diagnostic.code == "datastorage-orphan-record" ||
                                diagnostic.code ==
                                    "datastorage-unbound-source-frame";
                       }),
        section.diagnostics.end());
    for (std::size_t recordIndex = 0; recordIndex < section.records.size();
         ++recordIndex) {
      const DRW_DataStorageRecord &record = section.records[recordIndex];
      if (m_dataStorageLinkedRecords.find({sectionIndex, recordIndex}) !=
          m_dataStorageLinkedRecords.end()) {
        continue;
      }

      const bool handleFitsSourceMap =
          record.handle <= std::numeric_limits<std::uint32_t>::max();
      const auto sourceFrame = handleFitsSourceMap
          ? m_dwgSourceFrameIndexes.find(
                static_cast<std::uint32_t>(record.handle))
          : m_dwgSourceFrameIndexes.end();
      const bool hasValidatedSourceFrame =
          sourceFrame != m_dwgSourceFrameIndexes.end() &&
          sourceFrame->second < m_dwgSourceFrameLedger.size() &&
          m_dwgSourceFrameLedger[sourceFrame->second].m_handle ==
              record.handle;

      if (hasValidatedSourceFrame) {
        ++section.unboundRecordCount;
        DRW_DataStorageDiagnostic diagnostic;
        diagnostic.code = "datastorage-unbound-source-frame";
        diagnostic.message =
            "DataStorage record handle " + record.handleKey +
            " exists in the validated DWG handle map but was not linked to a "
            "parsed modeler/surface entity";
        diagnostic.handle = record.handle;
        diagnostic.hasHandle = true;
        diagnostic.offset = record.recordOffset;
        diagnostic.hasOffset = true;
        diagnostic.kind = DRW_DataStorageDiagnostic::Kind::Informational;
        section.diagnostics.push_back(std::move(diagnostic));
        continue;
      }

      ++section.orphanRecordCount;
      ++m_dataStorageOrphanRecords;
      DRW_DataStorageDiagnostic diagnostic;
      diagnostic.code = "datastorage-orphan-record";
      diagnostic.message =
          "DataStorage record for handle " + record.handleKey +
          " was not referenced by a parsed modeler/surface entity";
      diagnostic.handle = record.handle;
      diagnostic.hasHandle = true;
      diagnostic.offset = record.recordOffset;
      diagnostic.hasOffset = true;
      section.diagnostics.push_back(std::move(diagnostic));
    }
  }
}

bool dwgReader::readMappedDwgEntity(dwgBuffer *dbuf, DwgFrameMapLease &lease,
                                    DRW_Interface &intfa, bool *frameFailure,
                                    DwgIntegrityAddressSpace offsetSpace,
                                    DwgEntityOutput *output,
                                    DwgMappedEntityCompletion completion,
                                    DwgBlockScopeTransaction *transaction) {
  if ((completion == DwgMappedEntityCompletion::Journal &&
       (output == nullptr || transaction == nullptr ||
        m_activeBlockTransaction != nullptr ||
        m_activeBlockOutput != nullptr)) ||
      (completion == DwgMappedEntityCompletion::Immediate &&
       (output != nullptr || transaction != nullptr))) {
    if (frameFailure != nullptr)
      *frameFailure = true;
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (!lease.isDetached() ||
      lease.origin != DwgFrameMapLease::Origin::ObjectMap ||
      lease.object.handle != lease.source.handle ||
      m_activeEntityFrameLease != nullptr) {
    if (frameFailure != nullptr)
      *frameFailure = true;
    recordEntityFailure(lease.object,
                        lease.classification.has_value()
                            ? lease.classification->resolvedType
                            : -1,
                        DwgEntityFailurePhase::Frame);
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }

  DwgFrameClassification observed;
  if (!lease.classification.has_value() ||
      !classifyDwgSourceFrame(dbuf, lease.object, observed) ||
      !classificationsMatch(*lease.classification, observed)) {
    recordObjectFrameFailure(lease.object, offsetSpace);
    if (lease.hasCoverage) {
      (void)markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Failed);
    }
    recordDwgFramePhaseSnapshot(lease,
                                DwgFramePhaseSnapshot::Destination::Failed,
                                DRW_DwgFrameDisposition::Failed);
    if (frameFailure != nullptr)
      *frameFailure = true;
    recordEntityFailure(lease.object,
                        lease.classification.has_value()
                            ? lease.classification->resolvedType
                            : -1,
                        DwgEntityFailurePhase::Classify);
    (void)discardDetachedDwgSourceFrame(lease);
    return false;
  }

  class ActiveLeaseScope {
  public:
    ActiveLeaseScope(DwgFrameMapLease *&slot,
                     DwgMappedEntityOutcome *&outcomeSlot,
                     DwgFrameMapLease &active, DwgMappedEntityOutcome &outcome)
        : m_slot(slot), m_outcomeSlot(outcomeSlot), m_previous(slot),
          m_previousOutcome(outcomeSlot) {
      m_slot = &active;
      m_outcomeSlot = &outcome;
    }

    ~ActiveLeaseScope() {
      m_slot = m_previous;
      m_outcomeSlot = m_previousOutcome;
    }

  private:
    DwgFrameMapLease *&m_slot;
    DwgMappedEntityOutcome *&m_outcomeSlot;
    DwgFrameMapLease *m_previous;
    DwgMappedEntityOutcome *m_previousOutcome;
  };

  DwgMappedEntityOutcome outcome = DwgMappedEntityOutcome::PublishedSimple;
  ActiveLeaseScope activeLeaseScope(
      m_activeEntityFrameLease, m_activeMappedEntityOutcome, lease, outcome);
  class ActiveBlockJournalScope {
  public:
    ActiveBlockJournalScope(DwgBlockScopeTransaction *&transactionSlot,
                            DwgEntityOutput *&outputSlot,
                            DwgBlockScopeTransaction *transaction,
                            DwgEntityOutput *output) noexcept
        : m_transactionSlot(transactionSlot), m_outputSlot(outputSlot),
          m_previousTransaction(transactionSlot), m_previousOutput(outputSlot) {
      if (transaction != nullptr) {
        m_transactionSlot = transaction;
        m_outputSlot = output;
      }
    }

    ~ActiveBlockJournalScope() {
      m_transactionSlot = m_previousTransaction;
      m_outputSlot = m_previousOutput;
    }

  private:
    DwgBlockScopeTransaction *&m_transactionSlot;
    DwgEntityOutput *&m_outputSlot;
    DwgBlockScopeTransaction *m_previousTransaction;
    DwgEntityOutput *m_previousOutput;
  };
  ActiveBlockJournalScope activeBlockJournalScope(
      m_activeBlockTransaction, m_activeBlockOutput, transaction, output);
  DwgImmediateEntityOutput immediateOutput(*this, intfa);
  DwgEntityOutput &entityOutput =
      output != nullptr ? *output
                        : static_cast<DwgEntityOutput &>(immediateOutput);
  DwgEntityOutput::SourceScope sourceScope =
      entityOutput.bindSource(lease.source);
  bool parsed = false;
  try {
    parsed = readDwgEntityWithOutput(dbuf, lease.object, intfa, entityOutput,
                                     frameFailure, offsetSpace);
  } catch (...) {
    parsed = false;
    if (frameFailure != nullptr)
      *frameFailure = true;
  }
  if (!parsed)
    outcome = DwgMappedEntityOutcome::Rejected;
  else if (completion == DwgMappedEntityCompletion::Journal &&
           outcome == DwgMappedEntityOutcome::PublishedSimple) {
    if (!stageDetachedDwgSourceFrame(lease)) {
      if (frameFailure != nullptr)
        *frameFailure = true;
      outcome = DwgMappedEntityOutcome::Rejected;
    } else {
      outcome = DwgMappedEntityOutcome::JournalledSimple;
    }
  }

  const auto discardFailed = [this, &lease]() {
    if (lease.hasCoverage) {
      const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size()) {
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
      const DRW_DwgFrameDisposition disposition =
          m_dwgSourceFrameLedger[sourceIt->second].m_disposition;
      if (disposition == DRW_DwgFrameDisposition::Pending &&
          !markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Failed)) {
        return false;
      }
      if (disposition != DRW_DwgFrameDisposition::Pending &&
          disposition != DRW_DwgFrameDisposition::Failed &&
          disposition != DRW_DwgFrameDisposition::Published) {
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
    }
    return discardDetachedDwgSourceFrame(lease);
  };

  switch (outcome) {
  case DwgMappedEntityOutcome::PublishedSimple:
    if (completion != DwgMappedEntityCompletion::Immediate) {
      if (frameFailure != nullptr)
        *frameFailure = true;
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    if (!lease.isDetached()) {
      if (frameFailure != nullptr)
        *frameFailure = true;
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    if (lease.hasCoverage) {
      const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size() ||
          m_dwgSourceFrameLedger[sourceIt->second].m_disposition !=
              DRW_DwgFrameDisposition::Published) {
        if (frameFailure != nullptr)
          *frameFailure = true;
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
    }
    if (!discardDetachedDwgSourceFrame(lease)) {
      if (frameFailure != nullptr)
        *frameFailure = true;
      return false;
    }
    return true;

  case DwgMappedEntityOutcome::JournalledSimple:
    if (completion != DwgMappedEntityCompletion::Journal ||
        !lease.isDetached()) {
      if (frameFailure != nullptr)
        *frameFailure = true;
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    if (lease.hasCoverage) {
      const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
      if (sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size() ||
          m_dwgSourceFrameLedger[sourceIt->second].m_disposition !=
              DRW_DwgFrameDisposition::Staged ||
          m_dwgSourceFrameLedger[sourceIt->second].m_publicationCount != 0) {
        if (frameFailure != nullptr)
          *frameFailure = true;
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
    }
    return true;

  case DwgMappedEntityOutcome::StagedCompound:
  case DwgMappedEntityOutcome::CommittedCompound:
  case DwgMappedEntityOutcome::DeferredObject:
    if (!lease.isDetached())
      return true;
    if (frameFailure != nullptr)
      *frameFailure = true;
    (void)discardFailed();
    return false;

  case DwgMappedEntityOutcome::StructuralFailure:
  case DwgMappedEntityOutcome::Rejected:
    if (outcome == DwgMappedEntityOutcome::StructuralFailure &&
        frameFailure != nullptr)
      *frameFailure = true;
    if (!lease.isDetached())
      return false;
    if (!discardFailed() && frameFailure != nullptr)
      *frameFailure = true;
    return false;
  }
  return false;
}

bool dwgReader::isMappedInsertSequenceEnd(dwgBuffer *dbuf,
                                          const objHandle &object) {
  if (dbuf == nullptr)
    return false;

  dwgBuffer frameProbe = dbuf->forkIndependent();
  DwgObjectFrame frame;
  if (!frame.readAt(frameProbe, version, object.loc))
    return false;

  std::vector<std::uint8_t> &body = frame.body();
  dwgBuffer sequenceBuffer(body.data(), body.size(), &decoder);
  if (sequenceBuffer.getObjType(version) != dwgType::SEQEND ||
      !sequenceBuffer.isGood()) {
    return false;
  }
  sequenceBuffer.resetPosition();

  DRW_SeqEnd sequenceEnd;
  if (!sequenceEnd.parseDwg(version, &sequenceBuffer, frame.bodyBitSize()) ||
      !sequenceBuffer.isGood() || sequenceEnd.handle != object.handle ||
      sequenceEnd.parentHandle == DRW::NoHandle) {
    return false;
  }

  if (m_pendingInsertStates.find(sequenceEnd.parentHandle) !=
      m_pendingInsertStates.end()) {
    return true;
  }

  const auto objectIt = ObjectMap.find(sequenceEnd.parentHandle);
  const auto deferredIt = objObjectMap.find(sequenceEnd.parentHandle);
  if ((objectIt == ObjectMap.end()) == (deferredIt == objObjectMap.end()))
    return false;

  const objHandle &parent =
      objectIt != ObjectMap.end() ? objectIt->second : deferredIt->second;
  dwgBuffer parentProbe = dbuf->forkIndependent();
  DwgFrameClassification parentClassification;
  if (!classifyDwgSourceFrame(&parentProbe, parent, parentClassification) ||
      parentClassification.route != DwgFrameClassification::Route::Entity) {
    return false;
  }
  if (parentClassification.resolvedType == dwgType::INSERT ||
      parentClassification.resolvedType == dwgType::MINSERT)
    return true;
  if (version > DRW::AC1015)
    return false;
  const auto tableClass = classesmap.find(parentClassification.resolvedType);
  return tableClass != classesmap.end() && tableClass->second &&
         (tableClass->second->recName == "ACAD_TABLE" ||
          tableClass->second->className == "AcDbTable");
}

bool dwgReader::preflightMappedPolylineOwnership(
    const std::vector<const DRW_Block_Record *> &records, dwgBuffer *dbuf) {
  if (version < DRW::AC1018)
    return true;
  if (dbuf == nullptr ||
      m_polylineStagingBytes > dwgSafety::MaxPolylineStagingBytes)
    return false;

  const auto isPolylineType = [](std::int16_t type) {
    return type == dwgType::POLYLINE_2D || type == dwgType::POLYLINE_3D ||
           type == dwgType::POLYLINE_PFACE || type == dwgType::POLYLINE_MESH;
  };
  const auto discardSource = [this](std::uint32_t handle) {
    const auto objectIt = ObjectMap.find(handle);
    if (objectIt != ObjectMap.end())
      return discardDwgSourceFrame(ObjectMap, objectIt);
    const auto deferredIt = objObjectMap.find(handle);
    return deferredIt == objObjectMap.end() ||
           discardDwgSourceFrame(objObjectMap, deferredIt);
  };

  try {
    dwgReaderDetail::PolylineOwnershipPreflightIndex ownership;
    bool structuralInvalid = false;

    for (const DRW_Block_Record *block : records) {
      if (block == nullptr)
        continue;
      for (const std::uint32_t parentHandle : block->entMap) {
        const auto objectIt = ObjectMap.find(parentHandle);
        if (objectIt == ObjectMap.end())
          continue;

        DwgFrameClassification classification;
        if (!classifyDwgSourceFrame(dbuf, objectIt->second, classification) ||
            classification.route != DwgFrameClassification::Route::Entity ||
            !isPolylineType(classification.resolvedType)) {
          continue;
        }

        dwgBuffer frameProbe = dbuf->forkIndependent();
        DwgObjectFrame frame;
        if (!frame.readAt(frameProbe, version, objectIt->second.loc))
          continue;
        std::vector<std::uint8_t> &body = frame.body();
        dwgBuffer bodyBuffer(body.data(), body.size(), &decoder);
        DRW_Polyline polyline;
        if (!polyline.parseDwg(version, &bodyBuffer, frame.bodyBitSize()) ||
            !bodyBuffer.isGood() || polyline.handle != parentHandle) {
          continue;
        }

        if (!dwgReaderDetail::fitsByteBudget(
                m_polylineStagingBytes, ownership.chargedBytes(),
                dwgSafety::MaxPolylineStagingBytes)) {
          return false;
        }
        const std::size_t retainedBeforeLocalIndex =
            m_polylineStagingBytes + ownership.chargedBytes();
        if (!dwgReaderDetail::fitsByteBudget(
                retainedBeforeLocalIndex, body.capacity(),
                dwgSafety::MaxPolylineStagingBytes)) {
          return false;
        }
        const std::size_t retainedWithFrame =
            retainedBeforeLocalIndex + body.capacity();
        constexpr std::size_t parsedHandleNodeChargeBytes =
            sizeof(std::uint32_t) + 3u * sizeof(void *);
        constexpr std::size_t minimumLocalBytesPerHandle =
            sizeof(std::uint32_t) + parsedHandleNodeChargeBytes;
        if (polyline.hadlesList.size() >
            (dwgSafety::MaxPolylineStagingBytes -
             retainedWithFrame) /
                minimumLocalBytesPerHandle) {
          return false;
        }
        std::vector<std::uint32_t> sortedChildren;
        sortedChildren.reserve(polyline.hadlesList.size());
        for (const std::uint32_t child : polyline.hadlesList)
          sortedChildren.push_back(child);
        if (sortedChildren.capacity() >
            dwgSafety::MaxPolylineStagingBytes / sizeof(std::uint32_t)) {
          return false;
        }
        std::size_t localScratchBytes = body.capacity();
        const std::size_t sortedVectorBytes =
            sortedChildren.capacity() * sizeof(std::uint32_t);
        if (!dwgReaderDetail::fitsByteBudget(
                localScratchBytes, sortedVectorBytes,
                dwgSafety::MaxPolylineStagingBytes)) {
          return false;
        }
        localScratchBytes += sortedVectorBytes;
        if (polyline.hadlesList.size() >
            (dwgSafety::MaxPolylineStagingBytes - localScratchBytes) /
                parsedHandleNodeChargeBytes) {
          return false;
        }
        const std::size_t parsedHandleNodeBytes =
            polyline.hadlesList.size() * parsedHandleNodeChargeBytes;
        if (!dwgReaderDetail::fitsByteBudget(
                localScratchBytes, parsedHandleNodeBytes,
                dwgSafety::MaxPolylineStagingBytes -
                    retainedBeforeLocalIndex)) {
          return false;
        }
        localScratchBytes += parsedHandleNodeBytes;
        if (!dwgReaderDetail::fitsByteBudget(
                retainedBeforeLocalIndex, localScratchBytes,
                dwgSafety::MaxPolylineStagingBytes)) {
          return false;
        }
        const std::size_t ownershipRetainedBytes =
            m_polylineStagingBytes + localScratchBytes;
        std::sort(sortedChildren.begin(), sortedChildren.end());
        const bool duplicateChild =
            std::adjacent_find(sortedChildren.begin(),
                               sortedChildren.end()) !=
            sortedChildren.end();
        if (duplicateChild) {
          structuralInvalid = true;
          if (!ownership.markInvalid(parentHandle, ownershipRetainedBytes,
                                     dwgSafety::MaxPolylineStagingBytes))
            return false;
        }

        for (const std::uint32_t child : sortedChildren) {
          // A parent cannot own itself. Do not register that claim, since
          // another parent may independently name the malformed parent.
          if (child == DRW::NoHandle || child == parentHandle) {
            structuralInvalid = true;
            if (!ownership.markInvalid(
                    parentHandle, ownershipRetainedBytes,
                    dwgSafety::MaxPolylineStagingBytes)) {
              return false;
            }
            continue;
          }
          if (!ownership.registerClaim(
                  parentHandle, child, ownershipRetainedBytes,
                  dwgSafety::MaxPolylineStagingBytes)) {
            return false;
          }
        }
        const std::uint32_t sequenceEnd = polyline.seqEndH.ref;
        if (sequenceEnd == DRW::NoHandle || sequenceEnd == parentHandle) {
          structuralInvalid = true;
          if (!ownership.markInvalid(
                  parentHandle, ownershipRetainedBytes,
                  dwgSafety::MaxPolylineStagingBytes)) {
            return false;
          }
        } else {
          const bool sequenceEndAlreadyDeclared = std::binary_search(
              sortedChildren.begin(), sortedChildren.end(), sequenceEnd);
          structuralInvalid = structuralInvalid || sequenceEndAlreadyDeclared;
          if (!ownership.registerClaim(
                  parentHandle, sequenceEnd, ownershipRetainedBytes,
                  dwgSafety::MaxPolylineStagingBytes) ||
              (sequenceEndAlreadyDeclared &&
               !ownership.markInvalid(
                   parentHandle, ownershipRetainedBytes,
                   dwgSafety::MaxPolylineStagingBytes))) {
            return false;
          }
        }
      }
    }

    if (!ownership.hasInvalidOwners())
      return true;

    // Re-read only the invalid parents to discard their declared children.
    // Keeping just the first-owner map and invalid-owner set above avoids
    // retaining a second copy of every parent's full child vector.
    for (const DRW_Block_Record *block : records) {
      if (block == nullptr)
        continue;
      for (const std::uint32_t parentHandle : block->entMap) {
        if (!ownership.isInvalid(parentHandle))
          continue;

        const auto objectIt = ObjectMap.find(parentHandle);
        if (objectIt == ObjectMap.end())
          return false;
        DwgFrameClassification classification;
        if (!classifyDwgSourceFrame(dbuf, objectIt->second, classification) ||
            classification.route != DwgFrameClassification::Route::Entity ||
            !isPolylineType(classification.resolvedType)) {
          return false;
        }
        dwgBuffer frameProbe = dbuf->forkIndependent();
        DwgObjectFrame frame;
        if (!frame.readAt(frameProbe, version, objectIt->second.loc))
          return false;
        std::vector<std::uint8_t> &body = frame.body();
        dwgBuffer bodyBuffer(body.data(), body.size(), &decoder);
        DRW_Polyline polyline;
        if (!polyline.parseDwg(version, &bodyBuffer, frame.bodyBitSize()) ||
            !bodyBuffer.isGood() || polyline.handle != parentHandle) {
          return false;
        }
        const std::size_t retainedBeforeFrame =
            m_polylineStagingBytes + ownership.chargedBytes();
        if (!dwgReaderDetail::fitsByteBudget(
                retainedBeforeFrame, body.capacity(),
                dwgSafety::MaxPolylineStagingBytes)) {
          return false;
        }
        constexpr std::size_t parsedHandleNodeChargeBytes =
            sizeof(std::uint32_t) + 3u * sizeof(void *);
        if (polyline.hadlesList.size() >
            (dwgSafety::MaxPolylineStagingBytes - retainedBeforeFrame -
             body.capacity()) /
                parsedHandleNodeChargeBytes) {
          return false;
        }
        const std::size_t retainedWithFrame =
            retainedBeforeFrame + body.capacity() +
            polyline.hadlesList.size() * parsedHandleNodeChargeBytes;
        if (retainedWithFrame > dwgSafety::MaxPolylineStagingBytes)
          return false;

        objHandle parent;
        parent.handle = parentHandle;
        recordEntityFailure(parent, classification.resolvedType,
                            DwgEntityFailurePhase::Aggregate, block->handle);
        try {
          m_invalidPolylineOwners.insert(parentHandle);
        } catch (...) {
          // Quarantining the source frames below is sufficient to stop
          // a later recovery sweep from publishing this group.
        }
        (void)discardSource(parentHandle);
        for (const std::uint32_t child : polyline.hadlesList)
          (void)discardSource(child);
        if (polyline.seqEndH.ref != DRW::NoHandle)
          (void)discardSource(polyline.seqEndH.ref);
      }
    }
    if (ownership.invalidOwnerCount() >
        std::numeric_limits<std::size_t>::max() - m_entityParseFailures) {
      m_entityParseFailures = std::numeric_limits<std::size_t>::max();
    } else {
      m_entityParseFailures += ownership.invalidOwnerCount();
    }
    // Conflicting parents are contained record failures. Intrinsically
    // malformed parents still make the ownership pass structurally unsafe.
    return !structuralInvalid;
  } catch (...) {
    return false;
  }
}

bool dwgReader::requiresLegacyCompoundHandling(
    dwgBuffer *dbuf, const objHandle &object,
    DwgFrameClassification *classification) {
  DwgFrameClassification observed;
  if (!classifyDwgSourceFrame(dbuf, object, observed))
    return true;
  if (classification != nullptr)
    *classification = observed;
  if (observed.route != DwgFrameClassification::Route::Entity)
    return false;
  switch (observed.resolvedType) {
  case dwgType::POLYLINE_2D:
  case dwgType::POLYLINE_3D:
  case dwgType::POLYLINE_PFACE:
  case dwgType::POLYLINE_MESH:
    return false;
  case dwgType::VERTEX_2D:
  case dwgType::VERTEX_3D:
  case dwgType::VERTEX_MESH:
  case dwgType::VERTEX_PFACE:
  case dwgType::VERTEX_PFACE_FACE:
    return version < DRW::AC1018;
  case dwgType::SEQEND:
    return version < DRW::AC1018 && !isMappedInsertSequenceEnd(dbuf, object);
  default:
    return false;
  }
}

bool dwgReader::readDwgEntities(DRW_Interface &intfa, dwgBuffer *dbuf,
                                DwgIntegrityAddressSpace offsetSpace) {
  DRW_DBG("\nobject map total size= ");
  DRW_DBG(ObjectMap.size());
  // Bounded typed-body failures are warnings, not section failures. A bad
  // object frame is different: it is a structural desynchronization risk
  // and must fail the ENTITIES phase without publishing that entity.
  size_t failures = 0;
  bool structuralFailure = false;
  const std::uint64_t orphanedBeforeSweep = m_orphanedEntityRejections;
  m_entitySweepContained = false;
  const bool previousSweepPolicy = rejectOwnedEntityInSweep;
  rejectOwnedEntityInSweep = version > DRW::AC1015;
  using ResidualKey = dwgReaderDetail::DwgResidualEntityKey;
  constexpr std::size_t maxResidualScratchBytes =
      dwgSafety::MaxDwgReadObjectCount * sizeof(ResidualKey);
  std::vector<ResidualKey> residualOrder;
  const std::size_t residualEntryBudget =
      std::min(m_readObjectBudget, dwgSafety::MaxDwgReadObjectCount);
  const bool haveResidualOrder =
      dwgReaderDetail::buildDwgResidualEntityOrder(
          ObjectMap, residualOrder, residualEntryBudget,
          maxResidualScratchBytes);
  std::size_t maxVisits = 0u;
  if (!haveResidualOrder ||
      residualOrder.size() >
          (std::numeric_limits<std::size_t>::max)() / 2u) {
    structuralFailure = true;
  } else {
    maxVisits = residualOrder.size() * 2u;
  }

  std::size_t visits = 0u;
  if (!structuralFailure) {
    for (const ResidualKey &key : residualOrder) {
      for (unsigned attempt = 0u; attempt < 2u; ++attempt) {
        if (visits >= maxVisits) {
          structuralFailure = true;
          break;
        }
        ++visits;

        auto objectIt = ObjectMap.find(key.handle);
        if (objectIt == ObjectMap.end())
          break; // A BLOCK/compound walk already consumed this source frame.

        const objHandle current = objectIt->second;
        const bool sameSource = objectIt->first == key.handle &&
            current.handle == key.handle &&
            current.sourceOrdinal == key.sourceOrdinal &&
            current.loc == key.location;
        if (!sameSource) {
          structuralFailure = true;
          break;
        }

        if (m_quarantinedEntityHandles.find(key.handle) !=
            m_quarantinedEntityHandles.end()) {
          if (!discardDwgSourceFrame(ObjectMap, objectIt))
            structuralFailure = true;
          break;
        }

        bool frameFailure = false;
        bool read = false;
        const std::uint64_t orphanedBeforeEntity =
            m_orphanedEntityRejections;
        DwgFrameClassification classification;
        if (requiresLegacyCompoundHandling(dbuf, current, &classification)) {
          DwgSourceFrameLease lease;
          if (!takeDwgSourceFrame(ObjectMap, objectIt, lease)) {
            structuralFailure = true;
            break;
          }
          read = readDwgEntity(dbuf, lease.object, intfa, &frameFailure,
                               offsetSpace);
          if (!read) {
            // A soft failure may restore this exact source frame while
            // resolving a compound entity. Keep its ledger row Pending only
            // for the one retry the residual sweep can actually perform;
            // otherwise the retry guard below would see Failed and reject a
            // restoration that the pre-sorted sweep used to revisit.
            bool preservePendingRetry = false;
            if (attempt == 0u && !structuralFailure && !frameFailure &&
                !parsedEntityHandleMismatch &&
                !parsedEntityOwnerMismatch &&
                m_dwgFrameCoverageStatus !=
                    DRW_DwgFrameCoverageStatus::NotAvailable) {
              const auto restored = ObjectMap.find(lease.source.handle);
              const auto sourceIt =
                  m_dwgSourceFrameIndexes.find(lease.source.handle);
              if (restored != ObjectMap.end() &&
                  sourceIt != m_dwgSourceFrameIndexes.end() &&
                  sourceIt->second < m_dwgSourceFrameLedger.size()) {
                const objHandle &restoredObject = restored->second;
                const DRW_DwgFrameCoverageEntry &entry =
                    m_dwgSourceFrameLedger[sourceIt->second];
                const DwgSourceFrameId expected{
                    entry.m_handle, entry.m_sourceOffset,
                    entry.m_sourceMapOrdinal, entry.m_sourceOffsetSpace};
                const bool sameSource = restored->first == lease.source.handle &&
                    restoredObject.handle == lease.source.handle &&
                    sourceFrameId(restoredObject) == lease.source &&
                    expected == lease.source;
                preservePendingRetry =
                    dwgReaderDetail::canRetryResidualEntity(
                        true, sameSource, false, false, true,
                        entry.m_disposition, entry.m_publicationCount);
              }
            }
            if (!preservePendingRetry) {
              (void)markDwgFrameOutcome(lease.source,
                                        DRW_DwgFrameDisposition::Failed);
            }
          }
        } else {
          DwgFrameMapLease lease;
          if (!detachDwgSourceFrame(ObjectMap, objectIt, lease)) {
            structuralFailure = true;
            break;
          }
          lease.classification.emplace(std::move(classification));
          read = readMappedDwgEntity(dbuf, lease, intfa, &frameFailure,
                                     offsetSpace);
        }
        if (!read)
          ++failures;

        const bool entityIdentityFailure = parsedEntityHandleMismatch ||
                                           parsedEntityOwnerMismatch;
        const bool containedOrphan =
            m_orphanedEntityRejections != orphanedBeforeEntity &&
            parsedEntityOwnerMismatch && !frameFailure &&
            !parsedEntityHandleMismatch;
        structuralFailure = structuralFailure || frameFailure ||
                            parsedEntityHandleMismatch ||
                            (parsedEntityOwnerMismatch && !containedOrphan);

        // The original minimum-selection loop naturally retried a restored
        // current frame. Preserve that one soft-failure retry, but only when
        // the map identity and frame ledger still prove it unpublished.
        const auto restored = ObjectMap.find(key.handle);
        if (restored == ObjectMap.end())
          break;
        const objHandle &restoredObject = restored->second;
        const bool restoredSameSource = restored->first == key.handle &&
            restoredObject.handle == key.handle &&
            restoredObject.sourceOrdinal == key.sourceOrdinal &&
            restoredObject.loc == key.location;
        bool retryable = false;
        if (restoredSameSource && !structuralFailure) {
          const auto sourceIt = m_dwgSourceFrameIndexes.find(key.handle);
          const bool hasCoverage =
              m_dwgFrameCoverageStatus !=
                  DRW_DwgFrameCoverageStatus::NotAvailable &&
              sourceIt != m_dwgSourceFrameIndexes.end() &&
              sourceIt->second < m_dwgSourceFrameLedger.size();
          if (hasCoverage) {
            const DRW_DwgFrameCoverageEntry &entry =
                m_dwgSourceFrameLedger[sourceIt->second];
            const DwgSourceFrameId expected{
                entry.m_handle, entry.m_sourceOffset,
                entry.m_sourceMapOrdinal, entry.m_sourceOffsetSpace};
            retryable = sourceFrameId(restoredObject) == expected &&
                dwgReaderDetail::canRetryResidualEntity(
                    attempt == 0u, restoredSameSource, read,
                    frameFailure || entityIdentityFailure, hasCoverage,
                    entry.m_disposition, entry.m_publicationCount);
          }
        }
        if (!retryable) {
          structuralFailure = true;
          break;
        }
      }
      if (structuralFailure)
        break;
    }
  }
  // No new frame identity may appear during the residual sweep. A leftover
  // source row is therefore a bounded-progress violation, not a reason to
  // restart an unbounded minimum search.
  if (!ObjectMap.empty() || visits > maxVisits)
    structuralFailure = true;
  rejectOwnedEntityInSweep = previousSweepPolicy;
  if (failures > 0) {
    DRW_DBG("readDwgEntities: ");
    DRW_DBG(failures);
    DRW_DBG(" entities failed to parse (warnings, not section failure)\n");
    m_entityParseFailures += failures;
  }

  if (!validateDeferredCompoundState())
    structuralFailure = true;

  // A mapped compound can remain internally consistent while still lacking
  // a parent or a declared child. At the end of the entity sweep that is a
  // structural failure, not a recoverable deferred state.
  if (hasPendingCompoundState()) {
    structuralFailure = true;
  }

  abandonDeferredCompoundState();

  const bool orphaned = m_orphanedEntityRejections != orphanedBeforeSweep;
  m_entitySweepContained = orphaned && !structuralFailure;
  return !structuralFailure && !orphaned;
}

bool dwgReader::validateDeferredCompoundState() {
  return validateStagedCompoundState();
}

void dwgReader::abandonDeferredCompoundState() {
  (void)abandonStagedCompoundState();
}
