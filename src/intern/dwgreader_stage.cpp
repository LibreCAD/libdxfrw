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

#include <algorithm>
#include "dwgreader_preamble.h"
#line 43

using drw_detail::isExpectedAttribute;
using drw_detail::makeTypedEntityFramePublication;

bool dwgReader::readPreview(std::vector<DRW_DwgPreviewChunk>* output) try {
  // ODA 5.4.1 §14.2: the file preview is distinct from BLOCK_HEADER previews.
  // Directory offsets are absolute physical file positions.
  if (version < DRW::AC1012 || !fileBuf || previewImagePos == 0u)
    return false;
  const std::uint64_t pos = previewImagePos;
  const std::uint64_t fileSize = fileBuf->size();
  if (pos > fileSize || fileSize - pos < 40u)
    return false;
  dwgBuffer cursor = fileBuf->forkIndependent();
  std::array<std::uint8_t, 16> marker{};
  if (!cursor.setPosition(pos) || !cursor.getBytes(marker.data(), marker.size())
      || !std::equal(marker.begin(), marker.end(), dwgSentinels::PREVIEW_BEGIN))
    return false;
  const std::uint32_t length = cursor.getRawLong32();
  const std::uint64_t body = pos + 20u;
  if (!cursor.isGood() || length == 0u || length > dwgSafety::MaxBufferSize
      || length > fileSize - body || fileSize - body - length < marker.size())
    return false;
  const std::uint8_t count = cursor.getRawChar8();
  const std::uint64_t directorySize = 1u + 9u * count;
  if (count == 0u || directorySize > length)
    return false;
  struct Entry { std::uint8_t code; std::uint32_t offset; std::uint32_t size; };
  std::array<Entry, 255> entries{};
  bool hasImage = false;
  for (unsigned i = 0; i < count; ++i) {
    Entry& e = entries[i];
    e.code = cursor.getRawChar8();
    e.offset = cursor.getRawLong32();
    e.size = cursor.getRawLong32();
    const std::uint64_t limit = body + length;
    if (!cursor.isGood() || ((e.size != 0u || e.offset != 0u)
        && (e.offset < body + directorySize || e.offset > limit
            || e.size > limit - e.offset)))
      return false;
    for (unsigned j = 0; j < i; ++j) {
      const Entry& other = entries[j];
      if (e.size && other.size && e.offset < std::uint64_t(other.offset) + other.size
          && other.offset < std::uint64_t(e.offset) + e.size)
        return false;
    }
    // 2 and 3 are the documented bitmap and metafile entries. Code 6
    // occurs as PNG in the pinned R2013/R2018 witnesses; retain it as bytes.
    hasImage = hasImage || ((e.code == 2u || e.code == 3u || e.code == 6u)
                            && e.size != 0u);
  }
  if (!hasImage || !cursor.setPosition(body + length)
      || !cursor.getBytes(marker.data(), marker.size())
      || !std::equal(marker.begin(), marker.end(), dwgSentinels::PREVIEW_END))
    return false;
  if (output) {
    std::vector<DRW_DwgPreviewChunk> staged;
    staged.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
      const Entry& e = entries[i];
      DRW_DwgPreviewChunk chunk;
      chunk.code = e.code;
      chunk.data.resize(e.size);
      if (e.size && (!cursor.setPosition(e.offset)
          || !cursor.getBytes(chunk.data.data(), e.size)))
        return false;
      staged.push_back(std::move(chunk));
    }
    output->swap(staged);
  }
  return true;
} catch (...) {
  return false;
}


namespace drw_detail {

DRW_DwgFramePublication
makeTypedEntityFramePublication(DRW::Version version, const objHandle &object,
                                int type, const DRW_Entity &entity) {
  DRW_DwgFramePublication publication;
  publication.m_version = version;
  publication.m_handle = object.handle;
  publication.m_sourceOffset = object.loc;
  publication.m_sourceMapOrdinal = object.sourceOrdinal;
  publication.m_sourceOffsetSpace = object.sourceOffsetSpace;
  publication.m_hasSourceLocation = true;
  publication.m_encodedType = type;
  publication.m_resolvedType = type;
  publication.m_isEntity = true;
  publication.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
      entity.hasDwgCommonLinkTail(), entity.parentHandle, entity.reactorHandles,
      entity.dwgReactorCount(), entity.xDictHandle));
  publication.m_parentHandle = entity.parentHandle;
  publication.m_reactorHandles = entity.reactorHandles;
  publication.m_xDictHandle = entity.xDictHandle;
  publication.m_numReactors = entity.dwgReactorCount();
  publication.m_xDictFlag = entity.dwgXDictionaryFlag();
  publication.m_carrier = DRW_DwgFramePublication::Carrier::Typed;
  return publication;
}

bool isExpectedAttribute(const DRW_Insert &insert,
                         const std::vector<std::uint32_t> &sortedExpected,
                         std::uint32_t handle, DRW::Version version) {
  if (version < DRW::AC1018 && insert.attribHandles.size() == 2) {
    // R13-R2000 carries only the first and last ATTRIB handles. The
    // owner handle remains the authoritative membership check for any
    // attributes between those two boundaries.
    const std::uint32_t first = insert.attribHandles.front().ref;
    const std::uint32_t last = insert.attribHandles.back().ref;
    if (first == DRW::NoHandle || last == DRW::NoHandle)
      return false;
    if (first == last)
      return handle == first;
    return handle != DRW::NoHandle;
  }
  return std::binary_search(sortedExpected.cbegin(), sortedExpected.cend(),
                            handle);
}

bool isExpectedAttribute(
    const DRW_Insert &insert,
    const std::vector<std::uint32_t> &sortedExpected,
    const DRW_Attrib &attribute, DRW::Version version) {
  return attribute.parentHandle == insert.handle &&
         isExpectedAttribute(insert, sortedExpected, attribute.handle, version);
}

} // namespace drw_detail

bool dwgReader::stageActiveEntityFrame(
    DwgStagedFrame &frame, const DRW_DwgFramePublication &publication) {
  if (frame.lease.has_value() || frame.publication.has_value() ||
      m_activeEntityFrameLease == nullptr) {
    return reportDwgFrameTransitionFailure(
        DwgSourceFrameId{publication.m_handle});
  }

  DwgFrameMapLease &activeLease = *m_activeEntityFrameLease;
  if (!activeLease.isDetached() ||
      activeLease.origin != DwgFrameMapLease::Origin::ObjectMap ||
      activeLease.object.handle != activeLease.source.handle ||
      publication.m_handle != activeLease.object.handle) {
    return reportDwgFrameTransitionFailure(activeLease.source,
                                           activeLease.object.loc, true);
  }
  if (activeLease.hasCoverage) {
    const DwgSourceFrameId publicationSource{
        publication.m_handle, publication.m_sourceOffset,
        publication.m_sourceMapOrdinal, publication.m_sourceOffsetSpace};
    if (!publication.m_hasSourceLocation ||
        !(activeLease.source == publicationSource)) {
      return reportDwgFrameTransitionFailure(activeLease.source,
                                             activeLease.object.loc, true);
    }
  }
  if (!stageDetachedDwgSourceFrame(activeLease))
    return false;

  frame.lease.emplace(std::move(activeLease));
  if (!frame.lease->hasCoverage)
    return true;
  if (stageCurrentEntityFrame(frame, publication))
    return true;

  // Attaching the receipt is the only allocation after the source node has
  // been staged. Preserve recoverability when it fails.
  if (!restoreStagedFrame(frame))
    (void)abandonStagedFrame(frame);
  return false;
}

bool dwgReader::claimInvalidSeqEndTerminalizerMarker(std::uint32_t handle,
                                                     bool &inserted) noexcept {
  inserted = false;
  if (handle == DRW::NoHandle ||
      consumeTerminalizerFailurePointForTest(
          DwgTerminalizerFailurePoint::BeforeSeqEndMarker)) {
    return false;
  }
  try {
    inserted = m_invalidSeqEndHandles.insert(handle).second;
    return true;
  } catch (...) {
    return false;
  }
}

bool dwgReader::claimInvalidInsertOwnerTerminalizerMarker(
    std::uint32_t owner, DwgTerminalizerFailurePoint failurePoint,
    bool &inserted) noexcept {
  inserted = false;
  if (owner == DRW::NoHandle ||
      consumeTerminalizerFailurePointForTest(failurePoint)) {
    return false;
  }
  try {
    inserted = m_invalidInsertOwners.insert(owner).second;
    return true;
  } catch (...) {
    return false;
  }
}

void dwgReader::terminalizeInsertGroup(std::uint32_t handle,
                                       DwgInsertTerminalReason reason) {
  const auto pendingIt = m_pendingInsertStates.find(handle);
  if (pendingIt == m_pendingInsertStates.end())
    return;

  const auto coverageReason = [reason]() {
    switch (reason) {
    case DwgInsertTerminalReason::CallbackException:
      return DRW_DwgFrameCoverageReason::CallbackException;
    case DwgInsertTerminalReason::ReceiptFailure:
      return DRW_DwgFrameCoverageReason::ReceiptFailure;
    case DwgInsertTerminalReason::MalformedGroup:
    default:
      return DRW_DwgFrameCoverageReason::None;
    }
  }();
  const auto terminalizeFrame = [this, coverageReason](DwgStagedFrame &frame) {
    if (coverageReason != DRW_DwgFrameCoverageReason::None &&
        frame.lease.has_value() && frame.hasDetachedLease() &&
        frame.lease->hasCoverage) {
      const auto sourceIt =
          m_dwgSourceFrameIndexes.find(frame.lease->source.handle);
      if (sourceIt != m_dwgSourceFrameIndexes.end() &&
          sourceIt->second < m_dwgSourceFrameLedger.size() &&
          m_dwgSourceFrameLedger[sourceIt->second].m_disposition ==
              DRW_DwgFrameDisposition::Staged) {
        (void)markDwgFrameOutcome(frame.lease->source,
                                  DRW_DwgFrameDisposition::Failed,
                                  coverageReason);
      }
    }
    return abandonStagedFrame(frame);
  };

  PendingInsertState &pending = pendingIt->second;
  const std::uint32_t sequenceHandle = pending.entity.seqendH.ref;
  auto sequenceIt = m_stagedSeqEnds.find(sequenceHandle);
  const bool hasOwnedSequence =
      sequenceIt != m_stagedSeqEnds.end() && sequenceIt->second.owner == handle;
  bool insertedSequenceMarker = false;
  if (hasOwnedSequence && !claimInvalidSeqEndTerminalizerMarker(
                              sequenceHandle, insertedSequenceMarker)) {
    return;
  }
  bool insertedOwnerMarker = false;
  if (!claimInvalidInsertOwnerTerminalizerMarker(
          handle, DwgTerminalizerFailurePoint::BeforeInsertOwnerMarker,
          insertedOwnerMarker)) {
    if (insertedSequenceMarker)
      m_invalidSeqEndHandles.erase(sequenceHandle);
    return;
  }

  bool complete = true;
  for (StagedAttribState &attribute : pending.attributes)
    complete = terminalizeFrame(attribute.frame) && complete;

  if (hasOwnedSequence) {
    const bool sequenceComplete = terminalizeFrame(sequenceIt->second.frame);
    complete = sequenceComplete && complete;
    if (sequenceComplete)
      m_stagedSeqEnds.erase(sequenceIt);
  }

  complete = terminalizeFrame(pending.frame) && complete;
  if (!complete)
    return;
  eraseStagedAttributeIndex(handle, pending.attributes);
  releaseInsertExpectedAttributeCount(pending);
  ++m_entityParseFailures;
  m_pendingInsertStates.erase(pendingIt);
}

void dwgReader::abandonPendingInsertState(std::uint32_t handle) {
  terminalizeInsertGroup(handle, DwgInsertTerminalReason::MalformedGroup);
}

void dwgReader::terminalizeOrphanAttribOwner(std::uint32_t owner) {
  if (owner == DRW::NoHandle)
    return;

  const auto orphanIt = m_orphanAttribStates.find(owner);
  bool insertedOwnerMarker = false;
  if (!claimInvalidInsertOwnerTerminalizerMarker(
          owner, DwgTerminalizerFailurePoint::BeforeOrphanOwnerMarker,
          insertedOwnerMarker)) {
    return;
  }
  bool complete = true;
  if (orphanIt != m_orphanAttribStates.end()) {
    for (StagedAttribState &attribute : orphanIt->second.attributes)
      complete = abandonStagedFrame(attribute.frame) && complete;
  }
  if (!complete)
    return;
  if (orphanIt != m_orphanAttribStates.end()) {
    ++m_entityParseFailures;
    eraseStagedAttributeIndex(owner, orphanIt->second.attributes);
    m_orphanAttribStates.erase(orphanIt);
  }
}

void dwgReader::eraseStagedAttributeIndex(
    std::uint32_t owner,
    const std::vector<StagedAttribState> &attributes) noexcept {
  for (const StagedAttribState &attribute : attributes) {
    if (attribute.entity == nullptr)
      continue;
    const auto indexed =
        m_stagedAttributeIndex.find(attribute.entity->handle);
    if (indexed != m_stagedAttributeIndex.end() &&
        indexed->second.owner == owner) {
      m_stagedAttributeIndex.erase(indexed);
    }
  }
}

void dwgReader::releaseInsertExpectedAttributeCount(
    const PendingInsertState &pending) noexcept {
  const std::size_t count = pending.expectedAttributeHandles.size();
  if (count <= m_stagedInsertExpectedAttributeCount)
    m_stagedInsertExpectedAttributeCount -= count;
  else
    m_stagedInsertExpectedAttributeCount = 0u;
}

bool dwgReader::polylineOwnerMapBucketBytes(
    std::size_t &bytes) const noexcept {
  bytes = 0u;
  const auto addBucketArray = [&bytes](std::size_t bucketCount) {
    if (bucketCount > (std::numeric_limits<std::size_t>::max)() /
                          sizeof(void *)) {
      return false;
    }
    const std::size_t charge = bucketCount * sizeof(void *);
    if (charge > (std::numeric_limits<std::size_t>::max)() - bytes)
      return false;
    bytes += charge;
    return true;
  };
  // Model the full bucket-pointer arrays, including the implementation's
  // initial empty-map buckets. Allocator metadata and node allocations remain
  // outside this portable estimate.
  return addBucketArray(m_pendingPolylineStates.bucket_count()) &&
         addBucketArray(m_orphanPolylineVertexStates.bucket_count());
}

namespace {
// Both owner maps share the same retained-byte ledger and bucket accounting.
template <typename Map, typename BucketBytes>
bool reservePolylineOwnerMapForOneMore(
    Map &map, std::size_t &stagingBytes, bool &integrityViolation,
    std::size_t stagedAdditionalBytes, const BucketBytes &bucketBytes) noexcept {
  std::size_t bucketBytesBefore = 0u;
  if (!bucketBytes(bucketBytesBefore) ||
      bucketBytesBefore > stagingBytes ||
      !dwgReaderDetail::fitsByteBudget(
          stagingBytes, stagedAdditionalBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    return false;
  }
  const std::size_t availableBucketBytes =
      dwgSafety::MaxPolylineStagingBytes - stagingBytes -
      stagedAdditionalBytes;
  std::size_t addedBucketBytes = 0u;
  const bool reserved =
      dwgReaderDetail::reserveUnorderedMapForOneMoreWithinBudget(
          map,
          static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount),
          availableBucketBytes, availableBucketBytes, addedBucketBytes);
  if (addedBucketBytes <=
      (std::numeric_limits<std::size_t>::max)() - stagingBytes) {
    stagingBytes += addedBucketBytes;
  } else {
    stagingBytes = (std::numeric_limits<std::size_t>::max)();
    integrityViolation = true;
  }
  std::size_t bucketBytesAfter = 0u;
  if (!bucketBytes(bucketBytesAfter) ||
      bucketBytesAfter < bucketBytesBefore ||
      bucketBytesAfter - bucketBytesBefore != addedBucketBytes) {
    integrityViolation = true;
    return false;
  }
  if (!reserved || !dwgReaderDetail::fitsByteBudget(
                       stagingBytes, stagedAdditionalBytes,
                       dwgSafety::MaxPolylineStagingBytes)) {
    if (stagingBytes > dwgSafety::MaxPolylineStagingBytes)
      integrityViolation = true;
    return false;
  }
  return true;
}
} // namespace

bool dwgReader::reservePendingPolylineOwnerMapForOneMore(
    std::size_t stagedAdditionalBytes) noexcept {
  return reservePolylineOwnerMapForOneMore(
      m_pendingPolylineStates, m_polylineStagingBytes,
      m_dwgFrameCoverageIntegrityViolation, stagedAdditionalBytes,
      [this](std::size_t &bytes) noexcept { return polylineOwnerMapBucketBytes(bytes); });
}

bool dwgReader::reserveOrphanPolylineOwnerMapForOneMore(
    std::size_t stagedAdditionalBytes) noexcept {
  return reservePolylineOwnerMapForOneMore(
      m_orphanPolylineVertexStates, m_polylineStagingBytes,
      m_dwgFrameCoverageIntegrityViolation, stagedAdditionalBytes,
      [this](std::size_t &bytes) noexcept { return polylineOwnerMapBucketBytes(bytes); });
}

void dwgReader::releasePolylineStagingBytes(std::size_t &bytes) noexcept {
  if (bytes > m_polylineStagingBytes) {
    m_dwgFrameCoverageIntegrityViolation = true;
    bytes = 0u;
    return;
  }
  m_polylineStagingBytes -= bytes;
  bytes = 0u;
}

bool dwgReader::addPolylineDeclaredClaims(
    std::uint32_t owner,
    const std::vector<std::pair<std::uint32_t, std::size_t>> &declaredIndex)
    noexcept {
  std::size_t addedBytes = 0u;
  if (m_polylineDeclaredClaims.bytes() > m_polylineStagingBytes)
    return false;
  const std::size_t otherRetainedBytes =
      m_polylineStagingBytes - m_polylineDeclaredClaims.bytes();
  if (!m_polylineDeclaredClaims.addParent(
          owner, declaredIndex, otherRetainedBytes,
          dwgSafety::MaxPolylineStagingBytes, addedBytes)) {
    return false;
  }
  if (!dwgReaderDetail::fitsByteBudget(
          m_polylineStagingBytes, addedBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    std::size_t ignored = 0u;
    (void)m_polylineDeclaredClaims.removeParent(owner, declaredIndex, ignored);
    return false;
  }
  m_polylineStagingBytes += addedBytes;
  return true;
}

void dwgReader::removePolylineDeclaredClaims(
    std::uint32_t owner,
    const std::vector<std::pair<std::uint32_t, std::size_t>> &declaredIndex)
    noexcept {
  std::size_t releasedBytes = 0u;
  if (!m_polylineDeclaredClaims.removeParent(owner, declaredIndex,
                                              releasedBytes)) {
    return;
  }
  if (releasedBytes <= m_polylineStagingBytes)
    m_polylineStagingBytes -= releasedBytes;
}

bool dwgReader::addPolylineOrphanClaim(std::uint32_t owner,
                                      std::uint32_t child) noexcept {
  if (m_polylineOrphanClaims.bytes() > m_polylineStagingBytes)
    return false;
  const std::size_t otherRetainedBytes =
      m_polylineStagingBytes - m_polylineOrphanClaims.bytes();
  std::size_t addedBytes = 0u;
  if (!m_polylineOrphanClaims.addOwner(
          owner, child, otherRetainedBytes,
          dwgSafety::MaxPolylineStagingBytes, addedBytes)) {
    return false;
  }
  if (!dwgReaderDetail::fitsByteBudget(
          m_polylineStagingBytes, addedBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    std::size_t ignored = 0u;
    (void)m_polylineOrphanClaims.removeOwner(owner, child, ignored);
    return false;
  }
  m_polylineStagingBytes += addedBytes;
  return true;
}

void dwgReader::removePolylineOrphanClaims(
    std::uint32_t owner,
    const std::set<std::uint32_t> &children) noexcept {
  for (const std::uint32_t child : children) {
    std::size_t releasedBytes = 0u;
    if (!m_polylineOrphanClaims.removeOwner(owner, child, releasedBytes)) {
      m_dwgFrameCoverageIntegrityViolation = true;
      continue;
    }
    if (releasedBytes > m_polylineStagingBytes) {
      m_dwgFrameCoverageIntegrityViolation = true;
      m_polylineStagingBytes = 0u;
    } else {
      m_polylineStagingBytes -= releasedBytes;
    }
  }
}

void dwgReader::terminalizePendingPolylineState(
    std::uint32_t handle, DwgInsertTerminalReason reason) {
  const auto pendingIt = m_pendingPolylineStates.find(handle);
  if (pendingIt == m_pendingPolylineStates.end())
    return;

  bool markedInvalid = false;
  try {
    markedInvalid = m_invalidPolylineOwners.insert(handle).second;
  } catch (...) {
    return;
  }
  if (!markedInvalid)
    return;

  const auto coverageReason = [reason]() {
    switch (reason) {
    case DwgInsertTerminalReason::CallbackException:
      return DRW_DwgFrameCoverageReason::CallbackException;
    case DwgInsertTerminalReason::ReceiptFailure:
      return DRW_DwgFrameCoverageReason::ReceiptFailure;
    case DwgInsertTerminalReason::MalformedGroup:
    default:
      return DRW_DwgFrameCoverageReason::None;
    }
  }();
  const auto terminalizeFrame = [this, coverageReason](DwgStagedFrame &frame) {
    if (frame.lease.has_value() && frame.lease->hasCoverage &&
        coverageReason != DRW_DwgFrameCoverageReason::None) {
      (void)markDwgFrameOutcome(
          frame.lease->source, DRW_DwgFrameDisposition::Failed, coverageReason);
    }
    return abandonStagedFrame(frame);
  };

  const auto orphanIt = m_orphanPolylineVertexStates.find(handle);
  bool complete = true;
  for (StagedVertexState &vertex : pendingIt->second.vertices)
    complete = terminalizeFrame(vertex.frame) && complete;
  if (orphanIt != m_orphanPolylineVertexStates.end()) {
    for (StagedVertexState &vertex : orphanIt->second.vertices)
      complete = terminalizeFrame(vertex.frame) && complete;
  }
  const auto sequenceIt = std::find_if(
      m_stagedSeqEnds.begin(), m_stagedSeqEnds.end(),
      [handle](const auto &item) { return item.second.owner == handle; });
  if (sequenceIt != m_stagedSeqEnds.end()) {
    const bool sequenceComplete = terminalizeFrame(sequenceIt->second.frame);
    complete = sequenceComplete && complete;
    if (sequenceComplete)
      m_stagedSeqEnds.erase(sequenceIt);
  }
  complete = terminalizeFrame(pendingIt->second.frame) && complete;
  if (!complete)
    return;
  ++m_entityParseFailures;
  removePolylineDeclaredClaims(handle, pendingIt->second.declaredChildIndex);
  releasePolylineStagingBytes(pendingIt->second.retainedBytes);
  m_pendingPolylineStates.erase(pendingIt);
  if (orphanIt != m_orphanPolylineVertexStates.end()) {
    removePolylineOrphanClaims(handle, orphanIt->second.childHandles);
    releasePolylineStagingBytes(orphanIt->second.retainedBytes);
    m_orphanPolylineVertexStates.erase(orphanIt);
  }
}

void dwgReader::terminalizeOrphanPolylineVertexOwner(std::uint32_t owner) {
  const auto orphanIt = m_orphanPolylineVertexStates.find(owner);
  if (orphanIt == m_orphanPolylineVertexStates.end())
    return;
  try {
    if (!m_invalidPolylineOwners.insert(owner).second)
      return;
  } catch (...) {
    return;
  }
  bool complete = true;
  for (StagedVertexState &vertex : orphanIt->second.vertices)
    complete = abandonStagedFrame(vertex.frame) && complete;
  if (!complete)
    return;
  ++m_entityParseFailures;
  removePolylineOrphanClaims(owner, orphanIt->second.childHandles);
  releasePolylineStagingBytes(orphanIt->second.retainedBytes);
  m_orphanPolylineVertexStates.erase(orphanIt);
}

dwgReader::DwgMappedEntityOutcome
dwgReader::stagePendingInsert(DRW_Insert &&insert,
                              const DRW_DwgFramePublication &publication,
                              DRW_Interface &intfa,
                              std::shared_ptr<LegacyTableDelivery> table,
                              bool deferCommit) {
  if (insert.handle == DRW::NoHandle || !insert.attlist.empty() ||
      m_invalidInsertOwners.find(insert.handle) !=
          m_invalidInsertOwners.end() ||
      m_pendingInsertStates.find(insert.handle) !=
          m_pendingInsertStates.end()) {
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{insert.handle});
    return DwgMappedEntityOutcome::Rejected;
  }

  const auto rejectParent = [this, &insert]() {
    if (m_orphanAttribStates.find(insert.handle) != m_orphanAttribStates.end())
      terminalizeOrphanAttribOwner(insert.handle);
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{insert.handle});
    return DwgMappedEntityOutcome::Rejected;
  };

  if (insert.attribHandles.size() > dwgSafety::MaxOwnedObjectCount) {
    return rejectParent();
  }

  std::vector<std::uint32_t> expectedAttributeHandles;
  const bool legacyEndpointList =
      version < DRW::AC1018 && insert.attribHandles.size() == 2u;
  const std::size_t expectedAttributeCount =
      legacyEndpointList ? 0u : insert.attribHandles.size();
  if (m_stagedInsertExpectedAttributeCount >
          dwgSafety::MaxDwgReadObjectCount ||
      expectedAttributeCount >
          dwgSafety::MaxDwgReadObjectCount -
              m_stagedInsertExpectedAttributeCount) {
    return rejectParent();
  }
  if (!legacyEndpointList) {
    try {
      expectedAttributeHandles.reserve(insert.attribHandles.size());
      for (const dwgHandle &expected : insert.attribHandles) {
        if (expected.ref == DRW::NoHandle) {
          return rejectParent();
        }
        expectedAttributeHandles.push_back(expected.ref);
      }
      std::sort(expectedAttributeHandles.begin(),
                expectedAttributeHandles.end());
    } catch (...) {
      return rejectParent();
    }
    if (std::adjacent_find(expectedAttributeHandles.cbegin(),
                           expectedAttributeHandles.cend()) !=
            expectedAttributeHandles.cend() ||
        expectedAttributeHandles.capacity() >
            dwgSafety::MaxDwgReadObjectCount) {
      return rejectParent();
    }
  }

  const auto orphanIt = m_orphanAttribStates.find(insert.handle);
  if (orphanIt != m_orphanAttribStates.end()) {
    if (orphanIt->second.attributes.size() >
        dwgSafety::MaxDwgReadObjectCount) {
      terminalizeOrphanAttribOwner(insert.handle);
      return DwgMappedEntityOutcome::Rejected;
    }
    for (std::size_t index = 0u;
         index < orphanIt->second.attributes.size(); ++index) {
      const StagedAttribState &attribute =
          orphanIt->second.attributes[index];
      const auto indexed = attribute.entity == nullptr
                               ? m_stagedAttributeIndex.end()
                               : m_stagedAttributeIndex.find(
                                     attribute.entity->handle);
      if (attribute.entity == nullptr ||
          !isExpectedAttribute(insert, expectedAttributeHandles,
                               *attribute.entity, version) ||
          indexed == m_stagedAttributeIndex.end() ||
          indexed->second.owner != insert.handle ||
          indexed->second.index != index) {
        terminalizeOrphanAttribOwner(insert.handle);
        (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{insert.handle});
        return DwgMappedEntityOutcome::Rejected;
      }
    }
  }

  PendingInsertState pending;
  pending.entity = std::move(insert);
  pending.table = std::move(table);
  pending.deferCommit = deferCommit;
  pending.expectedAttributeHandles = std::move(expectedAttributeHandles);
  const std::uint32_t insertHandle = pending.entity.handle;
  const std::size_t adoptedAttributeCount =
      orphanIt == m_orphanAttribStates.end()
          ? 0u
          : orphanIt->second.attributes.size();
  try {
    if (!dwgReaderDetail::reserveUnorderedMapForOneMore(
            m_pendingInsertStates, dwgSafety::MaxDwgReadObjectCount)) {
      terminalizeOrphanAttribOwner(insertHandle);
      return DwgMappedEntityOutcome::Rejected;
    }
    pending.entity.attlist.reserve(adoptedAttributeCount);
    pending.attributes.reserve(adoptedAttributeCount);
  } catch (...) {
    terminalizeOrphanAttribOwner(insertHandle);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (!stageActiveEntityFrame(pending.frame, publication)) {
    terminalizeOrphanAttribOwner(insertHandle);
    return DwgMappedEntityOutcome::Rejected;
  }

  auto inserted = m_pendingInsertStates.end();
  try {
    const auto result = m_pendingInsertStates.emplace(pending.entity.handle,
                                                      std::move(pending));
    if (!result.second) {
      (void)restoreStagedFrame(pending.frame);
      terminalizeOrphanAttribOwner(insertHandle);
      (void)reportDwgFrameTransitionFailure(
          DwgSourceFrameId{publication.m_handle});
      return DwgMappedEntityOutcome::Rejected;
    }
    inserted = result.first;
  } catch (...) {
    (void)restoreStagedFrame(pending.frame);
    terminalizeOrphanAttribOwner(insertHandle);
    return DwgMappedEntityOutcome::Rejected;
  }
  m_stagedInsertExpectedAttributeCount +=
      inserted->second.expectedAttributeHandles.size();

  if (orphanIt != m_orphanAttribStates.end()) {
    auto adoptedIt = m_orphanAttribStates.find(inserted->first);
    if (adoptedIt == m_orphanAttribStates.end()) {
      abandonPendingInsertState(inserted->first);
      return DwgMappedEntityOutcome::Rejected;
    }
    PendingInsertState &staged = inserted->second;
    for (StagedAttribState &attribute : adoptedIt->second.attributes) {
      staged.entity.attlist.push_back(attribute.entity);
      staged.attributes.push_back(std::move(attribute));
    }
    m_orphanAttribStates.erase(adoptedIt);
  }
  return tryCommitPendingInsert(inserted->first, intfa);
}

// Check ownership before staging a declared child. A child that names a
// different compound must never become an orphan in that compound's state.
bool dwgReader::validateMappedCompoundChildOwner(
    dwgBuffer *dbuf, const objHandle &object, std::int16_t type,
    std::uint32_t owner) {
  if (dbuf == nullptr || owner == DRW::NoHandle)
    return false;
  try {
    dwgBuffer cursor = dbuf->forkIndependent();
    DwgObjectFrame frame;
    if (!frame.readAt(cursor, version, object.loc))
      return false;
    auto &body = frame.body();
    dwgBuffer input(body.data(), body.size(), &decoder);
    if (input.getObjType(version) != type || !input.isGood())
      return false;
    input.resetPosition();
    const auto matches = [&](DRW_Entity &child, bool parsed) {
      return parsed && input.isGood() && child.handle == object.handle &&
             child.parentHandle == owner;
    };
    switch (type) {
    case dwgType::ATTRIB: {
      DRW_Attrib child;
      return matches(child, child.parseDwg(version, &input, frame.bodyBitSize()));
    }
    case dwgType::SEQEND: {
      DRW_SeqEnd child;
      return matches(child, child.parseDwg(version, &input, frame.bodyBitSize()));
    }
    case dwgType::VERTEX_2D:
    case dwgType::VERTEX_3D:
    case dwgType::VERTEX_MESH:
    case dwgType::VERTEX_PFACE:
    case dwgType::VERTEX_PFACE_FACE: {
      DRW_Vertex child;
      return matches(child, child.parseDwg(version, &input, frame.bodyBitSize(), 0.0));
    }
    default:
      return false;
    }
  } catch (...) {
    return false;
  }
}

bool dwgReader::stageDeclaredCompoundChild(
    dwgBuffer *dbuf, std::uint32_t handle, DRW_Interface &intfa,
    DwgIntegrityAddressSpace offsetSpace) {
  const auto sourceIt = ObjectMap.find(handle);
  if (sourceIt == ObjectMap.end())
    return true;
  DwgFrameClassification classification;
  if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification))
    return false;
  DwgFrameMapLease lease;
  if (!detachDwgSourceFrame(ObjectMap, sourceIt, lease))
    return false;
  lease.classification.emplace(std::move(classification));

  DwgFrameMapLease *const previousLease = m_activeEntityFrameLease;
  m_activeEntityFrameLease = nullptr;
  bool frameFailure = false;
  bool read = false;
  try {
    read = readMappedDwgEntity(dbuf, lease, intfa, &frameFailure, offsetSpace);
  } catch (...) {
    frameFailure = true;
  }
  m_activeEntityFrameLease = previousLease;
  if (read && !frameFailure)
    return true;
  if (lease.isDetached())
    (void)restoreDwgSourceFrame(lease);
  return false;
}

dwgReader::DwgMappedEntityOutcome dwgReader::stageMappedInsertAggregate(
    DRW_Insert &&insert, const DRW_DwgFramePublication &publication,
    dwgBuffer *dbuf, DRW_Interface &intfa,
    DwgIntegrityAddressSpace offsetSpace) {
  if (version < DRW::AC1018 || dbuf == nullptr ||
      m_activeEntityFrameLease == nullptr ||
      !m_activeEntityFrameLease->isDetached() ||
      m_activeEntityFrameLease->object.handle != insert.handle) {
    return DwgMappedEntityOutcome::Rejected;
  }

  const std::uint32_t insertHandle = insert.handle;
  std::vector<std::uint32_t> discoveredHandles;
  using InsertChildren = std::pair<std::uint32_t, std::unordered_set<std::uint32_t>>;
  std::unordered_map<std::uint32_t, InsertChildren> otherInsertChildren;
  // A malformed INSERT may reference a child also declared by its real
  // owner. Leave that frame available for the owning INSERT's later walk.
  const auto declaredByOtherInsert = [this, dbuf, insertHandle, &otherInsertChildren](std::uint32_t handle) {
    try {
      const auto childIt = ObjectMap.find(handle);
      dwgBuffer source = dbuf->forkIndependent();
      DwgObjectFrame childFrame;
      if (childIt == ObjectMap.end() ||
          !childFrame.readAt(source, version, childIt->second.loc))
        return false;
      auto &childBody = childFrame.body();
      dwgBuffer childInput(childBody.data(), childBody.size(), &decoder);
      const auto type = childInput.getObjType(version);
      childInput.resetPosition();
      DRW_Entity *child = nullptr;
      DRW_Attrib attribute;
      DRW_SeqEnd sequence;
      if (type == dwgType::ATTRIB)
        child = &attribute;
      else if (type == dwgType::SEQEND)
        child = &sequence;
      if (child == nullptr || !child->parseDwg(version, &childInput, childFrame.bodyBitSize()) ||
          !childInput.isGood() || child->handle != handle ||
          child->parentHandle == DRW::NoHandle || child->parentHandle == insertHandle)
        return false;
      auto cached = otherInsertChildren.find(child->parentHandle);
      if (cached == otherInsertChildren.end()) {
        const auto ownerIt = ObjectMap.find(child->parentHandle);
        DwgObjectFrame ownerFrame;
        if (ownerIt == ObjectMap.end() ||
            !ownerFrame.readAt(source, version, ownerIt->second.loc))
          return false;
        auto &ownerBody = ownerFrame.body();
        dwgBuffer ownerInput(ownerBody.data(), ownerBody.size(), &decoder);
        const auto ownerType = ownerInput.getObjType(version);
        if (ownerType != dwgType::INSERT && ownerType != dwgType::MINSERT)
          return false;
        ownerInput.resetPosition();
        DRW_Insert owner;
        if (!owner.parseDwg(version, &ownerInput, ownerFrame.bodyBitSize()) ||
            !ownerInput.isGood() || owner.handle != child->parentHandle)
          return false;
        InsertChildren children{owner.seqendH.ref, {}};
        children.second.reserve(owner.attribHandles.size());
        for (const dwgHandle &ref : owner.attribHandles)
          children.second.insert(ref.ref);
        cached = otherInsertChildren.emplace(child->parentHandle, std::move(children)).first;
      }
      if (type == dwgType::SEQEND)
        return cached->second.first == handle;
      return cached->second.second.count(handle) != 0u;
    } catch (...) {
      return false;
    }
  };
  const auto reject = [this, insertHandle, &discoveredHandles, &declaredByOtherInsert]() {
    terminalizeInsertGroup(insertHandle,
                           DwgInsertTerminalReason::MalformedGroup);
    for (const std::uint32_t handle : discoveredHandles)
      if (!declaredByOtherInsert(handle))
        (void)quarantineMappedDwgSourceFrame(handle);
    return DwgMappedEntityOutcome::Rejected;
  };

  try {
    discoveredHandles.reserve(insert.attribHandles.size() + 1u);
    std::vector<std::uint32_t> declaredAttributeHandles;
    declaredAttributeHandles.reserve(insert.attribHandles.size());
    bool validChildren = true;
    std::unordered_set<std::uint32_t> declaredAttributes;
    declaredAttributes.reserve(insert.attribHandles.size());
    // A declared frame may already have been staged by a child-first walk.
    // Check the whole list before ownership validation so a foreign sibling
    // cannot hide a structurally missing frame.
    bool missingChild = false;
    for (const dwgHandle &declared : insert.attribHandles) {
      const std::uint32_t handle = declared.ref;
      if (handle == DRW::NoHandle)
        continue;
      if (ObjectMap.find(handle) != ObjectMap.end())
        discoveredHandles.push_back(handle);
      else if (m_stagedAttributeIndex.find(handle) == m_stagedAttributeIndex.end()) {
        if (m_consumedCompoundChildHandles.count(handle) != 0u)
          validChildren = false;
        else
          missingChild = true;
      }
    }
    const std::uint32_t sequenceHandle = insert.seqendH.ref;
    if (sequenceHandle != DRW::NoHandle) {
      if (ObjectMap.find(sequenceHandle) != ObjectMap.end())
        discoveredHandles.push_back(sequenceHandle);
      else if (m_stagedSeqEnds.find(sequenceHandle) == m_stagedSeqEnds.end()) {
        if (m_consumedSeqEndHandles.count(sequenceHandle) != 0u)
          validChildren = false;
        else
          missingChild = true;
      }
    }
    if (missingChild) {
      (void)reject();
      return DwgMappedEntityOutcome::StructuralFailure;
    }
    for (const dwgHandle &declared : insert.attribHandles) {
      const std::uint32_t handle = declared.ref;
      if (handle == DRW::NoHandle ||
          !declaredAttributes.insert(handle).second) {
        return reject();
      }
      declaredAttributeHandles.push_back(handle);

      const auto sourceIt = ObjectMap.find(handle);
      if (sourceIt == ObjectMap.end())
        continue;
      DwgFrameClassification classification;
      if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification) ||
          classification.route != DwgFrameClassification::Route::Entity ||
          classification.resolvedType != dwgType::ATTRIB) {
        return reject();
      }
      if (!validateMappedCompoundChildOwner(dbuf, sourceIt->second,
                                           classification.resolvedType, insertHandle))
        validChildren = false;
    }

    if (sequenceHandle != DRW::NoHandle) {
      if (declaredAttributes.find(sequenceHandle) != declaredAttributes.end()) {
        return reject();
      }
      const auto sourceIt = ObjectMap.find(sequenceHandle);
      if (sourceIt != ObjectMap.end()) {
        DwgFrameClassification classification;
        if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification) ||
            classification.route != DwgFrameClassification::Route::Entity ||
            classification.resolvedType != dwgType::SEQEND) {
          return reject();
        }
        if (!validateMappedCompoundChildOwner(dbuf, sourceIt->second,
                                             classification.resolvedType, insertHandle))
          validChildren = false;
      }
    }

    if (!validChildren)
      return reject();

    const DwgMappedEntityOutcome parentOutcome =
        stagePendingInsert(std::move(insert), publication, intfa);
    if (parentOutcome == DwgMappedEntityOutcome::Rejected)
      return reject();
    if (parentOutcome == DwgMappedEntityOutcome::CommittedCompound) {
      // A declared child frame still in ObjectMap would duplicate an
      // already committed child-first sequence.
      return discoveredHandles.empty() ? parentOutcome : reject();
    }

    // The INSERT handle list defines ATTRIB order. The set above is only
    // for duplicate detection; iterating it would reorder the callback.
    for (const std::uint32_t declared : declaredAttributeHandles) {
      if (!stageDeclaredCompoundChild(dbuf, declared, intfa, offsetSpace))
        return reject();
    }
    if (sequenceHandle != DRW::NoHandle &&
        !stageDeclaredCompoundChild(dbuf, sequenceHandle, intfa, offsetSpace)) {
      return reject();
    }

    // Staging the declared SEQEND may commit and remove the complete
    // group. A second commit probe would report it as merely unstaged.
    if (m_pendingInsertStates.find(insertHandle) ==
        m_pendingInsertStates.end()) {
      return DwgMappedEntityOutcome::CommittedCompound;
    }
    const DwgMappedEntityOutcome outcome =
        tryCommitPendingInsert(insertHandle, intfa);
    return outcome == DwgMappedEntityOutcome::StagedCompound ? reject()
                                                             : outcome;
  } catch (...) {
    return reject();
  }
}

void dwgReader::quarantineOwnedLegacyCompoundChildren(
    dwgBuffer &source, std::uint32_t owner,
    const std::vector<std::uint32_t> &handles, bool insertAttributes) {
  // A corrupt child reference can point at an unrelated entity. Quarantine
  // only frames whose decoded type and owner prove membership in this group.
  if (owner == DRW::NoHandle)
    return;
  for (const std::uint32_t handle : handles) {
    const auto found = ObjectMap.find(handle);
    DwgSourceFrameLease borrowed;
    DwgObjectFrame frame;
    if (found == ObjectMap.end() ||
        !borrowDwgSourceFrame(ObjectMap, found, borrowed) ||
        borrowed.object.handle != handle ||
        !frame.readAt(source, version, borrowed.object.loc))
      continue;
    auto &body = frame.body();
    dwgBuffer input(body.data(), body.size(), &decoder);
    const std::int16_t type = input.getObjType(version);
    if (!input.isGood())
      continue;
    input.resetPosition();
    const auto owned = [handle, owner, &input, &frame, this](auto &entity) {
      return entity.parseDwg(version, &input, frame.bodyBitSize()) &&
             input.isGood() && entity.handle == handle &&
             entity.parentHandle == owner;
    };
    bool matches = false;
    if (type == dwgType::SEQEND) {
      DRW_SeqEnd entity;
      matches = owned(entity);
    } else if (insertAttributes && type == dwgType::ATTRIB) {
      DRW_Attrib entity;
      matches = owned(entity);
    } else if (!insertAttributes &&
               (type == dwgType::VERTEX_2D || type == dwgType::VERTEX_3D ||
                type == dwgType::VERTEX_MESH || type == dwgType::VERTEX_PFACE ||
                type == dwgType::VERTEX_PFACE_FACE)) {
      DRW_Vertex entity;
      matches = entity.parseDwg(version, &input, frame.bodyBitSize(), 0.0) &&
                input.isGood() && entity.handle == handle &&
                entity.parentHandle == owner;
    }
    if (matches)
      (void)quarantineMappedDwgSourceFrame(handle);
  }
}

dwgReader::DwgMappedEntityOutcome dwgReader::stageLegacyInsertAggregate(
    DRW_Insert &&insert, const DRW_DwgFramePublication &publication,
    dwgBuffer *dbuf, DRW_Interface &intfa,
    DwgIntegrityAddressSpace offsetSpace,
    std::shared_ptr<LegacyTableDelivery> table) {
  if (version >= DRW::AC1018 || dbuf == nullptr ||
      m_activeEntityFrameLease == nullptr ||
      !m_activeEntityFrameLease->isDetached() ||
      m_activeEntityFrameLease->object.handle != insert.handle) {
    return DwgMappedEntityOutcome::Rejected;
  }

  // R13-R2000 stores only the first and last ATTRIB handles. Those children
  // are outside the BLOCK_RECORD's normal next-entity chain, so follow their
  // own explicit (or implicit +1) chain before staging the parent.
  if (insert.attribHandles.empty())
    return stagePendingInsert(std::move(insert), publication, intfa, table);
  if (insert.attribHandles.size() != 2u ||
      insert.seqendH.ref == DRW::NoHandle) {
    return DwgMappedEntityOutcome::Rejected;
  }

  struct ParsedAttrib {
    objHandle object;
    std::shared_ptr<DRW_Attrib> entity;
    DRW_DwgFramePublication publication;
  };

  const std::uint32_t insertHandle = insert.handle;
  const std::uint32_t firstHandle = insert.attribHandles.front().ref;
  const std::uint32_t lastHandle = insert.attribHandles.back().ref;
  const std::uint32_t sequenceHandle = insert.seqendH.ref;
  const bool emptyAttributeRange = firstHandle == DRW::NoHandle &&
                                   lastHandle == DRW::NoHandle;
  if ((firstHandle == DRW::NoHandle) != (lastHandle == DRW::NoHandle))
    return DwgMappedEntityOutcome::Rejected;
  std::vector<ParsedAttrib> attributes;
  std::vector<std::uint32_t> discoveredHandles;
  std::unordered_set<std::uint32_t> visitedHandles;
  const auto quarantineDiscovered = [this, dbuf, insertHandle, &discoveredHandles]() {
    quarantineOwnedLegacyCompoundChildren(*dbuf, insertHandle, discoveredHandles,
                                           true);
  };
  const bool haveNextLinks = insert.haveNextLinks != 0;
  const auto reject = [this, insertHandle, sequenceHandle, haveNextLinks, dbuf,
                       &quarantineDiscovered]() {
    // An implicit legacy chain resumes after its owned SEQEND even if an
    // attribute failed. A foreign or malformed frame cannot set the boundary.
    const auto sequenceIt = ObjectMap.find(sequenceHandle);
    if (haveNextLinks && sequenceHandle > insertHandle &&
        sequenceHandle != std::numeric_limits<std::uint32_t>::max() &&
        sequenceIt != ObjectMap.end()) {
      DwgSourceFrameLease borrowed;
      DwgObjectFrame frame;
      if (borrowDwgSourceFrame(ObjectMap, sequenceIt, borrowed) &&
          frame.readAt(*dbuf, version, borrowed.object.loc)) {
        auto &body = frame.body();
        dwgBuffer input(body.data(), body.size(), &decoder);
        DRW_SeqEnd sequence;
        if (input.getObjType(version) == dwgType::SEQEND && input.isGood()) {
          input.resetPosition();
          if (sequence.parseDwg(version, &input, frame.bodyBitSize()) &&
              input.isGood() && sequence.handle == sequenceHandle &&
              sequence.parentHandle == insertHandle) {
            nextEntLink = sequenceHandle + 1u;
            nextEntLinkImplicit = true;
          }
        }
      }
    }
    terminalizeInsertGroup(insertHandle, DwgInsertTerminalReason::MalformedGroup);
    terminalizeOrphanAttribOwner(insertHandle);
    quarantineDiscovered();
    return DwgMappedEntityOutcome::Rejected;
  };

  try {
    std::uint32_t nextHandle = firstHandle;
    bool reachedLast = emptyAttributeRange;
    while (nextHandle != DRW::NoHandle) {
      if (!visitedHandles.insert(nextHandle).second)
        return reject();
      const auto indexed = m_stagedAttributeIndex.find(nextHandle);
      if (indexed != m_stagedAttributeIndex.end()) {
        const auto orphans = m_orphanAttribStates.find(insertHandle);
        if (indexed->second.owner != insertHandle ||
            orphans == m_orphanAttribStates.end() ||
            indexed->second.index >= orphans->second.attributes.size())
          return reject();
        const auto &attribute = orphans->second.attributes[indexed->second.index];
        if (!attribute.entity || attribute.entity->handle != nextHandle ||
            attribute.entity->parentHandle != insertHandle ||
            !validateStagedFrame(attribute.frame))
          return reject();
        if (nextHandle == lastHandle) {
          reachedLast = true;
          break;
        }
        nextHandle = attribute.entity->nextEntLink;
        continue;
      }
      discoveredHandles.push_back(nextHandle);

      const auto sourceIt = ObjectMap.find(nextHandle);
      if (sourceIt == ObjectMap.end())
        return reject();
      DwgSourceFrameLease borrowed;
      if (!borrowDwgSourceFrame(ObjectMap, sourceIt, borrowed) ||
          borrowed.object.handle != nextHandle) {
        return reject();
      }

      DwgObjectFrame frame;
      if (!frame.readAt(*dbuf, version, borrowed.object.loc)) {
        recordObjectFrameFailure(borrowed.object, offsetSpace);
        return reject();
      }
      std::vector<std::uint8_t> &body = frame.body();
      dwgBuffer buffer(body.data(), body.size(), &decoder);
      if (buffer.getObjType(version) != dwgType::ATTRIB || !buffer.isGood())
        return reject();
      buffer.resetPosition();

      auto attribute = std::make_shared<DRW_Attrib>();
      if (!attribute->parseDwg(version, &buffer, frame.bodyBitSize()) ||
          !buffer.isGood() || attribute->handle != nextHandle) {
        if (attribute->handle != nextHandle)
          parsedEntityHandleMismatch = true;
        return reject();
      }
      if (attribute->parentHandle != insertHandle) {
        parsedEntityOwnerMismatch = true;
        return reject();
      }
      parseAttribs(attribute.get());

      ParsedAttrib parsed;
      parsed.object = borrowed.object;
      parsed.entity = std::move(attribute);
      parsed.publication = makeTypedEntityFramePublication(
          version, borrowed.object, dwgType::ATTRIB, *parsed.entity);
      attributes.push_back(std::move(parsed));

      if (nextHandle == lastHandle) {
        reachedLast = true;
        break;
      }
      nextHandle = attributes.back().entity->nextEntLink;
    }
    if (!reachedLast)
      return reject();
    const auto orphans = m_orphanAttribStates.find(insertHandle);
    if (orphans != m_orphanAttribStates.end()) {
      for (const StagedAttribState &attribute : orphans->second.attributes) {
        if (!attribute.entity ||
            visitedHandles.find(attribute.entity->handle) == visitedHandles.end())
          return reject();
      }
    }

    // A SEQEND can be staged before its owner. Hold the commit until every
    // discovered ATTRIB has been staged, including children later in the map.
    const auto preStagedSequenceIt = m_stagedSeqEnds.find(sequenceHandle);
    const bool preStagedSequence = preStagedSequenceIt != m_stagedSeqEnds.end();
    DwgSourceFrameLease borrowedSequence;
    DRW_DwgFramePublication sequencePublication;
    if (preStagedSequence) {
      if (preStagedSequenceIt->second.owner != insertHandle ||
          !validateStagedFrame(preStagedSequenceIt->second.frame))
        return reject();
    } else {
      discoveredHandles.push_back(sequenceHandle);
      const auto sequenceIt = ObjectMap.find(sequenceHandle);
      if (sequenceIt == ObjectMap.end())
        return reject();
      if (!borrowDwgSourceFrame(ObjectMap, sequenceIt, borrowedSequence) ||
          borrowedSequence.object.handle != sequenceHandle)
        return reject();
      DwgObjectFrame sequenceFrame;
      if (!sequenceFrame.readAt(*dbuf, version, borrowedSequence.object.loc)) {
        recordObjectFrameFailure(borrowedSequence.object, offsetSpace);
        return reject();
      }
      std::vector<std::uint8_t> &sequenceBody = sequenceFrame.body();
      dwgBuffer sequenceBuffer(sequenceBody.data(), sequenceBody.size(), &decoder);
      if (sequenceBuffer.getObjType(version) != dwgType::SEQEND ||
          !sequenceBuffer.isGood())
        return reject();
      sequenceBuffer.resetPosition();
      DRW_SeqEnd sequenceEnd;
      if (!sequenceEnd.parseDwg(version, &sequenceBuffer,
                                sequenceFrame.bodyBitSize()) ||
          !sequenceBuffer.isGood() || sequenceEnd.handle != sequenceHandle) {
        if (sequenceEnd.handle != sequenceHandle)
          parsedEntityHandleMismatch = true;
        return reject();
      }
      if (sequenceEnd.parentHandle != insertHandle) {
        parsedEntityOwnerMismatch = true;
        return reject();
      }
      sequencePublication = makeTypedEntityFramePublication(
          version, borrowedSequence.object, dwgType::SEQEND, sequenceEnd);
    }

    const DwgMappedEntityOutcome parentOutcome =
        stagePendingInsert(std::move(insert), publication, intfa, table,
                           preStagedSequence);
    if (parentOutcome != DwgMappedEntityOutcome::StagedCompound)
      return reject();

    const auto stageWithLease = [this](DwgFrameMapLease &lease,
                                       const auto &operation) {
      DwgFrameMapLease *const previousLease = m_activeEntityFrameLease;
      m_activeEntityFrameLease = &lease;
      DwgMappedEntityOutcome outcome = DwgMappedEntityOutcome::Rejected;
      try {
        outcome = operation();
      } catch (...) {
        outcome = DwgMappedEntityOutcome::Rejected;
      }
      m_activeEntityFrameLease = previousLease;
      return outcome;
    };
    const auto restoreUnstagedLease = [this](DwgFrameMapLease &lease) {
      if (lease.isDetached())
        (void)restoreDwgSourceFrame(lease);
    };

    for (ParsedAttrib &attribute : attributes) {
      const auto sourceIt = ObjectMap.find(attribute.object.handle);
      if (sourceIt == ObjectMap.end() ||
          !(sourceFrameId(sourceIt->second) == sourceFrameId(attribute.object))) {
        return reject();
      }
      DwgFrameMapLease lease;
      if (!detachDwgSourceFrame(ObjectMap, sourceIt, lease))
        return reject();
      const DwgMappedEntityOutcome outcome =
          stageWithLease(lease, [this, &attribute, &intfa]() {
            return stagePendingAttribute(std::move(attribute.entity),
                                         attribute.publication, intfa);
          });
      if (outcome == DwgMappedEntityOutcome::Rejected) {
        restoreUnstagedLease(lease);
        return reject();
      }
    }

    if (preStagedSequence) {
      const auto pending = m_pendingInsertStates.find(insertHandle);
      if (pending == m_pendingInsertStates.end())
        return reject();
      pending->second.deferCommit = false;
      const DwgMappedEntityOutcome outcome = tryCommitPendingInsert(insertHandle, intfa);
      return outcome == DwgMappedEntityOutcome::CommittedCompound ? outcome : reject();
    }

    const auto stagedSequenceIt = ObjectMap.find(sequenceHandle);
    if (stagedSequenceIt == ObjectMap.end() ||
        !(sourceFrameId(stagedSequenceIt->second) ==
          sourceFrameId(borrowedSequence.object))) {
      return reject();
    }
    DwgFrameMapLease sequenceLease;
    if (!detachDwgSourceFrame(ObjectMap, stagedSequenceIt, sequenceLease))
      return reject();
    const DwgMappedEntityOutcome outcome =
        stageWithLease(sequenceLease,
                       [this, sequenceHandle, insertHandle,
                        &sequencePublication, &intfa]() {
                         return stagePendingSeqEnd(
                             sequenceHandle, insertHandle,
                             sequencePublication, intfa);
                       });
    if (outcome != DwgMappedEntityOutcome::CommittedCompound) {
      restoreUnstagedLease(sequenceLease);
      return reject();
    }
    return outcome;
  } catch (...) {
    return reject();
  }
}

dwgReader::DwgMappedEntityOutcome dwgReader::stageMappedPolylineAggregate(
    DRW_Polyline &&polyline, const DRW_DwgFramePublication &publication,
    dwgBuffer *dbuf, DRW_Interface &intfa,
    DwgIntegrityAddressSpace offsetSpace) {
  if (version < DRW::AC1018 || dbuf == nullptr ||
      m_activeEntityFrameLease == nullptr ||
      !m_activeEntityFrameLease->isDetached() ||
      m_activeEntityFrameLease->object.handle != polyline.handle) {
    return DwgMappedEntityOutcome::Rejected;
  }

  const std::uint32_t polylineHandle = polyline.handle;
  std::vector<std::uint32_t> discoveredHandles;
  std::vector<std::uint32_t> declaredChildHandles;
  const auto reject = [this, polylineHandle, &discoveredHandles,
                       &declaredChildHandles]() {
    const auto discardChild = [this](std::uint32_t handle) {
      const auto objectIt = ObjectMap.find(handle);
      if (objectIt != ObjectMap.end())
        return discardDwgSourceFrame(ObjectMap, objectIt);
      const auto deferredIt = objObjectMap.find(handle);
      return deferredIt == objObjectMap.end() ||
             discardDwgSourceFrame(objObjectMap, deferredIt);
    };
    terminalizePendingPolylineState(polylineHandle,
                                    DwgInsertTerminalReason::MalformedGroup);
    try {
      m_invalidPolylineOwners.insert(polylineHandle);
    } catch (...) {
      // The source frames below still cannot be republished.
    }
    for (const std::uint32_t handle : discoveredHandles)
      (void)discardChild(handle);
    for (const std::uint32_t handle : declaredChildHandles)
      (void)discardChild(handle);
    return DwgMappedEntityOutcome::Rejected;
  };
  const auto isVertexType = [](std::int16_t type) {
    return type == dwgType::VERTEX_2D || type == dwgType::VERTEX_3D ||
           type == dwgType::VERTEX_MESH || type == dwgType::VERTEX_PFACE ||
           type == dwgType::VERTEX_PFACE_FACE;
  };

  try {
    const std::uint32_t sequenceHandle = polyline.seqEndH.ref;
    declaredChildHandles.reserve(polyline.hadlesList.size() + 1u);
    for (const std::uint32_t handle : polyline.hadlesList) {
      if (handle != DRW::NoHandle)
        declaredChildHandles.push_back(handle);
    }
    if (sequenceHandle != DRW::NoHandle)
      declaredChildHandles.push_back(sequenceHandle);

    const auto orphan = m_orphanPolylineVertexStates.find(polylineHandle);
    bool missingChild = false;
    for (const std::uint32_t handle : polyline.hadlesList) {
      if (handle != DRW::NoHandle && ObjectMap.find(handle) == ObjectMap.end() &&
          (orphan == m_orphanPolylineVertexStates.end() ||
           orphan->second.childHandles.find(handle) == orphan->second.childHandles.end()))
        missingChild = true;
    }
    if (sequenceHandle != DRW::NoHandle &&
        ObjectMap.find(sequenceHandle) == ObjectMap.end() &&
        m_stagedSeqEnds.find(sequenceHandle) == m_stagedSeqEnds.end())
      missingChild = true;
    if (missingChild) {
      (void)reject();
      return DwgMappedEntityOutcome::StructuralFailure;
    }

    discoveredHandles.reserve(polyline.hadlesList.size() + 1u);
    std::vector<std::uint32_t> declaredVertexHandles;
    declaredVertexHandles.reserve(polyline.hadlesList.size());
    std::unordered_set<std::uint32_t> declaredVertices;
    declaredVertices.reserve(polyline.hadlesList.size());
    for (const std::uint32_t handle : polyline.hadlesList) {
      if (handle == DRW::NoHandle || !declaredVertices.insert(handle).second) {
        return reject();
      }
      declaredVertexHandles.push_back(handle);

      const auto sourceIt = ObjectMap.find(handle);
      if (sourceIt == ObjectMap.end())
        continue;
      discoveredHandles.push_back(handle);
      DwgFrameClassification classification;
      if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification) ||
          classification.route != DwgFrameClassification::Route::Entity ||
          !isVertexType(classification.resolvedType) ||
          !validateMappedCompoundChildOwner(dbuf, sourceIt->second,
                                            classification.resolvedType, polylineHandle)) {
        return reject();
      }
    }

    if (sequenceHandle == DRW::NoHandle ||
        declaredVertices.find(sequenceHandle) != declaredVertices.end()) {
      return reject();
    }
    const auto sequenceIt = ObjectMap.find(sequenceHandle);
    if (sequenceIt != ObjectMap.end()) {
      discoveredHandles.push_back(sequenceHandle);
      DwgFrameClassification classification;
      if (!classifyDwgSourceFrame(dbuf, sequenceIt->second, classification) ||
          classification.route != DwgFrameClassification::Route::Entity ||
          classification.resolvedType != dwgType::SEQEND ||
          !validateMappedCompoundChildOwner(dbuf, sequenceIt->second,
                                            classification.resolvedType, polylineHandle)) {
        return reject();
      }
    }

    const DwgMappedEntityOutcome parentOutcome =
        stagePendingPolyline(std::move(polyline), publication, intfa);
    if (parentOutcome == DwgMappedEntityOutcome::Rejected)
      return reject();
    if (parentOutcome == DwgMappedEntityOutcome::CommittedCompound) {
      return discoveredHandles.empty() ? parentOutcome : reject();
    }

    for (const std::uint32_t declared : declaredVertexHandles) {
      if (!stageDeclaredCompoundChild(dbuf, declared, intfa, offsetSpace))
        return reject();
    }
    if (!stageDeclaredCompoundChild(dbuf, sequenceHandle, intfa, offsetSpace))
      return reject();

    if (m_pendingPolylineStates.find(polylineHandle) ==
        m_pendingPolylineStates.end()) {
      return DwgMappedEntityOutcome::CommittedCompound;
    }
    const DwgMappedEntityOutcome outcome =
        tryCommitPendingPolyline(polylineHandle, intfa);
    return outcome == DwgMappedEntityOutcome::StagedCompound ? reject()
                                                             : outcome;
  } catch (...) {
    return reject();
  }
}

dwgReader::DwgMappedEntityOutcome
dwgReader::stagePendingAttribute(std::shared_ptr<DRW_Attrib> attribute,
                                 const DRW_DwgFramePublication &publication,
                                 DRW_Interface &intfa) {
  if (attribute == nullptr || attribute->handle == DRW::NoHandle ||
      attribute->parentHandle == DRW::NoHandle ||
      m_invalidInsertOwners.find(attribute->parentHandle) !=
          m_invalidInsertOwners.end()) {
    (void)reportDwgFrameTransitionFailure(
        DwgSourceFrameId{attribute ? attribute->handle
                                   : static_cast<std::uint32_t>(DRW::NoHandle)});
    return DwgMappedEntityOutcome::Rejected;
  }

  attribute->style = findTableName(DRW::STYLE, attribute->styleH.ref);
  if (attribute->mtext)
    attribute->mtext->style = findTableName(DRW::STYLE, attribute->mtext->styleH.ref);
  const std::uint32_t owner = attribute->parentHandle;
  const auto pendingIt = m_pendingInsertStates.find(owner);
  if (pendingIt != m_pendingInsertStates.end()) {
    PendingInsertState &pending = pendingIt->second;
    if (!isExpectedAttribute(pending.entity,
                             pending.expectedAttributeHandles, *attribute,
                             version) ||
        m_stagedAttributeIndex.find(attribute->handle) !=
            m_stagedAttributeIndex.end()) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
      (void)reportDwgFrameTransitionFailure(
          DwgSourceFrameId{attribute->handle});
      return DwgMappedEntityOutcome::Rejected;
    }
    if (m_stagedAttributeIndex.size() >=
            dwgSafety::MaxDwgReadObjectCount ||
        !dwgReaderDetail::reserveVectorForOneMore(
            pending.entity.attlist, dwgSafety::MaxDwgReadObjectCount) ||
        !dwgReaderDetail::reserveVectorForOneMore(
            pending.attributes, dwgSafety::MaxDwgReadObjectCount)) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }

    StagedAttribState staged;
    staged.entity = std::move(attribute);
    if (!stageActiveEntityFrame(staged.frame, publication)) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }
    try {
      const auto indexed = m_stagedAttributeIndex.emplace(
          staged.entity->handle,
          StagedAttributeLocation{owner, pending.attributes.size()});
      if (!indexed.second) {
        (void)abandonStagedFrame(staged.frame);
        terminalizeInsertGroup(owner,
                               DwgInsertTerminalReason::MalformedGroup);
        (void)reportDwgFrameTransitionFailure(
            DwgSourceFrameId{staged.entity->handle});
        return DwgMappedEntityOutcome::Rejected;
      }
    } catch (...) {
      (void)abandonStagedFrame(staged.frame);
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }
    pending.entity.attlist.push_back(staged.entity);
    pending.attributes.push_back(std::move(staged));
    return tryCommitPendingInsert(owner, intfa);
  }

  auto orphanIt = m_orphanAttribStates.find(owner);
  if (m_stagedAttributeIndex.find(attribute->handle) !=
      m_stagedAttributeIndex.end()) {
    if (orphanIt != m_orphanAttribStates.end())
      terminalizeOrphanAttribOwner(owner);
    (void)reportDwgFrameTransitionFailure(
        DwgSourceFrameId{attribute->handle});
    return DwgMappedEntityOutcome::Rejected;
  }
  if (orphanIt == m_orphanAttribStates.end()) {
    if (!dwgReaderDetail::reserveUnorderedMapForOneMore(
            m_orphanAttribStates, dwgSafety::MaxDwgReadObjectCount)) {
      terminalizeOrphanAttribOwner(owner);
      return DwgMappedEntityOutcome::Rejected;
    }
    try {
      orphanIt = m_orphanAttribStates.try_emplace(owner).first;
    } catch (...) {
      terminalizeOrphanAttribOwner(owner);
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if (m_stagedAttributeIndex.size() >= dwgSafety::MaxDwgReadObjectCount ||
      !dwgReaderDetail::reserveVectorForOneMore(
          orphanIt->second.attributes, dwgSafety::MaxDwgReadObjectCount)) {
    terminalizeOrphanAttribOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }

  StagedAttribState staged;
  staged.entity = std::move(attribute);
  if (!stageActiveEntityFrame(staged.frame, publication)) {
    terminalizeOrphanAttribOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  try {
    const auto indexed = m_stagedAttributeIndex.emplace(
        staged.entity->handle,
        StagedAttributeLocation{owner, orphanIt->second.attributes.size()});
    if (!indexed.second) {
      (void)abandonStagedFrame(staged.frame);
      terminalizeOrphanAttribOwner(owner);
      (void)reportDwgFrameTransitionFailure(
          DwgSourceFrameId{staged.entity->handle});
      return DwgMappedEntityOutcome::Rejected;
    }
  } catch (...) {
    (void)abandonStagedFrame(staged.frame);
    terminalizeOrphanAttribOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  orphanIt->second.attributes.push_back(std::move(staged));
  return DwgMappedEntityOutcome::StagedCompound;
}

dwgReader::DwgMappedEntityOutcome
dwgReader::stagePendingSeqEnd(std::uint32_t handle, std::uint32_t owner,
                              const DRW_DwgFramePublication &publication,
                              DRW_Interface &intfa) {
  if (handle == DRW::NoHandle || owner == DRW::NoHandle ||
      publication.m_handle != handle ||
      m_invalidSeqEndHandles.find(handle) != m_invalidSeqEndHandles.end() ||
      m_invalidPolylineOwners.find(owner) != m_invalidPolylineOwners.end() ||
      m_consumedSeqEndHandles.find(handle) != m_consumedSeqEndHandles.end() ||
      m_stagedSeqEnds.find(handle) != m_stagedSeqEnds.end()) {
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }
  const auto pendingIt = m_pendingInsertStates.find(owner);
  if (pendingIt != m_pendingInsertStates.end() &&
      pendingIt->second.entity.seqendH.ref != handle) {
    terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }
  const auto polylineIt = m_pendingPolylineStates.find(owner);
  if (polylineIt != m_pendingPolylineStates.end() &&
      polylineIt->second.entity.seqEndH.ref != handle) {
    terminalizePendingPolylineState(owner,
                                    DwgInsertTerminalReason::MalformedGroup);
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }
  try {
    m_stagedSeqEnds.reserve(m_stagedSeqEnds.size() + 1u);
  } catch (...) {
    if (pendingIt != m_pendingInsertStates.end()) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
    }
    return DwgMappedEntityOutcome::Rejected;
  }

  StagedSeqEndState staged;
  staged.owner = owner;
  if (!stageActiveEntityFrame(staged.frame, publication)) {
    if (pendingIt != m_pendingInsertStates.end()) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
    }
    return DwgMappedEntityOutcome::Rejected;
  }
  try {
    const auto inserted = m_stagedSeqEnds.emplace(handle, std::move(staged));
    if (!inserted.second) {
      (void)restoreStagedFrame(staged.frame);
      if (pendingIt != m_pendingInsertStates.end()) {
        terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
      }
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }
  } catch (...) {
    (void)restoreStagedFrame(staged.frame);
    if (pendingIt != m_pendingInsertStates.end()) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
    }
    return DwgMappedEntityOutcome::Rejected;
  }
  const DwgMappedEntityOutcome insertOutcome =
      tryCommitPendingInsert(owner, intfa);
  if (insertOutcome == DwgMappedEntityOutcome::Rejected)
    return insertOutcome;
  const DwgMappedEntityOutcome polylineOutcome =
      tryCommitPendingPolyline(owner, intfa);
  if (polylineOutcome == DwgMappedEntityOutcome::Rejected ||
      polylineOutcome == DwgMappedEntityOutcome::CommittedCompound) {
    return polylineOutcome;
  }
  return insertOutcome;
}

dwgReader::DwgMappedEntityOutcome
dwgReader::stagePendingPolyline(DRW_Polyline &&polyline,
                                const DRW_DwgFramePublication &publication,
                                DRW_Interface &intfa) {
  const std::uint32_t handle = polyline.handle;
  if (handle == DRW::NoHandle || !polyline.vertlist.empty() ||
      m_invalidPolylineOwners.find(handle) != m_invalidPolylineOwners.end() ||
      m_pendingPolylineStates.find(handle) != m_pendingPolylineStates.end()) {
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }

  const auto orphanIt = m_orphanPolylineVertexStates.find(handle);
  if (consumePolylineStageFailurePointForTest(
          DwgPolylineStageFailurePoint::BeforeParentStateReserve)) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }

  PendingPolylineState stagedPending;
  try {
    stagedPending.entity = std::move(polyline);
  } catch (...) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  const std::size_t expectedVertexCount =
      stagedPending.entity.hadlesList.size();
  const std::size_t adoptedVertexCount =
      orphanIt == m_orphanPolylineVertexStates.end()
          ? 0u
          : orphanIt->second.vertices.size();
  constexpr std::size_t pendingOwnerNodeChargeBytes =
      sizeof(std::pair<const std::uint32_t, PendingPolylineState>) +
      3u * sizeof(void *);
  if (expectedVertexCount > dwgSafety::MaxOwnedObjectCount ||
      adoptedVertexCount > expectedVertexCount ||
      m_polylineStagingBytes > dwgSafety::MaxPolylineStagingBytes) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }

  constexpr std::size_t declaredHandleChargeBytes =
      sizeof(std::uint32_t) + 3u * sizeof(void *);
  if (!dwgReaderDetail::fitsByteBudget(
          m_polylineStagingBytes, pendingOwnerNodeChargeBytes,
          dwgSafety::MaxPolylineStagingBytes) ||
      stagedPending.entity.hadlesList.size() >
          (dwgSafety::MaxPolylineStagingBytes - m_polylineStagingBytes -
           pendingOwnerNodeChargeBytes) /
              declaredHandleChargeBytes) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  const std::size_t declaredStorageBytes =
      stagedPending.entity.hadlesList.size() * declaredHandleChargeBytes;
  const std::size_t availableIndexBytes =
      dwgSafety::MaxPolylineStagingBytes - m_polylineStagingBytes -
      declaredStorageBytes - pendingOwnerNodeChargeBytes;
  if (!dwgReaderDetail::buildPolylineDeclaredIndex(
          stagedPending.entity.hadlesList, stagedPending.declaredChildIndex,
          stagedPending.stagedChildSlots, availableIndexBytes)) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (dwgReaderDetail::hasForeignPolylineOrphanOwner(
          handle, stagedPending.declaredChildIndex, m_polylineOrphanClaims)) {
    // An orphan that arrived first already names its actual parent. Match the
    // existing child-first conflict policy: reject only the late conflicting
    // parent, leaving that orphan available for its true owner.
    parsedEntityOwnerMismatch = true;
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }
  if (orphanIt != m_orphanPolylineVertexStates.end()) {
    bool invalidOrphan = false;
    for (const StagedVertexState &vertex : orphanIt->second.vertices) {
      std::size_t slot = 0u;
      if (!dwgReaderDetail::findPolylineDeclaredChildSlot(
              stagedPending.declaredChildIndex, vertex.entity.handle, slot,
              true, [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs < rhs;
              }) ||
          slot >= stagedPending.stagedChildSlots.size() ||
          stagedPending.stagedChildSlots[slot] != 0u ||
          !stagedPending.entity.isDwgVertexCompatible(vertex.entity)) {
        invalidOrphan = true;
        break;
      }
      stagedPending.stagedChildSlots[slot] = 1u;
    }
    if (invalidOrphan) {
      terminalizeOrphanPolylineVertexOwner(handle);
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }
  }

  std::size_t retainedBytes = 0u;
  const auto chargeCapacity = [&retainedBytes](std::size_t capacity,
                                                std::size_t elementBytes) {
    if (elementBytes != 0u &&
        capacity > (dwgSafety::MaxPolylineStagingBytes - retainedBytes) /
                       elementBytes) {
      return false;
    }
    retainedBytes += capacity * elementBytes;
    return true;
  };
  if (!chargeCapacity(stagedPending.declaredChildIndex.capacity(),
                      sizeof(std::pair<std::uint32_t, std::size_t>)) ||
      !chargeCapacity(stagedPending.stagedChildSlots.capacity(),
                      sizeof(std::uint8_t)) ||
      !dwgReaderDetail::fitsByteBudget(
          retainedBytes, declaredStorageBytes,
          dwgSafety::MaxPolylineStagingBytes) ||
      !chargeCapacity(1u, pendingOwnerNodeChargeBytes)) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  retainedBytes += declaredStorageBytes;
  if (expectedVertexCount != 0u) {
    if (!dwgReaderDetail::fitsByteBudget(
            m_polylineStagingBytes, retainedBytes,
            dwgSafety::MaxPolylineStagingBytes) ||
        expectedVertexCount >
            (dwgSafety::MaxPolylineStagingBytes - m_polylineStagingBytes -
             retainedBytes) /
                sizeof(StagedVertexState)) {
      terminalizeOrphanPolylineVertexOwner(handle);
      return DwgMappedEntityOutcome::Rejected;
    }
    try {
      stagedPending.vertices.reserve(expectedVertexCount);
    } catch (...) {
      terminalizeOrphanPolylineVertexOwner(handle);
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if (!chargeCapacity(stagedPending.vertices.capacity(),
                      sizeof(StagedVertexState)) ||
      !dwgReaderDetail::fitsByteBudget(m_polylineStagingBytes, retainedBytes,
                                       dwgSafety::MaxPolylineStagingBytes)) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  stagedPending.retainedBytes = retainedBytes;

  if (!reservePendingPolylineOwnerMapForOneMore(retainedBytes)) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }

  if (consumePolylineStageFailurePointForTest(
          DwgPolylineStageFailurePoint::BeforeParentStateInsert)) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  auto inserted = m_pendingPolylineStates.end();
  try {
    const auto result =
        m_pendingPolylineStates.try_emplace(handle, std::move(stagedPending));
    if (!result.second) {
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }
    inserted = result.first;
  } catch (...) {
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }

  PendingPolylineState &pending = inserted->second;
  m_polylineStagingBytes += pending.retainedBytes;
  if (!addPolylineDeclaredClaims(handle, pending.declaredChildIndex)) {
    releasePolylineStagingBytes(pending.retainedBytes);
    m_pendingPolylineStates.erase(inserted);
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (consumePolylineStageFailurePointForTest(
          DwgPolylineStageFailurePoint::BeforeFrameStaging)) {
    removePolylineDeclaredClaims(handle, pending.declaredChildIndex);
    releasePolylineStagingBytes(pending.retainedBytes);
    m_pendingPolylineStates.erase(inserted);
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (!stageActiveEntityFrame(pending.frame, publication)) {
    removePolylineDeclaredClaims(handle, pending.declaredChildIndex);
    releasePolylineStagingBytes(pending.retainedBytes);
    m_pendingPolylineStates.erase(inserted);
    terminalizeOrphanPolylineVertexOwner(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (orphanIt != m_orphanPolylineVertexStates.end()) {
    if (consumePolylineStageFailurePointForTest(
            DwgPolylineStageFailurePoint::BeforeOrphanAdoption)) {
      terminalizePendingPolylineState(handle,
                                      DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }
    try {
      for (StagedVertexState &vertex : orphanIt->second.vertices) {
        if (vertex.entity.dwgSubtype() == DRW_Vertex::DwgSubtype::Vertex2D) {
          vertex.entity.basePoint.z = pending.entity.basePoint.z;
        }
        pending.vertices.push_back(std::move(vertex));
      }
    } catch (...) {
      terminalizePendingPolylineState(handle,
                                      DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }
    removePolylineOrphanClaims(handle, orphanIt->second.childHandles);
    releasePolylineStagingBytes(orphanIt->second.retainedBytes);
    m_orphanPolylineVertexStates.erase(orphanIt);
  }
  return tryCommitPendingPolyline(handle, intfa);
}

dwgReader::DwgMappedEntityOutcome
dwgReader::stageLegacyPolylineChain(DRW_Polyline &&polyline,
                                    const DRW_DwgFramePublication &publication,
                                    dwgBuffer *dbuf, DRW_Interface &intfa,
                                    DwgIntegrityAddressSpace offsetSpace) {
  if (dbuf == nullptr || version >= DRW::AC1018 ||
      m_activeEntityFrameLease == nullptr ||
      !m_activeEntityFrameLease->isDetached() ||
      m_activeEntityFrameLease->object.handle != polyline.handle) {
    return DwgMappedEntityOutcome::Rejected;
  }

  struct ParsedVertex {
    objHandle object;
    DRW_Vertex entity;
    DRW_DwgFramePublication publication;
  };

  const std::uint32_t parentHandle = polyline.handle;
  const std::uint32_t sequenceHandle = polyline.seqEndH.ref;
  const bool haveNextLinks = polyline.haveNextLinks != 0;
  const std::uint32_t savedNext = nextEntLink;
  const std::uint32_t savedPrev = prevEntLink;
  const bool savedNextImplicit = nextEntLinkImplicit;
  const auto restoreLinks = [this, savedNext, savedPrev, savedNextImplicit]() {
    nextEntLink = savedNext;
    prevEntLink = savedPrev;
    nextEntLinkImplicit = savedNextImplicit;
  };

  std::vector<ParsedVertex> vertices;
  std::vector<std::uint32_t> discoveredHandles;
  std::unordered_set<std::uint32_t> visitedHandles;
  const auto quarantineDiscovered = [this, dbuf, parentHandle, &discoveredHandles]() {
    quarantineOwnedLegacyCompoundChildren(*dbuf, parentHandle, discoveredHandles,
                                           false);
  };
  const auto reject = [this, parentHandle, sequenceHandle, haveNextLinks, dbuf,
                       &restoreLinks, &quarantineDiscovered]() {
    restoreLinks();
    // An implicit R2000 chain continues after its owned SEQEND even when
    // the group is rejected. Trust the boundary only after checking the
    // actual frame and owner, so a foreign handle cannot redirect the walk.
    const auto sequenceIt = ObjectMap.find(sequenceHandle);
    if (haveNextLinks && sequenceHandle > parentHandle &&
        sequenceHandle != std::numeric_limits<std::uint32_t>::max() &&
        sequenceIt != ObjectMap.end()) {
      DwgSourceFrameLease borrowed;
      DwgObjectFrame frame;
      if (borrowDwgSourceFrame(ObjectMap, sequenceIt, borrowed) &&
          frame.readAt(*dbuf, version, borrowed.object.loc)) {
        auto &body = frame.body();
        dwgBuffer input(body.data(), body.size(), &decoder);
        DRW_SeqEnd sequence;
        if (input.getObjType(version) == dwgType::SEQEND && input.isGood()) {
          input.resetPosition();
          if (sequence.parseDwg(version, &input, frame.bodyBitSize()) &&
              input.isGood() && sequence.handle == sequenceHandle &&
              sequence.parentHandle == parentHandle) {
            nextEntLink = sequenceHandle + 1u;
            nextEntLinkImplicit = true;
          }
        }
      }
    }
    terminalizePendingPolylineState(parentHandle,
                                    DwgInsertTerminalReason::MalformedGroup);
    quarantineDiscovered();
    return DwgMappedEntityOutcome::Rejected;
  };

  try {
    if (parentHandle == DRW::NoHandle || sequenceHandle == DRW::NoHandle)
      return reject();
    discoveredHandles.push_back(sequenceHandle);
    if (polyline.lastEH != DRW::NoHandle &&
        polyline.lastEH != polyline.firstEH) {
      discoveredHandles.push_back(polyline.lastEH);
    }

    std::uint32_t nextHandle = polyline.firstEH;
    bool reachedLast =
        nextHandle == DRW::NoHandle && polyline.lastEH == DRW::NoHandle;
    while (nextHandle != DRW::NoHandle) {
      if (!visitedHandles.insert(nextHandle).second)
        return reject();
      discoveredHandles.push_back(nextHandle);

      const auto sourceIt = ObjectMap.find(nextHandle);
      if (sourceIt == ObjectMap.end())
        return reject();
      DwgSourceFrameLease borrowed;
      if (!borrowDwgSourceFrame(ObjectMap, sourceIt, borrowed) ||
          borrowed.object.handle != nextHandle) {
        return reject();
      }

      DwgObjectFrame frame;
      if (!frame.readAt(*dbuf, version, borrowed.object.loc)) {
        recordObjectFrameFailure(borrowed.object, offsetSpace);
        return reject();
      }
      std::vector<std::uint8_t> &body = frame.body();
      dwgBuffer buffer(body.data(), body.size(), &decoder);
      const std::int16_t objectType = buffer.getObjType(version);
      buffer.resetPosition();
      if (!buffer.isGood() || (objectType != dwgType::VERTEX_2D &&
                               objectType != dwgType::VERTEX_3D &&
                               objectType != dwgType::VERTEX_MESH &&
                               objectType != dwgType::VERTEX_PFACE &&
                               objectType != dwgType::VERTEX_PFACE_FACE)) {
        return reject();
      }

      DRW_Vertex vertex;
      if (!vertex.parseDwg(version, &buffer, frame.bodyBitSize(),
                           polyline.basePoint.z) ||
          !buffer.isGood() || vertex.handle != nextHandle) {
        if (vertex.handle != nextHandle)
          parsedEntityHandleMismatch = true;
        return reject();
      }
      if (vertex.parentHandle != DRW::NoHandle &&
          vertex.parentHandle != parentHandle) {
        parsedEntityOwnerMismatch = true;
        return reject();
      }
      // The chain walker bypasses entryParse() so it can preserve the
      // parent walk's next-link state. Keep its EED reference
      // resolution equivalent to the mapped VERTEX path before staging.
      parseAttribs(&vertex);

      ParsedVertex parsed;
      parsed.object = borrowed.object;
      parsed.entity = std::move(vertex);
      parsed.publication = makeTypedEntityFramePublication(
          version, borrowed.object, objectType, parsed.entity);
      vertices.push_back(std::move(parsed));
      polyline.hadlesList.push_back(nextHandle);

      if (nextHandle == polyline.lastEH) {
        reachedLast = true;
        break;
      }
      nextHandle = vertices.back().entity.nextEntLink;
    }
    if (!reachedLast)
      return reject();

    const auto sequenceIt = ObjectMap.find(sequenceHandle);
    if (sequenceIt == ObjectMap.end())
      return reject();
    DwgSourceFrameLease borrowedSequence;
    if (!borrowDwgSourceFrame(ObjectMap, sequenceIt, borrowedSequence) ||
        borrowedSequence.object.handle != sequenceHandle) {
      return reject();
    }
    DwgObjectFrame sequenceFrame;
    if (!sequenceFrame.readAt(*dbuf, version, borrowedSequence.object.loc)) {
      recordObjectFrameFailure(borrowedSequence.object, offsetSpace);
      return reject();
    }
    std::vector<std::uint8_t> &sequenceBody = sequenceFrame.body();
    dwgBuffer sequenceBuffer(sequenceBody.data(), sequenceBody.size(),
                             &decoder);
    if (sequenceBuffer.getObjType(version) != dwgType::SEQEND ||
        !sequenceBuffer.isGood()) {
      return reject();
    }
    sequenceBuffer.resetPosition();
    DRW_SeqEnd sequenceEnd;
    if (!sequenceEnd.parseDwg(version, &sequenceBuffer,
                              sequenceFrame.bodyBitSize()) ||
        !sequenceBuffer.isGood() || sequenceEnd.handle != sequenceHandle) {
      if (sequenceEnd.handle != sequenceHandle)
        parsedEntityHandleMismatch = true;
      return reject();
    }
    if (sequenceEnd.parentHandle != parentHandle) {
      parsedEntityOwnerMismatch = true;
      return reject();
    }
    const DRW_DwgFramePublication sequencePublication =
        makeTypedEntityFramePublication(version, borrowedSequence.object,
                                        dwgType::SEQEND, sequenceEnd);

    if (stagePendingPolyline(std::move(polyline), publication, intfa) ==
        DwgMappedEntityOutcome::Rejected) {
      return reject();
    }

    const auto stageWithLease = [this](DwgFrameMapLease &lease,
                                       const auto &operation) {
      DwgFrameMapLease *const previousLease = m_activeEntityFrameLease;
      m_activeEntityFrameLease = &lease;
      DwgMappedEntityOutcome outcome = DwgMappedEntityOutcome::Rejected;
      try {
        outcome = operation();
      } catch (...) {
        outcome = DwgMappedEntityOutcome::Rejected;
      }
      m_activeEntityFrameLease = previousLease;
      return outcome;
    };
    const auto restoreUnstagedLease = [this](DwgFrameMapLease &lease) {
      if (lease.isDetached())
        (void)restoreDwgSourceFrame(lease);
    };

    for (ParsedVertex &vertex : vertices) {
      const auto sourceIt = ObjectMap.find(vertex.object.handle);
      if (sourceIt == ObjectMap.end() ||
          !(sourceFrameId(sourceIt->second) == sourceFrameId(vertex.object))) {
        return reject();
      }
      DwgFrameMapLease lease;
      if (!detachDwgSourceFrame(ObjectMap, sourceIt, lease))
        return reject();
      const DwgMappedEntityOutcome outcome =
          stageWithLease(lease, [this, &vertex, &intfa]() {
            return stagePendingPolylineVertex(std::move(vertex.entity),
                                              vertex.publication, intfa);
          });
      if (outcome == DwgMappedEntityOutcome::Rejected) {
        restoreUnstagedLease(lease);
        return reject();
      }
    }

    const auto stagedSequenceIt = ObjectMap.find(sequenceHandle);
    if (stagedSequenceIt == ObjectMap.end() ||
        !(sourceFrameId(stagedSequenceIt->second) ==
          sourceFrameId(borrowedSequence.object))) {
      return reject();
    }
    DwgFrameMapLease sequenceLease;
    if (!detachDwgSourceFrame(ObjectMap, stagedSequenceIt, sequenceLease)) {
      return reject();
    }
    const DwgMappedEntityOutcome outcome =
        stageWithLease(sequenceLease, [this, sequenceHandle, parentHandle,
                                       &sequencePublication, &intfa]() {
          return stagePendingSeqEnd(sequenceHandle, parentHandle,
                                    sequencePublication, intfa);
        });
    if (outcome != DwgMappedEntityOutcome::CommittedCompound) {
      restoreUnstagedLease(sequenceLease);
      return reject();
    }

    restoreLinks();
    if (haveNextLinks &&
        sequenceHandle != std::numeric_limits<std::uint32_t>::max()) {
      nextEntLink = sequenceHandle + 1u;
    }
    return outcome;
  } catch (...) {
    return reject();
  }
}

dwgReader::DwgMappedEntityOutcome dwgReader::stagePendingPolylineVertex(
    DRW_Vertex &&vertex, const DRW_DwgFramePublication &publication,
    DRW_Interface &intfa) {
  const std::uint32_t handle = vertex.handle;
  const std::uint32_t owner = vertex.parentHandle;
  if (handle == DRW::NoHandle || owner == DRW::NoHandle ||
      m_invalidPolylineOwners.find(owner) != m_invalidPolylineOwners.end()) {
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }

  const auto pendingIt = m_pendingPolylineStates.find(owner);
  if (pendingIt != m_pendingPolylineStates.end()) {
    const auto *claimOwners = m_polylineDeclaredClaims.ownersFor(handle);
    std::vector<std::uint32_t> conflictingOwners;
    try {
      if (claimOwners != nullptr) {
        conflictingOwners.reserve(claimOwners->size());
        for (const std::uint32_t claimedOwner : *claimOwners) {
          if (claimedOwner != owner &&
              m_pendingPolylineStates.find(claimedOwner) !=
                  m_pendingPolylineStates.end()) {
            conflictingOwners.push_back(claimedOwner);
          }
        }
      }
    } catch (...) {
      terminalizePendingPolylineState(owner,
                                      DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }
    if (!conflictingOwners.empty()) {
      terminalizePendingPolylineState(owner,
                                      DwgInsertTerminalReason::MalformedGroup);
      for (const std::uint32_t conflictingOwner : conflictingOwners) {
        terminalizePendingPolylineState(
            conflictingOwner, DwgInsertTerminalReason::MalformedGroup);
      }
      parsedEntityOwnerMismatch = true;
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }

    PendingPolylineState &pending = pendingIt->second;
    std::size_t expectedSlot = 0u;
    const bool expected = dwgReaderDetail::findPolylineDeclaredChildSlot(
        pending.declaredChildIndex, handle, expectedSlot, false,
        [](std::uint32_t lhs, std::uint32_t rhs) { return lhs < rhs; });
    const bool duplicate =
        expected && expectedSlot < pending.stagedChildSlots.size() &&
        pending.stagedChildSlots[expectedSlot] != 0u;
    if (!expected || duplicate ||
        expectedSlot >= pending.stagedChildSlots.size() ||
        !pending.entity.isDwgVertexCompatible(vertex)) {
      terminalizePendingPolylineState(owner,
                                      DwgInsertTerminalReason::MalformedGroup);
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }
    StagedVertexState staged;
    staged.entity = std::move(vertex);
    if (staged.entity.dwgSubtype() == DRW_Vertex::DwgSubtype::Vertex2D) {
      staged.entity.basePoint.z = pending.entity.basePoint.z;
    }
    if (!stageActiveEntityFrame(staged.frame, publication)) {
      terminalizePendingPolylineState(owner,
                                      DwgInsertTerminalReason::MalformedGroup);
      return DwgMappedEntityOutcome::Rejected;
    }
    pending.vertices.push_back(std::move(staged));
    pending.stagedChildSlots[expectedSlot] = 1u;
    return tryCommitPendingPolyline(owner, intfa);
  }

  const auto *claimOwners = m_polylineDeclaredClaims.ownersFor(handle);
  if (claimOwners != nullptr && !claimOwners->empty()) {
    std::vector<std::uint32_t> conflictingOwners;
    try {
      conflictingOwners.reserve(claimOwners->size());
      for (const std::uint32_t claimedOwner : *claimOwners) {
        if (claimedOwner != owner &&
            m_pendingPolylineStates.find(claimedOwner) !=
                m_pendingPolylineStates.end()) {
          conflictingOwners.push_back(claimedOwner);
        }
      }
    } catch (...) {
      return DwgMappedEntityOutcome::Rejected;
    }
    for (const std::uint32_t conflictingOwner : conflictingOwners) {
      terminalizePendingPolylineState(
          conflictingOwner, DwgInsertTerminalReason::MalformedGroup);
    }
    if (!conflictingOwners.empty()) {
      parsedEntityOwnerMismatch = true;
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }
  }

  if (dwgReaderDetail::hasForeignPolylineOrphanHandleOwner(
          owner, handle, m_polylineOrphanClaims)) {
    parsedEntityOwnerMismatch = true;
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }

  constexpr std::size_t orphanOwnerNodeChargeBytes =
      sizeof(std::pair<const std::uint32_t, OrphanPolylineVertexState>) +
      3u * sizeof(void *);
  auto orphanIt = m_orphanPolylineVertexStates.find(owner);
  if (orphanIt == m_orphanPolylineVertexStates.end()) {
    if (!dwgReaderDetail::fitsByteBudget(
            m_polylineStagingBytes, orphanOwnerNodeChargeBytes,
            dwgSafety::MaxPolylineStagingBytes)) {
      return DwgMappedEntityOutcome::Rejected;
    }
    try {
      if (!reserveOrphanPolylineOwnerMapForOneMore(
              orphanOwnerNodeChargeBytes)) {
        return DwgMappedEntityOutcome::Rejected;
      }
      const auto inserted = m_orphanPolylineVertexStates.try_emplace(owner);
      if (!inserted.second)
        return DwgMappedEntityOutcome::Rejected;
      orphanIt = inserted.first;
      orphanIt->second.retainedBytes = orphanOwnerNodeChargeBytes;
      m_polylineStagingBytes += orphanOwnerNodeChargeBytes;
    } catch (...) {
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  const bool duplicate =
      orphanIt->second.childHandles.find(handle) !=
      orphanIt->second.childHandles.end();
  if (duplicate) {
    terminalizeOrphanPolylineVertexOwner(owner);
    (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
    return DwgMappedEntityOutcome::Rejected;
  }
  std::size_t plannedCapacity = 0u;
  const std::size_t oldCapacity = orphanIt->second.vertices.capacity();
  if (!dwgReaderDetail::vectorCapacityForOneMore(
          orphanIt->second.vertices,
          static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount),
          plannedCapacity)) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  const bool grows = plannedCapacity > oldCapacity;
  constexpr std::size_t orphanHandleBytes =
      dwgReaderDetail::PolylineClaimOwnerNodeChargeBytes;
  std::size_t peakAdditionalBytes = orphanHandleBytes;
  constexpr std::size_t orphanClaimBytes =
      dwgReaderDetail::PolylineClaimOwnerNodeChargeBytes +
      dwgReaderDetail::PolylineClaimHandleNodeChargeBytes;
  if (!dwgReaderDetail::fitsByteBudget(
          peakAdditionalBytes, orphanClaimBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  peakAdditionalBytes += orphanClaimBytes;
  if (grows) {
    if (plannedCapacity > dwgSafety::MaxPolylineStagingBytes /
                              sizeof(StagedVertexState)) {
      terminalizeOrphanPolylineVertexOwner(owner);
      return DwgMappedEntityOutcome::Rejected;
    }
    const std::size_t requestedGrowthBytes =
        plannedCapacity * sizeof(StagedVertexState);
    if (!dwgReaderDetail::fitsByteBudget(
            peakAdditionalBytes, requestedGrowthBytes,
            dwgSafety::MaxPolylineStagingBytes)) {
      terminalizeOrphanPolylineVertexOwner(owner);
      return DwgMappedEntityOutcome::Rejected;
    }
    peakAdditionalBytes += requestedGrowthBytes;
  }
  if (!dwgReaderDetail::fitsByteBudget(
          m_polylineStagingBytes, peakAdditionalBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (!dwgReaderDetail::reserveVectorForOneMore(
          orphanIt->second.vertices,
          static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount),
          &plannedCapacity)) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (grows) {
    const std::size_t oldBytes = orphanIt->second.retainedBytes;
    const std::size_t newCapacity = orphanIt->second.vertices.capacity();
    if (newCapacity > dwgSafety::MaxPolylineStagingBytes /
                          sizeof(StagedVertexState)) {
      terminalizeOrphanPolylineVertexOwner(owner);
      return DwgMappedEntityOutcome::Rejected;
    }
    const std::size_t newBytes =
        newCapacity * sizeof(StagedVertexState) +
        orphanIt->second.childHandles.size() * orphanHandleBytes +
        orphanOwnerNodeChargeBytes;
    m_polylineStagingBytes -= oldBytes;
    m_polylineStagingBytes += newBytes;
    orphanIt->second.retainedBytes = newBytes;
    if (m_polylineStagingBytes > dwgSafety::MaxPolylineStagingBytes) {
      terminalizeOrphanPolylineVertexOwner(owner);
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  try {
    if (!orphanIt->second.childHandles.insert(handle).second) {
      terminalizeOrphanPolylineVertexOwner(owner);
      (void)reportDwgFrameTransitionFailure(DwgSourceFrameId{handle});
      return DwgMappedEntityOutcome::Rejected;
    }
  } catch (...) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  orphanIt->second.retainedBytes += orphanHandleBytes;
  m_polylineStagingBytes += orphanHandleBytes;
  if (!addPolylineOrphanClaim(owner, handle)) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  StagedVertexState staged;
  staged.entity = std::move(vertex);
  if (!stageActiveEntityFrame(staged.frame, publication)) {
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  try {
    orphanIt->second.vertices.push_back(std::move(staged));
  } catch (...) {
    (void)abandonStagedFrame(staged.frame);
    terminalizeOrphanPolylineVertexOwner(owner);
    return DwgMappedEntityOutcome::Rejected;
  }
  return DwgMappedEntityOutcome::StagedCompound;
}
